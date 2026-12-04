#define _POSIX_C_SOURCE 200809L

#include "server/http_server.h"

#include "decompiler/explain.h"
#include "ledger/receipt.h"

#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <time.h>
#include <sys/stat.h>
#include <unistd.h>

#define TARSKI_STUDIO_STATUS_PATH   "/tmp/tarski_studio_status.json"
#define TARSKI_STUDIO_RECEIPT_PATH  "/tmp/tarski_studio_last.receipt.json"
#define TARSKI_STUDIO_LADDER_PATH   "/tmp/tarski_studio_last.ladder.json"
#define TARSKI_STUDIO_HTML_PATH     "/tmp/tarski_studio_last.html"
#define TARSKI_STUDIO_BADGE_PATH    "/tmp/tarski_studio_last.badge.svg"

static volatile sig_atomic_t g_stop_server = 0;

static void handle_sigint(int sig) {
    (void)sig;
    g_stop_server = 1;
}

static uint64_t monotonic_ms(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0u;
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)(ts.tv_nsec / 1000000L);
}

static char *dup_str_n(const char *s, size_t n) {
    char *out = (char *)malloc(n + 1u);
    if (!out) return NULL;
    if (n > 0u) memcpy(out, s, n);
    out[n] = '\0';
    return out;
}

static char *read_file_all(const char *path, size_t *out_len) {
    FILE *fp = fopen(path, "rb");
    if (!fp) return NULL;
    if (fseek(fp, 0, SEEK_END) != 0) { fclose(fp); return NULL; }
    long sz = ftell(fp);
    if (sz < 0 || sz > 512L * 1024L * 1024L) { fclose(fp); return NULL; }
    rewind(fp);
    char *buf = (char *)malloc((size_t)sz + 1u);
    if (!buf) { fclose(fp); return NULL; }
    size_t n = fread(buf, 1u, (size_t)sz, fp);
    fclose(fp);
    buf[n] = '\0';
    if (out_len) *out_len = n;
    return buf;
}

static char *extract_json_str_alloc(const char *body, size_t body_len, const char *key, size_t *out_len) {
    if (!body || !key) return NULL;
    char pat[128];
    int pn = snprintf(pat, sizeof(pat), "\"%s\"", key);
    if (pn <= 0 || (size_t)pn >= sizeof(pat)) return NULL;

    const char *end = body + body_len;
    const char *p = strstr(body, pat);
    if (!p || p >= end) return NULL;
    p += (size_t)pn;
    while (p < end && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) p++;
    if (p >= end || *p != ':') return NULL;
    p++;
    while (p < end && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) p++;
    if (p >= end || *p != '"') return NULL;
    p++;

    size_t cap = 256u;
    size_t len = 0u;
    char *buf = (char *)malloc(cap);
    if (!buf) return NULL;

    while (p < end && *p != '"') {
        char ch = *p++;
        if (ch == '\\' && p < end) {
            char esc = *p++;
            switch (esc) {
                case 'n':  ch = '\n'; break;
                case 'r':  ch = '\r'; break;
                case 't':  ch = '\t'; break;
                case 'b':  ch = '\b'; break;
                case 'f':  ch = '\f'; break;
                case '"':  ch = '"';  break;
                case '\\': ch = '\\'; break;
                case '/':  ch = '/';  break;
                default:   ch = esc;  break;
            }
        }
        if (len + 2u > cap) {
            cap *= 2u;
            char *nb = (char *)realloc(buf, cap);
            if (!nb) { free(buf); return NULL; }
            buf = nb;
        }
        buf[len++] = ch;
    }
    if (p >= end || *p != '"') {
        free(buf);
        return NULL;
    }
    buf[len] = '\0';
    if (out_len) *out_len = len;
    return buf;
}

static bool extract_json_str(const char *body, size_t body_len, const char *key, char *out, size_t cap) {
    if (!out || cap == 0u) return false;
    out[0] = '\0';
    size_t len = 0u;
    char *val = extract_json_str_alloc(body, body_len, key, &len);
    if (!val) return false;
    size_t copy_n = (len < cap - 1u) ? len : (cap - 1u);
    memcpy(out, val, copy_n);
    out[copy_n] = '\0';
    free(val);
    return true;
}

static bool extract_json_bool(const char *body, size_t body_len, const char *key, bool default_val) {
    if (!body || !key) return default_val;
    char pat[128];
    int pn = snprintf(pat, sizeof(pat), "\"%s\"", key);
    if (pn <= 0 || (size_t)pn >= sizeof(pat)) return default_val;

    const char *end = body + body_len;
    const char *p = strstr(body, pat);
    if (!p || p >= end) return default_val;
    p += (size_t)pn;
    while (p < end && (*p == ' ' || *p == '\t' || *p == ':')) p++;
    if ((size_t)(end - p) >= 4u && memcmp(p, "true", 4u) == 0) return true;
    if ((size_t)(end - p) >= 5u && memcmp(p, "false", 5u) == 0) return false;
    return default_val;
}

static void json_escape_into(const char *src, char *dst, size_t cap) {
    size_t j = 0u;
    if (!src || cap == 0u) {
        if (cap > 0u) dst[0] = '\0';
        return;
    }
    for (const unsigned char *p = (const unsigned char *)src; *p != '\0' && j + 6u < cap; ++p) {
        if (*p == '"' || *p == '\\') {
            dst[j++] = '\\';
            dst[j++] = (char)*p;
        } else if (*p == '\n') {
            dst[j++] = '\\'; dst[j++] = 'n';
        } else if (*p == '\r') {
            dst[j++] = '\\'; dst[j++] = 'r';
        } else if (*p >= 0x20u) {
            dst[j++] = (char)*p;
        }
    }
    dst[j] = '\0';
}

static bool contains_case_insensitive(const char *haystack, const char *needle) {
    if (!haystack || !needle || needle[0] == '\0') return false;
    size_t nlen = strlen(needle);
    for (const char *p = haystack; *p != '\0'; ++p) {
        size_t i = 0u;
        while (i < nlen && p[i] != '\0' &&
               tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i])) {
            i++;
        }
        if (i == nlen) return true;
    }
    return false;
}

bool tarski_repo_uses_mathlib(const char *repo_path) {
    if (!repo_path || repo_path[0] == '\0') return false;
    static const char *const FILES[3] = {
        "lakefile.lean",
        "lakefile.toml",
        "lake-manifest.json"
    };
    char fpath[1024];
    for (size_t i = 0u; i < 3u; ++i) {
        int n = snprintf(fpath, sizeof(fpath), "%s/%s", repo_path, FILES[i]);
        if (n <= 0 || (size_t)n >= sizeof(fpath)) continue;
        size_t len = 0u;
        char *buf = read_file_all(fpath, &len);
        if (!buf) continue;
        bool found = contains_case_insensitive(buf, "mathlib");
        free(buf);
        if (found) return true;
    }
    return false;
}

static bool is_remote_git_url(const char *s) {
    if (!s) return false;
    return strncmp(s, "https://", 8u) == 0 ||
           strncmp(s, "http://", 7u) == 0 ||
           strncmp(s, "git@", 4u) == 0;
}

static bool is_safe_git_url(const char *s) {
    if (!is_remote_git_url(s)) return false;
    for (const unsigned char *p = (const unsigned char *)s; *p != '\0'; ++p) {
        if (*p <= 0x20u || *p == ';' || *p == '|' || *p == '&' || *p == '$' || *p == '`') {
            return false;
        }
    }
    return true;
}

static int run_cmd_with_timeout(const char *const *argv, const char *cwd, const char *stdout_file, uint32_t timeout_sec) {
    pid_t pid = fork();
    if (pid < 0) return -1;
    if (pid == 0) {
        if (cwd && cwd[0] != '\0') {
            if (chdir(cwd) != 0) _exit(126);
        }
        if (stdout_file && stdout_file[0] != '\0') {
            int fd = open(stdout_file, O_WRONLY | O_CREAT | O_TRUNC, 0644);
            if (fd < 0) _exit(126);
            (void)dup2(fd, STDOUT_FILENO);
            close(fd);
        }
        char *const *mut_argv = (char *const *)(uintptr_t)argv;
        execvp(argv[0], mut_argv);
        _exit(127);
    }

    uint64_t t0 = monotonic_ms();
    uint64_t limit_ms = (uint64_t)timeout_sec * 1000u;
    int wstatus = 0;
    for (;;) {
        pid_t wp = waitpid(pid, &wstatus, WNOHANG);
        if (wp == pid) {
            return WIFEXITED(wstatus) ? WEXITSTATUS(wstatus) : -1;
        }
        if (wp < 0 && errno != EINTR) {
            return -1;
        }
        if (monotonic_ms() - t0 >= limit_ms) {
            (void)kill(pid, SIGKILL);
            while (waitpid(pid, &wstatus, 0) < 0) {
                if (errno != EINTR) break;
            }
            return 124;
        }
        struct timespec ts = { 0, 100000000L }; /* 100 ms */
        (void)nanosleep(&ts, NULL);
    }
}

static bool clone_git_repo(const char *url, const char *dest_dir) {
    if (!is_safe_git_url(url) || !dest_dir || dest_dir[0] == '\0') return false;
    const char *const rm_argv[] = { "rm", "-rf", dest_dir, NULL };
    (void)run_cmd_with_timeout(rm_argv, NULL, NULL, 30u);

    const char *const git_argv[] = { "git", "clone", "--depth", "1", url, dest_dir, NULL };
    return run_cmd_with_timeout(git_argv, NULL, NULL, 300u) == 0;
}

static void write_studio_status(
    const char *job_id,
    const char *state,
    uint32_t stage,
    const char *stage_label,
    const char *detail,
    uint64_t elapsed_ms,
    const char *verdict,
    bool has_html,
    bool has_receipt
) {
    char tmp_path[256];
    snprintf(tmp_path, sizeof(tmp_path), "%s.tmp.%ld", TARSKI_STUDIO_STATUS_PATH, (long)getpid());
    FILE *fp = fopen(tmp_path, "wb");
    if (!fp) return;

    char e_job[128], e_state[64], e_label[256], e_detail[512], e_verdict[128];
    json_escape_into(job_id ? job_id : "", e_job, sizeof(e_job));
    json_escape_into(state ? state : "idle", e_state, sizeof(e_state));
    json_escape_into(stage_label ? stage_label : "", e_label, sizeof(e_label));
    json_escape_into(detail ? detail : "", e_detail, sizeof(e_detail));
    json_escape_into(verdict ? verdict : "", e_verdict, sizeof(e_verdict));

    fprintf(fp,
        "{\"job_id\":\"%s\",\"state\":\"%s\",\"stage\":%u,\"total_stages\":5,"
        "\"stage_label\":\"%s\",\"detail\":\"%s\",\"elapsed_ms\":%llu,"
        "\"verdict\":\"%s\",\"has_html\":%s,\"has_receipt\":%s}\n",
        e_job, e_state, stage, e_label, e_detail,
        (unsigned long long)elapsed_ms, e_verdict,
        has_html ? "true" : "false",
        has_receipt ? "true" : "false");
    (void)fclose(fp);
    (void)rename(tmp_path, TARSKI_STUDIO_STATUS_PATH);
}

static void infer_module_from_target(const char *target, char *out, size_t cap) {
    const char *dot = strchr(target, '.');
    size_t len = dot ? (size_t)(dot - target) : strlen(target);
    if (len >= cap) len = cap - 1u;
    memcpy(out, target, len);
    out[len] = '\0';
}

bool tarski_http_parse_request(const char *raw, size_t raw_len, TarskiHttpRequest *out) {
    if (!raw || raw_len == 0u || !out) return false;
    memset(out, 0, sizeof(*out));

    const char *line_end = strstr(raw, "\r\n");
    if (!line_end) line_end = strchr(raw, '\n');
    if (!line_end) return false;

    const char *sp1 = memchr(raw, ' ', (size_t)(line_end - raw));
    if (!sp1) return false;
    size_t mlen = (size_t)(sp1 - raw);
    if (mlen == 0u || mlen >= sizeof(out->method)) return false;
    memcpy(out->method, raw, mlen);
    out->method[mlen] = '\0';

    const char *path_start = sp1 + 1;
    const char *sp2 = memchr(path_start, ' ', (size_t)(line_end - path_start));
    if (!sp2) return false;
    size_t plen = (size_t)(sp2 - path_start);
    if (plen == 0u || plen >= sizeof(out->path)) return false;
    memcpy(out->path, path_start, plen);
    out->path[plen] = '\0';

    char *q = strchr(out->path, '?');
    if (q) *q = '\0';

    const char *hdr_end = strstr(raw, "\r\n\r\n");
    size_t sep_len = 4u;
    if (!hdr_end) {
        hdr_end = strstr(raw, "\n\n");
        sep_len = 2u;
    }
    if (hdr_end) {
        out->body = hdr_end + sep_len;
        size_t off = (size_t)(out->body - raw);
        out->body_len = (off <= raw_len) ? (raw_len - off) : 0u;
    }
    return true;
}

size_t tarski_http_format_headers(const TarskiHttpResponse *res, char *out, size_t cap) {
    if (!res || !out || cap == 0u) return 0u;
    const char *cache_hdrs = res->no_cache
        ? "Cache-Control: no-store, no-cache, must-revalidate, max-age=0\r\n"
          "Pragma: no-cache\r\n"
          "Expires: 0\r\n"
        : "";
    const char *extra = res->extra_headers ? res->extra_headers : "";
    int n = snprintf(out, cap,
        "HTTP/1.1 %d %s\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %zu\r\n"
        "%s"
        "%s"
        "Access-Control-Allow-Origin: *\r\n"
        "Access-Control-Allow-Headers: Content-Type\r\n"
        "Connection: close\r\n\r\n",
        res->status_code,
        res->status_text ? res->status_text : "OK",
        res->content_type ? res->content_type : "text/plain",
        res->body_len,
        cache_hdrs,
        extra);
    if (n <= 0) return 0u;
    return ((size_t)n < cap) ? (size_t)n : (cap - 1u);
}

