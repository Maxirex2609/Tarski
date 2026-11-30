#include "decompiler/attribution.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *tarski_attr_category_str(TarskiAttrCategory cat) {
    switch (cat) {
        case TARSKI_ATTR_LOCAL:     return "local";
        case TARSKI_ATTR_MATHLIB:   return "mathlib";
        case TARSKI_ATTR_STD:       return "std";
        case TARSKI_ATTR_INIT:      return "init";
        case TARSKI_ATTR_BATTERIES: return "batteries";
        case TARSKI_ATTR_LEAN:      return "lean";
        case TARSKI_ATTR_EXTERNAL:  return "external";
        default:                    return "unknown";
    }
}

static bool has_prefix(const char *s, const char *p) {
    return strncmp(s, p, strlen(p)) == 0;
}

static bool has_suffix(const char *s, const char *suf) {
    size_t slen = strlen(s);
    size_t suflen = strlen(suf);
    if (suflen > slen) return false;
    return memcmp(s + slen - suflen, suf, suflen) == 0;
}

static void extract_first_segment(const char *name, char *out, size_t cap) {
    if (!name || cap == 0u) return;
    const char *dot = strchr(name, '.');
    size_t len = dot ? (size_t)(dot - name) : strlen(name);
    if (len >= cap) len = cap - 1u;
    memcpy(out, name, len);
    out[len] = '\0';
}

static void extract_two_segments(const char *name, char *out, size_t cap) {
    if (!name || cap == 0u) return;
    const char *dot1 = strchr(name, '.');
    if (!dot1) {
        snprintf(out, cap, "%s", name);
        return;
    }
    const char *dot2 = strchr(dot1 + 1, '.');
    size_t len = dot2 ? (size_t)(dot2 - name) : strlen(name);
    if (len >= cap) len = cap - 1u;
    memcpy(out, name, len);
    out[len] = '\0';
}

static bool is_core_init_root(const char *seg) {
    static const char *const ROOTS[] = {
        "Nat", "Int", "Bool", "List", "Array", "String", "Char",
        "UInt8", "UInt16", "UInt32", "UInt64", "USize", "Float",
        "Option", "Sum", "Prod", "Unit", "PUnit", "Empty", "PEmpty",
        "ULift", "PLift", "Eq", "HEq", "And", "Or", "Not", "Iff",
        "True", "False", "Exists", "Subtype", "Sigma", "PSigma",
        "Fin", "BitVec", "Quot", "Quotient", "Setoid", "Classical",
        "Decidable", "DecidableEq", "BEq", "Ord", "LT", "LE", "GT", "GE",
        "Add", "Sub", "Mul", "Div", "Mod", "HAdd", "HSub", "HMul",
        "HDiv", "HMod", "HPow", "OfNat", "ToString", "Repr", "Inhabited",
        "Nonempty", "Functor", "Applicative", "Monad", "WellFounded",
        "Acc", "propext", "sorryAx", "System", "IO", "Subarray",
        "ByteArray", "FloatArray", "Task", "Thunk", "Function", "Ordering",
        "Membership", "GetElem", "LawfulBEq", "LawfulOrd", "AutoParams",
        "OutParam", "SemiOutParam", "OptParam", "SizeOf", "Id", "Neg",
        "Complement", "ShiftLeft", "ShiftRight", "AndOp", "OrOp", "XorOp",
        "Append", "HAppend", "Singleton", "Insert", "EmptyCollection",
        "ForIn", "Stream", "MonadLift", "MonadLiftT", "Pure", "Bind",
        "Seq", "SeqLeft", "SeqRight", "Coe", "CoeT", "CoeHTCT", "CoeTC",
        "CoeHead", "CoeTail", "CoeFun", "CoeSort", "CoeDep", "CoeOut"
    };
    size_t n = sizeof(ROOTS) / sizeof(ROOTS[0]);
    for (size_t i = 0u; i < n; ++i) {
        if (strcmp(seg, ROOTS[i]) == 0) return true;
    }
    return false;
}

