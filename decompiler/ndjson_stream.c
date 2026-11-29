#define _POSIX_C_SOURCE 200809L

#include "decompiler/ndjson_stream.h"

#include <fcntl.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#define TARSKI_JSON_MAX_DEPTH 64

typedef struct JsonCursor {
    const char *cur;
    const char *end;
} JsonCursor;

typedef struct JsonSlice {
    const char *ptr;
    size_t len;
} JsonSlice;

static bool slice_eq(JsonSlice s, const char *lit) {
    size_t n = strlen(lit);
    return (s.len == n) && (n == 0 || memcmp(s.ptr, lit, n) == 0);
}

static void skip_ws(JsonCursor *c) {
    while (c->cur < c->end) {
        char ch = *c->cur;
        if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') {
            c->cur++;
        } else {
            break;
        }
    }
}

static bool consume_char(JsonCursor *c, char expected) {
    skip_ws(c);
    if (c->cur < c->end && *c->cur == expected) {
        c->cur++;
        return true;
    }
    return false;
}

static bool parse_string(JsonCursor *c, JsonSlice *out) {
    skip_ws(c);
    if (c->cur >= c->end || *c->cur != '"') {
        return false;
    }
    c->cur++;
    const char *start = c->cur;
    while (c->cur < c->end) {
        char ch = *c->cur;
        if (ch == '\\') {
            c->cur++;
            if (c->cur >= c->end) {
                return false;
            }
            c->cur++;
            continue;
        }
        if (ch == '"') {
            out->ptr = start;
            out->len = (size_t)(c->cur - start);
            c->cur++;
            return true;
        }
        c->cur++;
    }
    return false;
}

static bool parse_u64(JsonCursor *c, uint64_t *out) {
    skip_ws(c);
    if (c->cur >= c->end || *c->cur < '0' || *c->cur > '9') {
        return false;
    }
    uint64_t val = 0u;
    while (c->cur < c->end && *c->cur >= '0' && *c->cur <= '9') {
        uint64_t digit = (uint64_t)(*c->cur - '0');
        if (val > (UINT64_MAX - digit) / 10u) {
            return false;
        }
        val = val * 10u + digit;
        c->cur++;
    }
    *out = val;
    return true;
}

static bool parse_u32(JsonCursor *c, uint32_t *out) {
    uint64_t v = 0u;
    if (!parse_u64(c, &v) || v > UINT32_MAX) {
        return false;
    }
    *out = (uint32_t)v;
    return true;
}

