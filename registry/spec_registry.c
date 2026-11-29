#include "registry/spec_registry.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct RegCursor {
    const char *cur;
    const char *end;
} RegCursor;

const char *tarski_spec_status_str(TarskiSpecStatus status) {
    switch (status) {
        case TARSKI_SPEC_MATCH:    return "SPEC_MATCH";
        case TARSKI_SPEC_MISMATCH: return "SPEC_MISMATCH";
        case TARSKI_SPEC_NONE:     return "SPEC_NONE";
        default:                   return "SPEC_UNKNOWN";
    }
}

void tarski_spec_registry_init(TarskiSpecRegistry *reg) {
    if (reg) {
        memset(reg, 0, sizeof(*reg));
    }
}

void tarski_spec_registry_destroy(TarskiSpecRegistry *reg) {
    if (!reg) {
        return;
    }
    free(reg->entries);
    memset(reg, 0, sizeof(*reg));
}

static void skip_ws(RegCursor *c) {
    while (c->cur < c->end) {
        char ch = *c->cur;
        if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') {
            c->cur++;
        } else {
            break;
        }
    }
}

static bool consume_char(RegCursor *c, char expected) {
    skip_ws(c);
    if (c->cur < c->end && *c->cur == expected) {
        c->cur++;
        return true;
    }
    return false;
}

static bool parse_json_string_into(RegCursor *c, char *dst, size_t dst_cap) {
    skip_ws(c);
    if (c->cur >= c->end || *c->cur != '"') {
        return false;
    }
    c->cur++;
    size_t out_len = 0u;
    while (c->cur < c->end) {
        char ch = *c->cur++;
        if (ch == '\\') {
            if (c->cur >= c->end) {
                return false;
            }
            char esc = *c->cur++;
            char decoded = esc;
            if (esc == 'n') decoded = '\n';
            else if (esc == 'r') decoded = '\r';
            else if (esc == 't') decoded = '\t';
            if (dst && dst_cap > 0u && out_len + 1u < dst_cap) {
                dst[out_len++] = decoded;
            }
            continue;
        }
        if (ch == '"') {
            if (dst && dst_cap > 0u) {
                dst[out_len] = '\0';
            }
            return true;
        }
        if (dst && dst_cap > 0u && out_len + 1u < dst_cap) {
            dst[out_len++] = ch;
        }
    }
    return false;
}

static bool skip_json_value(RegCursor *c, int depth) {
    if (depth > 32) {
        return false;
    }
    skip_ws(c);
    if (c->cur >= c->end) {
        return false;
    }
    char ch = *c->cur;
    if (ch == '"') {
        return parse_json_string_into(c, NULL, 0u);
    }
    if (ch == '{') {
        c->cur++;
        skip_ws(c);
        if (c->cur < c->end && *c->cur == '}') {
            c->cur++;
            return true;
        }
        for (;;) {
            if (!parse_json_string_into(c, NULL, 0u) ||
                !consume_char(c, ':') ||
                !skip_json_value(c, depth + 1)) {
                return false;
            }
            skip_ws(c);
            if (c->cur < c->end && *c->cur == ',') {
                c->cur++;
                continue;
            }
            return consume_char(c, '}');
        }
    }
    if (ch == '[') {
        c->cur++;
        skip_ws(c);
        if (c->cur < c->end && *c->cur == ']') {
            c->cur++;
            return true;
        }
        for (;;) {
            if (!skip_json_value(c, depth + 1)) {
                return false;
            }
            skip_ws(c);
            if (c->cur < c->end && *c->cur == ',') {
                c->cur++;
                continue;
            }
            return consume_char(c, ']');
        }
    }
    const char *start = c->cur;
    while (c->cur < c->end) {
        char d = *c->cur;
        if (d == ',' || d == '}' || d == ']' || d == ' ' || d == '\t' || d == '\r' || d == '\n') {
            break;
        }
        c->cur++;
    }
    return c->cur > start;
}

