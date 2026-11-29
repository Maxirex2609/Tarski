cat << 'EOF' > ~/tarski/decompiler/ladder.c
#include "decompiler/ladder.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *tarski_ladder_tier_str(TarskiLadderTier tier) {
    switch (tier) {
        case TARSKI_TIER_GROUND_FLOOR:    return "Ground Floor";
        case TARSKI_TIER_BUILDING_BLOCKS: return "Building Blocks";
        case TARSKI_TIER_STEPPING_STONES: return "Stepping Stones";
        case TARSKI_TIER_SUMMIT:          return "Summit";
        default:                          return "Unknown";
    }
}

static TarskiLadderTier classify_tier(
    const TarskiDag *dag,
    const TarskiAuditResult *audit,
    uint32_t nid
) {
    if (audit->target_found && nid == audit->target_node) {
        return TARSKI_TIER_SUMMIT;
    }
    if (dag->node_kind[nid] == TARSKI_DECL_AXIOM ||
        (dag->node_flags[nid] & (TARSKI_NODE_AXIOM_ALLOWED | TARSKI_NODE_AXIOM_FORBIDDEN)) != 0u) {
        return TARSKI_TIER_GROUND_FLOOR;
    }
    if (dag->node_kind[nid] == TARSKI_DECL_THEOREM) {
        return TARSKI_TIER_STEPPING_STONES;
    }
    return TARSKI_TIER_BUILDING_BLOCKS;
}

typedef struct LocalEdge {
    uint32_t prereq;
    uint32_t dep;
} LocalEdge;

static int cmp_local_edge(const void *a, const void *b) {
    const LocalEdge *ea = (const LocalEdge *)a;
    const LocalEdge *eb = (const LocalEdge *)b;
    if (ea->prereq != eb->prereq) return (ea->prereq < eb->prereq) ? -1 : 1;
    if (ea->dep != eb->dep) return (ea->dep < eb->dep) ? -1 : 1;
    return 0;
}

static int cmp_u32(const void *a, const void *b) {
    uint32_t ua = *(const uint32_t *)a;
    uint32_t ub = *(const uint32_t *)b;
    return (ua < ub) ? -1 : ((ua > ub) ? 1 : 0);
}

static int cmp_ready_node(
    uint32_t a,
    uint32_t b,
    const TarskiLadderTier *tiers,
    const char *const *names
) {
    if (tiers[a] != tiers[b]) {
        return (tiers[a] < tiers[b]) ? -1 : 1;
    }
    int c = strcmp(names[a], names[b]);
    if (c != 0) return c;
    return (a < b) ? -1 : ((a > b) ? 1 : 0);
}

static void heap_push(
    uint32_t *heap,
    uint32_t *heap_len,
    uint32_t val,
    const TarskiLadderTier *tiers,
    const char *const *names
) {
    uint32_t idx = (*heap_len)++;
    heap[idx] = val;
    while (idx > 0u) {
        uint32_t parent = (idx - 1u) / 2u;
        if (cmp_ready_node(heap[idx], heap[parent], tiers, names) < 0) {
            uint32_t tmp = heap[idx];
            heap[idx] = heap[parent];
            heap[parent] = tmp;
            idx = parent;
        } else {
            break;
        }
    }
}

static uint32_t heap_pop(
    uint32_t *heap,
    uint32_t *heap_len,
    const TarskiLadderTier *tiers,
    const char *const *names
) {
    uint32_t top = heap[0];
    uint32_t n = --(*heap_len);
    if (n > 0u) {
        heap[0] = heap[n];
        uint32_t idx = 0u;
        for (;;) {
            uint32_t left = 2u * idx + 1u;
            uint32_t right = left + 1u;
            uint32_t best = idx;
            if (left < n && cmp_ready_node(heap[left], heap[best], tiers, names) < 0) {
                best = left;
            }
            if (right < n && cmp_ready_node(heap[right], heap[best], tiers, names) < 0) {
                best = right;
            }
            if (best == idx) break;
            uint32_t tmp = heap[idx];
            heap[idx] = heap[best];
            heap[best] = tmp;
            idx = best;
        }
    }
    return top;
}

