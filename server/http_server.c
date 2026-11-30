#define _POSIX_C_SOURCE 200809L

#include "server/http_server.h"

#include "decompiler/explain.h"
#include "ledger/receipt.h"

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile sig_atomic_t g_stop_server = 0;

static void handle_sigint(int sig) {
    (void)sig;
    g_stop_server = 1;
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
    if (sz < 0 || sz > 32L * 1024L * 1024L) { fclose(fp); return NULL; }
    rewind(fp);
    char *buf = (char *)malloc((size_t)sz + 1u);
    if (!buf) { fclose(fp); return NULL; }
    size_t n = fread(buf, 1u, (size_t)sz, fp);
    fclose(fp);
    buf[n] = '\0';
    if (out_len) *out_len = n;
    return buf;
}

static bool extract_json_str(const char *body, size_t body_len, const char *key, char *out, size_t cap) {
    if (!body || !key || !out || cap == 0u) return false;
    out[0] = '\0';
    char pat[128];
    int pn = snprintf(pat, sizeof(pat), "\"%s\"", key);
    if (pn <= 0 || (size_t)pn >= sizeof(pat)) return false;

    const char *end = body + body_len;
    const char *p = strstr(body, pat);
    if (!p || p >= end) return false;
    p += (size_t)pn;
    while (p < end && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) p++;
    if (p >= end || *p != ':') return false;
    p++;
    while (p < end && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) p++;
    if (p >= end || *p != '"') return false;
    p++;

    size_t len = 0u;
    while (p < end && *p != '"') {
        char ch = *p++;
        if (ch == '\\' && p < end) {
            char esc = *p++;
            switch (esc) {
                case 'n': ch = '\n'; break;
                case 'r': ch = '\r'; break;
                case 't': ch = '\t'; break;
                case '"': ch = '"';  break;
                case '\\': ch = '\\'; break;
                default: ch = esc; break;
            }
        }
        if (len + 1u < cap) {
            out[len++] = ch;
        }
    }
    out[len] = '\0';
    return (p < end && *p == '"');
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
    if (!src || cap == 0u) return;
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

static const char *const STUDIO_HTML_CHUNKS[] = {
    "<!DOCTYPE html>\n<html lang=\"en\" data-theme=\"light\">\n<head>\n"
    "<meta charset=\"UTF-8\">\n<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">\n"
    "<title>TARSKI Verification Studio</title>\n<style>\n"
    ":root{--bg:#F8F6F1;--surface:#FFFFFF;--border:#E6E2D8;--ink:#1C1917;--muted:#57534E;--crimson:#C80815;--emerald:#15803D;--amber:#B45309;--code-bg:#F2EFE9;}\n"
    "[data-theme=dark]{--bg:#141312;--surface:#1C1B19;--border:#2E2C28;--ink:#F5F2EB;--muted:#A8A29E;--crimson:#E11D2E;--emerald:#22C55E;--amber:#F59E0B;--code-bg:#252320;}\n"
    "*{box-sizing:border-box;margin:0;padding:0;}\n"
    "body{font-family:-apple-system,BlinkMacSystemFont,'Segoe UI',Roboto,sans-serif;background:var(--bg);color:var(--ink);line-height:1.5;}\n"
    "header{background:var(--surface);border-bottom:1px solid var(--border);padding:16px 28px;display:flex;align-items:center;justify-content:space-between;}\n"
    ".brand{display:flex;align-items:center;gap:12px;}\n"
    ".sub{font-size:12px;color:var(--muted);letter-spacing:0.04em;text-transform:uppercase;}\n"
    ".btn{background:var(--ink);color:var(--bg);border:none;padding:9px 16px;border-radius:6px;font-size:13px;font-weight:600;cursor:pointer;text-decoration:none;display:inline-block;}\n"
    ".btn.primary{background:var(--crimson);color:#fff;}\n"
    ".btn.ghost{background:transparent;color:var(--ink);border:1px solid var(--border);}\n"
    "main{max-width:1080px;margin:28px auto;padding:0 20px 60px;}\n"
    ".tabs{display:flex;gap:8px;border-bottom:1px solid var(--border);margin-bottom:24px;}\n"
    ".tab{padding:10px 16px;background:none;border:none;border-bottom:2px solid transparent;color:var(--muted);font-weight:600;cursor:pointer;font-size:14px;}\n"
    ".tab.active{color:var(--ink);border-bottom-color:var(--crimson);}\n"
    ".card{background:var(--surface);border:1px solid var(--border);border-radius:8px;padding:22px;margin-bottom:20px;}\n"
    "h2{font-family:Georgia,'Times New Roman',serif;font-size:20px;font-weight:600;margin-bottom:14px;}\n"
    ".grid{display:grid;grid-template-columns:1fr 1fr;gap:14px;}\n"
    "label{display:block;font-size:12px;font-weight:600;color:var(--muted);text-transform:uppercase;letter-spacing:0.04em;margin-bottom:5px;}\n"
    "input[type=text]{width:100%;padding:9px 12px;border:1px solid var(--border);border-radius:6px;background:var(--bg);color:var(--ink);font-family:ui-monospace,monospace;font-size:13px;}\n"
    ".checks{display:flex;gap:18px;margin:14px 0;font-size:13px;color:var(--muted);}\n"
    ".checks label{display:inline-flex;align-items:center;gap:6px;text-transform:none;font-weight:500;cursor:pointer;}\n"
    "pre{background:var(--code-bg);border:1px solid var(--border);border-radius:6px;padding:14px;overflow:auto;font-family:ui-monospace,monospace;font-size:12.5px;max-height:460px;}\n"
    ".pill{display:inline-block;padding:3px 10px;border-radius:999px;font-size:12px;font-weight:700;letter-spacing:0.04em;}\n"
    ".pill.ok{background:rgba(21,128,61,0.12);color:var(--emerald);}\n"
    ".pill.bad{background:rgba(200,8,21,0.12);color:var(--crimson);}\n"
    ".hidden{display:none;}\n</style>\n</head>\n<body>\n",

    "<header>\n  <div class=\"brand\">\n"
    "    <svg width=\"136\" height=\"24\" viewBox=\"0 0 136 24\" aria-label=\"TARSKI\">\n"
    "      <text x=\"0\" y=\"19\" font-family=\"ui-sans-serif,system-ui,sans-serif\" font-size=\"20\" font-weight=\"800\" letter-spacing=\"4.5\" fill=\"#C80815\">T</text>\n"
    "      <path d=\"M23 19 L30.5 3.5 L38 19 L34.6 19 L30.5 10.2 L26.4 19 Z\" fill=\"#C80815\"/>\n"
    "      <text x=\"44\" y=\"19\" font-family=\"ui-sans-serif,system-ui,sans-serif\" font-size=\"20\" font-weight=\"800\" letter-spacing=\"4.5\" fill=\"#C80815\">RSKI</text>\n"
    "    </svg>\n"
    "    <span class=\"sub\">Verification Studio &middot; v1.1.0</span>\n  </div>\n"
    "  <button class=\"btn ghost\" onclick=\"toggleTheme()\">Toggle Theme</button>\n</header>\n"
    "<main>\n  <div class=\"tabs\">\n"
    "    <button class=\"tab active\" onclick=\"showTab('audit',this)\">Audit Repository</button>\n"
    "    <button class=\"tab\" onclick=\"showTab('verify',this)\">Verify Receipt</button>\n"
    "    <button class=\"tab\" onclick=\"showTab('explain',this)\">Explain Ladder</button>\n  </div>\n"
    "  <section id=\"tab-audit\" class=\"card\">\n    <h2>Run Multi-Kernel Verification Audit</h2>\n"
    "    <div class=\"grid\">\n"
    "      <div><label>Lean 4 Repository Path</label><input id=\"a-repo\" type=\"text\" placeholder=\"/home/user/tarski_stress\"></div>\n"
    "      <div><label>Target Theorem</label><input id=\"a-target\" type=\"text\" placeholder=\"TarskiStress.verified_path_energy_exists\"></div>\n"
    "      <div><label>Spec Registry JSON (Optional)</label><input id=\"a-spec\" type=\"text\" placeholder=\"/tmp/stress_specs.json\"></div>\n"
    "    </div>\n    <div class=\"checks\">\n"
    "      <label><input id=\"a-skip\" type=\"checkbox\" checked> Skip lake build (--skip-build)</label>\n"
    "      <label><input id=\"a-fast\" type=\"checkbox\" checked> Fast parallel consensus (--fast --jobs 4)</label>\n    </div>\n"
    "    <div style=\"display:flex;gap:10px;align-items:center\">\n"
    "      <button class=\"btn primary\" onclick=\"runAudit()\">Run Audit</button>\n"
    "      <a id=\"a-report-link\" class=\"btn ghost hidden\" href=\"/api/last-report\" target=\"_blank\">Open Editorial HTML Report</a>\n    </div>\n"
    "    <div id=\"a-status\" style=\"margin:14px 0\"></div>\n    <pre id=\"a-out\" class=\"hidden\"></pre>\n  </section>\n",

    "  <section id=\"tab-verify\" class=\"card hidden\">\n    <h2>Verify Ed25519 Signed Receipt</h2>\n"
    "    <label>Receipt File Path</label>\n"
    "    <input id=\"v-path\" type=\"text\" placeholder=\"/tmp/cone.receipt.json\" style=\"margin-bottom:14px\">\n"
    "    <button class=\"btn primary\" onclick=\"runVerify()\">Verify Signature</button>\n"
    "    <div id=\"v-status\" style=\"margin:14px 0\"></div>\n    <pre id=\"v-out\" class=\"hidden\"></pre>\n  </section>\n"
    "  <section id=\"tab-explain\" class=\"card hidden\">\n    <h2>Proof Ladder Explainer (UNVERIFIED_AI_EXPLANATION)</h2>\n"
    "    <div class=\"grid\">\n"
    "      <div><label>Ladder JSON Path</label><input id=\"e-path\" type=\"text\" placeholder=\"/tmp/cone.ladder.json\"></div>\n"
    "      <div><label>Gemini Model</label><input id=\"e-model\" type=\"text\" value=\"gemini-2.5-flash\"></div>\n    </div>\n"
    "    <div class=\"checks\">\n"
    "      <label><input id=\"e-skel\" type=\"checkbox\" checked> Offline Skeleton Mode (--skeleton)</label>\n    </div>\n"
    "    <button class=\"btn primary\" onclick=\"runExplain()\">Generate Explanations</button>\n"
    "    <div id=\"e-status\" style=\"margin:14px 0\"></div>\n    <pre id=\"e-out\" class=\"hidden\"></pre>\n  </section>\n</main>\n"
    "<script>\n"
    "function toggleTheme(){const h=document.documentElement;h.setAttribute('data-theme',h.getAttribute('data-theme')==='dark'?'light':'dark');}\n"
    "function showTab(id,el){document.querySelectorAll('main section').forEach(s=>s.classList.add('hidden'));document.getElementById('tab-'+id).classList.remove('hidden');document.querySelectorAll('.tab').forEach(t=>t.classList.remove('active'));el.classList.add('active');}\n"
    "async function runAudit(){const st=document.getElementById('a-status'),out=document.getElementById('a-out'),lnk=document.getElementById('a-report-link');st.textContent='Running C17 core + parallel kernels...';out.classList.add('hidden');lnk.classList.add('hidden');const r=await fetch('/api/audit',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({repo_path:document.getElementById('a-repo').value,target:document.getElementById('a-target').value,spec_path:document.getElementById('a-spec').value,skip_build:document.getElementById('a-skip').checked,fast:document.getElementById('a-fast').checked})});const d=await r.json();const ok=d.receipt&&d.receipt.verdict==='VERIFIED';st.innerHTML='<span class=\"pill '+(ok?'ok':'bad')+'\">'+(d.receipt?d.receipt.verdict:(d.error||'ERROR'))+'</span>';if(d.has_html)lnk.classList.remove('hidden');out.textContent=JSON.stringify(d.receipt||d,null,2);out.classList.remove('hidden');}\n"
    "async function runVerify(){const st=document.getElementById('v-status'),out=document.getElementById('v-out');const r=await fetch('/api/verify',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({receipt_path:document.getElementById('v-path').value})});const d=await r.json();st.innerHTML='<span class=\"pill '+(d.valid?'ok':'bad')+'\">'+(d.valid?'VALID SIGNATURE':'INVALID')+'</span> '+(d.reason||'');out.textContent=JSON.stringify(d,null,2);out.classList.remove('hidden');}\n"
    "async function runExplain(){const st=document.getElementById('e-status'),out=document.getElementById('e-out');st.textContent='Generating explanations...';const r=await fetch('/api/explain',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({ladder_path:document.getElementById('e-path').value,model:document.getElementById('e-model').value,skeleton:document.getElementById('e-skel').checked})});const d=await r.json();st.innerHTML='<span class=\"pill\">'+(d.trust_tag||'UNVERIFIED_AI_EXPLANATION')+'</span>';out.textContent=JSON.stringify(d,null,2);out.classList.remove('hidden');}\n"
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
    res->body = dup_str_n(json, strlen(json));
    res->body_len = res->body ? strlen(res->body) : 0u;
}

static void handle_api_verify(const TarskiHttpRequest *req, TarskiHttpResponse *res) {
    char rpath[512];
    if (!extract_json_str(req->body, req->body_len, "receipt_path", rpath, sizeof(rpath)) || rpath[0] == '\0') {
        set_json_resp(res, 400, "Bad Request", "{\"valid\":false,\"error\":\"receipt_path is required\"}\n");
        return;
    }

    char pk[65], verdict[64], reason[256];
    bool ok = tarski_receipt_verify_file(rpath, pk, verdict, reason);

    char esc_reason[512], esc_verdict[128];
    json_escape_into(reason, esc_reason, sizeof(esc_reason));
    json_escape_into(verdict, esc_verdict, sizeof(esc_verdict));

    char buf[1024];
    snprintf(buf, sizeof(buf),
             "{\"valid\":%s,\"verdict\":\"%s\",\"public_key\":\"%s\",\"reason\":\"%s\"}\n",
             ok ? "true" : "false", esc_verdict, pk, esc_reason);
    set_json_resp(res, 200, "OK", buf);
}

static void handle_api_explain(const TarskiHttpRequest *req, TarskiHttpResponse *res) {
    char lpath[512];
    char model[128] = "gemini-2.5-flash";
    if (!extract_json_str(req->body, req->body_len, "ladder_path", lpath, sizeof(lpath)) || lpath[0] == '\0') {
        set_json_resp(res, 400, "Bad Request", "{\"error\":\"ladder_path is required\"}\n");
        return;
    }
    char mtmp[128];
    if (extract_json_str(req->body, req->body_len, "model", mtmp, sizeof(mtmp)) && mtmp[0] != '\0') {
        snprintf(model, sizeof(model), "%s", mtmp);
    }
    bool skeleton = extract_json_bool(req->body, req->body_len, "skeleton", true);

    char out_path[256];
    snprintf(out_path, sizeof(out_path), "/tmp/tarski_studio_explain_%ld.json", (long)getpid());

    TarskiExplainConfig ecfg;
    memset(&ecfg, 0, sizeof(ecfg));
    ecfg.external_cmd = getenv("TARSKI_EXPLAIN_CMD");
    ecfg.gemini_api_key = getenv("GEMINI_API_KEY");
    ecfg.model = model;
    ecfg.skeleton_only = skeleton;

    if (!tarski_explain_generate_ex(lpath, out_path, &ecfg)) {
        set_json_resp(res, 500, "Internal Server Error", "{\"error\":\"failed to generate explanations\"}\n");
        return;
    }

    size_t len = 0u;
    char *json = read_file_all(out_path, &len);
    (void)unlink(out_path);
    if (!json) {
        set_json_resp(res, 500, "Internal Server Error", "{\"error\":\"failed to read generated explanations\"}\n");
        return;
    }
    res->status_code = 200;
    res->status_text = "OK";
    res->content_type = "application/json; charset=utf-8";
    res->body = json;
    res->body_len = len;
}

static void handle_api_audit(const TarskiHttpRequest *req, TarskiHttpResponse *res) {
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

    char receipt_path[256], ladder_path[256], html_path[256], badge_path[256];
    snprintf(receipt_path, sizeof(receipt_path), "/tmp/tarski_studio_%ld.receipt.json", (long)getpid());
    snprintf(ladder_path, sizeof(ladder_path), "/tmp/tarski_studio_%ld.ladder.json", (long)getpid());
    snprintf(html_path, sizeof(html_path), "/tmp/tarski_studio_%ld.html", (long)getpid());
    snprintf(badge_path, sizeof(badge_path), "/tmp/tarski_studio_%ld.badge.svg", (long)getpid());

    const char *argv[24];
    size_t argc = 0u;
    argv[argc++] = exe_path;
    argv[argc++] = "audit";
    argv[argc++] = repo;
    argv[argc++] = "--target";
    argv[argc++] = target;
    argv[argc++] = "--jobs";
    argv[argc++] = "4";
    argv[argc++] = "--receipt";
    argv[argc++] = receipt_path;
    argv[argc++] = "--ladder";
    argv[argc++] = ladder_path;
    argv[argc++] = "--html";
    argv[argc++] = html_path;
    argv[argc++] = "--badge";
    argv[argc++] = badge_path;
    if (skip_build) argv[argc++] = "--skip-build";
    if (fast_mode) argv[argc++] = "--fast";
    if (spec[0] != '\0') {
        argv[argc++] = "--spec";
        argv[argc++] = spec;
    }
    argv[argc] = NULL;

    pid_t pid = fork();
    if (pid < 0) {
        set_json_resp(res, 500, "Internal Server Error", "{\"error\":\"fork failed\"}\n");
        return;
    }
    if (pid == 0) {
        char *const *mut_argv = (char *const *)(uintptr_t)argv;
        execv(exe_path, mut_argv);
        _exit(127);
    }

    int wstatus = 0;
    while (waitpid(pid, &wstatus, 0) < 0) {
        if (errno != EINTR) break;
    }
    int exit_code = WIFEXITED(wstatus) ? WEXITSTATUS(wstatus) : -1;

    size_t rlen = 0u;
    char *rjson = read_file_all(receipt_path, &rlen);
    bool has_html = (access(html_path, R_OK) == 0);

    if (!rjson) {
        char err[160];
        snprintf(err, sizeof(err), "{\"error\":\"audit failed to produce receipt\",\"exit_code\":%d}\n", exit_code);
        set_json_resp(res, 500, "Internal Server Error", err);
        return;
    }

    size_t out_cap = rlen + 256u;
    char *out = (char *)malloc(out_cap);
    if (!out) {
        free(rjson);
        set_json_resp(res, 500, "Internal Server Error", "{\"error\":\"oom\"}\n");
        return;
    }
    int n = snprintf(out, out_cap,
                     "{\"exit_code\":%d,\"has_html\":%s,\"receipt\":%s}\n",
                     exit_code, has_html ? "true" : "false", rjson);
    free(rjson);
    res->status_code = 200;
    res->status_text = "OK";
    res->content_type = "application/json; charset=utf-8";
    res->body = out;
    res->body_len = (n > 0) ? (size_t)n : 0u;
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
        res->body = build_studio_html(&res->body_len);
        return;
    }
    if (strcmp(req->method, "GET") == 0 && strcmp(req->path, "/api/health") == 0) {
        set_json_resp(res, 200, "OK", "{\"status\":\"ok\",\"version\":\"1.1.0\",\"service\":\"tarski-studio\"}\n");
        return;
    }
    if (strcmp(req->method, "GET") == 0 && strcmp(req->path, "/api/last-report") == 0) {
        char html_path[256];
        snprintf(html_path, sizeof(html_path), "/tmp/tarski_studio_%ld.html", (long)getpid());
        size_t hlen = 0u;
        char *html = read_file_all(html_path, &hlen);
        if (!html) {
            set_json_resp(res, 404, "Not Found", "{\"error\":\"no audit report generated yet\"}\n");
            return;
        }
        res->status_code = 200;
        res->status_text = "OK";
        res->content_type = "text/html; charset=utf-8";
        res->body = html;
        res->body_len = hlen;
        return;
    }
    if (strcmp(req->method, "POST") == 0 && strcmp(req->path, "/api/verify") == 0) {
        handle_api_verify(req, res);
        return;
    }
    if (strcmp(req->method, "POST") == 0 && strcmp(req->path, "/api/explain") == 0) {
        handle_api_explain(req, res);
        return;
    }
    if (strcmp(req->method, "POST") == 0 && strcmp(req->path, "/api/audit") == 0) {
        handle_api_audit(req, res);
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

    printf("============================================================\n");
    printf("TARSKI v1.1.0 VERIFICATION STUDIO\n");
    printf("============================================================\n");
    printf("  Listening : http://%s:%u/\n", bind_host, (unsigned int)port);
    printf("  Endpoints : GET /, GET /api/health, POST /api/audit,\n");
    printf("              POST /api/verify, POST /api/explain\n");
    printf("  Press Ctrl+C to stop.\n");
    printf("============================================================\n");
    fflush(stdout);

    while (!g_stop_server) {
        int cfd = accept(srv, NULL, NULL);
        if (cfd < 0) {
            if (errno == EINTR) continue;
            break;
        }

        const size_t max_buf = 65535u;
        char req_buf[65536];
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

            char hdr[512];
            int hlen = snprintf(hdr, sizeof(hdr),
                "HTTP/1.1 %d %s\r\n"
                "Content-Type: %s\r\n"
                "Content-Length: %zu\r\n"
                "Access-Control-Allow-Origin: *\r\n"
                "Access-Control-Allow-Headers: Content-Type\r\n"
                "Connection: close\r\n\r\n",
                resp.status_code,
                resp.status_text ? resp.status_text : "OK",
                resp.content_type ? resp.content_type : "text/plain",
                resp.body_len);
            if (hlen > 0) write_all(cfd, hdr, (size_t)hlen);
            if (resp.body && resp.body_len > 0u) write_all(cfd, resp.body, resp.body_len);
            free(resp.body);
        }
        close(cfd);
    }

    close(srv);
    return 0;
}