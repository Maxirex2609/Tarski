#include "decompiler/dag.h"
#include "gauntlet/runner.h"
#include "ledger/html_report.h"
#include "ledger/receipt.h"
#include "registry/spec_registry.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void print_usage(const char *prog) {
    fprintf(stderr,
        "TARSKI v0.2 — Zero-Trust Lean 4 Verification & Proof Decompiler\n\n"
        "Usage:\n"
        "  %s audit <repo_path> --target <TheoremName> [options]\n\n"
        "Options:\n"
        "  --target <name>     Fully-qualified Lean theorem name (required)\n"
        "  --module <name>     Lean module to export/check (default: inferred from --target)\n"
        "  --export <path>     Path to lean4export NDJSON file (default: <repo>/.tarski_export.ndjson)\n"
        "  --spec <path>       Canonical Spec Registry JSON file for anti-spoofing verification\n"
        "  --skip-build        Skip `lake build` and `lean4export` (audit existing --export file)\n"
        "  --receipt <path>    JSON receipt output path (default: tarski.receipt.json)\n"
        "  --html <path>       HTML/Canvas report output path (default: tarski_report.html)\n"
        "  --timeout <ms>      Per-kernel timeout in milliseconds (default: 120000)\n"
        "  -h, --help          Show this help message\n",
        prog);
}

static void print_node_list(const char *label, const TarskiDag *dag, const uint32_t *nodes, uint32_t count) {
    printf("  %-18s: ", label);
    if (count == 0u) {
        printf("(none)\n");
        return;
    }
    for (uint32_t i = 0u; i < count; ++i) {
        if (i > 0u) {
            printf(", ");
        }
        printf("%s", tarski_dag_node_name(dag, nodes[i]));
    }
    printf("\n");
}

