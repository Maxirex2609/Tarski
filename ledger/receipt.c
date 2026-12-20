#define _POSIX_C_SOURCE 200809L

#include "ledger/receipt.h"

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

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
        bool has_hard_fail = false;
        bool has_timeout = false;
        for (uint32_t i = 0u; i < gauntlet->kernel_count; ++i) {
            if (gauntlet->kernels[i].status == TARSKI_KERNEL_FAIL) has_hard_fail = true;
            else if (gauntlet->kernels[i].status == TARSKI_KERNEL_TIMEOUT) has_timeout = true;
        }
        if (!has_hard_fail && has_timeout) {
            return TARSKI_VERDICT_TIMEOUT;
        }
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

typedef struct StrBuf {
    char *data;
    size_t len;
    size_t cap;
    bool oom;
} StrBuf;

static void sb_append_n(StrBuf *sb, const char *s, size_t n) {
    if (sb->oom || n == 0u) return;
    if (sb->len + n + 1u > sb->cap) {
        size_t new_cap = (sb->cap == 0u) ? 4096u : sb->cap;
        while (new_cap < sb->len + n + 1u) {
            new_cap *= 2u;
        }
        char *p = (char *)realloc(sb->data, new_cap);
        if (!p) {
            sb->oom = true;
            return;
        }
        sb->data = p;
        sb->cap = new_cap;
    }
    memcpy(sb->data + sb->len, s, n);
    sb->len += n;
    sb->data[sb->len] = '\0';
}

static void sb_append_cstr(StrBuf *sb, const char *s) {
    if (s) sb_append_n(sb, s, strlen(s));
}

static void sb_append_ch(StrBuf *sb, char ch) {
    sb_append_n(sb, &ch, 1u);
}

static void sb_append_u64(StrBuf *sb, uint64_t v) {
    char tmp[32];
    int n = snprintf(tmp, sizeof(tmp), "%llu", (unsigned long long)v);
    if (n > 0) sb_append_n(sb, tmp, (size_t)n);
}

static void sb_append_i64(StrBuf *sb, int64_t v) {
    char tmp[32];
    int n = snprintf(tmp, sizeof(tmp), "%lld", (long long)v);
    if (n > 0) sb_append_n(sb, tmp, (size_t)n);
}

static void sb_append_json_str(StrBuf *sb, const char *s) {
    sb_append_ch(sb, '"');
    if (s) {
        for (const unsigned char *p = (const unsigned char *)s; *p != '\0'; ++p) {
            unsigned char ch = *p;
            switch (ch) {
                case '"':  sb_append_cstr(sb, "\\\""); break;
                case '\\': sb_append_cstr(sb, "\\\\"); break;
                case '\b': sb_append_cstr(sb, "\\b");  break;
                case '\f': sb_append_cstr(sb, "\\f");  break;
                case '\n': sb_append_cstr(sb, "\\n");  break;
                case '\r': sb_append_cstr(sb, "\\r");  break;
                case '\t': sb_append_cstr(sb, "\\t");  break;
                default:
                    if (ch < 0x20u) {
                        char esc[8];
                        snprintf(esc, sizeof(esc), "\\u%04x", (unsigned int)ch);
                        sb_append_cstr(sb, esc);
                    } else {
                        sb_append_ch(sb, (char)ch);
                    }
                    break;
            }
        }
    }
    sb_append_ch(sb, '"');
}


static void sb_append_digest_hex(StrBuf *sb, const uint8_t digest[TARSKI_SHA256_DIGEST_SIZE]) {
    static const char kHex[] = "0123456789abcdef";
    char hex[TARSKI_SHA256_DIGEST_SIZE * 2u + 1u];
    for (size_t i = 0u; i < TARSKI_SHA256_DIGEST_SIZE; ++i) {
        hex[i * 2u] = kHex[(digest[i] >> 4u) & 0x0Fu];
        hex[i * 2u + 1u] = kHex[digest[i] & 0x0Fu];
    }
    hex[TARSKI_SHA256_DIGEST_SIZE * 2u] = '\0';
    sb_append_json_str(sb, hex);
}

