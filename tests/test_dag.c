#include "decompiler/dag.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static bool has_pruned_edge(const TarskiDag *dag, const TarskiAuditResult *res,
                            const char *from_name, const char *to_name) {
    uint32_t u = tarski_dag_find_node(dag, from_name);
    uint32_t v = tarski_dag_find_node(dag, to_name);
    for (uint32_t i = 0u; i < res->pruned_edge_count; ++i) {
        if (res->pruned_edges[i].from == u && res->pruned_edges[i].to == v) {
            return true;
        }
    }
    return false;
}

static const char *DAG_FIXTURE =
    /* Hierarchical names */
    "{\"in\":1,\"str\":{\"pre\":0,\"str\":\"propext\"}}\n"
    "{\"in\":2,\"str\":{\"pre\":0,\"str\":\"sorryAx\"}}\n"
    "{\"in\":3,\"str\":{\"pre\":0,\"str\":\"Init\"}}\n"
    "{\"in\":4,\"str\":{\"pre\":3,\"str\":\"Helper\"}}\n"
    "{\"in\":5,\"str\":{\"pre\":0,\"str\":\"MyProj\"}}\n"
    "{\"in\":6,\"str\":{\"pre\":5,\"str\":\"CustomDef\"}}\n"
    "{\"in\":7,\"str\":{\"pre\":5,\"str\":\"KeyLemma\"}}\n"
    "{\"in\":8,\"str\":{\"pre\":5,\"str\":\"MainTheorem\"}}\n"
    "{\"in\":9,\"str\":{\"pre\":5,\"str\":\"EvilAxiom\"}}\n"
    "{\"in\":10,\"str\":{\"pre\":5,\"str\":\"FakeTheorem\"}}\n"
    /* Expressions */
    "{\"ie\":0,\"sort\":0}\n"
    "{\"ie\":1,\"const\":{\"name\":1,\"us\":[]}}\n"  /* propext */
    "{\"ie\":2,\"const\":{\"name\":2,\"us\":[]}}\n"  /* sorryAx */
    "{\"ie\":3,\"const\":{\"name\":4,\"us\":[]}}\n"  /* Init.Helper */
    "{\"ie\":4,\"const\":{\"name\":6,\"us\":[]}}\n"  /* MyProj.CustomDef */
    "{\"ie\":5,\"const\":{\"name\":7,\"us\":[]}}\n"  /* MyProj.KeyLemma */
    "{\"ie\":6,\"const\":{\"name\":9,\"us\":[]}}\n"  /* MyProj.EvilAxiom */
    "{\"ie\":7,\"app\":{\"fn\":4,\"arg\":1}}\n"      /* CustomDef + propext */
    "{\"ie\":8,\"app\":{\"fn\":5,\"arg\":0}}\n"      /* KeyLemma */
    "{\"ie\":9,\"app\":{\"fn\":2,\"arg\":6}}\n"      /* sorryAx + EvilAxiom */
    /* Declarations */
    "{\"axiom\":{\"name\":1,\"type\":0}}\n"
    "{\"axiom\":{\"name\":2,\"type\":0}}\n"
    "{\"axiom\":{\"name\":9,\"type\":0}}\n"
    "{\"def\":{\"name\":6,\"type\":0,\"value\":1}}\n"      /* CustomDef -> propext */
    "{\"theorem\":{\"name\":7,\"type\":0,\"value\":7}}\n"  /* KeyLemma -> CustomDef, propext */
    "{\"theorem\":{\"name\":4,\"type\":0,\"value\":8}}\n"  /* Init.Helper -> KeyLemma */
    "{\"theorem\":{\"name\":8,\"type\":0,\"value\":3}}\n"  /* MainTheorem -> Init.Helper */
    "{\"theorem\":{\"name\":10,\"type\":0,\"value\":9}}\n"; /* FakeTheorem -> sorryAx, EvilAxiom */

static void test_clean_theorem_and_pruning(void) {
    TarskiDag dag;
    assert(tarski_dag_build_from_buffer(&dag, DAG_FIXTURE, strlen(DAG_FIXTURE)));

    TarskiAuditResult res;
    assert(tarski_dag_audit_target(&dag, "MyProj.MainTheorem", &res));

    assert(res.target_found);
    assert(res.axiom_audit_passed);
    assert(res.reachable_total == 5u);
    assert(res.boilerplate_pruned == 1u);
    assert(res.allowed_axiom_count == 1u);
    assert(strcmp(tarski_dag_node_name(&dag, res.allowed_axioms[0]), "propext") == 0);
    assert(res.forbidden_axiom_count == 0u);
    assert(res.custom_def_count == 1u);
    assert(strcmp(tarski_dag_node_name(&dag, res.custom_defs[0]), "MyProj.CustomDef") == 0);

    /* Boilerplate contraction: MainTheorem -> Init.Helper -> KeyLemma becomes MainTheorem -> KeyLemma */
    assert(has_pruned_edge(&dag, &res, "MyProj.MainTheorem", "MyProj.KeyLemma"));
    assert(has_pruned_edge(&dag, &res, "MyProj.KeyLemma", "MyProj.CustomDef"));
    assert(has_pruned_edge(&dag, &res, "MyProj.CustomDef", "propext"));

    tarski_audit_result_destroy(&res);
    tarski_dag_destroy(&dag);
}

static void test_poisoned_theorem_fails_audit(void) {
    TarskiDag dag;
    assert(tarski_dag_build_from_buffer(&dag, DAG_FIXTURE, strlen(DAG_FIXTURE)));

    TarskiAuditResult res;
    assert(tarski_dag_audit_target(&dag, "MyProj.FakeTheorem", &res));

    assert(res.target_found);
    assert(!res.axiom_audit_passed);
    assert(res.forbidden_axiom_count == 2u);

    tarski_audit_result_destroy(&res);
    tarski_dag_destroy(&dag);
}

static void test_missing_target(void) {
    TarskiDag dag;
    assert(tarski_dag_build_from_buffer(&dag, DAG_FIXTURE, strlen(DAG_FIXTURE)));

    TarskiAuditResult res;
    assert(tarski_dag_audit_target(&dag, "Does.Not.Exist", &res));
    assert(!res.target_found);
    assert(!res.axiom_audit_passed);

    tarski_audit_result_destroy(&res);
    tarski_dag_destroy(&dag);
}

int main(void) {
    test_clean_theorem_and_pruning();
    test_poisoned_theorem_fails_audit();
    test_missing_target();
    printf("[PASS] Step 3 decompiler/dag tests passed under sanitizers.\n");
    return 0;
}