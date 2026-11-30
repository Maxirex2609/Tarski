#include "gauntlet/runner.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void test_exec_pass_and_capture(void) {
    const char *const argv[] = { "echo", "tarski-verified", NULL };
    TarskiExecSpec spec = { argv, NULL, NULL, 5000u, 5u, 0u };
    TarskiExecResult res;

    assert(tarski_exec_sandboxed(&spec, &res));
    assert(res.status == TARSKI_KERNEL_PASS);
    assert(res.exit_code == 0);
    assert(strstr(res.output_snippet, "tarski-verified") != NULL);
}

static void test_exec_fail(void) {
    const char *const argv[] = { "false", NULL };
    TarskiExecSpec spec = { argv, NULL, NULL, 5000u, 0u, 0u };
    TarskiExecResult res;

    assert(tarski_exec_sandboxed(&spec, &res));
    assert(res.status == TARSKI_KERNEL_FAIL);
    assert(res.exit_code != 0);
}

static void test_exec_timeout_kill(void) {
    const char *const argv[] = { "sleep", "5", NULL };
    TarskiExecSpec spec = { argv, NULL, NULL, 150u, 0u, 0u };
    TarskiExecResult res;

    assert(tarski_exec_sandboxed(&spec, &res));
    assert(res.status == TARSKI_KERNEL_TIMEOUT);
    assert(res.duration_ms < 2000u);
}

static void test_exec_stdout_redirect(void) {
    const char *tmp = "/tmp/tarski_gauntlet_redirect.txt";
    const char *const argv[] = { "echo", "streamed_export_line", NULL };
    TarskiExecSpec spec = { argv, NULL, tmp, 5000u, 0u, 0u };
    TarskiExecResult res;

    assert(tarski_exec_sandboxed(&spec, &res));
    assert(res.status == TARSKI_KERNEL_PASS);

    FILE *fp = fopen(tmp, "rb");
    assert(fp != NULL);
    char buf[64] = {0};
    size_t n = fread(buf, 1u, sizeof(buf) - 1u, fp);
    fclose(fp);
    remove(tmp);

    assert(n > 0u);
    assert(strstr(buf, "streamed_export_line") != NULL);
}

static void test_multi_kernel_consensus(void) {
    const char *const ok_argv[]   = { "true", NULL };
    const char *const miss_argv[] = { "tarski_nonexistent_kernel_bin", NULL };
    const char *const fail_argv[] = { "false", NULL };

    const TarskiKernelCheck passing_checks[3] = {
        { "mock-leanchecker", ok_argv,   5000u },
        { "mock-nanoda",      miss_argv, 5000u },
        { "mock-lean4lean",   ok_argv,   5000u }
    };

    TarskiGauntletReport rep;
    memset(&rep, 0, sizeof(rep));
    tarski_gauntlet_run_checks(passing_checks, 3u, NULL, &rep);

    assert(rep.kernel_count == 3u);
    assert(rep.kernels_passed == 2u);
    assert(rep.kernels_skipped == 1u);
    assert(rep.kernels_failed == 0u);
    assert(rep.consensus_passed);

    const TarskiKernelCheck failing_checks[2] = {
        { "mock-leanchecker", ok_argv,   5000u },
        { "mock-comparator",  fail_argv, 5000u }
    };
    memset(&rep, 0, sizeof(rep));
    tarski_gauntlet_run_checks(failing_checks, 2u, NULL, &rep);

    assert(rep.kernels_passed == 1u);
    assert(rep.kernels_failed == 1u);
    assert(!rep.consensus_passed);
}

static void test_parallel_speedup_and_order(void) {
    const char *const slp_argv[] = { "sleep", "0.25", NULL };
    const TarskiKernelCheck checks[3] = {
        { "p0", slp_argv, 5000u },
        { "p1", slp_argv, 5000u },
        { "p2", slp_argv, 5000u }
    };

    TarskiGauntletReport rep;
    memset(&rep, 0, sizeof(rep));
    tarski_gauntlet_run_checks_ex(checks, 3u, NULL, 3u, &rep);

    assert(rep.kernel_count == 3u);
    assert(rep.kernels_passed == 3u);
    assert(rep.kernels_failed == 0u);
    assert(rep.consensus_passed);
    assert(strcmp(rep.kernels[0].name, "p0") == 0);
    assert(strcmp(rep.kernels[1].name, "p1") == 0);
    assert(strcmp(rep.kernels[2].name, "p2") == 0);
    assert(rep.wall_ms < 650u);
}

int main(void) {
    test_exec_pass_and_capture();
    test_exec_fail();
    test_exec_timeout_kill();
    test_exec_stdout_redirect();
    test_multi_kernel_consensus();
    test_parallel_speedup_and_order();
    printf("[PASS] Step 5.5 parallel gauntlet/runner tests passed under sanitizers.\n");
    return 0;
}