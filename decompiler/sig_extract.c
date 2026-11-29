#include "decompiler/sig_extract.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SIG_MAX_DEPTH   48
#define SIG_MAX_BINDERS 64
#define SIG_MAX_LEN     1024u

typedef struct SigBuilder {
    TarskiIntern intern;
    TarskiArena lit_arena;
    TarskiSymId *name_to_sym;
    uint32_t name_cap;

    uint8_t *expr_kind;
    TarskiSymId *expr_const_sym;
    uint32_t *expr_c0;
    uint32_t *expr_c1;
    uint32_t *expr_c2;
    uint8_t *expr_bi;
    uint32_t *expr_aux;
    const char **expr_lit;
    uint32_t *expr_lit_len;
    uint32_t expr_cap;

    const TarskiDag *dag;
    const uint8_t *want_node;
    uint32_t *node_type_expr;

    char *name_buf;
    size_t name_buf_cap;
    bool oom;
} SigBuilder;

typedef struct PrintBuf {
    char data[SIG_MAX_LEN];
    size_t len;
    bool truncated;
} PrintBuf;

static void pb_puts(PrintBuf *pb, const char *s) {
    if (!s || pb->truncated) return;
    while (*s != '\0') {
        if (pb->len + 4u >= SIG_MAX_LEN) {
            pb->truncated = true;
            memcpy(pb->data + pb->len, "...", 4u);
            pb->len += 3u;
            return;
        }
        pb->data[pb->len++] = *s++;
    }
    pb->data[pb->len] = '\0';
}

static void pb_putn(PrintBuf *pb, const char *s, size_t n) {
    if (!s || pb->truncated) return;
    for (size_t i = 0u; i < n; ++i) {
        if (pb->len + 4u >= SIG_MAX_LEN) {
            pb->truncated = true;
            memcpy(pb->data + pb->len, "...", 4u);
            pb->len += 3u;
            return;
        }
        pb->data[pb->len++] = s[i];
    }
    pb->data[pb->len] = '\0';
}

static void pb_putc(PrintBuf *pb, char ch) {
    pb_putn(pb, &ch, 1u);
}

static bool ensure_name_cap(SigBuilder *b, uint32_t id) {
    if (id < b->name_cap) return true;
    uint32_t nc = (b->name_cap == 0u) ? 256u : b->name_cap;
    while (nc <= id) {
        if (nc > UINT32_MAX / 2u) return false;
        nc *= 2u;
    }
    TarskiSymId *p = (TarskiSymId *)realloc(b->name_to_sym, (size_t)nc * sizeof(TarskiSymId));
    if (!p) return false;
    for (uint32_t i = b->name_cap; i < nc; ++i) p[i] = TARSKI_SYM_INVALID;
    b->name_to_sym = p;
    b->name_cap = nc;
    return true;
}

