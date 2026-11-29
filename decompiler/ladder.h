cat << 'EOF' > ~/tarski/decompiler/ladder.h
#ifndef TARSKI_DECOMPILER_LADDER_H
#define TARSKI_DECOMPILER_LADDER_H

#include "decompiler/dag.h"
#include "decompiler/sig_extract.h"

#include <stdbool.h>
#include <stdint.h>

typedef enum TarskiLadderTier {
    TARSKI_TIER_GROUND_FLOOR = 0,    /* Axioms (allowed or forbidden) */
    TARSKI_TIER_BUILDING_BLOCKS = 1, /* Custom definitions, inductives, ctors, recs, opaques */
    TARSKI_TIER_STEPPING_STONES = 2, /* Intermediate theorems and lemmas */
    TARSKI_TIER_SUMMIT = 3           /* Target theorem */
} TarskiLadderTier;

typedef struct TarskiLadderStep {
    uint32_t step_index;      /* 0-based position in bottom-up topological order */
    uint32_t node_id;         /* Declaration node ID in TarskiDag */
    TarskiLadderTier tier;
    uint32_t prereq_offset;   /* Slice start in TarskiLadder.prereq_steps */
    uint32_t prereq_count;    /* Number of direct prerequisites in the pruned DAG */
    uint32_t dependent_count; /* Number of pruned nodes directly depending on this step */
} TarskiLadderStep;

typedef struct TarskiLadder {
    TarskiLadderStep *steps;
    uint32_t step_count;

    /* Flat CSR array of prerequisite step indices (0-based into `steps`), sorted ascending. */
    uint32_t *prereq_steps;
    uint32_t prereq_total;

    uint32_t tier_counts[4];
    bool had_cycle;
} TarskiLadder;

const char *tarski_ladder_tier_str(TarskiLadderTier tier);

bool tarski_ladder_build(
    const TarskiDag *dag,
    const TarskiAuditResult *audit,
    TarskiLadder *out
);

void tarski_ladder_destroy(TarskiLadder *ladder);

bool tarski_ladder_write_json(
    const TarskiLadder *ladder,
    const TarskiDag *dag,
    const TarskiSigTable *sigs,
    const char *target_theorem,
    const char *out_path
);

#endif /* TARSKI_DECOMPILER_LADDER_H */
EOF