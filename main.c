#define _POSIX_C_SOURCE 200809L

#include "core/ed25519.h"
#include "decompiler/attribution.h"
#include "decompiler/cone_slice.h"
#include "decompiler/dag.h"
#include "decompiler/env_loader.h"
#include "decompiler/explain.h"
#include "decompiler/ladder.h"
#include "decompiler/sig_extract.h"
#include "gauntlet/runner.h"
#include "ledger/badge.h"
#include "ledger/batch.h"
#include "ledger/html_report.h"
#include "ledger/receipt.h"
#include "preflight/fuzzer.h"
#include "registry/spec_registry.h"
#include "server/http_server.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static uint64_t now_ms(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0u;
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)(ts.tv_nsec / 1000000L);
}

static void print_usage(const char *prog) {
    fprintf(stderr,
        "TARSKI v1.0 — Zero-Trust Lean 4 Verification, Pre-Flight Fuzzer & Proof Decompiler\n\n"
        "Usage:\n"
        "  %s audit <repo_path> --target <TheoremName> [options]\n"
        "  %s batch --repo <path> --targets-file <file> --out-dir <dir> [--fast] [--jobs N] [--skip-build]\n"
        "  %s explain <tarski.ladder.json> [--out <path>] [--provider <gemini|anthropic|openai>] [--model <id>] [--base-url <url>] [--semantic-audit] [--cmd <cmd>] [--skeleton]\n"
        "  %s pin-spec <repo_path> --target <TheoremName> [--out <registry.json>] [--desc <text>]\n"
        "  %s keygen [--dir <path>]\n"
        "  %s verify <tarski.receipt.json>\n"
        "  %s preflight --builtin <name> [--iters <N>] [--seed <S>]\n"
        "  %s serve [--port <8080>] [--host <127.0.0.1>]\n"
        "  %s init-ci [--target <TheoremName>] [--out <.github/workflows/tarski.yml>]\n\n"
        "Audit / Pin-Spec Options:\n"
        "  --target <name>     Fully-qualified Lean theorem name (required)\n"
        "  --module <name>     Lean module to export/check (default: inferred from --target)\n"
        "  --export <path>     Path to lean4export NDJSON file (default: <repo>/.tarski_export.ndjson)\n"
        "  --spec <path>       Canonical Spec Registry JSON file for anti-spoofing verification\n"
        "  --key <dir>         Directory holding tarski.key (default: $HOME/.tarski)\n"
        "  --skip-build        Skip `lake build` and `lean4export` (use existing --export file)\n"
        "  --jobs <N>          Max parallel verification kernels (default: 4)\n"
        "  --fast              Skip leanchecker-paranoid for fast multi-kernel consensus\n"
        "  --kernels <csv>     Comma-separated kernel list (e.g. leanchecker,con-ron,nanoda,con-leche)\n"
        "  --show-internals    Keep Init/Std/Mathlib internal nodes in the proof DAG\n"
        "  --receipt <path>    JSON receipt output path (default: tarski.receipt.json)\n"
        "  --ladder <path>     Proof ladder JSON output path (default: tarski.ladder.json)\n"
        "  --explain <path>    Optional UNVERIFIED_AI_EXPLANATION JSON for HTML report (never signed)\n"
        "  --html <path>       HTML/Canvas report output path (default: tarski_report.html)\n"
        "  --badge <path>      SVG verification badge output path (default: tarski_badge.svg)\n"
        "  --timeout <ms>      Per-kernel timeout in milliseconds (default: 120000)\n"
        "  --no-slice          Bypass cone-slicer and feed full unsliced NDJSON to kernels\n",
        prog, prog, prog, prog, prog, prog, prog, prog, prog);
}

static void default_key_dir(char *out, size_t cap) {
    const char *home = getenv("HOME");
    if (home && home[0] != '\0') {
        snprintf(out, cap, "%s/.tarski", home);
    } else {
        snprintf(out, cap, ".tarski");
    }
}

static void print_node_list(const char *label, const TarskiDag *dag, const uint32_t *nodes, uint32_t count) {
    printf("  %-18s: ", label);
    if (count == 0u) {
        printf("(none)\n");
        return;
    }
    for (uint32_t i = 0u; i < count; ++i) {
        if (i > 0u) printf(", ");
        printf("%s", tarski_dag_node_name(dag, nodes[i]));
    }
    printf("\n");
}

static int run_serve_cli(int argc, char **argv) {
    const char *host = "127.0.0.1";
    uint16_t port = 8080u;
    for (int i = 2; i < argc; ++i) {
        if (strcmp(argv[i], "--port") == 0 && i + 1 < argc) {
            unsigned long v = strtoul(argv[++i], NULL, 10);
            if (v == 0ul || v > 65535ul) {
                fprintf(stderr, "error: invalid port\n");
                return 1;
            }
            port = (uint16_t)v;
        } else if (strcmp(argv[i], "--host") == 0 && i + 1 < argc) {
            host = argv[++i];
        } else {
            fprintf(stderr, "error: unknown serve option '%s'\n", argv[i]);
            return 1;
        }
    }
    return tarski_http_serve(host, port);
}