static const char *const STUDIO_HTML_CHUNKS[] = {
    "<!DOCTYPE html>\n<html lang=\"en\" data-theme=\"light\">\n<head>\n"
    "<meta charset=\"UTF-8\">\n<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">\n"
    "<title>TARSKI Verification Studio</title>\n<style>\n"
    ":root{--bg:#F8F6F1;--surface:#FFFFFF;--border:#E6E2D8;--ink:#1C1917;--muted:#57534E;--crimson:#C80815;--emerald:#15803D;--amber:#B45309;--code-bg:#F2EFE9;}\n"
    "[data-theme=dark]{--bg:#141312;--surface:#1C1B19;--border:#2E2C28;--ink:#F5F2EB;--muted:#A8A29E;--crimson:#E11D2E;--emerald:#22C55E;--amber:#F59E0B;--code-bg:#252320;}\n"
    "*{box-sizing:border-box;margin:0;padding:0;}\n"
    "body{font-family:-apple-system,BlinkMacSystemFont,'Segoe UI',Roboto,sans-serif;background:var(--bg);color:var(--ink);line-height:1.5;}\n"
    "header{background:var(--surface);border-bottom:1px solid var(--border);padding:16px 28px;display:flex;align-items:center;justify-content:space-between;}\n"
    ".brand{display:flex;align-items:center;gap:14px;}\n"
    ".sub{font-size:12px;color:var(--muted);letter-spacing:0.06em;text-transform:uppercase;}\n"
    ".btn{background:var(--ink);color:var(--bg);border:none;padding:9px 16px;border-radius:6px;font-size:13px;font-weight:600;cursor:pointer;text-decoration:none;display:inline-block;}\n"
    ".btn.primary{background:var(--crimson);color:#fff;}\n"
    ".btn.crimson-outline{background:transparent;color:var(--crimson);border:1.5px solid var(--crimson);}\n"
    ".btn.emerald{background:var(--emerald);color:#fff;}\n"
    ".btn.ghost{background:transparent;color:var(--ink);border:1px solid var(--border);}\n"
    ".btn.sm{padding:5px 10px;font-size:12px;}\n"
    "main{max-width:1440px;width:95%;margin:28px auto;padding:0 12px 60px;}\n"
    ".tabs{display:flex;flex-wrap:wrap;gap:6px;border-bottom:1px solid var(--border);margin-bottom:24px;}\n"
    ".tab{padding:10px 16px;background:none;border:none;border-bottom:2px solid transparent;color:var(--muted);font-weight:600;cursor:pointer;font-size:14px;}\n"
    ".tab.active{color:var(--ink);border-bottom-color:var(--crimson);}\n"
    ".tab-panel{display:none;}\n"
    ".tab-panel.active{display:block;}\n"
    ".card{background:var(--surface);border:1px solid var(--border);border-radius:10px;padding:24px;margin-bottom:20px;}\n"
    "h2{font-family:Georgia,'Times New Roman',serif;font-size:21px;font-weight:600;margin-bottom:14px;}\n",

    ".grid{display:grid;grid-template-columns:1fr 1fr;gap:14px;}\n"
    "label{display:block;font-size:12px;font-weight:600;color:var(--muted);text-transform:uppercase;letter-spacing:0.04em;margin-bottom:5px;}\n"
    "input[type=text],textarea{width:100%;padding:9px 12px;border:1px solid var(--border);border-radius:6px;background:var(--bg);color:var(--ink);font-family:ui-monospace,monospace;font-size:13px;}\n"
    "textarea{min-height:170px;resize:vertical;line-height:1.45;}\n"
    ".mode-bar{display:inline-flex;border:1px solid var(--border);border-radius:7px;overflow:hidden;margin-bottom:16px;}\n"
    ".mode-btn{padding:7px 14px;background:var(--bg);color:var(--muted);border:none;font-size:12.5px;font-weight:600;cursor:pointer;}\n"
    ".mode-btn.active{background:var(--ink);color:var(--bg);}\n"
    ".checks{display:flex;flex-wrap:wrap;gap:18px;margin:14px 0;font-size:13px;color:var(--muted);}\n"
    ".checks label{display:inline-flex;align-items:center;gap:6px;text-transform:none;font-weight:500;cursor:pointer;}\n"
    ".actions{display:flex;flex-wrap:wrap;gap:10px;align-items:center;margin-top:8px;}\n"
    ".dropzone{border:1.5px dashed var(--border);border-radius:8px;padding:26px;text-align:center;background:var(--bg);color:var(--muted);cursor:pointer;margin-bottom:16px;}\n"
    ".dropzone.over{border-color:var(--crimson);color:var(--ink);}\n"
    ".prog-wrap{margin:16px 0;padding:14px 16px;border:1px solid var(--border);border-radius:8px;background:var(--bg);}\n"
    ".prog-top{display:flex;justify-content:space-between;font-size:13px;font-weight:600;margin-bottom:8px;}\n"
    ".prog-track{height:8px;border-radius:999px;background:var(--border);overflow:hidden;}\n"
    ".prog-fill{height:100%;background:var(--crimson);width:0%;transition:width 0.3s ease;}\n"
    ".banner{display:flex;flex-wrap:wrap;gap:10px;align-items:center;justify-content:space-between;padding:14px 16px;border:1px solid var(--border);border-radius:8px;background:var(--bg);margin:14px 0;}\n"
    ".stats{display:grid;grid-template-columns:repeat(auto-fit,minmax(180px,1fr));gap:12px;margin-bottom:18px;}\n"
    ".stat{background:var(--bg);border:1px solid var(--border);border-radius:8px;padding:14px 16px;}\n"
    ".stat-v{font-family:Georgia,serif;font-size:24px;font-weight:700;color:var(--ink);}\n"
    ".stat-v.ok{color:var(--emerald);}.stat-v.bad{color:var(--crimson);}\n"
    ".stat-k{font-size:11px;text-transform:uppercase;letter-spacing:0.05em;color:var(--muted);margin-top:2px;}\n"
    ".toolbar{display:flex;flex-wrap:wrap;gap:10px;align-items:center;justify-content:space-between;margin-bottom:14px;}\n"
    ".fpills{display:flex;gap:8px;flex-wrap:wrap;}\n"
    ".fpill{padding:5px 12px;border-radius:999px;border:1px solid var(--border);background:var(--bg);color:var(--muted);font-size:12px;font-weight:600;cursor:pointer;}\n"
    ".fpill.active{background:var(--ink);color:var(--bg);border-color:var(--ink);}\n"
    "table{width:100%;border-collapse:collapse;font-size:13px;table-layout:fixed;}\n"
    ".ellip{display:block;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;}\n"
    ".nw{white-space:nowrap;}\n"
    ".sig-cp{cursor:pointer;border-bottom:1px dotted var(--muted);}\n"
    ".pager{display:flex;align-items:center;justify-content:space-between;flex-wrap:wrap;gap:10px;margin-top:14px;font-size:12.5px;color:var(--muted);}\n"
    ".pager-btns{display:flex;align-items:center;gap:8px;}\n",
    "th,td{text-align:left;padding:10px 10px;border-bottom:1px solid var(--border);vertical-align:middle;}\n"
    "th{font-size:11px;text-transform:uppercase;letter-spacing:0.05em;color:var(--muted);white-space:nowrap;}\n"
    ".mono{font-family:ui-monospace,monospace;font-size:12px;}\n"
    "details{margin-top:12px;}summary{cursor:pointer;font-size:13px;font-weight:600;color:var(--muted);margin-bottom:8px;}\n"
    "pre{background:var(--code-bg);border:1px solid var(--border);border-radius:6px;padding:14px;overflow:auto;font-family:ui-monospace,monospace;font-size:12.5px;max-height:460px;}\n"
    ".pill{display:inline-block;padding:3px 10px;border-radius:999px;font-size:11.5px;font-weight:700;letter-spacing:0.04em;}\n"
    ".pill.ok{background:rgba(21,128,61,0.12);color:var(--emerald);}\n"
    ".pill.bad{background:rgba(200,8,21,0.12);color:var(--crimson);}\n"
    ".pill.wait{background:rgba(180,83,9,0.12);color:var(--amber);}\n",
    ":root{--sw-paper:#FFFFFF;--sw-ledger:#F4F3EF;--sw-rule:#D6D3CD;--sw-em:#116B4A;--sw-cr:#C80815;--sw-ink:#141413;}\n"
    "[data-theme=\"dark\"]{--sw-paper:#121212;--sw-ledger:#0B0B0B;--sw-rule:#2A2A2A;--sw-em:#10B981;--sw-cr:#E11D2E;--sw-ink:#EDEDEC;}\n"
    ".prog-head{display:flex;align-items:baseline;justify-content:space-between;gap:16px;margin-bottom:8px;font-size:12.5px;}\n"
    "#a-stage{font-weight:600;letter-spacing:0.01em;}\n"
    "#a-timer{margin-left:auto;font-variant-numeric:tabular-nums;white-space:nowrap;color:var(--muted);}\n"
    ".steps{display:grid;grid-template-columns:repeat(5,1fr);border:1px solid var(--sw-rule);border-radius:0;background:var(--sw-paper);margin-bottom:12px;}\n"
    ".st-step{display:flex;align-items:center;gap:6px;padding:9px 10px 8px;border-right:1px solid var(--sw-rule);border-bottom:2px solid transparent;border-radius:0;font-size:10px;font-weight:700;letter-spacing:0.12em;text-transform:uppercase;color:var(--muted);font-variant-numeric:tabular-nums;white-space:nowrap;overflow:hidden;}\n"
    ".st-step:last-child{border-right:none;}\n"
    ".st-step.done{color:var(--sw-em);border-bottom-color:var(--sw-em);}\n"
    ".st-step.active{color:var(--sw-ink);background:#EFECE6;border-bottom-color:var(--sw-cr);position:relative;}\n"
    "[data-theme=\"dark\"] .st-step.active{background:#1E1E1E;}\n"
    ".st-step.active::after{content:'';position:absolute;left:0;bottom:-2px;height:2px;width:36%;background:var(--sw-ink);animation:sw-scan 1.15s ease-in-out infinite;}\n"
    ".st-live{width:6px;height:6px;background:var(--sw-cr);display:inline-block;margin-left:auto;flex-shrink:0;animation:sw-blink 0.9s steps(2,end) infinite;}\n"
    "@keyframes sw-scan{0%{left:0;width:28%;}50%{left:42%;width:45%;}100%{left:72%;width:28%;}}\n"
    "@keyframes sw-blink{0%,100%{opacity:1;}50%{opacity:0.2;}}\n"
    ".st-step.fail{color:var(--sw-cr);border-bottom-color:var(--sw-cr);}\n"
    ".st-idx{font-family:ui-monospace,monospace;opacity:0.75;}\n"
    ".bar-bg{height:2px;border-radius:0;background:var(--sw-rule);overflow:hidden;}\n"
    ".bar-fg{height:100%;border-radius:0;background:var(--sw-ink);transition:width .25s;}\n"
    ".bar-fg.running{background:linear-gradient(90deg,var(--sw-ink) 0%,var(--sw-cr) 50%,var(--sw-ink) 100%);background-size:200% 100%;animation:sw-bar 1.2s linear infinite;}\n"
    "@keyframes sw-bar{0%{background-position:200% 0;}100%{background-position:-200% 0;}}\n",

    ".vcard{margin-top:18px;border-radius:0;border:1px solid var(--sw-rule);border-top:3px solid var(--sw-rule);background:var(--sw-paper);padding:0;box-shadow:none;}\n"
    ".vcard.bad{border-top-color:var(--sw-cr);}\n"
    ".vcard.ok{border-top-color:var(--sw-em);}\n"
    ".vhead{display:flex;align-items:center;justify-content:space-between;flex-wrap:wrap;gap:12px;padding:14px 18px;}\n"
    ".vbadges{display:flex;align-items:center;gap:12px;flex-wrap:wrap;}\n"
    ".vstamp{display:inline-block;padding:3px 9px;border-radius:0;font-size:10.5px;font-weight:800;letter-spacing:0.14em;text-transform:uppercase;line-height:1.2;}\n"
    ".vstamp.bad{border:1.5px solid var(--sw-cr);color:var(--sw-cr);background:transparent;}\n"
    ".vstamp.ok{border:1.5px solid var(--sw-em);color:var(--sw-em);background:transparent;}\n"
    ".vsub{font-size:10.5px;font-weight:700;letter-spacing:0.14em;text-transform:uppercase;color:var(--sw-ink);}\n"
    ".vmeta{display:flex;align-items:baseline;gap:14px;font-family:ui-monospace,monospace;font-size:12px;font-variant-numeric:tabular-nums;color:var(--muted);}\n"
    ".vmeta-t{color:var(--sw-ink);font-weight:600;white-space:nowrap;}\n"
    ".vgrid{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));border-top:1px solid var(--sw-rule);border-bottom:1px solid var(--sw-rule);}\n"
    ".vgrid.rej{grid-template-columns:minmax(0,2fr) minmax(0,1fr) minmax(0,1fr);}\n"
    ".vcell{padding:12px 18px;border-right:1px solid var(--sw-rule);background:transparent;border-radius:0;}\n"
    ".vcell:last-child{border-right:none;}\n"
    ".vcell-k{font-size:10px;font-weight:700;text-transform:uppercase;letter-spacing:0.14em;color:var(--muted);margin-bottom:5px;}\n"
    ".vcell-v{font-family:ui-monospace,monospace;font-size:13px;font-weight:600;font-variant-numeric:tabular-nums;color:var(--sw-ink);overflow-wrap:anywhere;}\n"
    ".vcell-v.bad{color:var(--sw-cr);}\n"
    ".vcell-v.ok{color:var(--sw-em);}\n"
    ".vlog{background:var(--sw-ledger);color:var(--sw-ink);border:none;border-bottom:1px solid var(--sw-rule);border-radius:0;padding:12px 18px;font-family:ui-monospace,monospace;font-size:11.5px;line-height:1.5;max-height:165px;overflow:auto;white-space:pre-wrap;margin:0;}\n"
    ".vacts{display:flex;align-items:center;gap:10px;flex-wrap:wrap;padding:12px 18px;}\n"
    ".vbtn{display:inline-flex;align-items:center;padding:8px 14px;border-radius:2px;font-size:10.5px;font-weight:700;letter-spacing:0.12em;text-transform:uppercase;text-decoration:none;cursor:pointer;border:1px solid transparent;}\n"
    ".vbtn.ok{background:var(--sw-em);color:#FFFFFF;border-color:var(--sw-em);}\n"
    ".vbtn.bad{background:var(--sw-cr);color:#FFFFFF;border-color:var(--sw-cr);}\n"
    ".vbtn.sec{background:transparent;color:var(--sw-ink);border-color:var(--sw-rule);}\n"
    ".vbtn.ghost{background:transparent;color:var(--muted);border-color:transparent;padding:8px 8px;}\n"
    ".drop-ov{position:absolute;inset:0;z-index:20;display:flex;align-items:center;justify-content:center;text-align:center;background:rgba(200,8,21,0.06);border:2px dashed var(--sw-cr);border-radius:0;pointer-events:none;}\n",

    ".hidden{display:none;}\n</style>\n</head>\n<body>\n",

    "<header>\n  <div class=\"brand\">\n"
    "    <svg width=\"146\" height=\"24\" viewBox=\"0 0 146 24\" aria-label=\"TARSKI\" fill=\"#C80815\">\n"
    "      <path d=\"M0 2 H22 V5.1 H12.6 V22 H9.4 V5.1 H0 Z\"/>\n"
    "      <path d=\"M36 1.5 L47.5 22 H43.8 L36 7.8 L28.2 22 H24.5 Z\"/>\n"
    "      <path d=\"M54 2 H57.2 V22 H54 Z M57.2 2 H66.2 C71.6 2 74.6 4.7 74.6 8.6 C74.6 12.1 72 14.5 67.4 14.9 L75 22 H70.6 L60.2 12.2 H66 C69.4 12.2 71.3 10.8 71.3 8.6 C71.3 6.3 69.4 5.1 66 5.1 H57.2 Z\"/>\n"
    "      <path d=\"M86.8 2 H101.5 V5.1 H87.2 C84.7 5.1 83.4 6.2 83.4 7.8 C83.4 9.5 84.7 10.4 87.2 10.4 H95.6 C100.3 10.4 102.9 12.7 102.9 16.2 C102.9 19.7 100.1 22 95.4 22 H80.5 V18.9 H95 C97.9 18.9 99.6 17.8 99.6 16.1 C99.6 14.4 97.9 13.5 95 13.5 H86.8 C82.5 13.5 80.1 11.2 80.1 7.8 C80.1 4.4 82.6 2 86.8 2 Z\"/>\n"
    "      <path d=\"M110 2 H113.2 V22 H110 Z M128.5 2 L117.2 12 L129 22 H124.2 L113.8 12.7 V11.3 L123.9 2 Z\"/>\n"
    "      <path d=\"M136 2 H139.2 V22 H136 Z\"/>\n"
    "    </svg>\n"
    "    <span class=\"sub\">Verification Studio &middot; v1.0</span>\n  </div>\n"
    "  <div style=\"display:flex;gap:8px;align-items:center\"><button class=\"btn ghost\" type=\"button\" onclick=\"refreshActiveTab()\">Refresh</button><button class=\"btn ghost\" type=\"button\" onclick=\"toggleTheme()\">Toggle Theme</button></div>\n</header>\n"
    "<main>\n  <div class=\"tabs\">\n"
    "    <button id=\"tbtn-audit\" class=\"tab active\" type=\"button\" onclick=\"showTab('audit',this)\">Audit Studio</button>\n"
    "    <button id=\"tbtn-hof\" class=\"tab\" type=\"button\" onclick=\"showTab('hof',this)\">Hall of Fame (25/25)</button>\n"
    "    <button id=\"tbtn-live\" class=\"tab\" type=\"button\" onclick=\"showTab('live',this)\">Live Left-to-Solve</button>\n"
    "    <button id=\"tbtn-verify\" class=\"tab\" type=\"button\" onclick=\"showTab('verify',this)\">Verify Receipt</button>\n"
    "    <button id=\"tbtn-explain\" class=\"tab\" type=\"button\" onclick=\"showTab('explain',this)\">Explain Ladder</button>\n"
    "  </div>\n",
    "  <section id=\"tab-audit\" class=\"tab-panel active card\" style=\"position:relative\">\n"
    "    <div id=\"a-drop-ov\" class=\"drop-ov hidden\"><div><div style=\"font-size:18px;font-weight:700;color:var(--crimson)\">Drop GitHub URL or .lean file to audit</div><div style=\"font-size:12.5px;color:var(--muted);margin-top:4px\">Auto-loads Lean 4 snippets &amp; theorem targets, or GitHub repo/PR URLs</div></div></div>\n"
    "    <h2>Run Multi-Kernel Verification Audit</h2>\n"
    "    <div class=\"mode-bar\">\n"
    "      <button id=\"m-repo\" class=\"mode-btn active\" type=\"button\" onclick=\"setAuditMode('repo')\">GitHub URL / Local Repo</button>\n"
    "      <button id=\"m-snip\" class=\"mode-btn\" type=\"button\" onclick=\"setAuditMode('snippet')\">Paste Lean 4 Snippet</button>\n"
    "    </div>\n"
    "    <form autocomplete=\"off\" onsubmit=\"return false\">\n"
    "      <div id=\"mode-repo\">\n"
    "        <div class=\"grid\">\n"
    "          <div><label>GitHub URL or Local Repo Path</label><input id=\"a-repo\" type=\"text\" autocomplete=\"off\" placeholder=\"https://github.com/org/lean-project.git or /path/to/lean-project\"></div>\n"
    "          <div><label>Target Theorem (Optional for GitHub URLs)</label><input id=\"a-target\" type=\"text\" autocomplete=\"off\" placeholder=\"Namespace.theorem_name\"></div>\n"
    "          <div><label>Lean Module (Optional)</label><input id=\"a-mod\" type=\"text\" autocomplete=\"off\" placeholder=\"Module.Path (optional, auto-inferred)\"></div>\n"
    "          <div><label>Spec Registry JSON (Optional)</label><input id=\"a-spec\" type=\"text\" autocomplete=\"off\" placeholder=\"/path/to/specs.json (optional)\"></div>\n"
    "        </div>\n"
    "        <div class=\"checks\">\n"
    "          <label><input id=\"a-skip\" type=\"checkbox\"> Skip lake build &amp; reuse existing export (--skip-build)</label>\n"
    "          <label><input id=\"a-fast\" type=\"checkbox\" checked> Fast parallel 4-kernel consensus (--fast --jobs 4)</label>\n"
    "        </div>\n"
    "      </div>\n"
    "      <div id=\"mode-snippet\" class=\"hidden\">\n"
    "        <div style=\"margin-bottom:12px\"><label>Target Theorem Name</label><input id=\"s-target\" type=\"text\" autocomplete=\"off\" value=\"Demo.add_zero_right\" placeholder=\"Namespace.theorem_name\"></div>\n"
    "        <label>Lean 4 Code (Built &amp; Verified in Isolated v4.35.0 Scratchpad)</label>\n"
    "        <textarea id=\"s-code\" autocomplete=\"off\" spellcheck=\"false\">namespace Demo\ntheorem add_zero_right (n : Nat) : n + 0 = n := Nat.add_zero n\nend Demo\n</textarea>\n"
    "      </div>\n"
    "      <div class=\"actions\">\n"
    "        <button id=\"a-run\" class=\"btn primary\" type=\"button\" onclick=\"runAudit()\">Run Audit</button>\n"
    "        <button id=\"a-adv\" class=\"btn crimson-outline\" type=\"button\" onclick=\"runAdversarial()\">Run Adversarial Test (Catch Cheat)</button>\n"
    "      </div>\n"
    "    </form>\n"
    "    <div id=\"a-err\" class=\"banner hidden\" style=\"border:1.5px solid var(--crimson);background:rgba(200,8,21,0.06);color:var(--crimson);font-weight:600\"></div>\n",
    "    <div id=\"a-prog\" class=\"prog-wrap hidden\">\n"
    "      <div id=\"a-steps\" class=\"steps\"></div>\n"
    "      <div class=\"prog-head\"><span id=\"a-stage\">Stage 0/5: Starting...</span><span id=\"a-timer\" class=\"mono\">0.0s</span></div>\n"
    "      <div class=\"bar-bg\"><div id=\"a-bar\" class=\"bar-fg\"></div></div>\n"
    "      <div id=\"a-detail\" class=\"mono\" style=\"margin-top:6px;color:var(--muted)\"></div>\n"
    "    </div>\n"
    "    <div id=\"a-banner\" class=\"vcard hidden\"></div>\n"
    "    <details id=\"a-raw-wrap\" class=\"hidden\"><summary>View Raw Audit JSON</summary><pre id=\"a-out\"></pre></details>\n"
    "  </section>\n",

    "  <section id=\"tab-hof\" class=\"tab-panel card\">\n"
    "    <h2>Hall of Fame &mdash; 25 Landmark Theorems</h2>\n"
    "    <div id=\"hof-stats\" class=\"stats\"></div>\n"
    "    <div style=\"overflow-x:auto\"><table><colgroup><col style=\"width:3%\"><col style=\"width:21%\"><col style=\"width:23%\"><col style=\"width:9%\"><col style=\"width:8%\"><col style=\"width:7%\"><col style=\"width:7%\"><col style=\"width:9%\"><col style=\"width:13%\"></colgroup><thead><tr><th>#</th><th>Theorem</th><th>Lean Identifier</th><th>Verdict</th><th>Kernels</th><th>Cone</th><th>Wall</th><th>Ed25519</th><th>Actions</th></tr></thead><tbody id=\"hof-body\"><tr><td colspan=\"9\" style=\"color:var(--muted)\">Loading...</td></tr></tbody></table></div>\n"
    "  </section>\n"
    "  <section id=\"tab-live\" class=\"tab-panel card\">\n"
    "    <div class=\"toolbar\"><h2 style=\"margin:0\">Live Left-to-Solve Integrity Tracker</h2><button id=\"live-sync-btn\" class=\"btn ghost sm\" type=\"button\" onclick=\"syncLive()\">Sync Live Count</button></div>\n"
    "    <div id=\"live-stats\" class=\"stats\"></div>\n"
    "    <div class=\"toolbar\">\n"
    "      <div class=\"fpills\">\n"
    "        <button class=\"fpill active\" type=\"button\" onclick=\"setLiveFilter('ALL',this)\">All</button>\n"
    "        <button class=\"fpill\" type=\"button\" onclick=\"setLiveFilter('VERIFIED',this)\">Verified</button>\n"
    "        <button class=\"fpill\" type=\"button\" onclick=\"setLiveFilter('REJECTED',this)\">Rejected</button>\n"
    "        <button class=\"fpill\" type=\"button\" onclick=\"setLiveFilter('QUEUED',this)\">Queued</button>\n"
    "      </div>\n"
    "      <input id=\"live-q\" type=\"text\" autocomplete=\"off\" placeholder=\"Filter theorems or authors...\" style=\"max-width:280px\" oninput=\"livePage=1;renderLiveTable()\">\n"
    "    </div>\n"
    "    <div style=\"overflow-x:auto\"><table><colgroup><col style=\"width:33%\"><col style=\"width:10%\"><col style=\"width:8%\"><col style=\"width:7%\"><col style=\"width:7%\"><col style=\"width:9%\"><col style=\"width:7%\"><col style=\"width:19%\"></colgroup><thead><tr><th>Problem &amp; Author</th><th>Verdict</th><th>Kernels</th><th>Cone</th><th>Wall</th><th>Ed25519</th><th>Source</th><th>Actions</th></tr></thead><tbody id=\"live-body\"><tr><td colspan=\"8\" style=\"color:var(--muted)\">Loading...</td></tr></tbody></table></div>\n"
    "    <div id=\"live-pager\" class=\"pager\"></div>\n"
    "  </section>\n"
    "  <section id=\"tab-verify\" class=\"tab-panel card\">\n"
    "    <h2>Verify Ed25519 Signed Receipt</h2>\n"
    "    <div id=\"v-drop\" class=\"dropzone\" onclick=\"document.getElementById('v-file').click()\">\n"
    "      <strong>Drop <code>tarski.receipt.json</code> here</strong> or click to browse\n"
    "      <input id=\"v-file\" type=\"file\" accept=\".json,application/json\" class=\"hidden\" onchange=\"handleFileSelect(this.files)\">\n"
    "    </div>\n"
    "    <form autocomplete=\"off\" onsubmit=\"return false\">\n"
    "      <label>Or Verify Local Receipt File Path</label>\n"
    "      <input id=\"v-path\" type=\"text\" autocomplete=\"off\" placeholder=\"/path/to/tarski.receipt.json\" style=\"margin-bottom:14px\">\n"
    "      <button class=\"btn primary\" type=\"button\" onclick=\"runVerifyPath()\">Verify Path</button>\n"
    "    </form>\n"
    "    <div id=\"v-status\" style=\"margin:14px 0\"></div>\n"
    "    <details id=\"v-raw-wrap\" class=\"hidden\"><summary>View Raw Verification JSON</summary><pre id=\"v-out\"></pre></details>\n"
    "  </section>\n"
,
    "  <section id=\"tab-explain\" class=\"tab-panel card\">\n"
    "    <div class=\"toolbar\"><h2 style=\"margin:0\">Human-Readable Proof Explainer</h2><span class=\"pill wait\">Intuition Layer &middot; Isolated from 4-Kernel Cryptographic Verdict</span></div>\n"
    "    <p style=\"font-size:13.5px;color:var(--muted);margin-bottom:16px\">Tarski's C17 core strips low-level Lean boilerplate into a tiered Proof Ladder (T0 Axioms &rarr; T1 Library &rarr; T2 Key Lemmas &rarr; T3 Main Theorem), then translates the load-bearing steps into plain-English mathematical intuition.</p>\n"
    "    <div class=\"mode-bar\">\n"
    "      <button id=\"em-proof\" class=\"mode-btn active\" type=\"button\" onclick=\"setExpMode('proof')\">Select Verified Proof</button>\n"
    "      <button id=\"em-paste\" class=\"mode-btn\" type=\"button\" onclick=\"setExpMode('paste')\">Paste Any Proof / Lean Snippet</button>\n"
    "    </div>\n"
    "    <form autocomplete=\"off\" onsubmit=\"return false\">\n"
    "      <div id=\"exp-mode-proof\" style=\"margin-bottom:14px\">\n"
    "        <label>Select Verified Proof</label>\n"
    "        <select id=\"e-proof\" style=\"width:100%;padding:9px 12px;border:1px solid var(--border);border-radius:6px;background:var(--bg);color:var(--ink);font-size:13px\"></select>\n"
    "        <details style=\"margin-top:10px\">\n"
    "          <summary>Advanced: Custom Ladder Path</summary>\n"
    "          <div class=\"grid\" style=\"margin-top:8px\">\n"
    "            <div><label>Custom Ladder JSON Path</label><input id=\"e-ladder\" type=\"text\" autocomplete=\"off\" placeholder=\"Leave blank to use selected proof\"></div>\n"
    "            <div><label>Optional Save Path</label><input id=\"e-out\" type=\"text\" autocomplete=\"off\" placeholder=\"Optional output JSON path\"></div>\n"
    "          </div>\n"
    "        </details>\n"
    "      </div>\n",

    "      <div id=\"exp-mode-paste\" class=\"hidden\" style=\"margin-bottom:14px\">\n"
    "        <div style=\"margin-bottom:10px\"><label>Proof Title (Optional)</label><input id=\"e-title\" type=\"text\" autocomplete=\"off\" placeholder=\"e.g. Infinitude of Primes or My Custom Lemma\"></div>\n"
    "        <label>Paste Any Lean 4 Proof, Theorem, or Mathematical Statement</label>\n"
    "        <textarea id=\"e-raw\" autocomplete=\"off\" spellcheck=\"false\" placeholder=\"theorem my_lemma (n : Nat) : n + 0 = n := by simp\"></textarea>\n"
    "      </div>\n"
    "      <div style=\"margin-bottom:14px\">\n"
    "        <label>Explanation Model</label>\n"
    "        <div id=\"e-models\" class=\"fpills\"></div>\n"
    "      </div>\n"
    "      <div id=\"e-key-wrap\" class=\"hidden\" style=\"margin-bottom:14px\">\n"
    "        <label id=\"e-key-lbl\">Enter API Key (kept in browser memory only, never saved to disk)</label>\n"
    "        <input id=\"e-apikey\" type=\"password\" autocomplete=\"off\" placeholder=\"Paste your API key (sk-... / AIza...)\" style=\"width:100%;max-width:520px;box-sizing:border-box;padding:10px 14px;border:1px solid var(--border);border-radius:6px;background:var(--bg);color:var(--ink);font-family:ui-monospace,monospace;font-size:13px\">\n"
    "      </div>\n"
    "      <button id=\"e-run\" class=\"btn primary\" type=\"button\" onclick=\"runExplain()\">Generate Plain-English Explanation</button>\n"
    "    </form>\n"
    "    <div id=\"e-err\" class=\"banner hidden\" style=\"border-color:var(--crimson);color:var(--crimson)\"></div>\n"
    "    <div id=\"e-cards\" style=\"margin-top:18px\"></div>\n"
    "    <details id=\"e-raw-wrap\" class=\"hidden\"><summary>View Raw Explanation JSON</summary><pre id=\"e-res\"></pre></details>\n"
    "  </section>\n"
    "</main>\n",

    "<script>\n"
    "let auditMode='repo',pollTimer=null,runTimer=null,runStartMs=0,pollFails=0,liveItems=[],liveFilter='ALL';function cleanUrl(v){const s=String(v||'').trim();const m=s.match(/\\((https?:\\/\\/[^)\\s]+)\\)/)||s.match(/(https?:\\/\\/[^\\s\\]\"'<>]+)/);return m?m[1].replace(/[.,;]+$/,''):s;}\n"
    "function esc(s){return String(s==null?'':s).replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;');}\n"
    "let activeTab='audit';(function(){try{const th=localStorage.getItem('tarski-theme');if(th)document.documentElement.setAttribute('data-theme',th);}catch(e){}})();function toggleTheme(){const h=document.documentElement;const nx=h.getAttribute('data-theme')==='dark'?'light':'dark';h.setAttribute('data-theme',nx);try{localStorage.setItem('tarski-theme',nx);}catch(e){}}function refreshActiveTab(){if(activeTab==='hof')loadHof();else if(activeTab==='live')loadLive();else if(activeTab==='explain'){expInited=false;initExplainTab();}else{location.reload();}}\n"
    "function showTab(id,el){activeTab=id;try{if(location.hash!=='#'+id)history.replaceState(null,'','#'+id);}catch(e){}document.querySelectorAll('.tab-panel').forEach(p=>p.classList.remove('active'));const t=document.getElementById('tab-'+id);if(t)t.classList.add('active');document.querySelectorAll('.tab').forEach(b=>b.classList.remove('active'));if(el)el.classList.add('active');else{document.querySelectorAll('.tab').forEach(b=>{if((b.getAttribute('onclick')||'').includes(id))b.classList.add('active');});}if(id==='hof')loadHof();if(id==='live')loadLive();if(id==='explain')initExplainTab();}window.addEventListener('DOMContentLoaded',()=>{const h=(location.hash||'').replace('#','');if(h&&document.getElementById('tab-'+h))showTab(h,null);});\n",
    "function setAuditMode(m){auditMode=m;document.getElementById('m-repo').classList.toggle('active',m==='repo');document.getElementById('m-snip').classList.toggle('active',m==='snippet');document.getElementById('mode-repo').classList.toggle('hidden',m!=='repo');document.getElementById('mode-snippet').classList.toggle('hidden',m!=='snippet');}\n"
    "async function postJson(url,obj){const r=await fetch(url,{method:'POST',cache:'no-store',headers:{'Content-Type':'application/json'},body:JSON.stringify(obj)});return r.json();}\n"
    "function showAuditErr(msg){if(runTimer){clearInterval(runTimer);runTimer=null;}const e=document.getElementById('a-err');e.textContent=msg;e.classList.remove('hidden');document.getElementById('a-prog').classList.add('hidden');}\n"
    "function clearAuditErr(){document.getElementById('a-err').classList.add('hidden');['a-repo','a-target','s-target','s-code'].forEach(id=>{const el=document.getElementById(id);if(el)el.style.borderColor='';});}\n"
    "function startPolling(){renderStepper(1,'running','');const p=document.getElementById('a-prog'),ban=document.getElementById('a-banner'),rw=document.getElementById('a-raw-wrap'),bar=document.getElementById('a-bar');p.classList.remove('hidden');ban.classList.add('hidden');rw.classList.add('hidden');if(bar)bar.classList.add('running');pollFails=0;runStartMs=Date.now();if(runTimer)clearInterval(runTimer);runTimer=setInterval(()=>{const t=document.getElementById('a-timer');if(t)t.textContent=((Date.now()-runStartMs)/1000).toFixed(1)+'s';},100);if(pollTimer)clearInterval(pollTimer);pollTimer=setInterval(pollStatus,450);}\n"
    "async function runAudit(){clearAuditErr();let resp;if(auditMode==='snippet'){const tgt=document.getElementById('s-target'),cd=document.getElementById('s-code');if(!cd.value.trim()){cd.style.borderColor='#C80815';showAuditErr('Paste Lean 4 code before running an audit.');return;}resp=await postJson('/api/audit-snippet',{target:tgt.value.trim(),code:cd.value});}else{const rp=document.getElementById('a-repo'),tg=document.getElementById('a-target');const rv=cleanUrl(rp.value),tv=tg.value.trim();if(rv!==rp.value)rp.value=rv;const isPr=/^https:\\/\\/github\\.com\\//.test(rv)||rv.endsWith('.lean');if(!rv||(!tv&&!isPr)){if(!rv)rp.style.borderColor='#C80815';if(!tv&&!isPr)tg.style.borderColor='#C80815';showAuditErr('Enter a GitHub URL / local repo path and a target theorem before running an audit.');return;}resp=await postJson('/api/audit',{repo_path:rv,target:tv,module:document.getElementById('a-mod').value.trim(),spec_path:document.getElementById('a-spec').value.trim(),skip_build:document.getElementById('a-skip').checked,fast:document.getElementById('a-fast').checked});}if(!resp||resp.error){showAuditErr((resp&&resp.error)||'Failed to start audit.');return;}startPolling();}\n"
    "async function runAdversarial(){clearAuditErr();const resp=await postJson('/api/adversarial',{});if(!resp||resp.error){showAuditErr((resp&&resp.error)||'Failed to start adversarial test.');return;}startPolling();}\n",

    "const STAGES=[['01','LOAD'],['02','BUILD'],['03','EXPORT & SLICE'],['04','4-KERNEL AUDIT'],['05','SIGN RECEIPT']];\n"
    "function renderStepper(stage,state,verdict){const box=document.getElementById('a-steps');if(!box)return;const st=Number(stage||0);const failed=(state==='error')||(state==='done'&&verdict&&verdict!=='VERIFIED');box.innerHTML=STAGES.map((pair,i)=>{const n=i+1;let cls='';if(state==='done'&&verdict==='VERIFIED'){cls='done';}else if(failed){if(n<st)cls='done';else if(n===st)cls='fail';}else{if(n<st)cls='done';else if(n===st)cls='active';}return '<div class=\"st-step '+cls+'\"><span class=\"st-idx\">'+pair[0]+'</span><span>'+pair[1]+'</span>'+(cls==='active'?'<span class=\"st-live\"></span>':'')+'</div>';}).join('');}\n"
    "function rejectTitle(v){if(v==='REJECTED_AXIOM')return 'FORBIDDEN AXIOM INTERCEPTED';if(v==='REJECTED_SORRY')return 'UNPROVEN SORRY INTERCEPTED';if(v==='REJECTED_KERNEL')return 'KERNEL CONSENSUS FAILED';if(v==='REJECTED_TARGET')return 'TARGET THEOREM NOT FOUND';if(v==='REJECTED_SPEC')return 'SPEC HASH MISMATCH';return 'BUILD FAILED';}\n"
    "function stageLabel(n){const m={1:'Stage 1/5 · Source Load',2:'Stage 2/5 · Lean 4 Build',3:'Stage 3/5 · AST Export & Slice',4:'Stage 4/5 · Axiom Gate',5:'Stage 5/5 · Ed25519 Attestation'};return m[n]||('Stage '+n+'/5');}\n"
    "function toggleRawJson(){const rw=document.getElementById('a-raw-wrap');if(!rw)return;rw.classList.remove('hidden');rw.open=!rw.open;if(rw.open)rw.scrollIntoView({behavior:'smooth',block:'nearest'});}\n",

    "function renderVerdictCard(s,sec,certUrl,recUrl){const ok=(s.verdict==='VERIFIED'),ban=document.getElementById('a-banner'),st=Number(s.stage||0),hasCert=!!s.has_html,hasRec=!!s.has_receipt;const tgt=s.target||'Audited Theorem',logTxt=s.log||s.detail||s.label||'No diagnostic output recorded.';const rawBtn=hasRec?'<button type=\"button\" class=\"vbtn ghost\" onclick=\"toggleRawJson()\">Raw Audit JSON</button>':'';if(ok){const kp=(s.kernels_passed&&s.kernels_passed<=4)?s.kernels_passed:4;const cone=Number(s.cone_decls||0)>0?(Number(s.cone_decls).toLocaleString()+' decls'):'&mdash;';const sigHtml=s.ed25519_sig?fmtSig(s.ed25519_sig):'&mdash;';ban.className='vcard ok';ban.innerHTML='<div class=\"vhead\"><div class=\"vbadges\"><span class=\"vstamp ok\">VERIFIED</span><span class=\"vsub\">'+kp+'/4 KERNEL CONSENSUS</span></div><div class=\"vmeta\"><span>'+esc(tgt)+'</span><span class=\"vmeta-t\">'+sec+'</span></div></div><div class=\"vgrid\"><div class=\"vcell\"><div class=\"vcell-k\">Kernels</div><div class=\"vcell-v ok\">'+kp+'/4 Consensus</div></div><div class=\"vcell\"><div class=\"vcell-k\">Cone Sliced</div><div class=\"vcell-v\">'+cone+'</div></div><div class=\"vcell\"><div class=\"vcell-k\">Ed25519 Receipt</div><div class=\"vcell-v\">'+sigHtml+'</div></div></div><div class=\"vlog\">'+esc(logTxt)+'</div><div class=\"vacts\">'+(hasCert?'<a class=\"vbtn ok\" href=\"'+certUrl+'\" target=\"_blank\">Open Verified Certificate</a>':'')+(hasRec?'<a class=\"vbtn sec\" href=\"'+recUrl+'\" download=\"tarski.receipt.json\">Download Receipt .JSON</a>':'')+rawBtn+'</div>';if(hasCert)window.open(certUrl,'_blank');}else{const viol=s.violation||s.detail||s.label||'Verification rejected';const kc=(st>=4)?(((s.verdict==='REJECTED_KERNEL'&&s.kernels_passed)?Math.min(3,s.kernels_passed):0)+'/4 Rejected'):'Blocked at Build';ban.className='vcard bad';ban.innerHTML='<div class=\"vhead\"><div class=\"vbadges\"><span class=\"vstamp bad\">REJECTED</span><span class=\"vsub\">'+esc(rejectTitle(s.verdict))+'</span></div><div class=\"vmeta\"><span>'+esc(tgt)+'</span><span class=\"vmeta-t\">'+sec+'</span></div></div><div class=\"vgrid rej\"><div class=\"vcell\"><div class=\"vcell-k\">Violation</div><div class=\"vcell-v bad\">'+esc(viol)+'</div></div><div class=\"vcell\"><div class=\"vcell-k\">Intercepted At</div><div class=\"vcell-v\">'+esc(stageLabel(st))+'</div></div><div class=\"vcell\"><div class=\"vcell-k\">Kernel Consensus</div><div class=\"vcell-v bad\">'+esc(kc)+'</div></div></div><div class=\"vlog\">'+esc(logTxt)+'</div><div class=\"vacts\">'+(hasCert?'<a class=\"vbtn bad\" href=\"'+certUrl+'\" target=\"_blank\">Open Rejected Certificate</a>':'')+(hasRec?'<a class=\"vbtn sec\" href=\"'+recUrl+'\" download=\"tarski.receipt.json\">Download Receipt .JSON</a>':'')+rawBtn+'</div>';}ban.classList.remove('hidden');}\n",

    "async function pollStatus(){try{const r=await fetch('/api/status?t='+Date.now(),{cache:'no-store'});if(!r.ok){clearInterval(pollTimer);pollTimer=null;showAuditErr('Status check failed (HTTP '+r.status+').');return;}const s=await r.json();if(s.error){clearInterval(pollTimer);pollTimer=null;showAuditErr(s.error);return;}const st=Number(s.stage||0),tot=Number(s.total_stages||5),pct=Math.min(100,Math.round((st/tot)*100));renderStepper(st,s.state,s.verdict);document.getElementById('a-stage').textContent='Stage '+st+'/'+tot+': '+(s.label||'Running');const sec=((s.elapsed_ms||0)/1000).toFixed(1)+'s';document.getElementById('a-bar').style.width=(s.state==='done'&&s.verdict==='VERIFIED'?100:Math.max(8,pct))+'%';document.getElementById('a-detail').textContent=s.detail||'';if(s.state==='done'||s.state==='error'){clearInterval(pollTimer);pollTimer=null;if(runTimer){clearInterval(runTimer);runTimer=null;}document.getElementById('a-timer').textContent=sec;document.getElementById('a-bar').classList.remove('running');const certUrl='/api/last-report?t='+Date.now(),recUrl='/api/last-receipt?t='+Date.now();renderVerdictCard(s,sec,certUrl,recUrl);if(s.has_receipt){const rr=await fetch(recUrl,{cache:'no-store'});const rt=await rr.text();document.getElementById('a-out').textContent=rt.length>120000?(rt.slice(0,120000)+' ... [truncated preview — use Download Receipt .JSON for full '+(rt.length/1048576).toFixed(1)+' MB file]'):rt;}}pollFails=0;}catch(e){pollFails++;if(pollFails>=5){clearInterval(pollTimer);pollTimer=null;if(runTimer){clearInterval(runTimer);runTimer=null;}showAuditErr('Lost connection to TARSKI Studio server on port 8080.');}}}\n",

    "(function(){const card=document.getElementById('tab-audit'),ov=document.getElementById('a-drop-ov');if(!card||!ov)return;let dc=0;card.addEventListener('dragenter',e=>{e.preventDefault();dc++;ov.classList.remove('hidden');});card.addEventListener('dragover',e=>{e.preventDefault();ov.classList.remove('hidden');});card.addEventListener('dragleave',e=>{e.preventDefault();dc=Math.max(0,dc-1);if(dc===0)ov.classList.add('hidden');});card.addEventListener('drop',e=>{e.preventDefault();dc=0;ov.classList.add('hidden');clearAuditErr();const fs=e.dataTransfer&&e.dataTransfer.files;if(fs&&fs.length){const f=fs[0];const fr=new FileReader();fr.onload=()=>{const txt=String(fr.result||'');setAuditMode('snippet');document.getElementById('s-code').value=txt;const nsM=txt.match(/^\\s*namespace\\s+([A-Za-z0-9_.]+)/m);const thM=txt.match(/^\\s*(?:theorem|lemma)\\s+([A-Za-z0-9_.']+)/m);let tgt=thM?thM[1]:'';if(tgt&&nsM&&!tgt.includes('.'))tgt=nsM[1]+'.'+tgt;if(tgt)document.getElementById('s-target').value=tgt;};fr.readAsText(f);return;}const raw=(e.dataTransfer.getData('text/uri-list')||e.dataTransfer.getData('text/plain')||'').trim();if(raw){setAuditMode('repo');document.getElementById('a-repo').value=cleanUrl(raw);}});})();\n",

    "async function verifyPayload(body){const d=await postJson('/api/verify',body);const ok=!!d.valid;document.getElementById('v-status').innerHTML='<span class=\"pill '+(ok?'ok':'bad')+'\">'+(ok?'VALID SIGNATURE':'INVALID')+'</span> '+esc(d.reason||d.error||'');document.getElementById('v-out').textContent=JSON.stringify(d,null,2);document.getElementById('v-raw-wrap').classList.remove('hidden');}\n"
    "function handleFileSelect(files){if(!files||!files.length)return;const fr=new FileReader();fr.onload=()=>verifyPayload({receipt_json:String(fr.result||'')});fr.readAsText(files[0]);}\n"
    "async function runVerifyPath(){await verifyPayload({receipt_path:document.getElementById('v-path').value});}\n"
    "const dz=document.getElementById('v-drop');dz.addEventListener('dragover',e=>{e.preventDefault();dz.classList.add('over');});dz.addEventListener('dragleave',()=>dz.classList.remove('over'));dz.addEventListener('drop',e=>{e.preventDefault();dz.classList.remove('over');handleFileSelect(e.dataTransfer.files);});\n"
    "let expMode='proof',expModel='offline-skeleton',expProvider='skeleton',expConfigured=true,expInited=false;\n"
    "function setExpMode(m){expMode=m;document.getElementById('em-proof').classList.toggle('active',m==='proof');document.getElementById('em-paste').classList.toggle('active',m==='paste');document.getElementById('exp-mode-proof').classList.toggle('hidden',m!=='proof');document.getElementById('exp-mode-paste').classList.toggle('hidden',m!=='paste');}\n"
    "function pickExpModel(m,p,cfg,lbl,el){expModel=m;expProvider=p;expConfigured=!!cfg;document.querySelectorAll('#e-models .fpill').forEach(b=>b.classList.remove('active'));if(el)el.classList.add('active');const kw=document.getElementById('e-key-wrap'),kl=document.getElementById('e-key-lbl');const needKey=(p!=='skeleton'&&!expConfigured);kw.classList.toggle('hidden',!needKey);if(needKey){const pn=p==='gemini'?'Gemini':(p==='openai'?'OpenAI':'Anthropic');kl.textContent='Enter '+pn+' API Key (kept in browser memory only, never saved to disk)';document.getElementById('e-apikey').placeholder='Paste your '+pn+' API key (sk-... / AIza...)';}}\n"
    "async function initExplainTab(){if(expInited)return;expInited=true;const sel=document.getElementById('e-proof');sel.innerHTML='<option value=\"auto\">Latest Audited Proof (tarski.ladder.json)</option>';try{const hr=await fetch('/api/hall-of-fame?t='+Date.now(),{cache:'no-store'});const hd=await hr.json();(hd.items||[]).forEach(x=>{const opt=document.createElement('option');opt.value='benchmarks/artifacts/hof/'+x.slug+'/tarski.ladder.json';opt.textContent='Hall of Fame #'+x.rank+': '+x.title+' ('+x.target+')';sel.appendChild(opt);});}catch(e){}try{const mr=await fetch('/api/explain/models?t='+Date.now(),{cache:'no-store'});const md=await mr.json();const box=document.getElementById('e-models');const av=md.available||[];box.innerHTML=av.map((m,i)=>{const act=(m.id===md.default)||(i===0&&!md.default);if(act){expModel=m.id;expProvider=m.provider;expConfigured=!!m.configured;}const dot=m.configured?'<span style=\"color:var(--emerald);margin-right:5px\">&#9679;</span>':'';return '<button type=\"button\" class=\"fpill '+(act?'active':'')+'\" onclick=\"pickExpModel(\\''+esc(m.id)+'\\',\\''+esc(m.provider)+'\\','+(m.configured?'true':'false')+',\\''+esc(m.label)+'\\',this)\">'+dot+esc(m.label)+'</button>';}).join('');}catch(e){}}\n",

    "function renderTierGroup(title,desc,rows,hi){if(!rows.length)return '';return '<div style=\"margin-bottom:18px\"><div style=\"display:flex;align-items:baseline;justify-content:space-between;margin-bottom:8px\"><h3 style=\"font-family:Georgia,serif;font-size:16px;color:'+(hi?'var(--crimson)':'var(--ink)')+'\">'+esc(title)+'</h3><span style=\"font-size:12px;color:var(--muted)\">'+esc(desc)+'</span></div>'+rows.map(e=>'<div style=\"border:1px solid '+(hi?'var(--crimson)':'var(--border)')+';border-radius:8px;padding:14px 16px;margin-bottom:10px;background:var(--bg)\"><div class=\"mono\" style=\"font-weight:700;font-size:12.5px;margin-bottom:6px\">'+esc(e.name||e.declaration||'Step')+'</div><p style=\"font-size:13.5px;margin-bottom:4px\">'+esc(e.level_1_first_principles||e.intuition||e.summary||'')+'</p>'+(e.level_2_conceptual?'<p style=\"font-size:12.5px;color:var(--muted)\">'+esc(e.level_2_conceptual)+'</p>':'')+'</div>').join('')+'</div>';}\n",

    "async function runExplain(){const btn=document.getElementById('e-run'),err=document.getElementById('e-err'),cards=document.getElementById('e-cards');err.classList.add('hidden');const apiKey=(document.getElementById('e-apikey').value||'').trim();if(expProvider!=='skeleton'&&!expConfigured&&!apiKey){err.textContent='Please enter an API key for '+expModel+' (or switch to Deterministic Offline Mode).';err.classList.remove('hidden');return;}cards.innerHTML='<p style=\"color:var(--muted);font-size:13px\">Generating plain-English explanation via '+esc(expModel)+'...</p>';btn.disabled=true;try{const payload={provider:expProvider,model:expModel,api_key:apiKey,skeleton:(expProvider==='skeleton'||expModel==='offline-skeleton')};if(expMode==='paste'){payload.raw_text=document.getElementById('e-raw').value;payload.title=document.getElementById('e-title').value.trim();}else{const cust=document.getElementById('e-ladder').value.trim();payload.ladder_path=cust||document.getElementById('e-proof').value;payload.out_path=document.getElementById('e-out').value.trim();}const d=await postJson('/api/explain',payload);if(d.error){err.textContent=d.error;err.classList.remove('hidden');cards.innerHTML='';return;}let html='';if(d.executive_overview){html+='<div style=\"border:1px solid var(--border);border-left:4px solid var(--crimson);border-radius:8px;padding:16px;margin-bottom:18px;background:var(--bg)\"><div style=\"font-size:11px;text-transform:uppercase;letter-spacing:0.05em;color:var(--muted);margin-bottom:6px\">Executive Proof Overview</div><p style=\"font-size:13.5px;white-space:pre-line\">'+esc(d.executive_overview)+'</p></div>';}const ents=d.explanations||d.entries||[];const t3=[],t2=[],t1=[],t0=[];ents.forEach(e=>{const tr=(String(e.tier||'')+' '+String(e.level_1_first_principles||'')).toUpperCase();if(tr.includes('T3')||tr.includes('SUMMIT')||String(e.tier||'')==='3')t3.push(e);else if(tr.includes('T2')||tr.includes('STEPPING')||String(e.tier||'')==='2')t2.push(e);else if(tr.includes('T1')||tr.includes('BUILDING')||String(e.tier||'')==='1')t1.push(e);else t0.push(e);});html+=renderTierGroup('T3 — Main Theorem','Target conclusion',t3,true)+renderTierGroup('T2 — Load-Bearing Lemmas','Key intermediate steps',t2,false)+renderTierGroup('T1 — Supporting Mathlib Results','Library building blocks',t1,false)+renderTierGroup('T0 — Foundational Axioms','Ground-floor definitions & axioms',t0,false);cards.innerHTML=html||'<p style=\"color:var(--muted)\">No ladder entries returned.</p>';document.getElementById('e-res').textContent=JSON.stringify(d,null,2);document.getElementById('e-raw-wrap').classList.remove('hidden');}catch(ex){err.textContent='Request failed: '+ex;err.classList.remove('hidden');cards.innerHTML='';}finally{btn.disabled=false;}}\n",
    "function fmtTime(ms){const n=Number(ms||0);return n<=0?'-':(n<1000?(n+'ms'):((n/1000).toFixed(1)+'s'));}\n"
    "function fmtCone(n){const v=Number(n||0);return v<=0?'-':(v>=1000?((v/1000).toFixed(1)+'k'):String(v));}\n"
    "function copySig(el,s){if(navigator.clipboard)navigator.clipboard.writeText(s);const o=el.textContent;el.textContent='Copied';setTimeout(()=>el.textContent=o,900);}\n"
    "function fmtSig(s){if(!s)return '-';const str=String(s);const p=str.slice(0,8)+'\\u2026';return '<span class=\"sig-cp\" title=\"Click to copy: '+esc(str)+'\" onclick=\"copySig(this,\\''+esc(str)+'\\')\">'+esc(p)+'</span>';}\n",

    "async function loadHof(){const tb=document.getElementById('hof-body'),st=document.getElementById('hof-stats');try{const r=await fetch('/api/hall-of-fame?t='+Date.now(),{cache:'no-store'});if(!r.ok)throw new Error('HTTP '+r.status);const d=await r.json();const its=Array.isArray(d.items)?d.items:[];st.innerHTML='<div class=\"stat\"><div class=\"stat-v ok\">'+(d.verified||0)+'/'+(d.total||its.length)+'</div><div class=\"stat-k\">Verified Clean</div></div><div class=\"stat\"><div class=\"stat-v\">4/4</div><div class=\"stat-k\">Kernel Consensus</div></div><div class=\"stat\"><div class=\"stat-v\">Ed25519</div><div class=\"stat-k\">Signed Receipts</div></div>';if(!its.length){tb.innerHTML='<tr><td colspan=\"9\">Run ./benchmarks/run_hall_of_fame.sh first.</td></tr>';return;}tb.innerHTML=its.map((x,idx)=>{const ok=String(x.verdict||'')==='VERIFIED';const ttl=x.title||x.target||'Unknown';const auth=x.author||'';const tgt=x.target||'';const sig=x.ed25519_sig_prefix||x.ed25519||'';return '<tr><td class=\"nw\">'+esc(x.rank||idx+1)+'</td><td><strong class=\"ellip\" title=\"'+esc(ttl)+'\">'+esc(ttl)+'</strong><span class=\"ellip\" style=\"font-size:11px;color:var(--muted)\" title=\"'+esc(auth)+'\">'+esc(auth)+'</span></td><td><span class=\"mono ellip\" title=\"'+esc(tgt)+'\">'+esc(tgt)+'</span></td><td class=\"nw\"><span class=\"pill '+(ok?'ok':'bad')+'\">'+esc(x.verdict||'UNKNOWN')+'</span></td><td class=\"mono nw\">'+esc(x.kernels_passed||0)+'/'+esc(x.kernels_total||0)+'</td><td class=\"mono nw\">'+fmtCone(x.cone_decls)+'</td><td class=\"mono nw\">'+fmtTime(x.wall_ms)+'</td><td class=\"mono nw\">'+fmtSig(sig)+'</td><td class=\"nw\">'+(x.report_url?'<a class=\"btn sm emerald\" href=\"'+esc(x.report_url)+'\" target=\"_blank\">Certificate</a> ':'')+(x.receipt_url?'<a class=\"btn sm ghost\" href=\"'+esc(x.receipt_url)+'\" download>JSON</a>':'')+'</td></tr>';}).join('');}catch(err){console.error(err);tb.innerHTML='<tr><td colspan=\"9\" style=\"color:var(--crimson)\">Hall of Fame load error: '+esc(err.message||String(err))+'</td></tr>';}}\n",

    "let livePage=1;const LIVE_PER_PAGE=50;\n"
    "function setLiveFilter(f,el){liveFilter=f;livePage=1;document.querySelectorAll('.fpill').forEach(b=>b.classList.remove('active'));if(el)el.classList.add('active');renderLiveTable();}\n"
    "function goLivePage(p){livePage=p;renderLiveTable();}\n"
    "function auditQueued(src,tgt){setAuditMode('repo');document.getElementById('a-repo').value=src||'';document.getElementById('a-target').value=tgt||'';showTab('audit',document.getElementById('tbtn-audit'));}\n"
    "function renderLiveTable(){const tb=document.getElementById('live-body'),pg=document.getElementById('live-pager');const q=(document.getElementById('live-q').value||'').toLowerCase();const rows=liveItems.filter(x=>{if(!x)return false;const v=String(x.verdict||'');if(liveFilter==='VERIFIED'&&v!=='VERIFIED')return false;if(liveFilter==='REJECTED'&&!v.startsWith('REJECTED'))return false;if(liveFilter==='QUEUED'&&v!=='QUEUED')return false;if(q&&!(String(x.title||'')+' '+String(x.author||'')+' '+String(x.target||'')).toLowerCase().includes(q))return false;return true;});const total=rows.length,pages=Math.max(1,Math.ceil(total/LIVE_PER_PAGE));if(livePage>pages)livePage=pages;if(livePage<1)livePage=1;const s0=(livePage-1)*LIVE_PER_PAGE,slice=rows.slice(s0,s0+LIVE_PER_PAGE);if(!slice.length){tb.innerHTML='<tr><td colspan=\"8\" style=\"color:var(--muted)\">No matching proofs.</td></tr>';pg.innerHTML='';return;}tb.innerHTML=slice.map(x=>{const v=String(x.verdict||'QUEUED');const cls=v==='VERIFIED'?'ok':(v==='QUEUED'?'wait':'bad');const ttl=x.title||x.target||'Unknown';const sub=x.author||x.module||'';const tgt=x.target||'';const sig=x.ed25519_sig_prefix||x.ed25519||'';const acts=v==='QUEUED'?'<button class=\"btn sm primary\" type=\"button\" onclick=\"auditQueued(\\''+esc(x.source_url||'')+'\\',\\''+esc(tgt)+'\\')\">Audit Now</button>':((x.report_url?'<a class=\"btn sm emerald\" href=\"'+esc(x.report_url)+'\" target=\"_blank\">Certificate</a> ':'')+(x.receipt_url?'<a class=\"btn sm ghost\" href=\"'+esc(x.receipt_url)+'\" download>JSON</a>':''));return '<tr><td><strong class=\"ellip\" title=\"'+esc(ttl)+'\">'+esc(ttl)+'</strong><span class=\"ellip\" style=\"font-size:11px;color:var(--muted)\" title=\"'+esc(sub)+'\">'+esc(sub)+(tgt?' &middot; <span class=\"mono\">'+esc(tgt)+'</span>':'')+'</span></td><td class=\"nw\"><span class=\"pill '+cls+'\">'+esc(v)+'</span>'+(x.rejection_reason?'<div class=\"ellip\" style=\"font-size:10.5px;color:var(--crimson);max-width:190px;margin-top:3px\" title=\"'+esc(x.rejection_reason)+'\">'+esc(x.rejection_reason)+'</div>':'')+'</td><td class=\"mono nw\">'+(x.kernels_total?(esc(x.kernels_passed||0)+'/'+esc(x.kernels_total)):'-')+'</td><td class=\"mono nw\">'+fmtCone(x.cone_decls)+'</td><td class=\"mono nw\">'+fmtTime(x.wall_ms)+'</td><td class=\"mono nw\">'+fmtSig(sig)+'</td><td class=\"nw\">'+(x.source_url?'<a href=\"'+esc(x.source_url)+'\" target=\"_blank\">GitHub</a>':'-')+'</td><td class=\"nw\">'+acts+'</td></tr>';}).join('');pg.innerHTML='<span>Showing '+(s0+1).toLocaleString()+'\\u2013'+(s0+slice.length).toLocaleString()+' of '+total.toLocaleString()+' problems</span><div class=\"pager-btns\"><button class=\"btn sm ghost\" type=\"button\" '+(livePage<=1?'disabled':'')+' onclick=\"goLivePage('+(livePage-1)+')\">Prev</button><span>Page '+livePage+' of '+pages.toLocaleString()+'</span><button class=\"btn sm ghost\" type=\"button\" '+(livePage>=pages?'disabled':'')+' onclick=\"goLivePage('+(livePage+1)+')\">Next</button></div>';}\n",

    "async function loadLive(){const st=document.getElementById('live-stats'),tb=document.getElementById('live-body');try{const r=await fetch('/api/live-feed?t='+Date.now(),{cache:'no-store'});if(!r.ok)throw new Error('HTTP '+r.status);const d=await r.json();liveItems=Array.isArray(d.items)?d.items:[];livePage=1;const up=Number(d.upstream_claimed_solved||0),aud=Number(d.total_audited||0),ver=Number(d.verified_clean||0),rej=Number(d.rejected_flagged||0);const cov=up>0?((aud/up)*100).toFixed(2)+'%':'0%';st.innerHTML='<div class=\"stat\"><div class=\"stat-v\">'+(up?up.toLocaleString():'-')+'</div><div class=\"stat-k\">Lean Verified (Live) &middot; '+esc((d.last_synced_utc||'').slice(0,10))+'</div></div><div class=\"stat\"><div class=\"stat-v\">'+aud+'</div><div class=\"stat-k\">Audited by Tarski ('+cov+')</div></div><div class=\"stat\"><div class=\"stat-v ok\">'+ver+'</div><div class=\"stat-k\">Verified Clean</div></div><div class=\"stat\"><div class=\"stat-v bad\">'+rej+'</div><div class=\"stat-k\">Rejected / Axiom Leaks</div></div>';renderLiveTable();}catch(err){console.error(err);tb.innerHTML='<tr><td colspan=\"8\" style=\"color:var(--crimson)\">Live Feed load error: '+esc(err.message||String(err))+'</td></tr>';}}\n"
    "async function syncLive(){const b=document.getElementById('live-sync-btn');b.textContent='Syncing...';await postJson('/api/live-sync',{});setTimeout(()=>{b.textContent='Sync Live Count';loadLive();},2200);}\n"
    "</script>\n</body>\n</html>\n"
};

