#include "decompiler/dag.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool has_prefix(const char *s, const char *prefix) {
    size_t n = strlen(prefix);
    return strncmp(s, prefix, n) == 0;
}

static bool is_allowed_axiom(const char *name) {
    return strcmp(name, "propext") == 0 ||
           strcmp(name, "Classical.choice") == 0 ||
           strcmp(name, "Quot.sound") == 0;
}

static bool is_forbidden_symbol(const char *name) {
    return strcmp(name, "sorryAx") == 0 ||
           strcmp(name, "Lean.ofReduceBool") == 0 ||
           strcmp(name, "Lean.ofReduceNat") == 0 ||
           strcmp(name, "Lean.trustCompiler") == 0 ||
           strstr(name, "._native") != NULL;
}

static bool is_compiler_aux_name(const char *name) {
    static const char *const SUBSTRS[] = {
        "._f", ".match_", ".brecOn", ".below", ".ibelow",
        ".casesOn", ".recOn", ".noConfusion", ".noConfusionType",
        "._simp_", "._proof_", "._private", "._auxLemma",
        ".eq_def", ".injEq", ".sizeOf_spec", ".ext_iff"
    };
    for (size_t i = 0; i < sizeof(SUBSTRS) / sizeof(SUBSTRS[0]); ++i) {
        if (strstr(name, SUBSTRS[i]) != NULL) {
            return true;
        }
    }
    return false;
}

static bool is_boilerplate_name(const char *name) {
    static const char *const PREFIXES[] = {
        "Init.", "Std.", "Lean.", "Mathlib.", "Batteries.",
        "_private.Init.", "_private.Std.", "_private.Lean.",
        "_private.Mathlib.", "_private.Batteries.",
        "Qq.", "Aesop.", "ProofWidgets.", "Classical.", "Quot.",
        "Nat.", "Int.", "Bool.", "List.", "Array.", "Option.",
        "Eq.", "HEq.", "Ne.", "And.", "Or.", "Not.", "Iff.", "Exists.", "Subtype.",
        "Prod.", "PProd.", "Sum.", "Sigma.", "PSigma.", "Fin.", "String.", "Char.",
        "Unit.", "PUnit.", "True.", "False.", "Empty.", "PEmpty.",
        "Decidable", "Nonempty.", "BitVec.", "ByteArray.", "Substring.",
        "UInt8.", "UInt16.", "UInt32.", "UInt64.", "USize.",
        "WellFounded.", "WellFoundedRelation.", "Acc.", "Function.", "Pi.",
        "Add.", "HAdd.", "Sub.", "HSub.", "Mul.", "HMul.", "Div.", "HDiv.",
        "Mod.", "HMod.", "Pow.", "HPow.", "NatPow.", "Neg.", "LT.", "LE.", "GT.", "GE.",
        "Max.", "Min.", "maxOfLe", "minOfLe",
        "OfNat.", "NatCast.", "BEq.", "Dvd.", "Membership.", "GetElem.", "GetElem?.",
        "LawfulGetElem.", "Inhabited.", "ToString.", "Subsingleton.", "inst",
        "decidable_of_decidable_of_iff"
    };
    for (size_t i = 0; i < sizeof(PREFIXES) / sizeof(PREFIXES[0]); ++i) {
        if (has_prefix(name, PREFIXES[i])) {
            return true;
        }
    }
    static const char *const EXACT[] = {
        "Nat", "Int", "Bool", "List", "Array", "Option", "String", "Char",
        "Eq", "HEq", "Ne", "And", "Or", "Not", "True", "False", "Iff", "Exists",
        "Subtype", "Prod", "PProd", "Sum", "Sigma", "PSigma", "Unit", "PUnit",
        "Empty", "PEmpty", "ULift", "PLift", "Fin", "Quot", "Quotient",
        "Decidable", "DecidableEq", "DecidableRel", "DecidablePred",
        "Nonempty", "BitVec", "ByteArray",
        "UInt8", "UInt16", "UInt32", "UInt64", "USize", "propext",
        "Add", "HAdd", "Sub", "HSub", "Mul", "HMul", "Div", "HDiv",
        "Mod", "HMod", "Pow", "HPow", "NatPow", "Neg", "LT", "LE", "GT", "GE",
        "Max", "Min", "maxOfLe", "minOfLe",
        "OfNat", "NatCast", "BEq", "Dvd", "Membership", "GetElem", "GetElem?",
        "LawfulGetElem", "Inhabited", "ToString", "Subsingleton",
        "WellFounded", "WellFoundedRelation", "Acc", "InvImage",
        "id", "rfl", "ite", "dite", "iteInduction", "absurd", "cast", "flip",
        "outParam", "autoParam", "inferInstance", "decEq", "namedPattern",
        "panic", "panicCore", "panicWithPosWithDecl", "mkPanicMessageWithDecl"
    };
    for (size_t i = 0; i < sizeof(EXACT) / sizeof(EXACT[0]); ++i) {
        if (strcmp(name, EXACT[i]) == 0) {
            return true;
        }
    }
    return is_compiler_aux_name(name);
}