int main(int argc, char **argv) {
    if (argc < 2 || strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0) {
        print_usage(argv[0]);
        return (argc < 2) ? 1 : 0;
    }

    if (strcmp(argv[1], "audit") != 0 || argc < 3) {
        fprintf(stderr, "error: expected `audit <repo_path> --target <TheoremName>`\n\n");
        print_usage(argv[0]);
        return 1;
    }

    const char *repo_path = argv[2];
    const char *target = NULL;
    const char *module_name = NULL;
    const char *export_path = NULL;
    const char *spec_path = NULL;
    const char *receipt_path = "tarski.receipt.json";
    const char *html_path = "tarski_report.html";
    bool skip_build = false;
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
        } else if (strcmp(argv[i], "--receipt") == 0 && i + 1 < argc) {
            receipt_path = argv[++i];
        } else if (strcmp(argv[i], "--html") == 0 && i + 1 < argc) {
            html_path = argv[++i];
        } else if (strcmp(argv[i], "--timeout") == 0 && i + 1 < argc) {
            unsigned long v = strtoul(argv[++i], NULL, 10);
            timeout_ms = (v > 0ul && v <= UINT32_MAX) ? (uint32_t)v : 120000u;
        } else if (strcmp(argv[i], "--skip-build") == 0) {
            skip_build = true;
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

    /* Optional Layer 4: Load Canonical Spec Registry */
    TarskiSpecRegistry spec_reg;
    tarski_spec_registry_init(&spec_reg);
    if (spec_path) {
        if (!tarski_spec_registry_load_file(&spec_reg, spec_path)) {
            fprintf(stderr, "error: failed to load canonical spec registry '%s'\n", spec_path);
            tarski_spec_registry_destroy(&spec_reg);
            return 1;
        }
    }

    /* Layer 2: Sandboxed Multi-Kernel Gauntlet */
    TarskiGauntletConfig gcfg;
    memset(&gcfg, 0, sizeof(gcfg));
    gcfg.repo_path = repo_path;
    gcfg.module_name = module_name;
    gcfg.target_theorem = target;
    gcfg.export_ndjson_path = export_path;
    gcfg.skip_lake_build = skip_build;
    gcfg.skip_export = skip_build;
    gcfg.timeout_ms = timeout_ms;

    TarskiGauntletReport gauntlet;
    tarski_gauntlet_run(&gcfg, &gauntlet);

    /* Layer 3: Zero-Copy NDJSON Stream + CSR Proof DAG + Axiom Audit */
    TarskiDag dag;
    if (!tarski_dag_build_from_file(&dag, export_path)) {
        fprintf(stderr, "error: failed to parse lean4export NDJSON file '%s'\n", export_path);
        tarski_spec_registry_destroy(&spec_reg);
        return 1;
    }

    TarskiAuditResult audit;
    if (!tarski_dag_audit_target(&dag, target, &audit)) {
        fprintf(stderr, "error: internal OOM while auditing target '%s'\n", target);
        tarski_dag_destroy(&dag);
        tarski_spec_registry_destroy(&spec_reg);
        return 1;
    }

    /* Layer 4: Structural AST Spec Verification */
    TarskiSpecCheckResult spec_check;
    tarski_spec_verify(spec_path ? &spec_reg : NULL, &dag, &audit, &spec_check);

    /* Layer 5: Deterministic Receipt + Self-Contained HTML/Canvas Report */
    TarskiReceiptInput rin = { repo_path, target, &gauntlet, &dag, &audit, &spec_check };
    if (!tarski_receipt_write_json(&rin, receipt_path)) {
        fprintf(stderr, "error: failed to write JSON receipt '%s'\n", receipt_path);
        tarski_audit_result_destroy(&audit);
        tarski_dag_destroy(&dag);
        tarski_spec_registry_destroy(&spec_reg);
        return 1;
    }
    if (!tarski_report_write_html(&rin, html_path)) {
        fprintf(stderr, "error: failed to write HTML report '%s'\n", html_path);
        tarski_audit_result_destroy(&audit);
        tarski_dag_destroy(&dag);
        tarski_spec_registry_destroy(&spec_reg);
        return 1;
    }

    TarskiVerdict verdict = tarski_compute_verdict(&gauntlet, &audit, &spec_check);

    printf("============================================================\n");
    printf("TARSKI v0.2 AUDIT SUMMARY\n");
    printf("============================================================\n");
    printf("  %-18s: %s\n", "Verdict", tarski_verdict_str(verdict));
    printf("  %-18s: %s\n", "Target", target);
    printf("  %-18s: %s\n", "Export SHA-256", gauntlet.export_hashed ? gauntlet.export_sha256 : "(none)");
    printf("  %-18s: %s (%s)\n", "Spec Registry", tarski_spec_status_str(spec_check.status), spec_check.reason);
    printf("  %-18s: %s\n", "Type AST SHA-256", spec_check.actual_type_sha256[0] ? spec_check.actual_type_sha256 : "(none)");
    printf("  %-18s: %s\n", "Spec AST SHA-256", spec_check.actual_spec_sha256[0] ? spec_check.actual_spec_sha256 : "(none)");
    printf("  %-18s: %u passed / %u failed / %u skipped\n",
           "Kernels", gauntlet.kernels_passed, gauntlet.kernels_failed, gauntlet.kernels_skipped);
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
    print_node_list("Allowed Axioms", &dag, audit.allowed_axioms, audit.allowed_axiom_count);
    print_node_list("Forbidden Axioms", &dag, audit.forbidden_axioms, audit.forbidden_axiom_count);
    print_node_list("Custom Defs", &dag, audit.custom_defs, audit.custom_def_count);
    printf("  %-18s: %s\n", "JSON Receipt", receipt_path);
    printf("  %-18s: %s\n", "HTML Report", html_path);
    printf("============================================================\n");

    tarski_audit_result_destroy(&audit);
    tarski_dag_destroy(&dag);
    tarski_spec_registry_destroy(&spec_reg);

    return (verdict == TARSKI_VERDICT_VERIFIED || verdict == TARSKI_VERDICT_AUDIT_ONLY) ? 0 : 2;
}