static bool ensure_expr_cap(SigBuilder *b, uint32_t id) {
    if (id < b->expr_cap) return true;
    uint32_t nc = (b->expr_cap == 0u) ? 256u : b->expr_cap;
    while (nc <= id) {
        if (nc > UINT32_MAX / 2u) return false;
        nc *= 2u;
    }
    uint8_t *ek = (uint8_t *)realloc(b->expr_kind, (size_t)nc * sizeof(uint8_t));
    if (!ek) return false;
    b->expr_kind = ek;

    TarskiSymId *cs = (TarskiSymId *)realloc(b->expr_const_sym, (size_t)nc * sizeof(TarskiSymId));
    if (!cs) return false;
    b->expr_const_sym = cs;

    uint32_t *c0 = (uint32_t *)realloc(b->expr_c0, (size_t)nc * sizeof(uint32_t));
    if (!c0) return false;
    b->expr_c0 = c0;

    uint32_t *c1 = (uint32_t *)realloc(b->expr_c1, (size_t)nc * sizeof(uint32_t));
    if (!c1) return false;
    b->expr_c1 = c1;

    uint32_t *c2 = (uint32_t *)realloc(b->expr_c2, (size_t)nc * sizeof(uint32_t));
    if (!c2) return false;
    b->expr_c2 = c2;

    uint8_t *bi = (uint8_t *)realloc(b->expr_bi, (size_t)nc * sizeof(uint8_t));
    if (!bi) return false;
    b->expr_bi = bi;

    uint32_t *ax = (uint32_t *)realloc(b->expr_aux, (size_t)nc * sizeof(uint32_t));
    if (!ax) return false;
    b->expr_aux = ax;

    const char **lt = (const char **)realloc((void *)b->expr_lit, (size_t)nc * sizeof(const char *));
    if (!lt) return false;
    b->expr_lit = lt;

    uint32_t *ll = (uint32_t *)realloc(b->expr_lit_len, (size_t)nc * sizeof(uint32_t));
    if (!ll) return false;
    b->expr_lit_len = ll;

    for (uint32_t i = b->expr_cap; i < nc; ++i) {
        b->expr_kind[i] = (uint8_t)TARSKI_EXPR_LEAF;
        b->expr_const_sym[i] = TARSKI_SYM_INVALID;
        b->expr_c0[i] = TARSKI_ID_NONE;
        b->expr_c1[i] = TARSKI_ID_NONE;
        b->expr_c2[i] = TARSKI_ID_NONE;
        b->expr_bi[i] = (uint8_t)TARSKI_BI_DEFAULT;
        b->expr_aux[i] = 0u;
        b->expr_lit[i] = NULL;
        b->expr_lit_len[i] = 0u;
    }
    b->expr_cap = nc;
    return true;
}

static bool ensure_name_buf(SigBuilder *b, size_t needed) {
    if (needed <= b->name_buf_cap) return true;
    size_t nc = (b->name_buf_cap == 0u) ? 256u : b->name_buf_cap;
    while (nc < needed) nc *= 2u;
    char *p = (char *)realloc(b->name_buf, nc);
    if (!p) return false;
    b->name_buf = p;
    b->name_buf_cap = nc;
    return true;
}

static bool intern_joined(SigBuilder *b, uint32_t id, uint32_t pre_id, const char *part, size_t part_len) {
    if (!ensure_name_cap(b, id)) return false;
    const char *pre_str = NULL;
    size_t pre_len = 0u;
    if (pre_id != 0u && pre_id < b->name_cap && b->name_to_sym[pre_id] != TARSKI_SYM_INVALID) {
        TarskiSymId ps = b->name_to_sym[pre_id];
        pre_str = tarski_intern_str(&b->intern, ps);
        pre_len = (size_t)tarski_intern_len(&b->intern, ps);
    }
    size_t total = (pre_len > 0u) ? (pre_len + 1u + part_len) : part_len;
    if (!ensure_name_buf(b, total + 1u)) return false;
    size_t off = 0u;
    if (pre_len > 0u) {
        memcpy(b->name_buf, pre_str, pre_len);
        b->name_buf[pre_len] = '.';
        off = pre_len + 1u;
    }
    if (part_len > 0u) memcpy(b->name_buf + off, part, part_len);
    b->name_buf[total] = '\0';

    TarskiSymId sym = tarski_intern_put(&b->intern, b->name_buf, total);
    if (sym == TARSKI_SYM_INVALID) return false;
    b->name_to_sym[id] = sym;
    return true;
}