static bool reg_push_entry(TarskiSpecRegistry *reg, const TarskiSpecEntry *entry) {
    if (reg->count >= TARSKI_MAX_SPECS) {
        return false;
    }
    if (reg->count == reg->cap) {
        uint32_t new_cap = (reg->cap == 0u) ? 16u : (reg->cap * 2u);
        TarskiSpecEntry *p = (TarskiSpecEntry *)realloc(
            reg->entries, (size_t)new_cap * sizeof(TarskiSpecEntry));
        if (!p) {
            return false;
        }
        reg->entries = p;
        reg->cap = new_cap;
    }
    reg->entries[reg->count++] = *entry;
    return true;
}

static bool parse_spec_entry(RegCursor *c, TarskiSpecEntry *out) {
    memset(out, 0, sizeof(*out));
    if (!consume_char(c, '{')) {
        return false;
    }
    skip_ws(c);
    if (c->cur < c->end && *c->cur == '}') {
        c->cur++;
        return true;
    }
    for (;;) {
        char key[64];
        if (!parse_json_string_into(c, key, sizeof(key)) || !consume_char(c, ':')) {
            return false;
        }
        if (strcmp(key, "name") == 0 || strcmp(key, "target") == 0) {
            if (!parse_json_string_into(c, out->name, sizeof(out->name))) return false;
        } else if (strcmp(key, "type_sha256") == 0) {
            if (!parse_json_string_into(c, out->type_sha256, sizeof(out->type_sha256))) return false;
        } else if (strcmp(key, "spec_sha256") == 0) {
            if (!parse_json_string_into(c, out->spec_sha256, sizeof(out->spec_sha256))) return false;
        } else if (strcmp(key, "description") == 0) {
            if (!parse_json_string_into(c, out->description, sizeof(out->description))) return false;
        } else {
            if (!skip_json_value(c, 1)) return false;
        }

        skip_ws(c);
        if (c->cur < c->end && *c->cur == ',') {
            c->cur++;
            continue;
        }
        return consume_char(c, '}');
    }
}

bool tarski_spec_registry_load_buffer(TarskiSpecRegistry *reg, const char *buf, size_t len) {
    if (!reg || (!buf && len > 0u)) {
        return false;
    }
    RegCursor c = { buf, buf + len };
    if (!consume_char(&c, '{')) {
        return false;
    }
    skip_ws(&c);
    if (c.cur < c.end && *c.cur == '}') {
        return true;
    }
    for (;;) {
        char key[64];
        if (!parse_json_string_into(&c, key, sizeof(key)) || !consume_char(&c, ':')) {
            return false;
        }
        if (strcmp(key, "specs") == 0) {
            if (!consume_char(&c, '[')) {
                return false;
            }
            skip_ws(&c);
            if (c.cur < c.end && *c.cur == ']') {
                c.cur++;
            } else {
                for (;;) {
                    TarskiSpecEntry e;
                    if (!parse_spec_entry(&c, &e)) {
                        return false;
                    }
                    if (e.name[0] != '\0' && !reg_push_entry(reg, &e)) {
                        return false;
                    }
                    skip_ws(&c);
                    if (c.cur < c.end && *c.cur == ',') {
                        c.cur++;
                        continue;
                    }
                    if (!consume_char(&c, ']')) {
                        return false;
                    }
                    break;
                }
            }
        } else {
            if (!skip_json_value(&c, 1)) {
                return false;
            }
        }
        skip_ws(&c);
        if (c.cur < c.end && *c.cur == ',') {
            c.cur++;
            continue;
        }
        return consume_char(&c, '}');
    }
}

