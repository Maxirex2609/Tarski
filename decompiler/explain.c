cat << 'EOF' > ~/tarski/decompiler/explain.c
#define _POSIX_C_SOURCE 200809L

#include "decompiler/explain.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void tarski_explain_init(TarskiExplainSet *set) {
    if (!set) return;
    memset(set, 0, sizeof(*set));
    snprintf(set->trust_tag, sizeof(set->trust_tag), "%s", TARSKI_EXPLAIN_TRUST_TAG);
}

void tarski_explain_destroy(TarskiExplainSet *set) {
    if (!set) return;
    for (uint32_t i = 0u; i < set->count; ++i) {
        free(set->entries[i].name);
        free(set->entries[i].level_1_first_principles);
        free(set->entries[i].level_2_conceptual);
        free(set->entries[i].level_3_formal);
    }
    free(set->entries);
    memset(set, 0, sizeof(*set));
}

const TarskiExplainEntry *tarski_explain_find(const TarskiExplainSet *set, const char *name) {
    if (!set || !name) return NULL;
    for (uint32_t i = 0u; i < set->count; ++i) {
        if (set->entries[i].name && strcmp(set->entries[i].name, name) == 0) {
            return &set->entries[i];
        }
    }
    return NULL;
}

static char *read_whole_file(const char *path, size_t *out_len) {
    FILE *fp = fopen(path, "rb");
    if (!fp) return NULL;
    if (fseek(fp, 0, SEEK_END) != 0) { fclose(fp); return NULL; }
    long sz = ftell(fp);
    if (sz < 0 || sz > 64L * 1024L * 1024L) { fclose(fp); return NULL; }
    rewind(fp);
    char *buf = (char *)malloc((size_t)sz + 1u);
    if (!buf) { fclose(fp); return NULL; }
    size_t n = fread(buf, 1u, (size_t)sz, fp);
    fclose(fp);
    buf[n] = '\0';
    if (out_len) *out_len = n;
    return buf;
}

static char *dup_cstr(const char *s) {
    size_t len = s ? strlen(s) : 0u;
    char *out = (char *)malloc(len + 1u);
    if (!out) return NULL;
    if (len > 0u) memcpy(out, s, len);
    out[len] = '\0';
    return out;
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
                    if (ch < 0x20u) fprintf(fp, "\\u%04x", (unsigned int)ch);
                    else fputc((int)ch, fp);
                    break;
            }
        }
    }
    fputc('"', fp);
}

static const char *parse_json_string(const char *p, char **out_str) {
    if (!p || *p != '"') return NULL;
    p++;
    size_t cap = 128u;
    size_t len = 0u;
    char *buf = (char *)malloc(cap);
    if (!buf) return NULL;

    while (*p != '\0' && *p != '"') {
        char ch = *p++;
        if (ch == '\\' && *p != '\0') {
            char esc = *p++;
            switch (esc) {
                case '"':  ch = '"';  break;
                case '\\': ch = '\\'; break;
                case '/':  ch = '/';  break;
                case 'b':  ch = '\b'; break;
                case 'f':  ch = '\f'; break;
                case 'n':  ch = '\n'; break;
                case 'r':  ch = '\r'; break;
                case 't':  ch = '\t'; break;
                default:   ch = esc;  break;
            }
        }
        if (len + 2u > cap) {
            cap *= 2u;
            char *nb = (char *)realloc(buf, cap);
            if (!nb) { free(buf); return NULL; }
            buf = nb;
        }
        buf[len++] = ch;
    }
    if (*p != '"') {
        free(buf);
        return NULL;
    }
    buf[len] = '\0';
    *out_str = buf;
    return p + 1;
}

static const char *skip_ws(const char *p) {
    while (p && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) p++;
    return p;
}

static const char *find_key_in_range(const char *start, const char *end, const char *key) {
    char pat[128];
    int pn = snprintf(pat, sizeof(pat), "\"%s\"", key);
    if (pn <= 0 || (size_t)pn >= sizeof(pat)) return NULL;
    size_t plen = (size_t)pn;

    const char *p = start;
    while (p < end) {
        if (*p == '"') {
            if ((size_t)(end - p) >= plen && memcmp(p, pat, plen) == 0) {
                const char *q = skip_ws(p + plen);
                if (q < end && *q == ':') {
                    return skip_ws(q + 1);
                }
            }
            p++;
            while (p < end && *p != '"') {
                if (*p == '\\' && p + 1 < end) p += 2;
                else p++;
            }
            if (p < end) p++;
        } else {
            p++;
        }
    }
    return NULL;
}