static bool on_sig_event(const TarskiExportEvent *ev, void *ctx) {
    SigBuilder *b = (SigBuilder *)ctx;
    if (ev->kind == TARSKI_EV_NAME_STR) {
        if (!intern_joined(b, ev->data.name_str.id, ev->data.name_str.pre_id,
                           ev->data.name_str.str, ev->data.name_str.str_len)) {
            b->oom = true;
            return false;
        }
    } else if (ev->kind == TARSKI_EV_NAME_NUM) {
        char nb[32];
        int n = snprintf(nb, sizeof(nb), "%llu", (unsigned long long)ev->data.name_num.num);
        if (n < 0 || !intern_joined(b, ev->data.name_num.id, ev->data.name_num.pre_id, nb, (size_t)n)) {
            b->oom = true;
            return false;
        }
    } else if (ev->kind == TARSKI_EV_EXPR) {
        uint32_t eid = ev->data.expr.id;
        if (!ensure_expr_cap(b, eid)) {
            b->oom = true;
            return false;
        }
        TarskiSymId csym = TARSKI_SYM_INVALID;
        uint32_t cname = ev->data.expr.const_name_id;
        if (cname != TARSKI_ID_NONE && cname < b->name_cap) {
            csym = b->name_to_sym[cname];
        }
        b->expr_kind[eid] = (uint8_t)ev->data.expr.expr_kind;
        b->expr_const_sym[eid] = csym;
        b->expr_c0[eid] = ev->data.expr.children[0];
        b->expr_c1[eid] = ev->data.expr.children[1];
        b->expr_c2[eid] = ev->data.expr.children[2];
        b->expr_bi[eid] = ev->data.expr.binder_info;
        b->expr_aux[eid] = ev->data.expr.aux_idx;
        if (ev->data.expr.lit_str && ev->data.expr.lit_len > 0u) {
            const char *copied = tarski_arena_strndup(&b->lit_arena,
                                                      ev->data.expr.lit_str,
                                                      ev->data.expr.lit_len);
            if (!copied) {
                b->oom = true;
                return false;
            }
            b->expr_lit[eid] = copied;
            b->expr_lit_len[eid] = (uint32_t)ev->data.expr.lit_len;
        } else {
            b->expr_lit[eid] = NULL;
            b->expr_lit_len[eid] = 0u;
        }
    } else if (ev->kind == TARSKI_EV_DECL) {
        uint32_t nid = ev->data.decl.name_id;
        if (nid >= b->name_cap || b->name_to_sym[nid] == TARSKI_SYM_INVALID) return true;
        const char *name = tarski_intern_str(&b->intern, b->name_to_sym[nid]);
        uint32_t node_id = tarski_dag_find_node(b->dag, name);
        if (node_id != TARSKI_ID_NONE && node_id < b->dag->node_count && b->want_node[node_id]) {
            b->node_type_expr[node_id] = ev->data.decl.type_expr_id;
        }
    }
    return true;
}

static bool has_free_bvar(const SigBuilder *b, uint32_t eid, uint32_t target_idx, int depth) {
    if (eid == TARSKI_ID_NONE || eid >= b->expr_cap || depth > SIG_MAX_DEPTH) return false;
    TarskiExprKind ek = (TarskiExprKind)b->expr_kind[eid];
    if (ek == TARSKI_EXPR_BVAR) return b->expr_aux[eid] == target_idx;
    if (ek == TARSKI_EXPR_MDATA || ek == TARSKI_EXPR_PROJ) {
        return has_free_bvar(b, b->expr_c0[eid], target_idx, depth + 1);
    }
    if (ek == TARSKI_EXPR_APP) {
        return has_free_bvar(b, b->expr_c0[eid], target_idx, depth + 1) ||
               has_free_bvar(b, b->expr_c1[eid], target_idx, depth + 1);
    }
    if (ek == TARSKI_EXPR_LAM || ek == TARSKI_EXPR_FORALL) {
        return has_free_bvar(b, b->expr_c0[eid], target_idx, depth + 1) ||
               has_free_bvar(b, b->expr_c1[eid], target_idx + 1u, depth + 1);
    }
    if (ek == TARSKI_EXPR_LET) {
        return has_free_bvar(b, b->expr_c0[eid], target_idx, depth + 1) ||
               has_free_bvar(b, b->expr_c1[eid], target_idx, depth + 1) ||
               has_free_bvar(b, b->expr_c2[eid], target_idx + 1u, depth + 1);
    }
    return false;
}

typedef struct BinderStack {
    const char *names[SIG_MAX_BINDERS];
    uint32_t depth;
} BinderStack;

