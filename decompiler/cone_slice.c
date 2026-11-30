#include "decompiler/cone_slice.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct ConeState {
    const TarskiEnv *env;
    uint8_t *decl_keep;
    uint8_t *expr_keep;
    uint8_t *name_keep;
    uint8_t *level_keep;

    uint32_t *decl_q;
    uint32_t decl_qh;
    uint32_t decl_qt;

    uint32_t *expr_stk;
    uint32_t expr_sp;
    uint32_t expr_stk_cap;

    uint32_t *lvl_stk;
    uint32_t lvl_sp;
    uint32_t lvl_stk_cap;
} ConeState;

static void mark_name(ConeState *cs, uint32_t nid) {
    const TarskiEnv *env = cs->env;
    uint32_t guard = 0u;
    while (nid != 0u && nid != TARSKI_ID_NONE && nid < env->name_cap &&
           env->name_present[nid] && !cs->name_keep[nid] && guard++ < 64u) {
        cs->name_keep[nid] = 1u;
        uint32_t pre = env->name_pre[nid];
        if (pre == nid) break;
        nid = pre;
    }
}

static void mark_level(ConeState *cs, uint32_t lid) {
    const TarskiEnv *env = cs->env;
    if (lid == 0u || lid == TARSKI_ID_NONE || lid >= env->level_cap) return;
    if (cs->level_keep[lid]) return;
    cs->level_keep[lid] = 1u;
    if (cs->lvl_sp < cs->lvl_stk_cap) cs->lvl_stk[cs->lvl_sp++] = lid;

    while (cs->lvl_sp > 0u) {
        uint32_t cur = cs->lvl_stk[--cs->lvl_sp];
        uint8_t lk = env->level_kind[cur];
        if (lk == (uint8_t)TARSKI_LVL_PARAM) {
            mark_name(cs, env->level_c0[cur]);
        } else if (lk == (uint8_t)TARSKI_LVL_SUCC) {
            uint32_t c0 = env->level_c0[cur];
            if (c0 != 0u && c0 != TARSKI_ID_NONE && c0 < env->level_cap && !cs->level_keep[c0]) {
                cs->level_keep[c0] = 1u;
                if (cs->lvl_sp < cs->lvl_stk_cap) cs->lvl_stk[cs->lvl_sp++] = c0;
            }
        } else if (lk == (uint8_t)TARSKI_LVL_MAX || lk == (uint8_t)TARSKI_LVL_IMAX) {
            uint32_t ch[2] = { env->level_c0[cur], env->level_c1[cur] };
            for (int i = 0; i < 2; ++i) {
                uint32_t cid = ch[i];
                if (cid != 0u && cid != TARSKI_ID_NONE && cid < env->level_cap && !cs->level_keep[cid]) {
                    cs->level_keep[cid] = 1u;
                    if (cs->lvl_sp < cs->lvl_stk_cap) cs->lvl_stk[cs->lvl_sp++] = cid;
                }
            }
        }
    }
}

static void mark_decl_family(ConeState *cs, uint32_t d) {
    const TarskiEnv *env = cs->env;
    if (d == TARSKI_ID_NONE || d >= env->decl_count) return;
    uint64_t off = env->decl_span[d].offset;

    /* Mutual inductive blocks share the exact same NDJSON line offset; keep the full family. */
    uint32_t lo = d;
    while (lo > 0u && env->decl_span[lo - 1u].offset == off) lo--;
    uint32_t hi = d + 1u;
    while (hi < env->decl_count && env->decl_span[hi].offset == off) hi++;

    for (uint32_t k = lo; k < hi; ++k) {
        if (!cs->decl_keep[k]) {
            cs->decl_keep[k] = 1u;
            cs->decl_q[cs->decl_qt++] = k;
        }
    }
}

static void push_expr(ConeState *cs, uint32_t eid) {
    const TarskiEnv *env = cs->env;
    if (eid == TARSKI_ID_NONE || eid >= env->expr_cap || cs->expr_keep[eid]) return;
    if (env->expr_span[eid].length == 0u) return;
    cs->expr_keep[eid] = 1u;
    if (cs->expr_sp < cs->expr_stk_cap) cs->expr_stk[cs->expr_sp++] = eid;
}

static const char *scan_u32_inline(const char *p, const char *end, uint32_t *out) {
    while (p < end && (*p == ' ' || *p == '\t')) p++;
    if (p >= end || (unsigned char)(*p - '0') > 9u) return NULL;
    uint64_t v = 0u;
    while (p < end && (unsigned char)(*p - '0') <= 9u) {
        v = v * 10u + (uint64_t)(*p - '0');
        p++;
    }
    if (v > UINT32_MAX) return NULL;
    *out = (uint32_t)v;
    return p;
}

