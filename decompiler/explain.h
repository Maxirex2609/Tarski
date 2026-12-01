#ifndef TARSKI_DECOMPILER_EXPLAIN_H
#define TARSKI_DECOMPILER_EXPLAIN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define TARSKI_EXPLAIN_TRUST_TAG     "UNVERIFIED_AI_EXPLANATION"
#define TARSKI_DEFAULT_GEMINI_MODEL  "gemini-4-hydrogen"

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
    char *executive_overview; /* Optional 3-paragraph proof strategy sketch (unverified) */
    char *semantic_audit;     /* Optional --semantic-audit vacuity/circularity check (unverified) */
    TarskiExplainEntry *entries;
    uint32_t count;
    uint32_t cap;
} TarskiExplainSet;

typedef struct TarskiExplainConfig {
    const char *provider;       /* "gemini" (default), "anthropic", or "openai" */
    const char *external_cmd;   /* Custom adapter command (--cmd / TARSKI_EXPLAIN_CMD) */
    const char *api_key;        /* Provider API key (overrides env lookup if non-NULL) */
    const char *gemini_api_key; /* Legacy alias for Gemini API key */
    const char *model;          /* Optional model name (default: gemini-4-hydrogen) */
    const char *base_url;       /* Optional custom base URL (--base-url / TARSKI_LLM_BASE_URL) */
    bool semantic_audit;        /* Request vacuity/circularity/intent-mismatch audit */
    bool skeleton_only;         /* Force offline structural skeleton (--skeleton) */
} TarskiExplainConfig;

void tarski_explain_init(TarskiExplainSet *set);
void tarski_explain_destroy(TarskiExplainSet *set);

/* Resolves endpoint URL for provider ("gemini" | "anthropic" | "openai"). */
bool tarski_explain_build_endpoint_url(
    const char *provider,
    const char *model,
    const char *base_url,
    char *out_url,
    size_t cap
);

/* Full configurable explanation generator (Gemini / Anthropic / OpenAI / external cmd / skeleton).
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

/* Parses raw provider REST JSON response into a TarskiExplainSet. */
bool tarski_explain_parse_provider_response(
    const char *provider,
    const char *resp_json,
    size_t resp_len,
    const char *model_name,
    const char *fallback_target,
    TarskiExplainSet *out
);

/* Legacy wrapper for Gemini generateContent REST responses. */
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