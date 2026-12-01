#define _POSIX_C_SOURCE 200809L

#include "ledger/batch.h"

#include "core/ed25519.h"
#include "decompiler/attribution.h"
#include "decompiler/cone_slice.h"
#include "decompiler/dag.h"
#include "decompiler/env_loader.h"
#include "decompiler/ladder.h"
#include "decompiler/sig_extract.h"
#include "gauntlet/runner.h"
#include "ledger/receipt.h"
#include "registry/spec_registry.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static uint64_t batch_now_ms(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0u;
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)(ts.tv_nsec / 1000000L);
}

static bool batch_ensure_dir(const char *path) {
    if (!path || path[0] == '\0') return false;
    char tmp[1024];
    size_t len = strlen(path);
    if (len >= sizeof(tmp)) return false;
    memcpy(tmp, path, len + 1u);
    if (tmp[len - 1u] == '/' && len > 1u) tmp[len - 1u] = '\0';

    for (char *p = tmp + 1; *p != '\0'; ++p) {
        if (*p == '/') {
            *p = '\0';
            if (mkdir(tmp, 0755) != 0 && errno != EEXIST) return false;
            *p = '/';
        }
    }
    if (mkdir(tmp, 0755) != 0 && errno != EEXIST) return false;
    return true;
}

static void batch_sanitize_name(const char *in, char *out, size_t cap) {
    if (cap == 0u) return;
    size_t j = 0u;
    for (size_t i = 0u; in[i] != '\0' && j + 1u < cap; ++i) {
        unsigned char c = (unsigned char)in[i];
        if (isalnum(c) || c == '_' || c == '-') {
            out[j++] = (char)c;
        } else {
            out[j++] = '_';
        }
    }
    out[j] = '\0';
}

static void batch_infer_module(const char *target, char *out, size_t cap) {
    if (cap == 0u) return;
    const char *dot = strchr(target, '.');
    size_t len = dot ? (size_t)(dot - target) : strlen(target);
    if (len >= cap) len = cap - 1u;
    memcpy(out, target, len);
    out[len] = '\0';
}

static void batch_write_json_escaped(FILE *f, const char *s) {
    fputc('"', f);
    if (s) {
        for (const char *p = s; *p != '\0'; ++p) {
            unsigned char c = (unsigned char)*p;
            if (c == '"')       fputs("\\\"", f);
            else if (c == '\\') fputs("\\\\", f);
            else if (c == '\n') fputs("\\n", f);
            else if (c == '\r') fputs("\\r", f);
            else if (c == '\t') fputs("\\t", f);
            else if (c < 0x20u) fprintf(f, "\\u%04x", (unsigned)c);
            else                fputc((int)c, f);
        }
    }
    fputc('"', f);
}

void tarski_batch_targets_init(TarskiBatchTargetList *list) {
    if (!list) return;
    memset(list, 0, sizeof(*list));
}

void tarski_batch_targets_destroy(TarskiBatchTargetList *list) {
    if (!list) return;
    free(list->items);
    memset(list, 0, sizeof(*list));
}

static bool batch_targets_push(TarskiBatchTargetList *list, const char *mod, const char *tgt) {
    if (!tgt || tgt[0] == '\0') return false;
    if (list->count == list->cap) {
        uint32_t new_cap = list->cap ? list->cap * 2u : 16u;
        TarskiBatchTarget *nb = (TarskiBatchTarget *)realloc(
            list->items, (size_t)new_cap * sizeof(TarskiBatchTarget));
        if (!nb) return false;
        list->items = nb;
        list->cap = new_cap;
    }
    TarskiBatchTarget *slot = &list->items[list->count];
    memset(slot, 0, sizeof(*slot));
    snprintf(slot->target_name, sizeof(slot->target_name), "%s", tgt);
    if (mod && mod[0] != '\0') {
        snprintf(slot->module_name, sizeof(slot->module_name), "%s", mod);
    } else {
        batch_infer_module(tgt, slot->module_name, sizeof(slot->module_name));
    }
    list->count++;
    return true;
}