static void sb_append_node_array(StrBuf *sb, const TarskiDag *dag, const uint32_t *nodes, uint32_t count) {
    sb_append_ch(sb, '[');
    for (uint32_t i = 0u; i < count; ++i) {
        if (i > 0u) sb_append_cstr(sb, ", ");
        sb_append_json_str(sb, tarski_dag_node_name(dag, nodes[i]));
    }
    sb_append_ch(sb, ']');
}

bool tarski_receipt_write_json(const TarskiReceiptInput *in, const char *out_path) {
    if (!in || !in->dag || !in->audit || !out_path) {
        return false;
    }

    StrBuf sb;
    memset(&sb, 0, sizeof(sb));
    TarskiVerdict verdict = tarski_compute_verdict(in->gauntlet, in->audit, in->spec);

    sb_append_cstr(&sb, "{\n");
    sb_append_cstr(&sb, "  \"schema_version\": \"1.1.0\",\n");
    sb_append_cstr(&sb, "  \"verdict\": ");
    sb_append_json_str(&sb, tarski_verdict_str(verdict));
    sb_append_cstr(&sb, ",\n  \"repo_path\": ");
    sb_append_json_str(&sb, in->repo_path ? in->repo_path : "");
    sb_append_cstr(&sb, ",\n  \"target_theorem\": ");
    sb_append_json_str(&sb, in->target_theorem ? in->target_theorem : "");
    sb_append_cstr(&sb, ",\n  \"target_signature\": ");
    {
        const char *tsig = (in->sigs && in->audit->target_found)
            ? tarski_sig_get(in->sigs, in->audit->target_node)
            : NULL;
        sb_append_json_str(&sb, tsig ? tsig : "");
    }
    sb_append_cstr(&sb, ",\n  \"export_sha256\": ");
    sb_append_json_str(&sb, (in->gauntlet && in->gauntlet->export_hashed) ? in->gauntlet->export_sha256 : "");
    sb_append_cstr(&sb, ",\n");

    /* Layer 4: Canonical Spec Registry */
    sb_append_cstr(&sb, "  \"spec_registry\": {\n");
    if (in->spec) {
        sb_append_cstr(&sb, "    \"status\": ");
        sb_append_json_str(&sb, tarski_spec_status_str(in->spec->status));
        sb_append_cstr(&sb, ",\n    \"in_registry\": ");
        sb_append_cstr(&sb, in->spec->in_registry ? "true" : "false");
        sb_append_cstr(&sb, ",\n    \"statement_match\": ");
        sb_append_cstr(&sb, in->spec->statement_match ? "true" : "false");
        sb_append_cstr(&sb, ",\n    \"defs_match\": ");
        sb_append_cstr(&sb, in->spec->defs_match ? "true" : "false");
        sb_append_cstr(&sb, ",\n    \"actual_type_sha256\": ");
        sb_append_json_str(&sb, in->spec->actual_type_sha256);
        sb_append_cstr(&sb, ",\n    \"actual_spec_sha256\": ");
        sb_append_json_str(&sb, in->spec->actual_spec_sha256);
        sb_append_cstr(&sb, ",\n    \"expected_type_sha256\": ");
        sb_append_json_str(&sb, in->spec->expected_type_sha256);
        sb_append_cstr(&sb, ",\n    \"expected_spec_sha256\": ");
        sb_append_json_str(&sb, in->spec->expected_spec_sha256);
        sb_append_cstr(&sb, ",\n    \"reason\": ");
        sb_append_json_str(&sb, in->spec->reason);
        sb_append_cstr(&sb, "\n");
    } else {
        sb_append_cstr(&sb, "    \"status\": \"SPEC_NONE\",\n    \"in_registry\": false\n");
    }
    sb_append_cstr(&sb, "  },\n");

    /* Layer 2: Multi-Kernel Gauntlet */
    sb_append_cstr(&sb, "  \"gauntlet\": {\n");
    if (in->gauntlet) {
        sb_append_cstr(&sb, "    \"lake_build_ok\": ");
        sb_append_cstr(&sb, in->gauntlet->lake_build_ok ? "true" : "false");
        sb_append_cstr(&sb, ",\n    \"lake_build_ms\": ");
        sb_append_u64(&sb, in->gauntlet->lake_build_ms);
        sb_append_cstr(&sb, ",\n    \"lake_build_rss_kb\": ");
        sb_append_u64(&sb, in->gauntlet->lake_build_rss_kb);
        sb_append_cstr(&sb, ",\n    \"export_ok\": ");
        sb_append_cstr(&sb, in->gauntlet->export_ok ? "true" : "false");
        sb_append_cstr(&sb, ",\n    \"export_ms\": ");
        sb_append_u64(&sb, in->gauntlet->export_ms);
        sb_append_cstr(&sb, ",\n    \"export_rss_kb\": ");
        sb_append_u64(&sb, in->gauntlet->export_rss_kb);
        sb_append_cstr(&sb, ",\n    \"consensus_passed\": ");
        sb_append_cstr(&sb, in->gauntlet->consensus_passed ? "true" : "false");
        sb_append_cstr(&sb, ",\n    \"kernels_passed\": ");
        sb_append_u64(&sb, in->gauntlet->kernels_passed);
        sb_append_cstr(&sb, ",\n    \"kernels_failed\": ");
        sb_append_u64(&sb, in->gauntlet->kernels_failed);
        sb_append_cstr(&sb, ",\n    \"kernels_skipped\": ");
        sb_append_u64(&sb, in->gauntlet->kernels_skipped);
        sb_append_cstr(&sb, ",\n    \"kernels\": [\n");
        for (uint32_t i = 0u; i < in->gauntlet->kernel_count; ++i) {
            const TarskiKernelReport *kr = &in->gauntlet->kernels[i];
            sb_append_cstr(&sb, "      {\"name\": ");
            sb_append_json_str(&sb, kr->name);
            sb_append_cstr(&sb, ", \"status\": ");
            sb_append_json_str(&sb, tarski_kernel_status_str(kr->status));
            sb_append_cstr(&sb, ", \"exit_code\": ");
            sb_append_i64(&sb, kr->exit_code);
            sb_append_cstr(&sb, ", \"duration_ms\": ");
            sb_append_u64(&sb, kr->duration_ms);
            sb_append_cstr(&sb, ", \"peak_rss_kb\": ");
            sb_append_u64(&sb, kr->peak_rss_kb);
            if (kr->status != TARSKI_KERNEL_PASS && kr->output_snippet[0] != '\0') {
                sb_append_cstr(&sb, ", \"diagnostic\": ");
                sb_append_json_str(&sb, kr->output_snippet);
            }
            sb_append_cstr(&sb, (i + 1u < in->gauntlet->kernel_count) ? "},\n" : "}\n");
        }
        sb_append_cstr(&sb, "    ]\n");
    } else {
        sb_append_cstr(&sb, "    \"consensus_passed\": false,\n    \"kernels\": []\n");
    }
    sb_append_cstr(&sb, "  },\n");

    /* Layer 3: Proof DAG Audit */
    const TarskiAuditResult *a = in->audit;
    sb_append_cstr(&sb, "  \"dag_audit\": {\n");
    sb_append_cstr(&sb, "    \"target_found\": ");
    sb_append_cstr(&sb, a->target_found ? "true" : "false");
    sb_append_cstr(&sb, ",\n    \"axiom_audit_passed\": ");
    sb_append_cstr(&sb, a->axiom_audit_passed ? "true" : "false");
    sb_append_cstr(&sb, ",\n    \"reachable_total\": ");
    sb_append_u64(&sb, a->reachable_total);
    sb_append_cstr(&sb, ",\n    \"boilerplate_pruned\": ");
    sb_append_u64(&sb, a->boilerplate_pruned);

    sb_append_cstr(&sb, ",\n    \"allowed_axioms\": ");
    sb_append_node_array(&sb, in->dag, a->allowed_axioms, a->allowed_axiom_count);
    sb_append_cstr(&sb, ",\n    \"forbidden_axioms\": ");
    sb_append_node_array(&sb, in->dag, a->forbidden_axioms, a->forbidden_axiom_count);
    sb_append_cstr(&sb, ",\n    \"custom_defs\": ");
    sb_append_node_array(&sb, in->dag, a->custom_defs, a->custom_def_count);

    sb_append_cstr(&sb, ",\n    \"spec_definitions\": [");
    for (uint32_t i = 0u; i < a->spec_def_count; ++i) {
        uint32_t snid = a->spec_def_nodes[i];
        const char *ssig = in->sigs ? tarski_sig_get(in->sigs, snid) : NULL;
        sb_append_cstr(&sb, (i == 0u) ? "\n      {\"id\": " : ",\n      {\"id\": ");
        sb_append_u64(&sb, snid);
        sb_append_cstr(&sb, ", \"name\": ");
        sb_append_json_str(&sb, tarski_dag_node_name(in->dag, snid));
        sb_append_cstr(&sb, ", \"kind\": ");
        sb_append_json_str(&sb, tarski_decl_kind_str(in->dag->node_kind[snid]));
        sb_append_cstr(&sb, ", \"signature\": ");
        sb_append_json_str(&sb, ssig ? ssig : "");
        sb_append_cstr(&sb, ", \"type_hash\": ");
        sb_append_digest_hex(&sb, in->dag->node_type_hash[snid]);
        sb_append_cstr(&sb, ", \"val_hash\": ");
        sb_append_digest_hex(&sb, in->dag->node_val_hash[snid]);
        sb_append_cstr(&sb, "}");
    }
    sb_append_cstr(&sb, (a->spec_def_count > 0u) ? "\n    ]" : "]");

    sb_append_cstr(&sb, ",\n    \"pruned_nodes\": [\n");
    for (uint32_t i = 0u; i < a->pruned_node_count; ++i) {
        uint32_t nid = a->pruned_nodes[i];
        const char *nsig = in->sigs ? tarski_sig_get(in->sigs, nid) : NULL;
        sb_append_cstr(&sb, "      {\"id\": ");
        sb_append_u64(&sb, nid);
        sb_append_cstr(&sb, ", \"name\": ");
        sb_append_json_str(&sb, tarski_dag_node_name(in->dag, nid));
        sb_append_cstr(&sb, ", \"kind\": ");
        sb_append_json_str(&sb, tarski_decl_kind_str(in->dag->node_kind[nid]));
        sb_append_cstr(&sb, ", \"flags\": ");
        sb_append_u64(&sb, in->dag->node_flags[nid]);
        sb_append_cstr(&sb, ", \"signature\": ");
        sb_append_json_str(&sb, nsig ? nsig : "");
        sb_append_cstr(&sb, (i + 1u < a->pruned_node_count) ? "},\n" : "}\n");
    }
    sb_append_cstr(&sb, "    ],\n");

    sb_append_cstr(&sb, "    \"pruned_edges\": [\n");
    for (uint32_t i = 0u; i < a->pruned_edge_count; ++i) {
        sb_append_cstr(&sb, "      {\"from\": ");
        sb_append_u64(&sb, a->pruned_edges[i].from);
        sb_append_cstr(&sb, ", \"to\": ");
        sb_append_u64(&sb, a->pruned_edges[i].to);
        sb_append_cstr(&sb, (i + 1u < a->pruned_edge_count) ? "},\n" : "}\n");
    }
    sb_append_cstr(&sb, "    ]\n");
    sb_append_cstr(&sb, "  },\n");

    /* Layer 5: Human Attribution & Lineage Ledger (cryptographically signed) */
    sb_append_cstr(&sb, "  \"attribution\": {\n");
    if (in->attribution && in->attribution->computed) {
        const TarskiAttribution *at = in->attribution;
        sb_append_cstr(&sb, "    \"computed\": true,\n");
        sb_append_cstr(&sb, "    \"target_root_ns\": ");
        sb_append_json_str(&sb, at->target_root_ns);
        sb_append_cstr(&sb, ",\n    \"total_dependencies\": ");
        sb_append_u64(&sb, at->total_dependencies);
        sb_append_cstr(&sb, ",\n    \"direct_dependencies\": ");
        sb_append_u64(&sb, at->direct_dependencies);
        sb_append_cstr(&sb, ",\n    \"counts_by_category\": {\"local\": ");
        sb_append_u64(&sb, at->local_count);
        sb_append_cstr(&sb, ", \"mathlib\": ");
        sb_append_u64(&sb, at->mathlib_count);
        sb_append_cstr(&sb, ", \"std\": ");
        sb_append_u64(&sb, at->std_count);
        sb_append_cstr(&sb, ", \"init\": ");
        sb_append_u64(&sb, at->init_count);
        sb_append_cstr(&sb, ", \"batteries\": ");
        sb_append_u64(&sb, at->batteries_count);
        sb_append_cstr(&sb, ", \"lean\": ");
        sb_append_u64(&sb, at->lean_count);
        sb_append_cstr(&sb, ", \"external\": ");
        sb_append_u64(&sb, at->external_count);
        sb_append_cstr(&sb, "},\n    \"namespace_groups\": [\n");
        for (uint32_t i = 0u; i < at->group_count; ++i) {
            const TarskiAttrGroup *g = &at->groups[i];
            sb_append_cstr(&sb, "      {\"area\": ");
            sb_append_json_str(&sb, g->namespace_area);
            sb_append_cstr(&sb, ", \"category\": ");
            sb_append_json_str(&sb, tarski_attr_category_str(g->category));
            sb_append_cstr(&sb, ", \"direct\": ");
            sb_append_u64(&sb, g->direct_count);
            sb_append_cstr(&sb, ", \"transitive\": ");
            sb_append_u64(&sb, g->transitive_count);
            sb_append_cstr(&sb, ", \"theorems\": ");
            sb_append_u64(&sb, g->theorem_count);
            sb_append_cstr(&sb, ", \"defs\": ");
            sb_append_u64(&sb, g->def_count);
            sb_append_cstr(&sb, ", \"axioms\": ");
            sb_append_u64(&sb, g->axiom_count);
            sb_append_cstr(&sb, (i + 1u < at->group_count) ? "},\n" : "}\n");
        }
        sb_append_cstr(&sb, "    ],\n    \"top_upstream\": [\n");
        for (uint32_t i = 0u; i < at->top_upstream_count; ++i) {
            const TarskiAttrLoadBearing *lb = &at->top_upstream[i];
            sb_append_cstr(&sb, "      {\"name\": ");
            sb_append_json_str(&sb, lb->name);
            sb_append_cstr(&sb, ", \"area\": ");
            sb_append_json_str(&sb, lb->area);
            sb_append_cstr(&sb, ", \"category\": ");
            sb_append_json_str(&sb, tarski_attr_category_str(lb->category));
            sb_append_cstr(&sb, ", \"kind\": ");
            sb_append_json_str(&sb, tarski_decl_kind_str(lb->kind));
            sb_append_cstr(&sb, ", \"cone_in_degree\": ");
            sb_append_u64(&sb, lb->cone_in_degree);
            sb_append_cstr(&sb, ", \"direct\": ");
            sb_append_cstr(&sb, lb->is_direct ? "true" : "false");
            sb_append_cstr(&sb, (i + 1u < at->top_upstream_count) ? "},\n" : "}\n");
        }
        sb_append_cstr(&sb, "    ]\n");
    } else {
        sb_append_cstr(&sb, "    \"computed\": false\n");
    }
    sb_append_cstr(&sb, "  }");

    uint8_t payload_digest[TARSKI_SHA256_DIGEST_SIZE];
    char payload_hex[TARSKI_SHA256_HEX_SIZE];
    tarski_sha256_bytes(sb.data ? sb.data : "", sb.len, payload_digest);
    tarski_sha256_to_hex(payload_digest, payload_hex);

    if (in->signing_seed) {
        uint8_t pk[TARSKI_ED25519_PK_SIZE];
        uint8_t sig[TARSKI_ED25519_SIG_SIZE];
        char pk_hex[TARSKI_ED25519_PK_SIZE * 2u + 1u];
        char sig_hex[TARSKI_ED25519_SIG_SIZE * 2u + 1u];

        tarski_ed25519_public_key(pk, in->signing_seed);
        tarski_ed25519_sign(sig, payload_digest, TARSKI_SHA256_DIGEST_SIZE, in->signing_seed, pk);
        tarski_hex_encode(pk, TARSKI_ED25519_PK_SIZE, pk_hex);
        tarski_hex_encode(sig, TARSKI_ED25519_SIG_SIZE, sig_hex);

        sb_append_cstr(&sb, ",\n  \"signature\": {\n");
        sb_append_cstr(&sb, "    \"algorithm\": \"Ed25519-SHA256\",\n");
        sb_append_cstr(&sb, "    \"payload_sha256\": ");
        sb_append_json_str(&sb, payload_hex);
        sb_append_cstr(&sb, ",\n    \"public_key\": ");
        sb_append_json_str(&sb, pk_hex);
        sb_append_cstr(&sb, ",\n    \"signature\": ");
        sb_append_json_str(&sb, sig_hex);
        sb_append_cstr(&sb, "\n  }\n}\n");
    } else {
        sb_append_cstr(&sb, "\n}\n");
    }

    if (sb.oom) {
        free(sb.data);
        return false;
    }

    FILE *fp = fopen(out_path, "wb");
    if (!fp) {
        free(sb.data);
        return false;
    }
    bool ok = (fwrite(sb.data, 1u, sb.len, fp) == sb.len) && !ferror(fp);
    if (fclose(fp) != 0) ok = false;
    free(sb.data);
    return ok;
}

