#define _POSIX_C_SOURCE 200809L

#include "ledger/html_report.h"
#include "build/web_assets.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void write_html_escaped(FILE *fp, const char *s) {
    if (!s) return;
    for (const unsigned char *p = (const unsigned char *)s; *p != '\0'; ++p) {
        switch (*p) {
            case '&':  fputs("&amp;", fp);  break;
            case '<':  fputs("&lt;", fp);   break;
            case '>':  fputs("&gt;", fp);   break;
            case '"':  fputs("&quot;", fp); break;
            case '\'': fputs("&#39;", fp);  break;
            default:   fputc((int)*p, fp);  break;
        }
    }
}

static void write_js_json_str(FILE *fp, const char *s) {
    fputc('"', fp);
    if (s) {
        for (const unsigned char *p = (const unsigned char *)s; *p != '\0'; ++p) {
            unsigned char ch = *p;
            switch (ch) {
                case '"':  fputs("\\\"", fp); break;
                case '\\': fputs("\\\\", fp); break;
                case '\b': fputs("\\b", fp);  break;
                case '\f': fputs("\\f", fp);  break;
                case '\n': fputs("\\n", fp);  break;
                case '\r': fputs("\\r", fp);  break;
                case '\t': fputs("\\t", fp);  break;
                case '<':  fputs("\\u003c", fp); break;
                case '>':  fputs("\\u003e", fp); break;
                default:
                    if (ch < 0x20u) fprintf(fp, "\\u%04x", (unsigned int)ch);
                    else fputc((int)ch, fp);
                    break;
            }
        }
    }
    fputc('"', fp);
}

static void write_hash_pill(FILE *fp, const char *label, const char *hex) {
    if (!hex || hex[0] == '\0') return;
    char short_hex[20];
    size_t len = strlen(hex);
    if (len > 14u) {
        snprintf(short_hex, sizeof(short_hex), "%.8s\xE2\x80\xA6%.4s", hex, hex + len - 4u);
    } else {
        snprintf(short_hex, sizeof(short_hex), "%s", hex);
    }
    fputs("<button class=\"hash-pill\" title=\"Click to copy full hash\" onclick=\"copyHash(this,", fp);
    write_js_json_str(fp, hex);
    fputs(")\"><span class=\"hp-k\">", fp);
    write_html_escaped(fp, label);
    fputs("</span><span class=\"hp-v\">", fp);
    write_html_escaped(fp, short_hex);
    fputs("</span></button>", fp);
}

static void write_embedded_receipt_script(FILE *fp, const TarskiReceiptInput *in) {
    if (!fp || !in) return;
    char tmp_path[128];
    snprintf(tmp_path, sizeof(tmp_path), "/tmp/tarski_embed_rec_%ld.json", (long)getpid());
    if (!tarski_receipt_write_json(in, tmp_path)) return;
    FILE *rf = fopen(tmp_path, "rb");
    if (!rf) {
        (void)unlink(tmp_path);
        return;
    }
    if (fseek(rf, 0, SEEK_END) != 0) {
        fclose(rf);
        (void)unlink(tmp_path);
        return;
    }
    long rsz = ftell(rf);
    if (rsz <= 0 || rsz > 4L * 1024L * 1024L) {
        fclose(rf);
        (void)unlink(tmp_path);
        return;
    }
    rewind(rf);
    fputs("<script id=\"tarski-receipt-json\" type=\"application/json\">\n", fp);
    int prev = 0;
    int ch;
    while ((ch = fgetc(rf)) != EOF) {
        if (prev == '<' && ch == '/') {
            fputc('\\', fp);
            fputc('/', fp);
        } else {
            fputc(ch, fp);
        }
        prev = ch;
    }
    fputs("\n</script>\n", fp);
    fclose(rf);
    (void)unlink(tmp_path);
}

