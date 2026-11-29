#include "decompiler/dag.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct DagBuilder {
    TarskiIntern *intern;

    /* lean4export `in` ID -> TarskiSymId */
    TarskiSymId *name_to_sym;
    uint32_t name_cap;

    /* lean4export `ie` ID -> SoA expression arrays */
    uint8_t *expr_kind;
    TarskiSymId *expr_const_sym;
    uint32_t *expr_child0;
    uint32_t *expr_child1;
    uint32_t *expr_child2;
    uint8_t *expr_child_count;
    uint32_t expr_cap;

    /* Declarations collected during streaming */
    TarskiSymId *node_sym;
    TarskiDeclKind *node_kind;
    uint16_t *node_flags;
    uint32_t *node_type_expr;
    uint32_t *node_val_expr;
    uint32_t node_count;
    uint32_t node_cap;

    /* Reusable scratch buffer for building hierarchical dotted names */
    char *name_buf;
    size_t name_buf_cap;
    bool oom;
} DagBuilder;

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
           strcmp(name, "Lean.trustCompiler") == 0 ||
           strstr(name, "_native") != NULL;
}

static bool is_boilerplate_name(const char *name) {
    static const char *const PREFIXES[] = {
        "Init.", "Std.", "Lean.", "Mathlib.", "Batteries.",
        "_private.Init.", "_private.Std.", "_private.Lean.",
        "_private.Mathlib.", "_private.Batteries.",
        "Qq.", "Aesop.", "ProofWidgets.", "Classical.", "Quot.",
        "Nat.", "Int.", "Bool.", "List.", "Array.", "Option.",
        "Eq.", "HEq.", "And.", "Or.", "Not.", "Iff.", "Exists.", "Subtype.",
        "Prod.", "PProd.", "Sum.", "Sigma.", "PSigma.", "Fin.", "String.", "Char.",
        "Unit.", "PUnit.", "True.", "False.", "Empty.", "PEmpty.",
        "Decidable.", "Nonempty.", "BitVec.", "ByteArray.", "Substring.",
        "UInt8.", "UInt16.", "UInt32.", "UInt64.", "USize.",
        "WellFounded.", "WellFoundedRelation.", "Acc.", "Function.", "Pi.",
        "Add.", "HAdd.", "Sub.", "HSub.", "Mul.", "HMul.", "Div.", "HDiv.",
        "Mod.", "HMod.", "Pow.", "HPow.", "NatPow.", "Neg.", "LT.", "LE.", "GT.", "GE.",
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
        "Decidable", "DecidableEq", "Nonempty", "BitVec", "ByteArray",
        "UInt8", "UInt16", "UInt32", "UInt64", "USize", "propext",
        "Add", "HAdd", "Sub", "HSub", "Mul", "HMul", "Div", "HDiv",
        "Mod", "HMod", "Pow", "HPow", "NatPow", "Neg", "LT", "LE", "GT", "GE",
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
    return false;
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

static bool ensure_name_cap(DagBuilder *b, uint32_t id) {
    if (id < b->name_cap) {
        return true;
    }
    uint32_t new_cap = (b->name_cap == 0u) ? 256u : b->name_cap;
    while (new_cap <= id) {
        if (new_cap > (UINT32_MAX / 2u)) {
            return false;
        }
        new_cap *= 2u;
    }
    TarskiSymId *p = (TarskiSymId *)realloc(b->name_to_sym, (size_t)new_cap * sizeof(TarskiSymId));
    if (!p) {
        return false;
    }
    for (uint32_t i = b->name_cap; i < new_cap; ++i) {
        p[i] = TARSKI_SYM_INVALID;
    }
    b->name_to_sym = p;
    b->name_cap = new_cap;
    return true;
}

static bool ensure_expr_cap(DagBuilder *b, uint32_t id) {
    if (id < b->expr_cap) {
        return true;
    }
    uint32_t new_cap = (b->expr_cap == 0u) ? 256u : b->expr_cap;
    while (new_cap <= id) {
        if (new_cap > (UINT32_MAX / 2u)) {
            return false;
        }
        new_cap *= 2u;
    }

    uint8_t *ek = (uint8_t *)realloc(b->expr_kind, (size_t)new_cap * sizeof(uint8_t));
    if (!ek) return false;
    b->expr_kind = ek;

    TarskiSymId *cs = (TarskiSymId *)realloc(b->expr_const_sym, (size_t)new_cap * sizeof(TarskiSymId));
    if (!cs) return false;
    b->expr_const_sym = cs;

    uint32_t *c0 = (uint32_t *)realloc(b->expr_child0, (size_t)new_cap * sizeof(uint32_t));
    if (!c0) return false;
    b->expr_child0 = c0;

    uint32_t *c1 = (uint32_t *)realloc(b->expr_child1, (size_t)new_cap * sizeof(uint32_t));
    if (!c1) return false;
    b->expr_child1 = c1;

    uint32_t *c2 = (uint32_t *)realloc(b->expr_child2, (size_t)new_cap * sizeof(uint32_t));
    if (!c2) return false;
    b->expr_child2 = c2;

    uint8_t *cc = (uint8_t *)realloc(b->expr_child_count, (size_t)new_cap * sizeof(uint8_t));
    if (!cc) return false;
    b->expr_child_count = cc;

    for (uint32_t i = b->expr_cap; i < new_cap; ++i) {
        b->expr_kind[i] = (uint8_t)TARSKI_EXPR_LEAF;
        b->expr_const_sym[i] = TARSKI_SYM_INVALID;
        b->expr_child0[i] = TARSKI_ID_NONE;
        b->expr_child1[i] = TARSKI_ID_NONE;
        b->expr_child2[i] = TARSKI_ID_NONE;
        b->expr_child_count[i] = 0u;
    }
    b->expr_cap = new_cap;
    return true;
}

static bool ensure_node_cap(DagBuilder *b) {
    if (b->node_count < b->node_cap) {
        return true;
    }
    uint32_t new_cap = (b->node_cap == 0u) ? 128u : (b->node_cap * 2u);

    TarskiSymId *ns = (TarskiSymId *)realloc(b->node_sym, (size_t)new_cap * sizeof(TarskiSymId));
    if (!ns) return false;
    b->node_sym = ns;

    TarskiDeclKind *nk = (TarskiDeclKind *)realloc(b->node_kind, (size_t)new_cap * sizeof(TarskiDeclKind));
    if (!nk) return false;
    b->node_kind = nk;

    uint16_t *nf = (uint16_t *)realloc(b->node_flags, (size_t)new_cap * sizeof(uint16_t));
    if (!nf) return false;
    b->node_flags = nf;

    uint32_t *nt = (uint32_t *)realloc(b->node_type_expr, (size_t)new_cap * sizeof(uint32_t));
    if (!nt) return false;
    b->node_type_expr = nt;

    uint32_t *nv = (uint32_t *)realloc(b->node_val_expr, (size_t)new_cap * sizeof(uint32_t));
    if (!nv) return false;
    b->node_val_expr = nv;

    b->node_cap = new_cap;
    return true;
}

static bool ensure_name_buf(DagBuilder *b, size_t needed) {
    if (needed <= b->name_buf_cap) {
        return true;
    }
    size_t new_cap = (b->name_buf_cap == 0u) ? 256u : b->name_buf_cap;
    while (new_cap < needed) {
        new_cap *= 2u;
    }
    char *p = (char *)realloc(b->name_buf, new_cap);
    if (!p) {
        return false;
    }
    b->name_buf = p;
    b->name_buf_cap = new_cap;
    return true;
}

static bool builder_intern_joined_name(DagBuilder *b, uint32_t id, uint32_t pre_id, const char *part, size_t part_len) {
    if (!ensure_name_cap(b, id)) {
        return false;
    }
    const char *pre_str = NULL;
    size_t pre_len = 0u;
    if (pre_id != 0u && pre_id < b->name_cap && b->name_to_sym[pre_id] != TARSKI_SYM_INVALID) {
        TarskiSymId pre_sym = b->name_to_sym[pre_id];
        pre_str = tarski_intern_str(b->intern, pre_sym);
        pre_len = (size_t)tarski_intern_len(b->intern, pre_sym);
    }

    size_t total = (pre_len > 0u) ? (pre_len + 1u + part_len) : part_len;
    if (!ensure_name_buf(b, total + 1u)) {
        return false;
    }

    size_t off = 0u;
    if (pre_len > 0u) {
        memcpy(b->name_buf, pre_str, pre_len);
        b->name_buf[pre_len] = '.';
        off = pre_len + 1u;
    }
    if (part_len > 0u) {
        memcpy(b->name_buf + off, part, part_len);
    }
    b->name_buf[total] = '\0';

    TarskiSymId sym = tarski_intern_put(b->intern, b->name_buf, total);
    if (sym == TARSKI_SYM_INVALID) {
        return false;
    }
    b->name_to_sym[id] = sym;
    return true;
}

static bool on_export_event(const TarskiExportEvent *ev, void *ctx) {
    DagBuilder *b = (DagBuilder *)ctx;

    if (ev->kind == TARSKI_EV_NAME_STR) {
        if (!builder_intern_joined_name(
                b, ev->data.name_str.id, ev->data.name_str.pre_id,
                ev->data.name_str.str, ev->data.name_str.str_len)) {
            b->oom = true;
            return false;
        }
    } else if (ev->kind == TARSKI_EV_NAME_NUM) {
        char num_buf[32];
        int n = snprintf(num_buf, sizeof(num_buf), "%llu", (unsigned long long)ev->data.name_num.num);
        if (n < 0 || !builder_intern_joined_name(b, ev->data.name_num.id, ev->data.name_num.pre_id, num_buf, (size_t)n)) {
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
        b->expr_child0[eid] = ev->data.expr.children[0];
        b->expr_child1[eid] = ev->data.expr.children[1];
        b->expr_child2[eid] = ev->data.expr.children[2];
        b->expr_child_count[eid] = ev->data.expr.child_count;
    } else if (ev->kind == TARSKI_EV_DECL) {
        uint32_t nid = ev->data.decl.name_id;
        if (nid >= b->name_cap || b->name_to_sym[nid] == TARSKI_SYM_INVALID) {
            return true;
        }
        if (!ensure_node_cap(b)) {
            b->oom = true;
            return false;
        }
        TarskiSymId sym = b->name_to_sym[nid];
        const char *name = tarski_intern_str(b->intern, sym);
        uint32_t idx = b->node_count++;
        b->node_sym[idx] = sym;
        b->node_kind[idx] = ev->data.decl.decl_kind;
        b->node_flags[idx] = classify_node(name, ev->data.decl.decl_kind);
        b->node_type_expr[idx] = ev->data.decl.type_expr_id;
        b->node_val_expr[idx] = ev->data.decl.value_expr_id;
    }
    return true;
}

static void builder_free_temps(DagBuilder *b) {
    free(b->name_to_sym);
    free(b->expr_kind);
    free(b->expr_const_sym);
    free(b->expr_child0);
    free(b->expr_child1);
    free(b->expr_child2);
    free(b->expr_child_count);
    free(b->node_type_expr);
    free(b->node_val_expr);
    free(b->name_buf);
}

static void hash_expr_subtree(
    const DagBuilder *b,
    uint32_t root_eid,
    uint8_t out_hash[TARSKI_SHA256_DIGEST_SIZE],
    uint32_t *stack,
    uint32_t stack_cap
) {
    TarskiSha256Ctx ctx;
    tarski_sha256_init(&ctx);

    if (root_eid == TARSKI_ID_NONE || root_eid >= b->expr_cap) {
        const char *none_tag = "NONE";
        tarski_sha256_update(&ctx, none_tag, 4u);
        tarski_sha256_final(&ctx, out_hash);
        return;
    }

    uint32_t sp = 0u;
    stack[sp++] = root_eid;
    uint32_t steps = 0u;
    const uint32_t MAX_STEPS = 250000u;

    while (sp > 0u && steps < MAX_STEPS) {
        uint32_t eid = stack[--sp];
        steps++;

        uint8_t hdr[2] = { b->expr_kind[eid], b->expr_child_count[eid] };
        tarski_sha256_update(&ctx, hdr, sizeof(hdr));

        TarskiSymId csym = b->expr_const_sym[eid];
        if (csym != TARSKI_SYM_INVALID) {
            const char *cname = tarski_intern_str(b->intern, csym);
            uint32_t clen = tarski_intern_len(b->intern, csym);
            if (cname) {
                tarski_sha256_update(&ctx, cname, (size_t)clen + 1u);
            }
        }

        uint8_t cc = b->expr_child_count[eid];
        uint32_t ch[3] = { b->expr_child0[eid], b->expr_child1[eid], b->expr_child2[eid] };
        for (int i = (int)cc - 1; i >= 0; --i) {
            uint32_t cid = ch[i];
            if (cid != TARSKI_ID_NONE && cid < b->expr_cap && sp < stack_cap) {
                stack[sp++] = cid;
            }
        }
    }

    tarski_sha256_final(&ctx, out_hash);
}

static bool finalize_csr(TarskiDag *dag, DagBuilder *b) {
    uint32_t sym_count = tarski_intern_count(&dag->intern);
    uint32_t sym_cap = (sym_count == 0u) ? 1u : sym_count;
    dag->sym_to_node = (uint32_t *)malloc((size_t)sym_cap * sizeof(uint32_t));
    if (!dag->sym_to_node) {
        return false;
    }
    memset(dag->sym_to_node, 0xFF, (size_t)sym_cap * sizeof(uint32_t));
    dag->sym_to_node_cap = sym_cap;

    for (uint32_t u = 0u; u < b->node_count; ++u) {
        TarskiSymId s = b->node_sym[u];
        if (s < sym_cap) {
            dag->sym_to_node[s] = u;
        }
    }

    dag->node_sym = b->node_sym;
    dag->node_kind = b->node_kind;
    dag->node_flags = b->node_flags;
    dag->node_count = b->node_count;

    b->node_sym = NULL;
    b->node_kind = NULL;
    b->node_flags = NULL;

    size_t hash_count = (dag->node_count > 0u) ? (size_t)dag->node_count : 1u;
    dag->node_type_hash = calloc(hash_count, sizeof(*dag->node_type_hash));
    dag->node_val_hash  = calloc(hash_count, sizeof(*dag->node_val_hash));
    dag->row_ptr = (uint32_t *)calloc((size_t)dag->node_count + 1u, sizeof(uint32_t));
    if (!dag->node_type_hash || !dag->node_val_hash || !dag->row_ptr) {
        return false;
    }

    uint32_t edge_cap = (dag->node_count > 64u) ? (dag->node_count * 4u) : 256u;
    uint32_t *col_idx = (uint32_t *)malloc((size_t)edge_cap * sizeof(uint32_t));
    uint32_t *expr_stamp = (uint32_t *)calloc((size_t)(b->expr_cap > 0u ? b->expr_cap : 1u), sizeof(uint32_t));
    uint32_t *node_stamp = (uint32_t *)calloc((size_t)(dag->node_count > 0u ? dag->node_count : 1u), sizeof(uint32_t));
    uint32_t stack_cap = (b->expr_cap > 64u) ? b->expr_cap : 64u;
    uint32_t *stack = (uint32_t *)malloc((size_t)stack_cap * sizeof(uint32_t));

    if (!col_idx || !expr_stamp || !node_stamp || !stack) {
        free(col_idx);
        free(expr_stamp);
        free(node_stamp);
        free(stack);
        return false;
    }

    uint32_t edge_count = 0u;
    uint32_t cur_stamp = 0u;

    for (uint32_t u = 0u; u < dag->node_count; ++u) {
        hash_expr_subtree(b, b->node_type_expr[u], dag->node_type_hash[u], stack, stack_cap);
        if (dag->node_kind[u] == TARSKI_DECL_DEF || dag->node_kind[u] == TARSKI_DECL_OPAQUE) {
            hash_expr_subtree(b, b->node_val_expr[u], dag->node_val_hash[u], stack, stack_cap);
        } else {
            hash_expr_subtree(b, TARSKI_ID_NONE, dag->node_val_hash[u], stack, stack_cap);
        }

        dag->row_ptr[u] = edge_count;
        cur_stamp++;
        uint32_t sp = 0u;

        uint32_t roots[2] = { b->node_type_expr[u], b->node_val_expr[u] };
        for (int r = 0; r < 2; ++r) {
            uint32_t root = roots[r];
            if (root != TARSKI_ID_NONE && root < b->expr_cap && expr_stamp[root] != cur_stamp) {
                expr_stamp[root] = cur_stamp;
                stack[sp++] = root;
            }
        }

        while (sp > 0u) {
            uint32_t eid = stack[--sp];
            TarskiSymId csym = b->expr_const_sym[eid];
            if (csym != TARSKI_SYM_INVALID && csym < dag->sym_to_node_cap) {
                uint32_t v = dag->sym_to_node[csym];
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
                            return false;
                        }
                        col_idx = nc;
                        edge_cap = new_ecap;
                    }
                    col_idx[edge_count++] = v;
                }
            }

            uint8_t cc = b->expr_child_count[eid];
            uint32_t ch[3] = { b->expr_child0[eid], b->expr_child1[eid], b->expr_child2[eid] };
            for (uint8_t i = 0u; i < cc; ++i) {
                uint32_t cid = ch[i];
                if (cid != TARSKI_ID_NONE && cid < b->expr_cap && expr_stamp[cid] != cur_stamp) {
                    expr_stamp[cid] = cur_stamp;
                    stack[sp++] = cid;
                }
            }
        }
    }

    dag->row_ptr[dag->node_count] = edge_count;
    dag->col_idx = col_idx;
    dag->edge_count = edge_count;

    free(expr_stamp);
    free(node_stamp);
    free(stack);
    return true;
}

