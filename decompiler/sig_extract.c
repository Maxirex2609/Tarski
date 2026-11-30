#include "decompiler/sig_extract.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SIG_MAX_DEPTH   48
#define SIG_MAX_BINDERS 64
#define SIG_MAX_LEN     1024u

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

static uint32_t strip_mdata(const TarskiEnv *env, uint32_t eid) {
    int guard = 0;
    while (eid != TARSKI_ID_NONE && eid < env->expr_cap &&
           (TarskiExprKind)env->expr_kind[eid] == TARSKI_EXPR_MDATA && guard++ < 16) {
        eid = env->expr_c0[eid];
    }
    return eid;
}

static bool has_free_bvar(const TarskiEnv *env, uint32_t eid, uint32_t target_idx, int depth) {
    if (eid == TARSKI_ID_NONE || eid >= env->expr_cap || depth > SIG_MAX_DEPTH) return false;
    TarskiExprKind ek = (TarskiExprKind)env->expr_kind[eid];
    if (ek == TARSKI_EXPR_BVAR) return env->expr_aux[eid] == target_idx;
    if (ek == TARSKI_EXPR_MDATA || ek == TARSKI_EXPR_PROJ) {
        return has_free_bvar(env, env->expr_c0[eid], target_idx, depth + 1);
    }
    if (ek == TARSKI_EXPR_APP) {
        return has_free_bvar(env, env->expr_c0[eid], target_idx, depth + 1) ||
               has_free_bvar(env, env->expr_c1[eid], target_idx, depth + 1);
    }
    if (ek == TARSKI_EXPR_LAM || ek == TARSKI_EXPR_FORALL) {
        return has_free_bvar(env, env->expr_c0[eid], target_idx, depth + 1) ||
               has_free_bvar(env, env->expr_c1[eid], target_idx + 1u, depth + 1);
    }
    if (ek == TARSKI_EXPR_LET) {
        return has_free_bvar(env, env->expr_c0[eid], target_idx, depth + 1) ||
               has_free_bvar(env, env->expr_c1[eid], target_idx, depth + 1) ||
               has_free_bvar(env, env->expr_c2[eid], target_idx + 1u, depth + 1);
    }
    return false;
}

typedef struct BinderStack {
    uint32_t name_ids[SIG_MAX_BINDERS];
    uint32_t depth;
} BinderStack;

static uint32_t unwrap_app_spine(const TarskiEnv *env, uint32_t eid, uint32_t *args, uint32_t max_args, uint32_t *out_argc) {
    uint32_t rev[16];
    uint32_t cnt = 0u;
    uint32_t cur = eid;
    while (cur != TARSKI_ID_NONE && cur < env->expr_cap && cnt < 16u) {
        TarskiExprKind ek = (TarskiExprKind)env->expr_kind[cur];
        if (ek == TARSKI_EXPR_MDATA) {
            cur = env->expr_c0[cur];
            continue;
        }
        if (ek != TARSKI_EXPR_APP) break;
        rev[cnt++] = env->expr_c1[cur];
        cur = env->expr_c0[cur];
    }
    uint32_t keep = (cnt < max_args) ? cnt : max_args;
    for (uint32_t i = 0u; i < keep; ++i) {
        args[i] = rev[cnt - 1u - i];
    }
    *out_argc = cnt;
    return cur;
}

static void pp_expr(const TarskiEnv *env, uint32_t eid, BinderStack *bs, PrintBuf *pb, int prec, int depth);

static void pp_infix(const TarskiEnv *env, uint32_t lhs, const char *op, uint32_t rhs, BinderStack *bs, PrintBuf *pb, int prec, int my_prec, int depth) {
    if (prec > my_prec) pb_putc(pb, '(');
    pp_expr(env, lhs, bs, pb, my_prec + 1, depth + 1);
    pb_puts(pb, op);
    pp_expr(env, rhs, bs, pb, my_prec + 1, depth + 1);
    if (prec > my_prec) pb_putc(pb, ')');
}