static uint16_t classify_node(const char *name, TarskiDeclKind kind) {
    uint16_t flags = 0u;
    bool boilerplate = is_boilerplate_name(name);
    if (boilerplate) {
        flags |= TARSKI_NODE_BOILERPLATE;
    }

    if (is_forbidden_symbol(name)) {
        flags |= TARSKI_NODE_AXIOM_FORBIDDEN;
    } else if (kind == TARSKI_DECL_AXIOM) {
        if (is_allowed_axiom(name)) {
            flags |= TARSKI_NODE_AXIOM_ALLOWED;
        } else {
            flags |= TARSKI_NODE_AXIOM_FORBIDDEN;
        }
    } else if (!boilerplate &&
               (kind == TARSKI_DECL_DEF || kind == TARSKI_DECL_OPAQUE ||
                kind == TARSKI_DECL_INDUCTIVE)) {
        flags |= TARSKI_NODE_CUSTOM_DEF;
    }
    return flags;
}

static void hash_expr_subtree_env(
    const TarskiEnv *env,
    uint32_t root_eid,
    uint8_t out_hash[TARSKI_SHA256_DIGEST_SIZE],
    uint32_t *stack,
    uint32_t stack_cap
) {
    TarskiSha256Ctx ctx;
    tarski_sha256_init(&ctx);

    if (root_eid == TARSKI_ID_NONE || root_eid >= env->expr_cap) {
        const char *none_tag = "NONE";
        tarski_sha256_update(&ctx, none_tag, 4u);
        tarski_sha256_final(&ctx, out_hash);
        return;
    }

    uint32_t sp = 0u;
    stack[sp++] = root_eid;
    uint32_t steps = 0u;
    const uint32_t MAX_STEPS = 250000u;
    char nbuf[1024];

    while (sp > 0u && steps < MAX_STEPS) {
        uint32_t eid = stack[--sp];
        steps++;

        uint8_t hdr[2] = { env->expr_kind[eid], env->expr_child_count[eid] };
        tarski_sha256_update(&ctx, hdr, sizeof(hdr));

        uint32_t nid = env->expr_name_id[eid];
        if (nid != TARSKI_ID_NONE && nid < env->name_cap && env->name_present[nid]) {
            size_t clen = tarski_env_format_name(env, nid, nbuf, sizeof(nbuf));
            tarski_sha256_update(&ctx, nbuf, clen + 1u);
        }

        uint8_t cc = env->expr_child_count[eid];
        uint32_t ch[3] = { env->expr_c0[eid], env->expr_c1[eid], env->expr_c2[eid] };
        for (int i = (int)cc - 1; i >= 0; --i) {
            uint32_t cid = ch[i];
            if (cid != TARSKI_ID_NONE && cid < env->expr_cap && sp < stack_cap) {
                stack[sp++] = cid;
            }
        }
    }

    tarski_sha256_final(&ctx, out_hash);
}

