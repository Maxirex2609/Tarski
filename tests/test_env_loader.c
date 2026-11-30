#include "decompiler/dag.h"
#include "decompiler/env_loader.h"
#include "decompiler/sig_extract.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static const char *ENV_FIXTURE =
    "{\"meta\":{\"format\":{\"version\":\"3.1.0\"}}}\n"
    "{\"in\":1,\"str\":{\"pre\":0,\"str\":\"propext\"}}\n"
    "{\"in\":2,\"str\":{\"pre\":0,\"str\":\"Demo\"}}\n"
    "{\"in\":3,\"str\":{\"pre\":2,\"str\":\"Metric\"}}\n"
    "{\"in\":4,\"str\":{\"pre\":2,\"str\":\"MainThm\"}}\n"
    "{\"il\":1,\"succ\":0}\n"
    "{\"ie\":0,\"sort\":0}\n"
    "{\"ie\":1,\"const\":{\"name\":1,\"us\":[]}}\n"
    "{\"ie\":2,\"const\":{\"name\":3,\"us\":[]}}\n"
    "{\"ie\":3,\"natVal\":\"7\"}\n"
    "{\"axiom\":{\"name\":1,\"type\":0}}\n"
    "{\"def\":{\"name\":3,\"type\":0,\"value\":1}}\n"
    "{\"thm\":{\"name\":4,\"type\":0,\"value\":2}}\n";

static void test_single_pass_fused_equivalence(void) {
    /* 1. Fused single-pass path (lazy hashing) */
    TarskiEnv env;
    assert(tarski_env_load_buffer(&env, ENV_FIXTURE, strlen(ENV_FIXTURE)));
    assert(env.has_meta);
    assert(env.decl_count == 3u);
    assert(env.level_kind[1u] == TARSKI_LVL_SUCC && env.level_c0[1u] == 0u);
    assert(env.expr_kind[3u] == TARSKI_EXPR_NATVAL && env.expr_lit_len[3u] == 1u);

    TarskiDag dag_fast;
    assert(tarski_dag_build_from_env_ex(&dag_fast, &env, false));

    TarskiAuditResult audit_fast;
    assert(tarski_dag_audit_target(&dag_fast, "Demo.MainThm", &audit_fast));
    assert(audit_fast.target_found);
    assert(tarski_dag_hash_audit_nodes(&dag_fast, &env, &audit_fast));

    TarskiSigTable sigs;
    assert(tarski_sig_table_init(&sigs, dag_fast.node_count));
    assert(tarski_sig_extract_from_env(&sigs, &env, &dag_fast, audit_fast.pruned_nodes, audit_fast.pruned_node_count));
    assert(strcmp(tarski_sig_get(&sigs, audit_fast.target_node), "Prop") == 0);

    /* 2. Full eager hashing path -> must produce byte-identical AST SHA-256 digests */
    TarskiDag dag_eager;
    assert(tarski_dag_build_from_buffer(&dag_eager, ENV_FIXTURE, strlen(ENV_FIXTURE)));
    assert(memcmp(dag_fast.node_type_hash[audit_fast.target_node],
                  dag_eager.node_type_hash[audit_fast.target_node],
                  TARSKI_SHA256_DIGEST_SIZE) == 0);
    for (uint32_t i = 0u; i < audit_fast.custom_def_count; ++i) {
        uint32_t cid = audit_fast.custom_defs[i];
        assert(memcmp(dag_fast.node_type_hash[cid], dag_eager.node_type_hash[cid], TARSKI_SHA256_DIGEST_SIZE) == 0);
        assert(memcmp(dag_fast.node_val_hash[cid], dag_eager.node_val_hash[cid], TARSKI_SHA256_DIGEST_SIZE) == 0);
    }

    tarski_sig_table_destroy(&sigs);
    tarski_audit_result_destroy(&audit_fast);
    tarski_dag_destroy(&dag_fast);
    tarski_dag_destroy(&dag_eager);
    tarski_env_destroy(&env);
}

int main(void) {
    test_single_pass_fused_equivalence();
    printf("[PASS] Step 5.1 decompiler/env_loader single-pass fused tests passed under sanitizers.\n");
    return 0;
}