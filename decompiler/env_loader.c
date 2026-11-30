#define _POSIX_C_SOURCE 200809L

#include "decompiler/env_loader.h"

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

typedef struct Scan {
    const char *cur;
    const char *end;
} Scan;

static inline void sc_ws(Scan *s) {
    while (s->cur < s->end) {
        unsigned char c = (unsigned char)*s->cur;
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') s->cur++;
        else break;
    }
}

static inline bool sc_ch(Scan *s, char ch) {
    sc_ws(s);
    if (s->cur < s->end && *s->cur == ch) { s->cur++; return true; }
    return false;
}

static inline bool sc_u64(Scan *s, uint64_t *out) {
    sc_ws(s);
    if (s->cur >= s->end) return false;
    unsigned char d = (unsigned char)(*s->cur - '0');
    if (d > 9u) return false;
    uint64_t v = d;
    s->cur++;
    while (s->cur < s->end) {
        d = (unsigned char)(*s->cur - '0');
        if (d > 9u) break;
        v = v * 10u + d;
        s->cur++;
    }
    *out = v;
    return true;
}

static inline bool sc_u32(Scan *s, uint32_t *out) {
    uint64_t v = 0u;
    if (!sc_u64(s, &v) || v > UINT32_MAX) return false;
    *out = (uint32_t)v;
    return true;
}

static inline bool sc_str(Scan *s, const char **out_ptr, size_t *out_len) {
    sc_ws(s);
    if (s->cur >= s->end || *s->cur != '"') return false;
    s->cur++;
    const char *start = s->cur;
    while (s->cur < s->end) {
        char c = *s->cur;
        if (c == '"') {
            *out_ptr = start;
            *out_len = (size_t)(s->cur - start);
            s->cur++;
            return true;
        }
        if (c == '\\') {
            s->cur++;
            if (s->cur >= s->end) return false;
        }
        s->cur++;
    }
    return false;
}

static inline bool sl_eq(const char *p, size_t n, const char *lit) {
    size_t ln = strlen(lit);
    return n == ln && memcmp(p, lit, n) == 0;
}

