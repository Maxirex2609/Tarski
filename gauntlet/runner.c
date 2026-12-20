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

static void append_snippet_buf(char *dst, size_t *io_len, const char *buf, size_t n) {
    if (n == 0u || *io_len >= TARSKI_LOG_SNIPPET_CAP - 1u) {
        return;
    }
    size_t avail = (TARSKI_LOG_SNIPPET_CAP - 1u) - *io_len;
    size_t copy_n = (n < avail) ? n : avail;
    memcpy(dst + *io_len, buf, copy_n);
    *io_len += copy_n;
    dst[*io_len] = '\0';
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
        (void)setpgid(0, 0);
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
            (void)kill(-pid, SIGKILL);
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
                        append_snippet_buf(out->output_snippet, &out->output_len, read_buf, (size_t)n);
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

typedef struct KernelSlot {
    uint32_t check_idx;
    pid_t pid;
    int pipe_fd;
    uint64_t start_ms;
    uint32_t timeout_ms;
    bool timed_out;
    bool active;
    size_t snippet_len;
} KernelSlot;

static void finalize_kernel_slot(
    KernelSlot *slot,
    int wstatus,
    const struct rusage *ru,
    TarskiGauntletReport *out
) {
    TarskiKernelReport *kr = &out->kernels[slot->check_idx];
    kr->duration_ms = monotonic_ms() - slot->start_ms;
    kr->peak_rss_kb = (ru->ru_maxrss > 0L) ? (uint64_t)ru->ru_maxrss : 0u;

    if (slot->timed_out) {
        kr->status = TARSKI_KERNEL_TIMEOUT;
        kr->exit_code = -1;
    } else if (WIFEXITED(wstatus)) {
        kr->exit_code = WEXITSTATUS(wstatus);
        kr->status = (kr->exit_code == 0) ? TARSKI_KERNEL_PASS : TARSKI_KERNEL_FAIL;
    } else if (WIFSIGNALED(wstatus)) {
        kr->exit_code = -1;
        kr->status = TARSKI_KERNEL_FAIL;
    } else {
        kr->exit_code = -1;
        kr->status = TARSKI_KERNEL_ERROR;
    }

    if (kr->status == TARSKI_KERNEL_PASS) {
        out->kernels_passed++;
    } else {
        out->kernels_failed++;
    }

    if (slot->pipe_fd >= 0) {
        close(slot->pipe_fd);
        slot->pipe_fd = -1;
    }
    slot->pid = -1;
    slot->active = false;
}

void tarski_gauntlet_run_checks_ex(
    const TarskiKernelCheck *checks,
    uint32_t check_count,
    const char *cwd,
    uint32_t max_jobs,
    TarskiGauntletReport *out
) {
    if (!out) {
        return;
    }
    out->kernel_count = 0u;
    out->kernels_passed = 0u;
    out->kernels_failed = 0u;
    out->kernels_skipped = 0u;
    out->wall_ms = 0u;

    uint32_t limit = (check_count > TARSKI_MAX_KERNELS) ? TARSKI_MAX_KERNELS : check_count;
    if (max_jobs == 0u) max_jobs = 4u;
    if (max_jobs > TARSKI_MAX_KERNELS) max_jobs = TARSKI_MAX_KERNELS;

    uint32_t queue[TARSKI_MAX_KERNELS];
    uint32_t queue_len = 0u;

    for (uint32_t i = 0u; i < limit; ++i) {
        TarskiKernelReport *kr = &out->kernels[out->kernel_count++];
        memset(kr, 0, sizeof(*kr));
        snprintf(kr->name, sizeof(kr->name), "%s", checks[i].name ? checks[i].name : "kernel");

        if (!checks[i].argv || !checks[i].argv[0] || !tarski_tool_available(checks[i].argv[0])) {
            kr->status = TARSKI_KERNEL_SKIPPED;
            kr->exit_code = -1;
            snprintf(kr->output_snippet, sizeof(kr->output_snippet), "binary not found on PATH");
            out->kernels_skipped++;
        } else {
            queue[queue_len++] = i;
        }
    }

    uint64_t t_wall_start = monotonic_ms();

    KernelSlot slots[TARSKI_MAX_KERNELS];
    for (uint32_t s = 0u; s < TARSKI_MAX_KERNELS; ++s) {
        memset(&slots[s], 0, sizeof(slots[s]));
        slots[s].pid = -1;
        slots[s].pipe_fd = -1;
    }

    uint32_t next_q = 0u;
    uint32_t active_count = 0u;
    char read_buf[512];

    while (next_q < queue_len || active_count > 0u) {
        /* 1. Fill available worker slots up to max_jobs */
        while (active_count < max_jobs && next_q < queue_len) {
            uint32_t cidx = queue[next_q++];
            uint32_t sidx = 0u;
            while (sidx < max_jobs && slots[sidx].active) {
                sidx++;
            }
            if (sidx >= max_jobs) break;

            int pipefd[2];
            if (pipe(pipefd) != 0) {
                out->kernels[cidx].status = TARSKI_KERNEL_ERROR;
                out->kernels[cidx].exit_code = -1;
                out->kernels_failed++;
                continue;
            }

            uint64_t t_start = monotonic_ms();
            pid_t pid = fork();
            if (pid < 0) {
                close(pipefd[0]);
                close(pipefd[1]);
                out->kernels[cidx].status = TARSKI_KERNEL_ERROR;
                out->kernels[cidx].exit_code = -1;
                out->kernels_failed++;
                continue;
            }

            if (pid == 0) {
        (void)setpgid(0, 0);
                close(pipefd[0]);
                if (cwd && cwd[0] != '\0') {
                    if (chdir(cwd) != 0) _exit(126);
                }
                (void)dup2(pipefd[1], STDOUT_FILENO);
                (void)dup2(pipefd[1], STDERR_FILENO);
                close(pipefd[1]);
                char *const *mut_argv = (char *const *)(uintptr_t)checks[cidx].argv;
                execvp(checks[cidx].argv[0], mut_argv);
                _exit(127);
            }

            close(pipefd[1]);
            int flags = fcntl(pipefd[0], F_GETFL, 0);
            if (flags >= 0) {
                (void)fcntl(pipefd[0], F_SETFL, flags | O_NONBLOCK);
            }

            slots[sidx].check_idx = cidx;
            slots[sidx].pid = pid;
            slots[sidx].pipe_fd = pipefd[0];
            slots[sidx].start_ms = t_start;
            slots[sidx].timeout_ms = (checks[cidx].timeout_ms == 0u) ? 30000u : checks[cidx].timeout_ms;
            slots[sidx].timed_out = false;
            slots[sidx].active = true;
            slots[sidx].snippet_len = 0u;
            active_count++;
        }

        if (active_count == 0u) break;

        /* 2. Enforce per-kernel timeouts and build poll set */
        struct pollfd pfds[TARSKI_MAX_KERNELS];
        uint32_t pfd_slot[TARSKI_MAX_KERNELS];
        nfds_t nfds = 0u;
        uint64_t now = monotonic_ms();

        for (uint32_t s = 0u; s < max_jobs; ++s) {
            if (!slots[s].active) continue;
            if (now - slots[s].start_ms >= (uint64_t)slots[s].timeout_ms) {
                slots[s].timed_out = true;
                (void)kill(-slots[s].pid, SIGKILL);
                (void)kill(slots[s].pid, SIGKILL);
                int wstatus = 0;
                struct rusage ru;
                memset(&ru, 0, sizeof(ru));
                while (wait4(slots[s].pid, &wstatus, 0, &ru) < 0) {
                    if (errno != EINTR) break;
                }
                finalize_kernel_slot(&slots[s], wstatus, &ru, out);
                active_count--;
                continue;
            }
            if (slots[s].pipe_fd >= 0) {
                pfds[nfds].fd = slots[s].pipe_fd;
                pfds[nfds].events = POLLIN;
                pfds[nfds].revents = 0;
                pfd_slot[nfds] = s;
                nfds++;
            }
        }

        if (active_count == 0u) continue;

        /* 3. Poll active pipes (or short wait if all pipes already hit EOF) */
        if (nfds > 0u) {
            int pr = poll(pfds, nfds, 25);
            if (pr > 0) {
                for (nfds_t k = 0u; k < nfds; ++k) {
                    if (pfds[k].revents == 0) continue;
                    KernelSlot *slot = &slots[pfd_slot[k]];
                    TarskiKernelReport *kr = &out->kernels[slot->check_idx];
                    if ((pfds[k].revents & (POLLIN | POLLHUP)) != 0) {
                        for (;;) {
                            ssize_t n = read(slot->pipe_fd, read_buf, sizeof(read_buf));
                            if (n > 0) {
                                append_snippet_buf(kr->output_snippet, &slot->snippet_len, read_buf, (size_t)n);
                            } else if (n == 0) {
                                close(slot->pipe_fd);
                                slot->pipe_fd = -1;
                                break;
                            } else {
                                if (errno == EAGAIN || errno == EWOULDBLOCK) break;
                                close(slot->pipe_fd);
                                slot->pipe_fd = -1;
                                break;
                            }
                        }
                    } else if ((pfds[k].revents & (POLLERR | POLLNVAL)) != 0) {
                        close(slot->pipe_fd);
                        slot->pipe_fd = -1;
                    }
                }
            }
        } else {
            (void)poll(NULL, 0u, 10);
        }

        /* 4. Reap any exited children non-blockingly */
        for (uint32_t s = 0u; s < max_jobs; ++s) {
            if (!slots[s].active) continue;
            int wstatus = 0;
            struct rusage ru;
            memset(&ru, 0, sizeof(ru));
            pid_t wp = wait4(slots[s].pid, &wstatus, WNOHANG, &ru);
            if (wp == slots[s].pid) {
                if (slots[s].pipe_fd >= 0) {
                    TarskiKernelReport *kr = &out->kernels[slots[s].check_idx];
                    for (;;) {
                        ssize_t n = read(slots[s].pipe_fd, read_buf, sizeof(read_buf));
                        if (n > 0) {
                            append_snippet_buf(kr->output_snippet, &slots[s].snippet_len, read_buf, (size_t)n);
                        } else {
                            break;
                        }
                    }
                }
                finalize_kernel_slot(&slots[s], wstatus, &ru, out);
                active_count--;
            }
        }
    }

    out->wall_ms = monotonic_ms() - t_wall_start;
    out->consensus_passed = (out->kernels_failed == 0u && out->kernels_passed >= 1u);
}

void tarski_gauntlet_run_checks(
    const TarskiKernelCheck *checks,
    uint32_t check_count,
    const char *cwd,
    TarskiGauntletReport *out
) {
    tarski_gauntlet_run_checks_ex(checks, check_count, cwd, 4u, out);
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
    if (tarski_tool_available(tool_name)) return true;
    TarskiExecSpec spec = { argv, repo_path, NULL, 30000u, 0u, 0u };
    TarskiExecResult res;
    return tarski_exec_sandboxed(&spec, &res) && res.status == TARSKI_KERNEL_PASS;
}

static bool csv_contains_token(const char *csv, const char *token) {
    if (!csv || !token || token[0] == '\0') return false;
    size_t tlen = strlen(token);
    const char *p = csv;
    while (*p != '\0') {
        while (*p == ' ' || *p == ',') p++;
        if (*p == '\0') break;
        const char *start = p;
        while (*p != '\0' && *p != ',') p++;
        const char *end = p;
        while (end > start && end[-1] == ' ') end--;
        if ((size_t)(end - start) == tlen && memcmp(start, token, tlen) == 0) {
            return true;
        }
    }
    return false;
}

static bool kernel_selected(const char *name, const TarskiGauntletConfig *cfg) {
    if (cfg->kernels_csv && cfg->kernels_csv[0] != '\0') {
        return csv_contains_token(cfg->kernels_csv, name);
    }
    if (cfg->fast_mode && strcmp(name, "leanchecker-paranoid") == 0) {
        return false;
    }
    return true;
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

static void resolve_lean4export_bin(const char *repo_path, char *out, size_t cap) {
    if (!out || cap == 0u) return;
    snprintf(out, cap, "lean4export");
    if (!repo_path || repo_path[0] == '\0') return;
    char tc_path[1024];
    snprintf(tc_path, sizeof(tc_path), "%s/lean-toolchain", repo_path);
    FILE *f = fopen(tc_path, "rb");
    if (!f) return;
    char line[256] = {0};
    if (fgets(line, (int)sizeof(line), f)) {
        const char *colon = strchr(line, ':');
        const char *ver = colon ? (colon + 1) : line;
        char clean[128];
        size_t j = 0u;
        for (size_t i = 0u; ver[i] != '\0' && j + 1u < sizeof(clean); ++i) {
            if (ver[i] != ' ' && ver[i] != '\t' && ver[i] != '\r' && ver[i] != '\n') {
                clean[j++] = ver[i];
            }
        }
        clean[j] = '\0';
        const char *home = getenv("HOME");
        if (home && home[0] != '\0' && clean[0] != '\0') {
            char cand[1024];
            snprintf(cand, sizeof(cand), "%s/.local/bin/lean4export-%s", home, clean);
            if (access(cand, X_OK) == 0) {
                snprintf(out, cap, "%s", cand);
            }
        }
    }
    fclose(f);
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
        const char *const lake_argv[] = { "lake", "build", (mod && mod[0]) ? mod : NULL, NULL };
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
        char exp_bin[1024];
        resolve_lean4export_bin(cfg->repo_path, exp_bin, sizeof(exp_bin));
        const char *const exp_argv[] = { "lake", "env", exp_bin, mod, NULL };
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

    bool want_con_ron   = kernel_selected("con-ron", cfg);
    bool want_nanoda    = kernel_selected("nanoda", cfg);
    bool want_con_leche = kernel_selected("con-leche", cfg);

    bool has_con_ron   = want_con_ron   && has_lake && has_export && lake_env_has_tool(cfg->repo_path, "con-ron");
    bool has_nanoda    = want_nanoda    && has_lake && has_export && lake_env_has_tool(cfg->repo_path, "nanoda_bin");
    bool has_con_leche = want_con_leche && has_lake && has_export && lake_env_has_tool(cfg->repo_path, "con-leche");

    char nanoda_cfg_path[256] = {0};
    bool nanoda_cfg_ready = false;
    if (has_nanoda) {
        snprintf(nanoda_cfg_path, sizeof(nanoda_cfg_path), "/tmp/tarski_nanoda_%ld.json", (long)getpid());
        nanoda_cfg_ready = write_nanoda_config(nanoda_cfg_path, resolved_export);
    }

    const char *const lc_argv[]       = { "lake", "env", "leanchecker", mod, NULL };
    const char *const lcp_argv[]      = { "lake", "env", "leanchecker", "--fresh", mod, NULL };
    const char *const conron_live[]   = { "lake", "env", "con-ron", "--verified", resolved_export, NULL };
    const char *const conron_skip[]   = { "con-ron", NULL };
    const char *const nanoda_live[]   = { "lake", "env", "nanoda_bin", nanoda_cfg_path, NULL };
    const char *const nanoda_skip[]   = { "nanoda_bin", NULL };
    const char *const conleche_live[] = { "lake", "env", "con-leche", "--verified", resolved_export, NULL };
    const char *const conleche_skip[] = { "con-leche", NULL };
    const char *const cmp_argv[]      = { "comparator", resolved_export, NULL };

    const TarskiKernelCheck all_checks[6] = {
        { "leanchecker",          lc_argv,                                        timeout },
        { "leanchecker-paranoid", lcp_argv,                                       timeout },
        { "con-ron",              has_con_ron ? conron_live : conron_skip,        timeout },
        { "nanoda",               nanoda_cfg_ready ? nanoda_live : nanoda_skip,   timeout },
        { "con-leche",            has_con_leche ? conleche_live : conleche_skip,  timeout },
        { "comparator",           cmp_argv,                                       timeout }
    };

    TarskiKernelCheck selected[6];
    uint32_t sel_count = 0u;
    for (uint32_t i = 0u; i < 6u; ++i) {
        if (kernel_selected(all_checks[i].name, cfg)) {
            selected[sel_count++] = all_checks[i];
        }
    }

    tarski_gauntlet_run_checks_ex(selected, sel_count, cfg->repo_path, cfg->max_jobs, out);

    if (nanoda_cfg_ready) {
        (void)unlink(nanoda_cfg_path);
    }
}

void tarski_gauntlet_run(const TarskiGauntletConfig *cfg, TarskiGauntletReport *out) {
    tarski_gauntlet_prepare_export(cfg, out);
    tarski_gauntlet_run_kernels(cfg, out);
}