#ifndef TARSKI_DECOMPILER_SIG_EXTRACT_H
#define TARSKI_DECOMPILER_SIG_EXTRACT_H

#include "core/arena.h"
#include "core/intern.h"
#include "decompiler/dag.h"
#include "decompiler/env_loader.h"
#include "decompiler/ndjson_stream.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct TarskiSigTable {
    TarskiArena str_arena;
    const char **node_sigs; /* Indexed by node_id (0..node_count-1), NULL if not extracted */
    uint32_t node_count;
} TarskiSigTable;

bool tarski_sig_table_init(TarskiSigTable *tbl, uint32_t node_count);
void tarski_sig_table_destroy(TarskiSigTable *tbl);

/* Zero-I/O extraction directly from an already-loaded TarskiEnv. */
bool tarski_sig_extract_from_env(
    TarskiSigTable *tbl,
    const TarskiEnv *env,
    const TarskiDag *dag,
    const uint32_t *target_nodes,
    uint32_t target_count
);

bool tarski_sig_extract_file(
    TarskiSigTable *tbl,
    const char *path,
    const TarskiDag *dag,
    const uint32_t *target_nodes,
    uint32_t target_count
);

bool tarski_sig_extract_buffer(
    TarskiSigTable *tbl,
    const char *buf,
    size_t len,
    const TarskiDag *dag,
    const uint32_t *target_nodes,
    uint32_t target_count
);

const char *tarski_sig_get(const TarskiSigTable *tbl, uint32_t node_id);

#endif /* TARSKI_DECOMPILER_SIG_EXTRACT_H */