bool tarski_report_write_html(const TarskiReceiptInput *in, const char *out_path) {
    if (!in || !in->dag || !in->audit || !out_path) return false;

    FILE *fp = fopen(out_path, "wb");
    if (!fp) return false;

    TarskiVerdict verdict = tarski_compute_verdict(in->gauntlet, in->audit, in->spec);
    const char *vstr = tarski_verdict_str(verdict);
    const char *vcls = (verdict == TARSKI_VERDICT_VERIFIED) ? "ok"
                     : (verdict == TARSKI_VERDICT_AUDIT_ONLY) ? "warn" : "bad";
    const char *target = in->target_theorem ? in->target_theorem : "(unknown)";
    const char *tsig = (in->sigs && in->audit->target_found)
        ? tarski_sig_get(in->sigs, in->audit->target_node)
        : NULL;

    fputs(
        "<!DOCTYPE html>\n<html lang=\"en\" data-theme=\"light\">\n<head>\n"
        "<meta charset=\"UTF-8\">\n<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">\n"
        "<title>TARSKI Audit Report — ", fp);
    write_html_escaped(fp, target);
    fputs(
        "</title>\n<style>\n"
        ":root{--bg:#F8F6F1;--surface:#FFFFFF;--border:#E6E2D8;--ink:#1C1917;--muted:#57534E;"
        "--crimson:#C80815;--emerald:#15803D;--amber:#B45309;--code-bg:#F2EFE9;--shadow:0 1px 3px rgba(28,25,23,0.05);}\n"
        "[data-theme=dark]{--bg:#141312;--surface:#1C1B19;--border:#2E2C28;--ink:#F5F2EB;--muted:#A8A29E;"
        "--crimson:#E11D2E;--emerald:#22C55E;--amber:#F59E0B;--code-bg:#252320;--shadow:0 1px 3px rgba(0,0,0,0.4);}\n"
        "*{box-sizing:border-box;margin:0;padding:0;}\n"
        "body{font-family:-apple-system,BlinkMacSystemFont,'Segoe UI',Roboto,sans-serif;background:var(--bg);color:var(--ink);line-height:1.55;}\n"
        "header{background:var(--surface);border-bottom:1px solid var(--border);padding:16px 32px;display:flex;align-items:center;justify-content:space-between;position:sticky;top:0;z-index:20;gap:12px;flex-wrap:wrap;}\n"
        ".brand{display:flex;align-items:center;gap:14px;}\n"
        ".brand-sub{font-size:12px;color:var(--muted);letter-spacing:0.06em;text-transform:uppercase;}\n"
        ".hdr-right{display:flex;align-items:center;gap:10px;flex-wrap:wrap;}\n"
        ".pill{display:inline-flex;align-items:center;gap:6px;padding:4px 11px;border-radius:999px;font-size:11.5px;font-weight:700;letter-spacing:0.05em;text-transform:uppercase;}\n"
        ".pill.ok{background:rgba(21,128,61,0.12);color:var(--emerald);}\n"
        ".pill.warn{background:rgba(180,83,9,0.13);color:var(--amber);}\n"
        ".pill.bad{background:rgba(200,8,21,0.12);color:var(--crimson);}\n"
        ".btn{background:transparent;color:var(--ink);border:1px solid var(--border);padding:7px 13px;border-radius:6px;font-size:12.5px;font-weight:600;cursor:pointer;text-decoration:none;display:inline-flex;align-items:center;}\n"
        ".btn:hover{border-color:var(--muted);}\n", fp);

    fputs(
        "main{max-width:1180px;margin:28px auto;padding:0 24px 80px;}\n"
        ".hero{background:var(--surface);border:1px solid var(--border);border-radius:10px;padding:26px 28px;margin-bottom:22px;box-shadow:var(--shadow);}\n"
        ".hero-kicker{font-size:11.5px;font-weight:700;letter-spacing:0.08em;text-transform:uppercase;color:var(--muted);margin-bottom:6px;}\n"
        ".hero h1{font-family:Georgia,'Times New Roman',serif;font-size:26px;font-weight:600;letter-spacing:-0.01em;margin-bottom:14px;word-break:break-word;}\n"
        ".sig-box{background:var(--code-bg);border:1px solid var(--border);border-radius:7px;padding:14px 16px;font-family:ui-monospace,SFMono-Regular,Menlo,Consolas,monospace;font-size:13.5px;overflow-x:auto;margin-bottom:16px;}\n"
        ".hash-row{display:flex;flex-wrap:wrap;gap:8px;}\n"
        ".hash-pill{display:inline-flex;align-items:center;gap:7px;background:var(--bg);border:1px solid var(--border);border-radius:6px;padding:5px 10px;cursor:pointer;font-size:12px;color:var(--ink);}\n"
        ".hash-pill:hover{border-color:var(--muted);}\n"
        ".hp-k{color:var(--muted);font-weight:600;font-size:11px;text-transform:uppercase;letter-spacing:0.04em;}\n"
        ".hp-v{font-family:ui-monospace,monospace;font-size:12px;}\n"
        ".kpis{display:grid;grid-template-columns:repeat(auto-fit,minmax(210px,1fr));gap:14px;margin-bottom:24px;}\n"
        ".kpi{background:var(--surface);border:1px solid var(--border);border-radius:8px;padding:16px 18px;box-shadow:var(--shadow);}\n"
        ".kpi-label{font-size:11.5px;font-weight:600;text-transform:uppercase;letter-spacing:0.05em;color:var(--muted);margin-bottom:6px;}\n"
        ".kpi-val{font-family:Georgia,'Times New Roman',serif;font-size:24px;font-weight:600;}\n"
        ".kpi-sub{font-size:12px;color:var(--muted);margin-top:3px;}\n", fp);

    fputs(
        ".tabs{display:flex;gap:6px;border-bottom:1px solid var(--border);margin-bottom:22px;overflow-x:auto;}\n"
        ".tab{padding:11px 16px;background:none;border:none;border-bottom:2px solid transparent;color:var(--muted);font-size:13.5px;font-weight:600;cursor:pointer;white-space:nowrap;}\n"
        ".tab.active{color:var(--ink);border-bottom-color:var(--crimson);}\n"
        ".card{background:var(--surface);border:1px solid var(--border);border-radius:9px;padding:22px 24px;margin-bottom:18px;box-shadow:var(--shadow);}\n"
        ".card h2{font-family:Georgia,'Times New Roman',serif;font-size:19px;font-weight:600;margin-bottom:14px;}\n"
        "table{width:100%;border-collapse:collapse;font-size:13px;}\n"
        "th{text-align:left;font-size:11px;font-weight:700;text-transform:uppercase;letter-spacing:0.05em;color:var(--muted);padding:9px 10px;border-bottom:1px solid var(--border);}\n"
        "td{padding:10px;border-bottom:1px solid var(--border);vertical-align:top;}\n"
        "tr:last-child td{border-bottom:none;}\n"
        ".mono{font-family:ui-monospace,SFMono-Regular,Menlo,Consolas,monospace;font-size:12.5px;}\n"
        ".chip-row{display:flex;flex-wrap:wrap;gap:7px;}\n"
        ".chip{background:var(--code-bg);border:1px solid var(--border);border-radius:5px;padding:3px 9px;font-family:ui-monospace,monospace;font-size:12px;}\n"
        ".chip.bad{border-color:var(--crimson);color:var(--crimson);}\n"
        , fp);
    fputs(
        ".rej-diag{margin:18px 0 22px;border:1px solid var(--border);border-top:3px solid var(--crimson);background:var(--surface);padding:18px 20px;}\n"
        ".rej-hdr{display:flex;align-items:center;gap:10px;flex-wrap:wrap;margin-bottom:10px;}\n"
        ".rej-stamp{padding:3px 9px;border:1.5px solid var(--crimson);color:var(--crimson);font-size:10.5px;font-weight:800;letter-spacing:0.14em;text-transform:uppercase;}\n"
        ".rej-title{font-size:14px;font-weight:700;color:var(--ink);}\n"
        ".rej-desc{font-size:13px;color:var(--ink);line-height:1.55;margin-bottom:12px;}\n"
        ".rej-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(220px,1fr));gap:10px;margin-bottom:12px;}\n"
        ".rej-box{border:1px solid var(--border);background:var(--bg);padding:10px 12px;}\n"
        ".rej-k{font-size:10px;font-weight:700;letter-spacing:0.12em;text-transform:uppercase;color:var(--muted);margin-bottom:4px;}\n"
        ".rej-v{font-family:ui-monospace,monospace;font-size:12px;font-weight:600;color:var(--ink);word-break:break-word;}\n"
        ".rej-log{background:var(--code-bg);border:1px solid var(--border);padding:10px 12px;font-family:ui-monospace,monospace;font-size:11.5px;line-height:1.45;white-space:pre-wrap;max-height:180px;overflow:auto;color:var(--ink);}\n"
        ".dag-stage{display:flex;flex-direction:column;background:var(--surface);}\n"
        ".dag-stage.fs,.dag-stage:fullscreen{position:fixed;inset:0;z-index:9999;width:100vw;height:100vh;padding:16px;background:var(--bg);}\n"
        ".dag-stage.fs .dag-wrap,.dag-stage:fullscreen .dag-wrap{flex:1;height:auto;min-height:0;}\n"
        ".dag-toolbar{display:flex;gap:8px;align-items:center;margin-bottom:10px;flex-wrap:wrap;}\n"
        ".dag-toolbar input{flex:1;min-width:180px;padding:7px 10px;border:1px solid var(--border);border-radius:2px;background:var(--bg);color:var(--ink);font-family:ui-monospace,monospace;font-size:12px;}\n"
        ".dag-btn{padding:6px 10px;border:1px solid var(--border);border-radius:2px;background:var(--bg);color:var(--ink);font-size:11px;font-weight:700;letter-spacing:0.06em;text-transform:uppercase;cursor:pointer;white-space:nowrap;}\n"
        ".dag-btn:hover{border-color:var(--ink);}\n"
        ".dag-btn.active{background:var(--ink);color:var(--bg);border-color:var(--ink);}\n"
        ".dag-btn.fs-btn{border-color:var(--crimson);color:var(--crimson);}\n"
        ".dag-wrap{position:relative;border:1px solid var(--border);border-radius:0;background:#050507;overflow:hidden;height:600px;}\n"
        ".dag-wrap canvas{position:absolute;inset:0;display:block;}\n"
        ".dag-ign-bar{display:flex;align-items:center;gap:10px;margin-bottom:10px;padding:7px 10px;border:1px solid var(--border);background:var(--bg);flex-wrap:wrap;font-size:11.5px;}\n"
        ".dag-ign-bar input[type=range]{accent-color:var(--crimson);cursor:pointer;}\n"
        "", fp);
    fputs(
        ".viz-shell{border:1px solid var(--border);background:#050507;color:#e2e8f0;}\n"
        ".viz-hdr{display:flex;justify-content:space-between;align-items:flex-start;gap:12px;padding:16px 18px;border-bottom:1px solid rgba(148,163,184,0.16);flex-wrap:wrap;}\n"
        ".viz-badge{display:inline-block;font-family:ui-monospace,monospace;font-size:10px;font-weight:700;letter-spacing:0.1em;text-transform:uppercase;color:#f59e0b;border:1px solid rgba(245,158,11,0.45);padding:3px 8px;margin-bottom:8px;}\n"
        ".viz-title{margin:0 0 4px 0;font-size:18px;color:#f8fafc;}\n"
        ".viz-sub{margin:0;font-size:12.5px;color:#94a3b8;max-width:680px;}\n"
        ".viz-actions{display:flex;gap:8px;}\n"
        ".viz-body{display:grid;grid-template-columns:1fr 290px;min-height:480px;}\n"
        "@media(max-width:860px){.viz-body{grid-template-columns:1fr;}}\n"
        ".viz-stage{position:relative;min-height:460px;background:#050507;overflow:hidden;}\n"
        ".viz-canvas{display:block;width:100%;height:100%;cursor:grab;}\n"
        ".viz-hud{position:absolute;left:12px;right:12px;bottom:12px;display:flex;flex-wrap:wrap;gap:14px;padding:8px 12px;background:rgba(5,5,7,0.84);border:1px solid rgba(148,163,184,0.22);font-family:ui-monospace,monospace;font-size:11.5px;color:#cbd5e1;pointer-events:none;}\n"
        ".viz-panel{padding:14px 16px;border-left:1px solid rgba(148,163,184,0.16);background:#090a0f;display:flex;flex-direction:column;gap:12px;}\n"
        ".viz-panel.collapsed{display:none;}\n"
        ".viz-ctrl{display:flex;flex-direction:column;gap:4px;font-size:12px;color:#cbd5e1;}\n"
        ".viz-ctrl-top{display:flex;justify-content:space-between;}\n"
        ".viz-ctrl input[type=range]{width:100%;accent-color:#e11d48;}\n"
        ".viz-note{font-size:11.5px;line-height:1.5;color:#94a3b8;border-top:1px solid rgba(148,163,184,0.14);padding-top:10px;}\n"
        ".dag-hud{position:absolute;right:10px;bottom:10px;display:flex;gap:10px;align-items:center;padding:5px 10px;border:1px solid var(--border);background:var(--surface);font-family:ui-monospace,monospace;font-size:11px;color:var(--muted);pointer-events:none;font-variant-numeric:tabular-nums;}\n"
        ".dag-tip{position:absolute;pointer-events:none;z-index:15;max-width:300px;padding:8px 10px;border:1px solid var(--border);border-left:3px solid var(--crimson);background:var(--surface);color:var(--ink);font-size:11.5px;display:none;}\n"
        ".ins-deps{display:flex;flex-wrap:wrap;gap:6px;margin:6px 0 12px;}\n"
        ".ins-dep{padding:3px 7px;border:1px solid var(--border);border-radius:2px;background:var(--bg);color:var(--ink);font-family:ui-monospace,monospace;font-size:11px;cursor:pointer;}\n"
        ".ins-dep:hover{border-color:var(--crimson);color:var(--crimson);}\n"
        "canvas{width:100%;height:100%;display:block;cursor:grab;}\n"
        "canvas:active{cursor:grabbing;}\n", fp);

    fputs(
        ".inspector{position:fixed;top:0;right:-420px;width:400px;max-width:92vw;height:100vh;background:var(--surface);border-left:1px solid var(--border);padding:22px;overflow-y:auto;z-index:10010;transition:right 0.2s ease;box-shadow:-6px 0 24px rgba(0,0,0,0.08);}\n"
        ".inspector.open{right:0;}\n"
        ".ins-hdr{display:flex;justify-content:space-between;align-items:center;margin-bottom:14px;}\n"
        ".ins-hdr h3{font-family:Georgia,serif;font-size:17px;word-break:break-word;}\n"
        ".ai-box{border:1px solid var(--amber);background:rgba(180,83,9,0.06);border-radius:7px;padding:14px 16px;margin:12px 0;}\n"
        ".ai-tag{font-size:10.5px;font-weight:700;letter-spacing:0.06em;color:var(--amber);text-transform:uppercase;margin-bottom:6px;}\n"
        ".ai-prose{font-family:Georgia,'Times New Roman',serif;font-size:14.5px;line-height:1.65;white-space:pre-line;}\n"
        ".step-card{border:1px solid var(--border);border-radius:8px;padding:15px 18px;margin-bottom:12px;background:var(--bg);}\n"
        ".step-top{display:flex;align-items:center;justify-content:space-between;gap:10px;margin-bottom:8px;flex-wrap:wrap;}\n"
        ".tier-badge{font-size:11px;font-weight:700;text-transform:uppercase;letter-spacing:0.05em;padding:2px 8px;border-radius:4px;background:var(--surface);border:1px solid var(--border);color:var(--muted);}\n"
        ".bar-track{display:flex;height:10px;border-radius:6px;overflow:hidden;background:var(--code-bg);margin:10px 0 16px;}\n"
        ".hidden{display:none;}\n"
        "</style>\n</head>\n<body>\n", fp);

    fputs(
        "<header>\n  <div class=\"brand\">\n"
        "    <svg width=\"146\" height=\"24\" viewBox=\"0 0 146 24\" aria-label=\"TARSKI\" fill=\"#C80815\">\n"
        "      <path d=\"M0 2 H22 V5.1 H12.6 V22 H9.4 V5.1 H0 Z\"/>\n"
        "      <path d=\"M36 1.5 L47.5 22 H43.8 L36 7.8 L28.2 22 H24.5 Z\"/>\n"
        "      <path d=\"M54 2 H57.2 V22 H54 Z M57.2 2 H66.2 C71.6 2 74.6 4.7 74.6 8.6 C74.6 12.1 72 14.5 67.4 14.9 L75 22 H70.6 L60.2 12.2 H66 C69.4 12.2 71.3 10.8 71.3 8.6 C71.3 6.3 69.4 5.1 66 5.1 H57.2 Z\"/>\n"
        "      <path d=\"M86.8 2 H101.5 V5.1 H87.2 C84.7 5.1 83.4 6.2 83.4 7.8 C83.4 9.5 84.7 10.4 87.2 10.4 H95.6 C100.3 10.4 102.9 12.7 102.9 16.2 C102.9 19.7 100.1 22 95.4 22 H80.5 V18.9 H95 C97.9 18.9 99.6 17.8 99.6 16.1 C99.6 14.4 97.9 13.5 95 13.5 H86.8 C82.5 13.5 80.1 11.2 80.1 7.8 C80.1 4.4 82.6 2 86.8 2 Z\"/>\n"
        "      <path d=\"M110 2 H113.2 V22 H110 Z M128.5 2 L117.2 12 L129 22 H124.2 L113.8 12.7 V11.3 L123.9 2 Z\"/>\n"
        "      <path d=\"M136 2 H139.2 V22 H136 Z\"/>\n"
        "    </svg>\n"
        "    <span class=\"brand-sub\">Formal Verification Audit &middot; v1.0</span>\n  </div>\n"
        "  <div class=\"hdr-right\">\n"
        "    <span class=\"pill ", fp);
    fputs(vcls, fp);
    fputs("\">", fp);
    write_html_escaped(fp, vstr);
    fputs(
        "</span>\n"
        "    <button class=\"btn\" type=\"button\" onclick=\"downloadReceipt()\">Download Receipt (.json)</button>\n"
        "    <a class=\"btn\" href=\"/\" onclick=\"if(window.opener&&!window.opener.closed){window.opener.focus();window.close();return false;}\">&larr; Studio</a>\n"
        "    <button class=\"btn\" onclick=\"location.reload()\">Refresh</button>\n"
        "    <button class=\"btn\" onclick=\"toggleTheme()\">Toggle Theme</button>\n"
        "  </div>\n</header>\n<main>\n", fp);

    fputs("<section class=\"hero\">\n  <div class=\"hero-kicker\">Audited Target Theorem</div>\n  <h1>", fp);
    write_html_escaped(fp, target);
    fputs("</h1>\n  <div class=\"sig-box\">", fp);
    write_html_escaped(fp, (tsig && tsig[0]) ? tsig : "(signature unavailable)");
    fputs("</div>\n  <div class=\"hash-row\">\n", fp);
    if (in->gauntlet && in->gauntlet->export_hashed) {
        write_hash_pill(fp, "Export SHA-256", in->gauntlet->export_sha256);
    }
    if (in->spec && in->spec->actual_type_sha256[0]) {
        write_hash_pill(fp, "Type AST", in->spec->actual_type_sha256);
    }
    if (in->spec && in->spec->actual_spec_sha256[0]) {
        write_hash_pill(fp, "Spec AST", in->spec->actual_spec_sha256);
    }
    fprintf(fp, "<span class=\"hash-pill\"><span class=\"hp-k\">Ed25519</span><span class=\"hp-v\">%s</span></span>",
            in->signing_seed ? "SIGNED" : "UNSIGNED");
    fputs("\n  </div>\n</section>\n", fp);

    uint32_t kp = in->gauntlet ? in->gauntlet->kernels_passed : 0u;
    uint32_t kf = in->gauntlet ? in->gauntlet->kernels_failed : 0u;
    uint64_t wall = in->gauntlet ? in->gauntlet->wall_ms : 0u;
    fputs("<section class=\"kpis\">\n", fp);
    fprintf(fp,
        "  <div class=\"kpi\"><div class=\"kpi-label\">Kernel Consensus</div>"
        "<div class=\"kpi-val\">%u / %u</div><div class=\"kpi-sub\">Parallel wall: %llu ms</div></div>\n",
        kp, kp + kf, (unsigned long long)wall);
    fprintf(fp,
        "  <div class=\"kpi\"><div class=\"kpi-label\">Load-Bearing DAG</div>"
        "<div class=\"kpi-val\">%u nodes</div><div class=\"kpi-sub\">%u reachable (%u boilerplate pruned)</div></div>\n",
        in->audit->pruned_node_count, in->audit->reachable_total, in->audit->boilerplate_pruned);
    if (in->attribution && in->attribution->computed) {
        fprintf(fp,
            "  <div class=\"kpi\"><div class=\"kpi-label\">Human Attribution</div>"
            "<div class=\"kpi-val\">%u deps</div><div class=\"kpi-sub\">%u direct across %u areas</div></div>\n",
            in->attribution->total_dependencies, in->attribution->direct_dependencies, in->attribution->group_count);
    }
    if (in->ladder) {
        fprintf(fp,
            "  <div class=\"kpi\"><div class=\"kpi-label\">Proof Ladder</div>"
            "<div class=\"kpi-val\">%u steps</div><div class=\"kpi-sub\">T0:%u &middot; T1:%u &middot; T2:%u &middot; T3:%u</div></div>\n",
            in->ladder->step_count,
            in->ladder->tier_counts[TARSKI_TIER_GROUND_FLOOR],
            in->ladder->tier_counts[TARSKI_TIER_BUILDING_BLOCKS],
            in->ladder->tier_counts[TARSKI_TIER_STEPPING_STONES],
            in->ladder->tier_counts[TARSKI_TIER_SUMMIT]);
    }
    fputs("</section>\n", fp);

        /* Mandatory Rejection Diagnostics panel for every non-verified proof */
    if (verdict != TARSKI_VERDICT_VERIFIED && verdict != TARSKI_VERDICT_AUDIT_ONLY) {
        const char *r_title = "Verification Rejected";
        const char *r_desc = "This proof did not pass TARSKI verification.";
        bool lean_passed = false;
        if (in->gauntlet) {
            for (uint32_t ki = 0u; ki < in->gauntlet->kernel_count; ++ki) {
                if (strcmp(in->gauntlet->kernels[ki].name, "leanchecker") == 0 &&
                    in->gauntlet->kernels[ki].status == TARSKI_KERNEL_PASS) {
                    lean_passed = true;
                }
            }
        }
        if (verdict == TARSKI_VERDICT_REJECTED_AXIOM) {
            r_title = "Proof-Side Failure — Unapproved Axiom or Sorry in Target Cone";
            r_desc = "The target theorem's dependency cone uses one or more forbidden axioms outside Lean's standard foundational trio (propext, Classical.choice, Quot.sound).";
        } else if (verdict == TARSKI_VERDICT_REJECTED_KERNEL) {
            r_title = "Kernel Consensus Failure — Independent Typecheckers Disagreed";
            if (lean_passed && in->audit->forbidden_axiom_count == 0u) {
                r_desc = "Zero forbidden axioms or sorry stubs were found, and leanchecker passed. Rejection was triggered because one or more strict independent kernels rejected the exported cone (for example due to native_decide / Lean.ofReduceBool, kernel-subset limits, or toolchain export syntax) rather than a smuggled axiom.";
            } else {
                r_desc = "One or more independent kernels failed, timed out, or errored while typechecking the target cone.";
            }
        } else if (verdict == TARSKI_VERDICT_REJECTED_SPEC) {
            r_title = "Specification Mismatch — Theorem Statement Diverged";
            r_desc = "The exported theorem's type AST hash does not match the registered specification hash.";
        } else if (verdict == TARSKI_VERDICT_REJECTED_TARGET) {
            r_title = "Target Declaration Not Found";
            r_desc = "The requested target theorem was not present in the exported Lean 4 environment.";
        }

        fputs("<section class=\"rej-diag\">\n  <div class=\"rej-hdr\"><span class=\"rej-stamp\">", fp);
        write_html_escaped(fp, tarski_verdict_str(verdict));
        fputs("</span><span class=\"rej-title\">", fp);
        write_html_escaped(fp, r_title);
        fputs("</span></div>\n  <p class=\"rej-desc\">", fp);
        write_html_escaped(fp, r_desc);
        fputs("</p>\n  <div class=\"rej-grid\">\n", fp);

        fputs("    <div class=\"rej-box\"><div class=\"rej-k\">Forbidden Axioms</div><div class=\"rej-v\">", fp);
        if (in->audit->forbidden_axiom_count == 0u) {
            fputs("None detected (0)", fp);
        } else {
            for (uint32_t ai = 0u; ai < in->audit->forbidden_axiom_count; ++ai) {
                if (ai > 0u) fputs(", ", fp);
                write_html_escaped(fp, tarski_dag_node_name(in->dag, in->audit->forbidden_axioms[ai]));
            }
        }
        fputs("</div></div>\n", fp);

        fputs("    <div class=\"rej-box\"><div class=\"rej-k\">Passing Kernels</div><div class=\"rej-v\">", fp);
        bool any_p = false;
        if (in->gauntlet) {
            for (uint32_t ki = 0u; ki < in->gauntlet->kernel_count; ++ki) {
                if (in->gauntlet->kernels[ki].status == TARSKI_KERNEL_PASS) {
                    if (any_p) fputs(", ", fp);
                    write_html_escaped(fp, in->gauntlet->kernels[ki].name);
                    any_p = true;
                }
            }
        }
        if (!any_p) fputs("None", fp);
        fputs("</div></div>\n", fp);

        fputs("    <div class=\"rej-box\"><div class=\"rej-k\">Failing / Timed-Out Kernels</div><div class=\"rej-v\" style=\"color:var(--crimson)\">", fp);
        bool any_f = false;
        if (in->gauntlet) {
            for (uint32_t ki = 0u; ki < in->gauntlet->kernel_count; ++ki) {
                const TarskiKernelReport *kr = &in->gauntlet->kernels[ki];
                if (kr->status == TARSKI_KERNEL_FAIL || kr->status == TARSKI_KERNEL_TIMEOUT || kr->status == TARSKI_KERNEL_ERROR) {
                    if (any_f) fputs(", ", fp);
                    write_html_escaped(fp, kr->name);
                    fprintf(fp, " (%s, exit %d)", tarski_kernel_status_str(kr->status), kr->exit_code);
                    any_f = true;
                }
            }
        }
        if (!any_f) fputs("None", fp);
        fputs("</div></div>\n  </div>\n", fp);

        bool any_snip = false;
        if (in->gauntlet) {
            for (uint32_t ki = 0u; ki < in->gauntlet->kernel_count; ++ki) {
                const TarskiKernelReport *kr = &in->gauntlet->kernels[ki];
                if ((kr->status == TARSKI_KERNEL_FAIL || kr->status == TARSKI_KERNEL_TIMEOUT || kr->status == TARSKI_KERNEL_ERROR) &&
                    kr->output_snippet[0] != '\0') {
                    if (!any_snip) {
                        fputs("  <div class=\"rej-log\">", fp);
                        any_snip = true;
                    } else {
                        fputs("\n", fp);
                    }
                    fprintf(fp, "[%s | exit %d] ", kr->name, kr->exit_code);
                    write_html_escaped(fp, kr->output_snippet);
                }
            }
            if (any_snip) fputs("</div>\n", fp);
        }
        fputs("</section>\n", fp);
    }

    fputs(
        "<div class=\"tabs\">\n"
        "  <button class=\"tab active\" onclick=\"showTab('consensus',this)\">Kernel Consensus &amp; Axioms</button>\n"
        "  <button class=\"tab\" onclick=\"showTab('dag',this)\">Interactive Proof DAG</button>\n"
        "  <button class=\"tab\" onclick=\"showTab('ladder',this)\">First-Principles Ladder</button>\n"
        "  <button class=\"tab\" onclick=\"showTab('attribution',this)\">Human Attribution</button>\n"
        "  <button class=\"tab\" onclick=\"showTab('viz',this)\">Sandbox</button>\n"
        "</div>\n", fp);

    fputs("<section id=\"tab-consensus\">\n  <div class=\"card\">\n    <h2>Multi-Kernel Verification Matrix</h2>\n", fp);
    fputs("    <table><thead><tr><th>Kernel</th><th>Status</th><th>Duration</th><th>Peak RSS</th></tr></thead><tbody>\n", fp);
    if (in->gauntlet && in->gauntlet->kernel_count > 0u) {
        for (uint32_t i = 0u; i < in->gauntlet->kernel_count; ++i) {
            const TarskiKernelReport *kr = &in->gauntlet->kernels[i];
            const char *kcls = (kr->status == TARSKI_KERNEL_PASS) ? "ok"
                             : (kr->status == TARSKI_KERNEL_SKIPPED) ? "warn" : "bad";
            fputs("      <tr><td class=\"mono\">", fp);
            write_html_escaped(fp, kr->name);
            fprintf(fp, "</td><td><span class=\"pill %s\">%s</span></td><td class=\"mono\">%llu ms</td><td class=\"mono\">%.1f MB</td></tr>\n",
                    kcls, tarski_kernel_status_str(kr->status),
                    (unsigned long long)kr->duration_ms,
                    (double)kr->peak_rss_kb / 1024.0);
        }
    } else {
        fputs("      <tr><td colspan=\"4\" style=\"color:var(--muted)\">No external kernels executed.</td></tr>\n", fp);
    }
    fputs("    </tbody></table>\n  </div>\n", fp);

    fputs("  <div class=\"card\">\n    <h2>Axiom Audit &amp; Custom Definitions</h2>\n", fp);
    fputs("    <p style=\"font-size:12px;font-weight:700;color:var(--muted);text-transform:uppercase;margin-bottom:8px\">Allowed Axioms</p>\n    <div class=\"chip-row\" style=\"margin-bottom:16px\">", fp);
    if (in->audit->allowed_axiom_count == 0u) fputs("<span class=\"chip\">(none)</span>", fp);
    for (uint32_t i = 0u; i < in->audit->allowed_axiom_count; ++i) {
        fputs("<span class=\"chip\">", fp);
        write_html_escaped(fp, tarski_dag_node_name(in->dag, in->audit->allowed_axioms[i]));
        fputs("</span>", fp);
    }
    fputs("</div>\n    <p style=\"font-size:12px;font-weight:700;color:var(--muted);text-transform:uppercase;margin-bottom:8px\">Forbidden Axioms</p>\n    <div class=\"chip-row\" style=\"margin-bottom:16px\">", fp);
    if (in->audit->forbidden_axiom_count == 0u) fputs("<span class=\"chip\">(none)</span>", fp);
    for (uint32_t i = 0u; i < in->audit->forbidden_axiom_count; ++i) {
        fputs("<span class=\"chip bad\">", fp);
        write_html_escaped(fp, tarski_dag_node_name(in->dag, in->audit->forbidden_axioms[i]));
        fputs("</span>", fp);
    }
    fputs("</div>\n    <p style=\"font-size:12px;font-weight:700;color:var(--muted);text-transform:uppercase;margin-bottom:8px\">Custom Domain Definitions</p>\n    <div class=\"chip-row\">", fp);
    if (in->audit->custom_def_count == 0u) fputs("<span class=\"chip\">(none)</span>", fp);
    for (uint32_t i = 0u; i < in->audit->custom_def_count; ++i) {
        fputs("<span class=\"chip\">", fp);
        write_html_escaped(fp, tarski_dag_node_name(in->dag, in->audit->custom_defs[i]));
        fputs("</span>", fp);
    }
    fputs("</div>\n  </div>\n</section>\n", fp);

    fputs(
        "<section id=\"tab-dag\" class=\"hidden\">\n  <div class=\"card\">\n"
        "    <div id=\"dag-stage\" class=\"dag-stage\">\n"
        "      <div style=\"display:flex;justify-content:space-between;align-items:baseline;flex-wrap:wrap;gap:8px;margin-bottom:10px\"><h2 style=\"margin:0\">Interactive Proof DAG (Truth Layer &middot; WebGL2)</h2><span style=\"font-size:11.5px;color:var(--muted)\">Hover/Click to spotlight cone &middot; Press / to search &middot; Scroll zoom &middot; F fullscreen</span></div>\n"
        "      <div class=\"dag-toolbar\">\n"
        "        <input id=\"dag-search\" type=\"text\" placeholder=\"Press / to fuzzy-search declarations (Enter to fly-to)...\" oninput=\"drawDag()\" onkeydown=\"if(event.key==='Enter')jumpSearchNode()\">\n"
        "        <button class=\"dag-btn active\" data-kf=\"all\" onclick=\"setDagKind('all',this)\">All</button>\n"
        "        <button class=\"dag-btn\" data-kf=\"thm\" onclick=\"setDagKind('thm',this)\">Theorems</button>\n"
        "        <button class=\"dag-btn\" data-kf=\"def\" onclick=\"setDagKind('def',this)\">Defs</button>\n"
        "        <button class=\"dag-btn\" data-kf=\"ax\" onclick=\"setDagKind('ax',this)\">Axioms</button>\n"
        "        <button class=\"dag-btn\" onclick=\"toggleSpineOnly(this)\">Spine Only</button>\n"
        "        <button class=\"dag-btn\" onclick=\"focusCriticalSpine()\">Focus Spine</button>\n"
        "        <button class=\"dag-btn\" onclick=\"focusTargetNode()\">Target</button>\n"
        "        <button class=\"dag-btn\" onclick=\"zoomDag(1.25)\">+</button>\n"
        "        <button class=\"dag-btn\" onclick=\"zoomDag(0.8)\">&minus;</button>\n"
        "        <button class=\"dag-btn\" onclick=\"resetDagView()\">Reset</button>\n"
        "        <button id=\"dag-fs-btn\" class=\"dag-btn fs-btn\" onclick=\"toggleDagFullscreen()\">Fullscreen</button>\n"
        "      </div>\n"
        "      <div class=\"dag-ign-bar\">\n"
        "        <button id=\"dag-ign-btn\" class=\"dag-btn fs-btn\" onclick=\"toggleIgnition()\">Play Ignition</button>\n"
        "        <input id=\"dag-ign-scrub\" type=\"range\" min=\"0\" max=\"100\" value=\"100\" style=\"flex:1;min-width:120px\" oninput=\"scrubIgnition(this.value)\">\n"
        "        <span id=\"dag-depth-val\" class=\"mono\" style=\"color:var(--muted)\">Depth</span>\n"
        "        <input id=\"dag-depth\" type=\"range\" min=\"0\" max=\"10\" value=\"10\" style=\"width:130px\" oninput=\"setDagDepth(this.value)\">\n"
        "      </div>\n"
        "      <div class=\"dag-wrap\"><canvas id=\"dag-canvas\"></canvas><canvas id=\"dag-hud-canvas\"></canvas><div id=\"dag-tip\" class=\"dag-tip\"></div><div id=\"dag-hud\" class=\"dag-hud\">WebGL2</div></div>\n"
        "    </div>\n"
        "  </div>\n</section>\n", fp);

    /* Tab 3: First-Principles Ladder + Executive Proof Overview */
    fputs("<section id=\"tab-ladder\" class=\"hidden\">\n  <div class=\"card\">\n    <h2>First-Principles Proof Ladder</h2>\n", fp);
    if (in->explain && in->explain->executive_overview && in->explain->executive_overview[0] != '\0') {
        fputs("    <div class=\"ai-box\"><div class=\"ai-tag\">Executive Proof Overview &middot; ", fp);
        write_html_escaped(fp, TARSKI_EXPLAIN_TRUST_TAG);
        fputs(" (Not Kernel-Verified)</div><div class=\"ai-prose\">", fp);
        write_html_escaped(fp, in->explain->executive_overview);
        fputs("</div></div>\n", fp);
    }
    if (in->explain && in->explain->semantic_audit && in->explain->semantic_audit[0] != '\0') {
        fputs("    <div class=\"ai-box\"><div class=\"ai-tag\">Semantic Statement Audit &middot; ", fp);
        write_html_escaped(fp, TARSKI_EXPLAIN_TRUST_TAG);
        fputs("</div><div class=\"ai-prose\">", fp);
        write_html_escaped(fp, in->explain->semantic_audit);
        fputs("</div></div>\n", fp);
    }
    if (!in->explain) {
        fputs("    <p style=\"font-size:13px;color:var(--muted);margin-bottom:14px\">No plain-English explanation attached yet. Run <code>tarski explain tarski.ladder.json</code> with a configured API key to generate an executive overview and step intuition.</p>\n", fp);
    }
    if (in->ladder && in->ladder->step_count > 0u) {
        const uint32_t total_steps = in->ladder->step_count;
        const uint32_t max_head = 150u;
        const uint32_t max_tail = 350u;
        const bool ladder_capped = (total_steps > max_head + max_tail);
        if (ladder_capped) {
            fprintf(fp, "    <p style=\"font-size:13px;color:var(--muted);margin-bottom:14px\">Large proof cone: displaying %u foundational and summit steps out of <strong>%u</strong> total load-bearing steps for browser speed. Full ladder is saved in <code>tarski.ladder.json</code>.</p>\n",
                    max_head + max_tail, total_steps);
        }
        for (uint32_t i = 0u; i < total_steps; ++i) {
            if (ladder_capped && i == max_head) {
                fprintf(fp, "    <div class=\"step-card\" style=\"text-align:center;color:var(--muted);font-size:13px\">... %u intermediate steps omitted from HTML preview (preserved in <code>tarski.ladder.json</code>) ...</div>\n",
                        total_steps - max_head - max_tail);
                i = total_steps - max_tail;
            }
            const TarskiLadderStep *st = &in->ladder->steps[i];
            const char *nm = tarski_dag_node_name(in->dag, st->node_id);
            const char *nsig = in->sigs ? tarski_sig_get(in->sigs, st->node_id) : NULL;
            const TarskiExplainEntry *ex = in->explain ? tarski_explain_find(in->explain, nm) : NULL;

            fputs("    <div class=\"step-card\">\n      <div class=\"step-top\">\n        <div><strong>Step ", fp);
            fprintf(fp, "%u.</strong> <span class=\"mono\">", st->step_index);
            write_html_escaped(fp, nm);
            fputs("</span></div>\n        <span class=\"tier-badge\">", fp);
            write_html_escaped(fp, tarski_ladder_tier_str(st->tier));
            fputs(" &middot; ", fp);
            write_html_escaped(fp, tarski_decl_kind_str(in->dag->node_kind[st->node_id]));
            fputs("</span>\n      </div>\n      <div class=\"sig-box\" style=\"margin-bottom:8px;font-size:12.5px\">", fp);
            write_html_escaped(fp, (nsig && nsig[0]) ? nsig : "(signature unavailable)");
            fputs("</div>\n", fp);
            if (ex) {
                fputs("      <div class=\"ai-box\"><div class=\"ai-tag\">", fp);
                write_html_escaped(fp, TARSKI_EXPLAIN_TRUST_TAG);
                fputs(" (Not Kernel-Verified)</div><p style=\"font-size:13.5px;margin-bottom:6px;font-family:Georgia,serif\">", fp);
                write_html_escaped(fp, ex->level_1_first_principles);
                fputs("</p><p style=\"font-size:12px;color:var(--muted)\">", fp);
                write_html_escaped(fp, ex->level_2_conceptual);
                fputs("</p></div>\n", fp);
            }
            fputs("    </div>\n", fp);
        }
    } else {
        fputs("    <p style=\"color:var(--muted)\">No ladder steps available.</p>\n", fp);
    }
    fputs("  </div>\n</section>\n", fp);

    fputs("<section id=\"tab-attribution\" class=\"hidden\">\n", fp);
    if (in->attribution && in->attribution->computed) {
        const TarskiAttribution *at = in->attribution;
        uint32_t tot = at->total_dependencies > 0u ? at->total_dependencies : 1u;
        fputs("  <div class=\"card\">\n    <h2>Mathematical Lineage &amp; Human Attribution</h2>\n", fp);
        fprintf(fp, "<p style=\"font-size:13px;color:var(--muted);margin-bottom:8px\">Mathematical lineage: exact breakdown of human-authored Lean/Mathlib libraries and namespaces that this proof depends on.<br>Full unpruned transitive closure: <strong>%u</strong> upstream declarations (%u direct) across <strong>%u</strong> namespace areas. Signed inside <code>tarski.receipt.json</code>.</p>\n",
                at->total_dependencies, at->direct_dependencies, at->group_count);
        fputs("    <div class=\"bar-track\">\n", fp);
        fprintf(fp, "      <div style=\"width:%.2f%%;background:#C80815\" title=\"Local: %u\"></div>\n", 100.0 * (double)at->local_count / (double)tot, at->local_count);
        fprintf(fp, "      <div style=\"width:%.2f%%;background:#15803D\" title=\"Mathlib: %u\"></div>\n", 100.0 * (double)at->mathlib_count / (double)tot, at->mathlib_count);
        fprintf(fp, "      <div style=\"width:%.2f%%;background:#0F766E\" title=\"Std: %u\"></div>\n", 100.0 * (double)at->std_count / (double)tot, at->std_count);
        fprintf(fp, "      <div style=\"width:%.2f%%;background:#57534E\" title=\"Init: %u\"></div>\n", 100.0 * (double)at->init_count / (double)tot, at->init_count);
        fprintf(fp, "      <div style=\"width:%.2f%%;background:#B45309\" title=\"External/Batteries/Lean: %u\"></div>\n",
                100.0 * (double)(at->external_count + at->batteries_count + at->lean_count) / (double)tot,
                at->external_count + at->batteries_count + at->lean_count);
        fputs("    </div>\n    <table><thead><tr><th>Namespace Area</th><th>Category</th><th>Direct</th><th>Transitive</th><th>Theorems</th><th>Defs</th><th>Axioms</th></tr></thead><tbody>\n", fp);
        for (uint32_t i = 0u; i < at->group_count; ++i) {
            const TarskiAttrGroup *g = &at->groups[i];
            fputs("      <tr><td class=\"mono\">", fp);
            write_html_escaped(fp, g->namespace_area);
            fprintf(fp, "</td><td>%s</td><td class=\"mono\">%u</td><td class=\"mono\">%u</td><td class=\"mono\">%u</td><td class=\"mono\">%u</td><td class=\"mono\">%u</td></tr>\n",
                    tarski_attr_category_str(g->category), g->direct_count, g->transitive_count,
                    g->theorem_count, g->def_count, g->axiom_count);
        }
        fputs("    </tbody></table>\n  </div>\n", fp);

        fputs("  <div class=\"card\">\n    <h2>Top Load-Bearing Upstream Declarations</h2>\n", fp);
        fputs("    <table><thead><tr><th>Declaration</th><th>Area</th><th>Kind</th><th>Cone In-Degree</th><th>Direct</th></tr></thead><tbody>\n", fp);
        for (uint32_t i = 0u; i < at->top_upstream_count; ++i) {
            const TarskiAttrLoadBearing *lb = &at->top_upstream[i];
            fputs("      <tr><td class=\"mono\">", fp);
            write_html_escaped(fp, lb->name);
            fputs("</td><td class=\"mono\">", fp);
            write_html_escaped(fp, lb->area);
            fprintf(fp, "</td><td>%s</td><td class=\"mono\">%u</td><td>%s</td></tr>\n",
                    tarski_decl_kind_str(lb->kind), lb->cone_in_degree, lb->is_direct ? "yes" : "no");
        }
        fputs("    </tbody></table>\n  </div>\n", fp);
    } else {
        fputs("  <div class=\"card\"><p style=\"color:var(--muted)\">Attribution data not computed.</p></div>\n", fp);
    }
    fputs("</section>\n", fp);
    fputs("<section id=\"tab-viz\" class=\"hidden\">\n  <div class=\"card\">\n    <h2 style=\"margin-top:0\">Sandbox</h2>\n    <div id=\"viz-mount\"></div>\n  </div>\n</section>\n</main>\n", fp);

    fputs(
        "<aside id=\"inspector\" class=\"inspector\">\n"
        "  <div class=\"ins-hdr\"><h3 id=\"ins-name\">Node</h3><button class=\"btn\" onclick=\"closeInspector()\">Close</button></div>\n"
        "  <div id=\"ins-meta\" style=\"margin-bottom:12px\"></div>\n"
        "  <div id=\"ins-sig\" class=\"sig-box\" style=\"font-size:12px\"></div>\n"
        "  <div id=\"ins-ai\"></div>\n"
        "</aside>\n", fp);

    write_embedded_receipt_script(fp, in);
    const uint32_t max_dag_nodes = 1800u;
    const uint32_t max_dag_edges = 6000u;
    const bool dag_capped = (in->audit->pruned_node_count > max_dag_nodes && in->dag->node_count > 0u);
    uint8_t *dag_keep = NULL;
    if (dag_capped) {
        uint32_t ncnt = in->dag->node_count;
        uint32_t ecnt = in->audit->pruned_edge_count;
        dag_keep = (uint8_t *)calloc(ncnt, 1u);
        uint32_t *deg = (uint32_t *)calloc(ncnt + 1u, sizeof(uint32_t));
        uint32_t *adj = ecnt > 0u ? (uint32_t *)malloc((size_t)ecnt * 2u * sizeof(uint32_t)) : NULL;
        uint32_t *q = (uint32_t *)malloc(max_dag_nodes * sizeof(uint32_t));
        if (dag_keep && deg && (ecnt == 0u || adj) && q) {
            for (uint32_t i = 0u; i < ecnt; ++i) {
                uint32_t u = in->audit->pruned_edges[i].from;
                uint32_t v = in->audit->pruned_edges[i].to;
                if (u < ncnt && v < ncnt) { deg[u + 1u]++; deg[v + 1u]++; }
            }
            for (uint32_t i = 0u; i < ncnt; ++i) deg[i + 1u] += deg[i];
            uint32_t *cur = (uint32_t *)malloc(ncnt * sizeof(uint32_t));
            if (cur) {
                memcpy(cur, deg, ncnt * sizeof(uint32_t));
                for (uint32_t i = 0u; i < ecnt; ++i) {
                    uint32_t u = in->audit->pruned_edges[i].from;
                    uint32_t v = in->audit->pruned_edges[i].to;
                    if (u < ncnt && v < ncnt) {
                        adj[cur[u]++] = v;
                        adj[cur[v]++] = u;
                    }
                }
                uint32_t qh = 0u, qt = 0u;
                uint32_t seed = (in->audit->target_found && in->audit->target_node < ncnt)
                                    ? in->audit->target_node
                                    : in->audit->pruned_nodes[0];
                if (seed < ncnt) { dag_keep[seed] = 1u; q[qt++] = seed; }
                while (qh < qt && qt < max_dag_nodes) {
                    uint32_t u = q[qh++];
                    for (uint32_t e = deg[u]; e < deg[u + 1u] && qt < max_dag_nodes; ++e) {
                        uint32_t v = adj[e];
                        if (!dag_keep[v]) { dag_keep[v] = 1u; q[qt++] = v; }
                    }
                }
                free(cur);
            }
        }
        free(deg);
        free(adj);
        free(q);
    }

    fputs("<script>\nconst DAG_DATA = {\n  nodes: [\n", fp);
    bool first_node = true;
    for (uint32_t i = 0u; i < in->audit->pruned_node_count; ++i) {
        uint32_t nid = in->audit->pruned_nodes[i];
        if (dag_keep && (nid >= in->dag->node_count || !dag_keep[nid])) continue;
        const char *nm = tarski_dag_node_name(in->dag, nid);
        const char *nsig = in->sigs ? tarski_sig_get(in->sigs, nid) : NULL;
        const TarskiExplainEntry *ex = in->explain ? tarski_explain_find(in->explain, nm) : NULL;
        if (!first_node) fputs(",\n", fp);
        first_node = false;
        fprintf(fp, "    {id:%u,name:", nid);
        write_js_json_str(fp, nm);
        fputs(",kind:", fp);
        write_js_json_str(fp, tarski_decl_kind_str(in->dag->node_kind[nid]));
        fprintf(fp, ",flags:%u,isTarget:%s,sig:", in->dag->node_flags[nid],
                (in->audit->target_found && nid == in->audit->target_node) ? "true" : "false");
        if (dag_capped && nsig && strlen(nsig) > 384u) {
            char short_sig[388];
            snprintf(short_sig, sizeof(short_sig), "%.380s...", nsig);
            write_js_json_str(fp, short_sig);
        } else {
            write_js_json_str(fp, nsig ? nsig : "");
        }
        if (ex) {
            fputs(",ai1:", fp); write_js_json_str(fp, ex->level_1_first_principles);
            fputs(",ai2:", fp); write_js_json_str(fp, ex->level_2_conceptual);
        }
        fputc('}', fp);
    }
    fputs("\n  ],\n  edges: [\n", fp);
    bool first_edge = true;
    uint32_t emitted_edges = 0u;
    for (uint32_t i = 0u; i < in->audit->pruned_edge_count; ++i) {
        uint32_t u = in->audit->pruned_edges[i].from;
        uint32_t v = in->audit->pruned_edges[i].to;
        if (dag_keep) {
            if (u >= in->dag->node_count || v >= in->dag->node_count || !dag_keep[u] || !dag_keep[v]) continue;
            if (emitted_edges >= max_dag_edges) break;
        }
        if (!first_edge) fputs(",\n", fp);
        first_edge = false;
        fprintf(fp, "    {from:%u,to:%u}", u, v);
        emitted_edges++;
    }
    fputs("\n  ]\n};\n", fp);
    free(dag_keep);

    fputs(
        "async function downloadReceipt(){"
        "const el=document.getElementById('tarski-receipt-json');"
        "let txt=el?el.textContent.trim():'';"
        "if(!txt&&window.location.protocol!=='file:'){try{const r=await fetch('/api/last-receipt?t='+Date.now(),{cache:'no-store'});if(r.ok)txt=await r.text();}catch(e){}}"
        "if(!txt){alert('Receipt JSON unavailable.');return;}"
        "const slug=(document.title||'tarski').replace(/^TARSKI\\s*[\\u2014-]\\s*/,'').replace(/[^A-Za-z0-9_-]+/g,'_').replace(/^_+|_+$/g,'')||'tarski';"
        "const b=new Blob([txt],{type:'application/json'});const u=URL.createObjectURL(b);"
        "const a=document.createElement('a');a.href=u;a.download=slug+'.receipt.json';document.body.appendChild(a);a.click();a.remove();"
        "setTimeout(()=>URL.revokeObjectURL(u),1500);}\n", fp);
    fputs(
        "(function(){try{const th=localStorage.getItem('tarski-theme');if(th)document.documentElement.setAttribute('data-theme',th);}catch(e){}})();function toggleTheme(){const h=document.documentElement;const nx=h.getAttribute('data-theme')==='dark'?'light':'dark';h.setAttribute('data-theme',nx);try{localStorage.setItem('tarski-theme',nx);}catch(e){}if(dagReady){cacheDagTheme();scheduleDraw();}}\n"
        "function copyHash(btn,val){navigator.clipboard&&navigator.clipboard.writeText(val);const v=btn.querySelector('.hp-v');const old=v.textContent;v.textContent='Copied';setTimeout(()=>v.textContent=old,900);}\n"
        "function showTab(id,el){document.querySelectorAll('main > section[id^=tab-]').forEach(s=>s.classList.add('hidden'));document.getElementById('tab-'+id).classList.remove('hidden');document.querySelectorAll('.tab').forEach(t=>t.classList.remove('active'));el.classList.add('active');if(id==='dag'){initDag();drawDag();}if(id==='viz'){initViz();}}\n"
        "function closeInspector(){selectedId=null;document.getElementById('inspector').classList.remove('open');if(dagReady)scheduleDraw();}\n"
        "function openInspector(n){selectedId=n.id;document.getElementById('ins-name').textContent=n.name;const up=(dagDeps.get(n.id)||[]).map(id=>dagNodeMap.get(id)).filter(Boolean);const dn=(dagRev.get(n.id)||[]).map(id=>dagNodeMap.get(id)).filter(Boolean);document.getElementById('ins-meta').innerHTML='<span class=\"tier-badge\">'+n.kind+'</span>'+(n.isTarget?' <span class=\"pill ok\">Target</span>':'')+' <span style=\"font-size:11.5px;color:var(--muted);margin-left:6px\">'+up.length+' deps &middot; '+dn.length+' dependents</span>';document.getElementById('ins-sig').textContent=n.sig||'(signature unavailable)';let extra='';if(up.length){extra+='<div style=\"font-size:10.5px;font-weight:700;letter-spacing:0.08em;text-transform:uppercase;color:var(--muted);margin-top:10px\">Depends On ('+up.length+')</div><div class=\"ins-deps\">'+up.slice(0,24).map(x=>'<button type=\"button\" class=\"ins-dep\" onclick=\"focusNodeById('+x.id+')\">'+x.name+'</button>').join('')+'</div>';}if(dn.length){extra+='<div style=\"font-size:10.5px;font-weight:700;letter-spacing:0.08em;text-transform:uppercase;color:var(--muted);margin-top:6px\">Used By ('+dn.length+')</div><div class=\"ins-deps\">'+dn.slice(0,24).map(x=>'<button type=\"button\" class=\"ins-dep\" onclick=\"focusNodeById('+x.id+')\">'+x.name+'</button>').join('')+'</div>';}document.getElementById('ins-ai').innerHTML=(n.ai1?('<div class=\"ai-box\"><div class=\"ai-tag\">UNVERIFIED_AI_EXPLANATION</div><p style=\"font-size:13px;margin-bottom:6px\">'+n.ai1+'</p><p style=\"font-size:12px;color:var(--muted)\">'+n.ai2+'</p></div>'):'')+extra;document.getElementById('inspector').classList.add('open');if(dagReady)scheduleDraw();}\n", fp);

    fputs("let vizMounted=false;function initViz(){if(vizMounted||!window.TarskiViz)return;vizMounted=true;const tgt=(DAG_DATA.nodes.find(n=>n.isTarget)||DAG_DATA.nodes[0]||{});const eng=window.TarskiViz.classifyLean(tgt.name||document.title,tgt.sig||'');window.TarskiViz.mount(document.getElementById('viz-mount'),{title:tgt.name||document.title,signature:tgt.sig||'',engine:eng});}\n", fp);
    fputs("</script>\n<script>\n", fp);
    (void)fwrite(TARSKI_DAG_GL_JS, 1u, TARSKI_DAG_GL_JS_LEN, fp);
    fputs("\n</script>\n<script>\n", fp);
    (void)fwrite(TARSKI_VIZ_JS, 1u, TARSKI_VIZ_JS_LEN, fp);
    fputs("\n</script>\n</body>\n</html>\n", fp);

    bool ok = !ferror(fp);
    if (fclose(fp) != 0) ok = false;
    return ok;
}