bool tarski_spec_registry_load_file(TarskiSpecRegistry *reg, const char *path) {
    if (!reg || !path) {
        return false;
    }
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        return false;
    }
    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return false;
    }
    long sz = ftell(fp);
    if (sz < 0 || sz > 16L * 1024L * 1024L) {
        fclose(fp);
        return false;
    }
    rewind(fp);
    char *buf = (char *)malloc((size_t)sz + 1u);
    if (!buf) {
        fclose(fp);
        return false;
    }
    size_t n = (sz > 0) ? fread(buf, 1u, (size_t)sz, fp) : 0u;
    fclose(fp);
    buf[n] = '\0';

    bool ok = tarski_spec_registry_load_buffer(reg, buf, n);
    free(buf);
    return ok;
}

bool tarski_spec_registry_upsert(TarskiSpecRegistry *reg, const TarskiSpecEntry *entry) {
    if (!reg || !entry || entry->name[0] == '\0') {
        return false;
    }
    for (uint32_t i = 0u; i < reg->count; ++i) {
        if (strcmp(reg->entries[i].name, entry->name) == 0) {
            reg->entries[i] = *entry;
            return true;
        }
    }
    return reg_push_entry(reg, entry);
}

static void write_reg_json_str(FILE *fp, const char *s) {
    fputc('"', fp);
    if (s) {
        for (const unsigned char *p = (const unsigned char *)s; *p != '\0'; ++p) {
            unsigned char ch = *p;
            switch (ch) {
                case '"':  fputs("\\\"", fp); break;
                case '\\': fputs("\\\\", fp); break;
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

bool tarski_spec_registry_write_file(const TarskiSpecRegistry *reg, const char *path) {
    if (!reg || !path) {
        return false;
    }
    FILE *fp = fopen(path, "wb");
    if (!fp) {
        return false;
    }
    fputs("{\n  \"specs\": [\n", fp);
    for (uint32_t i = 0u; i < reg->count; ++i) {
        const TarskiSpecEntry *e = &reg->entries[i];
        fputs("    {\n      \"name\": ", fp);
        write_reg_json_str(fp, e->name);
        fputs(",\n      \"type_sha256\": ", fp);
        write_reg_json_str(fp, e->type_sha256);
        fputs(",\n      \"spec_sha256\": ", fp);
        write_reg_json_str(fp, e->spec_sha256);
        fputs(",\n      \"description\": ", fp);
        write_reg_json_str(fp, e->description);
        fprintf(fp, "\n    }%s\n", (i + 1u < reg->count) ? "," : "");
    }
    fputs("  ]\n}\n", fp);
    bool ok = !ferror(fp);
    if (fclose(fp) != 0) {
        ok = false;
    }
    return ok;
}

typedef struct DefSortItem {
    uint32_t node_id;
    const char *name;
} DefSortItem;

static int cmp_def_sort_item(const void *a, const void *b) {
    const DefSortItem *da = (const DefSortItem *)a;
    const DefSortItem *db = (const DefSortItem *)b;
    return strcmp(da->name ? da->name : "", db->name ? db->name : "");
}

bool tarski_spec_compute_fingerprints(
    const TarskiDag *dag,
    const TarskiAuditResult *audit,
    char out_type_hex[TARSKI_SHA256_HEX_SIZE],
    char out_spec_hex[TARSKI_SHA256_HEX_SIZE]
) {
    if (!dag || !audit || !audit->target_found || !dag->node_type_hash || !dag->node_val_hash) {
        return false;
    }

    uint32_t tid = audit->target_node;
    tarski_sha256_to_hex(dag->node_type_hash[tid], out_type_hex);

    TarskiSha256Ctx ctx;
    tarski_sha256_init(&ctx);

    const char *domain = "TARSKI_SPEC_V1";
    tarski_sha256_update(&ctx, domain, strlen(domain) + 1u);

    const char *tname = tarski_dag_node_name(dag, tid);
    if (tname) {
        tarski_sha256_update(&ctx, tname, strlen(tname) + 1u);
    }
    tarski_sha256_update(&ctx, dag->node_type_hash[tid], TARSKI_SHA256_DIGEST_SIZE);

    if (audit->custom_def_count > 0u) {
        DefSortItem *items = (DefSortItem *)malloc(
            (size_t)audit->custom_def_count * sizeof(DefSortItem));
        if (!items) {
            return false;
        }
        for (uint32_t i = 0u; i < audit->custom_def_count; ++i) {
            uint32_t did = audit->custom_defs[i];
            items[i].node_id = did;
            items[i].name = tarski_dag_node_name(dag, did);
        }
        qsort(items, (size_t)audit->custom_def_count, sizeof(DefSortItem), cmp_def_sort_item);

        for (uint32_t i = 0u; i < audit->custom_def_count; ++i) {
            uint32_t did = items[i].node_id;
            const char *dname = items[i].name ? items[i].name : "";
            tarski_sha256_update(&ctx, dname, strlen(dname) + 1u);
            tarski_sha256_update(&ctx, dag->node_type_hash[did], TARSKI_SHA256_DIGEST_SIZE);
            tarski_sha256_update(&ctx, dag->node_val_hash[did], TARSKI_SHA256_DIGEST_SIZE);
        }
        free(items);
    }

    uint8_t spec_digest[TARSKI_SHA256_DIGEST_SIZE];
    tarski_sha256_final(&ctx, spec_digest);
    tarski_sha256_to_hex(spec_digest, out_spec_hex);
    return true;
}

void tarski_spec_verify(
    const TarskiSpecRegistry *reg,
    const TarskiDag *dag,
    const TarskiAuditResult *audit,
    TarskiSpecCheckResult *out
) {
    if (!out) {
        return;
    }
    memset(out, 0, sizeof(*out));
    out->status = TARSKI_SPEC_NONE;

    if (!dag || !audit || !audit->target_found) {
        snprintf(out->reason, sizeof(out->reason), "target not found in DAG");
        return;
    }

    if (!tarski_spec_compute_fingerprints(dag, audit, out->actual_type_sha256, out->actual_spec_sha256)) {
        snprintf(out->reason, sizeof(out->reason), "failed to compute structural AST fingerprints");
        return;
    }

    if (!reg || reg->count == 0u) {
        snprintf(out->reason, sizeof(out->reason), "no canonical spec registry provided");
        return;
    }

    const char *tname = tarski_dag_node_name(dag, audit->target_node);
    if (!tname) {
        return;
    }

    const TarskiSpecEntry *matched = NULL;
    for (uint32_t i = 0u; i < reg->count; ++i) {
        if (strcmp(reg->entries[i].name, tname) == 0) {
            matched = &reg->entries[i];
            break;
        }
    }

    if (!matched) {
        snprintf(out->reason, sizeof(out->reason), "target not listed in canonical spec registry");
        return;
    }

    out->in_registry = true;
    snprintf(out->expected_type_sha256, sizeof(out->expected_type_sha256), "%s", matched->type_sha256);
    snprintf(out->expected_spec_sha256, sizeof(out->expected_spec_sha256), "%s", matched->spec_sha256);

    out->statement_match = (matched->type_sha256[0] == '\0') ||
                           (strcmp(out->actual_type_sha256, matched->type_sha256) == 0);
    out->defs_match = (matched->spec_sha256[0] == '\0') ||
                      (strcmp(out->actual_spec_sha256, matched->spec_sha256) == 0);

    if (out->statement_match && out->defs_match) {
        out->status = TARSKI_SPEC_MATCH;
        snprintf(out->reason, sizeof(out->reason), "statement and custom definitions match canonical spec");
    } else if (!out->statement_match) {
        out->status = TARSKI_SPEC_MISMATCH;
        snprintf(out->reason, sizeof(out->reason), "STATEMENT SPOOFED: target type AST hash does not match canonical spec");
    } else {
        out->status = TARSKI_SPEC_MISMATCH;
        snprintf(out->reason, sizeof(out->reason), "DEFINITION SPOOFED: custom definition AST hash does not match canonical spec");
    }
}