static const char *expr_const_name(const SigBuilder *b, uint32_t eid) {
    if (eid >= b->expr_cap) return NULL;
    TarskiSymId s = b->expr_const_sym[eid];
    return (s != TARSKI_SYM_INVALID) ? tarski_intern_str(&b->intern, s) : NULL;
}

static uint32_t unwrap_app_spine(const SigBuilder *b, uint32_t eid, uint32_t *args, uint32_t max_args, uint32_t *out_argc) {
    uint32_t rev[16];
    uint32_t cnt = 0u;
    uint32_t cur = eid;
    while (cur != TARSKI_ID_NONE && cur < b->expr_cap && cnt < 16u) {
        TarskiExprKind ek = (TarskiExprKind)b->expr_kind[cur];
        if (ek == TARSKI_EXPR_MDATA) {
            cur = b->expr_c0[cur];
            continue;
        }
        if (ek != TARSKI_EXPR_APP) break;
        rev[cnt++] = b->expr_c1[cur];
        cur = b->expr_c0[cur];
    }
    uint32_t keep = (cnt < max_args) ? cnt : max_args;
    for (uint32_t i = 0u; i < keep; ++i) {
        args[i] = rev[cnt - 1u - i];
    }
    *out_argc = cnt;
    return cur;
}

static void pp_expr(const SigBuilder *b, uint32_t eid, BinderStack *bs, PrintBuf *pb, int prec, int depth);

static void pp_infix(const SigBuilder *b, uint32_t lhs, const char *op, uint32_t rhs, BinderStack *bs, PrintBuf *pb, int prec, int my_prec, int depth) {
    if (prec > my_prec) pb_putc(pb, '(');
    pp_expr(b, lhs, bs, pb, my_prec + 1, depth + 1);
    pb_puts(pb, op);
    pp_expr(b, rhs, bs, pb, my_prec + 1, depth + 1);
    if (prec > my_prec) pb_putc(pb, ')');
}

