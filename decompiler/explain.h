cat << 'EOF' > ~/tarski/decompiler/explain.h
#ifndef TARSKI_DECOMPILER_EXPLAIN_H
#define TARSKI_DECOMPILER_EXPLAIN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define TARSKI_EXPLAIN_TRUST_TAG "UNVERIFIED_AI_EXPLANATION"

typedef struct TarskiExplainEntry {
    uint32_t step;
    char *name;
    char *level_1_first_principles;
    char *level_2_conceptual;
    char *level_3_formal;
} TarskiExplainEntry;

typedef struct TarskiExplainSet {
    char trust_tag[64];
    char generator[128];
    char target_theorem[256];
    TarskiExplainEntry *entries;
    uint32_t count;
    uint32_t cap;
} TarskiExplainSet;

void tarski_explain_init(TarskiExplainSet *set);
void tarski_explain_destroy(TarskiExplainSet *set);

/* Generates a 3-level explanation JSON file from `ladder_json_path`.
 * Always stamps `trust_tag: "UNVERIFIED_AI_EXPLANATION"` and `verified_by_kernel: false`.
 * If `external_cmd` is non-NULL, pipes `ladder_json_path` to `external_cmd` on stdin
 * and re-stamps the validated output; otherwise runs the built-in offline structural explainer. */
bool tarski_explain_generate_file(
    const char *ladder_json_path,
    const char *out_path,
    const char *external_cmd
);

/* Loads a `tarski.explain.json` file for UI rendering (strictly outside cryptographic receipt). */
bool tarski_explain_load_file(TarskiExplainSet *out, const char *explain_json_path);

/* Looks up the explanation entry for a declaration name (returns NULL if absent). */
const TarskiExplainEntry *tarski_explain_find(const TarskiExplainSet *set, const char *name);

#endif /* TARSKI_DECOMPILER_EXPLAIN_H */
EOF