static void pp_expr(const TarskiEnv *env, uint32_t eid, BinderStack *bs, PrintBuf *pb, int prec, int depth) {
    if (pb->truncated) return;
    if (eid == TARSKI_ID_NONE || eid >= env->expr_cap || depth > SIG_MAX_DEPTH) {
        pb_puts(pb, "_");
        return;
    }

    TarskiExprKind ek = (TarskiExprKind)env->expr_kind[eid];
    if (ek == TARSKI_EXPR_MDATA) {
        pp_expr(env, env->expr_c0[eid], bs, pb, prec, depth + 1);
        return;
    }
    if (ek == TARSKI_EXPR_BVAR) {
        uint32_t idx = env->expr_aux[eid];
        if (idx < bs->depth) {
            char nb[256];
            size_t n = tarski_env_format_name(env, bs->name_ids[bs->depth - 1u - idx], nb, sizeof(nb));
            pb_puts(pb, (n > 0u) ? nb : "_");
        } else {
            char tmp[24];
            snprintf(tmp, sizeof(tmp), "#%u", idx);
            pb_puts(pb, tmp);
        }
        return;
    }
    if (ek == TARSKI_EXPR_SORT) {
        uint32_t lvl = env->expr_aux[eid];
        if (lvl == 0u) pb_puts(pb, "Prop");
        else if (lvl == 1u) pb_puts(pb, "Type");
        else pb_puts(pb, "Type _");
        return;
    }
    if (ek == TARSKI_EXPR_NATVAL) {
        if (env->expr_lit[eid]) pb_putn(pb, env->expr_lit[eid], env->expr_lit_len[eid]);
        else pb_puts(pb, "0");
        return;
    }
    if (ek == TARSKI_EXPR_STRVAL) {
        pb_putc(pb, '"');
        if (env->expr_lit[eid]) pb_putn(pb, env->expr_lit[eid], env->expr_lit_len[eid]);
        pb_putc(pb, '"');
        return;
    }
    if (ek == TARSKI_EXPR_CONST) {
        char nb[256];
        size_t n = tarski_env_format_name(env, env->expr_name_id[eid], nb, sizeof(nb));
        pb_puts(pb, (n > 0u) ? nb : "?");
        return;
    }
    if (ek == TARSKI_EXPR_PROJ) {
        if (prec > 90) pb_putc(pb, '(');
        pp_expr(env, env->expr_c0[eid], bs, pb, 95, depth + 1);
        char idx_buf[24];
        snprintf(idx_buf, sizeof(idx_buf), ".%u", env->expr_aux[eid] + 1u);
        pb_puts(pb, idx_buf);
        if (prec > 90) pb_putc(pb, ')');
        return;
    }
    if (ek == TARSKI_EXPR_APP) {
        uint32_t args[16];
        uint32_t argc = 0u;
        uint32_t head = unwrap_app_spine(env, eid, args, 16u, &argc);
        if (head < env->expr_cap && (TarskiExprKind)env->expr_kind[head] == TARSKI_EXPR_CONST) {
            char hn[256];
            if (tarski_env_format_name(env, env->expr_name_id[head], hn, sizeof(hn)) > 0u) {
                if (strcmp(hn, "OfNat.ofNat") == 0 && argc == 3u) {
                    pp_expr(env, args[1], bs, pb, prec, depth + 1);
                    return;
                }
                if (strcmp(hn, "Exists") == 0 && argc == 2u) {
                    uint32_t pred = strip_mdata(env, args[1]);
                    if (pred != TARSKI_ID_NONE && pred < env->expr_cap &&
                        (TarskiExprKind)env->expr_kind[pred] == TARSKI_EXPR_LAM &&
                        bs->depth < SIG_MAX_BINDERS) {
                        uint32_t bnid = env->expr_name_id[pred];
                        char bname[256];
                        size_t blen = tarski_env_format_name(env, bnid, bname, sizeof(bname));
                        if (prec > 10) pb_putc(pb, '(');
                        pb_puts(pb, "\xE2\x88\x83 "); /* ∃ */
                        pb_puts(pb, (blen > 0u) ? bname : "_");
                        pb_puts(pb, ", ");
                        bs->name_ids[bs->depth++] = bnid;
                        pp_expr(env, env->expr_c1[pred], bs, pb, 10, depth + 1);
                        bs->depth--;
                        if (prec > 10) pb_putc(pb, ')');
                        return;
                    }
                }
                if (strcmp(hn, "Subtype") == 0 && argc == 2u) {
                    uint32_t pred = strip_mdata(env, args[1]);
                    if (pred != TARSKI_ID_NONE && pred < env->expr_cap &&
                        (TarskiExprKind)env->expr_kind[pred] == TARSKI_EXPR_LAM &&
                        bs->depth < SIG_MAX_BINDERS) {
                        uint32_t bnid = env->expr_name_id[pred];
                        char bname[256];
                        size_t blen = tarski_env_format_name(env, bnid, bname, sizeof(bname));
                        pb_putc(pb, '{');
                        pb_puts(pb, (blen > 0u) ? bname : "_");
                        pb_puts(pb, " // ");
                        bs->name_ids[bs->depth++] = bnid;
                        pp_expr(env, env->expr_c1[pred], bs, pb, 0, depth + 1);
                        bs->depth--;
                        pb_putc(pb, '}');
                        return;
                    }
                }
                if (strcmp(hn, "Eq") == 0 && argc == 3u) {
                    pp_infix(env, args[1], " = ", args[2], bs, pb, prec, 50, depth);
                    return;
                }
                if (strcmp(hn, "Ne") == 0 && argc == 3u) {
                    pp_infix(env, args[1], " \xE2\x89\xA0 ", args[2], bs, pb, prec, 50, depth); /* ≠ */
                    return;
                }
                if ((strcmp(hn, "LE.le") == 0 || strcmp(hn, "Nat.le") == 0) && argc >= 2u) {
                    pp_infix(env, args[argc - 2u], " \xE2\x89\xA4 ", args[argc - 1u], bs, pb, prec, 50, depth); /* ≤ */
                    return;
                }
                if (strcmp(hn, "GE.ge") == 0 && argc >= 2u) {
                    pp_infix(env, args[argc - 2u], " \xE2\x89\xA5 ", args[argc - 1u], bs, pb, prec, 50, depth); /* ≥ */
                    return;
                }
                if ((strcmp(hn, "LT.lt") == 0 || strcmp(hn, "Nat.lt") == 0) && argc >= 2u) {
                    pp_infix(env, args[argc - 2u], " < ", args[argc - 1u], bs, pb, prec, 50, depth);
                    return;
                }
                if (strcmp(hn, "GT.gt") == 0 && argc >= 2u) {
                    pp_infix(env, args[argc - 2u], " > ", args[argc - 1u], bs, pb, prec, 50, depth);
                    return;
                }
                if (strcmp(hn, "HAdd.hAdd") == 0 && argc == 6u) {
                    pp_infix(env, args[4], " + ", args[5], bs, pb, prec, 65, depth);
                    return;
                }
                if (strcmp(hn, "HSub.hSub") == 0 && argc == 6u) {
                    pp_infix(env, args[4], " - ", args[5], bs, pb, prec, 65, depth);
                    return;
                }
                if (strcmp(hn, "HMul.hMul") == 0 && argc == 6u) {
                    pp_infix(env, args[4], " * ", args[5], bs, pb, prec, 70, depth);
                    return;
                }
                if (strcmp(hn, "HDiv.hDiv") == 0 && argc == 6u) {
                    pp_infix(env, args[4], " / ", args[5], bs, pb, prec, 70, depth);
                    return;
                }
                if (strcmp(hn, "HMod.hMod") == 0 && argc == 6u) {
                    pp_infix(env, args[4], " % ", args[5], bs, pb, prec, 70, depth);
                    return;
                }
                if (strcmp(hn, "And") == 0 && argc == 2u) {
                    pp_infix(env, args[0], " \xE2\x88\xA7 ", args[1], bs, pb, prec, 35, depth); /* ∧ */
                    return;
                }
                if (strcmp(hn, "Or") == 0 && argc == 2u) {
                    pp_infix(env, args[0], " \xE2\x88\xA8 ", args[1], bs, pb, prec, 30, depth); /* ∨ */
                    return;
                }
                if (strcmp(hn, "Iff") == 0 && argc == 2u) {
                    pp_infix(env, args[0], " \xE2\x86\x94 ", args[1], bs, pb, prec, 20, depth); /* ↔ */
                    return;
                }
                if (strcmp(hn, "Not") == 0 && argc == 1u) {
                    if (prec > 40) pb_putc(pb, '(');
                    pb_puts(pb, "\xC2\xAC"); /* ¬ */
                    pp_expr(env, args[0], bs, pb, 41, depth + 1);
                    if (prec > 40) pb_putc(pb, ')');
                    return;
                }
            }
        }
        if (prec > 80) pb_putc(pb, '(');
        pp_expr(env, head, bs, pb, 80, depth + 1);
        uint32_t show = (argc < 16u) ? argc : 16u;
        for (uint32_t i = 0u; i < show; ++i) {
            pb_putc(pb, ' ');
            pp_expr(env, args[i], bs, pb, 85, depth + 1);
        }
        if (prec > 80) pb_putc(pb, ')');
        return;
    }
    if (ek == TARSKI_EXPR_FORALL) {
        uint32_t bnid = env->expr_name_id[eid];
        bool used = has_free_bvar(env, env->expr_c1[eid], 0u, 0);
        TarskiBinderInfo bi = (TarskiBinderInfo)env->expr_bi[eid];
        if (prec > 10) pb_putc(pb, '(');

        if (!used && bi == TARSKI_BI_DEFAULT) {
            pp_expr(env, env->expr_c0[eid], bs, pb, 25, depth + 1);
            pb_puts(pb, " \xE2\x86\x92 "); /* → */
            if (bs->depth < SIG_MAX_BINDERS) {
                bs->name_ids[bs->depth++] = bnid;
                pp_expr(env, env->expr_c1[eid], bs, pb, 10, depth + 1);
                bs->depth--;
            } else {
                pb_puts(pb, "...");
            }
        } else {
            uint32_t domain_eid = env->expr_c0[eid];
            uint32_t group_names[16];
            uint32_t group_cnt = 0u;
            uint32_t cur = eid;
            while (cur != TARSKI_ID_NONE && cur < env->expr_cap &&
                   (TarskiExprKind)env->expr_kind[cur] == TARSKI_EXPR_FORALL &&
                   (TarskiBinderInfo)env->expr_bi[cur] == bi &&
                   env->expr_c0[cur] == domain_eid &&
                   group_cnt < 16u &&
                   bs->depth + group_cnt < SIG_MAX_BINDERS) {
                if (group_cnt > 0u && bi == TARSKI_BI_DEFAULT &&
                    !has_free_bvar(env, env->expr_c1[cur], 0u, 0)) {
                    break;
                }
                group_names[group_cnt++] = env->expr_name_id[cur];
                cur = strip_mdata(env, env->expr_c1[cur]);
            }

            char open_ch = (bi == TARSKI_BI_IMPLICIT) ? '{' : (bi == TARSKI_BI_INST_IMPLICIT ? '[' : '(');
            char close_ch = (bi == TARSKI_BI_IMPLICIT) ? '}' : (bi == TARSKI_BI_INST_IMPLICIT ? ']' : ')');
            pb_puts(pb, "\xE2\x88\x80 "); /* ∀ */
            pb_putc(pb, open_ch);
            for (uint32_t i = 0u; i < group_cnt; ++i) {
                if (i > 0u) pb_putc(pb, ' ');
                char bname[256];
                size_t blen = tarski_env_format_name(env, group_names[i], bname, sizeof(bname));
                pb_puts(pb, (blen > 0u) ? bname : "_");
            }
            pb_puts(pb, " : ");
            pp_expr(env, domain_eid, bs, pb, 0, depth + 1);
            pb_putc(pb, close_ch);
            pb_puts(pb, ", ");

            for (uint32_t i = 0u; i < group_cnt; ++i) {
                bs->name_ids[bs->depth++] = group_names[i];
            }
            pp_expr(env, cur, bs, pb, 10, depth + 1);
            bs->depth -= group_cnt;
        }
        if (prec > 10) pb_putc(pb, ')');
        return;
    }
    if (ek == TARSKI_EXPR_LAM) {
        uint32_t bnid = env->expr_name_id[eid];
        char bname[256];
        size_t blen = tarski_env_format_name(env, bnid, bname, sizeof(bname));
        if (prec > 10) pb_putc(pb, '(');
        pb_puts(pb, "fun ");
        pb_puts(pb, (blen > 0u) ? bname : "_");
        pb_puts(pb, " => ");
        if (bs->depth < SIG_MAX_BINDERS) {
            bs->name_ids[bs->depth++] = bnid;
            pp_expr(env, env->expr_c1[eid], bs, pb, 10, depth + 1);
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

bool tarski_sig_extract_from_env(
    TarskiSigTable *tbl,
    const TarskiEnv *env,
    const TarskiDag *dag,
    const uint32_t *target_nodes,
    uint32_t target_count
) {
    if (!tbl || !env || !dag || tbl->node_count < dag->node_count) return false;
    if (target_count == 0u || !target_nodes) return true;

    for (uint32_t i = 0u; i < target_count; ++i) {
        uint32_t nid = target_nodes[i];
        if (nid >= dag->node_count || nid >= env->decl_count || tbl->node_sigs[nid]) continue;
        uint32_t te = env->decl_type_expr[nid];
        if (te == TARSKI_ID_NONE) continue;

        PrintBuf pb;
        memset(&pb, 0, sizeof(pb));
        BinderStack bs;
        memset(&bs, 0, sizeof(bs));
        pp_expr(env, te, &bs, &pb, 0, 0);
        tbl->node_sigs[nid] = tarski_arena_strndup(&tbl->str_arena, pb.data, pb.len);
        if (!tbl->node_sigs[nid]) return false;
    }
    return true;
}

bool tarski_sig_extract_file(
    TarskiSigTable *tbl,
    const char *path,
    const TarskiDag *dag,
    const uint32_t *target_nodes,
    uint32_t target_count
) {
    TarskiEnv env;
    if (!tarski_env_load_file(&env, path)) return false;
    bool ok = tarski_sig_extract_from_env(tbl, &env, dag, target_nodes, target_count);
    tarski_env_destroy(&env);
    return ok;
}

bool tarski_sig_extract_buffer(
    TarskiSigTable *tbl,
    const char *buf,
    size_t len,
    const TarskiDag *dag,
    const uint32_t *target_nodes,
    uint32_t target_count
) {
    TarskiEnv env;
    if (!tarski_env_load_buffer(&env, buf, len)) return false;
    bool ok = tarski_sig_extract_from_env(tbl, &env, dag, target_nodes, target_count);
    tarski_env_destroy(&env);
    return ok;
}