static int run_batch_cli(int argc, char **argv) {
    const char *repo_path = NULL;
    const char *targets_file = NULL;
    const char *out_dir = "tarski_batch_out";
    const char *spec_path = NULL;
    const char *kernels_csv = NULL;
    char key_dir_buf[1024];
    default_key_dir(key_dir_buf, sizeof(key_dir_buf));
    const char *key_dir = key_dir_buf;
    uint32_t max_jobs = 4u;
    uint32_t timeout_ms = 120000u;
    bool fast_mode = false;
    bool skip_build = false;
    bool show_internals = false;

    for (int i = 2; i < argc; ++i) {
        if (strcmp(argv[i], "--repo") == 0 && i + 1 < argc) {
            repo_path = argv[++i];
        } else if (strcmp(argv[i], "--targets-file") == 0 && i + 1 < argc) {
            targets_file = argv[++i];
        } else if (strcmp(argv[i], "--out-dir") == 0 && i + 1 < argc) {
            out_dir = argv[++i];
        } else if (strcmp(argv[i], "--spec") == 0 && i + 1 < argc) {
            spec_path = argv[++i];
        } else if (strcmp(argv[i], "--key") == 0 && i + 1 < argc) {
            key_dir = argv[++i];
        } else if (strcmp(argv[i], "--kernels") == 0 && i + 1 < argc) {
            kernels_csv = argv[++i];
        } else if (strcmp(argv[i], "--jobs") == 0 && i + 1 < argc) {
            unsigned long v = strtoul(argv[++i], NULL, 10);
            max_jobs = (v > 0ul && v <= TARSKI_MAX_KERNELS) ? (uint32_t)v : 4u;
        } else if (strcmp(argv[i], "--timeout") == 0 && i + 1 < argc) {
            unsigned long v = strtoul(argv[++i], NULL, 10);
            timeout_ms = (v > 0ul && v <= UINT32_MAX) ? (uint32_t)v : 120000u;
        } else if (strcmp(argv[i], "--fast") == 0) {
            fast_mode = true;
        } else if (strcmp(argv[i], "--skip-build") == 0) {
            skip_build = true;
        } else if (strcmp(argv[i], "--show-internals") == 0) {
            show_internals = true;
        } else if (argv[i][0] != '-' && !repo_path) {
            repo_path = argv[i];
        } else {
            fprintf(stderr, "error: unknown or incomplete batch option '%s'\n", argv[i]);
            return 1;
        }
    }

    if (!repo_path || !targets_file) {
        fprintf(stderr, "error: --repo <path> and --targets-file <file> are required for batch mode\n");
        return 1;
    }

    TarskiBatchConfig bcfg;
    memset(&bcfg, 0, sizeof(bcfg));
    bcfg.repo_path = repo_path;
    bcfg.targets_file = targets_file;
    bcfg.out_dir = out_dir;
    bcfg.spec_path = spec_path;
    bcfg.key_dir = key_dir;
    bcfg.kernels_csv = kernels_csv;
    bcfg.max_jobs = max_jobs;
    bcfg.timeout_ms = timeout_ms;
    bcfg.fast_mode = fast_mode;
    bcfg.skip_build = skip_build;
    bcfg.show_internals = show_internals;

    TarskiBatchSummary sum;
    int rc = tarski_batch_run(&bcfg, &sum);

    printf("============================================================\n");
    printf("TARSKI v1.0 BATCH AUDIT SUMMARY\n");
    printf("============================================================\n");
    printf("  %-18s: %u total (%u verified, %u rejected, %u errors)\n",
           "Results", sum.count, sum.verified_count, sum.rejected_count, sum.error_count);
    printf("  %-18s: %llu ms\n", "Total Wall Time", (unsigned long long)sum.total_wall_ms);
    printf("  %-18s: %s/batch_summary.json\n", "JSON Summary", out_dir);
    printf("  %-18s: %s/batch_summary.md\n", "Markdown Summary", out_dir);
    for (uint32_t i = 0u; i < sum.count; ++i) {
        const TarskiBatchEntryResult *e = &sum.entries[i];
        printf("    - %-36s %-10s (%u/%u kernels, cone -%.2f%%, %llu ms)\n",
               e->target,
               e->verdict,
               e->kernels_passed,
               e->kernels_total,
               e->cone_reduction_pct,
               (unsigned long long)e->wall_ms);
    }
    printf("============================================================\n");

    tarski_batch_summary_destroy(&sum);
    return rc;
}

static int run_init_ci_cli(int argc, char **argv) {
    const char *target = "Main.target_theorem";
    const char *out_path = ".github/workflows/tarski.yml";
    for (int i = 2; i < argc; ++i) {
        if (strcmp(argv[i], "--target") == 0 && i + 1 < argc) {
            target = argv[++i];
        } else if (strcmp(argv[i], "--out") == 0 && i + 1 < argc) {
            out_path = argv[++i];
        } else {
            fprintf(stderr, "error: unknown init-ci option '%s'\n", argv[i]);
            return 1;
        }
    }
    if (!tarski_ci_write_workflow(target, out_path)) {
        fprintf(stderr, "error: failed to write CI workflow '%s'\n", out_path);
        return 1;
    }
    printf("Generated GitHub Actions TARSKI workflow -> %s (target: %s)\n", out_path, target);
    return 0;
}

