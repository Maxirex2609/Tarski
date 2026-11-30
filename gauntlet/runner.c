#define _DEFAULT_SOURCE
#define _POSIX_C_SOURCE 200809L

#include "gauntlet/runner.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static uint64_t monotonic_ms(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 0u;
    }
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)(ts.tv_nsec / 1000000L);
}

const char *tarski_kernel_status_str(TarskiKernelStatus status) {
    switch (status) {
        case TARSKI_KERNEL_PASS:    return "PASS";
        case TARSKI_KERNEL_FAIL:    return "FAIL";
        case TARSKI_KERNEL_TIMEOUT: return "TIMEOUT";
        case TARSKI_KERNEL_SKIPPED: return "SKIPPED";
        case TARSKI_KERNEL_ERROR:   return "ERROR";
        default:                    return "UNKNOWN";
    }
}

bool tarski_tool_available(const char *binary) {
    if (!binary || binary[0] == '\0') {
        return false;
    }
    if (strchr(binary, '/') != NULL) {
        return access(binary, X_OK) == 0;
    }
    const char *path_env = getenv("PATH");
    if (!path_env) {
        return false;
    }
    char candidate[1024];
    const char *p = path_env;
    while (*p != '\0') {
        const char *colon = strchr(p, ':');
        size_t dir_len = colon ? (size_t)(colon - p) : strlen(p);
        size_t bin_len = strlen(binary);
        if (dir_len > 0u && dir_len + 1u + bin_len + 1u <= sizeof(candidate)) {
            memcpy(candidate, p, dir_len);
            candidate[dir_len] = '/';
            memcpy(candidate + dir_len + 1u, binary, bin_len + 1u);
            if (access(candidate, X_OK) == 0) {
                return true;
            }
        }
        if (!colon) {
            break;
        }
        p = colon + 1;
    }
    return false;
}

static void append_snippet(TarskiExecResult *res, const char *buf, size_t n) {
    if (n == 0u || res->output_len >= TARSKI_LOG_SNIPPET_CAP - 1u) {
        return;
    }
    size_t avail = (TARSKI_LOG_SNIPPET_CAP - 1u) - res->output_len;
    size_t copy_n = (n < avail) ? n : avail;
    memcpy(res->output_snippet + res->output_len, buf, copy_n);
    res->output_len += copy_n;
    res->output_snippet[res->output_len] = '\0';
}