bool tarski_batch_parse_targets_str(const char *text, TarskiBatchTargetList *out) {
    if (!text || !out) return false;
    tarski_batch_targets_init(out);

    const char *p = text;
    while (*p != '\0') {
        const char *eol = strchr(p, '\n');
        size_t line_len = eol ? (size_t)(eol - p) : strlen(p);
        if (line_len > 0u && p[line_len - 1u] == '\r') line_len--;

        char line[1024];
        if (line_len >= sizeof(line)) line_len = sizeof(line) - 1u;
        memcpy(line, p, line_len);
        line[line_len] = '\0';

        char *s = line;
        while (*s != '\0' && isspace((unsigned char)*s)) s++;
        size_t slen = strlen(s);
        while (slen > 0u && isspace((unsigned char)s[slen - 1u])) {
            s[--slen] = '\0';
        }

        if (s[0] != '\0' && s[0] != '#') {
            char *sep = strchr(s, '|');
            if (!sep) {
                for (char *q = s; *q != '\0'; ++q) {
                    if (isspace((unsigned char)*q)) {
                        sep = q;
                        break;
                    }
                }
            }
            if (sep) {
                *sep = '\0';
                char *mod = s;
                size_t mlen = strlen(mod);
                while (mlen > 0u && isspace((unsigned char)mod[mlen - 1u])) mod[--mlen] = '\0';

                char *tgt = sep + 1;
                while (*tgt != '\0' && (isspace((unsigned char)*tgt) || *tgt == '|')) tgt++;

                if (tgt[0] != '\0') {
                    if (!batch_targets_push(out, mod, tgt)) {
                        tarski_batch_targets_destroy(out);
                        return false;
                    }
                }
            } else {
                if (!batch_targets_push(out, NULL, s)) {
                    tarski_batch_targets_destroy(out);
                    return false;
                }
            }
        }

        p = eol ? (eol + 1) : (p + line_len);
    }
    return true;
}

bool tarski_batch_parse_targets_file(const char *path, TarskiBatchTargetList *out) {
    if (!path || !out) return false;
    FILE *f = fopen(path, "rb");
    if (!f) return false;

    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return false;
    }
    long sz = ftell(f);
    if (sz < 0 || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return false;
    }

    char *buf = (char *)malloc((size_t)sz + 1u);
    if (!buf) {
        fclose(f);
        return false;
    }
    size_t nread = fread(buf, 1u, (size_t)sz, f);
    fclose(f);
    buf[nread] = '\0';

    bool ok = tarski_batch_parse_targets_str(buf, out);
    free(buf);
    return ok;
}

void tarski_batch_summary_init(TarskiBatchSummary *sum) {
    if (!sum) return;
    memset(sum, 0, sizeof(*sum));
}

void tarski_batch_summary_destroy(TarskiBatchSummary *sum) {
    if (!sum) return;
    free(sum->entries);
    memset(sum, 0, sizeof(*sum));
}

bool tarski_batch_summary_add(TarskiBatchSummary *sum, const TarskiBatchEntryResult *entry) {
    if (!sum || !entry) return false;
    if (sum->count == sum->cap) {
        uint32_t new_cap = sum->cap ? sum->cap * 2u : 16u;
        TarskiBatchEntryResult *nb = (TarskiBatchEntryResult *)realloc(
            sum->entries, (size_t)new_cap * sizeof(TarskiBatchEntryResult));
        if (!nb) return false;
        sum->entries = nb;
        sum->cap = new_cap;
    }
    sum->entries[sum->count++] = *entry;
    if (strcmp(entry->verdict, "VERIFIED") == 0 || strcmp(entry->verdict, "AUDIT_ONLY") == 0) {
        sum->verified_count++;
    } else if (strcmp(entry->verdict, "REJECTED") == 0) {
        sum->rejected_count++;
    } else {
        sum->error_count++;
    }
    return true;
}

bool tarski_batch_write_summary_json(const TarskiBatchSummary *sum, const char *path) {
    if (!sum || !path) return false;
    FILE *f = fopen(path, "wb");
    if (!f) return false;

    fprintf(f, "{\n");
    fprintf(f, "  \"total_targets\": %u,\n", sum->count);
    fprintf(f, "  \"verified\": %u,\n", sum->verified_count);
    fprintf(f, "  \"rejected\": %u,\n", sum->rejected_count);
    fprintf(f, "  \"errors\": %u,\n", sum->error_count);
    fprintf(f, "  \"total_wall_ms\": %llu,\n", (unsigned long long)sum->total_wall_ms);
    fprintf(f, "  \"results\": [\n");
    for (uint32_t i = 0u; i < sum->count; ++i) {
        const TarskiBatchEntryResult *e = &sum->entries[i];
        fprintf(f, "    {\n");
        fprintf(f, "      \"target\": "); batch_write_json_escaped(f, e->target); fprintf(f, ",\n");
        fprintf(f, "      \"module\": "); batch_write_json_escaped(f, e->module_name); fprintf(f, ",\n");
        fprintf(f, "      \"verdict\": "); batch_write_json_escaped(f, e->verdict); fprintf(f, ",\n");
        fprintf(f, "      \"axiom_clean\": %s,\n", e->axiom_clean ? "true" : "false");
        fprintf(f, "      \"kernels_passed\": %u,\n", e->kernels_passed);
        fprintf(f, "      \"kernels_total\": %u,\n", e->kernels_total);
        fprintf(f, "      \"cone_reduction_pct\": %.2f,\n", e->cone_reduction_pct);
        fprintf(f, "      \"peak_rss_kb\": %llu,\n", (unsigned long long)e->peak_rss_kb);
        fprintf(f, "      \"wall_ms\": %llu,\n", (unsigned long long)e->wall_ms);
        fprintf(f, "      \"receipt_path\": "); batch_write_json_escaped(f, e->receipt_path); fprintf(f, "\n");
        fprintf(f, "    }%s\n", (i + 1u < sum->count) ? "," : "");
    }
    fprintf(f, "  ]\n");
    fprintf(f, "}\n");

    fclose(f);
    return true;
}

