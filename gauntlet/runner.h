#ifndef TARSKI_GAUNTLET_RUNNER_H
#define TARSKI_GAUNTLET_RUNNER_H

#include "core/sha256.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define TARSKI_MAX_KERNELS      8u
#define TARSKI_LOG_SNIPPET_CAP  2048u

typedef enum TarskiKernelStatus {
    TARSKI_KERNEL_PASS = 0,
    TARSKI_KERNEL_FAIL,
    TARSKI_KERNEL_TIMEOUT,
    TARSKI_KERNEL_SKIPPED,
    TARSKI_KERNEL_ERROR
} TarskiKernelStatus;

typedef struct TarskiExecSpec {
    const char *const *argv;     /* NULL-terminated argument vector (argv[0] = binary) */
    const char *cwd;             /* Optional working directory (NULL = inherit) */
    const char *stdout_file;     /* Optional file path to redirect stdout (NULL = capture) */
    uint32_t timeout_ms;         /* Wall-clock timeout in ms (0 = default 30000 ms) */
    uint32_t cpu_limit_sec;      /* Optional RLIMIT_CPU in seconds (0 = unlimited) */
    uint64_t mem_limit_bytes;    /* Optional RLIMIT_AS in bytes (0 = unlimited) */
} TarskiExecSpec;

typedef struct TarskiExecResult {
    TarskiKernelStatus status;
    int exit_code;
    int term_signal;
    uint64_t duration_ms;
    uint64_t peak_rss_kb;        /* Peak resident set size from wait4()/rusage.ru_maxrss */
    char output_snippet[TARSKI_LOG_SNIPPET_CAP];
    size_t output_len;
} TarskiExecResult;

typedef struct TarskiKernelCheck {
    const char *name;            /* Display name, e.g. "leanchecker-paranoid" */
    const char *const *argv;     /* NULL-terminated argv */
    uint32_t timeout_ms;
} TarskiKernelCheck;

typedef struct TarskiKernelReport {
    char name[64];
    TarskiKernelStatus status;
    int exit_code;
    uint64_t duration_ms;
    uint64_t peak_rss_kb;
    char output_snippet[TARSKI_LOG_SNIPPET_CAP];
} TarskiKernelReport;

typedef struct TarskiGauntletConfig {
    const char *repo_path;
    const char *module_name;        /* Optional Lean module (NULL = inferred from target_theorem) */
    const char *target_theorem;
    const char *export_ndjson_path; /* Path to write/read lean4export NDJSON */
    bool skip_lake_build;
    bool skip_export;
    uint32_t timeout_ms;            /* Per-step timeout in ms (0 = 120000 ms) */
} TarskiGauntletConfig;

typedef struct TarskiGauntletReport {
    bool lake_build_ok;
    uint64_t lake_build_ms;
    uint64_t lake_build_rss_kb;
    bool export_ok;
    uint64_t export_ms;
    uint64_t export_rss_kb;
    bool export_hashed;
    char export_sha256[TARSKI_SHA256_HEX_SIZE];

    TarskiKernelReport kernels[TARSKI_MAX_KERNELS];
    uint32_t kernel_count;

    uint32_t kernels_passed;
    uint32_t kernels_failed;
    uint32_t kernels_skipped;
    bool consensus_passed; /* True iff kernels_failed == 0 && kernels_passed >= 1 */
} TarskiGauntletReport;

/* Returns true if `binary` is executable (directly or via PATH). */
bool tarski_tool_available(const char *binary);

/* Runs a single sandboxed child process via fork+execvp and reaps with wait4(). */
bool tarski_exec_sandboxed(const TarskiExecSpec *spec, TarskiExecResult *out);

/* Runs a caller-provided list of kernel checks and populates consensus counters. */
void tarski_gauntlet_run_checks(
    const TarskiKernelCheck *checks,
    uint32_t check_count,
    const char *cwd,
    TarskiGauntletReport *out
);

/* Runs the full Layer 2 Multi-Kernel Gauntlet (lake build, lean4export, 5 kernels). */
void tarski_gauntlet_run(const TarskiGauntletConfig *cfg, TarskiGauntletReport *out);

/* Human-readable string for TarskiKernelStatus. */
const char *tarski_kernel_status_str(TarskiKernelStatus status);

#endif /* TARSKI_GAUNTLET_RUNNER_H */