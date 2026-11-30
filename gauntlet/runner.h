#ifndef TARSKI_GAUNTLET_RUNNER_H
#define TARSKI_GAUNTLET_RUNNER_H

#include "core/sha256.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define TARSKI_MAX_KERNELS      8u
#define TARSKI_LOG_SNIPPET_CAP  512u

typedef enum TarskiKernelStatus {
    TARSKI_KERNEL_PASS = 0,
    TARSKI_KERNEL_FAIL,
    TARSKI_KERNEL_TIMEOUT,
    TARSKI_KERNEL_SKIPPED,
    TARSKI_KERNEL_ERROR
} TarskiKernelStatus;

typedef struct TarskiExecSpec {
    const char *const *argv;
    const char *cwd;
    const char *stdout_file;
    uint32_t timeout_ms;
    uint32_t cpu_limit_sec;
    uint64_t mem_limit_bytes;
} TarskiExecSpec;

typedef struct TarskiExecResult {
    TarskiKernelStatus status;
    int exit_code;
    int term_signal;
    uint64_t duration_ms;
    uint64_t peak_rss_kb;
    char output_snippet[TARSKI_LOG_SNIPPET_CAP];
    size_t output_len;
} TarskiExecResult;

typedef struct TarskiKernelCheck {
    const char *name;
    const char *const *argv;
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
    const char *module_name;
    const char *target_theorem;
    const char *export_ndjson_path;
    const char *cone_ndjson_path; /* Optional target-cone NDJSON for con-ron, nanoda_bin & con-leche */
    const char *kernels_csv;      /* Optional comma-separated kernel allowlist */
    uint32_t max_jobs;            /* Max parallel kernels (0 = default 4) */
    bool fast_mode;               /* Skip leanchecker-paranoid for fast local consensus */
    bool skip_lake_build;
    bool skip_export;
    uint32_t timeout_ms;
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
    uint64_t wall_ms;

    bool consensus_passed;
} TarskiGauntletReport;

const char *tarski_kernel_status_str(TarskiKernelStatus status);
bool tarski_tool_available(const char *binary);
bool tarski_exec_sandboxed(const TarskiExecSpec *spec, TarskiExecResult *out);

void tarski_gauntlet_run_checks_ex(
    const TarskiKernelCheck *checks,
    uint32_t check_count,
    const char *cwd,
    uint32_t max_jobs,
    TarskiGauntletReport *out
);

void tarski_gauntlet_run_checks(
    const TarskiKernelCheck *checks,
    uint32_t check_count,
    const char *cwd,
    TarskiGauntletReport *out
);

/* Two-phase API so main.c can slice the target cone before invoking external kernels. */
void tarski_gauntlet_prepare_export(const TarskiGauntletConfig *cfg, TarskiGauntletReport *out);
void tarski_gauntlet_run_kernels(const TarskiGauntletConfig *cfg, TarskiGauntletReport *out);

void tarski_gauntlet_run(const TarskiGauntletConfig *cfg, TarskiGauntletReport *out);

#endif /* TARSKI_GAUNTLET_RUNNER_H */