static char *build_studio_html(size_t *out_len) {
    size_t nchunks = sizeof(STUDIO_HTML_CHUNKS) / sizeof(STUDIO_HTML_CHUNKS[0]);
    size_t total = 0u;
    for (size_t i = 0u; i < nchunks; ++i) total += strlen(STUDIO_HTML_CHUNKS[i]);
    char *buf = (char *)malloc(total + 1u);
    if (!buf) return NULL;
    size_t off = 0u;
    for (size_t i = 0u; i < nchunks; ++i) {
        size_t l = strlen(STUDIO_HTML_CHUNKS[i]);
        memcpy(buf + off, STUDIO_HTML_CHUNKS[i], l);
        off += l;
    }
    buf[off] = '\0';
    if (out_len) *out_len = off;
    return buf;
}

static void set_json_resp(TarskiHttpResponse *res, int code, const char *text, const char *json) {
    res->status_code = code;
    res->status_text = text;
    res->content_type = "application/json; charset=utf-8";
    res->no_cache = true;
    res->body = dup_str_n(json, strlen(json));
    res->body_len = res->body ? strlen(res->body) : 0u;
}

static void handle_api_verify(const TarskiHttpRequest *req, TarskiHttpResponse *res) {
    char tmp_path[256] = {0};
    char rpath[512] = {0};
    bool created_tmp = false;

    size_t rj_len = 0u;
    char *rj = extract_json_str_alloc(req->body, req->body_len, "receipt_json", &rj_len);
    if (rj && rj_len > 0u) {
        snprintf(tmp_path, sizeof(tmp_path), "/tmp/tarski_verify_upload_%ld.json", (long)getpid());
        FILE *fp = fopen(tmp_path, "wb");
        if (!fp) {
            free(rj);
            set_json_resp(res, 500, "Internal Server Error", "{\"valid\":false,\"error\":\"failed to write temp receipt\"}\n");
            return;
        }
        bool wok = (fwrite(rj, 1u, rj_len, fp) == rj_len) && !ferror(fp);
        if (fclose(fp) != 0) wok = false;
        free(rj);
        if (!wok) {
            (void)unlink(tmp_path);
            set_json_resp(res, 500, "Internal Server Error", "{\"valid\":false,\"error\":\"failed to write temp receipt\"}\n");
            return;
        }
        snprintf(rpath, sizeof(rpath), "%s", tmp_path);
        created_tmp = true;
    } else {
        free(rj);
        if (!extract_json_str(req->body, req->body_len, "receipt_path", rpath, sizeof(rpath)) || rpath[0] == '\0') {
            set_json_resp(res, 400, "Bad Request", "{\"valid\":false,\"error\":\"receipt_path or receipt_json is required\"}\n");
            return;
        }
    }

    char pk[65], verdict[64], reason[256];
    bool ok = tarski_receipt_verify_file(rpath, pk, verdict, reason);
    if (created_tmp) {
        (void)unlink(tmp_path);
    }

    char esc_reason[512], esc_verdict[128];
    json_escape_into(reason, esc_reason, sizeof(esc_reason));
    json_escape_into(verdict, esc_verdict, sizeof(esc_verdict));

    char buf[1024];
    snprintf(buf, sizeof(buf),
             "{\"valid\":%s,\"verdict\":\"%s\",\"public_key\":\"%s\",\"reason\":\"%s\"}\n",
             ok ? "true" : "false", esc_verdict, pk, esc_reason);
    set_json_resp(res, 200, "OK", buf);
}