bool tarski_batch_write_summary_md(const TarskiBatchSummary *sum, const char *path) {
    if (!sum || !path) return false;
    FILE *f = fopen(path, "wb");
    if (!f) return false;

    fprintf(f, "# TARSKI Batch Audit Summary\n\n");
    fprintf(f, "- **Total targets:** %u\n", sum->count);
    fprintf(f, "- **Verified:** %u\n", sum->verified_count);
    fprintf(f, "- **Rejected:** %u\n", sum->rejected_count);
    fprintf(f, "- **Errors:** %u\n", sum->error_count);
    fprintf(f, "- **Total wall time:** %llu ms\n\n", (unsigned long long)sum->total_wall_ms);

    fprintf(f, "| Target | Module | Verdict | Axiom Clean | Kernels | Cone Reduction | Peak RSS (KB) | Wall (ms) | Receipt |\n");
    fprintf(f, "| --- | --- | --- | --- | --- | --- | --- | --- | --- |\n");
    for (uint32_t i = 0u; i < sum->count; ++i) {
        const TarskiBatchEntryResult *e = &sum->entries[i];
        fprintf(f, "| `%s` | `%s` | **%s** | %s | %u/%u | %.2f%% | %llu | %llu | `%s` |\n",
                e->target,
                e->module_name,
                e->verdict,
                e->axiom_clean ? "YES" : "NO",
                e->kernels_passed,
                e->kernels_total,
                e->cone_reduction_pct,
                (unsigned long long)e->peak_rss_kb,
                (unsigned long long)e->wall_ms,
                e->receipt_path);
    }

    fclose(f);
    return true;
}