static void hash_single_node(
    TarskiDag *dag,
    const TarskiEnv *env,
    uint32_t u,
    uint32_t *stack,
    uint32_t stack_cap
) {
    if (u >= dag->node_count || u >= env->decl_count) return;
    hash_expr_subtree_env(env, env->decl_type_expr[u], dag->node_type_hash[u], stack, stack_cap);
    if (dag->node_kind[u] == TARSKI_DECL_DEF || dag->node_kind[u] == TARSKI_DECL_OPAQUE) {
        hash_expr_subtree_env(env, env->decl_val_expr[u], dag->node_val_hash[u], stack, stack_cap);
    } else {
        hash_expr_subtree_env(env, TARSKI_ID_NONE, dag->node_val_hash[u], stack, stack_cap);
    }
}

bool tarski_dag_hash_audit_nodes(TarskiDag *dag, const TarskiEnv *env, const TarskiAuditResult *audit) {
    if (!dag || !env || !audit) return false;
    if (!audit->target_found) return true;

    uint32_t stack_cap = (env->expr_cap > 64u) ? env->expr_cap : 64u;
    uint32_t *stack = (uint32_t *)malloc((size_t)stack_cap * sizeof(uint32_t));
    if (!stack) return false;

    hash_single_node(dag, env, audit->target_node, stack, stack_cap);
    for (uint32_t i = 0u; i < audit->custom_def_count; ++i) {
        hash_single_node(dag, env, audit->custom_defs[i], stack, stack_cap);
    }
    for (uint32_t i = 0u; i < audit->spec_def_count; ++i) {
        hash_single_node(dag, env, audit->spec_def_nodes[i], stack, stack_cap);
    }

    free(stack);
    return true;
}