static void pp_expr(const SigBuilder *b, uint32_t eid, BinderStack *bs, PrintBuf *pb, int prec, int depth) {
    if (pb->truncated) return;
    if (eid == TARSKI_ID_NONE || eid >= b->expr_cap || depth > SIG_MAX_DEPTH) {
        pb_puts(pb, "_");
        return;
    }

    TarskiExprKind ek = (TarskiExprKind)b->expr_kind[eid];
    if (ek == TARSKI_EXPR_MDATA) {
        pp_expr(b, b->expr_c0[eid], bs, pb, prec, depth + 1);
        return;
    }
    if (ek == TARSKI_EXPR_BVAR) {
        uint32_t idx = b->expr_aux[eid];
        if (idx < bs->depth) {
            const char *nm = bs->names[bs->depth - 1u - idx];
            pb_puts(pb, (nm && nm[0] != '\0') ? nm : "_");
        } else {
            char tmp[24];
            snprintf(tmp, sizeof(tmp), "#%u", idx);
            pb_puts(pb, tmp);
        }
        return;
    }
    if (ek == TARSKI_EXPR_SORT) {
        uint32_t lvl = b->expr_aux[eid];
        if (lvl == 0u) pb_puts(pb, "Prop");
        else if (lvl == 1u) pb_puts(pb, "Type");
        else pb_puts(pb, "Type _");
        return;
    }
    if (ek == TARSKI_EXPR_NATVAL) {
        if (b->expr_lit[eid]) pb_putn(pb, b->expr_lit[eid], b->expr_lit_len[eid]);
        else pb_puts(pb, "0");
        return;
    }
    if (ek == TARSKI_EXPR_STRVAL) {
        pb_putc(pb, '"');
        if (b->expr_lit[eid]) pb_putn(pb, b->expr_lit[eid], b->expr_lit_len[eid]);
        pb_putc(pb, '"');
        return;
    }
    if (ek == TARSKI_EXPR_CONST) {
        const char *nm = expr_const_name(b, eid);
        pb_puts(pb, nm ? nm : "?");
        return;
    }
    if (ek == TARSKI_EXPR_PROJ) {
        if (prec > 90) pb_putc(pb, '(');
        pp_expr(b, b->expr_c0[eid], bs, pb, 95, depth + 1);
        char idx_buf[24];
        snprintf(idx_buf, sizeof(idx_buf), ".%u", b->expr_aux[eid] + 1u);
        pb_puts(pb, idx_buf);
        if (prec > 90) pb_putc(pb, ')');
        return;
    }
    if (ek == TARSKI_EXPR_APP) {
        uint32_t args[16];
        uint32_t argc = 0u;
        uint32_t head = unwrap_app_spine(b, eid, args, 16u, &argc);
        if (head < b->expr_cap && (TarskiExprKind)b->expr_kind[head] == TARSKI_EXPR_CONST) {
            const char *hn = expr_const_name(b, head);
            if (hn) {
                if (strcmp(hn, "OfNat.ofNat") == 0 && argc == 3u) {
                    pp_expr(b, args[1], bs, pb, prec, depth + 1);
                    return;
                }
                if (strcmp(hn, "Eq") == 0 && argc == 3u) {
                    pp_infix(b, args[1], " = ", args[2], bs, pb, prec, 50, depth);
                    return;
                }
                if (strcmp(hn, "Ne") == 0 && argc == 3u) {
                    pp_infix(b, args[1], " != ", args[2], bs, pb, prec, 50, depth);
                    return;
                }
                if ((strcmp(hn, "LE.le") == 0 || strcmp(hn, "Nat.le") == 0) && argc >= 2u) {
                    pp_infix(b, args[argc - 2u], " <= ", args[argc - 1u], bs, pb, prec, 50, depth);
                    return;
                }
                if (strcmp(hn, "GE.ge") == 0 && argc >= 2u) {
                    pp_infix(b, args[argc - 2u], " >= ", args[argc - 1u], bs, pb, prec, 50, depth);
                    return;
                }
                if ((strcmp(hn, "LT.lt") == 0 || strcmp(hn, "Nat.lt") == 0) && argc >= 2u) {
                    pp_infix(b, args[argc - 2u], " < ", args[argc - 1u], bs, pb, prec, 50, depth);
                    return;
                }
                if (strcmp(hn, "GT.gt") == 0 && argc >= 2u) {
                    pp_infix(b, args[argc - 2u], " > ", args[argc - 1u], bs, pb, prec, 50, depth);
                    return;
                }
                if (strcmp(hn, "HAdd.hAdd") == 0 && argc == 6u) {
                    pp_infix(b, args[4], " + ", args[5], bs, pb, prec, 65, depth);
                    return;
                }
                if (strcmp(hn, "HSub.hSub") == 0 && argc == 6u) {
                    pp_infix(b, args[4], " - ", args[5], bs, pb, prec, 65, depth);
                    return;
                }
                if (strcmp(hn, "HMul.hMul") == 0 && argc == 6u) {
                    pp_infix(b, args[4], " * ", args[5], bs, pb, prec, 70, depth);
                    return;
                }
                if (strcmp(hn, "HDiv.hDiv") == 0 && argc == 6u) {
                    pp_infix(b, args[4], " / ", args[5], bs, pb, prec, 70, depth);
                    return;
                }
                if (strcmp(hn, "HMod.hMod") == 0 && argc == 6u) {
                    pp_infix(b, args[4], " % ", args[5], bs, pb, prec, 70, depth);
                    return;
                }
                if (strcmp(hn, "And") == 0 && argc == 2u) {
                    pp_infix(b, args[0], " /\\ ", args[1], bs, pb, prec, 35, depth);
                    return;
                }
                if (strcmp(hn, "Or") == 0 && argc == 2u) {
                    pp_infix(b, args[0], " \\/ ", args[1], bs, pb, prec, 30, depth);
                    return;
                }
                if (strcmp(hn, "Iff") == 0 && argc == 2u) {
                    pp_infix(b, args[0], " <-> ", args[1], bs, pb, prec, 20, depth);
                    return;
                }
                if (strcmp(hn, "Not") == 0 && argc == 1u) {
                    if (prec > 40) pb_putc(pb, '(');
                    pb_puts(pb, "!");
                    pp_expr(b, args[0], bs, pb, 41, depth + 1);
                    if (prec > 40) pb_putc(pb, ')');
                    return;
                }
            }
        }
        if (prec > 80) pb_putc(pb, '(');
        pp_expr(b, head, bs, pb, 80, depth + 1);
        uint32_t show = (argc < 16u) ? argc : 16u;
        for (uint32_t i = 0u; i < show; ++i) {
            pb_putc(pb, ' ');
            pp_expr(b, args[i], bs, pb, 85, depth + 1);
        }
        if (prec > 80) pb_putc(pb, ')');
        return;
    }
    if (ek == TARSKI_EXPR_FORALL) {
        const char *bname = expr_const_name(b, eid);
        bool used = has_free_bvar(b, b->expr_c1[eid], 0u, 0);
        TarskiBinderInfo bi = (TarskiBinderInfo)b->expr_bi[eid];
        if (prec > 10) pb_putc(pb, '(');

        if (!used && bi == TARSKI_BI_DEFAULT) {
            pp_expr(b, b->expr_c0[eid], bs, pb, 25, depth + 1);
            pb_puts(pb, " -> ");
        } else {
            char open_ch = (bi == TARSKI_BI_IMPLICIT) ? '{' : (bi == TARSKI_BI_INST_IMPLICIT ? '[' : '(');
            char close_ch = (bi == TARSKI_BI_IMPLICIT) ? '}' : (bi == TARSKI_BI_INST_IMPLICIT ? ']' : ')');
            pb_puts(pb, "forall ");
            pb_putc(pb, open_ch);
            pb_puts(pb, (bname && bname[0] != '\0') ? bname : "_");
            pb_puts(pb, " : ");
            pp_expr(b, b->expr_c0[eid], bs, pb, 0, depth + 1);
            pb_putc(pb, close_ch);
            pb_puts(pb, ", ");
        }

        if (bs->depth < SIG_MAX_BINDERS) {
            bs->names[bs->depth++] = (bname && bname[0] != '\0') ? bname : "_";
            pp_expr(b, b->expr_c1[eid], bs, pb, 10, depth + 1);
            bs->depth--;
        } else {
            pb_puts(pb, "...");
        }
        if (prec > 10) pb_putc(pb, ')');
        return;
    }
    if (ek == TARSKI_EXPR_LAM) {
        const char *bname = expr_const_name(b, eid);
        if (prec > 10) pb_putc(pb, '(');
        pb_puts(pb, "fun ");
        pb_puts(pb, (bname && bname[0] != '\0') ? bname : "_");
        pb_puts(pb, " => ");
        if (bs->depth < SIG_MAX_BINDERS) {
            bs->names[bs->depth++] = (bname && bname[0] != '\0') ? bname : "_";
            pp_expr(b, b->expr_c1[eid], bs, pb, 10, depth + 1);
            bs->depth--;
        } else {
            pb_puts(pb, "...");
        }
        if (prec > 10) pb_putc(pb, ')');
        return;
    }
    pb_puts(pb, "_");
}