bool tarski_exec_sandboxed(const TarskiExecSpec *spec, TarskiExecResult *out) {
    if (!spec || !spec->argv || !spec->argv[0] || !out) {
        return false;
    }
    memset(out, 0, sizeof(*out));
    out->exit_code = -1;

    uint32_t timeout_ms = (spec->timeout_ms == 0u) ? 30000u : spec->timeout_ms;

    int pipefd[2];
    if (pipe(pipefd) != 0) {
        out->status = TARSKI_KERNEL_ERROR;
        return false;
    }

    uint64_t t_start = monotonic_ms();
    pid_t pid = fork();
    if (pid < 0) {
        close(pipefd[0]);
        close(pipefd[1]);
        out->status = TARSKI_KERNEL_ERROR;
        return false;
    }

    if (pid == 0) {
        close(pipefd[0]);

        if (spec->cwd && spec->cwd[0] != '\0') {
            if (chdir(spec->cwd) != 0) {
                _exit(126);
            }
        }

        if (spec->stdout_file && spec->stdout_file[0] != '\0') {
            int out_fd = open(spec->stdout_file, O_WRONLY | O_CREAT | O_TRUNC, 0644);
            if (out_fd < 0) {
                _exit(126);
            }
            (void)dup2(out_fd, STDOUT_FILENO);
            close(out_fd);
            (void)dup2(pipefd[1], STDERR_FILENO);
        } else {
            (void)dup2(pipefd[1], STDOUT_FILENO);
            (void)dup2(pipefd[1], STDERR_FILENO);
        }
        close(pipefd[1]);

        if (spec->cpu_limit_sec > 0u) {
            struct rlimit rl;
            rl.rlim_cur = (rlim_t)spec->cpu_limit_sec;
            rl.rlim_max = (rlim_t)spec->cpu_limit_sec;
            (void)setrlimit(RLIMIT_CPU, &rl);
        }
        if (spec->mem_limit_bytes > 0u) {
            struct rlimit rl;
            rl.rlim_cur = (rlim_t)spec->mem_limit_bytes;
            rl.rlim_max = (rlim_t)spec->mem_limit_bytes;
            (void)setrlimit(RLIMIT_AS, &rl);
        }

        char *const *mut_argv = (char *const *)(uintptr_t)spec->argv;
        execvp(spec->argv[0], mut_argv);
        _exit(127);
    }

    close(pipefd[1]);
    int flags = fcntl(pipefd[0], F_GETFL, 0);
    if (flags >= 0) {
        (void)fcntl(pipefd[0], F_SETFL, flags | O_NONBLOCK);
    }

    bool timed_out = false;
    bool pipe_open = true;
    char read_buf[512];

    while (pipe_open) {
        uint64_t elapsed = monotonic_ms() - t_start;
        if (elapsed >= (uint64_t)timeout_ms) {
            timed_out = true;
            (void)kill(pid, SIGKILL);
            break;
        }
        int wait_ms = (int)((uint64_t)timeout_ms - elapsed);
        if (wait_ms > 50) {
            wait_ms = 50;
        }

        struct pollfd pfd;
        pfd.fd = pipefd[0];
        pfd.events = POLLIN;
        pfd.revents = 0;

        int pr = poll(&pfd, 1u, wait_ms);
        if (pr > 0) {
            if ((pfd.revents & (POLLIN | POLLHUP)) != 0) {
                for (;;) {
                    ssize_t n = read(pipefd[0], read_buf, sizeof(read_buf));
                    if (n > 0) {
                        append_snippet(out, read_buf, (size_t)n);
                    } else if (n == 0) {
                        pipe_open = false;
                        break;
                    } else {
                        if (errno == EAGAIN || errno == EWOULDBLOCK) {
                            break;
                        }
                        pipe_open = false;
                        break;
                    }
                }
            } else if ((pfd.revents & (POLLERR | POLLNVAL)) != 0) {
                pipe_open = false;
            }
        }
    }

    close(pipefd[0]);

    int wstatus = 0;
    struct rusage ru;
    memset(&ru, 0, sizeof(ru));
    while (wait4(pid, &wstatus, 0, &ru) < 0) {
        if (errno != EINTR) {
            break;
        }
    }

    out->duration_ms = monotonic_ms() - t_start;
    out->peak_rss_kb = (ru.ru_maxrss > 0L) ? (uint64_t)ru.ru_maxrss : 0u;

    if (timed_out) {
        out->status = TARSKI_KERNEL_TIMEOUT;
        out->term_signal = SIGKILL;
    } else if (WIFEXITED(wstatus)) {
        out->exit_code = WEXITSTATUS(wstatus);
        out->status = (out->exit_code == 0) ? TARSKI_KERNEL_PASS : TARSKI_KERNEL_FAIL;
    } else if (WIFSIGNALED(wstatus)) {
        out->term_signal = WTERMSIG(wstatus);
        out->status = TARSKI_KERNEL_FAIL;
    } else {
        out->status = TARSKI_KERNEL_ERROR;
    }
    return true;
}

void tarski_gauntlet_run_checks(
    const TarskiKernelCheck *checks,
    uint32_t check_count,
    const char *cwd,
    TarskiGauntletReport *out
) {
    if (!out) {
        return;
    }
    out->kernel_count = 0u;
    out->kernels_passed = 0u;
    out->kernels_failed = 0u;
    out->kernels_skipped = 0u;

    uint32_t limit = (check_count > TARSKI_MAX_KERNELS) ? TARSKI_MAX_KERNELS : check_count;
    for (uint32_t i = 0u; i < limit; ++i) {
        TarskiKernelReport *kr = &out->kernels[out->kernel_count++];
        memset(kr, 0, sizeof(*kr));
        snprintf(kr->name, sizeof(kr->name), "%s", checks[i].name ? checks[i].name : "kernel");

        if (!checks[i].argv || !checks[i].argv[0] || !tarski_tool_available(checks[i].argv[0])) {
            kr->status = TARSKI_KERNEL_SKIPPED;
            kr->exit_code = -1;
            snprintf(kr->output_snippet, sizeof(kr->output_snippet), "binary not found on PATH");
            out->kernels_skipped++;
            continue;
        }

        TarskiExecSpec spec;
        memset(&spec, 0, sizeof(spec));
        spec.argv = checks[i].argv;
        spec.cwd = cwd;
        spec.timeout_ms = checks[i].timeout_ms;

        TarskiExecResult res;
        if (!tarski_exec_sandboxed(&spec, &res)) {
            kr->status = TARSKI_KERNEL_ERROR;
            kr->exit_code = -1;
            out->kernels_failed++;
            continue;
        }

        kr->status = res.status;
        kr->exit_code = res.exit_code;
        kr->duration_ms = res.duration_ms;
        kr->peak_rss_kb = res.peak_rss_kb;
        memcpy(kr->output_snippet, res.output_snippet, sizeof(kr->output_snippet));

        if (kr->status == TARSKI_KERNEL_PASS) {
            out->kernels_passed++;
        } else {
            out->kernels_failed++;
        }
    }

    out->consensus_passed = (out->kernels_failed == 0u && out->kernels_passed >= 1u);
}

