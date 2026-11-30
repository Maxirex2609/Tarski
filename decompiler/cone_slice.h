#ifndef TARSKI_DECOMPILER_CONE_SLICE_H
#define TARSKI_DECOMPILER_CONE_SLICE_H

#include "decompiler/env_loader.h"

#include <stdbool.h>
#include <stdint.h>

typedef struct TarskiConeStats {
    uint32_t decls_kept;
    uint32_t exprs_kept;
    uint32_t names_kept;
    uint32_t levels_kept;
    uint64_t bytes_written;
} TarskiConeStats;

/* Slices `env` to the exact transitive closure of declaration `target_decl_idx`
 * (including full mutual inductive families, `levelParams`, `us`, `rec.rules`,
 * and all referenced names/levels/expressions) and writes a valid, topologically
 * ordered lean4export 3.1.0 NDJSON file to `out_path`. */
bool tarski_cone_slice_write(
    const TarskiEnv *env,
    uint32_t target_decl_idx,
    const char *out_path,
    TarskiConeStats *out_stats
);

#endif /* TARSKI_DECOMPILER_CONE_SLICE_H */