static bool dag_build_internal(TarskiDag *dag, const char *path, const char *buf, size_t len) {
    if (!dag) {
        return false;
    }
    memset(dag, 0, sizeof(*dag));
    if (!tarski_intern_init(&dag->intern, 256u)) {
        return false;
    }

    DagBuilder b;
    memset(&b, 0, sizeof(b));
    b.intern = &dag->intern;

    bool parsed = path
        ? tarski_ndjson_parse_file(path, on_export_event, &b, &dag->stream_stats)
        : tarski_ndjson_parse_buffer(buf, len, on_export_event, &b, &dag->stream_stats);

    if (!parsed || b.oom) {
        free(b.node_sym);
        free(b.node_kind);
        free(b.node_flags);
        builder_free_temps(&b);
        tarski_dag_destroy(dag);
        return false;
    }

    bool csr_ok = finalize_csr(dag, &b);
    builder_free_temps(&b);
    if (!csr_ok) {
        tarski_dag_destroy(dag);
        return false;
    }
    return true;
}

bool tarski_dag_build_from_buffer(TarskiDag *dag, const char *buf, size_t len) {
    return dag_build_internal(dag, NULL, buf, len);
}

bool tarski_dag_build_from_file(TarskiDag *dag, const char *path) {
    return dag_build_internal(dag, path, NULL, 0u);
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
    /* When auditing a namespaced project target (e.g. `TarskiDemo.double_add`),
     * bare root-namespace declarations with no '.' (like `dite_eq_left`, `iff_self`,
     * `forall_congr`, `true_and`) are Lean 4 Init/Prelude micro-plumbing and are
     * collapsed into clean transitive edges unless `--show-internals` is passed. */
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

void tarski_audit_result_destroy(TarskiAuditResult *res) {
    if (!res) {
        return;
    }
    free(res->allowed_axioms);
    free(res->forbidden_axioms);
    free(res->custom_defs);
    free(res->pruned_nodes);
    free(res->pruned_edges);
    memset(res, 0, sizeof(*res));
}