static bool is_compiler_aux_upstream(const char *name) {
    if (!name || !name[0]) return true;
    if (strstr(name, ".match_") != NULL) return true;
    if (strstr(name, ".proof_") != NULL) return true;
    if (strstr(name, "._unsafe_rec") != NULL) return true;
    if (strstr(name, ".eq_") != NULL) return true;
    if (has_suffix(name, ".rec")) return true;
    if (has_suffix(name, ".recOn")) return true;
    if (has_suffix(name, ".casesOn")) return true;
    if (has_suffix(name, ".brecOn")) return true;
    if (has_suffix(name, ".below")) return true;
    if (has_suffix(name, ".ibelow")) return true;
    if (has_suffix(name, ".noConfusion")) return true;
    if (has_suffix(name, ".noConfusionType")) return true;
    if (has_suffix(name, ".ctorIdx")) return true;
    if (has_suffix(name, ".sizeOf_spec")) return true;
    if (has_suffix(name, ".inj")) return true;
    if (has_suffix(name, ".injEq")) return true;
    return false;
}

static void classify_node_namespace(
    const char *name,
    const char *target_root_ns,
    TarskiAttrCategory *out_cat,
    char out_area[128]
) {
    if (!name || !name[0]) {
        *out_cat = TARSKI_ATTR_LOCAL;
        snprintf(out_area, 128, "(anonymous)");
        return;
    }

    if (strcmp(name, "Mathlib") == 0 || has_prefix(name, "Mathlib.")) {
        *out_cat = TARSKI_ATTR_MATHLIB;
        extract_two_segments(name, out_area, 128);
        return;
    }
    if (strcmp(name, "Std") == 0 || has_prefix(name, "Std.")) {
        *out_cat = TARSKI_ATTR_STD;
        extract_two_segments(name, out_area, 128);
        return;
    }
    if (strcmp(name, "Init") == 0 || has_prefix(name, "Init.")) {
        *out_cat = TARSKI_ATTR_INIT;
        extract_two_segments(name, out_area, 128);
        return;
    }
    if (strcmp(name, "Batteries") == 0 || has_prefix(name, "Batteries.")) {
        *out_cat = TARSKI_ATTR_BATTERIES;
        extract_two_segments(name, out_area, 128);
        return;
    }
    if (strcmp(name, "Lean") == 0 || has_prefix(name, "Lean.")) {
        *out_cat = TARSKI_ATTR_LEAN;
        extract_two_segments(name, out_area, 128);
        return;
    }

    char seg1[128];
    extract_first_segment(name, seg1, sizeof(seg1));

    if (target_root_ns && target_root_ns[0] != '\0' && strcmp(seg1, target_root_ns) == 0) {
        *out_cat = TARSKI_ATTR_LOCAL;
        snprintf(out_area, 128, "%s", seg1);
        return;
    }

    if (is_core_init_root(seg1)) {
        *out_cat = TARSKI_ATTR_INIT;
        snprintf(out_area, 128, "Init.Core");
        return;
    }

    if (strchr(name, '.') != NULL) {
        *out_cat = TARSKI_ATTR_EXTERNAL;
        snprintf(out_area, 128, "%s", seg1);
        return;
    }

    *out_cat = TARSKI_ATTR_LOCAL;
    snprintf(out_area, 128, "(local)");
}

static int cmp_attr_group(const void *a, const void *b) {
    const TarskiAttrGroup *ga = (const TarskiAttrGroup *)a;
    const TarskiAttrGroup *gb = (const TarskiAttrGroup *)b;
    if (ga->transitive_count != gb->transitive_count) {
        return (ga->transitive_count > gb->transitive_count) ? -1 : 1;
    }
    if (ga->direct_count != gb->direct_count) {
        return (ga->direct_count > gb->direct_count) ? -1 : 1;
    }
    return strcmp(ga->namespace_area, gb->namespace_area);
}

