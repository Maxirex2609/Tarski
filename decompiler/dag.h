#ifndef TARSKI_DECOMPILER_DAG_H
#define TARSKI_DECOMPILER_DAG_H

#include "core/intern.h"
#include "core/sha256.h"
#include "decompiler/env_loader.h"
#include "decompiler/ndjson_stream.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Node classification flags (bitmask). */
#define TARSKI_NODE_BOILERPLATE      (1u << 0)
#define TARSKI_NODE_AXIOM_ALLOWED    (1u << 1)
#define TARSKI_NODE_AXIOM_FORBIDDEN  (1u << 2)
#define TARSKI_NODE_CUSTOM_DEF       (1u << 3)

typedef struct TarskiDag {
    TarskiIntern intern;

    /* Structure-of-Arrays (SoA) per declaration node (0..node_count-1). */
    TarskiSymId *node_sym;
    TarskiDeclKind *node_kind;
    uint16_t *node_flags;
    uint8_t (*node_type_hash)[TARSKI_SHA256_DIGEST_SIZE]; /* Structural SHA-256 of type AST */
    uint8_t (*node_val_hash)[TARSKI_SHA256_DIGEST_SIZE];  /* Structural SHA-256 of def/opaque value AST */
    uint32_t node_count;

    /* O(1) map from TarskiSymId -> node_id (TARSKI_ID_NONE if not a declared constant). */
    uint32_t *sym_to_node;
    uint32_t sym_to_node_cap;

    /* Compressed Sparse Row (CSR) directed dependency graph:
     * Dependencies of node `u` are col_idx[row_ptr[u] .. row_ptr[u + 1]). */
    uint32_t *row_ptr;
    uint32_t *col_idx;
    uint32_t edge_count;

    TarskiStreamStats stream_stats;
} TarskiDag;

typedef struct TarskiPrunedEdge {
    uint32_t from; /* Node ID in TarskiDag */
    uint32_t to;   /* Node ID in TarskiDag */
} TarskiPrunedEdge;

typedef struct TarskiAuditResult {
    bool target_found;
    bool axiom_audit_passed; /* True iff target_found && forbidden_axiom_count == 0 */
    uint32_t target_node;
    uint32_t reachable_total;
    uint32_t boilerplate_pruned;

    uint32_t *allowed_axioms;
    uint32_t allowed_axiom_count;

    uint32_t *forbidden_axioms;
    uint32_t forbidden_axiom_count;

    uint32_t *custom_defs;
    uint32_t custom_def_count;

    /* Unfolded specification definitions reachable strictly from target_node's TYPE. */
    uint32_t *spec_def_nodes;
    uint32_t spec_def_count;

    /* Pruned proof DAG: load-bearing non-boilerplate nodes + reachable axioms. */
    uint32_t *pruned_nodes;
    uint32_t pruned_node_count;

    TarskiPrunedEdge *pruned_edges;
    uint32_t pruned_edge_count;
} TarskiAuditResult;

/* Fused single-pass builders directly from TarskiEnv. */
bool tarski_dag_build_from_env_ex(TarskiDag *dag, const TarskiEnv *env, bool hash_all_nodes);
bool tarski_dag_build_from_env(TarskiDag *dag, const TarskiEnv *env);

/* Computes structural AST hashes on demand for target_node and custom_defs after audit. */
bool tarski_dag_hash_audit_nodes(TarskiDag *dag, const TarskiEnv *env, const TarskiAuditResult *audit);

/* Unfolds all non-boilerplate definitions/inductives/axioms referenced by the target
 * theorem's type expression so readers can audit the formal statement itself. */
bool tarski_dag_collect_spec_defs(const TarskiDag *dag, const TarskiEnv *env, TarskiAuditResult *audit);

bool tarski_dag_build_from_buffer(TarskiDag *dag, const char *buf, size_t len);
bool tarski_dag_build_from_file(TarskiDag *dag, const char *path);
void tarski_dag_destroy(TarskiDag *dag);

uint32_t tarski_dag_find_node(const TarskiDag *dag, const char *name);
const char *tarski_dag_node_name(const TarskiDag *dag, uint32_t node_id);
const char *tarski_decl_kind_str(TarskiDeclKind kind);

/* Audits `target_name` with configurable stdlib/internal pruning (`show_internals`). */
bool tarski_dag_audit_target_ex(
    const TarskiDag *dag,
    const char *target_name,
    bool show_internals,
    TarskiAuditResult *out
);

/* Convenience wrapper with human-readable default pruning (show_internals = false). */
bool tarski_dag_audit_target(const TarskiDag *dag, const char *target_name, TarskiAuditResult *out);

void tarski_audit_result_destroy(TarskiAuditResult *res);

#endif /* TARSKI_DECOMPILER_DAG_H */