static void infer_module_name(const char *target, char *out_mod, size_t cap) {
    if (!target || cap == 0u) {
        if (cap > 0u) out_mod[0] = '\0';
        return;
    }
    const char *dot = strchr(target, '.');
    size_t len = dot ? (size_t)(dot - target) : strlen(target);
    if (len >= cap) {
        len = cap - 1u;
    }
    memcpy(out_mod, target, len);
    out_mod[len] = '\0';
}

static bool lake_env_has_tool(const char *repo_path, const char *tool_name) {
    if (!tool_name || tool_name[0] == '\0') return false;
    const char *const argv[] = { "lake", "env", "which", tool_name, NULL };
    TarskiExecSpec spec = { argv, repo_path, NULL, 5000u, 0u, 0u };
    TarskiExecResult res;
    return tarski_exec_sandboxed(&spec, &res) && res.status == TARSKI_KERNEL_PASS;
}

static bool write_nanoda_config(const char *cfg_path, const char *export_path) {
    if (!cfg_path || !export_path) return false;
    FILE *fp = fopen(cfg_path, "wb");
    if (!fp) return false;
    fprintf(fp,
        "{\n"
        "  \"export_file_path\": \"%s\",\n"
        "  \"use_stdin\": false,\n"
        "  \"permitted_axioms\": [\n"
        "    \"propext\",\n"
        "    \"Classical.choice\",\n"
        "    \"Quot.sound\",\n"
        "    \"Lean.trustCompiler\"\n"
        "  ],\n"
        "  \"unpermitted_axiom_hard_error\": false,\n"
        "  \"nat_extension\": true,\n"
        "  \"string_extension\": true,\n"
        "  \"print_success_message\": true\n"
        "}\n",
        export_path);
    bool ok = !ferror(fp);
    if (fclose(fp) != 0) ok = false;
    return ok;
}

void tarski_gauntlet_prepare_export(const TarskiGauntletConfig *cfg, TarskiGauntletReport *out) {
    if (!cfg || !out) return;
    memset(out, 0, sizeof(*out));
    uint32_t timeout = (cfg->timeout_ms == 0u) ? 120000u : cfg->timeout_ms;

    char inferred_mod[256];
    const char *mod = cfg->module_name;
    if (!mod || mod[0] == '\0') {
        infer_module_name(cfg->target_theorem, inferred_mod, sizeof(inferred_mod));
        mod = inferred_mod;
    }

    bool has_lake = tarski_tool_available("lake");

    if (cfg->skip_lake_build) {
        out->lake_build_ok = true;
    } else if (has_lake) {
        const char *const lake_argv[] = { "lake", "build", NULL };
        TarskiExecSpec spec = { lake_argv, cfg->repo_path, NULL, timeout, 0u, 0u };
        TarskiExecResult res;
        if (tarski_exec_sandboxed(&spec, &res)) {
            out->lake_build_ok = (res.status == TARSKI_KERNEL_PASS);
            out->lake_build_ms = res.duration_ms;
            out->lake_build_rss_kb = res.peak_rss_kb;
        }
    }

    if (cfg->skip_export) {
        out->export_ok = (cfg->export_ndjson_path != NULL && access(cfg->export_ndjson_path, R_OK) == 0);
    } else if (cfg->export_ndjson_path && has_lake && tarski_tool_available("lean4export")) {
        const char *const exp_argv[] = { "lake", "env", "lean4export", mod, NULL };
        TarskiExecSpec spec = { exp_argv, cfg->repo_path, cfg->export_ndjson_path, timeout, 0u, 0u };
        TarskiExecResult res;
        if (tarski_exec_sandboxed(&spec, &res)) {
            out->export_ok = (res.status == TARSKI_KERNEL_PASS);
            out->export_ms = res.duration_ms;
            out->export_rss_kb = res.peak_rss_kb;
        }
    }

    if (cfg->export_ndjson_path && access(cfg->export_ndjson_path, R_OK) == 0) {
        uint8_t digest[TARSKI_SHA256_DIGEST_SIZE];
        if (tarski_sha256_file(cfg->export_ndjson_path, digest)) {
            tarski_sha256_to_hex(digest, out->export_sha256);
            out->export_hashed = true;
        }
    }
}