static const char *pick_newest_file(const char *const *paths, size_t count);

static void handle_api_explain_models(TarskiHttpResponse *res) {
    const char *gem = getenv("GEMINI_API_KEY");
    const char *oai = getenv("OPENAI_API_KEY");
    const char *ant = getenv("ANTHROPIC_API_KEY");
    bool has_gem = (gem && gem[0] != '\0');
    bool has_oai = (oai && oai[0] != '\0');
    bool has_ant = (ant && ant[0] != '\0');

    const char *def_model = "offline-skeleton";
    if (has_gem) def_model = "gemini-4-carbon";
    else if (has_oai) def_model = "gpt-6.2-sol";
    else if (has_ant) def_model = "claude-sonnet-5-5";

    char buf[2048];
    snprintf(buf, sizeof(buf),
        "{\"default\":\"%s\",\"available\":["
        "{\"id\":\"gemini-4-carbon\",\"provider\":\"gemini\",\"label\":\"Gemini 4 Carbon\",\"configured\":%s},"
        "{\"id\":\"gemini-4-neon\",\"provider\":\"gemini\",\"label\":\"Gemini 4 Neon\",\"configured\":%s},"
        "{\"id\":\"gemini-4-hydrogen\",\"provider\":\"gemini\",\"label\":\"Gemini 4 Hydrogen\",\"configured\":%s},"
        "{\"id\":\"gpt-6.2-sol\",\"provider\":\"openai\",\"label\":\"GPT-6.2 Sol\",\"configured\":%s},"
        "{\"id\":\"gpt-6.2-astra\",\"provider\":\"openai\",\"label\":\"GPT-6.2 Astra\",\"configured\":%s},"
        "{\"id\":\"claude-sonnet-5-5\",\"provider\":\"anthropic\",\"label\":\"Claude Sonnet 5.5\",\"configured\":%s},"
        "{\"id\":\"offline-skeleton\",\"provider\":\"skeleton\",\"label\":\"Deterministic Offline Mode\",\"configured\":true}"
        "]}\n",
        def_model,
        has_gem ? "true" : "false",
        has_gem ? "true" : "false",
        has_gem ? "true" : "false",
        has_oai ? "true" : "false",
        has_oai ? "true" : "false",
        has_ant ? "true" : "false");
    set_json_resp(res, 200, "OK", buf);
}