static int run_explain_cli(int argc, char **argv) {
    if (argc < 3) {
        fprintf(stderr, "error: usage: %s explain <tarski.ladder.json> [--out <path>] [--provider <gemini|anthropic|openai>] [--model <id>] [--base-url <url>] [--semantic-audit] [--cmd <cmd>] [--skeleton]\n", argv[0]);
        return 1;
    }
    const char *ladder_path = argv[2];
    const char *out_path = "tarski.explain.json";
    const char *provider = "gemini";
    const char *ext_cmd = getenv("TARSKI_EXPLAIN_CMD");
    const char *model = NULL;
    const char *base_url = getenv("TARSKI_LLM_BASE_URL");
    bool semantic_audit = false;
    bool skeleton = false;

    for (int i = 3; i < argc; ++i) {
        if (strcmp(argv[i], "--out") == 0 && i + 1 < argc) {
            out_path = argv[++i];
        } else if (strcmp(argv[i], "--provider") == 0 && i + 1 < argc) {
            provider = argv[++i];
        } else if (strcmp(argv[i], "--cmd") == 0 && i + 1 < argc) {
            ext_cmd = argv[++i];
        } else if (strcmp(argv[i], "--model") == 0 && i + 1 < argc) {
            model = argv[++i];
        } else if (strcmp(argv[i], "--base-url") == 0 && i + 1 < argc) {
            base_url = argv[++i];
        } else if (strcmp(argv[i], "--semantic-audit") == 0) {
            semantic_audit = true;
        } else if (strcmp(argv[i], "--skeleton") == 0) {
            skeleton = true;
        } else {
            fprintf(stderr, "error: unknown or incomplete explain option '%s'\n", argv[i]);
            return 1;
        }
    }

    TarskiExplainConfig ecfg;
    memset(&ecfg, 0, sizeof(ecfg));
    ecfg.provider = provider;
    ecfg.external_cmd = ext_cmd;
    ecfg.model = model;
    ecfg.base_url = base_url;
    ecfg.semantic_audit = semantic_audit;
    ecfg.skeleton_only = skeleton;

    if (!tarski_explain_generate_ex(ladder_path, out_path, &ecfg)) {
        fprintf(stderr, "error: failed to generate explanations from '%s'\n", ladder_path);
        return 1;
    }

    const char *eff_model = (model && model[0]) ? model : TARSKI_DEFAULT_GEMINI_MODEL;
    printf("============================================================\n");
    printf("TARSKI v1.0 PROOF EXPLAINER (NON-VERIFIED LAYER)\n");
    printf("============================================================\n");
    printf("  %-18s: %s\n", "Input Ladder", ladder_path);
    printf("  %-18s: %s\n", "Output JSON", out_path);
    printf("  %-18s: %s (%s)\n", "Provider", skeleton ? "skeleton" : provider, skeleton ? "tarski-skeleton-v1.3" : eff_model);
    printf("  %-18s: %s\n", "Semantic Audit", semantic_audit ? "ENABLED" : "OFF");
    printf("  %-18s: %s\n", "Trust Tag", TARSKI_EXPLAIN_TRUST_TAG);
    printf("  %-18s: %s\n", "Receipt Signed", "NO (strictly excluded from Ed25519 signature)");
    printf("============================================================\n");
    return 0;
}

static int run_keygen_cli(int argc, char **argv) {
    char dir_buf[1024];
    default_key_dir(dir_buf, sizeof(dir_buf));
    const char *dir = dir_buf;

    for (int i = 2; i < argc; ++i) {
        if (strcmp(argv[i], "--dir") == 0 && i + 1 < argc) {
            dir = argv[++i];
        } else {
            fprintf(stderr, "error: unknown keygen option '%s'\n", argv[i]);
            return 1;
        }
    }

    char pk_hex[TARSKI_ED25519_PK_SIZE * 2u + 1u];
    if (!tarski_keygen_dir(dir, pk_hex)) {
        fprintf(stderr, "error: failed to generate Ed25519 keypair in '%s'\n", dir);
        return 1;
    }
    printf("Generated Ed25519 signing keypair in %s/\n", dir);
    printf("  Private seed : %s/tarski.key (0600)\n", dir);
    printf("  Public key   : %s\n", pk_hex);
    return 0;
}

static int run_verify_cli(int argc, char **argv) {
    if (argc < 3) {
        fprintf(stderr, "error: usage: %s verify <tarski.receipt.json>\n", argv[0]);
        return 1;
    }
    char pk_hex[TARSKI_ED25519_PK_SIZE * 2u + 1u];
    char verdict[64];
    char reason[256];
    bool ok = tarski_receipt_verify_file(argv[2], pk_hex, verdict, reason);
    printf("============================================================\n");
    printf("TARSKI RECEIPT VERIFICATION\n");
    printf("============================================================\n");
    printf("  %-18s: %s\n", "Signature", ok ? "VALID" : "INVALID");
    printf("  %-18s: %s\n", "Receipt Verdict", verdict[0] ? verdict : "(unknown)");
    printf("  %-18s: %s\n", "Public Key", pk_hex[0] ? pk_hex : "(none)");
    printf("  %-18s: %s\n", "Details", reason);
    printf("============================================================\n");
    return ok ? 0 : 2;
}