bool tarski_sig_table_init(TarskiSigTable *tbl, uint32_t node_count) {
    if (!tbl) return false;
    memset(tbl, 0, sizeof(*tbl));
    if (!tarski_arena_init(&tbl->str_arena, 16u * 1024u)) return false;
    size_t cnt = (node_count > 0u) ? (size_t)node_count : 1u;
    tbl->node_sigs = (const char **)calloc(cnt, sizeof(const char *));
    if (!tbl->node_sigs) {
        tarski_arena_destroy(&tbl->str_arena);
        return false;
    }
    tbl->node_count = node_count;
    return true;
}

void tarski_sig_table_destroy(TarskiSigTable *tbl) {
    if (!tbl) return;
    free((void *)tbl->node_sigs);
    tarski_arena_destroy(&tbl->str_arena);
    memset(tbl, 0, sizeof(*tbl));
}

const char *tarski_sig_get(const TarskiSigTable *tbl, uint32_t node_id) {
    if (!tbl || node_id >= tbl->node_count) return NULL;
    return tbl->node_sigs[node_id];
}

static void builder_free(SigBuilder *b) {
    free(b->name_to_sym);
    free(b->expr_kind);
    free(b->expr_const_sym);
    free(b->expr_c0);
    free(b->expr_c1);
    free(b->expr_c2);
    free(b->expr_bi);
    free(b->expr_aux);
    free((void *)b->expr_lit);
    free(b->expr_lit_len);
    free(b->node_type_expr);
    free(b->name_buf);
    tarski_arena_destroy(&b->lit_arena);
    tarski_intern_destroy(&b->intern);
}