static bool write_synthetic_ladder_from_raw(const char *raw_text, const char *title, const char *out_path) {
    FILE *f = fopen(out_path, "wb");
    if (!f) return false;

    const char *tgt = (title && title[0] != '\0') ? title : "PastedProof";
    char esc_tgt[256];
    json_escape_into(tgt, esc_tgt, sizeof(esc_tgt));

    typedef struct { char name[128]; char kind[32]; int tier; char sig[512]; } RawDecl;
    RawDecl decls[32];
    uint32_t dcount = 0u;

    const char *p = raw_text;
    while (*p != '\0' && dcount < 32u) {
        const char *eol = strchr(p, '\n');
        size_t len = eol ? (size_t)(eol - p) : strlen(p);
        while (len > 0u && (p[len - 1u] == '\r' || p[len - 1u] == ' ')) len--;
        const char *s = p;
        while (len > 0u && (*s == ' ' || *s == '\t')) { s++; len--; }

        const char *kw = NULL;
        int tier = 1;
        if (len > 8u && strncmp(s, "theorem ", 8u) == 0)      { kw = "theorem"; tier = 3; s += 8; len -= 8; }
        else if (len > 6u && strncmp(s, "lemma ", 6u) == 0)   { kw = "lemma";   tier = 2; s += 6; len -= 6; }
        else if (len > 4u && strncmp(s, "def ", 4u) == 0)     { kw = "def";     tier = 1; s += 4; len -= 4; }
        else if (len > 6u && strncmp(s, "axiom ", 6u) == 0)   { kw = "axiom";   tier = 0; s += 6; len -= 6; }

        if (kw) {
            while (len > 0u && (*s == ' ' || *s == '\t')) { s++; len--; }
            size_t nlen = 0u;
            while (nlen < len && !isspace((unsigned char)s[nlen]) && s[nlen] != ':' && s[nlen] != '(' && s[nlen] != '{') nlen++;
            if (nlen > 0u) {
                RawDecl *d = &decls[dcount++];
                memset(d, 0, sizeof(*d));
                if (nlen >= sizeof(d->name)) nlen = sizeof(d->name) - 1u;
                memcpy(d->name, s, nlen);
                snprintf(d->kind, sizeof(d->kind), "%s", kw);
                d->tier = tier;
                size_t slen = len < sizeof(d->sig) - 1u ? len : sizeof(d->sig) - 1u;
                memcpy(d->sig, s, slen);
            }
        }
        p = eol ? (eol + 1) : (p + len);
    }

    if (dcount == 0u) {
        RawDecl *d = &decls[dcount++];
        memset(d, 0, sizeof(*d));
        snprintf(d->name, sizeof(d->name), "%.*s", (int)(sizeof(d->name) - 1u), tgt);
        snprintf(d->kind, sizeof(d->kind), "theorem");
        d->tier = 3;
        size_t rlen = strlen(raw_text);
        if (rlen >= sizeof(d->sig)) rlen = sizeof(d->sig) - 1u;
        memcpy(d->sig, raw_text, rlen);
    }

    fprintf(f, "{\"schema_version\":\"1.3.0\",\"target\":\"%s\",\"step_count\":%u,\"steps\":[\n", esc_tgt, dcount);
    for (uint32_t i = 0u; i < dcount; ++i) {
        const char *tlabel = (decls[i].tier == 3) ? "Summit" : (decls[i].tier == 2) ? "Stepping Stone" : (decls[i].tier == 1) ? "Building Block" : "Ground Floor";
        char en[256], es[1024];
        json_escape_into(decls[i].name, en, sizeof(en));
        json_escape_into(decls[i].sig, es, sizeof(es));
        fprintf(f, "  {\"step\":%u,\"name\":\"%s\",\"kind\":\"%s\",\"tier\":%d,\"tier_label\":\"%s\",\"signature\":\"%s\",\"prerequisites\":[]}%s\n",
                i + 1u, en, decls[i].kind, decls[i].tier, tlabel, es, (i + 1u < dcount) ? "," : "");
    }
    fprintf(f, "]}\n");
    fclose(f);
    return true;
}