static bool sc_skip(Scan *s, int depth) {
    if (depth > 64) return false;
    sc_ws(s);
    if (s->cur >= s->end) return false;
    char c = *s->cur;
    if (c == '"') {
        const char *p; size_t n;
        return sc_str(s, &p, &n);
    }
    if (c == '{') {
        s->cur++;
        if (sc_ch(s, '}')) return true;
        for (;;) {
            const char *k; size_t kn;
            if (!sc_str(s, &k, &kn) || !sc_ch(s, ':') || !sc_skip(s, depth + 1)) return false;
            if (sc_ch(s, ',')) continue;
            return sc_ch(s, '}');
        }
    }
    if (c == '[') {
        s->cur++;
        if (sc_ch(s, ']')) return true;
        for (;;) {
            if (!sc_skip(s, depth + 1)) return false;
            if (sc_ch(s, ',')) continue;
            return sc_ch(s, ']');
        }
    }
    while (s->cur < s->end) {
        char ch = *s->cur;
        if (ch == ',' || ch == '}' || ch == ']' || ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') break;
        s->cur++;
    }
    return true;
}

static bool ensure_name_cap(TarskiEnv *env, uint32_t id) {
    if (id < env->name_cap) return true;
    uint32_t nc = (env->name_cap == 0u) ? 512u : env->name_cap;
    while (nc <= id) {
        if (nc > UINT32_MAX / 2u) return false;
        nc *= 2u;
    }
    uint32_t *pre = (uint32_t *)realloc(env->name_pre, (size_t)nc * sizeof(uint32_t));
    if (!pre) return false;
    env->name_pre = pre;

    const char **pt = (const char **)realloc((void *)env->name_part, (size_t)nc * sizeof(const char *));
    if (!pt) return false;
    env->name_part = pt;

    uint32_t *pl = (uint32_t *)realloc(env->name_part_len, (size_t)nc * sizeof(uint32_t));
    if (!pl) return false;
    env->name_part_len = pl;

    uint8_t *pr = (uint8_t *)realloc(env->name_present, (size_t)nc * sizeof(uint8_t));
    if (!pr) return false;
    env->name_present = pr;

    TarskiLineSpan *sp = (TarskiLineSpan *)realloc(env->name_span, (size_t)nc * sizeof(TarskiLineSpan));
    if (!sp) return false;
    env->name_span = sp;

    uint32_t *nd = (uint32_t *)realloc(env->name_to_decl, (size_t)nc * sizeof(uint32_t));
    if (!nd) return false;
    env->name_to_decl = nd;

    size_t add = (size_t)(nc - env->name_cap);
    memset(env->name_pre + env->name_cap, 0, add * sizeof(uint32_t));
    memset((void *)(env->name_part + env->name_cap), 0, add * sizeof(const char *));
    memset(env->name_part_len + env->name_cap, 0, add * sizeof(uint32_t));
    memset(env->name_present + env->name_cap, 0, add * sizeof(uint8_t));
    memset(env->name_span + env->name_cap, 0, add * sizeof(TarskiLineSpan));
    memset(env->name_to_decl + env->name_cap, 0xFF, add * sizeof(uint32_t));
    env->name_cap = nc;
    return true;
}

static bool ensure_level_cap(TarskiEnv *env, uint32_t id) {
    if (id < env->level_cap) return true;
    uint32_t nc = (env->level_cap == 0u) ? 256u : env->level_cap;
    while (nc <= id) {
        if (nc > UINT32_MAX / 2u) return false;
        nc *= 2u;
    }
    uint8_t *lk = (uint8_t *)realloc(env->level_kind, (size_t)nc * sizeof(uint8_t));
    if (!lk) return false;
    env->level_kind = lk;

    uint32_t *c0 = (uint32_t *)realloc(env->level_c0, (size_t)nc * sizeof(uint32_t));
    if (!c0) return false;
    env->level_c0 = c0;

    uint32_t *c1 = (uint32_t *)realloc(env->level_c1, (size_t)nc * sizeof(uint32_t));
    if (!c1) return false;
    env->level_c1 = c1;

    TarskiLineSpan *sp = (TarskiLineSpan *)realloc(env->level_span, (size_t)nc * sizeof(TarskiLineSpan));
    if (!sp) return false;
    env->level_span = sp;

    size_t add = (size_t)(nc - env->level_cap);
    memset(env->level_kind + env->level_cap, 0, add * sizeof(uint8_t));
    memset(env->level_c0 + env->level_cap, 0xFF, add * sizeof(uint32_t));
    memset(env->level_c1 + env->level_cap, 0xFF, add * sizeof(uint32_t));
    memset(env->level_span + env->level_cap, 0, add * sizeof(TarskiLineSpan));
    env->level_cap = nc;
    return true;
}

static bool ensure_expr_cap(TarskiEnv *env, uint32_t id) {
    if (id < env->expr_cap) return true;
    uint32_t nc = (env->expr_cap == 0u) ? 512u : env->expr_cap;
    while (nc <= id) {
        if (nc > UINT32_MAX / 2u) return false;
        nc *= 2u;
    }
    uint8_t *ek = (uint8_t *)realloc(env->expr_kind, (size_t)nc * sizeof(uint8_t));
    if (!ek) return false;
    env->expr_kind = ek;

    uint32_t *en = (uint32_t *)realloc(env->expr_name_id, (size_t)nc * sizeof(uint32_t));
    if (!en) return false;
    env->expr_name_id = en;

    uint32_t *c0 = (uint32_t *)realloc(env->expr_c0, (size_t)nc * sizeof(uint32_t));
    if (!c0) return false;
    env->expr_c0 = c0;

    uint32_t *c1 = (uint32_t *)realloc(env->expr_c1, (size_t)nc * sizeof(uint32_t));
    if (!c1) return false;
    env->expr_c1 = c1;

    uint32_t *c2 = (uint32_t *)realloc(env->expr_c2, (size_t)nc * sizeof(uint32_t));
    if (!c2) return false;
    env->expr_c2 = c2;

    uint8_t *cc = (uint8_t *)realloc(env->expr_child_count, (size_t)nc * sizeof(uint8_t));
    if (!cc) return false;
    env->expr_child_count = cc;

    uint8_t *bi = (uint8_t *)realloc(env->expr_bi, (size_t)nc * sizeof(uint8_t));
    if (!bi) return false;
    env->expr_bi = bi;

    uint32_t *ax = (uint32_t *)realloc(env->expr_aux, (size_t)nc * sizeof(uint32_t));
    if (!ax) return false;
    env->expr_aux = ax;

    const char **lt = (const char **)realloc((void *)env->expr_lit, (size_t)nc * sizeof(const char *));
    if (!lt) return false;
    env->expr_lit = lt;

    uint32_t *ll = (uint32_t *)realloc(env->expr_lit_len, (size_t)nc * sizeof(uint32_t));
    if (!ll) return false;
    env->expr_lit_len = ll;

    TarskiLineSpan *sp = (TarskiLineSpan *)realloc(env->expr_span, (size_t)nc * sizeof(TarskiLineSpan));
    if (!sp) return false;
    env->expr_span = sp;

    size_t add = (size_t)(nc - env->expr_cap);
    memset(env->expr_kind + env->expr_cap, 0, add * sizeof(uint8_t));
    memset(env->expr_name_id + env->expr_cap, 0xFF, add * sizeof(uint32_t));
    memset(env->expr_c0 + env->expr_cap, 0xFF, add * sizeof(uint32_t));
    memset(env->expr_c1 + env->expr_cap, 0xFF, add * sizeof(uint32_t));
    memset(env->expr_c2 + env->expr_cap, 0xFF, add * sizeof(uint32_t));
    memset(env->expr_child_count + env->expr_cap, 0, add * sizeof(uint8_t));
    memset(env->expr_bi + env->expr_cap, 0, add * sizeof(uint8_t));
    memset(env->expr_aux + env->expr_cap, 0, add * sizeof(uint32_t));
    memset((void *)(env->expr_lit + env->expr_cap), 0, add * sizeof(const char *));
    memset(env->expr_lit_len + env->expr_cap, 0, add * sizeof(uint32_t));
    memset(env->expr_span + env->expr_cap, 0, add * sizeof(TarskiLineSpan));
    env->expr_cap = nc;
    return true;
}

static bool push_decl(
    TarskiEnv *env,
    TarskiDeclKind kind,
    uint32_t name_id,
    uint32_t type_expr,
    uint32_t val_expr,
    TarskiLineSpan span
) {
    if (name_id == TARSKI_ID_NONE || name_id >= env->name_cap || !env->name_present[name_id]) {
        return true;
    }
    if (env->decl_count == env->decl_cap) {
        uint32_t nc = (env->decl_cap == 0u) ? 256u : env->decl_cap * 2u;
        uint32_t *dn = (uint32_t *)realloc(env->decl_name_id, (size_t)nc * sizeof(uint32_t));
        if (!dn) return false;
        env->decl_name_id = dn;

        TarskiDeclKind *dk = (TarskiDeclKind *)realloc(env->decl_kind, (size_t)nc * sizeof(TarskiDeclKind));
        if (!dk) return false;
        env->decl_kind = dk;

        uint32_t *dt = (uint32_t *)realloc(env->decl_type_expr, (size_t)nc * sizeof(uint32_t));
        if (!dt) return false;
        env->decl_type_expr = dt;

        uint32_t *dv = (uint32_t *)realloc(env->decl_val_expr, (size_t)nc * sizeof(uint32_t));
        if (!dv) return false;
        env->decl_val_expr = dv;

        TarskiLineSpan *ds = (TarskiLineSpan *)realloc(env->decl_span, (size_t)nc * sizeof(TarskiLineSpan));
        if (!ds) return false;
        env->decl_span = ds;

        env->decl_cap = nc;
    }
    uint32_t idx = env->decl_count++;
    env->decl_name_id[idx] = name_id;
    env->decl_kind[idx] = kind;
    env->decl_type_expr[idx] = type_expr;
    env->decl_val_expr[idx] = val_expr;
    env->decl_span[idx] = span;
    env->name_to_decl[name_id] = idx;
    env->stats.decls_parsed++;
    return true;
}

static bool parse_single_decl_obj(
    Scan *s,
    TarskiEnv *env,
    TarskiDeclKind kind,
    TarskiLineSpan span
) {
    if (!sc_ch(s, '{')) return false;
    uint32_t name_id = TARSKI_ID_NONE;
    uint32_t type_id = TARSKI_ID_NONE;
    uint32_t val_id = TARSKI_ID_NONE;

    if (!sc_ch(s, '}')) {
        for (;;) {
            const char *k; size_t kn;
            if (!sc_str(s, &k, &kn) || !sc_ch(s, ':')) return false;
            if (sl_eq(k, kn, "name")) {
                if (!sc_u32(s, &name_id)) return false;
            } else if (sl_eq(k, kn, "type")) {
                if (!sc_u32(s, &type_id)) return false;
            } else if (sl_eq(k, kn, "value")) {
                if (!sc_u32(s, &val_id)) return false;
            } else if (kind == TARSKI_DECL_INDUCTIVE &&
                       (sl_eq(k, kn, "types") || sl_eq(k, kn, "ctors") || sl_eq(k, kn, "recs"))) {
                sc_ws(s);
                if (s->cur < s->end && *s->cur == '[') {
                    s->cur++;
                    sc_ws(s);
                    if (s->cur < s->end && *s->cur == ']') {
                        s->cur++;
                    } else if (s->cur < s->end && *s->cur == '{') {
                        TarskiDeclKind subk = sl_eq(k, kn, "types") ? TARSKI_DECL_INDUCTIVE
                            : (sl_eq(k, kn, "ctors") ? TARSKI_DECL_CTOR : TARSKI_DECL_REC);
                        for (;;) {
                            if (!parse_single_decl_obj(s, env, subk, span)) return false;
                            if (sc_ch(s, ',')) continue;
                            if (!sc_ch(s, ']')) return false;
                            break;
                        }
                    } else {
                        for (;;) {
                            if (!sc_skip(s, 1)) return false;
                            if (sc_ch(s, ',')) continue;
                            if (!sc_ch(s, ']')) return false;
                            break;
                        }
                    }
                } else {
                    if (!sc_skip(s, 1)) return false;
                }
            } else {
                if (!sc_skip(s, 1)) return false;
            }
            if (sc_ch(s, ',')) continue;
            if (!sc_ch(s, '}')) return false;
            break;
        }
    }

    if (name_id != TARSKI_ID_NONE) {
        return push_decl(env, kind, name_id, type_id, val_id, span);
    }
    return true;
}

static bool parse_line_env(TarskiEnv *env, const char *line, size_t len, TarskiLineSpan span) {
    Scan s = { line, line + len };
    sc_ws(&s);
    if (s.cur >= s.end) return true;
    if (!sc_ch(&s, '{')) return false;
    if (sc_ch(&s, '}')) return true;

    const char *k; size_t kn;
    if (!sc_str(&s, &k, &kn) || !sc_ch(&s, ':')) return false;

    if (kn == 2u && k[0] == 'i' && k[1] == 'e') {
        uint32_t eid = 0u;
        if (!sc_u32(&s, &eid) || !sc_ch(&s, ',')) return false;
        if (!ensure_expr_cap(env, eid)) return false;
        if (eid > env->max_expr_id) env->max_expr_id = eid;

        if (!sc_str(&s, &k, &kn) || !sc_ch(&s, ':')) return false;

        TarskiExprKind ek = TARSKI_EXPR_LEAF;
        uint32_t name_id = TARSKI_ID_NONE;
        uint32_t c0 = TARSKI_ID_NONE, c1 = TARSKI_ID_NONE, c2 = TARSKI_ID_NONE;
        uint8_t cc = 0u, bi = (uint8_t)TARSKI_BI_DEFAULT;
        uint32_t aux = 0u;
        const char *lit = NULL;
        size_t lit_len = 0u;

        if (sl_eq(k, kn, "app")) {
            ek = TARSKI_EXPR_APP;
            if (!sc_ch(&s, '{')) return false;
            for (;;) {
                const char *fk; size_t fkn;
                if (!sc_str(&s, &fk, &fkn) || !sc_ch(&s, ':')) return false;
                if (sl_eq(fk, fkn, "fn")) { if (!sc_u32(&s, &c0)) return false; }
                else if (sl_eq(fk, fkn, "arg")) { if (!sc_u32(&s, &c1)) return false; }
                else { if (!sc_skip(&s, 1)) return false; }
                if (sc_ch(&s, ',')) continue;
                if (!sc_ch(&s, '}')) return false;
                break;
            }
            cc = 2u;
        } else if (sl_eq(k, kn, "const")) {
            ek = TARSKI_EXPR_CONST;
            if (!sc_ch(&s, '{')) return false;
            for (;;) {
                const char *fk; size_t fkn;
                if (!sc_str(&s, &fk, &fkn) || !sc_ch(&s, ':')) return false;
                if (sl_eq(fk, fkn, "name")) { if (!sc_u32(&s, &name_id)) return false; }
                else { if (!sc_skip(&s, 1)) return false; }
                if (sc_ch(&s, ',')) continue;
                if (!sc_ch(&s, '}')) return false;
                break;
            }
        } else if (sl_eq(k, kn, "bvar")) {
            ek = TARSKI_EXPR_BVAR;
            if (!sc_u32(&s, &aux)) return false;
        } else if (sl_eq(k, kn, "sort")) {
            ek = TARSKI_EXPR_SORT;
            if (!sc_u32(&s, &aux)) return false;
        } else if (sl_eq(k, kn, "forallE") || sl_eq(k, kn, "lam")) {
            ek = (k[0] == 'f') ? TARSKI_EXPR_FORALL : TARSKI_EXPR_LAM;
            if (!sc_ch(&s, '{')) return false;
            for (;;) {
                const char *fk; size_t fkn;
                if (!sc_str(&s, &fk, &fkn) || !sc_ch(&s, ':')) return false;
                if (sl_eq(fk, fkn, "name")) { if (!sc_u32(&s, &name_id)) return false; }
                else if (sl_eq(fk, fkn, "type")) { if (!sc_u32(&s, &c0)) return false; }
                else if (sl_eq(fk, fkn, "body")) { if (!sc_u32(&s, &c1)) return false; }
                else if (sl_eq(fk, fkn, "binderInfo")) {
                    const char *bv; size_t bvn;
                    if (!sc_str(&s, &bv, &bvn)) return false;
                    if (sl_eq(bv, bvn, "implicit")) bi = (uint8_t)TARSKI_BI_IMPLICIT;
                    else if (sl_eq(bv, bvn, "strictImplicit")) bi = (uint8_t)TARSKI_BI_STRICT_IMPLICIT;
                    else if (sl_eq(bv, bvn, "instImplicit")) bi = (uint8_t)TARSKI_BI_INST_IMPLICIT;
                } else {
                    if (!sc_skip(&s, 1)) return false;
                }
                if (sc_ch(&s, ',')) continue;
                if (!sc_ch(&s, '}')) return false;
                break;
            }
            cc = 2u;
        } else if (sl_eq(k, kn, "letE")) {
            ek = TARSKI_EXPR_LET;
            if (!sc_ch(&s, '{')) return false;
            for (;;) {
                const char *fk; size_t fkn;
                if (!sc_str(&s, &fk, &fkn) || !sc_ch(&s, ':')) return false;
                if (sl_eq(fk, fkn, "name")) { if (!sc_u32(&s, &name_id)) return false; }
                else if (sl_eq(fk, fkn, "type")) { if (!sc_u32(&s, &c0)) return false; }
                else if (sl_eq(fk, fkn, "value")) { if (!sc_u32(&s, &c1)) return false; }
                else if (sl_eq(fk, fkn, "body")) { if (!sc_u32(&s, &c2)) return false; }
                else { if (!sc_skip(&s, 1)) return false; }
                if (sc_ch(&s, ',')) continue;
                if (!sc_ch(&s, '}')) return false;
                break;
            }
            cc = 3u;
        } else if (sl_eq(k, kn, "proj")) {
            ek = TARSKI_EXPR_PROJ;
            if (!sc_ch(&s, '{')) return false;
            for (;;) {
                const char *fk; size_t fkn;
                if (!sc_str(&s, &fk, &fkn) || !sc_ch(&s, ':')) return false;
                if (sl_eq(fk, fkn, "typeName")) { if (!sc_u32(&s, &name_id)) return false; }
                else if (sl_eq(fk, fkn, "idx")) { if (!sc_u32(&s, &aux)) return false; }
                else if (sl_eq(fk, fkn, "struct")) { if (!sc_u32(&s, &c0)) return false; }
                else { if (!sc_skip(&s, 1)) return false; }
                if (sc_ch(&s, ',')) continue;
                if (!sc_ch(&s, '}')) return false;
                break;
            }
            cc = 1u;
        } else if (sl_eq(k, kn, "mdata")) {
            ek = TARSKI_EXPR_MDATA;
            if (!sc_ch(&s, '{')) return false;
            for (;;) {
                const char *fk; size_t fkn;
                if (!sc_str(&s, &fk, &fkn) || !sc_ch(&s, ':')) return false;
                if (sl_eq(fk, fkn, "expr")) { if (!sc_u32(&s, &c0)) return false; }
                else { if (!sc_skip(&s, 1)) return false; }
                if (sc_ch(&s, ',')) continue;
                if (!sc_ch(&s, '}')) return false;
                break;
            }
            cc = 1u;
        } else if (sl_eq(k, kn, "natVal") || sl_eq(k, kn, "strVal")) {
            ek = (k[0] == 'n') ? TARSKI_EXPR_NATVAL : TARSKI_EXPR_STRVAL;
            /* Zero-copy slice into env->buf (valid for lifetime of TarskiEnv). */
            if (!sc_str(&s, &lit, &lit_len)) return false;
        } else {
            if (!sc_skip(&s, 1)) return false;
        }

        if (!sc_ch(&s, '}')) return false;
        env->expr_kind[eid] = (uint8_t)ek;
        env->expr_name_id[eid] = name_id;
        env->expr_c0[eid] = c0;
        env->expr_c1[eid] = c1;
        env->expr_c2[eid] = c2;
        env->expr_child_count[eid] = cc;
        env->expr_bi[eid] = bi;
        env->expr_aux[eid] = aux;
        env->expr_lit[eid] = lit;
        env->expr_lit_len[eid] = (uint32_t)lit_len;
        env->expr_span[eid] = span;
        env->stats.exprs_parsed++;
        return true;
    }

    if (kn == 2u && k[0] == 'i' && k[1] == 'n') {
        uint32_t nid = 0u;
        if (!sc_u32(&s, &nid) || !sc_ch(&s, ',')) return false;
        if (!ensure_name_cap(env, nid)) return false;
        if (nid > env->max_name_id) env->max_name_id = nid;

        if (!sc_str(&s, &k, &kn) || !sc_ch(&s, ':')) return false;
        uint32_t pre_id = 0u;
        const char *part = "";
        size_t part_len = 0u;

        if (sl_eq(k, kn, "str")) {
            if (!sc_ch(&s, '{')) return false;
            for (;;) {
                const char *fk; size_t fkn;
                if (!sc_str(&s, &fk, &fkn) || !sc_ch(&s, ':')) return false;
                if (sl_eq(fk, fkn, "pre")) { if (!sc_u32(&s, &pre_id)) return false; }
                else if (sl_eq(fk, fkn, "str")) { if (!sc_str(&s, &part, &part_len)) return false; }
                else { if (!sc_skip(&s, 1)) return false; }
                if (sc_ch(&s, ',')) continue;
                if (!sc_ch(&s, '}')) return false;
                break;
            }
        } else if (sl_eq(k, kn, "num")) {
            uint64_t num = 0u;
            if (!sc_ch(&s, '{')) return false;
            for (;;) {
                const char *fk; size_t fkn;
                if (!sc_str(&s, &fk, &fkn) || !sc_ch(&s, ':')) return false;
                if (sl_eq(fk, fkn, "pre")) { if (!sc_u32(&s, &pre_id)) return false; }
                else if (sl_eq(fk, fkn, "i")) { if (!sc_u64(&s, &num)) return false; }
                else { if (!sc_skip(&s, 1)) return false; }
                if (sc_ch(&s, ',')) continue;
                if (!sc_ch(&s, '}')) return false;
                break;
            }
            char nb[32];
            int wn = snprintf(nb, sizeof(nb), "%llu", (unsigned long long)num);
            if (wn <= 0) return false;
            part_len = (size_t)wn;
            part = tarski_arena_strndup(&env->str_arena, nb, part_len);
            if (!part) return false;
        } else {
            if (!sc_skip(&s, 1)) return false;
        }

        if (!sc_ch(&s, '}')) return false;
        env->name_pre[nid] = pre_id;
        env->name_part[nid] = part;
        env->name_part_len[nid] = (uint32_t)part_len;
        env->name_present[nid] = 1u;
        env->name_span[nid] = span;
        env->stats.names_parsed++;
        return true;
    }

    if (kn == 2u && k[0] == 'i' && k[1] == 'l') {
        uint32_t lid = 0u;
        if (!sc_u32(&s, &lid) || !sc_ch(&s, ',')) return false;
        if (!ensure_level_cap(env, lid)) return false;
        if (lid > env->max_level_id) env->max_level_id = lid;

        if (!sc_str(&s, &k, &kn) || !sc_ch(&s, ':')) return false;
        uint8_t lk = (uint8_t)TARSKI_LVL_NONE;
        uint32_t c0 = TARSKI_ID_NONE, c1 = TARSKI_ID_NONE;

        if (sl_eq(k, kn, "succ")) {
            lk = (uint8_t)TARSKI_LVL_SUCC;
            if (!sc_u32(&s, &c0)) return false;
        } else if (sl_eq(k, kn, "param")) {
            lk = (uint8_t)TARSKI_LVL_PARAM;
            if (!sc_u32(&s, &c0)) return false;
        } else if (sl_eq(k, kn, "max") || sl_eq(k, kn, "imax")) {
            lk = (k[0] == 'm') ? (uint8_t)TARSKI_LVL_MAX : (uint8_t)TARSKI_LVL_IMAX;
            if (!sc_ch(&s, '[')) return false;
            if (!sc_u32(&s, &c0) || !sc_ch(&s, ',') || !sc_u32(&s, &c1) || !sc_ch(&s, ']')) return false;
        } else {
            if (!sc_skip(&s, 1)) return false;
        }
        if (!sc_ch(&s, '}')) return false;
        env->level_kind[lid] = lk;
        env->level_c0[lid] = c0;
        env->level_c1[lid] = c1;
        env->level_span[lid] = span;
        return true;
    }

    if (sl_eq(k, kn, "meta")) {
        env->meta_span = span;
        env->has_meta = true;
        return true;
    }

    TarskiDeclKind dk;
    bool is_decl = true;
    if (sl_eq(k, kn, "thm") || sl_eq(k, kn, "theorem")) dk = TARSKI_DECL_THEOREM;
    else if (sl_eq(k, kn, "def")) dk = TARSKI_DECL_DEF;
    else if (sl_eq(k, kn, "axiom")) dk = TARSKI_DECL_AXIOM;
    else if (sl_eq(k, kn, "opaque")) dk = TARSKI_DECL_OPAQUE;
    else if (sl_eq(k, kn, "quot")) dk = TARSKI_DECL_QUOT;
    else if (sl_eq(k, kn, "inductive")) dk = TARSKI_DECL_INDUCTIVE;
    else if (sl_eq(k, kn, "ctor")) dk = TARSKI_DECL_CTOR;
    else if (sl_eq(k, kn, "rec")) dk = TARSKI_DECL_REC;
    else is_decl = false;

    if (is_decl) {
        if (!parse_single_decl_obj(&s, env, dk, span)) return false;
        return sc_ch(&s, '}');
    }
    return true;
}

static bool load_buffer_internal(TarskiEnv *env, const char *buf, size_t len, bool owns_mmap) {
    memset(env, 0, sizeof(*env));
    env->buf = buf;
    env->buf_len = len;
    env->owns_mmap = owns_mmap;
    env->stats.bytes_processed = (uint64_t)len;

    size_t arena_chunk = (len > 1024u * 1024u) ? (1024u * 1024u) : (32u * 1024u);
    if (!tarski_arena_init(&env->str_arena, arena_chunk)) {
        tarski_env_destroy(env);
        return false;
    }

    if (len > 65536u) {
        uint32_t est_exprs = (uint32_t)(len / 72u);
        uint32_t est_names = (uint32_t)(len / 512u);
        uint32_t est_lvls  = (uint32_t)(len / 2048u);
        if (est_exprs > 512u && !ensure_expr_cap(env, est_exprs)) { tarski_env_destroy(env); return false; }
        if (est_names > 512u && !ensure_name_cap(env, est_names)) { tarski_env_destroy(env); return false; }
        if (est_lvls > 256u && !ensure_level_cap(env, est_lvls))  { tarski_env_destroy(env); return false; }
    }

    size_t pos = 0u;
    uint64_t line_no = 0u;
    while (pos < len) {
        const char *ls = buf + pos;
        const char *nl = (const char *)memchr(ls, '\n', len - pos);
        size_t ll = nl ? (size_t)(nl - ls) : (len - pos);
        line_no++;
        env->stats.lines_read++;

        TarskiLineSpan span = { (uint64_t)pos, (uint32_t)ll };
        if (!parse_line_env(env, ls, ll, span)) {
            env->stats.error_line = line_no;
            tarski_env_destroy(env);
            return false;
        }
        pos += ll + (nl ? 1u : 0u);
    }
    return true;
}

bool tarski_env_load_buffer(TarskiEnv *env, const char *buf, size_t len) {
    if (!env || (!buf && len > 0u)) return false;
    return load_buffer_internal(env, buf, len, false);
}

bool tarski_env_load_file(TarskiEnv *env, const char *path) {
    if (!env || !path) return false;
    int fd = open(path, O_RDONLY);
    if (fd < 0) return false;

    struct stat st;
    if (fstat(fd, &st) != 0 || st.st_size < 0) {
        close(fd);
        return false;
    }
    size_t sz = (size_t)st.st_size;
    if (sz == 0u) {
        close(fd);
        return load_buffer_internal(env, "", 0u, false);
    }

    void *mapped = mmap(NULL, sz, PROT_READ, MAP_PRIVATE, fd, 0);
    close(fd);
    if (mapped == MAP_FAILED) return false;
    (void)posix_madvise(mapped, sz, POSIX_MADV_SEQUENTIAL);

    return load_buffer_internal(env, (const char *)mapped, sz, true);
}

void tarski_env_destroy(TarskiEnv *env) {
    if (!env) return;
    if (env->owns_mmap && env->buf && env->buf_len > 0u) {
        munmap((void *)(uintptr_t)env->buf, env->buf_len);
    }
    free(env->name_pre);
    free((void *)env->name_part);
    free(env->name_part_len);
    free(env->name_present);
    free(env->name_span);
    free(env->name_to_decl);
    free(env->level_kind);
    free(env->level_c0);
    free(env->level_c1);
    free(env->level_span);
    free(env->expr_kind);
    free(env->expr_name_id);
    free(env->expr_c0);
    free(env->expr_c1);
    free(env->expr_c2);
    free(env->expr_child_count);
    free(env->expr_bi);
    free(env->expr_aux);
    free((void *)env->expr_lit);
    free(env->expr_lit_len);
    free(env->expr_span);
    free(env->decl_name_id);
    free(env->decl_kind);
    free(env->decl_type_expr);
    free(env->decl_val_expr);
    free(env->decl_span);
    tarski_arena_destroy(&env->str_arena);
    memset(env, 0, sizeof(*env));
}

size_t tarski_env_format_name(const TarskiEnv *env, uint32_t name_id, char *out, size_t cap) {
    if (!env || !out || cap == 0u) return 0u;
    out[0] = '\0';
    if (name_id == 0u || name_id == TARSKI_ID_NONE || name_id >= env->name_cap || !env->name_present[name_id]) {
        return 0u;
    }

    uint32_t chain[64];
    uint32_t depth = 0u;
    uint32_t cur = name_id;
    while (cur != 0u && cur < env->name_cap && env->name_present[cur] && depth < 64u) {
        chain[depth++] = cur;
        uint32_t pre = env->name_pre[cur];
        if (pre == cur) break;
        cur = pre;
    }

    size_t off = 0u;
    for (int i = (int)depth - 1; i >= 0; --i) {
        uint32_t id = chain[i];
        const char *part = env->name_part[id];
        uint32_t plen = env->name_part_len[id];
        if (!part || plen == 0u) continue;
        if (off > 0u) {
            if (off + 1u >= cap) break;
            out[off++] = '.';
        }
        size_t avail = cap - 1u - off;
        size_t copy_n = ((size_t)plen < avail) ? (size_t)plen : avail;
        memcpy(out + off, part, copy_n);
        off += copy_n;
    }
    out[off] = '\0';
    return off;
}