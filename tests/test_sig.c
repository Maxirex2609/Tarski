#include "decompiler/dag.h"
#include "decompiler/sig_extract.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static const char *SIG_FIXTURE =
    "{\"in\":1,\"str\":{\"pre\":0,\"str\":\"Nat\"}}\n"
    "{\"in\":2,\"str\":{\"pre\":0,\"str\":\"Eq\"}}\n"
    "{\"in\":3,\"str\":{\"pre\":0,\"str\":\"a\"}}\n"
    "{\"in\":4,\"str\":{\"pre\":0,\"str\":\"b\"}}\n"
    "{\"in\":5,\"str\":{\"pre\":0,\"str\":\"Demo\"}}\n"
    "{\"in\":6,\"str\":{\"pre\":5,\"str\":\"SymmEq\"}}\n"
    "{\"in\":7,\"str\":{\"pre\":0,\"str\":\"Exists\"}}\n"
    "{\"in\":8,\"str\":{\"pre\":5,\"str\":\"ExistsThm\"}}\n"
    "{\"in\":9,\"str\":{\"pre\":0,\"str\":\"x\"}}\n"
    "{\"ie\":0,\"const\":{\"name\":1,\"us\":[]}}\n"
    "{\"ie\":1,\"const\":{\"name\":2,\"us\":[]}}\n"
    "{\"ie\":2,\"bvar\":1}\n"
    "{\"ie\":3,\"bvar\":0}\n"
    "{\"ie\":4,\"app\":{\"fn\":1,\"arg\":0}}\n"
    "{\"ie\":5,\"app\":{\"fn\":4,\"arg\":2}}\n"
    "{\"ie\":6,\"app\":{\"fn\":5,\"arg\":3}}\n"
    "{\"ie\":7,\"forallE\":{\"name\":4,\"type\":0,\"body\":6,\"binderInfo\":\"default\"}}\n"
    "{\"ie\":8,\"forallE\":{\"name\":3,\"type\":0,\"body\":7,\"binderInfo\":\"default\"}}\n"
    "{\"ie\":9,\"const\":{\"name\":7,\"us\":[]}}\n"
    "{\"ie\":10,\"app\":{\"fn\":4,\"arg\":3}}\n"
    "{\"ie\":11,\"app\":{\"fn\":10,\"arg\":3}}\n"
    "{\"ie\":12,\"lam\":{\"name\":9,\"type\":0,\"body\":11,\"binderInfo\":\"default\"}}\n"
    "{\"ie\":13,\"app\":{\"fn\":9,\"arg\":0}}\n"
    "{\"ie\":14,\"app\":{\"fn\":13,\"arg\":12}}\n"
    "{\"thm\":{\"name\":6,\"type\":8,\"value\":0}}\n"
    "{\"thm\":{\"name\":8,\"type\":14,\"value\":0}}\n";

static void test_coalesced_binders_and_unicode_sugar(void) {
    TarskiDag dag;
    assert(tarski_dag_build_from_buffer(&dag, SIG_FIXTURE, strlen(SIG_FIXTURE)));

    uint32_t n1 = tarski_dag_find_node(&dag, "Demo.SymmEq");
    uint32_t n2 = tarski_dag_find_node(&dag, "Demo.ExistsThm");
    assert(n1 != TARSKI_ID_NONE && n2 != TARSKI_ID_NONE);

    uint32_t nodes[2] = { n1, n2 };
    TarskiSigTable sigs;
    assert(tarski_sig_table_init(&sigs, dag.node_count));
    assert(tarski_sig_extract_buffer(&sigs, SIG_FIXTURE, strlen(SIG_FIXTURE), &dag, nodes, 2u));

    const char *s1 = tarski_sig_get(&sigs, n1);
    const char *s2 = tarski_sig_get(&sigs, n2);
    assert(s1 != NULL && s2 != NULL);
    assert(strcmp(s1, "\xE2\x88\x80 (a b : Nat), a = b") == 0);
    assert(strcmp(s2, "\xE2\x88\x83 x, x = x") == 0);

    tarski_sig_table_destroy(&sigs);
    tarski_dag_destroy(&dag);
}

int main(void) {
    test_coalesced_binders_and_unicode_sugar();
    printf("[PASS] Step 5.3 decompiler/sig_extract binder coalescing & Unicode sugar tests passed under sanitizers.\n");
    return 0;
}