bool tarski_ladder_build(
    const TarskiDag *dag,
    const TarskiAuditResult *audit,
    TarskiLadder *out
) {
    if (!dag || !audit || !out) return false;
    memset(out, 0, sizeof(*out));

    uint32_t n = audit->pruned_node_count;
    if (n == 0u) return true;

    uint32_t *nid_to_local = (uint32_t *)malloc((size_t)dag->node_count * sizeof(uint32_t));
    TarskiLadderTier *tiers = (TarskiLadderTier *)malloc((size_t)n * sizeof(TarskiLadderTier));
    const char **names = (const char **)malloc((size_t)n * sizeof(const char *));
    uint32_t *in_deg = (uint32_t *)calloc((size_t)n, sizeof(uint32_t));
    uint32_t *out_deg = (uint32_t *)calloc((size_t)n, sizeof(uint32_t));
    uint32_t *fwd_ptr = (uint32_t *)calloc((size_t)n + 1u, sizeof(uint32_t));
    uint32_t *heap = (uint32_t *)malloc((size_t)n * sizeof(uint32_t));
    uint8_t *placed = (uint8_t *)calloc((size_t)n, sizeof(uint8_t));
    uint32_t *order = (uint32_t *)malloc((size_t)n * sizeof(uint32_t));
    uint32_t *local_to_step = (uint32_t *)malloc((size_t)n * sizeof(uint32_t));
    LocalEdge *edges = (audit->pruned_edge_count > 0u)
        ? (LocalEdge *)malloc((size_t)audit->pruned_edge_count * sizeof(LocalEdge))
        : NULL;

    bool ok = nid_to_local && tiers && names && in_deg && out_deg &&
              fwd_ptr && heap && placed && order && local_to_step &&
              (audit->pruned_edge_count == 0u || edges != NULL);
    uint32_t *fwd_col = NULL;

    if (ok) {
        for (uint32_t i = 0u; i < dag->node_count; ++i) {
            nid_to_local[i] = UINT32_MAX;
        }
        for (uint32_t i = 0u; i < n; ++i) {
            uint32_t nid = audit->pruned_nodes[i];
            nid_to_local[nid] = i;
            tiers[i] = classify_tier(dag, audit, nid);
            names[i] = tarski_dag_node_name(dag, nid);
        }

        /* Collect deduplicated prerequisite -> dependent edges (pruned_edge: from depends on to). */
        uint32_t ec = 0u;
        for (uint32_t i = 0u; i < audit->pruned_edge_count; ++i) {
            uint32_t from_nid = audit->pruned_edges[i].from;
            uint32_t to_nid = audit->pruned_edges[i].to;
            if (from_nid >= dag->node_count || to_nid >= dag->node_count) continue;
            uint32_t dep = nid_to_local[from_nid];
            uint32_t pre = nid_to_local[to_nid];
            if (dep == UINT32_MAX || pre == UINT32_MAX || dep == pre) continue;
            edges[ec].prereq = pre;
            edges[ec].dep = dep;
            ec++;
        }

        if (ec > 1u) {
            qsort(edges, (size_t)ec, sizeof(LocalEdge), cmp_local_edge);
            uint32_t uniq = 0u;
            for (uint32_t i = 0u; i < ec; ++i) {
                if (uniq == 0u ||
                    edges[i].prereq != edges[uniq - 1u].prereq ||
                    edges[i].dep != edges[uniq - 1u].dep) {
                    edges[uniq++] = edges[i];
                }
            }
            ec = uniq;
        }

        for (uint32_t i = 0u; i < ec; ++i) {
            out_deg[edges[i].prereq]++;
            in_deg[edges[i].dep]++;
        }

        for (uint32_t i = 0u; i < n; ++i) {
            fwd_ptr[i + 1u] = fwd_ptr[i] + out_deg[i];
        }
        if (ec > 0u) {
            fwd_col = (uint32_t *)malloc((size_t)ec * sizeof(uint32_t));
            if (!fwd_col) ok = false;
        }

        if (ok) {
            uint32_t *cursor = (uint32_t *)malloc((size_t)n * sizeof(uint32_t));
            if (!cursor) {
                ok = false;
            } else {
                memcpy(cursor, fwd_ptr, (size_t)n * sizeof(uint32_t));
                for (uint32_t i = 0u; i < ec; ++i) {
                    fwd_col[cursor[edges[i].prereq]++] = edges[i].dep;
                }
                free(cursor);

                /* Kahn's algorithm with deterministic (tier, name) min-heap. */
                uint32_t heap_len = 0u;
                for (uint32_t i = 0u; i < n; ++i) {
                    if (in_deg[i] == 0u) {
                        heap_push(heap, &heap_len, i, tiers, names);
                    }
                }

                uint32_t emitted = 0u;
                while (emitted < n) {
                    uint32_t u;
                    if (heap_len > 0u) {
                        u = heap_pop(heap, &heap_len, tiers, names);
                    } else {
                        /* Deterministic cycle break: smallest (in_deg, tier, name). */
                        out->had_cycle = true;
                        uint32_t best = UINT32_MAX;
                        for (uint32_t i = 0u; i < n; ++i) {
                            if (placed[i]) continue;
                            if (best == UINT32_MAX ||
                                in_deg[i] < in_deg[best] ||
                                (in_deg[i] == in_deg[best] &&
                                 cmp_ready_node(i, best, tiers, names) < 0)) {
                                best = i;
                            }
                        }
                        u = best;
                    }

                    if (placed[u]) continue;
                    placed[u] = 1u;
                    local_to_step[u] = emitted;
                    order[emitted++] = u;

                    for (uint32_t e = fwd_ptr[u]; e < fwd_ptr[u + 1u]; ++e) {
                        uint32_t v = fwd_col[e];
                        if (placed[v]) continue;
                        if (in_deg[v] > 0u) {
                            in_deg[v]--;
                            if (in_deg[v] == 0u) {
                                heap_push(heap, &heap_len, v, tiers, names);
                            }
                        }
                    }
                }

                /* Materialize output steps and flat prerequisite step indices. */
                out->steps = (TarskiLadderStep *)calloc((size_t)n, sizeof(TarskiLadderStep));
                out->prereq_steps = (ec > 0u) ? (uint32_t *)malloc((size_t)ec * sizeof(uint32_t)) : NULL;
                if (!out->steps || (ec > 0u && !out->prereq_steps)) {
                    ok = false;
                } else {
                    out->step_count = n;
                    out->prereq_total = ec;

                    uint32_t *pre_cnt = (uint32_t *)calloc((size_t)n, sizeof(uint32_t));
                    if (!pre_cnt) {
                        ok = false;
                    } else {
                        for (uint32_t i = 0u; i < ec; ++i) {
                            pre_cnt[local_to_step[edges[i].dep]]++;
                        }
                        uint32_t off = 0u;
                        for (uint32_t s = 0u; s < n; ++s) {
                            uint32_t local = order[s];
                            out->steps[s].step_index = s;
                            out->steps[s].node_id = audit->pruned_nodes[local];
                            out->steps[s].tier = tiers[local];
                            out->steps[s].prereq_offset = off;
                            out->steps[s].prereq_count = pre_cnt[s];
                            out->steps[s].dependent_count = out_deg[local];
                            out->tier_counts[(uint32_t)tiers[local]]++;
                            off += pre_cnt[s];
                            pre_cnt[s] = out->steps[s].prereq_offset;
                        }
                        for (uint32_t i = 0u; i < ec; ++i) {
                            uint32_t dep_step = local_to_step[edges[i].dep];
                            uint32_t pre_step = local_to_step[edges[i].prereq];
                            out->prereq_steps[pre_cnt[dep_step]++] = pre_step;
                        }
                        for (uint32_t s = 0u; s < n; ++s) {
                            if (out->steps[s].prereq_count > 1u) {
                                qsort(out->prereq_steps + out->steps[s].prereq_offset,
                                      (size_t)out->steps[s].prereq_count,
                                      sizeof(uint32_t),
                                      cmp_u32);
                            }
                        }
                        free(pre_cnt);
                    }
                }
            }
        }
    }

    free(fwd_col);
    free(edges);
    free(local_to_step);
    free(order);
    free(placed);
    free(heap);
    free(fwd_ptr);
    free(out_deg);
    free(in_deg);
    free(names);
    free(tiers);
    free(nid_to_local);

    if (!ok) {
        tarski_ladder_destroy(out);
    }
    return ok;
}