static int cmp_load_bearing(const void *a, const void *b) {
    const TarskiAttrLoadBearing *la = (const TarskiAttrLoadBearing *)a;
    const TarskiAttrLoadBearing *lb = (const TarskiAttrLoadBearing *)b;
    if (la->cone_in_degree != lb->cone_in_degree) {
        return (la->cone_in_degree > lb->cone_in_degree) ? -1 : 1;
    }
    if (la->is_direct != lb->is_direct) {
        return la->is_direct ? -1 : 1;
    }
    bool a_thm = (la->kind == TARSKI_DECL_THEOREM);
    bool b_thm = (lb->kind == TARSKI_DECL_THEOREM);
    if (a_thm != b_thm) {
        return a_thm ? -1 : 1;
    }
    return strcmp(la->name, lb->name);
}

bool tarski_attribution_build(
    const TarskiDag *dag,
    const TarskiAuditResult *audit,
    TarskiAttribution *out
) {
    if (!out) return false;
    memset(out, 0, sizeof(*out));
    if (!dag || !audit || !audit->target_found || audit->target_node >= dag->node_count) {
        return true;
    }

    uint32_t n = dag->node_count;
    uint32_t target = audit->target_node;
    const char *target_name = tarski_dag_node_name(dag, target);
    extract_first_segment(target_name, out->target_root_ns, sizeof(out->target_root_ns));

    uint8_t *in_cone = (uint8_t *)calloc(n, sizeof(uint8_t));
    uint8_t *is_direct = (uint8_t *)calloc(n, sizeof(uint8_t));
    uint32_t *cone_in_deg = (uint32_t *)calloc(n, sizeof(uint32_t));
    uint32_t *queue = (uint32_t *)malloc((size_t)n * sizeof(uint32_t));
    if (!in_cone || !is_direct || !cone_in_deg || !queue) {
        free(in_cone);
        free(is_direct);
        free(cone_in_deg);
        free(queue);
        return false;
    }

    uint32_t q_head = 0u;
    uint32_t q_tail = 0u;
    in_cone[target] = 1u;
    queue[q_tail++] = target;

    for (uint32_t e = dag->row_ptr[target]; e < dag->row_ptr[target + 1u]; ++e) {
        uint32_t v = dag->col_idx[e];
        if (v < n && v != target) {
            is_direct[v] = 1u;
        }
    }

    while (q_head < q_tail) {
        uint32_t u = queue[q_head++];
        for (uint32_t e = dag->row_ptr[u]; e < dag->row_ptr[u + 1u]; ++e) {
            uint32_t v = dag->col_idx[e];
            if (v >= n) continue;
            if (v != target && u != v) {
                cone_in_deg[v]++;
            }
            if (!in_cone[v]) {
                in_cone[v] = 1u;
                queue[q_tail++] = v;
            }
        }
    }

    uint32_t group_cap = 32u;
    TarskiAttrGroup *groups = (TarskiAttrGroup *)calloc(group_cap, sizeof(TarskiAttrGroup));
    if (!groups) {
        free(in_cone);
        free(is_direct);
        free(cone_in_deg);
        free(queue);
        return false;
    }
    uint32_t group_count = 0u;

    uint32_t cand_cap = 64u;
    uint32_t cand_count = 0u;
    TarskiAttrLoadBearing *cands = (TarskiAttrLoadBearing *)malloc(
        (size_t)cand_cap * sizeof(TarskiAttrLoadBearing)
    );
    if (!cands) {
        free(groups);
        free(in_cone);
        free(is_direct);
        free(cone_in_deg);
        free(queue);
        return false;
    }

    for (uint32_t i = 1u; i < q_tail; ++i) {
        uint32_t v = queue[i];
        const char *vname = tarski_dag_node_name(dag, v);
        TarskiAttrCategory cat = TARSKI_ATTR_LOCAL;
        char area[128];
        classify_node_namespace(vname, out->target_root_ns, &cat, area);

        out->total_dependencies++;
        if (is_direct[v]) out->direct_dependencies++;

        switch (cat) {
            case TARSKI_ATTR_LOCAL:     out->local_count++; break;
            case TARSKI_ATTR_MATHLIB:   out->mathlib_count++; break;
            case TARSKI_ATTR_STD:       out->std_count++; break;
            case TARSKI_ATTR_INIT:      out->init_count++; break;
            case TARSKI_ATTR_BATTERIES: out->batteries_count++; break;
            case TARSKI_ATTR_LEAN:      out->lean_count++; break;
            case TARSKI_ATTR_EXTERNAL:  out->external_count++; break;
        }

        uint32_t gidx = group_count;
        for (uint32_t g = 0u; g < group_count; ++g) {
            if (groups[g].category == cat && strcmp(groups[g].namespace_area, area) == 0) {
                gidx = g;
                break;
            }
        }
        if (gidx == group_count) {
            if (group_count == group_cap) {
                uint32_t new_cap = group_cap * 2u;
                TarskiAttrGroup *ng = (TarskiAttrGroup *)realloc(
                    groups, (size_t)new_cap * sizeof(TarskiAttrGroup)
                );
                if (!ng) {
                    free(cands);
                    free(groups);
                    free(in_cone);
                    free(is_direct);
                    free(cone_in_deg);
                    free(queue);
                    return false;
                }
                groups = ng;
                group_cap = new_cap;
            }
            memset(&groups[gidx], 0, sizeof(groups[gidx]));
            snprintf(groups[gidx].namespace_area, sizeof(groups[gidx].namespace_area), "%s", area);
            groups[gidx].category = cat;
            group_count++;
        }

        groups[gidx].transitive_count++;
        if (is_direct[v]) groups[gidx].direct_count++;

        TarskiDeclKind k = dag->node_kind[v];
        if (k == TARSKI_DECL_THEOREM) {
            groups[gidx].theorem_count++;
        } else if (k == TARSKI_DECL_AXIOM) {
            groups[gidx].axiom_count++;
        } else {
            groups[gidx].def_count++;
        }

        if (cat != TARSKI_ATTR_LOCAL && !is_compiler_aux_upstream(vname)) {
            if (cand_count == cand_cap) {
                uint32_t new_cap = cand_cap * 2u;
                TarskiAttrLoadBearing *nc = (TarskiAttrLoadBearing *)realloc(
                    cands, (size_t)new_cap * sizeof(TarskiAttrLoadBearing)
                );
                if (!nc) {
                    free(cands);
                    free(groups);
                    free(in_cone);
                    free(is_direct);
                    free(cone_in_deg);
                    free(queue);
                    return false;
                }
                cands = nc;
                cand_cap = new_cap;
            }
            TarskiAttrLoadBearing *c = &cands[cand_count++];
            c->node_id = v;
            snprintf(c->name, sizeof(c->name), "%s", vname);
            snprintf(c->area, sizeof(c->area), "%s", area);
            c->category = cat;
            c->kind = k;
            c->cone_in_degree = cone_in_deg[v];
            c->is_direct = (is_direct[v] != 0u);
        }
    }

    if (group_count > 1u) {
        qsort(groups, group_count, sizeof(TarskiAttrGroup), cmp_attr_group);
    }
    if (cand_count > 1u) {
        qsort(cands, cand_count, sizeof(TarskiAttrLoadBearing), cmp_load_bearing);
    }

    uint32_t keep = (cand_count < TARSKI_ATTR_TOP_K) ? cand_count : TARSKI_ATTR_TOP_K;
    for (uint32_t i = 0u; i < keep; ++i) {
        out->top_upstream[i] = cands[i];
    }
    out->top_upstream_count = keep;
    out->groups = groups;
    out->group_count = group_count;
    out->computed = true;

    free(cands);
    free(in_cone);
    free(is_direct);
    free(cone_in_deg);
    free(queue);
    return true;
}

void tarski_attribution_destroy(TarskiAttribution *attr) {
    if (!attr) return;
    free(attr->groups);
    memset(attr, 0, sizeof(*attr));
}