bool tarski_dag_build_from_env_ex(TarskiDag *dag, const TarskiEnv *env, bool hash_all_nodes) {
    if (!dag || !env) return false;
    memset(dag, 0, sizeof(*dag));
    dag->stream_stats = env->stats;

    uint32_t n = env->decl_count;
    uint32_t init_intern = (n > 256u) ? (n * 2u) : 256u;
    if (!tarski_intern_init(&dag->intern, init_intern)) {
        return false;
    }

    size_t alloc_n = (n > 0u) ? (size_t)n : 1u;
    dag->node_sym = (TarskiSymId *)malloc(alloc_n * sizeof(TarskiSymId));
    dag->node_kind = (TarskiDeclKind *)malloc(alloc_n * sizeof(TarskiDeclKind));
    dag->node_flags = (uint16_t *)malloc(alloc_n * sizeof(uint16_t));
    dag->node_type_hash = calloc(alloc_n, sizeof(*dag->node_type_hash));
    dag->node_val_hash = calloc(alloc_n, sizeof(*dag->node_val_hash));
    dag->row_ptr = (uint32_t *)calloc((size_t)n + 1u, sizeof(uint32_t));
    if (!dag->node_sym || !dag->node_kind || !dag->node_flags ||
        !dag->node_type_hash || !dag->node_val_hash || !dag->row_ptr) {
        tarski_dag_destroy(dag);
        return false;
    }
    dag->node_count = n;

    char nbuf[1024];
    for (uint32_t u = 0u; u < n; ++u) {
        size_t len = tarski_env_format_name(env, env->decl_name_id[u], nbuf, sizeof(nbuf));
        TarskiSymId sym = tarski_intern_put(&dag->intern, nbuf, len);
        if (sym == TARSKI_SYM_INVALID) {
            tarski_dag_destroy(dag);
            return false;
        }
        dag->node_sym[u] = sym;
        dag->node_kind[u] = env->decl_kind[u];
        dag->node_flags[u] = classify_node(nbuf, env->decl_kind[u]);
    }

    uint32_t sym_count = tarski_intern_count(&dag->intern);
    uint32_t sym_cap = (sym_count == 0u) ? 1u : sym_count;
    dag->sym_to_node = (uint32_t *)malloc((size_t)sym_cap * sizeof(uint32_t));
    if (!dag->sym_to_node) {
        tarski_dag_destroy(dag);
        return false;
    }
    memset(dag->sym_to_node, 0xFF, (size_t)sym_cap * sizeof(uint32_t));
    dag->sym_to_node_cap = sym_cap;
    for (uint32_t u = 0u; u < n; ++u) {
        TarskiSymId s = dag->node_sym[u];
        if (s < sym_cap) dag->sym_to_node[s] = u;
    }

    uint32_t edge_cap = (n > 64u) ? (n * 4u) : 256u;
    uint32_t *col_idx = (uint32_t *)malloc((size_t)edge_cap * sizeof(uint32_t));
    uint32_t *expr_stamp = (uint32_t *)calloc((size_t)(env->expr_cap > 0u ? env->expr_cap : 1u), sizeof(uint32_t));
    uint32_t *node_stamp = (uint32_t *)calloc(alloc_n, sizeof(uint32_t));
    uint32_t stack_cap = (env->expr_cap > 64u) ? env->expr_cap : 64u;
    uint32_t *stack = (uint32_t *)malloc((size_t)stack_cap * sizeof(uint32_t));

    if (!col_idx || !expr_stamp || !node_stamp || !stack) {
        free(col_idx);
        free(expr_stamp);
        free(node_stamp);
        free(stack);
        tarski_dag_destroy(dag);
        return false;
    }

    uint32_t edge_count = 0u;
    uint32_t cur_stamp = 0u;

    for (uint32_t u = 0u; u < n; ++u) {
        if (hash_all_nodes) {
            hash_single_node(dag, env, u, stack, stack_cap);
        }

        dag->row_ptr[u] = edge_count;
        cur_stamp++;
        uint32_t sp = 0u;

        uint32_t roots[2] = { env->decl_type_expr[u], env->decl_val_expr[u] };
        for (int r = 0; r < 2; ++r) {
            uint32_t root = roots[r];
            if (root != TARSKI_ID_NONE && root < env->expr_cap && expr_stamp[root] != cur_stamp) {
                expr_stamp[root] = cur_stamp;
                stack[sp++] = root;
            }
        }

        while (sp > 0u) {
            uint32_t eid = stack[--sp];
            uint32_t cname = env->expr_name_id[eid];
            if (cname != TARSKI_ID_NONE && cname < env->name_cap) {
                uint32_t v = env->name_to_decl[cname];
                if (v != TARSKI_ID_NONE && v != u && node_stamp[v] != cur_stamp) {
                    node_stamp[v] = cur_stamp;
                    if (edge_count == edge_cap) {
                        uint32_t new_ecap = edge_cap * 2u;
                        uint32_t *nc = (uint32_t *)realloc(col_idx, (size_t)new_ecap * sizeof(uint32_t));
                        if (!nc) {
                            free(col_idx);
                            free(expr_stamp);
                            free(node_stamp);
                            free(stack);
                            tarski_dag_destroy(dag);
                            return false;
                        }
                        col_idx = nc;
                        edge_cap = new_ecap;
                    }
                    col_idx[edge_count++] = v;
                }
            }

            uint8_t cc = env->expr_child_count[eid];
            uint32_t ch[3] = { env->expr_c0[eid], env->expr_c1[eid], env->expr_c2[eid] };
            for (uint8_t i = 0u; i < cc; ++i) {
                uint32_t cid = ch[i];
                if (cid != TARSKI_ID_NONE && cid < env->expr_cap && expr_stamp[cid] != cur_stamp) {
                    expr_stamp[cid] = cur_stamp;
                    stack[sp++] = cid;
                }
            }
        }
    }

    dag->row_ptr[n] = edge_count;
    dag->col_idx = col_idx;
    dag->edge_count = edge_count;

    free(expr_stamp);
    free(node_stamp);
    free(stack);
    return true;
}

bool tarski_dag_build_from_env(TarskiDag *dag, const TarskiEnv *env) {
    return tarski_dag_build_from_env_ex(dag, env, true);
}

