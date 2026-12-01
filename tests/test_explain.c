#include "decompiler/explain.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static const char *MOCK_LADDER_JSON =
    "{\n"
    "  \"schema_version\": \"0.4.0\",\n"
    "  \"target_theorem\": \"Demo.SummitThm\",\n"
    "  \"step_count\": 2,\n"
    "  \"had_cycle\": false,\n"
    "  \"tier_counts\": { \"ground_floor\": 1, \"building_blocks\": 0, \"stepping_stones\": 0, \"summit\": 1 },\n"
    "  \"steps\": [\n"
    "    {\n"
    "      \"step\": 1,\n"
    "      \"node_id\": 10,\n"
    "      \"tier\": 0,\n"
    "      \"tier_label\": \"Ground Floor\",\n"
    "      \"name\": \"propext\",\n"
    "      \"kind\": \"axiom\",\n"
    "      \"flags\": 2,\n"
    "      \"signature\": \"∀ {a b : Prop}, (a ↔ b) → a = b\",\n"
    "      \"prerequisites\": [],\n"
    "      \"prerequisite_steps\": [],\n"
    "      \"dependent_count\": 1\n"
    "    },\n"
    "    {\n"
    "      \"step\": 2,\n"
    "      \"node_id\": 20,\n"
    "      \"tier\": 3,\n"
    "      \"tier_label\": \"Summit\",\n"
    "      \"name\": \"Demo.SummitThm\",\n"
    "      \"kind\": \"theorem\",\n"
    "      \"flags\": 0,\n"
    "      \"signature\": \"Prop\",\n"
    "      \"prerequisites\": [\"propext\"],\n"
    "      \"prerequisite_steps\": [1],\n"
    "      \"dependent_count\": 0\n"
    "    }\n"
    "  ]\n"
    "}\n";

static const char *MOCK_GEMINI_RESPONSE =
    "{\"candidates\":[{\"content\":{\"parts\":[{\"text\":\"{\\\"target_theorem\\\":\\\"Demo.SummitThm\\\",\\\"executive_overview\\\":\\\"Overall proof sketch.\\\",\\\"explanations\\\":[{\\\"step\\\":1,\\\"name\\\":\\\"propext\\\",\\\"level_1_first_principles\\\":\\\"Two logically equivalent statements are equal.\\\",\\\"level_2_conceptual\\\":\\\"Propositional extensionality axiom at the root.\\\",\\\"level_3_formal\\\":\\\"axiom propext : \\\\u2200 {a b : Prop}, (a \\\\u2194 b) \\\\u2192 a = b\\\"}]}\"}]}}]}";

static const char *MOCK_ANTHROPIC_RESPONSE =
    "{\"content\":[{\"type\":\"text\",\"text\":\"{\\\"target_theorem\\\":\\\"Demo.SummitThm\\\",\\\"executive_overview\\\":\\\"Claude proof sketch.\\\",\\\"semantic_audit\\\":\\\"Statement is non-vacuous.\\\",\\\"explanations\\\":[{\\\"step\\\":1,\\\"name\\\":\\\"propext\\\",\\\"level_1_first_principles\\\":\\\"Equivalence implies equality.\\\",\\\"level_2_conceptual\\\":\\\"Base axiom.\\\",\\\"level_3_formal\\\":\\\"axiom propext : Prop\\\"}]}\"}]}";

static const char *MOCK_OPENAI_RESPONSE =
    "{\"choices\":[{\"message\":{\"role\":\"assistant\",\"content\":\"{\\\"target_theorem\\\":\\\"Demo.SummitThm\\\",\\\"executive_overview\\\":\\\"OpenAI proof sketch.\\\",\\\"explanations\\\":[{\\\"step\\\":1,\\\"name\\\":\\\"propext\\\",\\\"level_1_first_principles\\\":\\\"Logical equivalence equals identity.\\\",\\\"level_2_conceptual\\\":\\\"Root axiom.\\\",\\\"level_3_formal\\\":\\\"axiom propext\\\"}]}\"}}]}";

