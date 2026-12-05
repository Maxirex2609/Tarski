#define _POSIX_C_SOURCE 200809L

#include "ledger/html_report.h"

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
        ".dag-wrap{position:relative;border:1px solid var(--border);border-radius:0;background:var(--bg);overflow:hidden;height:560px;}\n"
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
        "      <div style=\"display:flex;justify-content:space-between;align-items:baseline;flex-wrap:wrap;gap:8px;margin-bottom:10px\"><h2 style=\"margin:0\">Interactive Proof DAG (Sugiyama Layer Layout)</h2><span style=\"font-size:11.5px;color:var(--muted)\">Drag nodes or canvas &middot; Scroll zoom &middot; Click to trace cone &middot; Double-click to focus &middot; F fullscreen</span></div>\n"
        "      <div class=\"dag-toolbar\">\n"
        "        <input id=\"dag-search\" type=\"text\" placeholder=\"Filter or press Enter to jump to declaration...\" oninput=\"drawDag()\" onkeydown=\"if(event.key==='Enter')jumpSearchNode()\">\n"
        "        <button class=\"dag-btn active\" data-kf=\"all\" onclick=\"setDagKind('all',this)\">All</button>\n"
        "        <button class=\"dag-btn\" data-kf=\"thm\" onclick=\"setDagKind('thm',this)\">Theorems</button>\n"
        "        <button class=\"dag-btn\" data-kf=\"def\" onclick=\"setDagKind('def',this)\">Defs</button>\n"
        "        <button class=\"dag-btn\" data-kf=\"ax\" onclick=\"setDagKind('ax',this)\">Axioms</button>\n"
        "        <button class=\"dag-btn\" onclick=\"zoomDag(1.22)\" title=\"Zoom In (+)\">+</button>\n"
        "        <button class=\"dag-btn\" onclick=\"zoomDag(0.82)\" title=\"Zoom Out (-)\">&minus;</button>\n"
        "        <button class=\"dag-btn\" onclick=\"fitDagView()\">Fit All</button>\n"
        "        <button class=\"dag-btn\" onclick=\"focusTargetNode()\">Target</button>\n"
        "        <button class=\"dag-btn\" onclick=\"resetDagView()\">Reset</button>\n"
        "        <button id=\"dag-pal-btn\" class=\"dag-btn\" onclick=\"cycleDagPalette()\">Plasma</button>\n"
        "        <button id=\"dag-fs-btn\" class=\"dag-btn fs-btn\" onclick=\"toggleDagFullscreen()\">Fullscreen</button>\n"
        "      </div>\n"
        "      <div class=\"dag-wrap\"><canvas id=\"dag-canvas\"></canvas><div id=\"dag-tip\" class=\"dag-tip\"></div><div id=\"dag-hud\" class=\"dag-hud\">100%</div></div>\n"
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
    fputs("</section>\n</main>\n", fp);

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
        "function showTab(id,el){document.querySelectorAll('main > section[id^=tab-]').forEach(s=>s.classList.add('hidden'));document.getElementById('tab-'+id).classList.remove('hidden');document.querySelectorAll('.tab').forEach(t=>t.classList.remove('active'));el.classList.add('active');if(id==='dag'){if(!dagReady)initDag();drawDag();}}\n"
        "function closeInspector(){selectedId=null;document.getElementById('inspector').classList.remove('open');if(dagReady)scheduleDraw();}\n"
        "function openInspector(n){selectedId=n.id;document.getElementById('ins-name').textContent=n.name;const up=(dagDeps.get(n.id)||[]).map(id=>dagNodeMap.get(id)).filter(Boolean);const dn=(dagRev.get(n.id)||[]).map(id=>dagNodeMap.get(id)).filter(Boolean);document.getElementById('ins-meta').innerHTML='<span class=\"tier-badge\">'+n.kind+'</span>'+(n.isTarget?' <span class=\"pill ok\">Target</span>':'')+' <span style=\"font-size:11.5px;color:var(--muted);margin-left:6px\">'+up.length+' deps &middot; '+dn.length+' dependents</span>';document.getElementById('ins-sig').textContent=n.sig||'(signature unavailable)';let extra='';if(up.length){extra+='<div style=\"font-size:10.5px;font-weight:700;letter-spacing:0.08em;text-transform:uppercase;color:var(--muted);margin-top:10px\">Depends On ('+up.length+')</div><div class=\"ins-deps\">'+up.slice(0,24).map(x=>'<button type=\"button\" class=\"ins-dep\" onclick=\"focusNodeById('+x.id+')\">'+x.name+'</button>').join('')+'</div>';}if(dn.length){extra+='<div style=\"font-size:10.5px;font-weight:700;letter-spacing:0.08em;text-transform:uppercase;color:var(--muted);margin-top:6px\">Used By ('+dn.length+')</div><div class=\"ins-deps\">'+dn.slice(0,24).map(x=>'<button type=\"button\" class=\"ins-dep\" onclick=\"focusNodeById('+x.id+')\">'+x.name+'</button>').join('')+'</div>';}document.getElementById('ins-ai').innerHTML=(n.ai1?('<div class=\"ai-box\"><div class=\"ai-tag\">UNVERIFIED_AI_EXPLANATION</div><p style=\"font-size:13px;margin-bottom:6px\">'+n.ai1+'</p><p style=\"font-size:12px;color:var(--muted)\">'+n.ai2+'</p></div>'):'')+extra;document.getElementById('inspector').classList.add('open');if(dagReady)scheduleDraw();}\n", fp);

    fputs(
        "let dagReady=false,layoutNodes=[],dagNodeMap=new Map(),dagDeps=new Map(),dagRev=new Map(),camX=0,camY=0,camZ=1,tCamX=0,tCamY=0,tCamZ=1,dragging=false,dragNode=null,dragMoved=false,dragX=0,dragY=0,hoverId=null,selectedId=null,activeId=null,focusAlpha=0,dagKind='all',cw=0,ch=0,cdpr=1,dagTheme=null,cachedFocus=-1,cachedUp=null,cachedDn=null,activeEdges=[],particles=[],lastFpsT=0,fpsFrames=0,fpsVal=120,palIdx=0,simT=0;\n"
        "const PALS=[{name:'Plasma',bg:'#05070d',up:'#00f5d4',up2:'#38bdf8',dn:'#ff2a85',base:'#1e3a5f',node:'#0b1220',core:'#ffffff',add:true},{name:'Crimson',bg:'#070508',up:'#10b981',up2:'#34d399',dn:'#ff1744',base:'#2e1c24',node:'#120b0e',core:'#fff5f5',add:true},{name:'Editorial',bg:'',up:'#116b4a',up2:'#0f766e',dn:'#c80815',base:'',node:'',core:'#141413',add:false}];\n"
        "function cacheDagTheme(){const st=getComputedStyle(document.documentElement);dagTheme={bg:st.getPropertyValue('--bg').trim()||'#faf9f6',ink:st.getPropertyValue('--ink').trim()||'#141413',surf:st.getPropertyValue('--surface').trim()||'#fff',brd:st.getPropertyValue('--border').trim()||'#d6d3cd',mut:st.getPropertyValue('--muted').trim()||'#666',cri:st.getPropertyValue('--crimson').trim()||'#c80815',eme:st.getPropertyValue('--emerald').trim()||'#116b4a'};}\n"
        "function cycleDagPalette(){palIdx=(palIdx+1)%PALS.length;const b=document.getElementById('dag-pal-btn');if(b)b.textContent=PALS[palIdx].name;}\n"
        "function scheduleDraw(){}\n"
        "function screenToWorld(c,cx,cy){const r=c.getBoundingClientRect();return {x:(cx-r.left-r.width/2-camX)/camZ,y:(cy-r.top-camY)/camZ};}\n"
        "function nearestNode(wx,wy,maxScreenPx){const mr=maxScreenPx/Math.max(0.05,camZ);let best=null,bd=mr*mr;for(let i=layoutNodes.length-1;i>=0;--i){const n=layoutNodes[i];if(Math.abs(wx-n.x)<=n.w/2&&Math.abs(wy-n.y)<=n.h/2)return n;const dx=wx-n.x,dy=wy-n.y,d2=dx*dx+dy*dy;if(d2<bd){bd=d2;best=n;}}return best;}\n"
        "function collectCone(startId,adj){const res=new Set([startId]);const q=[startId];for(let qi=0;qi<q.length;++qi){const u=q[qi];const arr=adj.get(u);if(!arr)continue;for(let j=0;j<arr.length;++j){const v=arr[j];if(!res.has(v)){res.add(v);q.push(v);}}}return res;}\n"
        "function setDagKind(k,el){dagKind=k;document.querySelectorAll('.dag-btn[data-kf]').forEach(b=>b.classList.remove('active'));if(el)el.classList.add('active');}\n"
        "function kindMatch(n){if(dagKind==='all')return true;const k=n._kl;if(dagKind==='thm')return k===1;if(dagKind==='ax')return k===2;return k===0;}\n"
        , fp);
    fputs(
        "function focusNodeById(id){const n=dagNodeMap.get(id);const c=document.getElementById('dag-canvas');if(!n||!c)return;const r=c.getBoundingClientRect();tCamZ=Math.max(tCamZ,0.95);tCamX=-n.x*tCamZ;tCamY=r.height/2-n.y*tCamZ;openInspector(n);}\n"
        "function focusTargetNode(){const t=layoutNodes.find(n=>n.isTarget)||layoutNodes[0];if(t)focusNodeById(t.id);}\n"
        "function jumpSearchNode(){const q=(document.getElementById('dag-search').value||'').trim().toLowerCase();if(!q)return;const m=layoutNodes.find(n=>n._nl.includes(q));if(m)focusNodeById(m.id);}\n"
        "function zoomDag(f){const c=document.getElementById('dag-canvas');if(!c)return;const r=c.getBoundingClientRect();const nz=Math.max(0.06,Math.min(3.5,tCamZ*f));const cy=r.height/2;tCamY=cy-(cy-tCamY)*(nz/tCamZ);tCamX=tCamX*(nz/tCamZ);tCamZ=nz;}\n"
        "function fitDagView(snap){const c=document.getElementById('dag-canvas');if(!c||!layoutNodes.length)return;const r=c.getBoundingClientRect();let x0=1e9,x1=-1e9,y0=1e9,y1=-1e9;for(let i=0;i<layoutNodes.length;++i){const n=layoutNodes[i];if(n.x-n.w/2<x0)x0=n.x-n.w/2;if(n.x+n.w/2>x1)x1=n.x+n.w/2;if(n.y-n.h/2<y0)y0=n.y-n.h/2;if(n.y+n.h/2>y1)y1=n.y+n.h/2;}const gw=Math.max(200,x1-x0+100),gh=Math.max(120,y1-y0+100);tCamZ=Math.max(0.06,Math.min(1.25,Math.min(r.width/gw,r.height/gh)));tCamX=-((x0+x1)/2)*tCamZ;tCamY=(r.height-(y0+y1)*tCamZ)/2;if(snap){camX=tCamX;camY=tCamY;camZ=tCamZ;}}\n"
        "function resetDagView(){selectedId=null;hoverId=null;cachedFocus=-1;document.getElementById('dag-search').value='';setDagKind('all',document.querySelector('.dag-btn[data-kf=all]'));fitDagView(false);}\n"
        "function syncFsBtn(){const st=document.getElementById('dag-stage'),b=document.getElementById('dag-fs-btn');if(!st||!b)return;const on=!!(document.fullscreenElement===st||st.classList.contains('fs'));b.textContent=on?'Exit Fullscreen':'Fullscreen';cw=0;ch=0;setTimeout(()=>{if(dagReady)fitDagView(false);},50);}\n"
        "function toggleDagFullscreen(){const st=document.getElementById('dag-stage');if(!st)return;if(document.fullscreenElement===st){document.exitFullscreen().catch(()=>{});st.classList.remove('fs');syncFsBtn();return;}if(st.classList.contains('fs')){st.classList.remove('fs');syncFsBtn();return;}if(st.requestFullscreen){st.requestFullscreen().then(syncFsBtn).catch(()=>{st.classList.add('fs');syncFsBtn();});}else{st.classList.add('fs');syncFsBtn();}}\n", fp);

    fputs(
        "function rebuildParticles(edges){\n"
        "  particles=[];const lim=Math.min(260,Math.max(40,edges.length*2));\n"
        "  if(!edges.length)return;\n"
        "  for(let i=0;i<lim;++i){const e=edges[i%edges.length];particles.push({e,t:Math.random(),sp:0.18+Math.random()*0.34,sz:1.6+Math.random()*1.8});}\n"
        "}\n"
        "function initDag(){\n"
        "  dagReady=true;cacheDagTheme();const byId=new Map();DAG_DATA.nodes.forEach(n=>byId.set(n.id,n));\n"
        "  dagDeps=new Map();dagRev=new Map();DAG_DATA.nodes.forEach(n=>{dagDeps.set(n.id,[]);dagRev.set(n.id,[]);});\n"
        "  DAG_DATA.edges.forEach(e=>{if(dagDeps.has(e.from)&&byId.has(e.to)){dagDeps.get(e.from).push(e.to);dagRev.get(e.to).push(e.from);}});\n"
        "  const layer=new Map();const vis=new Set();\n"
        "  function depth(id){if(layer.has(id))return layer.get(id);if(vis.has(id))return 0;vis.add(id);let d=0;(dagDeps.get(id)||[]).forEach(t=>{d=Math.max(d,depth(t)+1);});layer.set(id,d);return d;}\n"
        "  DAG_DATA.nodes.forEach(n=>depth(n.id));\n"
        "  const buckets=new Map();DAG_DATA.nodes.forEach(n=>{const l=layer.get(n.id)||0;if(!buckets.has(l))buckets.set(l,[]);buckets.get(l).push(n);});\n"
        "  const keys=[...buckets.keys()].sort((a,b)=>a-b);const pos=new Map();layoutNodes=[];dagNodeMap=new Map();\n"
        "  keys.forEach((l,li)=>{const arr=buckets.get(l);if(li>0){arr.sort((a,b)=>{const da=dagDeps.get(a.id)||[],db=dagDeps.get(b.id)||[];let sa=0,sb=0;for(let i=0;i<da.length;++i){const p=pos.get(da[i]);if(p)sa+=p.x;}for(let i=0;i<db.length;++i){const p=pos.get(db[i]);if(p)sb+=p.x;}return sa/Math.max(1,da.length)-sb/Math.max(1,db.length);});}\n"
        "    arr.forEach((n,idx)=>{const x=(idx-(arr.length-1)/2)*215;const y=(keys.length-1-li)*108+64;pos.set(n.id,{x,y});const ks=String(n.kind||'').toLowerCase();const kl=(ks.includes('thm')||ks.includes('theorem')||ks.includes('lemma'))?1:(ks.includes('ax')?2:0);const lbl=n.name.length>22?'\\u2026'+n.name.slice(-21):n.name;const deg=(dagDeps.get(n.id)||[]).length+(dagRev.get(n.id)||[]).length;const ln={...n,x,y,w:184,h:44,_nl:n.name.toLowerCase(),_kl:kl,_lbl:lbl,_deg:deg};layoutNodes.push(ln);dagNodeMap.set(n.id,ln);});\n"
        "  });\n"
        "  DAG_DATA.edges.forEach(e=>{e._a=dagNodeMap.get(e.from);e._b=dagNodeMap.get(e.to);});\n"
        "  rebuildParticles(DAG_DATA.edges.slice(0,220));\n", fp);

    fputs(
        "  const c=document.getElementById('dag-canvas'),tip=document.getElementById('dag-tip');\n"
        "  c.addEventListener('mousedown',e=>{const w=screenToWorld(c,e.clientX,e.clientY);dragNode=nearestNode(w.x,w.y,20);dragging=true;dragMoved=false;dragX=e.clientX;dragY=e.clientY;tip.style.display='none';});\n"
        "  window.addEventListener('mouseup',()=>{dragging=false;dragNode=null;});\n"
        "  window.addEventListener('mousemove',e=>{if(dragging){const dx=e.clientX-dragX,dy=e.clientY-dragY;if(Math.abs(dx)+Math.abs(dy)>3)dragMoved=true;if(dragNode){dragNode.x+=dx/camZ;dragNode.y+=dy/camZ;}else{tCamX+=dx;tCamY+=dy;}dragX=e.clientX;dragY=e.clientY;return;}\n"
        "    const r=c.getBoundingClientRect();if(e.clientX<r.left||e.clientX>r.right||e.clientY<r.top||e.clientY>r.bottom){if(hoverId!==null){hoverId=null;tip.style.display='none';}return;}\n"
        "    const w=screenToWorld(c,e.clientX,e.clientY);const h=nearestNode(w.x,w.y,30);const nid=h?h.id:null;c.style.cursor=h?'pointer':'grab';\n"
        "    if(h){tip.style.display='block';tip.style.left=Math.min(r.width-310,Math.max(8,e.clientX-r.left+14))+'px';tip.style.top=Math.min(r.height-76,Math.max(8,e.clientY-r.top+14))+'px';if(nid!==hoverId)tip.innerHTML='<div style=\"font-family:ui-monospace,monospace;font-weight:700;word-break:break-all\">'+h.name+'</div><div style=\"color:var(--muted);margin-top:2px\">'+h.kind+' &middot; '+(dagDeps.get(h.id)||[]).length+' deps &middot; '+(dagRev.get(h.id)||[]).length+' used by</div>';}else{tip.style.display='none';}\n"
        "    hoverId=nid;\n"
        "  });\n"
        "  c.addEventListener('wheel',e=>{e.preventDefault();const r=c.getBoundingClientRect();const mx=e.clientX-r.left-r.width/2,my=e.clientY-r.top;const f=e.deltaY<0?1.16:0.86;const nz=Math.max(0.06,Math.min(3.5,tCamZ*f));tCamX=mx-(mx-tCamX)*(nz/tCamZ);tCamY=my-(my-tCamY)*(nz/tCamZ);tCamZ=nz;},{passive:false});\n"
        "  c.addEventListener('click',e=>{if(dragMoved)return;const w=screenToWorld(c,e.clientX,e.clientY);const hit=nearestNode(w.x,w.y,26);if(hit)openInspector(hit);else closeInspector();});\n"
        "  c.addEventListener('dblclick',e=>{const w=screenToWorld(c,e.clientX,e.clientY);const hit=nearestNode(w.x,w.y,26);if(hit)focusNodeById(hit.id);});\n"
        "  document.addEventListener('fullscreenchange',syncFsBtn);\n"
        "  window.addEventListener('resize',()=>{cw=0;ch=0;});\n"
        "  window.addEventListener('keydown',e=>{if(document.getElementById('tab-dag').classList.contains('hidden'))return;if(e.target&&/INPUT|TEXTAREA/.test(e.target.tagName))return;if(e.key==='f'||e.key==='F'){e.preventDefault();toggleDagFullscreen();}else if(e.key==='r'||e.key==='R'){resetDagView();}else if(e.key==='+'||e.key==='='){zoomDag(1.25);}else if(e.key==='-'){zoomDag(0.8);}else if(e.key==='Escape'){const st=document.getElementById('dag-stage');if(st&&st.classList.contains('fs')){st.classList.remove('fs');syncFsBtn();}else closeInspector();}});\n"
        "  fitDagView(true);\n"
        "  (function loop(ts){drawDag(ts);requestAnimationFrame(loop);})(performance.now());\n"
        "}\n", fp);

    fputs(
        "function drawDag(ts){\n"
        "  if(document.getElementById('tab-dag').classList.contains('hidden'))return;\n"
        "  const c=document.getElementById('dag-canvas');if(!c)return;\n"
        "  const dpr=Math.min(2,window.devicePixelRatio||1),rect=c.getBoundingClientRect();if(rect.width<10||rect.height<10)return;\n"
        "  const rw=Math.round(rect.width),rh=Math.round(rect.height);\n"
        "  if(rw!==cw||rh!==ch||dpr!==cdpr){cw=rw;ch=rh;cdpr=dpr;c.width=rw*dpr;c.height=rh*dpr;}\n"
        "  if(!dagTheme)cacheDagTheme();\n"
        "  const dt=0.016;simT+=dt;\n"
        "  camX+=(tCamX-camX)*0.22;camY+=(tCamY-camY)*0.22;camZ+=(tCamZ-camZ)*0.22;\n"
        "  const wantFocus=(hoverId!==null)?hoverId:selectedId;\n"
        "  if(wantFocus!==null){activeId=wantFocus;focusAlpha=Math.min(1,focusAlpha+0.14);}else{focusAlpha=Math.max(0,focusAlpha-0.08);if(focusAlpha<=0.01)activeId=null;}\n"
        "  if(activeId!==cachedFocus){cachedFocus=activeId;cachedUp=activeId!==null?collectCone(activeId,dagDeps):null;cachedDn=activeId!==null?collectCone(activeId,dagRev):null;activeEdges=[];if(activeId!==null){const ed=DAG_DATA.edges;for(let i=0;i<ed.length;++i){const e=ed[i];if(!e._a||!e._b)continue;const u=cachedUp.has(e.from)&&cachedUp.has(e.to),d=cachedDn.has(e.from)&&cachedDn.has(e.to);if(u||d)activeEdges.push({e,isUp:u});}rebuildParticles(activeEdges.slice(0,260).map(x=>x.e));}else{rebuildParticles(DAG_DATA.edges.slice(0,220));}}\n"
        "  const pal=PALS[palIdx],t=dagTheme,ctx=c.getContext('2d');ctx.setTransform(dpr,0,0,dpr,0,0);\n"
        "  ctx.fillStyle=pal.bg||t.bg;ctx.fillRect(0,0,rw,rh);\n"
        "  const q=(document.getElementById('dag-search').value||'').toLowerCase();\n"
        "  const vx0=(-rw/2-camX)/camZ-240,vx1=(rw/2-camX)/camZ+240,vy0=-camY/camZ-120,vy1=(rh-camY)/camZ+120;\n"
        "  ctx.save();ctx.translate(rw/2+camX,camY);ctx.scale(camZ,camZ);\n"
        "  const edges=DAG_DATA.edges,useCurve=(edges.length<900&&camZ>0.35);\n"
        "  ctx.globalCompositeOperation=pal.add?'lighter':'source-over';\n"
        "  ctx.strokeStyle=pal.base||t.brd;ctx.lineWidth=Math.max(0.8,1.0/Math.max(0.4,camZ));ctx.globalAlpha=pal.add?(0.26*(1-0.65*focusAlpha)):(0.45*(1-0.7*focusAlpha));ctx.beginPath();\n"
        "  const step=edges.length>6000&&camZ<0.25?2:1;\n"
        "  for(let i=0;i<edges.length;i+=step){const e=edges[i],a=e._a,b=e._b;if(!a||!b)continue;if((a.x<vx0&&b.x<vx0)||(a.x>vx1&&b.x>vx1)||(a.y<vy0&&b.y<vy0)||(a.y>vy1&&b.y>vy1))continue;const y0=a.y+20,y1=b.y-20;ctx.moveTo(a.x,y0);if(useCurve){const ym=(y0+y1)*0.5;ctx.bezierCurveTo(a.x,ym,b.x,ym,b.x,y1);}else{ctx.lineTo(b.x,y1);}}\n"
        "  ctx.stroke();\n"
        "  if(activeId!==null&&focusAlpha>0.02){\n"
        "    for(let pass=0;pass<2;++pass){ctx.strokeStyle=pass===0?pal.up:pal.dn;ctx.lineWidth=(pass===0?1.8:2.1)/Math.max(0.35,Math.sqrt(camZ));ctx.globalAlpha=focusAlpha*(pal.add?0.55:0.88);ctx.beginPath();for(let i=0;i<activeEdges.length;++i){const ae=activeEdges[i];if((pass===0)!==ae.isUp)continue;const a=ae.e._a,b=ae.e._b;if((a.x<vx0&&b.x<vx0)||(a.x>vx1&&b.x>vx1)||(a.y<vy0&&b.y<vy0)||(a.y>vy1&&b.y>vy1))continue;const y0=a.y+20,y1=b.y-20,ym=(y0+y1)*0.5;ctx.moveTo(a.x,y0);ctx.bezierCurveTo(a.x,ym,b.x,ym,b.x,y1);}ctx.stroke();}\n"
        "  }\n"
        , fp);
    fputs(
        "  for(let i=0;i<particles.length;++i){const pt=particles[i];pt.t=(pt.t+pt.sp*dt)%1;const a=pt.e._a,b=pt.e._b;if(!a||!b)continue;const u=1-pt.t,y0=a.y+20,y1=b.y-20,ym=(y0+y1)*0.5;const px=u*u*u*a.x+3*u*u*pt.t*a.x+3*u*pt.t*pt.t*b.x+pt.t*pt.t*pt.t*b.x;const py=u*u*u*y0+3*u*u*pt.t*ym+3*u*pt.t*pt.t*ym+pt.t*pt.t*pt.t*y1;if(px<vx0||px>vx1||py<vy0||py>vy1)continue;const pr=pt.sz/Math.max(0.28,Math.sqrt(camZ));ctx.globalAlpha=pal.add?0.85:0.7;ctx.fillStyle=(activeId!==null&&cachedDn&&cachedDn.has(pt.e.from)&&cachedDn.has(pt.e.to))?pal.dn:pal.up;ctx.beginPath();ctx.arc(px,py,pr,0,6.283);ctx.fill();}\n"
        "  ctx.globalCompositeOperation='source-over';\n"
        "  const showCards=(camZ>=0.32),showText=(camZ>=0.46);if(showText){ctx.textAlign='center';}\n"
        "  for(let i=0;i<layoutNodes.length;++i){const n=layoutNodes[i];if(n.x<vx0||n.x>vx1||n.y<vy0||n.y>vy1)continue;const sm=(!q||n._nl.includes(q))&&kindMatch(n);const inUp=cachedUp&&cachedUp.has(n.id),inDn=cachedDn&&cachedDn.has(n.id);const inF=activeId===null||inUp||inDn;const isSel=(n.id===selectedId||n.id===hoverId);ctx.globalAlpha=sm?(inF?1:(1-0.8*focusAlpha)):0.12;\n"
        "    if(!showCards){\n"
        "      const rad=(isSel?7:(n.isTarget?6.5:Math.min(5.2,2.1+Math.sqrt(n._deg)*0.45)))/Math.max(0.2,Math.sqrt(camZ));\n"
        "      ctx.fillStyle=isSel?pal.core:(n.isTarget?pal.up:((n.flags&4)?pal.dn:(inUp?pal.up:(inDn?pal.dn:(pal.add?pal.up2:t.ink)))));\n"
        "      ctx.beginPath();ctx.arc(n.x,n.y,rad,0,6.283);ctx.fill();\n"
        "    }else{\n"
        "      const x0=n.x-92,y0=n.y-22;ctx.fillStyle=pal.node||t.surf;ctx.fillRect(x0,y0,184,44);\n"
        "      ctx.strokeStyle=isSel?pal.core:(n.isTarget?pal.up:((n.flags&4)?pal.dn:(inUp?pal.up:(inDn?pal.dn:(pal.base||t.brd)))));ctx.lineWidth=isSel?2.4:(n.isTarget?2.0:1.1);ctx.strokeRect(x0,y0,184,44);\n"
        "      if(n.isTarget||(n.flags&4)||isSel){ctx.fillStyle=isSel?pal.core:(n.isTarget?pal.up:pal.dn);ctx.fillRect(x0,y0,3.5,44);}\n"
        "      if(showText){ctx.fillStyle=pal.add?'#eef2ff':t.ink;ctx.font='600 11px ui-monospace,monospace';ctx.fillText(n._lbl,n.x,n.y-2);ctx.fillStyle=pal.add?'#94a3b8':t.mut;ctx.font='10px sans-serif';ctx.fillText(n.kind,n.x,n.y+13);}\n"
        "    }\n"
        "  }\n"
        "  ctx.globalAlpha=1;ctx.restore();\n"
        "  if(ts){fpsFrames++;if(ts-lastFpsT>=500){fpsVal=Math.min(240,Math.round(fpsFrames*1000/(ts-lastFpsT)));fpsFrames=0;lastFpsT=ts;}}\n"
        "  const hud=document.getElementById('dag-hud');if(hud)hud.textContent=fpsVal+' FPS  |  '+Math.round(camZ*100)+'%  |  '+layoutNodes.length+' nodes  |  '+edges.length+' edges';\n"
        "}\n"
        "</script>\n</body>\n</html>\n", fp);

    bool ok = !ferror(fp);
    if (fclose(fp) != 0) ok = false;
    return ok;
}