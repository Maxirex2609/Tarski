#include "ledger/receipt.h"

#include <stdio.h>
#include <string.h>

TarskiVerdict tarski_compute_verdict(
    const TarskiGauntletReport *gauntlet,
    const TarskiAuditResult *audit,
    const TarskiSpecCheckResult *spec
) {
    if (!audit || !audit->target_found) {
        return TARSKI_VERDICT_REJECTED_TARGET;
    }
    if (!audit->axiom_audit_passed || audit->forbidden_axiom_count > 0u) {
        return TARSKI_VERDICT_REJECTED_AXIOM;
    }
    if (spec && spec->status == TARSKI_SPEC_MISMATCH) {
        return TARSKI_VERDICT_REJECTED_SPEC;
    }
    if (gauntlet && gauntlet->kernels_failed > 0u) {
        return TARSKI_VERDICT_REJECTED_KERNEL;
    }
    if (gauntlet && gauntlet->consensus_passed) {
        return TARSKI_VERDICT_VERIFIED;
    }
    return TARSKI_VERDICT_AUDIT_ONLY;
}

const char *tarski_verdict_str(TarskiVerdict verdict) {
    switch (verdict) {
        case TARSKI_VERDICT_VERIFIED:        return "VERIFIED";
        case TARSKI_VERDICT_AUDIT_ONLY:      return "AUDIT_ONLY";
        case TARSKI_VERDICT_REJECTED_AXIOM:  return "REJECTED_AXIOM";
        case TARSKI_VERDICT_REJECTED_KERNEL: return "REJECTED_KERNEL";
        case TARSKI_VERDICT_REJECTED_TARGET: return "REJECTED_TARGET";
        case TARSKI_VERDICT_REJECTED_SPEC:   return "REJECTED_SPEC_MISMATCH";
        default:                             return "UNKNOWN";
    }
}

static void write_json_str(FILE *fp, const char *s) {
    fputc('"', fp);
    if (s) {
        for (const unsigned char *p = (const unsigned char *)s; *p != '\0'; ++p) {
            unsigned char ch = *p;
            switch (ch) {
                case '"':  fputs("\\\"", fp); break;
                case '\\': fputs("\\\\", fp); break;
                case '\b': fputs("\\b", fp);  break;
                case '\f': fputs("\\f", fp);  break;
                case '\n': fputs("\\n", fp);  break;
                case '\r': fputs("\\r", fp);  break;
                case '\t': fputs("\\t", fp);  break;
                default:
                    if (ch < 0x20u) {
                        fprintf(fp, "\\u%04x", (unsigned int)ch);
                    } else {
                        fputc((int)ch, fp);
                    }
                    break;
            }
        }
    }
    fputc('"', fp);
}

static void write_node_name_array(
    FILE *fp,
    const TarskiDag *dag,
    const uint32_t *nodes,
    uint32_t count
) {
    fputc('[', fp);
    for (uint32_t i = 0u; i < count; ++i) {
        if (i > 0u) {
            fputs(", ", fp);
        }
        write_json_str(fp, tarski_dag_node_name(dag, nodes[i]));
    }
    fputc(']', fp);
}