/* Scans a kept NDJSON line span for auxiliary ID refs (`us`, `levelParams`, `all`, `ctors`, `rhs`, `ctor`, `induct`, `k`). */
static void scan_span_aux_refs(ConeState *cs, TarskiLineSpan span, bool is_decl_line) {
    if (!cs->env->buf || span.length == 0u) return;
    const char *p = cs->env->buf + span.offset;
    const char *end = p + span.length;

    while (p < end) {
        if (*p != '"') { p++; continue; }
        const char *ks = p + 1;
        const char *ke = ks;
        while (ke < end && *ke != '"') {
            if (*ke == '\\' && ke + 1 < end) ke += 2;
            else ke++;
        }
        if (ke >= end) break;
        size_t kn = (size_t)(ke - ks);
        p = ke + 1;
        while (p < end && (*p == ' ' || *p == '\t')) p++;
        if (p >= end || *p != ':') continue;
        p++;
        while (p < end && (*p == ' ' || *p == '\t')) p++;

        if (!is_decl_line) {
            if (kn == 2u && ks[0] == 'u' && ks[1] == 's') {
                if (p < end && *p == '[') {
                    p++;
                    while (p < end && *p != ']') {
                        uint32_t lid = 0u;
                        const char *np = scan_u32_inline(p, end, &lid);
                        if (np) { mark_level(cs, lid); p = np; }
                        else p++;
                    }
                }
            } else if (kn == 1u && ks[0] == 'k') {
                uint32_t nid = 0u;
                const char *np = scan_u32_inline(p, end, &nid);
                if (np) { mark_name(cs, nid); p = np; }
            }
        } else {
            if ((kn == 11u && memcmp(ks, "levelParams", 11u) == 0) ||
                (kn == 3u && memcmp(ks, "all", 3u) == 0) ||
                (kn == 5u && memcmp(ks, "ctors", 5u) == 0)) {
                if (p < end && *p == '[') {
                    const char *q = p + 1;
                    while (q < end && (*q == ' ' || *q == '\t')) q++;
                    if (q < end && *q != '{') {
                        while (q < end && *q != ']') {
                            uint32_t nid = 0u;
                            const char *np = scan_u32_inline(q, end, &nid);
                            if (np) {
                                mark_name(cs, nid);
                                if (nid < cs->env->name_cap && cs->env->name_to_decl[nid] != TARSKI_ID_NONE) {
                                    mark_decl_family(cs, cs->env->name_to_decl[nid]);
                                }
                                q = np;
                            } else q++;
                        }
                        p = q;
                    }
                }
            } else if (kn == 3u && memcmp(ks, "rhs", 3u) == 0) {
                uint32_t eid = 0u;
                const char *np = scan_u32_inline(p, end, &eid);
                if (np) { push_expr(cs, eid); p = np; }
            } else if ((kn == 4u && memcmp(ks, "ctor", 4u) == 0) ||
                       (kn == 6u && memcmp(ks, "induct", 6u) == 0)) {
                uint32_t nid = 0u;
                const char *np = scan_u32_inline(p, end, &nid);
                if (np) {
                    mark_name(cs, nid);
                    if (nid < cs->env->name_cap && cs->env->name_to_decl[nid] != TARSKI_ID_NONE) {
                        mark_decl_family(cs, cs->env->name_to_decl[nid]);
                    }
                    p = np;
                }
            }
        }
    }
}

static int cmp_span_offset(const void *a, const void *b) {
    const TarskiLineSpan *sa = (const TarskiLineSpan *)a;
    const TarskiLineSpan *sb = (const TarskiLineSpan *)b;
    return (sa->offset < sb->offset) ? -1 : ((sa->offset > sb->offset) ? 1 : 0);
}