static void handle_api_explain(const TarskiHttpRequest *req, TarskiHttpResponse *res) {
    char lpath[512] = {0};
    char req_out[512] = {0};
    char title[256] = {0};
    char provider[64] = "gemini";
    char model[128] = "gemini-4-carbon";
    char api_key[256] = {0};

    (void)extract_json_str(req->body, req->body_len, "ladder_path", lpath, sizeof(lpath));
    (void)extract_json_str(req->body, req->body_len, "out_path", req_out, sizeof(req_out));
    (void)extract_json_str(req->body, req->body_len, "title", title, sizeof(title));
    (void)extract_json_str(req->body, req->body_len, "api_key", api_key, sizeof(api_key));

    size_t raw_len = 0u;
    char *raw_text = extract_json_str_alloc(req->body, req->body_len, "raw_text", &raw_len);
    bool created_raw_ladder = false;

    if (raw_text && raw_len > 0u) {
        snprintf(lpath, sizeof(lpath), "/tmp/tarski_raw_ladder_%ld.json", (long)getpid());
        if (!write_synthetic_ladder_from_raw(raw_text, title, lpath)) {
            free(raw_text);
            set_json_resp(res, 500, "Internal Server Error", "{\"error\":\"Failed to parse pasted proof text.\"}\n");
            return;
        }
        created_raw_ladder = true;
    } else if (lpath[0] == '\0' || strcmp(lpath, "auto") == 0) {
        static const char *const lad_candidates[] = {
            "./tarski.ladder.json",
            TARSKI_STUDIO_LADDER_PATH
        };
        const char *chosen = pick_newest_file(lad_candidates, 2u);
        if (!chosen) {
            free(raw_text);
            set_json_resp(res, 404, "Not Found", "{\"error\":\"No audited proof ladder found yet. Run an audit, select a Hall of Fame proof, or paste a proof.\"}\n");
            return;
        }
        snprintf(lpath, sizeof(lpath), "%s", chosen);
    }
    free(raw_text);

    char ptmp[64];
    if (extract_json_str(req->body, req->body_len, "provider", ptmp, sizeof(ptmp)) && ptmp[0] != '\0') {
        snprintf(provider, sizeof(provider), "%s", ptmp);
    }
    char mtmp[128];
    if (extract_json_str(req->body, req->body_len, "model", mtmp, sizeof(mtmp)) && mtmp[0] != '\0') {
        snprintf(model, sizeof(model), "%s", mtmp);
    }
    bool skeleton = extract_json_bool(req->body, req->body_len, "skeleton", false);
    if (strcmp(provider, "skeleton") == 0 || strcmp(model, "offline-skeleton") == 0) {
        skeleton = true;
    }

    char out_path[512];
    if (req_out[0] != '\0') {
        snprintf(out_path, sizeof(out_path), "%s", req_out);
    } else {
        snprintf(out_path, sizeof(out_path), "/tmp/tarski_studio_explain_%ld.json", (long)getpid());
    }

    TarskiExplainConfig ecfg;
    memset(&ecfg, 0, sizeof(ecfg));
    ecfg.provider = provider;
    ecfg.external_cmd = getenv("TARSKI_EXPLAIN_CMD");
    ecfg.api_key = (api_key[0] != '\0') ? api_key : NULL;
    ecfg.gemini_api_key = (api_key[0] != '\0') ? api_key : getenv("GEMINI_API_KEY");
    ecfg.model = model;
    ecfg.base_url = getenv("TARSKI_LLM_BASE_URL");
    ecfg.semantic_audit = !skeleton;
    ecfg.skeleton_only = skeleton;

    bool ok = tarski_explain_generate_ex(lpath, out_path, &ecfg);
    if (created_raw_ladder) (void)unlink(lpath);
    memset(api_key, 0, sizeof(api_key));

    if (!ok) {
        set_json_resp(res, 500, "Internal Server Error", "{\"error\":\"Failed to generate explanation.\"}\n");
        return;
    }

    size_t len = 0u;
    char *json = read_file_all(out_path, &len);
    if (req_out[0] == '\0') (void)unlink(out_path);
    if (!json) {
        set_json_resp(res, 500, "Internal Server Error", "{\"error\":\"Failed to read generated explanation JSON.\"}\n");
        return;
    }
    res->status_code = 200;
    res->status_text = "OK";
    res->content_type = "application/json; charset=utf-8";
    res->no_cache = true;
    res->body = json;
    res->body_len = len;
}