static void test_offline_skeleton_and_trust_tag(void) {
    const char *lp = "/tmp/tarski_test_explain_ladder.json";
    const char *ep = "/tmp/tarski_test_explain_out.json";

    FILE *fp = fopen(lp, "wb");
    assert(fp != NULL);
    fputs(MOCK_LADDER_JSON, fp);
    fclose(fp);

    assert(tarski_explain_generate_file(lp, ep, NULL));

    FILE *rfp = fopen(ep, "rb");
    assert(rfp != NULL);
    char raw[8192] = {0};
    size_t rn = fread(raw, 1u, sizeof(raw) - 1u, rfp);
    fclose(rfp);
    assert(rn > 0u);
    assert(strstr(raw, "\"trust_tag\": \"UNVERIFIED_AI_EXPLANATION\"") != NULL);
    assert(strstr(raw, "\"verified_by_kernel\": false") != NULL);
    assert(strstr(raw, "\"excluded_from_ed25519_signature\": true") != NULL);

    TarskiExplainSet set;
    assert(tarski_explain_load_file(&set, ep));
    assert(strcmp(set.trust_tag, TARSKI_EXPLAIN_TRUST_TAG) == 0);
    assert(strcmp(set.generator, "tarski-skeleton-v1.3") == 0);
    assert(strcmp(set.target_theorem, "Demo.SummitThm") == 0);
    assert(set.count == 2u);

    tarski_explain_destroy(&set);
    remove(lp);
    remove(ep);
}

static void test_multi_provider_endpoints_and_parsers(void) {
    char url[512];
    assert(tarski_explain_build_endpoint_url("gemini", NULL, NULL, url, sizeof(url)));
    assert(strstr(url, "gemini-4-hydrogen:generateContent") != NULL);

    assert(tarski_explain_build_endpoint_url("anthropic", "claude-sonnet-4", NULL, url, sizeof(url)));
    assert(strcmp(url, "https://api.anthropic.com/v1/messages") == 0);

    assert(tarski_explain_build_endpoint_url("openai", "astra-1", "http://localhost:11434/v1/", url, sizeof(url)));
    assert(strcmp(url, "http://localhost:11434/v1/chat/completions") == 0);

    TarskiExplainSet gset;
    assert(tarski_explain_parse_gemini_response(
        MOCK_GEMINI_RESPONSE, strlen(MOCK_GEMINI_RESPONSE),
        "gemini-4-hydrogen", "Fallback.Thm", &gset));
    assert(strcmp(gset.generator, "gemini:gemini-4-hydrogen") == 0);
    assert(gset.executive_overview && strcmp(gset.executive_overview, "Overall proof sketch.") == 0);
    const TarskiExplainEntry *ge = tarski_explain_find(&gset, "propext");
    assert(ge != NULL && strstr(ge->level_3_formal, "\xE2\x88\x80") != NULL);
    tarski_explain_destroy(&gset);

    TarskiExplainSet aset;
    assert(tarski_explain_parse_provider_response(
        "anthropic", MOCK_ANTHROPIC_RESPONSE, strlen(MOCK_ANTHROPIC_RESPONSE),
        "claude-sonnet-4", "Fallback.Thm", &aset));
    assert(strcmp(aset.generator, "anthropic:claude-sonnet-4") == 0);
    assert(aset.semantic_audit && strcmp(aset.semantic_audit, "Statement is non-vacuous.") == 0);
    tarski_explain_destroy(&aset);

    TarskiExplainSet oset;
    assert(tarski_explain_parse_provider_response(
        "openai", MOCK_OPENAI_RESPONSE, strlen(MOCK_OPENAI_RESPONSE),
        "gpt-4o-mini", "Fallback.Thm", &oset));
    assert(strcmp(oset.generator, "openai:gpt-4o-mini") == 0);
    assert(oset.executive_overview && strcmp(oset.executive_overview, "OpenAI proof sketch.") == 0);
    tarski_explain_destroy(&oset);
}

int main(void) {
    test_offline_skeleton_and_trust_tag();
    test_multi_provider_endpoints_and_parsers();
    printf("[PASS] v1.3 Phase 3 decompiler/explain (Gemini/Anthropic/OpenAI + overview + semantic-audit) passed under sanitizers.\n");
    return 0;
}