bool tarski_keygen_dir(
    const char *dir_path,
    char out_pk_hex[TARSKI_ED25519_PK_SIZE * 2u + 1u]
) {
    if (!dir_path || !out_pk_hex) return false;
    (void)mkdir(dir_path, 0700);

    uint8_t seed[TARSKI_ED25519_SEED_SIZE];
    int rfd = open("/dev/urandom", O_RDONLY);
    if (rfd < 0) return false;
    size_t got = 0u;
    while (got < sizeof(seed)) {
        ssize_t n = read(rfd, seed + got, sizeof(seed) - got);
        if (n <= 0) {
            close(rfd);
            return false;
        }
        got += (size_t)n;
    }
    close(rfd);

    uint8_t pk[TARSKI_ED25519_PK_SIZE];
    tarski_ed25519_public_key(pk, seed);

    char seed_hex[TARSKI_ED25519_SEED_SIZE * 2u + 1u];
    tarski_hex_encode(seed, TARSKI_ED25519_SEED_SIZE, seed_hex);
    tarski_hex_encode(pk, TARSKI_ED25519_PK_SIZE, out_pk_hex);

    char key_path[1024], pub_path[1024];
    snprintf(key_path, sizeof(key_path), "%s/tarski.key", dir_path);
    snprintf(pub_path, sizeof(pub_path), "%s/tarski.pub", dir_path);

    int kfd = open(key_path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (kfd < 0) return false;
    size_t slen = strlen(seed_hex);
    bool kok = (write(kfd, seed_hex, slen) == (ssize_t)slen) && (write(kfd, "\n", 1) == 1);
    close(kfd);
    if (!kok) return false;

    FILE *pfp = fopen(pub_path, "wb");
    if (!pfp) return false;
    fprintf(pfp, "%s\n", out_pk_hex);
    bool pok = !ferror(pfp);
    if (fclose(pfp) != 0) pok = false;
    return pok;
}

bool tarski_load_signing_seed(
    const char *dir_path,
    uint8_t out_seed[TARSKI_ED25519_SEED_SIZE]
) {
    if (!dir_path || !out_seed) return false;
    char key_path[1024];
    snprintf(key_path, sizeof(key_path), "%s/tarski.key", dir_path);
    FILE *fp = fopen(key_path, "rb");
    if (!fp) return false;
    char buf[128] = {0};
    size_t n = fread(buf, 1u, sizeof(buf) - 1u, fp);
    fclose(fp);
    while (n > 0u && (buf[n - 1u] == '\n' || buf[n - 1u] == '\r' || buf[n - 1u] == ' ')) {
        buf[--n] = '\0';
    }
    return tarski_hex_decode(buf, out_seed, TARSKI_ED25519_SEED_SIZE);
}

static bool extract_json_field_str(const char *haystack, const char *key, char *out, size_t cap) {
    char pat[96];
    snprintf(pat, sizeof(pat), "\"%s\": \"", key);
    const char *p = strstr(haystack, pat);
    if (!p) return false;
    p += strlen(pat);
    const char *end = strchr(p, '"');
    if (!end) return false;
    size_t len = (size_t)(end - p);
    if (len >= cap) return false;
    memcpy(out, p, len);
    out[len] = '\0';
    return true;
}

bool tarski_receipt_verify_file(
    const char *receipt_path,
    char out_pk_hex[TARSKI_ED25519_PK_SIZE * 2u + 1u],
    char out_verdict[64],
    char out_reason[256]
) {
    if (out_pk_hex) out_pk_hex[0] = '\0';
    if (out_verdict) out_verdict[0] = '\0';
    if (out_reason) out_reason[0] = '\0';

    if (!receipt_path) {
        if (out_reason) snprintf(out_reason, 256, "missing receipt path");
        return false;
    }

    FILE *fp = fopen(receipt_path, "rb");
    if (!fp) {
        if (out_reason) snprintf(out_reason, 256, "cannot open receipt file");
        return false;
    }
    if (fseek(fp, 0, SEEK_END) != 0) { fclose(fp); return false; }
    long sz = ftell(fp);
    if (sz <= 0 || sz > 1024L * 1024L * 1024L) {
        fclose(fp);
        if (out_reason) snprintf(out_reason, 256, "invalid receipt file size");
        return false;
    }
    rewind(fp);
    char *buf = (char *)malloc((size_t)sz + 1u);
    if (!buf) { fclose(fp); return false; }
    size_t n = fread(buf, 1u, (size_t)sz, fp);
    fclose(fp);
    buf[n] = '\0';

    if (out_verdict) {
        (void)extract_json_field_str(buf, "verdict", out_verdict, 64);
    }

    const char *sig_marker = ",\n  \"signature\": {";
    const char *sig_pos = strstr(buf, sig_marker);
    if (!sig_pos) {
        free(buf);
        if (out_reason) snprintf(out_reason, 256, "receipt is unsigned (run `tarski keygen` first)");
        return false;
    }

    size_t payload_len = (size_t)(sig_pos - buf);
    uint8_t actual_digest[TARSKI_SHA256_DIGEST_SIZE];
    char actual_hex[TARSKI_SHA256_HEX_SIZE];
    tarski_sha256_bytes(buf, payload_len, actual_digest);
    tarski_sha256_to_hex(actual_digest, actual_hex);

    char claimed_hex[TARSKI_SHA256_HEX_SIZE];
    char pk_hex[TARSKI_ED25519_PK_SIZE * 2u + 1u];
    char sig_hex[TARSKI_ED25519_SIG_SIZE * 2u + 1u];

    if (!extract_json_field_str(sig_pos, "payload_sha256", claimed_hex, sizeof(claimed_hex)) ||
        !extract_json_field_str(sig_pos, "public_key", pk_hex, sizeof(pk_hex)) ||
        !extract_json_field_str(sig_pos, "signature", sig_hex, sizeof(sig_hex))) {
        free(buf);
        if (out_reason) snprintf(out_reason, 256, "malformed signature block");
        return false;
    }
    free(buf);

    if (out_pk_hex) snprintf(out_pk_hex, 65, "%s", pk_hex);

    if (strcmp(actual_hex, claimed_hex) != 0) {
        if (out_reason) snprintf(out_reason, 256, "TAMPERED: receipt payload SHA-256 mismatch");
        return false;
    }

    uint8_t pk[TARSKI_ED25519_PK_SIZE];
    uint8_t sig[TARSKI_ED25519_SIG_SIZE];
    if (!tarski_hex_decode(pk_hex, pk, TARSKI_ED25519_PK_SIZE) ||
        !tarski_hex_decode(sig_hex, sig, TARSKI_ED25519_SIG_SIZE)) {
        if (out_reason) snprintf(out_reason, 256, "invalid hex in public_key or signature");
        return false;
    }

    if (!tarski_ed25519_verify(sig, actual_digest, TARSKI_SHA256_DIGEST_SIZE, pk)) {
        if (out_reason) snprintf(out_reason, 256, "INVALID SIGNATURE: Ed25519 verification failed");
        return false;
    }

    if (out_reason) snprintf(out_reason, 256, "VALID Ed25519-SHA256 signature and intact payload");
    return true;
}