bool tarski_receipt_write_json(const TarskiReceiptInput *in, const char *out_path) {
    if (!in || !in->dag || !in->audit || !out_path) {
        return false;
    }
    FILE *fp = fopen(out_path, "wb");
    if (!fp) {
        return false;
    }

    TarskiVerdict verdict = tarski_compute_verdict(in->gauntlet, in->audit, in->spec);

    fputs("{\n", fp);
    fputs("  \"schema_version\": \"tarski-receipt-v0.2\",\n", fp);
    fputs("  \"verdict\": ", fp);
    write_json_str(fp, tarski_verdict_str(verdict));
    fputs(",\n", fp);

    fputs("  \"target\": ", fp);
    write_json_str(fp, in->target_theorem ? in->target_theorem : "");
    fputs(",\n", fp);

    fputs("  \"repo_path\": ", fp);
    write_json_str(fp, in->repo_path ? in->repo_path : "");
    fputs(",\n", fp);

    fputs("  \"export_sha256\": ", fp);
    write_json_str(fp, (in->gauntlet && in->gauntlet->export_hashed) ? in->gauntlet->export_sha256 : "");
    fputs(",\n", fp);

    /* Layer 4: Canonical Spec Registry */
    fputs("  \"spec_registry\": {\n", fp);
    if (in->spec) {
        fputs("    \"status\": ", fp);
        write_json_str(fp, tarski_spec_status_str(in->spec->status));
        fputs(",\n", fp);
        fprintf(fp, "    \"in_registry\": %s,\n", in->spec->in_registry ? "true" : "false");
        fprintf(fp, "    \"statement_match\": %s,\n", in->spec->statement_match ? "true" : "false");
        fprintf(fp, "    \"defs_match\": %s,\n", in->spec->defs_match ? "true" : "false");
        fputs("    \"actual_type_sha256\": ", fp);
        write_json_str(fp, in->spec->actual_type_sha256);
        fputs(",\n    \"actual_spec_sha256\": ", fp);
        write_json_str(fp, in->spec->actual_spec_sha256);
        fputs(",\n    \"expected_type_sha256\": ", fp);
        write_json_str(fp, in->spec->expected_type_sha256);
        fputs(",\n    \"expected_spec_sha256\": ", fp);
        write_json_str(fp, in->spec->expected_spec_sha256);
        fputs(",\n    \"reason\": ", fp);
        write_json_str(fp, in->spec->reason);
        fputs("\n", fp);
    } else {
        fputs("    \"status\": \"SPEC_NONE\",\n    \"in_registry\": false\n", fp);
    }
    fputs("  },\n", fp);

    /* Layer 2: Multi-Kernel Gauntlet */
    fputs("  \"gauntlet\": {\n", fp);
    if (in->gauntlet) {
        fprintf(fp, "    \"lake_build_ok\": %s,\n", in->gauntlet->lake_build_ok ? "true" : "false");
        fprintf(fp, "    \"lake_build_ms\": %llu,\n", (unsigned long long)in->gauntlet->lake_build_ms);
        fprintf(fp, "    \"lake_build_rss_kb\": %llu,\n", (unsigned long long)in->gauntlet->lake_build_rss_kb);
        fprintf(fp, "    \"export_ok\": %s,\n", in->gauntlet->export_ok ? "true" : "false");
        fprintf(fp, "    \"export_ms\": %llu,\n", (unsigned long long)in->gauntlet->export_ms);
        fprintf(fp, "    \"export_rss_kb\": %llu,\n", (unsigned long long)in->gauntlet->export_rss_kb);
        fprintf(fp, "    \"consensus_passed\": %s,\n", in->gauntlet->consensus_passed ? "true" : "false");
        fprintf(fp, "    \"kernels_passed\": %u,\n", in->gauntlet->kernels_passed);
        fprintf(fp, "    \"kernels_failed\": %u,\n", in->gauntlet->kernels_failed);
        fprintf(fp, "    \"kernels_skipped\": %u,\n", in->gauntlet->kernels_skipped);
        fputs("    \"kernels\": [\n", fp);
        for (uint32_t i = 0u; i < in->gauntlet->kernel_count; ++i) {
            const TarskiKernelReport *kr = &in->gauntlet->kernels[i];
            fputs("      {\"name\": ", fp);
            write_json_str(fp, kr->name);
            fputs(", \"status\": ", fp);
            write_json_str(fp, tarski_kernel_status_str(kr->status));
            fprintf(fp, ", \"exit_code\": %d, \"duration_ms\": %llu, \"peak_rss_kb\": %llu}%s\n",
                    kr->exit_code,
                    (unsigned long long)kr->duration_ms,
                    (unsigned long long)kr->peak_rss_kb,
                    (i + 1u < in->gauntlet->kernel_count) ? "," : "");
        }
        fputs("    ]\n", fp);
    } else {
        fputs("    \"consensus_passed\": false,\n    \"kernels\": []\n", fp);
    }
    fputs("  },\n", fp);

    /* Layer 3: Proof DAG Audit */
    const TarskiAuditResult *a = in->audit;
    fputs("  \"dag_audit\": {\n", fp);
    fprintf(fp, "    \"target_found\": %s,\n", a->target_found ? "true" : "false");
    fprintf(fp, "    \"axiom_audit_passed\": %s,\n", a->axiom_audit_passed ? "true" : "false");
    fprintf(fp, "    \"reachable_total\": %u,\n", a->reachable_total);
    fprintf(fp, "    \"boilerplate_pruned\": %u,\n", a->boilerplate_pruned);

    fputs("    \"allowed_axioms\": ", fp);
    write_node_name_array(fp, in->dag, a->allowed_axioms, a->allowed_axiom_count);
    fputs(",\n", fp);

    fputs("    \"forbidden_axioms\": ", fp);
    write_node_name_array(fp, in->dag, a->forbidden_axioms, a->forbidden_axiom_count);
    fputs(",\n", fp);

    fputs("    \"custom_defs\": ", fp);
    write_node_name_array(fp, in->dag, a->custom_defs, a->custom_def_count);
    fputs(",\n", fp);

    fputs("    \"pruned_nodes\": [\n", fp);
    for (uint32_t i = 0u; i < a->pruned_node_count; ++i) {
        uint32_t nid = a->pruned_nodes[i];
        fprintf(fp, "      {\"id\": %u, \"name\": ", nid);
        write_json_str(fp, tarski_dag_node_name(in->dag, nid));
        fputs(", \"kind\": ", fp);
        write_json_str(fp, tarski_decl_kind_str(in->dag->node_kind[nid]));
        fprintf(fp, ", \"flags\": %u}%s\n",
                (unsigned int)in->dag->node_flags[nid],
                (i + 1u < a->pruned_node_count) ? "," : "");
    }
    fputs("    ],\n", fp);

    fputs("    \"pruned_edges\": [\n", fp);
    for (uint32_t i = 0u; i < a->pruned_edge_count; ++i) {
        fprintf(fp, "      {\"from\": %u, \"to\": %u}%s\n",
                a->pruned_edges[i].from,
                a->pruned_edges[i].to,
                (i + 1u < a->pruned_edge_count) ? "," : "");
    }
    fputs("    ]\n", fp);

    fputs("  }\n", fp);
    fputs("}\n", fp);

    bool ok = !ferror(fp);
    if (fclose(fp) != 0) {
        ok = false;
    }
    return ok;
}