#include "decompiler/dag.h"
#include "decompiler/sig_extract.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static const char *SIG_FIXTURE =
    "{\"in\":1,\"str\":{\"pre\":0,\"str\":\"Nat\"}}\n"
    "{\"in\":2,\"str\":{\"pre\":0,\"str\":\"Eq\"}}\n"
    "{\"in\":3,\"str\":{\"pre\":0,\"str\":\"HAdd\"}}\n"
    "{\"in\":4,\"str\":{\"pre\":3,\"str\":\"hAdd\"}}\n"
    "{\"in\":5,\"str\":{\"pre\":0,\"str\":\"Demo\"}}\n"
    "{\"in\":6,\"str\":{\"pre\":5,\"str\":\"myDouble\"}}\n"
    "{\"in\":7,\"str\":{\"pre\":5,\"str\":\"double_add\"}}\n"
    "{\"in\":8,\"str\":{\"pre\":0,\"str\":\"n\"}}\n"
    "{\"in\":9,\"str\":{\"pre\":0,\"str\":\"a\"}}\n"
    "{\"in\":10,\"str\":{\"pre\":0,\"str\":\"b\"}}\n"
    "{\"in\":11,\"str\":{\"pre\":0,\"str\":\"inst\"}}\n"
    "{\"ie\":0,\"sort\":1}\n"
    "{\"ie\":1,\"const\":{\"name\":1,\"us\":[]}}\n"
    "{\"ie\":2,\"const\":{\"name\":2,\"us\":[]}}\n"
    "{\"ie\":3,\"const\":{\"name\":4,\"us\":[]}}\n"
    "{\"ie\":4,\"const\":{\"name\":6,\"us\":[]}}\n"
    "{\"ie\":5,\"const\":{\"name\":11,\"us\":[]}}\n"
    "{\"ie\":6,\"bvar\":0}\n"
    "{\"ie\":7,\"bvar\":1}\n"
    "{\"ie\":8,\"forallE\":{\"name\":8,\"type\":1,\"body\":1,\"binderInfo\":\"default\"}}\n"
    "{\"ie\":9,\"app\":{\"fn\":4,\"arg\":7}}\n"
    "{\"ie\":10,\"app\":{\"fn\":4,\"arg\":6}}\n"
    "{\"ie\":11,\"app\":{\"fn\":3,\"arg\":1}}\n"
    "{\"ie\":12,\"app\":{\"fn\":11,\"arg\":1}}\n"
    "{\"ie\":13,\"app\":{\"fn\":12,\"arg\":1}}\n"
    "{\"ie\":14,\"app\":{\"fn\":13,\"arg\":5}}\n"
    "{\"ie\":15,\"app\":{\"fn\":14,\"arg\":7}}\n"
    "{\"ie\":16,\"app\":{\"fn\":15,\"arg\":6}}\n"
    "{\"ie\":17,\"app\":{\"fn\":4,\"arg\":16}}\n"
    "{\"ie\":18,\"app\":{\"fn\":14,\"arg\":9}}\n"
    "{\"ie\":19,\"app\":{\"fn\":18,\"arg\":10}}\n"
    "{\"ie\":20,\"app\":{\"fn\":2,\"arg\":1}}\n"
    "{\"ie\":21,\"app\":{\"fn\":20,\"arg\":17}}\n"
    "{\"ie\":22,\"app\":{\"fn\":21,\"arg\":19}}\n"
    "{\"ie\":23,\"forallE\":{\"name\":10,\"type\":1,\"body\":22,\"binderInfo\":\"default\"}}\n"
    "{\"ie\":24,\"forallE\":{\"name\":9,\"type\":1,\"body\":23,\"binderInfo\":\"default\"}}\n"
    "{\"def\":{\"name\":6,\"type\":8,\"value\":0}}\n"
    "{\"thm\":{\"name\":7,\"type\":24,\"value\":0}}\n";

int main(void) {
    TarskiDag dag;
    assert(tarski_dag_build_from_buffer(&dag, SIG_FIXTURE, strlen(SIG_FIXTURE)));
    TarskiAuditResult audit;
    assert(tarski_dag_audit_target(&dag, "Demo.double_add", &audit));
    assert(audit.target_found);

    TarskiSigTable sigs;
    assert(tarski_sig_table_init(&sigs, dag.node_count));
    assert(tarski_sig_extract_buffer(&sigs, SIG_FIXTURE, strlen(SIG_FIXTURE), &dag, audit.pruned_nodes, audit.pruned_node_count));

    uint32_t def_id = tarski_dag_find_node(&dag, "Demo.myDouble");
    uint32_t thm_id = tarski_dag_find_node(&dag, "Demo.double_add");
    const char *s_def = tarski_sig_get(&sigs, def_id);
    const char *s_thm = tarski_sig_get(&sigs, thm_id);
    assert(strcmp(s_def, "Nat -> Nat") == 0);
    assert(strstr(s_thm, "forall (a : Nat), forall (b : Nat),") != NULL);
    assert(strstr(s_thm, "Demo.myDouble (a + b) = Demo.myDouble a + Demo.myDouble b") != NULL);

    tarski_sig_table_destroy(&sigs);
    tarski_audit_result_destroy(&audit);
    tarski_dag_destroy(&dag);
    printf("[PASS] Step 4.1 decompiler/sig_extract tests passed under sanitizers.\n");
    return 0;
}