static bool extract_str_in_range(const char *start, const char *end, const char *key, char **out) {
    const char *v = find_key_in_range(start, end, key);
    if (!v || v >= end || *v != '"') return false;
    return parse_json_string(v, out) != NULL;
}

static bool extract_u32_in_range(const char *start, const char *end, const char *key, uint32_t *out) {
    const char *v = find_key_in_range(start, end, key);
    if (!v || v >= end || !isdigit((unsigned char)*v)) return false;
    unsigned long val = strtoul(v, NULL, 10);
    *out = (uint32_t)val;
    return true;
}

static const char *find_matching_brace(const char *p) {
    if (!p || *p != '{') return NULL;
    int depth = 0;
    bool in_str = false;
    while (*p != '\0') {
        if (in_str) {
            if (*p == '\\' && p[1] != '\0') { p += 2; continue; }
            if (*p == '"') in_str = false;
        } else {
            if (*p == '"') in_str = true;
            else if (*p == '{') depth++;
            else if (*p == '}') {
                depth--;
                if (depth == 0) return p;
            }
        }
        p++;
    }
    return NULL;
}

static bool append_entry(TarskiExplainSet *set, const TarskiExplainEntry *e) {
    if (set->count == set->cap) {
        uint32_t nc = (set->cap == 0u) ? 16u : set->cap * 2u;
        TarskiExplainEntry *p = (TarskiExplainEntry *)realloc(set->entries, (size_t)nc * sizeof(TarskiExplainEntry));
        if (!p) return false;
        set->entries = p;
        set->cap = nc;
    }
    set->entries[set->count++] = *e;
    return true;
}

static bool write_explain_json(const TarskiExplainSet *set, const char *out_path) {
    FILE *fp = fopen(out_path, "wb");
    if (!fp) return false;

    fputs("{\n", fp);
    fputs("  \"schema_version\": \"0.4.0\",\n", fp);
    fputs("  \"trust_tag\": ", fp);
    write_json_str(fp, TARSKI_EXPLAIN_TRUST_TAG);
    fputs(",\n  \"verified_by_kernel\": false,\n", fp);
    fputs("  \"excluded_from_ed25519_signature\": true,\n", fp);
    fputs("  \"generator\": ", fp);
    write_json_str(fp, set->generator[0] ? set->generator : "tarski-offline-structural-v0.4");
    fputs(",\n  \"target_theorem\": ", fp);
    write_json_str(fp, set->target_theorem);
    fprintf(fp, ",\n  \"entry_count\": %u,\n", set->count);
    fputs("  \"explanations\": [\n", fp);

    for (uint32_t i = 0u; i < set->count; ++i) {
        const TarskiExplainEntry *e = &set->entries[i];
        fputs("    {\n", fp);
        fprintf(fp, "      \"step\": %u,\n", e->step);
        fputs("      \"name\": ", fp);
        write_json_str(fp, e->name);
        fputs(",\n      \"trust_tag\": ", fp);
        write_json_str(fp, TARSKI_EXPLAIN_TRUST_TAG);
        fputs(",\n      \"level_1_first_principles\": ", fp);
        write_json_str(fp, e->level_1_first_principles);
        fputs(",\n      \"level_2_conceptual\": ", fp);
        write_json_str(fp, e->level_2_conceptual);
        fputs(",\n      \"level_3_formal\": ", fp);
        write_json_str(fp, e->level_3_formal);
        fputs((i + 1u < set->count) ? "\n    },\n" : "\n    }\n", fp);
    }

    fputs("  ]\n}\n", fp);
    bool ok = !ferror(fp);
    if (fclose(fp) != 0) ok = false;
    return ok;
}

static bool run_external_explain_cmd(const char *ladder_json_path, const char *out_path, const char *cmd) {
    char full_cmd[2048];
    int n = snprintf(full_cmd, sizeof(full_cmd), "%s < '%s' > '%s'", cmd, ladder_json_path, out_path);
    if (n <= 0 || (size_t)n >= sizeof(full_cmd)) return false;
    int rc = system(full_cmd);
    if (rc != 0) return false;

    /* Reload and re-stamp mandatory UNVERIFIED_AI_EXPLANATION trust envelope. */
    TarskiExplainSet parsed;
    tarski_explain_init(&parsed);
    if (!tarski_explain_load_file(&parsed, out_path)) {
        tarski_explain_destroy(&parsed);
        return false;
    }
    if (parsed.generator[0] == '\0') {
        snprintf(parsed.generator, sizeof(parsed.generator), "external-cmd");
    }
    bool ok = write_explain_json(&parsed, out_path);
    tarski_explain_destroy(&parsed);
    return ok;
}