bool tarski_dag_build_from_buffer(TarskiDag *dag, const char *buf, size_t len) {
    TarskiEnv env;
    if (!tarski_env_load_buffer(&env, buf, len)) return false;
    bool ok = tarski_dag_build_from_env_ex(dag, &env, true);
    tarski_env_destroy(&env);
    return ok;
}

bool tarski_dag_build_from_file(TarskiDag *dag, const char *path) {
    TarskiEnv env;
    if (!tarski_env_load_file(&env, path)) return false;
    bool ok = tarski_dag_build_from_env_ex(dag, &env, true);
    tarski_env_destroy(&env);
    return ok;
}

void tarski_dag_destroy(TarskiDag *dag) {
    if (!dag) {
        return;
    }
    free(dag->node_sym);
    free(dag->node_kind);
    free(dag->node_flags);
    free(dag->node_type_hash);
    free(dag->node_val_hash);
    free(dag->sym_to_node);
    free(dag->row_ptr);
    free(dag->col_idx);
    tarski_intern_destroy(&dag->intern);
    memset(dag, 0, sizeof(*dag));
}

uint32_t tarski_dag_find_node(const TarskiDag *dag, const char *name) {
    if (!dag || !name) {
        return TARSKI_ID_NONE;
    }
    TarskiSymId sym = tarski_intern_find(&dag->intern, name, strlen(name));
    if (sym == TARSKI_SYM_INVALID || sym >= dag->sym_to_node_cap) {
        return TARSKI_ID_NONE;
    }
    return dag->sym_to_node[sym];
}

const char *tarski_dag_node_name(const TarskiDag *dag, uint32_t node_id) {
    if (!dag || node_id >= dag->node_count) {
        return NULL;
    }
    return tarski_intern_str(&dag->intern, dag->node_sym[node_id]);
}

const char *tarski_decl_kind_str(TarskiDeclKind kind) {
    switch (kind) {
        case TARSKI_DECL_AXIOM:     return "axiom";
        case TARSKI_DECL_THEOREM:   return "theorem";
        case TARSKI_DECL_DEF:       return "def";
        case TARSKI_DECL_OPAQUE:    return "opaque";
        case TARSKI_DECL_QUOT:      return "quot";
        case TARSKI_DECL_INDUCTIVE: return "inductive";
        case TARSKI_DECL_CTOR:      return "ctor";
        case TARSKI_DECL_REC:       return "rec";
        default:                    return "unknown";
    }
}

static bool is_kept_in_pruned_dag(
    const TarskiDag *dag,
    uint32_t node_id,
    uint32_t target_node,
    bool target_has_ns,
    bool show_internals
) {
    if (show_internals) {
        return true;
    }
    if (node_id == target_node) {
        return true;
    }
    uint16_t f = dag->node_flags[node_id];
    if ((f & (TARSKI_NODE_AXIOM_ALLOWED | TARSKI_NODE_AXIOM_FORBIDDEN)) != 0u) {
        return true;
    }
    if ((f & TARSKI_NODE_BOILERPLATE) != 0u) {
        return false;
    }
    if (target_has_ns) {
        const char *name = tarski_dag_node_name(dag, node_id);
        if (name && strchr(name, '.') == NULL) {
            return false;
        }
    }
    return true;
}