static int run_preflight_cli(int argc, char **argv) {
    const char *builtin = NULL;
    uint64_t iters = 1000000u;
    uint64_t seed = 0u;

    for (int i = 2; i < argc; ++i) {
        if (strcmp(argv[i], "--builtin") == 0 && i + 1 < argc) {
            builtin = argv[++i];
        } else if (strcmp(argv[i], "--iters") == 0 && i + 1 < argc) {
            iters = strtoull(argv[++i], NULL, 10);
        } else if (strcmp(argv[i], "--seed") == 0 && i + 1 < argc) {
            seed = strtoull(argv[++i], NULL, 10);
        } else {
            fprintf(stderr, "error: unknown or incomplete preflight option '%s'\n", argv[i]);
            return 1;
        }
    }

    if (!builtin) {
        fprintf(stderr, "error: --builtin <name> is required\n");
        return 1;
    }

    uint32_t arity = 0u;
    int64_t mn = 0, mx = 0;
    TarskiPredicateFn pred = tarski_preflight_find_builtin(builtin, &arity, &mn, &mx);
    if (!pred) {
        fprintf(stderr, "error: unknown builtin predicate '%s'\n", builtin);
        return 1;
    }

    TarskiPreflightConfig cfg = { iters, seed, arity, mn, mx };
    TarskiPreflightResult res;
    if (!tarski_preflight_run(NULL, &cfg, pred, NULL, &res)) {
        fprintf(stderr, "error: preflight execution failed\n");
        return 1;
    }

    printf("============================================================\n");
    printf("TARSKI LAYER 1 — PRE-FLIGHT KILLER\n");
    printf("============================================================\n");
    printf("  %-18s: %s\n", "Status", tarski_preflight_status_str(res.status));
    printf("  %-18s: %s\n", "Predicate", builtin);
    printf("  %-18s: %s\n", "Backend", res.backend_name ? res.backend_name : "unknown");
    printf("  %-18s: %llu\n", "Evaluations", (unsigned long long)res.iterations_run);
    printf("  %-18s: %llu ms (%.2f M evals/sec)\n",
           "Throughput", (unsigned long long)res.elapsed_ms, res.evals_per_sec / 1e6);
    if (res.status == TARSKI_PREFLIGHT_KILLED) {
        printf("  %-18s: (", "Counterexample");
        for (uint32_t i = 0u; i < res.counterexample_arity; ++i) {
            if (i > 0u) printf(", ");
            printf("%lld", (long long)res.counterexample[i]);
        }
        printf(")\n");
    }
    printf("============================================================\n");

    return (res.status == TARSKI_PREFLIGHT_SURVIVED) ? 0 : 3;
}

