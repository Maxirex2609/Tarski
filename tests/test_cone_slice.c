#include "decompiler/cone_slice.h"
#include "decompiler/dag.h"
#include "decompiler/env_loader.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static const char *CONE_FIXTURE =
    "{\"meta\":{\"format\":{\"version\":\"3.1.0\"}}}\n"
    "{\"in\":1,\"str\":{\"pre\":0,\"str\":\"propext\"}}\n"
    "{\"in\":2,\"str\":{\"pre\":0,\"str\":\"sorryAx\"}}\n"
    "{\"in\":3,\"str\":{\"pre\":0,\"str\":\"Demo\"}}\n"
    "{\"in\":4,\"str\":{\"pre\":3,\"str\":\"CleanThm\"}}\n"
    "{\"in\":5,\"str\":{\"pre\":3,\"str\":\"BadStub\"}}\n"
    "{\"ie\":0,\"sort\":0}\n"
    "{\"ie\":1,\"const\":{\"name\":1,\"us\":[]}}\n"
    "{\"ie\":2,\"const\":{\"name\":2,\"us\":[]}}\n"
    "{\"axiom\":{\"name\":1,\"type\":0}}\n"
    "{\"axiom\":{\"name\":2,\"type\":0}}\n"
    "{\"thm\":{\"name\":4,\"type\":0,\"value\":1}}\n"
    "{\"thm\":{\"name\":5,\"type\":0,\"value\":2}}\n";

static void test_cone_isolates_sibling_sorry(void) {
    TarskiEnv env;
    assert(tarski_env_load_buffer(&env, CONE_FIXTURE, strlen(CONE_FIXTURE)));

    TarskiDag dag;
    assert(tarski_dag_build_from_env(&dag, &env));
    uint32_t clean_id = tarski_dag_find_node(&dag, "Demo.CleanThm");
    assert(clean_id != TARSKI_ID_NONE);

    const char *cone_path = "/tmp/tarski_test_cone.ndjson";
    TarskiConeStats st;
    assert(tarski_cone_slice_write(&env, clean_id, cone_path, &st));
    assert(st.decls_kept == 2u); /* propext + Demo.CleanThm only */

    /* Reload sliced cone and verify BadStub + sorryAx are completely excluded. */
    TarskiDag cone_dag;
    assert(tarski_dag_build_from_file(&cone_dag, cone_path));
    assert(tarski_dag_find_node(&cone_dag, "Demo.CleanThm") != TARSKI_ID_NONE);
    assert(tarski_dag_find_node(&cone_dag, "propext") != TARSKI_ID_NONE);
    assert(tarski_dag_find_node(&cone_dag, "Demo.BadStub") == TARSKI_ID_NONE);
    assert(tarski_dag_find_node(&cone_dag, "sorryAx") == TARSKI_ID_NONE);

    TarskiAuditResult audit;
    assert(tarski_dag_audit_target(&cone_dag, "Demo.CleanThm", &audit));
    assert(audit.target_found && audit.axiom_audit_passed);

    remove(cone_path);
    tarski_audit_result_destroy(&audit);
    tarski_dag_destroy(&cone_dag);
    tarski_dag_destroy(&dag);
    tarski_env_destroy(&env);
}

int main(void) {
    test_cone_isolates_sibling_sorry();
    printf("[PASS] Step 5.2 decompiler/cone_slice sibling sorry isolation tests passed under sanitizers.\n");
    return 0;
}