bool tarski_dag_audit_target_ex(
    const TarskiDag *dag,
    const char *target_name,
    bool show_internals,
    TarskiAuditResult *out
) {
    if (!dag || !target_name || !out) {
        return false;
    }
    memset(out, 0, sizeof(*out));
    out->target_node = TARSKI_ID_NONE;

    uint32_t target = tarski_dag_find_node(dag, target_name);
    if (target == TARSKI_ID_NONE) {
        out->target_found = false;
        out->axiom_audit_passed = false;
        return true;
    }

    out->target_found = true;
    out->target_node = target;
    bool target_has_ns = (strchr(target_name, '.') != NULL);

    uint32_t n = dag->node_count;
    uint8_t *visited = (uint8_t *)calloc((size_t)n, sizeof(uint8_t));
    uint8_t *is_kept = (uint8_t *)calloc((size_t)n, sizeof(uint8_t));
    uint32_t *queue = (uint32_t *)malloc((size_t)n * sizeof(uint32_t));
    if (!visited || !is_kept || !queue) {
        free(visited);
        free(is_kept);
        free(queue);
        return false;
    }

    uint32_t qh = 0u, qt = 0u;
    visited[target] = 1u;
    queue[qt++] = target;

    uint32_t allowed_cnt = 0u;
    uint32_t forbidden_cnt = 0u;
    uint32_t custom_def_cnt = 0u;
    uint32_t pruned_cnt = 0u;

    while (qh < qt) {
        uint32_t u = queue[qh++];
        uint16_t f = dag->node_flags[u];

        if ((f & TARSKI_NODE_AXIOM_ALLOWED) != 0u)   allowed_cnt++;
        if ((f & TARSKI_NODE_AXIOM_FORBIDDEN) != 0u) forbidden_cnt++;
        if ((f & TARSKI_NODE_CUSTOM_DEF) != 0u)      custom_def_cnt++;

        if (is_kept_in_pruned_dag(dag, u, target, target_has_ns, show_internals)) {
            is_kept[u] = 1u;
            pruned_cnt++;
        } else {
            out->boilerplate_pruned++;
        }

        uint32_t start = dag->row_ptr[u];
        uint32_t end = dag->row_ptr[u + 1u];
        for (uint32_t e = start; e < end; ++e) {
            uint32_t v = dag->col_idx[e];
            if (!visited[v]) {
                visited[v] = 1u;
                queue[qt++] = v;
            }
        }
    }

    out->reachable_total = qt;
    out->axiom_audit_passed = (forbidden_cnt == 0u);

    if (allowed_cnt > 0u)    out->allowed_axioms = (uint32_t *)malloc((size_t)allowed_cnt * sizeof(uint32_t));
    if (forbidden_cnt > 0u)  out->forbidden_axioms = (uint32_t *)malloc((size_t)forbidden_cnt * sizeof(uint32_t));
    if (custom_def_cnt > 0u) out->custom_defs = (uint32_t *)malloc((size_t)custom_def_cnt * sizeof(uint32_t));
    if (pruned_cnt > 0u)     out->pruned_nodes = (uint32_t *)malloc((size_t)pruned_cnt * sizeof(uint32_t));

    if ((allowed_cnt > 0u && !out->allowed_axioms) ||
        (forbidden_cnt > 0u && !out->forbidden_axioms) ||
        (custom_def_cnt > 0u && !out->custom_defs) ||
        (pruned_cnt > 0u && !out->pruned_nodes)) {
        free(visited);
        free(is_kept);
        free(queue);
        tarski_audit_result_destroy(out);
        return false;
    }

    for (uint32_t i = 0u; i < qt; ++i) {
        uint32_t u = queue[i];
        uint16_t f = dag->node_flags[u];
        if ((f & TARSKI_NODE_AXIOM_ALLOWED) != 0u)   out->allowed_axioms[out->allowed_axiom_count++] = u;
        if ((f & TARSKI_NODE_AXIOM_FORBIDDEN) != 0u) out->forbidden_axioms[out->forbidden_axiom_count++] = u;
        if ((f & TARSKI_NODE_CUSTOM_DEF) != 0u)      out->custom_defs[out->custom_def_count++] = u;
        if (is_kept[u])                              out->pruned_nodes[out->pruned_node_count++] = u;
    }

    uint32_t *stamp = (uint32_t *)calloc((size_t)n, sizeof(uint32_t));
    uint32_t *subq = (uint32_t *)malloc((size_t)n * sizeof(uint32_t));
    uint32_t pe_cap = (pruned_cnt > 16u) ? (pruned_cnt * 4u) : 64u;
    TarskiPrunedEdge *pe = (TarskiPrunedEdge *)malloc((size_t)pe_cap * sizeof(TarskiPrunedEdge));

    if (!stamp || !subq || !pe) {
        free(visited);
        free(is_kept);
        free(queue);
        free(stamp);
        free(subq);
        free(pe);
        tarski_audit_result_destroy(out);
        return false;
    }

    uint32_t cur_stamp = 0u;
    for (uint32_t i = 0u; i < out->pruned_node_count; ++i) {
        uint32_t u = out->pruned_nodes[i];
        cur_stamp++;
        uint32_t sh = 0u, st = 0u;
        stamp[u] = cur_stamp;

        uint32_t start = dag->row_ptr[u];
        uint32_t end = dag->row_ptr[u + 1u];
        for (uint32_t e = start; e < end; ++e) {
            uint32_t v = dag->col_idx[e];
            if (stamp[v] != cur_stamp) {
                stamp[v] = cur_stamp;
                subq[st++] = v;
            }
        }

        while (sh < st) {
            uint32_t cur = subq[sh++];
            if (is_kept[cur]) {
                if (out->pruned_edge_count == pe_cap) {
                    uint32_t new_cap = pe_cap * 2u;
                    TarskiPrunedEdge *npe = (TarskiPrunedEdge *)realloc(
                        pe, (size_t)new_cap * sizeof(TarskiPrunedEdge));
                    if (!npe) {
                        free(visited);
                        free(is_kept);
                        free(queue);
                        free(stamp);
                        free(subq);
                        free(pe);
                        tarski_audit_result_destroy(out);
                        return false;
                    }
                    pe = npe;
                    pe_cap = new_cap;
                }
                pe[out->pruned_edge_count].from = u;
                pe[out->pruned_edge_count].to = cur;
                out->pruned_edge_count++;
            } else {
                uint32_t bstart = dag->row_ptr[cur];
                uint32_t bend = dag->row_ptr[cur + 1u];
                for (uint32_t e = bstart; e < bend; ++e) {
                    uint32_t nxt = dag->col_idx[e];
                    if (stamp[nxt] != cur_stamp) {
                        stamp[nxt] = cur_stamp;
                        subq[st++] = nxt;
                    }
                }
            }
        }
    }

    out->pruned_edges = pe;

    free(visited);
    free(is_kept);
    free(queue);
    free(stamp);
    free(subq);
    return true;
}

