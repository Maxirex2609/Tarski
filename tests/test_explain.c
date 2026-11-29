cat << 'EOF' > ~/tarski/tests/test_explain.c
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
    "      \"signature\": \"forall {a : Prop}, forall {b : Prop}, (a <-> b) -> a = b\",\n"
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

static void test_offline_explain_and_trust_tag(void) {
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
    assert(strcmp(set.target_theorem, "Demo.SummitThm") == 0);
    assert(set.count == 2u);

    const TarskiExplainEntry *e1 = tarski_explain_find(&set, "propext");
    assert(e1 != NULL);
    assert(e1->step == 1u);
    assert(strstr(e1->level_1_first_principles, "axiom") != NULL);
    assert(strstr(e1->level_3_formal, "propext") != NULL);

    const TarskiExplainEntry *e2 = tarski_explain_find(&set, "Demo.SummitThm");
    assert(e2 != NULL);
    assert(e2->step == 2u);
    assert(strstr(e2->level_1_first_principles, "propext") != NULL);

    tarski_explain_destroy(&set);
    remove(lp);
    remove(ep);
}

int main(void) {
    test_offline_explain_and_trust_tag();
    printf("[PASS] Step 4.3 decompiler/explain + trust boundary tests passed under sanitizers.\n");
    return 0;
}
EOF