void tarski_gauntlet_run_kernels(const TarskiGauntletConfig *cfg, TarskiGauntletReport *out) {
    if (!cfg || !out) return;
    uint32_t timeout = (cfg->timeout_ms == 0u) ? 120000u : cfg->timeout_ms;

    char inferred_mod[256];
    const char *mod = cfg->module_name;
    if (!mod || mod[0] == '\0') {
        infer_module_name(cfg->target_theorem, inferred_mod, sizeof(inferred_mod));
        mod = inferred_mod;
    }

    bool has_lake = tarski_tool_available("lake");
    const char *kernel_ndjson = (cfg->cone_ndjson_path && access(cfg->cone_ndjson_path, R_OK) == 0)
        ? cfg->cone_ndjson_path
        : cfg->export_ndjson_path;
    bool has_export = (kernel_ndjson != NULL && access(kernel_ndjson, R_OK) == 0);

    char abs_export_buf[4096];
    const char *resolved_export = kernel_ndjson;
    if (has_export && realpath(kernel_ndjson, abs_export_buf) != NULL) {
        resolved_export = abs_export_buf;
    }

    bool has_con_ron = has_lake && has_export && lake_env_has_tool(cfg->repo_path, "con-ron");
    bool has_nanoda = has_lake && has_export && lake_env_has_tool(cfg->repo_path, "nanoda_bin");

    char nanoda_cfg_path[256] = {0};
    bool nanoda_cfg_ready = false;
    if (has_nanoda) {
        snprintf(nanoda_cfg_path, sizeof(nanoda_cfg_path), "/tmp/tarski_nanoda_%ld.json", (long)getpid());
        nanoda_cfg_ready = write_nanoda_config(nanoda_cfg_path, resolved_export);
    }

    const char *const lc_argv[]      = { "lake", "env", "leanchecker", mod, NULL };
    const char *const lcp_argv[]     = { "lake", "env", "leanchecker", "--fresh", mod, NULL };
    const char *const conron_live[]  = { "lake", "env", "con-ron", "--verified", resolved_export, NULL };
    const char *const conron_skip[]  = { "con-ron", NULL };
    const char *const nanoda_live[]  = { "lake", "env", "nanoda_bin", nanoda_cfg_path, NULL };
    const char *const nanoda_skip[]  = { "nanoda_bin", NULL };
    const char *const cmp_argv[]     = { "comparator", resolved_export, NULL };

    const TarskiKernelCheck checks[5] = {
        { "leanchecker",          lc_argv,                                      timeout },
        { "leanchecker-paranoid", lcp_argv,                                     timeout },
        { "con-ron",              has_con_ron ? conron_live : conron_skip,      timeout },
        { "nanoda",               nanoda_cfg_ready ? nanoda_live : nanoda_skip, timeout },
        { "comparator",           cmp_argv,                                     timeout }
    };

    tarski_gauntlet_run_checks(checks, 5u, cfg->repo_path, out);

    if (nanoda_cfg_ready) {
        (void)unlink(nanoda_cfg_path);
    }
}

void tarski_gauntlet_run(const TarskiGauntletConfig *cfg, TarskiGauntletReport *out) {
    tarski_gauntlet_prepare_export(cfg, out);
    tarski_gauntlet_run_kernels(cfg, out);
}