bool tarski_explain_generate_file(
    const char *ladder_json_path,
    const char *out_path,
    const char *external_cmd
) {
    if (!ladder_json_path || !out_path) return false;
    if (external_cmd && external_cmd[0] != '\0') {
        return run_external_explain_cmd(ladder_json_path, out_path, external_cmd);
    }

    size_t len = 0u;
    char *buf = read_whole_file(ladder_json_path, &len);
    if (!buf) return false;

    TarskiExplainSet set;
    tarski_explain_init(&set);
    snprintf(set.generator, sizeof(set.generator), "tarski-offline-structural-v0.4");

    char *tgt = NULL;
    if (extract_str_in_range(buf, buf + len, "target_theorem", &tgt)) {
        snprintf(set.target_theorem, sizeof(set.target_theorem), "%s", tgt);
        free(tgt);
    }

    const char *steps_val = find_key_in_range(buf, buf + len, "steps");
    if (!steps_val || *steps_val != '[') {
        free(buf);
        tarski_explain_destroy(&set);
        return false;
    }

    const char *p = steps_val + 1;
    bool ok = true;
    while (*p != '\0') {
        p = skip_ws(p);
        if (*p == ']') break;
        if (*p == ',') { p++; continue; }
        if (*p != '{') { ok = false; break; }
        const char *obj_end = find_matching_brace(p);
        if (!obj_end) { ok = false; break; }

        uint32_t step_num = 0u;
        uint32_t tier = 0u;
        uint32_t dep_cnt = 0u;
        char *name = NULL;
        char *kind = NULL;
        char *tier_label = NULL;
        char *sig = NULL;

        (void)extract_u32_in_range(p, obj_end, "step", &step_num);
        (void)extract_u32_in_range(p, obj_end, "tier", &tier);
        (void)extract_u32_in_range(p, obj_end, "dependent_count", &dep_cnt);
        (void)extract_str_in_range(p, obj_end, "name", &name);
        (void)extract_str_in_range(p, obj_end, "kind", &kind);
        (void)extract_str_in_range(p, obj_end, "tier_label", &tier_label);
        (void)extract_str_in_range(p, obj_end, "signature", &sig);

        char prereq_summary[512];
        prereq_summary[0] = '\0';
        uint32_t prereq_cnt = 0u;
        const char *pre_val = find_key_in_range(p, obj_end, "prerequisites");
        if (pre_val && pre_val < obj_end && *pre_val == '[') {
            const char *q = pre_val + 1;
            size_t poff = 0u;
            while (q < obj_end) {
                q = skip_ws(q);
                if (*q == ']') break;
                if (*q == ',') { q++; continue; }
                if (*q != '"') break;
                char *pnm = NULL;
                const char *next = parse_json_string(q, &pnm);
                if (!next) break;
                if (prereq_cnt < 4u && poff + 4u < sizeof(prereq_summary)) {
                    int wn = snprintf(prereq_summary + poff, sizeof(prereq_summary) - poff,
                                      "%s%s", (prereq_cnt > 0u) ? ", " : "", pnm);
                    if (wn > 0) poff += (size_t)wn;
                }
                prereq_cnt++;
                free(pnm);
                q = next;
            }
            if (prereq_cnt > 4u && poff + 16u < sizeof(prereq_summary)) {
                snprintf(prereq_summary + poff, sizeof(prereq_summary) - poff, " (+%u more)", prereq_cnt - 4u);
            }
        }

        const char *nm_s = name ? name : "(unnamed)";
        const char *kd_s = kind ? kind : "decl";
        const char *tl_s = tier_label ? tier_label : "Step";
        const char *sg_s = (sig && sig[0]) ? sig : "(signature unavailable)";

        char l1[1024];
        char l2[1024];
        char l3[1536];

        if (tier == 0u) {
            snprintf(l1, sizeof(l1),
                     "Foundational logical axiom (%s). Accepted without proof at the base of the dependency chain; %u downstream step(s) rely on it.",
                     nm_s, dep_cnt);
        } else if (tier == 1u) {
            snprintf(l1, sizeof(l1),
                     "Domain building block (%s, %s). Defines the vocabulary and structures used to state and prove the target theorem%s%s.",
                     nm_s, kd_s,
                     (prereq_cnt > 0u) ? ", constructed from: " : "",
                     (prereq_cnt > 0u) ? prereq_summary : "");
        } else if (tier == 2u) {
            if (prereq_cnt > 0u) {
                snprintf(l1, sizeof(l1),
                         "Intermediate verified lemma (%s). Combines %u prerequisite(s) (%s) to support %u later step(s).",
                         nm_s, prereq_cnt, prereq_summary, dep_cnt);
            } else {
                snprintf(l1, sizeof(l1),
                         "Intermediate verified lemma (%s). Self-contained step supporting %u later step(s).",
                         nm_s, dep_cnt);
            }
        } else {
            snprintf(l1, sizeof(l1),
                     "Target theorem (%s). Final audited claim synthesized from %u direct prerequisite(s)%s%s%s.",
                     nm_s, prereq_cnt,
                     (prereq_cnt > 0u) ? " (" : "",
                     (prereq_cnt > 0u) ? prereq_summary : "",
                     (prereq_cnt > 0u) ? ")" : "");
        }

        snprintf(l2, sizeof(l2),
                 "Step %u [%s] — Lean %s `%s`. Fan-in: %u prerequisite(s); fan-out: %u dependent step(s) in the pruned proof DAG.",
                 step_num, tl_s, kd_s, nm_s, prereq_cnt, dep_cnt);

        snprintf(l3, sizeof(l3),
                 "%s %s : %s", kd_s, nm_s, sg_s);

        TarskiExplainEntry entry;
        entry.step = step_num;
        entry.name = dup_cstr(nm_s);
        entry.level_1_first_principles = dup_cstr(l1);
        entry.level_2_conceptual = dup_cstr(l2);
        entry.level_3_formal = dup_cstr(l3);

        free(name);
        free(kind);
        free(tier_label);
        free(sig);

        if (!entry.name || !entry.level_1_first_principles ||
            !entry.level_2_conceptual || !entry.level_3_formal ||
            !append_entry(&set, &entry)) {
            free(entry.name);
            free(entry.level_1_first_principles);
            free(entry.level_2_conceptual);
            free(entry.level_3_formal);
            ok = false;
            break;
        }

        p = obj_end + 1;
    }

    free(buf);
    if (ok) {
        ok = write_explain_json(&set, out_path);
    }
    tarski_explain_destroy(&set);
    return ok;
}