static void run_async_audit_worker(
    const char *job_id,
    const char *exe_path,
    const char *repo,
    const char *target,
    const char *spec,
    bool skip_build,
    bool fast_mode
) {
    uint64_t t0 = monotonic_ms();
    char clone_dir[256] = {0};
    const char *audit_repo = repo;

    /* Stage 1: Preparing / Cloning Repository */
    write_studio_status(job_id, "running", 1u, "Preparing / Cloning Repository",
                        is_remote_git_url(repo) ? repo : "Validating local Lean 4 repository",
                        monotonic_ms() - t0, "", false, false);

    if (is_remote_git_url(repo)) {
        snprintf(clone_dir, sizeof(clone_dir), "/tmp/tarski_clone_%ld", (long)getpid());
        if (!clone_git_repo(repo, clone_dir)) {
            write_studio_status(job_id, "error", 1u, "Preparing / Cloning Repository",
                                "git clone failed for remote repository URL",
                                monotonic_ms() - t0, "ERROR", false, false);
            return;
        }
        audit_repo = clone_dir;
        skip_build = false;
    }

    /* Stage 2: Fetching Mathlib Precompiled Cache */
    if (!skip_build && tarski_repo_uses_mathlib(audit_repo)) {
        write_studio_status(job_id, "running", 2u, "Fetching Mathlib Precompiled Cache",
                            "Detected Mathlib dependency; running lake exe cache get (600s limit)",
                            monotonic_ms() - t0, "", false, false);
        const char *const cache_argv[] = { "lake", "exe", "cache", "get", NULL };
        (void)run_cmd_with_timeout(cache_argv, audit_repo, NULL, 600u);
    } else {
        write_studio_status(job_id, "running", 2u, "Fetching Mathlib Precompiled Cache",
                            skip_build ? "Skipped (--skip-build)" : "No Mathlib dependency detected",
                            monotonic_ms() - t0, "", false, false);
    }

    /* Stage 3: Building & Exporting Lean Environment */
    char export_path[1024];
    snprintf(export_path, sizeof(export_path), "%s/.tarski_export.ndjson", audit_repo);
    if (!skip_build) {
        write_studio_status(job_id, "running", 3u, "Building & Exporting Lean Environment",
                            "Running lake build & lean4export (600s limit)",
                            monotonic_ms() - t0, "", false, false);
        const char *const build_argv[] = { "lake", "build", NULL };
        if (run_cmd_with_timeout(build_argv, audit_repo, NULL, 600u) != 0) {
            write_studio_status(job_id, "error", 3u, "Building & Exporting Lean Environment",
                                "lake build failed",
                                monotonic_ms() - t0, "ERROR", false, false);
            return;
        }
        char mod_name[256];
        infer_module_from_target(target, mod_name, sizeof(mod_name));
        const char *const exp_argv[] = { "lake", "env", "lean4export", mod_name, NULL };
        if (run_cmd_with_timeout(exp_argv, audit_repo, export_path, 600u) != 0) {
            write_studio_status(job_id, "error", 3u, "Building & Exporting Lean Environment",
                                "lean4export failed",
                                monotonic_ms() - t0, "ERROR", false, false);
            return;
        }
    } else {
        write_studio_status(job_id, "running", 3u, "Building & Exporting Lean Environment",
                            "Using cached .tarski_export.ndjson (--skip-build)",
                            monotonic_ms() - t0, "", false, false);
    }

    /* Stage 4: Slicing Load-Bearing Target Cone */
    write_studio_status(job_id, "running", 4u, "Slicing Load-Bearing Target Cone",
                        "Extracting target closure, signatures, attribution, and compact cone",
                        monotonic_ms() - t0, "", false, false);

    /* Stage 5: Running Multi-Kernel Consensus & Signing Receipt */
    write_studio_status(job_id, "running", 5u, "Running Multi-Kernel Consensus & Signing Receipt",
                        "Executing parallel verification kernels and Ed25519 signing",
                        monotonic_ms() - t0, "", false, false);

    const char *argv[28];
    size_t argc = 0u;
    argv[argc++] = exe_path;
    argv[argc++] = "audit";
    argv[argc++] = audit_repo;
    argv[argc++] = "--target";
    argv[argc++] = target;
    argv[argc++] = "--skip-build";
    argv[argc++] = "--jobs";
    argv[argc++] = "4";
    argv[argc++] = "--timeout";
    argv[argc++] = "600000";
    argv[argc++] = "--receipt";
    argv[argc++] = TARSKI_STUDIO_RECEIPT_PATH;
    argv[argc++] = "--ladder";
    argv[argc++] = TARSKI_STUDIO_LADDER_PATH;
    argv[argc++] = "--html";
    argv[argc++] = TARSKI_STUDIO_HTML_PATH;
    argv[argc++] = "--badge";
    argv[argc++] = TARSKI_STUDIO_BADGE_PATH;
    if (fast_mode) argv[argc++] = "--fast";
    if (spec && spec[0] != '\0') {
        argv[argc++] = "--spec";
        argv[argc++] = spec;
    }
    argv[argc] = NULL;

    int rc = run_cmd_with_timeout(argv, NULL, NULL, 600u);
    bool has_html = (access(TARSKI_STUDIO_HTML_PATH, R_OK) == 0);
    bool has_receipt = (access(TARSKI_STUDIO_RECEIPT_PATH, R_OK) == 0);

    char verdict[64] = "ERROR";
    if (has_receipt) {
        size_t rlen = 0u;
        char *rjson = read_file_all(TARSKI_STUDIO_RECEIPT_PATH, &rlen);
        if (rjson) {
            (void)extract_json_str(rjson, rlen, "verdict", verdict, sizeof(verdict));
            free(rjson);
        }
    }

    if (has_receipt) {
        write_studio_status(job_id, "done", 5u, "Audit Complete",
                            (rc == 0) ? "Multi-kernel consensus & Ed25519 receipt ready"
                                      : "Audit completed with non-zero verdict",
                            monotonic_ms() - t0, verdict, has_html, has_receipt);
    } else {
        write_studio_status(job_id, "error", 5u, "Audit Failed",
                            "tarski audit did not produce a receipt",
                            monotonic_ms() - t0, "ERROR", has_html, false);
    }
}

static __attribute__((unused)) void handle_api_audit(const TarskiHttpRequest *req, TarskiHttpResponse *res) {
    char repo[512], target[256], spec[512];
    spec[0] = '\0';
    if (!extract_json_str(req->body, req->body_len, "repo_path", repo, sizeof(repo)) || repo[0] == '\0' ||
        !extract_json_str(req->body, req->body_len, "target", target, sizeof(target)) || target[0] == '\0') {
        set_json_resp(res, 400, "Bad Request", "{\"error\":\"repo_path and target are required\"}\n");
        return;
    }
    (void)extract_json_str(req->body, req->body_len, "spec_path", spec, sizeof(spec));
    bool skip_build = extract_json_bool(req->body, req->body_len, "skip_build", true);
    bool fast_mode = extract_json_bool(req->body, req->body_len, "fast", true);

    char exe_path[1024];
    ssize_t elen = readlink("/proc/self/exe", exe_path, sizeof(exe_path) - 1u);
    if (elen <= 0) {
        set_json_resp(res, 500, "Internal Server Error", "{\"error\":\"cannot locate tarski binary\"}\n");
        return;
    }
    exe_path[elen] = '\0';

    char job_id[64];
    snprintf(job_id, sizeof(job_id), "job_%llu", (unsigned long long)monotonic_ms());
    write_studio_status(job_id, "running", 1u, "Preparing / Cloning Repository",
                        "Queued audit worker", 0u, "", false, false);

    pid_t pid = fork();
    if (pid < 0) {
        set_json_resp(res, 500, "Internal Server Error", "{\"error\":\"fork failed\"}\n");
        return;
    }
    if (pid == 0) {
        run_async_audit_worker(job_id, exe_path, repo, target, spec, skip_build, fast_mode);
        _exit(0);
    }

    char out[256];
    snprintf(out, sizeof(out), "{\"job_id\":\"%s\",\"status\":\"running\"}\n", job_id);
    set_json_resp(res, 202, "Accepted", out);
}

static void handle_api_status(TarskiHttpResponse *res) {
    size_t len = 0u;
    char *json = read_file_all(TARSKI_STUDIO_STATUS_PATH, &len);
    if (!json) {
        bool has_html = (access(TARSKI_STUDIO_HTML_PATH, R_OK) == 0);
        bool has_rec = (access(TARSKI_STUDIO_RECEIPT_PATH, R_OK) == 0);
        char idle[256];
        snprintf(idle, sizeof(idle),
                 "{\"state\":\"idle\",\"stage\":0,\"total_stages\":5,\"stage_label\":\"Idle\","
                 "\"detail\":\"\",\"elapsed_ms\":0,\"verdict\":\"\",\"has_html\":%s,\"has_receipt\":%s}\n",
                 has_html ? "true" : "false", has_rec ? "true" : "false");
        set_json_resp(res, 200, "OK", idle);
        return;
    }
    res->status_code = 200;
    res->status_text = "OK";
    res->content_type = "application/json; charset=utf-8";
    res->no_cache = true;
    res->body = json;
    res->body_len = len;
}

static const char *pick_newest_file(const char *const *paths, size_t count) {
    const char *best = NULL;
    time_t best_mtime = 0;
    for (size_t i = 0u; i < count; ++i) {
        struct stat st;
        if (paths[i] && stat(paths[i], &st) == 0 && S_ISREG(st.st_mode)) {
            if (!best || st.st_mtime > best_mtime) {
                best = paths[i];
                best_mtime = st.st_mtime;
            }
        }
    }
    return best;
}

static void resolve_tarski_asset(const char *rel, char *out, size_t cap) {
    if (!rel || !out || cap == 0u) return;
    char exe[512];
    ssize_t n = readlink("/proc/self/exe", exe, sizeof(exe) - 1u);
    if (n > 0) {
        exe[(size_t)n] = '\0';
        char *slash = strrchr(exe, '/');
        if (slash) {
            *slash = '\0';
            snprintf(out, cap, "%s/%s", exe, rel);
            if (access(out, R_OK) == 0) return;
        }
    }
    snprintf(out, cap, "%s", rel);
}

static bool is_safe_slug(const char *s) {
    if (!s || s[0] == '\0') return false;
    size_t n = 0u;
    for (; s[n] != '\0'; ++n) {
        unsigned char c = (unsigned char)s[n];
        if (!(isalnum(c) || c == '_' || c == '-')) return false;
        if (n >= 120u) return false;
    }
    return n > 0u;
}

static void handle_artifact_get(const char *path, TarskiHttpResponse *res) {
    /* Expected: /artifacts/<hof|live>/<slug>/<tarski_report.html|tarski.receipt.json> */
    if (!path || strncmp(path, "/artifacts/", 11u) != 0) {
        set_json_resp(res, 404, "Not Found", "{\"error\":\"artifact not found\"}\n");
        return;
    }
    const char *p = path + 11u;
    const char *s1 = strchr(p, '/');
    if (!s1) {
        set_json_resp(res, 400, "Bad Request", "{\"error\":\"invalid artifact path\"}\n");
        return;
    }
    size_t klen = (size_t)(s1 - p);
    char kind[16];
    if (klen == 0u || klen >= sizeof(kind)) {
        set_json_resp(res, 400, "Bad Request", "{\"error\":\"invalid artifact kind\"}\n");
        return;
    }
    memcpy(kind, p, klen);
    kind[klen] = '\0';
    if (strcmp(kind, "hof") != 0 && strcmp(kind, "live") != 0) {
        set_json_resp(res, 400, "Bad Request", "{\"error\":\"unsupported artifact kind\"}\n");
        return;
    }

    const char *slug_start = s1 + 1;
    const char *s2 = strchr(slug_start, '/');
    if (!s2) {
        set_json_resp(res, 400, "Bad Request", "{\"error\":\"invalid artifact slug\"}\n");
        return;
    }
    size_t slen = (size_t)(s2 - slug_start);
    char slug[128];
    if (slen == 0u || slen >= sizeof(slug)) {
        set_json_resp(res, 400, "Bad Request", "{\"error\":\"invalid artifact slug\"}\n");
        return;
    }
    memcpy(slug, slug_start, slen);
    slug[slen] = '\0';
    if (!is_safe_slug(slug)) {
        set_json_resp(res, 400, "Bad Request", "{\"error\":\"unsafe slug\"}\n");
        return;
    }

    const char *fname = s2 + 1;
    bool is_html = (strcmp(fname, "tarski_report.html") == 0);
    bool is_json = (strcmp(fname, "tarski.receipt.json") == 0);
    if (!is_html && !is_json) {
        set_json_resp(res, 400, "Bad Request", "{\"error\":\"unsupported artifact file\"}\n");
        return;
    }

    char fpath[512];
    char rel[512]; snprintf(rel, sizeof(rel), "benchmarks/artifacts/%s/%s/%s", kind, slug, fname);
    resolve_tarski_asset(rel, fpath, sizeof(fpath));
    size_t flen = 0u;
    char *data = read_file_all(fpath, &flen);
    if (!data) {
        set_json_resp(res, 404, "Not Found", "{\"error\":\"artifact file missing\"}\n");
        return;
    }
    res->status_code = 200;
    res->status_text = "OK";
    res->content_type = is_html ? "text/html; charset=utf-8" : "application/json";
    if (is_json) {
        res->extra_headers = "Content-Disposition: attachment; filename=\"tarski.receipt.json\"\r\n";
    }
    res->no_cache = true;
    res->body = data;
    res->body_len = flen;
}

