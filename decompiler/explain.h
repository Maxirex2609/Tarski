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

typedef struct TarskiExplainConfig {
    const char *external_cmd;   /* Custom adapter command (--cmd / TARSKI_EXPLAIN_CMD) */
    const char *gemini_api_key; /* Optional GEMINI_API_KEY for live Gemini REST via curl */
    const char *model;          /* Optional model name (default: "gemini-2.5-flash") */
    bool skeleton_only;         /* Force offline structural skeleton (--skeleton) */
} TarskiExplainConfig;

void tarski_explain_init(TarskiExplainSet *set);
void tarski_explain_destroy(TarskiExplainSet *set);

/* Full configurable explanation generator (Gemini REST / external adapter / offline skeleton).
 * Always stamps `trust_tag: "UNVERIFIED_AI_EXPLANATION"` and `verified_by_kernel: false`. */
bool tarski_explain_generate_ex(
    const char *ladder_json_path,
    const char *out_path,
    const TarskiExplainConfig *cfg
);

/* Convenience wrapper (external_cmd or offline skeleton). */
bool tarski_explain_generate_file(
    const char *ladder_json_path,
    const char *out_path,
    const char *external_cmd
);

/* Parses a raw Gemini generateContent REST JSON response into a TarskiExplainSet. */
bool tarski_explain_parse_gemini_response(
    const char *resp_json,
    size_t resp_len,
    const char *model_name,
    const char *fallback_target,
    TarskiExplainSet *out
);

/* Loads a `tarski.explain.json` file for UI rendering (strictly outside cryptographic receipt). */
bool tarski_explain_load_file(TarskiExplainSet *out, const char *explain_json_path);

/* Looks up the explanation entry for a declaration name (returns NULL if absent). */
const TarskiExplainEntry *tarski_explain_find(const TarskiExplainSet *set, const char *name);

#endif /* TARSKI_DECOMPILER_EXPLAIN_H */