bool tarski_dag_audit_target(const TarskiDag *dag, const char *target_name, TarskiAuditResult *out) {
    return tarski_dag_audit_target_ex(dag, target_name, false, out);
}


static bool push_expr_id(uint32_t **stack, uint32_t *sp, uint32_t *cap, uint32_t eid) {
    if (*sp == *cap) {
        uint32_t new_cap = (*cap == 0u) ? 64u : (*cap * 2u);
        uint32_t *ns = (uint32_t *)realloc(*stack, (size_t)new_cap * sizeof(uint32_t));
        if (!ns) return false;
        *stack = ns;
        *cap = new_cap;
    }
    (*stack)[(*sp)++] = eid;
    return true;
}

bool tarski_dag_collect_spec_defs(const TarskiDag *dag, const TarskiEnv *env, TarskiAuditResult *audit) {
    if (!dag || !env || !audit) return false;
    free(audit->spec_def_nodes);
    audit->spec_def_nodes = NULL;
    audit->spec_def_count = 0u;

    if (!audit->target_found || audit->target_node >= env->decl_count) {
        return true;
    }

    uint32_t decl_n = env->decl_count;
    uint32_t expr_cap = (env->expr_cap > 0u) ? env->expr_cap : 1u;
    uint8_t *node_vis = (uint8_t *)calloc((size_t)decl_n, 1u);
    uint8_t *expr_vis = (uint8_t *)calloc((size_t)expr_cap, 1u);
    uint32_t *node_q = (uint32_t *)malloc((size_t)decl_n * sizeof(uint32_t));
    uint32_t stack_cap = 256u;
    uint32_t *estack = (uint32_t *)malloc((size_t)stack_cap * sizeof(uint32_t));
    uint32_t spec_cap = 32u;
    uint32_t *specs = (uint32_t *)malloc((size_t)spec_cap * sizeof(uint32_t));
    if (!node_vis || !expr_vis || !node_q || !estack || !specs) {
        free(node_vis);
        free(expr_vis);
        free(node_q);
        free(estack);
        free(specs);
        return false;
    }

    uint32_t qh = 0u;
    uint32_t qt = 0u;
    uint32_t spec_count = 0u;
    bool ok = true;

    node_vis[audit->target_node] = 1u;
    node_q[qt++] = audit->target_node;

    while (qh < qt && ok) {
        uint32_t cur_nid = node_q[qh++];
        uint32_t sp = 0u;

        uint32_t teid = env->decl_type_expr[cur_nid];
        if (teid < env->expr_cap && env->expr_kind[teid] != 0u && !expr_vis[teid]) {
            expr_vis[teid] = 1u;
            ok = push_expr_id(&estack, &sp, &stack_cap, teid);
        }

        /* For non-target, non-theorem definitions, also unfold their value body so
         * helper definitions hidden behind a top-level spec predicate are exposed. */
        if (ok && cur_nid != audit->target_node && dag->node_kind[cur_nid] != TARSKI_DECL_THEOREM) {
            uint32_t veid = env->decl_val_expr[cur_nid];
            if (veid < env->expr_cap && env->expr_kind[veid] != 0u && !expr_vis[veid]) {
                expr_vis[veid] = 1u;
                ok = push_expr_id(&estack, &sp, &stack_cap, veid);
            }
        }

        while (sp > 0u && ok) {
            uint32_t eid = estack[--sp];
            uint8_t ek = env->expr_kind[eid];

            if (ek == TARSKI_EXPR_CONST || ek == TARSKI_EXPR_PROJ) {
                uint32_t name_id = env->expr_name_id[eid];
                if (name_id < env->name_cap) {
                    uint32_t dep_nid = env->name_to_decl[name_id];
                    if (dep_nid != TARSKI_ID_NONE && dep_nid < decl_n && !node_vis[dep_nid]) {
                        node_vis[dep_nid] = 1u;
                        if ((dag->node_flags[dep_nid] & TARSKI_NODE_BOILERPLATE) == 0u) {
                            if (spec_count == spec_cap) {
                                uint32_t new_cap = spec_cap * 2u;
                                uint32_t *ns = (uint32_t *)realloc(specs, (size_t)new_cap * sizeof(uint32_t));
                                if (!ns) {
                                    ok = false;
                                    break;
                                }
                                specs = ns;
                                spec_cap = new_cap;
                            }
                            specs[spec_count++] = dep_nid;
                            node_q[qt++] = dep_nid;
                        }
                    }
                }
            }

            uint8_t cc = env->expr_child_count[eid];
            uint32_t kids[3] = { env->expr_c0[eid], env->expr_c1[eid], env->expr_c2[eid] };
            for (uint8_t k = 0u; k < cc && k < 3u; ++k) {
                uint32_t kid = kids[k];
                if (kid < env->expr_cap && env->expr_kind[kid] != 0u && !expr_vis[kid]) {
                    expr_vis[kid] = 1u;
                    if (!push_expr_id(&estack, &sp, &stack_cap, kid)) {
                        ok = false;
                        break;
                    }
                }
            }
        }
    }

    free(node_vis);
    free(expr_vis);
    free(node_q);
    free(estack);

    if (!ok) {
        free(specs);
        return false;
    }

    audit->spec_def_nodes = specs;
    audit->spec_def_count = spec_count;
    return true;
}

void tarski_audit_result_destroy(TarskiAuditResult *res) {
    if (!res) {
        return;
    }
    free(res->allowed_axioms);
    free(res->forbidden_axioms);
    free(res->custom_defs);
    free(res->spec_def_nodes);
    free(res->pruned_nodes);
    free(res->pruned_edges);
    memset(res, 0, sizeof(*res));
}