void tarski_ladder_destroy(TarskiLadder *ladder) {
    if (!ladder) return;
    free(ladder->steps);
    free(ladder->prereq_steps);
    memset(ladder, 0, sizeof(*ladder));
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
                    if (ch < 0x20u) {
                        fprintf(fp, "\\u%04x", (unsigned int)ch);
                    } else {
                        fputc((int)ch, fp);
                    }
                    break;
            }
        }
    }
    fputc('"', fp);
}

bool tarski_ladder_write_json(
    const TarskiLadder *ladder,
    const TarskiDag *dag,
    const TarskiSigTable *sigs,
    const char *target_theorem,
    const char *out_path
) {
    if (!ladder || !dag || !out_path) return false;
    FILE *fp = fopen(out_path, "wb");
    if (!fp) return false;

    fputs("{\n", fp);
    fputs("  \"schema_version\": \"0.4.0\",\n", fp);
    fputs("  \"target_theorem\": ", fp);
    write_json_str(fp, target_theorem ? target_theorem : "");
    fprintf(fp, ",\n  \"step_count\": %u,\n", ladder->step_count);
    fprintf(fp, "  \"had_cycle\": %s,\n", ladder->had_cycle ? "true" : "false");
    fputs("  \"tier_counts\": {\n", fp);
    fprintf(fp, "    \"ground_floor\": %u,\n", ladder->tier_counts[TARSKI_TIER_GROUND_FLOOR]);
    fprintf(fp, "    \"building_blocks\": %u,\n", ladder->tier_counts[TARSKI_TIER_BUILDING_BLOCKS]);
    fprintf(fp, "    \"stepping_stones\": %u,\n", ladder->tier_counts[TARSKI_TIER_STEPPING_STONES]);
    fprintf(fp, "    \"summit\": %u\n", ladder->tier_counts[TARSKI_TIER_SUMMIT]);
    fputs("  },\n", fp);
    fputs("  \"steps\": [\n", fp);

    for (uint32_t s = 0u; s < ladder->step_count; ++s) {
        const TarskiLadderStep *st = &ladder->steps[s];
        const char *name = tarski_dag_node_name(dag, st->node_id);
        const char *sig = sigs ? tarski_sig_get(sigs, st->node_id) : NULL;

        fputs("    {\n", fp);
        fprintf(fp, "      \"step\": %u,\n", st->step_index + 1u);
        fprintf(fp, "      \"node_id\": %u,\n", st->node_id);
        fprintf(fp, "      \"tier\": %u,\n", (unsigned int)st->tier);
        fputs("      \"tier_label\": ", fp);
        write_json_str(fp, tarski_ladder_tier_str(st->tier));
        fputs(",\n      \"name\": ", fp);
        write_json_str(fp, name);
        fputs(",\n      \"kind\": ", fp);
        write_json_str(fp, tarski_decl_kind_str(dag->node_kind[st->node_id]));
        fprintf(fp, ",\n      \"flags\": %u,\n", (unsigned int)dag->node_flags[st->node_id]);
        fputs("      \"signature\": ", fp);
        write_json_str(fp, sig ? sig : "");
        fputs(",\n      \"prerequisites\": [", fp);
        for (uint32_t j = 0u; j < st->prereq_count; ++j) {
            if (j > 0u) fputs(", ", fp);
            uint32_t pre_s = ladder->prereq_steps[st->prereq_offset + j];
            write_json_str(fp, tarski_dag_node_name(dag, ladder->steps[pre_s].node_id));
        }
        fputs("],\n      \"prerequisite_steps\": [", fp);
        for (uint32_t j = 0u; j < st->prereq_count; ++j) {
            if (j > 0u) fputs(", ", fp);
            uint32_t pre_s = ladder->prereq_steps[st->prereq_offset + j];
            fprintf(fp, "%u", pre_s + 1u);
        }
        fprintf(fp, "],\n      \"dependent_count\": %u\n", st->dependent_count);
        fputs((s + 1u < ladder->step_count) ? "    },\n" : "    }\n", fp);
    }

    fputs("  ]\n}\n", fp);
    bool ok = !ferror(fp);
    if (fclose(fp) != 0) ok = false;
    return ok;
}
EOF