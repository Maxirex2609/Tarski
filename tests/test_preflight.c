#include "preflight/fuzzer.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static bool mock_gpu_run(
    const TarskiPreflightConfig *cfg,
    TarskiPredicateFn predicate,
    void *predicate_ctx,
    TarskiPreflightResult *out
) {
    (void)cfg;
    int64_t probe[1] = { 42 };
    out->backend_name = "mock-cuda-backend";
    out->iterations_run = 1u;
    if (!predicate(probe, 1u, predicate_ctx)) {
        out->status = TARSKI_PREFLIGHT_KILLED;
        out->counterexample_arity = 1u;
        out->counterexample[0] = 42;
    } else {
        out->status = TARSKI_PREFLIGHT_SURVIVED;
    }
    return true;
}

static void test_preflight_survival_and_kill(void) {
    uint32_t arity = 0u;
    int64_t mn = 0, mx = 0;

    /* 1. True property survives */
    TarskiPredicateFn p_ok = tarski_preflight_find_builtin("double_add", &arity, &mn, &mx);
    assert(p_ok != NULL);
    TarskiPreflightConfig cfg_ok = { 50000u, 1337u, arity, mn, mx };
    TarskiPreflightResult r1;
    assert(tarski_preflight_run(NULL, &cfg_ok, p_ok, NULL, &r1));
    assert(r1.status == TARSKI_PREFLIGHT_SURVIVED);
    assert(r1.iterations_run == 50000u);

    /* 2. False property killed deterministically with reproducible counterexample */
    TarskiPredicateFn p_bad = tarski_preflight_find_builtin("broken_mod_dist", &arity, &mn, &mx);
    assert(p_bad != NULL);
    TarskiPreflightConfig cfg_bad = { 100000u, 9999u, arity, mn, mx };
    TarskiPreflightResult r2, r3;
    assert(tarski_preflight_run(NULL, &cfg_bad, p_bad, NULL, &r2));
    assert(tarski_preflight_run(NULL, &cfg_bad, p_bad, NULL, &r3));
    assert(r2.status == TARSKI_PREFLIGHT_KILLED);
    assert(r3.status == TARSKI_PREFLIGHT_KILLED);
    assert(r2.iterations_run == r3.iterations_run);
    assert(memcmp(r2.counterexample, r3.counterexample, sizeof(r2.counterexample)) == 0);

    /* 3. Pluggable backend vtable works without refactoring */
    TarskiPredicateFn p_cheat = tarski_preflight_find_builtin("cheated_double", &arity, &mn, &mx);
    const TarskiPreflightBackend mock_cuda = { "mock-cuda-backend", mock_gpu_run };
    TarskiPreflightConfig cfg_gpu = { 10u, 1u, 1u, 0, 100 };
    TarskiPreflightResult r4;
    assert(tarski_preflight_run(&mock_cuda, &cfg_gpu, p_cheat, NULL, &r4));
    assert(r4.status == TARSKI_PREFLIGHT_KILLED);
    assert(strcmp(r4.backend_name, "mock-cuda-backend") == 0);
    assert(r4.counterexample[0] == 42);
}

int main(void) {
    test_preflight_survival_and_kill();
    printf("[PASS] Phase 2.3 preflight/fuzzer tests passed under sanitizers.\n");
    return 0;
}