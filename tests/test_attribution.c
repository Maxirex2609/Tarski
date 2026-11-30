#include "decompiler/attribution.h"
#include "decompiler/dag.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static const char *ATTR_FIXTURE =
    "{\"in\":1,\"str\":{\"pre\":0,\"str\":\"Mathlib\"}}\n"
    "{\"in\":2,\"str\":{\"pre\":1,\"str\":\"Algebra\"}}\n"
    "{\"in\":3,\"str\":{\"pre\":2,\"str\":\"add_comm\"}}\n"
    "{\"in\":4,\"str\":{\"pre\":1,\"str\":\"Topology\"}}\n"
    "{\"in\":5,\"str\":{\"pre\":4,\"str\":\"isOpen_univ\"}}\n"
    "{\"in\":6,\"str\":{\"pre\":0,\"str\":\"Std\"}}\n"
    "{\"in\":7,\"str\":{\"pre\":6,\"str\":\"Data\"}}\n"
    "{\"in\":8,\"str\":{\"pre\":7,\"str\":\"HashMap\"}}\n"
    "{\"in\":9,\"str\":{\"pre\":0,\"str\":\"Init\"}}\n"
    "{\"in\":10,\"str\":{\"pre\":9,\"str\":\"Data\"}}\n"
    "{\"in\":11,\"str\":{\"pre\":10,\"str\":\"add_zero\"}}\n"
    "{\"in\":12,\"str\":{\"pre\":0,\"str\":\"Nat\"}}\n"
    "{\"in\":13,\"str\":{\"pre\":12,\"str\":\"add\"}}\n"
    "{\"in\":14,\"str\":{\"pre\":0,\"str\":\"Batteries\"}}\n"
    "{\"in\":15,\"str\":{\"pre\":14,\"str\":\"List\"}}\n"
    "{\"in\":16,\"str\":{\"pre\":15,\"str\":\"Perm\"}}\n"
    "{\"in\":17,\"str\":{\"pre\":0,\"str\":\"MyPkg\"}}\n"
    "{\"in\":18,\"str\":{\"pre\":17,\"str\":\"helper\"}}\n"
    "{\"in\":19,\"str\":{\"pre\":17,\"str\":\"MainThm\"}}\n"
    "{\"ie\":0,\"sort\":0}\n"
    "{\"ie\":1,\"const\":{\"name\":3,\"us\":[]}}\n"
    "{\"ie\":2,\"const\":{\"name\":5,\"us\":[]}}\n"
    "{\"ie\":3,\"const\":{\"name\":8,\"us\":[]}}\n"
    "{\"ie\":4,\"const\":{\"name\":11,\"us\":[]}}\n"
    "{\"ie\":5,\"const\":{\"name\":13,\"us\":[]}}\n"
    "{\"ie\":6,\"const\":{\"name\":16,\"us\":[]}}\n"
    "{\"ie\":7,\"const\":{\"name\":18,\"us\":[]}}\n"
    "{\"ie\":8,\"app\":{\"fn\":1,\"arg\":2}}\n"
    "{\"ie\":9,\"app\":{\"fn\":8,\"arg\":4}}\n"
    "{\"ie\":10,\"app\":{\"fn\":9,\"arg\":5}}\n"
    "{\"ie\":11,\"app\":{\"fn\":10,\"arg\":6}}\n"
    "{\"ie\":12,\"app\":{\"fn\":7,\"arg\":1}}\n"
    "{\"ie\":13,\"app\":{\"fn\":12,\"arg\":3}}\n"
    "{\"theorem\":{\"name\":3,\"type\":0,\"value\":0}}\n"
    "{\"theorem\":{\"name\":5,\"type\":0,\"value\":0}}\n"
    "{\"def\":{\"name\":8,\"type\":0,\"value\":0}}\n"
    "{\"theorem\":{\"name\":11,\"type\":0,\"value\":0}}\n"
    "{\"def\":{\"name\":13,\"type\":0,\"value\":0}}\n"
    "{\"def\":{\"name\":16,\"type\":0,\"value\":0}}\n"
    "{\"theorem\":{\"name\":18,\"type\":0,\"value\":11}}\n"
    "{\"theorem\":{\"name\":19,\"type\":0,\"value\":13}}\n";

static void test_attribution_classification_and_ranking(void) {
    TarskiDag dag;
    assert(tarski_dag_build_from_buffer(&dag, ATTR_FIXTURE, strlen(ATTR_FIXTURE)));

    TarskiAuditResult audit;
    assert(tarski_dag_audit_target(&dag, "MyPkg.MainThm", &audit));
    assert(audit.target_found);

    TarskiAttribution attr;
    assert(tarski_attribution_build(&dag, &audit, &attr));
    assert(attr.computed);
    assert(strcmp(attr.target_root_ns, "MyPkg") == 0);
    assert(attr.total_dependencies == 7u);
    assert(attr.direct_dependencies == 3u);

    assert(attr.local_count == 1u);
    assert(attr.mathlib_count == 2u);
    assert(attr.std_count == 1u);
    assert(attr.init_count == 2u);
    assert(attr.batteries_count == 1u);
    assert(attr.lean_count == 0u);
    assert(attr.external_count == 0u);

    /* Mathlib.Algebra.add_comm has cone_in_degree == 2 and is_direct == true -> #1 upstream */
    assert(attr.top_upstream_count == 6u);
    assert(strcmp(attr.top_upstream[0].name, "Mathlib.Algebra.add_comm") == 0);
    assert(attr.top_upstream[0].cone_in_degree == 2u);
    assert(attr.top_upstream[0].is_direct);
    assert(attr.top_upstream[0].category == TARSKI_ATTR_MATHLIB);

    /* Verify namespace areas were split cleanly (Init.Core vs Init.Data, Mathlib.Algebra vs Mathlib.Topology) */
    bool saw_init_core = false;
    bool saw_mathlib_alg = false;
    for (uint32_t i = 0u; i < attr.group_count; ++i) {
        if (strcmp(attr.groups[i].namespace_area, "Init.Core") == 0) saw_init_core = true;
        if (strcmp(attr.groups[i].namespace_area, "Mathlib.Algebra") == 0) saw_mathlib_alg = true;
    }
    assert(saw_init_core);
    assert(saw_mathlib_alg);

    tarski_attribution_destroy(&attr);
    tarski_audit_result_destroy(&audit);
    tarski_dag_destroy(&dag);
}

int main(void) {
    test_attribution_classification_and_ranking();
    printf("[PASS] Step 5.4 decompiler/attribution tests passed under sanitizers.\n");
    return 0;
}