static bool skip_value(JsonCursor *c, int depth) {
    if (depth > TARSKI_JSON_MAX_DEPTH) {
        return false;
    }
    skip_ws(c);
    if (c->cur >= c->end) {
        return false;
    }
    char ch = *c->cur;
    if (ch == '"') {
        JsonSlice dummy;
        return parse_string(c, &dummy);
    }
    if (ch == '{') {
        c->cur++;
        skip_ws(c);
        if (c->cur < c->end && *c->cur == '}') {
            c->cur++;
            return true;
        }
        for (;;) {
            JsonSlice k;
            if (!parse_string(c, &k) || !consume_char(c, ':') || !skip_value(c, depth + 1)) {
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
            if (!skip_value(c, depth + 1)) {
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
    return (c->cur > start);
}

static bool parse_name_str_body(JsonCursor *c, uint32_t *out_pre, JsonSlice *out_str) {
    *out_pre = 0u;
    out_str->ptr = "";
    out_str->len = 0u;
    if (!consume_char(c, '{')) {
        return false;
    }
    skip_ws(c);
    if (c->cur < c->end && *c->cur == '}') {
        c->cur++;
        return true;
    }
    for (;;) {
        JsonSlice k;
        if (!parse_string(c, &k) || !consume_char(c, ':')) {
            return false;
        }
        if (slice_eq(k, "pre")) {
            if (!parse_u32(c, out_pre)) {
                return false;
            }
        } else if (slice_eq(k, "str")) {
            if (!parse_string(c, out_str)) {
                return false;
            }
        } else {
            if (!skip_value(c, 1)) {
                return false;
            }
        }
        skip_ws(c);
        if (c->cur < c->end && *c->cur == ',') {
            c->cur++;
            continue;
        }
        return consume_char(c, '}');
    }
}

static bool parse_name_num_body(JsonCursor *c, uint32_t *out_pre, uint64_t *out_num) {
    *out_pre = 0u;
    *out_num = 0u;
    if (!consume_char(c, '{')) {
        return false;
    }
    skip_ws(c);
    if (c->cur < c->end && *c->cur == '}') {
        c->cur++;
        return true;
    }
    for (;;) {
        JsonSlice k;
        if (!parse_string(c, &k) || !consume_char(c, ':')) {
            return false;
        }
        if (slice_eq(k, "pre")) {
            if (!parse_u32(c, out_pre)) {
                return false;
            }
        } else if (slice_eq(k, "i") || slice_eq(k, "num")) {
            if (!parse_u64(c, out_num)) {
                return false;
            }
        } else {
            if (!skip_value(c, 1)) {
                return false;
            }
        }
        skip_ws(c);
        if (c->cur < c->end && *c->cur == ',') {
            c->cur++;
            continue;
        }
        return consume_char(c, '}');
    }
}

static bool parse_expr_body(JsonCursor *c, TarskiExprKind ek, TarskiExportEvent *ev) {
    ev->data.expr.expr_kind = ek;
    ev->data.expr.const_name_id = TARSKI_ID_NONE;
    ev->data.expr.children[0] = TARSKI_ID_NONE;
    ev->data.expr.children[1] = TARSKI_ID_NONE;
    ev->data.expr.children[2] = TARSKI_ID_NONE;
    ev->data.expr.child_count = 0u;
    ev->data.expr.binder_info = (uint8_t)TARSKI_BI_DEFAULT;
    ev->data.expr.aux_idx = 0u;
    ev->data.expr.lit_str = NULL;
    ev->data.expr.lit_len = 0u;

    if (ek == TARSKI_EXPR_BVAR || ek == TARSKI_EXPR_SORT) {
        return parse_u32(c, &ev->data.expr.aux_idx);
    }
    if (ek == TARSKI_EXPR_NATVAL || ek == TARSKI_EXPR_STRVAL) {
        JsonSlice s;
        if (!parse_string(c, &s)) {
            return false;
        }
        ev->data.expr.lit_str = s.ptr;
        ev->data.expr.lit_len = s.len;
        return true;
    }
    if (ek == TARSKI_EXPR_LEAF) {
        return skip_value(c, 1);
    }

    if (!consume_char(c, '{')) {
        return false;
    }
    skip_ws(c);
    if (c->cur < c->end && *c->cur == '}') {
        c->cur++;
        return true;
    }

    uint32_t c_fn = TARSKI_ID_NONE;
    uint32_t c_arg = TARSKI_ID_NONE;
    uint32_t c_type = TARSKI_ID_NONE;
    uint32_t c_val = TARSKI_ID_NONE;
    uint32_t c_body = TARSKI_ID_NONE;
    uint32_t c_struct = TARSKI_ID_NONE;
    uint32_t c_mexpr = TARSKI_ID_NONE;

    for (;;) {
        JsonSlice k;
        if (!parse_string(c, &k) || !consume_char(c, ':')) {
            return false;
        }
        if ((ek == TARSKI_EXPR_CONST || ek == TARSKI_EXPR_LAM ||
             ek == TARSKI_EXPR_FORALL || ek == TARSKI_EXPR_LET) &&
            slice_eq(k, "name")) {
            if (!parse_u32(c, &ev->data.expr.const_name_id)) {
                return false;
            }
        } else if (ek == TARSKI_EXPR_PROJ && slice_eq(k, "typeName")) {
            if (!parse_u32(c, &ev->data.expr.const_name_id)) {
                return false;
            }
        } else if (ek == TARSKI_EXPR_PROJ && slice_eq(k, "idx")) {
            if (!parse_u32(c, &ev->data.expr.aux_idx)) {
                return false;
            }
        } else if ((ek == TARSKI_EXPR_LAM || ek == TARSKI_EXPR_FORALL) && slice_eq(k, "binderInfo")) {
            JsonSlice bi;
            if (!parse_string(c, &bi)) {
                return false;
            }
            if (slice_eq(bi, "implicit")) ev->data.expr.binder_info = (uint8_t)TARSKI_BI_IMPLICIT;
            else if (slice_eq(bi, "strictImplicit")) ev->data.expr.binder_info = (uint8_t)TARSKI_BI_STRICT_IMPLICIT;
            else if (slice_eq(bi, "instImplicit")) ev->data.expr.binder_info = (uint8_t)TARSKI_BI_INST_IMPLICIT;
            else ev->data.expr.binder_info = (uint8_t)TARSKI_BI_DEFAULT;
        } else if (ek == TARSKI_EXPR_APP && slice_eq(k, "fn")) {
            if (!parse_u32(c, &c_fn)) return false;
        } else if (ek == TARSKI_EXPR_APP && slice_eq(k, "arg")) {
            if (!parse_u32(c, &c_arg)) return false;
        } else if ((ek == TARSKI_EXPR_LAM || ek == TARSKI_EXPR_FORALL || ek == TARSKI_EXPR_LET) &&
                   slice_eq(k, "type")) {
            if (!parse_u32(c, &c_type)) return false;
        } else if ((ek == TARSKI_EXPR_LAM || ek == TARSKI_EXPR_FORALL || ek == TARSKI_EXPR_LET) &&
                   slice_eq(k, "body")) {
            if (!parse_u32(c, &c_body)) return false;
        } else if (ek == TARSKI_EXPR_LET && slice_eq(k, "value")) {
            if (!parse_u32(c, &c_val)) return false;
        } else if (ek == TARSKI_EXPR_PROJ && slice_eq(k, "struct")) {
            if (!parse_u32(c, &c_struct)) return false;
        } else if (ek == TARSKI_EXPR_MDATA && slice_eq(k, "expr")) {
            if (!parse_u32(c, &c_mexpr)) return false;
        } else {
            if (!skip_value(c, 1)) {
                return false;
            }
        }
        skip_ws(c);
        if (c->cur < c->end && *c->cur == ',') {
            c->cur++;
            continue;
        }
        if (!consume_char(c, '}')) {
            return false;
        }
        break;
    }

    if (ek == TARSKI_EXPR_APP) {
        ev->data.expr.children[0] = c_fn;
        ev->data.expr.children[1] = c_arg;
        ev->data.expr.child_count = 2u;
    } else if (ek == TARSKI_EXPR_LAM || ek == TARSKI_EXPR_FORALL) {
        ev->data.expr.children[0] = c_type;
        ev->data.expr.children[1] = c_body;
        ev->data.expr.child_count = 2u;
    } else if (ek == TARSKI_EXPR_LET) {
        ev->data.expr.children[0] = c_type;
        ev->data.expr.children[1] = c_val;
        ev->data.expr.children[2] = c_body;
        ev->data.expr.child_count = 3u;
    } else if (ek == TARSKI_EXPR_PROJ) {
        ev->data.expr.children[0] = c_struct;
        ev->data.expr.child_count = 1u;
    } else if (ek == TARSKI_EXPR_MDATA) {
        ev->data.expr.children[0] = c_mexpr;
        ev->data.expr.child_count = 1u;
    }
    return true;
}

static bool parse_decl_object(
    JsonCursor *c,
    TarskiDeclKind dk,
    uint64_t line_no,
    TarskiEventCallback cb,
    void *user_ctx,
    TarskiStreamStats *stats
);

static bool parse_decl_array_or_skip(
    JsonCursor *c,
    TarskiDeclKind elem_kind,
    uint64_t line_no,
    TarskiEventCallback cb,
    void *user_ctx,
    TarskiStreamStats *stats,
    bool *out_emitted_any
) {
    if (!consume_char(c, '[')) {
        return false;
    }
    skip_ws(c);
    if (c->cur < c->end && *c->cur == ']') {
        c->cur++;
        return true;
    }
    if (c->cur < c->end && *c->cur != '{') {
        for (;;) {
            if (!skip_value(c, 1)) {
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

    for (;;) {
        if (!parse_decl_object(c, elem_kind, line_no, cb, user_ctx, stats)) {
            return false;
        }
        if (out_emitted_any) {
            *out_emitted_any = true;
        }
        skip_ws(c);
        if (c->cur < c->end && *c->cur == ',') {
            c->cur++;
            continue;
        }
        return consume_char(c, ']');
    }
}

static bool parse_decl_object(
    JsonCursor *c,
    TarskiDeclKind dk,
    uint64_t line_no,
    TarskiEventCallback cb,
    void *user_ctx,
    TarskiStreamStats *stats
) {
    TarskiExportEvent ev;
    memset(&ev, 0, sizeof(ev));
    ev.kind = TARSKI_EV_DECL;
    ev.line_no = line_no;
    ev.data.decl.decl_kind = dk;
    ev.data.decl.name_id = TARSKI_ID_NONE;
    ev.data.decl.type_expr_id = TARSKI_ID_NONE;
    ev.data.decl.value_expr_id = TARSKI_ID_NONE;

    if (!consume_char(c, '{')) {
        return false;
    }
    skip_ws(c);
    if (c->cur < c->end && *c->cur == '}') {
        c->cur++;
        return true;
    }

    bool emitted_nested = false;
    for (;;) {
        JsonSlice k;
        if (!parse_string(c, &k) || !consume_char(c, ':')) {
            return false;
        }
        if (slice_eq(k, "name")) {
            if (!parse_u32(c, &ev.data.decl.name_id)) {
                return false;
            }
        } else if (slice_eq(k, "type")) {
            if (!parse_u32(c, &ev.data.decl.type_expr_id)) {
                return false;
            }
        } else if (slice_eq(k, "value")) {
            if (!parse_u32(c, &ev.data.decl.value_expr_id)) {
                return false;
            }
        } else if (dk == TARSKI_DECL_INDUCTIVE && slice_eq(k, "types")) {
            if (!parse_decl_array_or_skip(c, TARSKI_DECL_INDUCTIVE, line_no, cb, user_ctx, stats, &emitted_nested)) {
                return false;
            }
        } else if (dk == TARSKI_DECL_INDUCTIVE && slice_eq(k, "ctors")) {
            if (!parse_decl_array_or_skip(c, TARSKI_DECL_CTOR, line_no, cb, user_ctx, stats, NULL)) {
                return false;
            }
        } else if (dk == TARSKI_DECL_INDUCTIVE && slice_eq(k, "recs")) {
            if (!parse_decl_array_or_skip(c, TARSKI_DECL_REC, line_no, cb, user_ctx, stats, NULL)) {
                return false;
            }
        } else {
            if (!skip_value(c, 1)) {
                return false;
            }
        }

        skip_ws(c);
        if (c->cur < c->end && *c->cur == ',') {
            c->cur++;
            continue;
        }
        if (!consume_char(c, '}')) {
            return false;
        }
        break;
    }

    if (!emitted_nested && ev.data.decl.name_id != TARSKI_ID_NONE) {
        stats->decls_parsed++;
        if (cb && !cb(&ev, user_ctx)) {
            return false;
        }
    }
    return true;
}

static bool parse_line(
    const char *line,
    size_t len,
    uint64_t line_no,
    TarskiEventCallback cb,
    void *user_ctx,
    TarskiStreamStats *stats
) {
    JsonCursor c = { line, line + len };
    skip_ws(&c);
    if (c.cur >= c.end) {
        return true;
    }
    if (!consume_char(&c, '{')) {
        return false;
    }
    skip_ws(&c);
    if (c.cur < c.end && *c.cur == '}') {
        return true;
    }

    bool has_in = false;
    bool has_ie = false;
    uint32_t obj_id = TARSKI_ID_NONE;

    TarskiExportEvent ev;
    memset(&ev, 0, sizeof(ev));
    ev.line_no = line_no;

    for (;;) {
        JsonSlice k;
        if (!parse_string(&c, &k) || !consume_char(&c, ':')) {
            return false;
        }

        if (slice_eq(k, "in")) {
            if (!parse_u32(&c, &obj_id)) {
                return false;
            }
            has_in = true;
        } else if (slice_eq(k, "ie")) {
            if (!parse_u32(&c, &obj_id)) {
                return false;
            }
            has_ie = true;
        } else if (slice_eq(k, "str")) {
            uint32_t pre = 0u;
            JsonSlice s;
            if (!parse_name_str_body(&c, &pre, &s)) {
                return false;
            }
            ev.kind = TARSKI_EV_NAME_STR;
            ev.data.name_str.pre_id = pre;
            ev.data.name_str.str = s.ptr;
            ev.data.name_str.str_len = s.len;
        } else if (slice_eq(k, "num")) {
            uint32_t pre = 0u;
            uint64_t num = 0u;
            if (!parse_name_num_body(&c, &pre, &num)) {
                return false;
            }
            ev.kind = TARSKI_EV_NAME_NUM;
            ev.data.name_num.pre_id = pre;
            ev.data.name_num.num = num;
        } else if (slice_eq(k, "const")) {
            ev.kind = TARSKI_EV_EXPR;
            if (!parse_expr_body(&c, TARSKI_EXPR_CONST, &ev)) return false;
        } else if (slice_eq(k, "app")) {
            ev.kind = TARSKI_EV_EXPR;
            if (!parse_expr_body(&c, TARSKI_EXPR_APP, &ev)) return false;
        } else if (slice_eq(k, "lam")) {
            ev.kind = TARSKI_EV_EXPR;
            if (!parse_expr_body(&c, TARSKI_EXPR_LAM, &ev)) return false;
        } else if (slice_eq(k, "forallE")) {
            ev.kind = TARSKI_EV_EXPR;
            if (!parse_expr_body(&c, TARSKI_EXPR_FORALL, &ev)) return false;
        } else if (slice_eq(k, "letE")) {
            ev.kind = TARSKI_EV_EXPR;
            if (!parse_expr_body(&c, TARSKI_EXPR_LET, &ev)) return false;
        } else if (slice_eq(k, "proj")) {
            ev.kind = TARSKI_EV_EXPR;
            if (!parse_expr_body(&c, TARSKI_EXPR_PROJ, &ev)) return false;
        } else if (slice_eq(k, "mdata")) {
            ev.kind = TARSKI_EV_EXPR;
            if (!parse_expr_body(&c, TARSKI_EXPR_MDATA, &ev)) return false;
        } else if (slice_eq(k, "bvar")) {
            ev.kind = TARSKI_EV_EXPR;
            if (!parse_expr_body(&c, TARSKI_EXPR_BVAR, &ev)) return false;
        } else if (slice_eq(k, "sort")) {
            ev.kind = TARSKI_EV_EXPR;
            if (!parse_expr_body(&c, TARSKI_EXPR_SORT, &ev)) return false;
        } else if (slice_eq(k, "natVal")) {
            ev.kind = TARSKI_EV_EXPR;
            if (!parse_expr_body(&c, TARSKI_EXPR_NATVAL, &ev)) return false;
        } else if (slice_eq(k, "strVal")) {
            ev.kind = TARSKI_EV_EXPR;
            if (!parse_expr_body(&c, TARSKI_EXPR_STRVAL, &ev)) return false;
        } else if (slice_eq(k, "lit")) {
            ev.kind = TARSKI_EV_EXPR;
            if (!parse_expr_body(&c, TARSKI_EXPR_LEAF, &ev)) return false;
        } else if (slice_eq(k, "axiom")) {
            if (!parse_decl_object(&c, TARSKI_DECL_AXIOM, line_no, cb, user_ctx, stats)) return false;
        } else if (slice_eq(k, "thm") || slice_eq(k, "theorem")) {
            if (!parse_decl_object(&c, TARSKI_DECL_THEOREM, line_no, cb, user_ctx, stats)) return false;
        } else if (slice_eq(k, "def")) {
            if (!parse_decl_object(&c, TARSKI_DECL_DEF, line_no, cb, user_ctx, stats)) return false;
        } else if (slice_eq(k, "opaque")) {
            if (!parse_decl_object(&c, TARSKI_DECL_OPAQUE, line_no, cb, user_ctx, stats)) return false;
        } else if (slice_eq(k, "quot")) {
            if (!parse_decl_object(&c, TARSKI_DECL_QUOT, line_no, cb, user_ctx, stats)) return false;
        } else if (slice_eq(k, "inductive")) {
            if (!parse_decl_object(&c, TARSKI_DECL_INDUCTIVE, line_no, cb, user_ctx, stats)) return false;
        } else if (slice_eq(k, "ctor")) {
            if (!parse_decl_object(&c, TARSKI_DECL_CTOR, line_no, cb, user_ctx, stats)) return false;
        } else if (slice_eq(k, "rec")) {
            if (!parse_decl_object(&c, TARSKI_DECL_REC, line_no, cb, user_ctx, stats)) return false;
        } else if (slice_eq(k, "meta")) {
            ev.kind = TARSKI_EV_META;
            if (!skip_value(&c, 1)) return false;
        } else {
            if (!skip_value(&c, 1)) return false;
        }

        skip_ws(&c);
        if (c.cur < c.end && *c.cur == ',') {
            c.cur++;
            continue;
        }
        if (!consume_char(&c, '}')) {
            return false;
        }
        break;
    }

    if (ev.kind == TARSKI_EV_NAME_STR && has_in) {
        ev.data.name_str.id = obj_id;
        stats->names_parsed++;
        return cb ? cb(&ev, user_ctx) : true;
    }
    if (ev.kind == TARSKI_EV_NAME_NUM && has_in) {
        ev.data.name_num.id = obj_id;
        stats->names_parsed++;
        return cb ? cb(&ev, user_ctx) : true;
    }
    if (ev.kind == TARSKI_EV_EXPR && has_ie) {
        ev.data.expr.id = obj_id;
        stats->exprs_parsed++;
        return cb ? cb(&ev, user_ctx) : true;
    }
    if (ev.kind == TARSKI_EV_META) {
        return cb ? cb(&ev, user_ctx) : true;
    }
    return true;
}

bool tarski_ndjson_parse_buffer(
    const char *buf,
    size_t len,
    TarskiEventCallback cb,
    void *user_ctx,
    TarskiStreamStats *out_stats
) {
    if (!buf && len > 0u) {
        return false;
    }

    TarskiStreamStats stats;
    memset(&stats, 0, sizeof(stats));
    stats.bytes_processed = (uint64_t)len;

    size_t pos = 0u;
    uint64_t line_no = 0u;

    while (pos < len) {
        const char *line_start = buf + pos;
        const char *nl = (const char *)memchr(line_start, '\n', len - pos);
        size_t line_len = nl ? (size_t)(nl - line_start) : (len - pos);
        line_no++;
        stats.lines_read++;

        if (!parse_line(line_start, line_len, line_no, cb, user_ctx, &stats)) {
            stats.error_line = line_no;
            if (out_stats) {
                *out_stats = stats;
            }
            return false;
        }

        pos += line_len + (nl ? 1u : 0u);
    }

    if (out_stats) {
        *out_stats = stats;
    }
    return true;
}

bool tarski_ndjson_parse_file(
    const char *path,
    TarskiEventCallback cb,
    void *user_ctx,
    TarskiStreamStats *out_stats
) {
    if (!path) {
        return false;
    }

    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        return false;
    }

    struct stat st;
    if (fstat(fd, &st) != 0 || st.st_size < 0) {
        close(fd);
        return false;
    }

    size_t file_size = (size_t)st.st_size;
    if (file_size == 0u) {
        close(fd);
        if (out_stats) {
            memset(out_stats, 0, sizeof(*out_stats));
        }
        return true;
    }

    void *mapped = mmap(NULL, file_size, PROT_READ, MAP_PRIVATE, fd, 0);
    close(fd);
    if (mapped == MAP_FAILED) {
        return false;
    }

    (void)posix_madvise(mapped, file_size, POSIX_MADV_SEQUENTIAL);

    bool ok = tarski_ndjson_parse_buffer((const char *)mapped, file_size, cb, user_ctx, out_stats);
    munmap(mapped, file_size);
    return ok;
}