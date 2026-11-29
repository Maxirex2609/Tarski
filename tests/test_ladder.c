cat << 'EOF' > ~/tarski/tests/test_ladder.c
#include "decompiler/dag.h"
#include "decompiler/ladder.h"
#include "decompiler/sig_extract.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *LADDER_FIXTURE =
    "{\"in\":1,\"str\":{\"pre\":0,\"str\":\"propext\"}}\n"
    "{\"in\":2,\"str\":{\"pre\":0,\"str\":\"Demo\"}}\n"
    "{\"in\":3,\"str\":{\"pre\":2,\"str\":\"Weight\"}}\n"
    "{\"in\":4,\"str\":{\"pre\":2,\"str\":\"LemmaB\"}}\n"
    "{\"in\":5,\"str\":{\"pre\":2,\"str\":\"LemmaA\"}}\n"
    "{\"in\":6,\"str\":{\"pre\":2,\"str\":\"SummitThm\"}}\n"
    "{\"ie\":0,\"sort\":0}\n"
    "{\"ie\":1,\"const\":{\"name\":1,\"us\":[]}}\n"
    "{\"ie\":2,\"const\":{\"name\":3,\"us\":[]}}\n"
    "{\"ie\":3,\"const\":{\"name\":4,\"us\":[]}}\n"
    "{\"ie\":4,\"const\":{\"name\":5,\"us\":[]}}\n"
    "{\"ie\":5,\"app\":{\"fn\":3,\"arg\":4}}\n"
    "{\"axiom\":{\"name\":1,\"type\":0}}\n"
    "{\"def\":{\"name\":3,\"type\":0,\"value\":1}}\n"
    "{\"theorem\":{\"name\":4,\"type\":0,\"value\":2}}\n"
    "{\"theorem\":{\"name\":5,\"type\":0,\"value\":2}}\n"
    "{\"theorem\":{\"name\":6,\"type\":0,\"value\":5}}\n";

static void test_ladder_ordering_tiers_and_json(void) {
    TarskiDag dag;
    assert(tarski_dag_build_from_buffer(&dag, LADDER_FIXTURE, strlen(LADDER_FIXTURE)));

    TarskiAuditResult audit;
    assert(tarski_dag_audit_target(&dag, "Demo.SummitThm", &audit));
    assert(audit.target_found);
    assert(audit.pruned_node_count == 5u);

    TarskiSigTable sigs;
    assert(tarski_sig_table_init(&sigs, dag.node_count));
    assert(tarski_sig_extract_buffer(&sigs, LADDER_FIXTURE, strlen(LADDER_FIXTURE),
                                     &dag, audit.pruned_nodes, audit.pruned_node_count));

    TarskiLadder ladder;
    assert(tarski_ladder_build(&dag, &audit, &ladder));
    assert(!ladder.had_cycle);
    assert(ladder.step_count == 5u);
    assert(ladder.tier_counts[TARSKI_TIER_GROUND_FLOOR] == 1u);
    assert(ladder.tier_counts[TARSKI_TIER_BUILDING_BLOCKS] == 1u);
    assert(ladder.tier_counts[TARSKI_TIER_STEPPING_STONES] == 2u);
    assert(ladder.tier_counts[TARSKI_TIER_SUMMIT] == 1u);

    /* Exact deterministic bottom-up order: propext -> Weight -> LemmaA -> LemmaB -> SummitThm */
    assert(strcmp(tarski_dag_node_name(&dag, ladder.steps[0].node_id), "propext") == 0);
    assert(ladder.steps[0].tier == TARSKI_TIER_GROUND_FLOOR);
    assert(strcmp(tarski_dag_node_name(&dag, ladder.steps[1].node_id), "Demo.Weight") == 0);
    assert(ladder.steps[1].tier == TARSKI_TIER_BUILDING_BLOCKS);
    assert(strcmp(tarski_dag_node_name(&dag, ladder.steps[2].node_id), "Demo.LemmaA") == 0);
    assert(ladder.steps[2].tier == TARSKI_TIER_STEPPING_STONES);
    assert(strcmp(tarski_dag_node_name(&dag, ladder.steps[3].node_id), "Demo.LemmaB") == 0);
    assert(ladder.steps[3].tier == TARSKI_TIER_STEPPING_STONES);
    assert(strcmp(tarski_dag_node_name(&dag, ladder.steps[4].node_id), "Demo.SummitThm") == 0);
    assert(ladder.steps[4].tier == TARSKI_TIER_SUMMIT);

    /* Strict prerequisite invariant: every prerequisite must appear earlier in the ladder */
    for (uint32_t s = 0u; s < ladder.step_count; ++s) {
        const TarskiLadderStep *st = &ladder.steps[s];
        for (uint32_t j = 0u; j < st->prereq_count; ++j) {
            uint32_t pre_s = ladder.prereq_steps[st->prereq_offset + j];
            assert(pre_s < s);
        }
    }

    const char *out_path = "/tmp/tarski_test_ladder.json";
    assert(tarski_ladder_write_json(&ladder, &dag, &sigs, "Demo.SummitThm", out_path));

    FILE *fp = fopen(out_path, "rb");
    assert(fp != NULL);
    char buf[4096] = {0};
    size_t n = fread(buf, 1u, sizeof(buf) - 1u, fp);
    fclose(fp);
    assert(n > 0u);
    assert(strstr(buf, "\"tier_label\": \"Ground Floor\"") != NULL);
    assert(strstr(buf, "\"tier_label\": \"Building Blocks\"") != NULL);
    assert(strstr(buf, "\"tier_label\": \"Stepping Stones\"") != NULL);
    assert(strstr(buf, "\"tier_label\": \"Summit\"") != NULL);
    assert(strstr(buf, "\"prerequisite_steps\": [3, 4]") != NULL);
    assert(strstr(buf, "\"signature\": \"Prop\"") != NULL);

    remove(out_path);
    tarski_ladder_destroy(&ladder);
    tarski_sig_table_destroy(&sigs);
    tarski_audit_result_destroy(&audit);
    tarski_dag_destroy(&dag);
}

int main(void) {
    test_ladder_ordering_tiers_and_json();
    printf("[PASS] Step 4.2 decompiler/ladder tests passed under sanitizers.\n");
    return 0;
}
EOF