int tarski_batch_run(const TarskiBatchConfig *cfg, TarskiBatchSummary *out_sum) {
    if (!cfg || !cfg->repo_path || !cfg->targets_file || !cfg->out_dir || !out_sum) {
        return 1;
    }

    tarski_batch_summary_init(out_sum);
    if (!batch_ensure_dir(cfg->out_dir)) {
        fprintf(stderr, "error: failed to create output directory '%s'\n", cfg->out_dir);
        return 1;
    }

    TarskiBatchTargetList targets;
    if (!tarski_batch_parse_targets_file(cfg->targets_file, &targets)) {
        fprintf(stderr, "error: failed to read targets file '%s'\n", cfg->targets_file);
        return 1;
    }
    if (targets.count == 0u) {
        fprintf(stderr, "error: targets file '%s' contains no targets\n", cfg->targets_file);
        tarski_batch_targets_destroy(&targets);
        return 1;
    }

    uint64_t t_batch_start = batch_now_ms();
    uint32_t timeout_ms = cfg->timeout_ms ? cfg->timeout_ms : 120000u;
    uint32_t max_jobs = (cfg->max_jobs > 0u && cfg->max_jobs <= TARSKI_MAX_KERNELS) ? cfg->max_jobs : 4u;

    /* 1. Build Lean/Mathlib workspace once */
    if (!cfg->skip_build) {
        const char *const lake_argv[] = { "lake", "build", NULL };
        TarskiExecSpec bspec = { lake_argv, cfg->repo_path, NULL, timeout_ms, 0u, 0u };
        TarskiExecResult bres;
        if (!tarski_exec_sandboxed(&bspec, &bres) || bres.status != TARSKI_KERNEL_PASS) {
            fprintf(stderr, "error: `lake build` failed in '%s'\n", cfg->repo_path);
            tarski_batch_targets_destroy(&targets);
            return 1;
        }
    }

    uint8_t signing_seed[TARSKI_ED25519_SEED_SIZE];
    bool has_key = (cfg->key_dir && cfg->key_dir[0] != '\0')
        ? tarski_load_signing_seed(cfg->key_dir, signing_seed)
        : false;

    TarskiSpecRegistry spec_reg;
    tarski_spec_registry_init(&spec_reg);
    bool has_spec = false;
    if (cfg->spec_path && cfg->spec_path[0] != '\0') {
        if (!tarski_spec_registry_load_file(&spec_reg, cfg->spec_path)) {
            fprintf(stderr, "error: failed to load spec registry '%s'\n", cfg->spec_path);
            tarski_spec_registry_destroy(&spec_reg);
            tarski_batch_targets_destroy(&targets);
            return 1;
        }
        has_spec = true;
    }

    bool *done = (bool *)calloc(targets.count, sizeof(bool));
    if (!done) {
        tarski_spec_registry_destroy(&spec_reg);
        tarski_batch_targets_destroy(&targets);
        return 1;
    }

    /* 2. Group targets by module so env_loader runs once per module */
    for (uint32_t i = 0u; i < targets.count; ++i) {
        if (done[i]) continue;
        const char *mod = targets.items[i].module_name;

        char mod_safe[128];
        batch_sanitize_name(mod, mod_safe, sizeof(mod_safe));

        char export_path[1024];
        if (cfg->skip_build) {
            snprintf(export_path, sizeof(export_path), "%s/.tarski_export.ndjson", cfg->repo_path);
        } else {
            snprintf(export_path, sizeof(export_path), "%s/.tarski_export_%s.ndjson", cfg->out_dir, mod_safe);
        }

        TarskiGauntletConfig prep_cfg;
        memset(&prep_cfg, 0, sizeof(prep_cfg));
        prep_cfg.repo_path = cfg->repo_path;
        prep_cfg.module_name = mod;
        prep_cfg.target_theorem = targets.items[i].target_name;
        prep_cfg.export_ndjson_path = export_path;
        prep_cfg.skip_lake_build = true;
        prep_cfg.skip_export = cfg->skip_build;
        prep_cfg.timeout_ms = timeout_ms;

        TarskiGauntletReport mod_prep;
        tarski_gauntlet_prepare_export(&prep_cfg, &mod_prep);

        struct stat st_exp;
        uint64_t export_bytes = 0u;
        if (stat(export_path, &st_exp) == 0 && st_exp.st_size > 0) {
            export_bytes = (uint64_t)st_exp.st_size;
        }

        TarskiEnv env;
        TarskiDag dag;
        bool mod_loaded = false;
        if (tarski_env_load_file(&env, export_path)) {
            if (tarski_dag_build_from_env_ex(&dag, &env, false)) {
                mod_loaded = true;
            } else {
                tarski_env_destroy(&env);
            }
        }

        for (uint32_t j = i; j < targets.count; ++j) {
            if (done[j] || strcmp(targets.items[j].module_name, mod) != 0) continue;
            done[j] = true;

            const char *tgt = targets.items[j].target_name;
            uint64_t t_item_start = batch_now_ms();

            TarskiBatchEntryResult er;
            memset(&er, 0, sizeof(er));
            snprintf(er.target, sizeof(er.target), "%s", tgt);
            snprintf(er.module_name, sizeof(er.module_name), "%s", mod);
            snprintf(er.verdict, sizeof(er.verdict), "ERROR");

            char tgt_safe[192];
            batch_sanitize_name(tgt, tgt_safe, sizeof(tgt_safe));
            snprintf(er.receipt_path, sizeof(er.receipt_path), "%s/%s.receipt.json", cfg->out_dir, tgt_safe);

            if (!mod_loaded) {
                er.wall_ms = batch_now_ms() - t_item_start;
                (void)tarski_batch_summary_add(out_sum, &er);
                continue;
            }

            TarskiAuditResult audit;
            if (!tarski_dag_audit_target_ex(&dag, tgt, cfg->show_internals, &audit) ||
                !tarski_dag_hash_audit_nodes(&dag, &env, &audit)) {
                tarski_audit_result_destroy(&audit);
                er.wall_ms = batch_now_ms() - t_item_start;
                (void)tarski_batch_summary_add(out_sum, &er);
                continue;
            }

            TarskiAttribution attr;
            if (!tarski_attribution_build(&dag, &audit, &attr)) {
                tarski_audit_result_destroy(&audit);
                er.wall_ms = batch_now_ms() - t_item_start;
                (void)tarski_batch_summary_add(out_sum, &er);
                continue;
            }

            TarskiSigTable sigs;
            if (!tarski_sig_table_init(&sigs, dag.node_count)) {
                tarski_attribution_destroy(&attr);
                tarski_audit_result_destroy(&audit);
                er.wall_ms = batch_now_ms() - t_item_start;
                (void)tarski_batch_summary_add(out_sum, &er);
                continue;
            }
            if (audit.pruned_node_count > 0u) {
                (void)tarski_sig_extract_from_env(&sigs, &env, &dag, audit.pruned_nodes, audit.pruned_node_count);
            }

            char cone_path[256] = {0};
            TarskiConeStats cone_stats;
            memset(&cone_stats, 0, sizeof(cone_stats));
            bool has_cone = false;
            if (audit.target_found) {
                snprintf(cone_path, sizeof(cone_path), "/tmp/tarski_cone_batch_%ld_%u.ndjson",
                         (long)getpid(), j);
                has_cone = tarski_cone_slice_write(&env, audit.target_node, cone_path, &cone_stats);
            }

            if (has_cone && export_bytes > 0u && cone_stats.bytes_written <= export_bytes) {
                er.cone_reduction_pct = (1.0 - (double)cone_stats.bytes_written / (double)export_bytes) * 100.0;
            }

            TarskiGauntletConfig gcfg;
            memset(&gcfg, 0, sizeof(gcfg));
            gcfg.repo_path = cfg->repo_path;
            gcfg.module_name = mod;
            gcfg.target_theorem = tgt;
            gcfg.export_ndjson_path = export_path;
            gcfg.cone_ndjson_path = has_cone ? cone_path : NULL;
            gcfg.kernels_csv = cfg->kernels_csv;
            gcfg.max_jobs = max_jobs;
            gcfg.fast_mode = cfg->fast_mode;
            gcfg.skip_lake_build = true;
            gcfg.skip_export = true;
            gcfg.timeout_ms = timeout_ms;

            TarskiGauntletReport gauntlet;
            memset(&gauntlet, 0, sizeof(gauntlet));
            gauntlet.export_hashed = mod_prep.export_hashed;
            memcpy(gauntlet.export_sha256, mod_prep.export_sha256, sizeof(gauntlet.export_sha256));
            tarski_gauntlet_run_kernels(&gcfg, &gauntlet);

            if (has_cone) {
                (void)unlink(cone_path);
            }

            TarskiLadder ladder;
            if (tarski_ladder_build(&dag, &audit, &ladder)) {
                TarskiSpecCheckResult spec_check;
                tarski_spec_verify(has_spec ? &spec_reg : NULL, &dag, &audit, &spec_check);

                TarskiReceiptInput rin = {
                    cfg->repo_path, tgt, &gauntlet, &dag, &audit, &spec_check,
                    has_key ? signing_seed : NULL,
                    &sigs,
                    &ladder,
                    NULL,
                    &attr
                };
                (void)tarski_receipt_write_json(&rin, er.receipt_path);

                TarskiVerdict verdict = tarski_compute_verdict(&gauntlet, &audit, &spec_check);
                snprintf(er.verdict, sizeof(er.verdict), "%s", tarski_verdict_str(verdict));
                er.axiom_clean = (audit.target_found && audit.forbidden_axiom_count == 0u);
                er.kernels_passed = gauntlet.kernels_passed;
                er.kernels_total = gauntlet.kernels_passed + gauntlet.kernels_failed;
                for (uint32_t k = 0u; k < gauntlet.kernel_count; ++k) {
                    if (gauntlet.kernels[k].peak_rss_kb > er.peak_rss_kb) {
                        er.peak_rss_kb = gauntlet.kernels[k].peak_rss_kb;
                    }
                }
                tarski_ladder_destroy(&ladder);
            }

            er.wall_ms = batch_now_ms() - t_item_start;
            (void)tarski_batch_summary_add(out_sum, &er);

            tarski_sig_table_destroy(&sigs);
            tarski_attribution_destroy(&attr);
            tarski_audit_result_destroy(&audit);
        }

        if (mod_loaded) {
            tarski_dag_destroy(&dag);
            tarski_env_destroy(&env);
        }
    }

    free(done);
    tarski_spec_registry_destroy(&spec_reg);
    tarski_batch_targets_destroy(&targets);

    out_sum->total_wall_ms = batch_now_ms() - t_batch_start;

    char json_path[1024];
    char md_path[1024];
    snprintf(json_path, sizeof(json_path), "%s/batch_summary.json", cfg->out_dir);
    snprintf(md_path, sizeof(md_path), "%s/batch_summary.md", cfg->out_dir);
    if (!tarski_batch_write_summary_json(out_sum, json_path)) return 1;
    if (!tarski_batch_write_summary_md(out_sum, md_path)) return 1;

    return (out_sum->rejected_count == 0u && out_sum->error_count == 0u) ? 0 : 2;
}