static int run_pin_spec_cli(int argc, char **argv) {
    if (argc < 3) {
        fprintf(stderr, "error: usage: %s pin-spec <repo_path> --target <TheoremName> [--out <registry.json>]\n", argv[0]);
        return 1;
    }
    const char *repo_path = argv[2];
    const char *target = NULL;
    const char *module_name = NULL;
    const char *export_path = NULL;
    const char *out_path = "registry/canonical_specs.json";
    const char *desc = "Pinned canonical specification";
    bool skip_build = false;
    uint32_t timeout_ms = 120000u;

    for (int i = 3; i < argc; ++i) {
        if (strcmp(argv[i], "--target") == 0 && i + 1 < argc) {
            target = argv[++i];
        } else if (strcmp(argv[i], "--module") == 0 && i + 1 < argc) {
            module_name = argv[++i];
        } else if (strcmp(argv[i], "--export") == 0 && i + 1 < argc) {
            export_path = argv[++i];
        } else if (strcmp(argv[i], "--out") == 0 && i + 1 < argc) {
            out_path = argv[++i];
        } else if (strcmp(argv[i], "--desc") == 0 && i + 1 < argc) {
            desc = argv[++i];
        } else if (strcmp(argv[i], "--timeout") == 0 && i + 1 < argc) {
            unsigned long v = strtoul(argv[++i], NULL, 10);
            timeout_ms = (v > 0ul && v <= UINT32_MAX) ? (uint32_t)v : 120000u;
        } else if (strcmp(argv[i], "--skip-build") == 0) {
            skip_build = true;
        } else {
            fprintf(stderr, "error: unknown or incomplete pin-spec option '%s'\n", argv[i]);
            return 1;
        }
    }

    if (!target || target[0] == '\0') {
        fprintf(stderr, "error: --target <TheoremName> is required\n");
        return 1;
    }

    char default_export[1024];
    if (!export_path) {
        int n = snprintf(default_export, sizeof(default_export), "%s/.tarski_export.ndjson", repo_path);
        if (n < 0 || (size_t)n >= sizeof(default_export)) return 1;
        export_path = default_export;
    }

    if (!skip_build) {
        char mod_buf[256];
        if (!module_name) {
            const char *dot = strchr(target, '.');
            size_t len = dot ? (size_t)(dot - target) : strlen(target);
            if (len >= sizeof(mod_buf)) len = sizeof(mod_buf) - 1u;
            memcpy(mod_buf, target, len);
            mod_buf[len] = '\0';
            module_name = mod_buf;
        }
        const char *const lake_argv[] = { "lake", "build", NULL };
        TarskiExecSpec bspec = { lake_argv, repo_path, NULL, timeout_ms, 0u, 0u };
        TarskiExecResult bres;
        if (!tarski_exec_sandboxed(&bspec, &bres) || bres.status != TARSKI_KERNEL_PASS) {
            fprintf(stderr, "error: `lake build` failed in '%s'\n", repo_path);
            return 1;
        }
        const char *const exp_argv[] = { "lake", "env", "lean4export", module_name, NULL };
        TarskiExecSpec espec = { exp_argv, repo_path, export_path, timeout_ms, 0u, 0u };
        TarskiExecResult eres;
        if (!tarski_exec_sandboxed(&espec, &eres) || eres.status != TARSKI_KERNEL_PASS) {
            fprintf(stderr, "error: `lake env lean4export %s` failed\n", module_name);
            return 1;
        }
    }

    uint64_t t0 = now_ms();
    TarskiEnv env;
    if (!tarski_env_load_file(&env, export_path)) {
        fprintf(stderr, "error: failed to parse '%s'\n", export_path);
        return 1;
    }
    TarskiDag dag;
    if (!tarski_dag_build_from_env_ex(&dag, &env, false)) {
        fprintf(stderr, "error: failed to build DAG from '%s'\n", export_path);
        tarski_env_destroy(&env);
        return 1;
    }

    TarskiAuditResult audit;
    if (!tarski_dag_audit_target(&dag, target, &audit) || !audit.target_found ||
        !tarski_dag_hash_audit_nodes(&dag, &env, &audit)) {
        fprintf(stderr, "error: target '%s' not found in '%s'\n", target, export_path);
        tarski_audit_result_destroy(&audit);
        tarski_dag_destroy(&dag);
        tarski_env_destroy(&env);
        return 1;
    }
    tarski_env_destroy(&env);
    uint64_t core_ms = now_ms() - t0;

    TarskiSpecEntry entry;
    memset(&entry, 0, sizeof(entry));
    snprintf(entry.name, sizeof(entry.name), "%s", target);
    snprintf(entry.description, sizeof(entry.description), "%s", desc);
    if (!tarski_spec_compute_fingerprints(&dag, &audit, entry.type_sha256, entry.spec_sha256)) {
        fprintf(stderr, "error: failed to compute structural AST fingerprints\n");
        tarski_audit_result_destroy(&audit);
        tarski_dag_destroy(&dag);
        return 1;
    }

    TarskiSpecRegistry reg;
    tarski_spec_registry_init(&reg);
    if (access(out_path, R_OK) == 0) {
        if (!tarski_spec_registry_load_file(&reg, out_path)) {
            fprintf(stderr, "error: failed to load existing registry '%s'\n", out_path);
            tarski_spec_registry_destroy(&reg);
            tarski_audit_result_destroy(&audit);
            tarski_dag_destroy(&dag);
            return 1;
        }
    }

    if (!tarski_spec_registry_upsert(&reg, &entry) ||
        !tarski_spec_registry_write_file(&reg, out_path)) {
        fprintf(stderr, "error: failed to write registry '%s'\n", out_path);
        tarski_spec_registry_destroy(&reg);
        tarski_audit_result_destroy(&audit);
        tarski_dag_destroy(&dag);
        return 1;
    }

    printf("Pinned canonical spec for %s -> %s (%u total specs, C17 core %llu ms)\n",
           target, out_path, reg.count, (unsigned long long)core_ms);
    printf("  Type AST SHA-256 : %s\n", entry.type_sha256);
    printf("  Spec AST SHA-256 : %s\n", entry.spec_sha256);

    tarski_spec_registry_destroy(&reg);
    tarski_audit_result_destroy(&audit);
    tarski_dag_destroy(&dag);
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 2 || strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0) {
        print_usage(argv[0]);
        return (argc < 2) ? 1 : 0;
    }

    if (strcmp(argv[1], "batch") == 0)     return run_batch_cli(argc, argv);
    if (strcmp(argv[1], "serve") == 0)     return run_serve_cli(argc, argv);
    if (strcmp(argv[1], "init-ci") == 0)   return run_init_ci_cli(argc, argv);
    if (strcmp(argv[1], "explain") == 0)   return run_explain_cli(argc, argv);
    if (strcmp(argv[1], "pin-spec") == 0)  return run_pin_spec_cli(argc, argv);
    if (strcmp(argv[1], "keygen") == 0)    return run_keygen_cli(argc, argv);
    if (strcmp(argv[1], "verify") == 0)    return run_verify_cli(argc, argv);
    if (strcmp(argv[1], "preflight") == 0) return run_preflight_cli(argc, argv);

    if (strcmp(argv[1], "audit") != 0 || argc < 3) {
        fprintf(stderr, "error: expected `audit`, `batch`, `explain`, `pin-spec`, `keygen`, `verify`, `preflight`, `serve`, or `init-ci`\n\n");
        print_usage(argv[0]);
        return 1;
    }

    const char *repo_path = argv[2];
    const char *target = NULL;
    const char *module_name = NULL;
    const char *export_path = NULL;
    const char *spec_path = NULL;
    const char *kernels_csv = NULL;
    const char *receipt_path = "tarski.receipt.json";
    const char *ladder_path = "tarski.ladder.json";
    const char *explain_path = NULL;
    const char *html_path = "tarski_report.html";
    const char *badge_path = "tarski_badge.svg";
    char key_dir_buf[1024];
    default_key_dir(key_dir_buf, sizeof(key_dir_buf));
    const char *key_dir = key_dir_buf;
    bool skip_build = false;
    bool fast_mode = false;
    bool show_internals = false;
    bool no_slice = false;
    uint32_t max_jobs = 4u;
    uint32_t timeout_ms = 120000u;

    for (int i = 3; i < argc; ++i) {
        if (strcmp(argv[i], "--target") == 0 && i + 1 < argc) {
            target = argv[++i];
        } else if (strcmp(argv[i], "--module") == 0 && i + 1 < argc) {
            module_name = argv[++i];
        } else if (strcmp(argv[i], "--export") == 0 && i + 1 < argc) {
            export_path = argv[++i];
        } else if (strcmp(argv[i], "--spec") == 0 && i + 1 < argc) {
            spec_path = argv[++i];
        } else if (strcmp(argv[i], "--key") == 0 && i + 1 < argc) {
            key_dir = argv[++i];
        } else if (strcmp(argv[i], "--kernels") == 0 && i + 1 < argc) {
            kernels_csv = argv[++i];
        } else if (strcmp(argv[i], "--jobs") == 0 && i + 1 < argc) {
            unsigned long v = strtoul(argv[++i], NULL, 10);
            max_jobs = (v > 0ul && v <= TARSKI_MAX_KERNELS) ? (uint32_t)v : 4u;
        } else if (strcmp(argv[i], "--receipt") == 0 && i + 1 < argc) {
            receipt_path = argv[++i];
        } else if (strcmp(argv[i], "--ladder") == 0 && i + 1 < argc) {
            ladder_path = argv[++i];
        } else if (strcmp(argv[i], "--explain") == 0 && i + 1 < argc) {
            explain_path = argv[++i];
        } else if (strcmp(argv[i], "--html") == 0 && i + 1 < argc) {
            html_path = argv[++i];
        } else if (strcmp(argv[i], "--badge") == 0 && i + 1 < argc) {
            badge_path = argv[++i];
        } else if (strcmp(argv[i], "--timeout") == 0 && i + 1 < argc) {
            unsigned long v = strtoul(argv[++i], NULL, 10);
            timeout_ms = (v > 0ul && v <= UINT32_MAX) ? (uint32_t)v : 120000u;
        } else if (strcmp(argv[i], "--skip-build") == 0) {
            skip_build = true;
        } else if (strcmp(argv[i], "--fast") == 0) {
            fast_mode = true;
        } else if (strcmp(argv[i], "--show-internals") == 0) {
            show_internals = true;
        } else if (strcmp(argv[i], "--no-slice") == 0) {
            no_slice = true;
        } else {
            fprintf(stderr, "error: unknown or incomplete option '%s'\n", argv[i]);
            return 1;
        }
    }

    if (!target || target[0] == '\0') {
        fprintf(stderr, "error: --target <TheoremName> is required\n");
        return 1;
    }

    char default_export[1024];
    if (!export_path) {
        int n = snprintf(default_export, sizeof(default_export), "%s/.tarski_export.ndjson", repo_path);
        if (n < 0 || (size_t)n >= sizeof(default_export)) {
            fprintf(stderr, "error: repo path too long\n");
            return 1;
        }
        export_path = default_export;
    }

    uint8_t signing_seed[TARSKI_ED25519_SEED_SIZE];
    bool has_key = tarski_load_signing_seed(key_dir, signing_seed);

    TarskiSpecRegistry spec_reg;
    tarski_spec_registry_init(&spec_reg);
    if (spec_path) {
        if (!tarski_spec_registry_load_file(&spec_reg, spec_path)) {
            fprintf(stderr, "error: failed to load canonical spec registry '%s'\n", spec_path);
            tarski_spec_registry_destroy(&spec_reg);
            return 1;
        }
    }

    TarskiExplainSet explain_set;
    tarski_explain_init(&explain_set);
    bool has_explain = false;
    if (explain_path) {
        if (!tarski_explain_load_file(&explain_set, explain_path)) {
            fprintf(stderr, "error: failed to load explanation JSON '%s'\n", explain_path);
            tarski_explain_destroy(&explain_set);
            tarski_spec_registry_destroy(&spec_reg);
            return 1;
        }
        has_explain = true;
    }

    TarskiGauntletConfig gcfg;
    memset(&gcfg, 0, sizeof(gcfg));
    gcfg.repo_path = repo_path;
    gcfg.module_name = module_name;
    gcfg.target_theorem = target;
    gcfg.export_ndjson_path = export_path;
    gcfg.kernels_csv = kernels_csv;
    gcfg.max_jobs = max_jobs;
    gcfg.fast_mode = fast_mode;
    gcfg.skip_lake_build = skip_build;
    gcfg.skip_export = skip_build;
    gcfg.timeout_ms = timeout_ms;

    /* Phase A: Build + export + SHA-256 */
    TarskiGauntletReport gauntlet;
    tarski_gauntlet_prepare_export(&gcfg, &gauntlet);

    /* Phase B: Fused single-pass C17 decompiler + target-cone NDJSON slicing */
    uint64_t t_c17_start = now_ms();
    TarskiEnv env;
    if (!tarski_env_load_file(&env, export_path)) {
        fprintf(stderr, "error: failed to load lean4export NDJSON file '%s'\n", export_path);
        tarski_explain_destroy(&explain_set);
        tarski_spec_registry_destroy(&spec_reg);
        return 1;
    }
    uint64_t t_load_ms = now_ms() - t_c17_start;

    TarskiDag dag;
    if (!tarski_dag_build_from_env_ex(&dag, &env, false)) {
        fprintf(stderr, "error: failed to build DAG from '%s'\n", export_path);
        tarski_env_destroy(&env);
        tarski_explain_destroy(&explain_set);
        tarski_spec_registry_destroy(&spec_reg);
        return 1;
    }

    TarskiAuditResult audit;
    if (!tarski_dag_audit_target_ex(&dag, target, show_internals, &audit)) {
        fprintf(stderr, "error: internal OOM while auditing target '%s'\n", target);
        tarski_dag_destroy(&dag);
        tarski_env_destroy(&env);
        tarski_explain_destroy(&explain_set);
        tarski_spec_registry_destroy(&spec_reg);
        return 1;
    }

    (void)tarski_dag_collect_spec_defs(&dag, &env, &audit);
    if (!tarski_dag_hash_audit_nodes(&dag, &env, &audit)) {
        fprintf(stderr, "error: failed to hash audited AST nodes\n");
        tarski_audit_result_destroy(&audit);
        tarski_dag_destroy(&dag);
        tarski_env_destroy(&env);
        tarski_explain_destroy(&explain_set);
        tarski_spec_registry_destroy(&spec_reg);
        return 1;
    }

    TarskiAttribution attr;
    if (!tarski_attribution_build(&dag, &audit, &attr)) {
        fprintf(stderr, "error: internal OOM while computing human attribution\n");
        tarski_audit_result_destroy(&audit);
        tarski_dag_destroy(&dag);
        tarski_env_destroy(&env);
        tarski_explain_destroy(&explain_set);
        tarski_spec_registry_destroy(&spec_reg);
        return 1;
    }

    TarskiSigTable sigs;
    if (!tarski_sig_table_init(&sigs, dag.node_count)) {
        fprintf(stderr, "error: internal OOM initializing signature table\n");
        tarski_attribution_destroy(&attr);
        tarski_audit_result_destroy(&audit);
        tarski_dag_destroy(&dag);
        tarski_env_destroy(&env);
        tarski_explain_destroy(&explain_set);
        tarski_spec_registry_destroy(&spec_reg);
        return 1;
    }
    if (audit.pruned_node_count > 0u) {
        if (!tarski_sig_extract_from_env(&sigs, &env, &dag, audit.pruned_nodes, audit.pruned_node_count)) {
            fprintf(stderr, "error: failed to extract signatures from '%s'\n", export_path);
            tarski_sig_table_destroy(&sigs);
            tarski_attribution_destroy(&attr);
            tarski_audit_result_destroy(&audit);
            tarski_dag_destroy(&dag);
            tarski_env_destroy(&env);
            tarski_explain_destroy(&explain_set);
            tarski_spec_registry_destroy(&spec_reg);
            return 1;
        }
    }

    char cone_path[256] = {0};
    TarskiConeStats cone_stats;
    memset(&cone_stats, 0, sizeof(cone_stats));
    bool has_cone = false;
    uint64_t t_cone_start = now_ms();
    if (audit.target_found && !no_slice) {
        snprintf(cone_path, sizeof(cone_path), "/tmp/tarski_cone_%ld.ndjson", (long)getpid());
        has_cone = tarski_cone_slice_write(&env, audit.target_node, cone_path, &cone_stats);
    }
    uint64_t t_cone_ms = now_ms() - t_cone_start;
    tarski_env_destroy(&env);
    uint64_t t_c17_total_ms = now_ms() - t_c17_start;

    /* Phase C: Parallel multi-kernel gauntlet */
    gcfg.cone_ndjson_path = has_cone ? cone_path : NULL;
    tarski_gauntlet_run_kernels(&gcfg, &gauntlet);
    if (has_cone) {
        (void)unlink(cone_path);
    }

    TarskiLadder ladder;
    if (!tarski_ladder_build(&dag, &audit, &ladder)) {
        fprintf(stderr, "error: failed to build deterministic proof ladder\n");
        tarski_sig_table_destroy(&sigs);
        tarski_attribution_destroy(&attr);
        tarski_audit_result_destroy(&audit);
        tarski_dag_destroy(&dag);
        tarski_explain_destroy(&explain_set);
        tarski_spec_registry_destroy(&spec_reg);
        return 1;
    }
    if (!tarski_ladder_write_json(&ladder, &dag, &sigs, target, ladder_path)) {
        fprintf(stderr, "error: failed to write proof ladder '%s'\n", ladder_path);
        tarski_ladder_destroy(&ladder);
        tarski_sig_table_destroy(&sigs);
        tarski_attribution_destroy(&attr);
        tarski_audit_result_destroy(&audit);
        tarski_dag_destroy(&dag);
        tarski_explain_destroy(&explain_set);
        tarski_spec_registry_destroy(&spec_reg);
        return 1;
    }

    TarskiSpecCheckResult spec_check;
    tarski_spec_verify(spec_path ? &spec_reg : NULL, &dag, &audit, &spec_check);

    TarskiReceiptInput rin = {
        repo_path, target, &gauntlet, &dag, &audit, &spec_check,
        has_key ? signing_seed : NULL,
        &sigs,
        &ladder,
        has_explain ? &explain_set : NULL,
        &attr
    };
    if (!tarski_receipt_write_json(&rin, receipt_path)) {
        fprintf(stderr, "error: failed to write JSON receipt '%s'\n", receipt_path);
        tarski_ladder_destroy(&ladder);
        tarski_sig_table_destroy(&sigs);
        tarski_attribution_destroy(&attr);
        tarski_audit_result_destroy(&audit);
        tarski_dag_destroy(&dag);
        tarski_explain_destroy(&explain_set);
        tarski_spec_registry_destroy(&spec_reg);
        return 1;
    }
    if (!tarski_report_write_html(&rin, html_path)) {
        fprintf(stderr, "error: failed to write HTML report '%s'\n", html_path);
        tarski_ladder_destroy(&ladder);
        tarski_sig_table_destroy(&sigs);
        tarski_attribution_destroy(&attr);
        tarski_audit_result_destroy(&audit);
        tarski_dag_destroy(&dag);
        tarski_explain_destroy(&explain_set);
        tarski_spec_registry_destroy(&spec_reg);
        return 1;
    }
    (void)tarski_badge_write_svg(&rin, badge_path);

    TarskiVerdict verdict = tarski_compute_verdict(&gauntlet, &audit, &spec_check);
    const char *target_sig = audit.target_found ? tarski_sig_get(&sigs, audit.target_node) : NULL;

    printf("============================================================\n");
    printf("TARSKI v1.0 AUDIT SUMMARY\n");
    printf("============================================================\n");
    printf("  %-18s: %s\n", "Verdict", tarski_verdict_str(verdict));
    printf("  %-18s: %s\n", "Target", target);
    printf("  %-18s: %s\n", "Target Signature", (target_sig && target_sig[0]) ? target_sig : "(none)");
    printf("  %-18s: %s\n", "Export SHA-256", gauntlet.export_hashed ? gauntlet.export_sha256 : "(none)");
    printf("  %-18s: %s (%s)\n", "Spec Registry", tarski_spec_status_str(spec_check.status), spec_check.reason);
    printf("  %-18s: %s\n", "Type AST SHA-256", spec_check.actual_type_sha256[0] ? spec_check.actual_type_sha256 : "(none)");
    printf("  %-18s: %s\n", "Spec AST SHA-256", spec_check.actual_spec_sha256[0] ? spec_check.actual_spec_sha256 : "(none)");
    printf("  %-18s: %s\n", "Ed25519 Signed", has_key ? "YES (Ed25519-SHA256)" : "NO (run `tarski keygen`)");
    printf("  %-18s: %llu ms (mmap+parse: %llu ms, cone: %llu ms)\n",
           "C17 Core Time",
           (unsigned long long)t_c17_total_ms,
           (unsigned long long)t_load_ms,
           (unsigned long long)t_cone_ms);
    if (has_cone) {
        printf("  %-18s: %u decls, %u exprs (%.2f MB)\n",
               "Target Cone",
               cone_stats.decls_kept,
               cone_stats.exprs_kept,
               (double)cone_stats.bytes_written / (1024.0 * 1024.0));
    }
    printf("  %-18s: %u passed / %u failed / %u skipped (wall: %llu ms, jobs: %u)\n",
           "Kernels",
           gauntlet.kernels_passed,
           gauntlet.kernels_failed,
           gauntlet.kernels_skipped,
           (unsigned long long)gauntlet.wall_ms,
           max_jobs);
    for (uint32_t i = 0u; i < gauntlet.kernel_count; ++i) {
        const TarskiKernelReport *kr = &gauntlet.kernels[i];
        printf("    - %-20s %-7s (%llu ms, %llu KB RSS)\n",
               kr->name,
               tarski_kernel_status_str(kr->status),
               (unsigned long long)kr->duration_ms,
               (unsigned long long)kr->peak_rss_kb);
    }
    printf("  %-18s: %u reachable (%u boilerplate pruned, %u load-bearing)\n",
           "Proof DAG", audit.reachable_total, audit.boilerplate_pruned, audit.pruned_node_count);
    if (attr.computed) {
        printf("  %-18s: %u deps (%u direct) across %u areas [local:%u mathlib:%u std:%u init:%u ext:%u]\n",
               "Human Attribution",
               attr.total_dependencies,
               attr.direct_dependencies,
               attr.group_count,
               attr.local_count,
               attr.mathlib_count,
               attr.std_count,
               attr.init_count,
               attr.external_count);
    }
    printf("  %-18s: %u steps (T0:%u T1:%u T2:%u T3:%u) -> %s\n",
           "Proof Ladder",
           ladder.step_count,
           ladder.tier_counts[TARSKI_TIER_GROUND_FLOOR],
           ladder.tier_counts[TARSKI_TIER_BUILDING_BLOCKS],
           ladder.tier_counts[TARSKI_TIER_STEPPING_STONES],
           ladder.tier_counts[TARSKI_TIER_SUMMIT],
           ladder_path);
    if (has_explain) {
        printf("  %-18s: %u entries (%s, excluded from receipt)\n",
               "AI Explanations", explain_set.count, explain_set.trust_tag);
    } else {
        printf("  %-18s: (none)\n", "AI Explanations");
    }
    print_node_list("Allowed Axioms", &dag, audit.allowed_axioms, audit.allowed_axiom_count);
    print_node_list("Forbidden Axioms", &dag, audit.forbidden_axioms, audit.forbidden_axiom_count);
    print_node_list("Custom Defs", &dag, audit.custom_defs, audit.custom_def_count);
    printf("  %-18s: %s\n", "JSON Receipt", receipt_path);
    printf("  %-18s: %s\n", "HTML Report", html_path);
    printf("  %-18s: %s\n", "SVG Badge", badge_path);
    printf("============================================================\n");

    tarski_ladder_destroy(&ladder);
    tarski_sig_table_destroy(&sigs);
    tarski_attribution_destroy(&attr);
    tarski_audit_result_destroy(&audit);
    tarski_dag_destroy(&dag);
    tarski_explain_destroy(&explain_set);
    tarski_spec_registry_destroy(&spec_reg);

    return (verdict == TARSKI_VERDICT_VERIFIED || verdict == TARSKI_VERDICT_AUDIT_ONLY) ? 0 : 2;
}