bool tarski_explain_load_file(TarskiExplainSet *out, const char *explain_json_path) {
    if (!out || !explain_json_path) return false;
    tarski_explain_init(out);

    size_t len = 0u;
    char *buf = read_whole_file(explain_json_path, &len);
    if (!buf) return false;

    char *gen = NULL;
    if (extract_str_in_range(buf, buf + len, "generator", &gen)) {
        snprintf(out->generator, sizeof(out->generator), "%s", gen);
        free(gen);
    }
    char *tgt = NULL;
    if (extract_str_in_range(buf, buf + len, "target_theorem", &tgt)) {
        snprintf(out->target_theorem, sizeof(out->target_theorem), "%s", tgt);
        free(tgt);
    }
    /* Always enforce canonical untrusted tag regardless of file contents. */
    snprintf(out->trust_tag, sizeof(out->trust_tag), "%s", TARSKI_EXPLAIN_TRUST_TAG);

    const char *arr = find_key_in_range(buf, buf + len, "explanations");
    if (!arr || *arr != '[') {
        free(buf);
        tarski_explain_destroy(out);
        return false;
    }

    const char *p = arr + 1;
    bool ok = true;
    while (*p != '\0') {
        p = skip_ws(p);
        if (*p == ']') break;
        if (*p == ',') { p++; continue; }
        if (*p != '{') { ok = false; break; }
        const char *obj_end = find_matching_brace(p);
        if (!obj_end) { ok = false; break; }

        TarskiExplainEntry e;
        memset(&e, 0, sizeof(e));
        (void)extract_u32_in_range(p, obj_end, "step", &e.step);
        (void)extract_str_in_range(p, obj_end, "name", &e.name);
        (void)extract_str_in_range(p, obj_end, "level_1_first_principles", &e.level_1_first_principles);
        (void)extract_str_in_range(p, obj_end, "level_2_conceptual", &e.level_2_conceptual);
        (void)extract_str_in_range(p, obj_end, "level_3_formal", &e.level_3_formal);

        if (!e.name) e.name = dup_cstr("");
        if (!e.level_1_first_principles) e.level_1_first_principles = dup_cstr("");
        if (!e.level_2_conceptual) e.level_2_conceptual = dup_cstr("");
        if (!e.level_3_formal) e.level_3_formal = dup_cstr("");

        if (!e.name || !e.level_1_first_principles || !e.level_2_conceptual || !e.level_3_formal ||
            !append_entry(out, &e)) {
            free(e.name);
            free(e.level_1_first_principles);
            free(e.level_2_conceptual);
            free(e.level_3_formal);
            ok = false;
            break;
        }
        p = obj_end + 1;
    }

    free(buf);
    if (!ok) tarski_explain_destroy(out);
    return ok;
}
EOF