static bool extract_internal(
    TarskiSigTable *tbl,
    const char *path,
    const char *buf,
    size_t len,
    const TarskiDag *dag,
    const uint32_t *target_nodes,
    uint32_t target_count
) {
    if (!tbl || !dag || tbl->node_count < dag->node_count) return false;
    if (target_count == 0u || !target_nodes) return true;

    uint8_t *want = (uint8_t *)calloc((size_t)(dag->node_count > 0u ? dag->node_count : 1u), sizeof(uint8_t));
    uint32_t *type_exprs = (uint32_t *)malloc((size_t)(dag->node_count > 0u ? dag->node_count : 1u) * sizeof(uint32_t));
    if (!want || !type_exprs) {
        free(want);
        free(type_exprs);
        return false;
    }
    memset(type_exprs, 0xFF, (size_t)(dag->node_count > 0u ? dag->node_count : 1u) * sizeof(uint32_t));

    for (uint32_t i = 0u; i < target_count; ++i) {
        if (target_nodes[i] < dag->node_count) want[target_nodes[i]] = 1u;
    }

    SigBuilder b;
    memset(&b, 0, sizeof(b));
    if (!tarski_intern_init(&b.intern, 256u)) {
        free(want);
        free(type_exprs);
        return false;
    }
    if (!tarski_arena_init(&b.lit_arena, 16u * 1024u)) {
        tarski_intern_destroy(&b.intern);
        free(want);
        free(type_exprs);
        return false;
    }
    b.dag = dag;
    b.want_node = want;
    b.node_type_expr = type_exprs;

    TarskiStreamStats stats;
    bool ok = path
        ? tarski_ndjson_parse_file(path, on_sig_event, &b, &stats)
        : tarski_ndjson_parse_buffer(buf, len, on_sig_event, &b, &stats);

    if (ok && !b.oom) {
        for (uint32_t i = 0u; i < target_count; ++i) {
            uint32_t nid = target_nodes[i];
            if (nid < dag->node_count && type_exprs[nid] != TARSKI_ID_NONE && !tbl->node_sigs[nid]) {
                PrintBuf pb;
                memset(&pb, 0, sizeof(pb));
                BinderStack bs;
                memset(&bs, 0, sizeof(bs));
                pp_expr(&b, type_exprs[nid], &bs, &pb, 0, 0);
                tbl->node_sigs[nid] = tarski_arena_strndup(&tbl->str_arena, pb.data, pb.len);
            }
        }
    }

    free(want);
    builder_free(&b);
    return ok && !b.oom;
}

bool tarski_sig_extract_file(TarskiSigTable *tbl, const char *path, const TarskiDag *dag, const uint32_t *target_nodes, uint32_t target_count) {
    return extract_internal(tbl, path, NULL, 0u, dag, target_nodes, target_count);
}

bool tarski_sig_extract_buffer(TarskiSigTable *tbl, const char *buf, size_t len, const TarskiDag *dag, const uint32_t *target_nodes, uint32_t target_count) {
    return extract_internal(tbl, NULL, buf, len, dag, target_nodes, target_count);
}