bool tarski_cone_slice_write(
    const TarskiEnv *env,
    uint32_t target_decl_idx,
    const char *out_path,
    TarskiConeStats *out_stats
) {
    if (out_stats) memset(out_stats, 0, sizeof(*out_stats));
    if (!env || !env->buf || !out_path || target_decl_idx >= env->decl_count) return false;

    uint32_t nc = (env->name_cap > 0u) ? env->name_cap : 1u;
    uint32_t lc = (env->level_cap > 0u) ? env->level_cap : 1u;
    uint32_t ec = (env->expr_cap > 0u) ? env->expr_cap : 1u;
    uint32_t dc = (env->decl_count > 0u) ? env->decl_count : 1u;

    ConeState cs;
    memset(&cs, 0, sizeof(cs));
    cs.env = env;
    cs.decl_keep = (uint8_t *)calloc((size_t)dc, sizeof(uint8_t));
    cs.expr_keep = (uint8_t *)calloc((size_t)ec, sizeof(uint8_t));
    cs.name_keep = (uint8_t *)calloc((size_t)nc, sizeof(uint8_t));
    cs.level_keep = (uint8_t *)calloc((size_t)lc, sizeof(uint8_t));
    cs.decl_q = (uint32_t *)malloc((size_t)dc * sizeof(uint32_t));
    cs.expr_stk = (uint32_t *)malloc((size_t)ec * sizeof(uint32_t));
    cs.expr_stk_cap = ec;
    cs.lvl_stk = (uint32_t *)malloc((size_t)lc * sizeof(uint32_t));
    cs.lvl_stk_cap = lc;

    bool ok = cs.decl_keep && cs.expr_keep && cs.name_keep && cs.level_keep &&
              cs.decl_q && cs.expr_stk && cs.lvl_stk;

    TarskiLineSpan *spans = NULL;
    if (ok) {
        mark_decl_family(&cs, target_decl_idx);

        while (cs.decl_qh < cs.decl_qt) {
            uint32_t d = cs.decl_q[cs.decl_qh++];
            mark_name(&cs, env->decl_name_id[d]);
            push_expr(&cs, env->decl_type_expr[d]);
            push_expr(&cs, env->decl_val_expr[d]);

            if (d == 0u || env->decl_span[d].offset != env->decl_span[d - 1u].offset) {
                scan_span_aux_refs(&cs, env->decl_span[d], true);
            }

            while (cs.expr_sp > 0u) {
                uint32_t eid = cs.expr_stk[--cs.expr_sp];
                uint32_t nid = env->expr_name_id[eid];
                if (nid != TARSKI_ID_NONE) {
                    mark_name(&cs, nid);
                    if (nid < env->name_cap && env->name_to_decl[nid] != TARSKI_ID_NONE) {
                        mark_decl_family(&cs, env->name_to_decl[nid]);
                    }
                }
                TarskiExprKind ek = (TarskiExprKind)env->expr_kind[eid];
                if (ek == TARSKI_EXPR_SORT) {
                    mark_level(&cs, env->expr_aux[eid]);
                } else if (ek == TARSKI_EXPR_CONST || ek == TARSKI_EXPR_MDATA) {
                    scan_span_aux_refs(&cs, env->expr_span[eid], false);
                }

                uint8_t cc = env->expr_child_count[eid];
                uint32_t ch[3] = { env->expr_c0[eid], env->expr_c1[eid], env->expr_c2[eid] };
                for (uint8_t i = 0u; i < cc; ++i) {
                    push_expr(&cs, ch[i]);
                }
            }
        }

        size_t total_spans = (env->has_meta ? 1u : 0u);
        uint32_t n_kept = 0u, l_kept = 0u, e_kept = 0u, d_kept = 0u;
        for (uint32_t i = 0u; i < env->name_cap; ++i) {
            if (cs.name_keep[i] && env->name_span[i].length > 0u) { n_kept++; total_spans++; }
        }
        for (uint32_t i = 0u; i < env->level_cap; ++i) {
            if (cs.level_keep[i] && env->level_span[i].length > 0u) { l_kept++; total_spans++; }
        }
        for (uint32_t i = 0u; i < env->expr_cap; ++i) {
            if (cs.expr_keep[i] && env->expr_span[i].length > 0u) { e_kept++; total_spans++; }
        }
        for (uint32_t i = 0u; i < env->decl_count; ++i) {
            if (cs.decl_keep[i] && env->decl_span[i].length > 0u) { d_kept++; total_spans++; }
        }

        spans = (TarskiLineSpan *)malloc((total_spans > 0u ? total_spans : 1u) * sizeof(TarskiLineSpan));
        if (!spans) {
            ok = false;
        } else {
            size_t si = 0u;
            if (env->has_meta && env->meta_span.length > 0u) spans[si++] = env->meta_span;
            for (uint32_t i = 0u; i < env->name_cap; ++i) {
                if (cs.name_keep[i] && env->name_span[i].length > 0u) spans[si++] = env->name_span[i];
            }
            for (uint32_t i = 0u; i < env->level_cap; ++i) {
                if (cs.level_keep[i] && env->level_span[i].length > 0u) spans[si++] = env->level_span[i];
            }
            for (uint32_t i = 0u; i < env->expr_cap; ++i) {
                if (cs.expr_keep[i] && env->expr_span[i].length > 0u) spans[si++] = env->expr_span[i];
            }
            for (uint32_t i = 0u; i < env->decl_count; ++i) {
                if (cs.decl_keep[i] && env->decl_span[i].length > 0u) spans[si++] = env->decl_span[i];
            }

            if (si > 1u) {
                qsort(spans, si, sizeof(TarskiLineSpan), cmp_span_offset);
            }

            FILE *fp = fopen(out_path, "wb");
            if (!fp) {
                ok = false;
            } else {
                uint64_t bytes = 0u;
                uint64_t last_off = UINT64_MAX;
                for (size_t i = 0u; i < si; ++i) {
                    if (spans[i].offset == last_off) continue;
                    last_off = spans[i].offset;
                    if (fwrite(env->buf + spans[i].offset, 1u, (size_t)spans[i].length, fp) != (size_t)spans[i].length ||
                        fputc('\n', fp) == EOF) {
                        ok = false;
                        break;
                    }
                    bytes += (uint64_t)spans[i].length + 1u;
                }
                if (fclose(fp) != 0) ok = false;
                if (ok && out_stats) {
                    out_stats->decls_kept = d_kept;
                    out_stats->exprs_kept = e_kept;
                    out_stats->names_kept = n_kept;
                    out_stats->levels_kept = l_kept;
                    out_stats->bytes_written = bytes;
                }
            }
        }
    }

    free(spans);
    free(cs.decl_keep);
    free(cs.expr_keep);
    free(cs.name_keep);
    free(cs.level_keep);
    free(cs.decl_q);
    free(cs.expr_stk);
    free(cs.lvl_stk);
    return ok;
}