static void spawn_bg_script(char *const argv[]) {
    pid_t pid = fork();
    if (pid == 0) {
        execvp(argv[0], argv);
        _exit(127);
    }
}

static void handle_api_snippet(const TarskiHttpRequest *req, TarskiHttpResponse *res) {
    char target[256] = {0};
    (void)extract_json_str(req->body, req->body_len, "target", target, sizeof(target)); if (0) {
        set_json_resp(res, 400, "Bad Request", "{\"error\":\"target theorem name is required\"}\n");
        return;
    }
    size_t clen = 0u;
    char *code = extract_json_str_alloc(req->body, req->body_len, "code", &clen);
    if (!code || clen == 0u) {
        free(code);
        set_json_resp(res, 400, "Bad Request", "{\"error\":\"Lean 4 code snippet is required\"}\n");
        return;
    }
    const char *spath = "/tmp/tarski_user_snippet.lean";
    FILE *f = fopen(spath, "wb");
    if (!f) {
        free(code);
        set_json_resp(res, 500, "Internal Server Error", "{\"error\":\"failed to write snippet\"}\n");
        return;
    }
    (void)fwrite(code, 1u, clen, f);
    fclose(f);
    free(code);

    char *argv[] = { (char *)"bash", (char *)"scripts/tarski_auto_audit.sh", (char *)"snippet", (char *)spath, target, NULL };
    spawn_bg_script(argv);
    set_json_resp(res, 202, "Accepted", "{\"status\":\"started\",\"mode\":\"snippet\"}\n");
}

static void reset_studio_status_running(void) {
    FILE *sf = fopen("/tmp/tarski_studio_status.json", "wb");
    if (!sf) return;
    fputs("{\"state\":\"running\",\"stage\":1,\"total_stages\":5,\"label\":\"Starting audit\",\"detail\":\"Initializing pipeline...\",\"elapsed_ms\":0,\"verdict\":\"\",\"has_html\":false,\"has_receipt\":false,\"log\":\"\"}\n", sf);
    fclose(sf);
}

static void handle_api_adversarial(TarskiHttpResponse *res) {
    char *argv[] = { (char *)"bash", (char *)"scripts/tarski_auto_audit.sh", (char *)"adversarial", NULL };
    spawn_bg_script(argv);
    set_json_resp(res, 202, "Accepted", "{\"status\":\"started\",\"mode\":\"adversarial\"}\n");
}

static void handle_api_live_sync(TarskiHttpResponse *res) {
    char *argv[] = { (char *)"python3", (char *)"scripts/tarski_watch.py", (char *)"--sync-left-to-solve", NULL };
    spawn_bg_script(argv);
    set_json_resp(res, 202, "Accepted", "{\"status\":\"syncing\"}\n");
}

void tarski_http_dispatch(const TarskiHttpRequest *req, TarskiHttpResponse *res) {
    memset(res, 0, sizeof(*res));
    if (!req) {
        set_json_resp(res, 400, "Bad Request", "{\"error\":\"invalid request\"}\n");
        return;
    }

    if (strcmp(req->method, "OPTIONS") == 0) {
        set_json_resp(res, 200, "OK", "{}\n");
        return;
    }
    if (strcmp(req->method, "GET") == 0 && strcmp(req->path, "/") == 0) {
        res->status_code = 200;
        res->status_text = "OK";
        res->content_type = "text/html; charset=utf-8";
        res->no_cache = true;
        res->body = build_studio_html(&res->body_len);
        return;
    }
    if (strcmp(req->method, "GET") == 0 && strcmp(req->path, "/api/health") == 0) {
        set_json_resp(res, 200, "OK", "{\"status\":\"ok\",\"version\":\"1.3.0\",\"service\":\"tarski-studio\"}\n");
        return;
    }
    if (strcmp(req->method, "GET") == 0 && strcmp(req->path, "/api/status") == 0) {
        handle_api_status(res);
        return;
    }
    if ((strcmp(req->method, "GET") == 0 || strcmp(req->method, "HEAD") == 0) && strcmp(req->path, "/api/last-report") == 0) {
        static const char *const report_candidates[] = {
            "./tarski_report.html",
            TARSKI_STUDIO_HTML_PATH,
            "/tmp/tarski_last_report.html"
        };
        const char *chosen = pick_newest_file(report_candidates, 3u);
        size_t hlen = 0u;
        char *html = chosen ? read_file_all(chosen, &hlen) : NULL;
        if (!html) {
            set_json_resp(res, 404, "Not Found", "{\"error\":\"no HTML report generated yet\"}\n");
            return;
        }
        res->status_code = 200;
        res->status_text = "OK";
        res->content_type = "text/html; charset=utf-8";
        res->no_cache = true;
        res->body = html;
        res->body_len = hlen;
        return;
    }
    if ((strcmp(req->method, "GET") == 0 || strcmp(req->method, "HEAD") == 0) && strcmp(req->path, "/api/last-receipt") == 0) {
        static const char *const receipt_candidates[] = {
            "./tarski.receipt.json",
            TARSKI_STUDIO_RECEIPT_PATH,
            "/tmp/tarski_last_receipt.json"
        };
        const char *chosen = pick_newest_file(receipt_candidates, 3u);
        size_t rlen = 0u;
        char *json = chosen ? read_file_all(chosen, &rlen) : NULL;
        if (!json) {
            set_json_resp(res, 404, "Not Found", "{\"error\":\"no receipt generated yet\"}\n");
            return;
        }
        res->status_code = 200;
        res->status_text = "OK";
        res->content_type = "application/json";
        res->extra_headers = "Content-Disposition: attachment; filename=\"tarski.receipt.json\"\r\n";
        res->no_cache = true;
        res->body = json;
        res->body_len = rlen;
        return;
    }
    if ((strcmp(req->method, "GET") == 0 || strcmp(req->method, "HEAD") == 0) &&
        strcmp(req->path, "/api/hall-of-fame") == 0) {
        size_t len = 0u;
        char apath[768]; resolve_tarski_asset("benchmarks/hall_of_fame_results.json", apath, sizeof(apath));
        char *data = read_file_all(apath, &len);
        if (!data) {
            set_json_resp(res, 200, "OK", "{\"total\":0,\"verified\":0,\"items\":[]}\n");
            return;
        }
        res->status_code = 200;
        res->status_text = "OK";
        res->content_type = "application/json; charset=utf-8";
        res->no_cache = true;
        res->body = data;
        res->body_len = len;
        return;
    }
    if ((strcmp(req->method, "GET") == 0 || strcmp(req->method, "HEAD") == 0) &&
        strcmp(req->path, "/api/live-feed") == 0) {
        size_t len = 0u;
        char apath[768]; resolve_tarski_asset("benchmarks/live_feed.json", apath, sizeof(apath));
        char *data = read_file_all(apath, &len);
        if (!data) {
            set_json_resp(res, 200, "OK", "{\"total\":0,\"verified\":0,\"rejected\":0,\"items\":[]}\n");
            return;
        }
        res->status_code = 200;
        res->status_text = "OK";
        res->content_type = "application/json; charset=utf-8";
        res->no_cache = true;
        res->body = data;
        res->body_len = len;
        return;
    }
    if ((strcmp(req->method, "GET") == 0 || strcmp(req->method, "HEAD") == 0) &&
        strncmp(req->path, "/artifacts/", 11u) == 0) {
        handle_artifact_get(req->path, res);
        return;
    }
    if (strcmp(req->method, "POST") == 0 && strcmp(req->path, "/api/verify") == 0) {
        handle_api_verify(req, res);
        return;
    }
    if ((strcmp(req->method, "GET") == 0 || strcmp(req->method, "HEAD") == 0) &&
        strcmp(req->path, "/api/explain/models") == 0) {
        handle_api_explain_models(res);
        return;
    }
    if (strcmp(req->method, "POST") == 0 && strcmp(req->path, "/api/explain") == 0) {
        handle_api_explain(req, res);
        return;
    }
    if (strcmp(req->method, "POST") == 0 && strcmp(req->path, "/api/audit-snippet") == 0) {
        handle_api_snippet(req, res);
        return;
    }
    if (strcmp(req->method, "POST") == 0 && strcmp(req->path, "/api/adversarial") == 0) {
        reset_studio_status_running(); handle_api_adversarial(res);
        return;
    }
    if (strcmp(req->method, "POST") == 0 && strcmp(req->path, "/api/live-sync") == 0) {
        handle_api_live_sync(res);
        return;
    }
    if (strcmp(req->method, "POST") == 0 && strcmp(req->path, "/api/audit") == 0) {
        char repo[512] = {0}, target[256] = {0}, mod[256] = {0}, spec[512] = {0};
        if (!extract_json_str(req->body, req->body_len, "repo_path", repo, sizeof(repo)) || repo[0] == '\0') {
            set_json_resp(res, 400, "Bad Request", "{\"error\":\"Missing required repo/snippet or target theorem\"}\n");
            return;
        }
        (void)extract_json_str(req->body, req->body_len, "target", target, sizeof(target));
        if (target[0] == '\0' && strncmp(repo, "https://github.com/", 19u) != 0 &&
            strstr(repo, ".lean") == NULL) {
            set_json_resp(res, 400, "Bad Request", "{\"error\":\"Missing required repo/snippet or target theorem\"}\n");
            return;
        }
        (void)extract_json_str(req->body, req->body_len, "module", mod, sizeof(mod));
        (void)extract_json_str(req->body, req->body_len, "spec_path", spec, sizeof(spec));
        bool skip_b = extract_json_bool(req->body, req->body_len, "skip_build", false);
        bool fast_m = extract_json_bool(req->body, req->body_len, "fast", true);
        char *argv[] = {
            (char *)"bash", (char *)"scripts/tarski_auto_audit.sh", (char *)"repo",
            repo, target, mod, spec,
            (char *)(skip_b ? "1" : "0"), (char *)(fast_m ? "1" : "0"), NULL
        };
        reset_studio_status_running();
        spawn_bg_script(argv);
        set_json_resp(res, 202, "Accepted", "{\"status\":\"started\"}\n");
        return;
    }

    set_json_resp(res, 404, "Not Found", "{\"error\":\"route not found\"}\n");
}

static void write_all(int fd, const char *buf, size_t len) {
    size_t sent = 0u;
    while (sent < len) {
        ssize_t n = write(fd, buf + sent, len - sent);
        if (n <= 0) {
            if (n < 0 && errno == EINTR) continue;
            break;
        }
        sent += (size_t)n;
    }
}

int tarski_http_serve(const char *host, uint16_t port) {
    const char *bind_host = (host && host[0] != '\0') ? host : "127.0.0.1";
    int srv = socket(AF_INET, SOCK_STREAM, 0);
    if (srv < 0) {
        perror("socket");
        return 1;
    }

    int opt = 1;
    (void)setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    if (inet_pton(AF_INET, bind_host, &addr.sin_addr) != 1) {
        fprintf(stderr, "error: invalid bind address '%s'\n", bind_host);
        close(srv);
        return 1;
    }

    if (bind(srv, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
        perror("bind");
        close(srv);
        return 1;
    }
    if (listen(srv, 16) != 0) {
        perror("listen");
        close(srv);
        return 1;
    }

    signal(SIGINT, handle_sigint);
    signal(SIGTERM, handle_sigint);
    signal(SIGCHLD, SIG_IGN);
    signal(SIGPIPE, SIG_IGN);

    const size_t max_buf = 262143u;
    char *req_buf = (char *)malloc(max_buf + 1u);
    if (!req_buf) {
        close(srv);
        return 1;
    }

    printf("============================================================\n");
    printf("TARSKI v1.0 VERIFICATION STUDIO\n");
    printf("============================================================\n");
    printf("  Listening : http://%s:%u/\n", bind_host, (unsigned int)port);
    printf("  Endpoints : GET /, GET /api/health, GET /api/status,\n");
    printf("              GET /api/last-report, GET /api/last-receipt,\n");
    printf("              POST /api/audit, POST /api/verify, POST /api/explain\n");
    printf("  Press Ctrl+C to stop.\n");
    printf("============================================================\n");
    fflush(stdout);

    while (!g_stop_server) {
        int cfd = accept(srv, NULL, NULL);
        if (cfd < 0) {
            if (errno == EINTR) continue;
            break;
        }

        size_t total = 0u;
        ssize_t n = read(cfd, req_buf, max_buf);
        if (n > 0) {
            total = (size_t)n;
            if (total > max_buf) total = max_buf;
            req_buf[total] = '\0';

            const char *cl = strstr(req_buf, "Content-Length:");
            if (!cl) cl = strstr(req_buf, "content-length:");
            const char *hdr_end = strstr(req_buf, "\r\n\r\n");
            if (cl && hdr_end) {
                size_t hdr_bytes = (size_t)((hdr_end + 4) - req_buf);
                if (hdr_bytes <= max_buf) {
                    size_t max_body = max_buf - hdr_bytes;
                    unsigned long parsed_body = strtoul(cl + 15, NULL, 10);
                    size_t want_body = (parsed_body > (unsigned long)max_body) ? max_body : (size_t)parsed_body;
                    size_t want_total = hdr_bytes + want_body;
                    while (total < want_total) {
                        size_t rem = want_total - total;
                        ssize_t r2 = read(cfd, req_buf + total, rem);
                        if (r2 <= 0) break;
                        total += (size_t)r2;
                    }
                    req_buf[total] = '\0';
                }
            }

            TarskiHttpRequest req;
            TarskiHttpResponse resp;
            if (tarski_http_parse_request(req_buf, total, &req)) {
                tarski_http_dispatch(&req, &resp);
            } else {
                memset(&resp, 0, sizeof(resp));
                set_json_resp(&resp, 400, "Bad Request", "{\"error\":\"malformed http request\"}\n");
            }

            char hdr[1024];
            size_t hlen = tarski_http_format_headers(&resp, hdr, sizeof(hdr));
            if (hlen > 0u) write_all(cfd, hdr, hlen);
            if (resp.body && resp.body_len > 0u) write_all(cfd, resp.body, resp.body_len);
            free(resp.body);
        }
        close(cfd);
    }

    free(req_buf);
    close(srv);
    return 0;
}