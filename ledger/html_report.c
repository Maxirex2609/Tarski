#include "ledger/html_report.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void write_html_esc(FILE *fp, const char *s) {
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

static void write_js_str(FILE *fp, const char *s) {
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

static void write_css(FILE *fp) {
    fputs(
        "<style>\n"
        ":root {\n"
        "  --bg: #FAFAFA; --surface: #FFFFFF; --surface-alt: #F4F4F5;\n"
        "  --ink: #111113; --muted: #52525B; --border: #E4E4E7;\n"
        "  --brand: #C80815; --ok: #15803D; --ok-bg: #F0FDF4; --ok-bd: #BBF7D0;\n"
        "  --warn: #B45309; --warn-bg: #FFFBEB; --warn-bd: #FDE68A;\n"
        "  --fail: #C80815; --fail-bg: #FEF2F2; --fail-bd: #FECACA;\n"
        "  --t0: #C80815; --t1: #1D4ED8; --t2: #52525B; --t3: #15803D;\n"
        "  --font-sans: -apple-system, BlinkMacSystemFont, 'Inter', 'Helvetica Neue', Arial, sans-serif;\n"
        "  --font-mono: ui-monospace, 'SFMono-Regular', 'JetBrains Mono', Menlo, Consolas, monospace;\n"
        "}\n"
        "[data-theme='dark'] {\n"
        "  --bg: #0A0A0B; --surface: #121215; --surface-alt: #18181B;\n"
        "  --ink: #F4F4F5; --muted: #A1A1AA; --border: #27272A;\n"
        "  --brand: #E11D48; --ok: #22C55E; --ok-bg: #052E16; --ok-bd: #14532D;\n"
        "  --warn: #F59E0B; --warn-bg: #271A03; --warn-bd: #78350F;\n"
        "  --fail: #F43F5E; --fail-bg: #2C0B10; --fail-bd: #881337;\n"
        "  --t0: #F43F5E; --t1: #60A5FA; --t2: #A1A1AA; --t3: #22C55E;\n"
        "}\n"
        "* { box-sizing: border-box; }\n"
        "body { margin: 0; background: var(--bg); color: var(--ink); font-family: var(--font-sans); font-size: 14px; line-height: 1.5; -webkit-font-smoothing: antialiased; }\n"
        ".wrap { max-width: 1280px; margin: 0 auto; padding: 24px 28px 64px; }\n"
        ".topbar { display: flex; align-items: center; justify-content: space-between; padding-bottom: 18px; border-bottom: 1px solid var(--border); margin-bottom: 24px; gap: 16px; flex-wrap: wrap; }\n"
        ".brand-row { display: flex; align-items: center; gap: 16px; }\n"
        ".cert-label { font-family: var(--font-mono); font-size: 11px; letter-spacing: 0.1em; text-transform: uppercase; color: var(--muted); padding-left: 16px; border-left: 1px solid var(--border); }\n"
        ".btn { font-family: var(--font-mono); font-size: 11px; letter-spacing: 0.06em; text-transform: uppercase; background: var(--surface); color: var(--ink); border: 1px solid var(--border); padding: 6px 12px; border-radius: 3px; cursor: pointer; }\n"
        ".btn:hover { background: var(--surface-alt); }\n"
        ".btn.active { background: var(--ink); color: var(--surface); border-color: var(--ink); }\n",
        fp);

    fputs(
        ".card { background: var(--surface); border: 1px solid var(--border); border-radius: 3px; padding: 20px; margin-bottom: 20px; }\n"
        ".section-hd { display: flex; align-items: center; justify-content: space-between; margin-bottom: 14px; gap: 12px; flex-wrap: wrap; }\n"
        ".section-title { font-family: var(--font-mono); font-size: 11px; font-weight: 600; letter-spacing: 0.1em; text-transform: uppercase; color: var(--muted); margin: 0; }\n"
        ".verdict-bar { display: flex; align-items: flex-start; justify-content: space-between; gap: 20px; flex-wrap: wrap; }\n"
        ".verdict-badge { display: inline-flex; align-items: center; gap: 8px; font-family: var(--font-mono); font-size: 13px; font-weight: 700; letter-spacing: 0.08em; padding: 6px 12px; border-radius: 3px; border: 1px solid; }\n"
        ".v-ok { color: var(--ok); background: var(--ok-bg); border-color: var(--ok-bd); }\n"
        ".v-warn { color: var(--warn); background: var(--warn-bg); border-color: var(--warn-bd); }\n"
        ".v-fail { color: var(--fail); background: var(--fail-bg); border-color: var(--fail-bd); }\n"
        ".target-name { font-family: var(--font-mono); font-size: 20px; font-weight: 600; margin: 10px 0 8px; word-break: break-word; }\n"
        ".sig-box { font-family: var(--font-mono); font-size: 12px; background: var(--surface-alt); border: 1px solid var(--border); padding: 10px 12px; border-radius: 3px; overflow-x: auto; white-space: pre-wrap; word-break: break-word; }\n"
        ".meta-grid { display: grid; grid-template-columns: repeat(auto-fit, minmax(240px, 1fr)); gap: 12px; margin-top: 16px; padding-top: 16px; border-top: 1px solid var(--border); }\n"
        ".meta-k { font-family: var(--font-mono); font-size: 10px; text-transform: uppercase; letter-spacing: 0.08em; color: var(--muted); margin-bottom: 3px; }\n"
        ".meta-v { font-family: var(--font-mono); font-size: 12px; word-break: break-all; }\n"
        ".kpi-row { display: grid; grid-template-columns: repeat(auto-fit, minmax(170px, 1fr)); gap: 12px; margin-bottom: 20px; }\n"
        ".kpi { background: var(--surface); border: 1px solid var(--border); border-radius: 3px; padding: 14px 16px; }\n"
        ".kpi-num { font-family: var(--font-mono); font-size: 22px; font-weight: 600; font-variant-numeric: tabular-nums; margin-top: 4px; }\n",
        fp);

    fputs(
        "table { width: 100%; border-collapse: collapse; font-size: 13px; }\n"
        "th, td { text-align: left; padding: 9px 10px; border-bottom: 1px solid var(--border); font-variant-numeric: tabular-nums; }\n"
        "th { font-family: var(--font-mono); font-size: 10px; letter-spacing: 0.08em; text-transform: uppercase; color: var(--muted); background: var(--surface-alt); }\n"
        "td.mono { font-family: var(--font-mono); font-size: 12px; }\n"
        ".pill { display: inline-block; font-family: var(--font-mono); font-size: 10px; font-weight: 600; letter-spacing: 0.06em; padding: 2px 7px; border-radius: 2px; border: 1px solid; }\n"
        ".two-col { display: grid; grid-template-columns: repeat(auto-fit, minmax(320px, 1fr)); gap: 16px; margin-bottom: 20px; }\n"
        ".chip-list { display: flex; flex-wrap: wrap; gap: 6px; margin-top: 8px; }\n"
        ".chip { font-family: var(--font-mono); font-size: 11px; padding: 3px 8px; border: 1px solid var(--border); background: var(--surface-alt); border-radius: 2px; }\n"
        ".trust-banner { display: flex; align-items: center; justify-content: space-between; gap: 12px; padding: 10px 14px; border: 1px solid var(--warn-bd); background: var(--warn-bg); color: var(--warn); border-radius: 3px; font-family: var(--font-mono); font-size: 11px; margin-bottom: 14px; }\n"
        ".trust-banner.formal { border-color: var(--ok-bd); background: var(--ok-bg); color: var(--ok); }\n"
        ".controls { display: flex; flex-wrap: wrap; gap: 6px; align-items: center; }\n"
        ".ladder-list { display: grid; gap: 10px; max-height: 540px; overflow-y: auto; padding-right: 4px; }\n"
        ".step-card { border: 1px solid var(--border); border-left: 3px solid var(--t2); background: var(--surface); border-radius: 3px; padding: 12px 14px; cursor: pointer; }\n"
        ".step-card:hover { background: var(--surface-alt); }\n"
        ".step-card.selected { outline: 1px solid var(--brand); background: var(--surface-alt); }\n"
        ".step-card.tier-0 { border-left-color: var(--t0); }\n"
        ".step-card.tier-1 { border-left-color: var(--t1); }\n"
        ".step-card.tier-2 { border-left-color: var(--t2); }\n"
        ".step-card.tier-3 { border-left-color: var(--t3); }\n"
        ".step-hd { display: flex; align-items: center; justify-content: space-between; gap: 8px; flex-wrap: wrap; margin-bottom: 6px; }\n"
        ".step-name { font-family: var(--font-mono); font-size: 13px; font-weight: 600; }\n"
        ".step-body { font-size: 13px; color: var(--ink); margin: 4px 0 8px; }\n"
        ".step-body.formal { font-family: var(--font-mono); font-size: 12px; background: var(--surface-alt); padding: 8px 10px; border: 1px solid var(--border); border-radius: 2px; overflow-x: auto; }\n"
        ".pre-link { font-family: var(--font-mono); font-size: 11px; padding: 2px 6px; border: 1px solid var(--border); background: var(--surface-alt); color: var(--ink); border-radius: 2px; cursor: pointer; }\n"
        ".pre-link:hover { border-color: var(--brand); color: var(--brand); }\n"
        ".dag-layout { display: grid; grid-template-columns: minmax(0, 2fr) minmax(300px, 1fr); gap: 16px; }\n"
        "@media (max-width: 960px) { .dag-layout { grid-template-columns: 1fr; } }\n"
        ".canvas-box { position: relative; border: 1px solid var(--border); border-radius: 3px; background: var(--surface-alt); height: 500px; overflow: hidden; }\n"
        "canvas { display: block; width: 100%; height: 100%; cursor: grab; }\n"
        "canvas:active { cursor: grabbing; }\n"
        ".inspector { border: 1px solid var(--border); border-radius: 3px; background: var(--surface); padding: 16px; height: 500px; overflow-y: auto; }\n"
        ".insp-row { margin-bottom: 12px; }\n"
        ".footer { margin-top: 32px; padding-top: 16px; border-top: 1px solid var(--border); font-family: var(--font-mono); font-size: 11px; color: var(--muted); display: flex; justify-content: space-between; flex-wrap: wrap; gap: 8px; }\n"
        "</style>\n",
        fp);
}

static void write_wordmark_svg(FILE *fp) {
    /* Geometric uppercase TARSKI wordmark with crossbar-less chevron A in #C80815. */
    fputs(
        "<svg width=\"164\" height=\"26\" viewBox=\"0 0 246 38\" fill=\"none\" xmlns=\"http://www.w3.org/2000/svg\" aria-label=\"TARSKI\">\n"
        "  <g fill=\"#C80815\">\n"
        "    <path d=\"M2 3H34V8.5H20.8V35H15.2V8.5H2V3Z\"/>\n"
        "    <path d=\"M56 2L74.5 35H68.1L56 13.1L43.9 35H37.5L56 2Z\"/>\n"
        "    <path d=\"M86 3H104.5C112.4 3 117.5 7.4 117.5 14C117.5 19.6 113.8 23.4 107.8 24.5L118.5 35H110.9L100.8 24.8H91.6V35H86V3ZM91.6 8.3V19.6H104C108.9 19.6 111.8 17.4 111.8 14C111.8 10.5 108.9 8.3 104 8.3H91.6Z\"/>\n"
        "    <path d=\"M156 3V8.4H139.2C134.8 8.4 132.4 10.3 132.4 13.1C132.4 15.9 134.8 17.5 139.2 17.5H146.5C154.1 17.5 158.6 21.1 158.6 26.8C158.6 32.1 154.2 35 146.6 35H127.8V29.6H146.3C150.5 29.6 152.9 28.1 152.9 25.4C152.9 22.8 150.5 21.4 146.3 21.4H139C131.3 21.4 126.7 17.8 126.7 12.1C126.7 6.5 131.3 3 139 3H156Z\"/>\n"
        "    <path d=\"M171 3H176.6V35H171V3ZM196.4 3H203.6L187.2 18.8L204.5 35H197.1L180.5 18.8L196.4 3Z\"/>\n"
        "    <path d=\"M217 3H222.8V35H217V3Z\"/>\n"
        "  </g>\n"
        "</svg>\n",
        fp);
}

static void write_embedded_data_json(FILE *fp, const TarskiReceiptInput *in) {
    const TarskiDag *dag = in->dag;
    const TarskiAuditResult *a = in->audit;

    fputs("<script id=\"tarski-data\" type=\"application/json\">\n{\n", fp);
    fprintf(fp, "  \"has_explain\": %s,\n", (in->explain && in->explain->count > 0u) ? "true" : "false");
    fputs("  \"explain_trust_tag\": ", fp);
    write_js_str(fp, TARSKI_EXPLAIN_TRUST_TAG);
    fputs(",\n  \"steps\": [\n", fp);

    if (in->ladder && in->ladder->step_count > 0u) {
        const TarskiLadder *ld = in->ladder;
        for (uint32_t s = 0u; s < ld->step_count; ++s) {
            const TarskiLadderStep *st = &ld->steps[s];
            const char *nm = tarski_dag_node_name(dag, st->node_id);
            const char *sig = in->sigs ? tarski_sig_get(in->sigs, st->node_id) : NULL;
            const TarskiExplainEntry *ex = in->explain ? tarski_explain_find(in->explain, nm) : NULL;

            fputs("    {\"step\":", fp);
            fprintf(fp, "%u,\"node_id\":%u,\"tier\":%u,\"tier_label\":",
                    st->step_index + 1u, st->node_id, (unsigned int)st->tier);
            write_js_str(fp, tarski_ladder_tier_str(st->tier));
            fputs(",\"name\":", fp);
            write_js_str(fp, nm);
            fputs(",\"kind\":", fp);
            write_js_str(fp, tarski_decl_kind_str(dag->node_kind[st->node_id]));
            fprintf(fp, ",\"flags\":%u,\"dep_count\":%u,\"sig\":",
                    (unsigned int)dag->node_flags[st->node_id], st->dependent_count);
            write_js_str(fp, sig ? sig : "");
            fputs(",\"l1\":", fp);
            write_js_str(fp, (ex && ex->level_1_first_principles) ? ex->level_1_first_principles : "");
            fputs(",\"l2\":", fp);
            write_js_str(fp, (ex && ex->level_2_conceptual) ? ex->level_2_conceptual : "");
            fputs(",\"prereqs\":[", fp);
            for (uint32_t j = 0u; j < st->prereq_count; ++j) {
                if (j > 0u) fputc(',', fp);
                fprintf(fp, "%u", ld->prereq_steps[st->prereq_offset + j] + 1u);
            }
            fputs((s + 1u < ld->step_count) ? "]}\n," : "]}\n", fp);
        }
    } else {
        for (uint32_t i = 0u; i < a->pruned_node_count; ++i) {
            uint32_t nid = a->pruned_nodes[i];
            const char *nm = tarski_dag_node_name(dag, nid);
            const char *sig = in->sigs ? tarski_sig_get(in->sigs, nid) : NULL;
            unsigned int tier = (a->target_found && nid == a->target_node) ? 3u
                : ((dag->node_kind[nid] == TARSKI_DECL_AXIOM) ? 0u
                : ((dag->node_kind[nid] == TARSKI_DECL_THEOREM) ? 2u : 1u));
            fputs("    {\"step\":", fp);
            fprintf(fp, "%u,\"node_id\":%u,\"tier\":%u,\"tier_label\":",
                    i + 1u, nid, tier);
            write_js_str(fp, tarski_ladder_tier_str((TarskiLadderTier)tier));
            fputs(",\"name\":", fp);
            write_js_str(fp, nm);
            fputs(",\"kind\":", fp);
            write_js_str(fp, tarski_decl_kind_str(dag->node_kind[nid]));
            fprintf(fp, ",\"flags\":%u,\"dep_count\":0,\"sig\":", (unsigned int)dag->node_flags[nid]);
            write_js_str(fp, sig ? sig : "");
            fputs(",\"l1\":\"\",\"l2\":\"\",\"prereqs\":[]}", fp);
            fputs((i + 1u < a->pruned_node_count) ? ",\n" : "\n", fp);
        }
    }

    fputs("  ],\n  \"edges\": [\n", fp);
    for (uint32_t i = 0u; i < a->pruned_edge_count; ++i) {
        fprintf(fp, "    [%u,%u]%s\n",
                a->pruned_edges[i].from,
                a->pruned_edges[i].to,
                (i + 1u < a->pruned_edge_count) ? "," : "");
    }
    fputs("  ]\n}\n</script>\n", fp);
}

static void write_js_app(FILE *fp) {
    fputs(
        "<script>\n"
        "(function(){\n"
        "  const raw = JSON.parse(document.getElementById('tarski-data').textContent);\n"
        "  const steps = raw.steps || [];\n"
        "  const edges = raw.edges || [];\n"
        "  const byStep = new Map();\n"
        "  const byNodeId = new Map();\n"
        "  steps.forEach(s => { byStep.set(s.step, s); byNodeId.set(s.node_id, s); });\n"
        "  let zoomLevel = raw.has_explain ? 1 : 3;\n"
        "  let tierFilter = -1;\n"
        "  let selectedStep = steps.length ? steps[steps.length - 1].step : null;\n"
        "\n"
        "  const root = document.documentElement;\n"
        "  const themeBtn = document.getElementById('theme-toggle');\n"
        "  function applyTheme(t) {\n"
        "    root.setAttribute('data-theme', t);\n"
        "    themeBtn.textContent = (t === 'dark') ? 'LIGHT MODE' : 'DARK MODE';\n"
        "    try { localStorage.setItem('tarski_theme', t); } catch(e) {}\n"
        "    drawDag();\n"
        "  }\n"
        "  try { const saved = localStorage.getItem('tarski_theme'); if (saved === 'dark') applyTheme('dark'); } catch(e) {}\n"
        "  themeBtn.addEventListener('click', () => applyTheme(root.getAttribute('data-theme') === 'dark' ? 'light' : 'dark'));\n"
        "\n"
        "  function esc(s) { return String(s || '').replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;'); }\n",
        fp);

    fputs(
        "  function renderTrustBanner() {\n"
        "    const el = document.getElementById('trust-banner');\n"
        "    if (zoomLevel === 3) {\n"
        "      el.className = 'trust-banner formal';\n"
        "      el.innerHTML = '<span>VERIFIED KERNEL AST LAYER — Lean 4 type signatures decompiled directly from lean4export NDJSON.</span><span>SIGNED IN RECEIPT</span>';\n"
        "    } else {\n"
        "      el.className = 'trust-banner';\n"
        "      el.innerHTML = '<span>' + esc(raw.explain_trust_tag) + ' — Non-normative intuition layer. Not checked by any kernel and excluded from Ed25519 signature.</span><span>UNVERIFIED</span>';\n"
        "    }\n"
        "  }\n"
        "\n"
        "  function renderLadder() {\n"
        "    renderTrustBanner();\n"
        "    const box = document.getElementById('ladder-list');\n"
        "    const filtered = steps.filter(s => tierFilter < 0 || s.tier === tierFilter);\n"
        "    if (!filtered.length) { box.innerHTML = '<div class=\"meta-v\">No declarations in this tier.</div>'; return; }\n"
        "    box.innerHTML = filtered.map(s => {\n"
        "      const sel = (s.step === selectedStep) ? ' selected' : '';\n"
        "      let bodyHtml = '';\n"
        "      if (zoomLevel === 1) {\n"
        "        const txt = s.l1 || ('Run `tarski explain tarski.ladder.json` and pass `--explain tarski.explain.json` to attach Level 1 explanations. Formal signature: ' + (s.sig || '(unavailable)'));\n"
        "        bodyHtml = '<div class=\"step-body\">' + esc(txt) + '</div>';\n"
        "      } else if (zoomLevel === 2) {\n"
        "        const txt = s.l2 || ('Step ' + s.step + ' [' + s.tier_label + '] — ' + s.kind + ' `' + s.name + '` · ' + s.prereqs.length + ' prereqs · ' + s.dep_count + ' dependents.');\n"
        "        bodyHtml = '<div class=\"step-body\">' + esc(txt) + '</div>';\n"
        "      } else {\n"
        "        bodyHtml = '<div class=\"step-body formal\">' + esc(s.kind + ' ' + s.name + ' : ' + (s.sig || '_')) + '</div>';\n"
        "      }\n"
        "      const preHtml = s.prereqs.length\n"
        "        ? '<div class=\"chip-list\">' + s.prereqs.map(p => {\n"
        "            const ps = byStep.get(p);\n"
        "            return '<button type=\"button\" class=\"pre-link\" data-jump=\"' + p + '\">#' + p + ' ' + esc(ps ? ps.name : '') + '</button>';\n"
        "          }).join('') + '</div>'\n"
        "        : '<div class=\"meta-k\">NO PREREQUISITES</div>';\n"
        "      return '<div class=\"step-card tier-' + s.tier + sel + '\" data-step=\"' + s.step + '\">' +\n"
        "        '<div class=\"step-hd\"><span class=\"step-name\">#' + s.step + ' · ' + esc(s.name) + '</span>' +\n"
        "        '<span class=\"chip\">T' + s.tier + ' · ' + esc(s.tier_label) + ' · ' + esc(s.kind) + '</span></div>' +\n"
        "        bodyHtml + preHtml + '</div>';\n"
        "    }).join('');\n"
        "    box.querySelectorAll('.step-card').forEach(el => {\n"
        "      el.addEventListener('click', e => {\n"
        "        if (e.target.closest('[data-jump]')) return;\n"
        "        selectStep(Number(el.getAttribute('data-step')), false);\n"
        "      });\n"
        "    });\n"
        "    box.querySelectorAll('[data-jump]').forEach(btn => {\n"
        "      btn.addEventListener('click', e => {\n"
        "        e.stopPropagation();\n"
        "        selectStep(Number(btn.getAttribute('data-jump')), true);\n"
        "      });\n"
        "    });\n"
        "  }\n",
        fp);

    fputs(
        "  function renderInspector() {\n"
        "    const el = document.getElementById('inspector');\n"
        "    const s = byStep.get(selectedStep);\n"
        "    if (!s) { el.innerHTML = '<div class=\"meta-k\">Click any node in the Proof DAG or Ladder to inspect.</div>'; return; }\n"
        "    const prereqBtns = s.prereqs.length\n"
        "      ? '<div class=\"chip-list\">' + s.prereqs.map(p => {\n"
        "          const ps = byStep.get(p);\n"
        "          return '<button type=\"button\" class=\"pre-link\" data-ijump=\"' + p + '\">#' + p + ' ' + esc(ps ? ps.name : '') + '</button>';\n"
        "        }).join('') + '</div>'\n"
        "      : '<div class=\"meta-v\">(none)</div>';\n"
        "    let exHtml = '';\n"
        "    if (s.l1 || s.l2) {\n"
        "      exHtml = '<div class=\"insp-row\" style=\"margin-top:14px;padding-top:12px;border-top:1px solid var(--border);\">' +\n"
        "        '<div class=\"meta-k\" style=\"color:var(--warn);\">' + esc(raw.explain_trust_tag) + '</div>' +\n"
        "        '<div style=\"font-size:12px;margin-top:4px;\">' + esc(s.l1) + '</div>' +\n"
        "        '<div style=\"font-size:12px;color:var(--muted);margin-top:6px;\">' + esc(s.l2) + '</div></div>';\n"
        "    }\n"
        "    el.innerHTML =\n"
        "      '<div class=\"insp-row\"><div class=\"meta-k\">DECLARATION</div><div class=\"step-name\" style=\"word-break:break-word;\">' + esc(s.name) + '</div></div>' +\n"
        "      '<div class=\"insp-row\"><div class=\"meta-k\">CLASSIFICATION</div><div class=\"meta-v\">Step #' + s.step + ' · Tier ' + s.tier + ' (' + esc(s.tier_label) + ') · ' + esc(s.kind) + ' · Node ' + s.node_id + '</div></div>' +\n"
        "      '<div class=\"insp-row\"><div class=\"meta-k\">FORMAL LEAN 4 SIGNATURE (KERNEL AST)</div><div class=\"sig-box\">' + esc(s.sig || '(unavailable)') + '</div></div>' +\n"
        "      '<div class=\"insp-row\"><div class=\"meta-k\">PREREQUISITES (' + s.prereqs.length + ') · DEPENDENTS (' + s.dep_count + ')</div>' + prereqBtns + '</div>' + exHtml;\n"
        "    el.querySelectorAll('[data-ijump]').forEach(btn => {\n"
        "      btn.addEventListener('click', () => selectStep(Number(btn.getAttribute('data-ijump')), true));\n"
        "    });\n"
        "  }\n"
        "\n"
        "  function selectStep(stepNum, scrollCard) {\n"
        "    selectedStep = stepNum;\n"
        "    renderLadder();\n"
        "    renderInspector();\n"
        "    drawDag();\n"
        "    if (scrollCard) {\n"
        "      const card = document.querySelector('.step-card[data-step=\"' + stepNum + '\"]');\n"
        "      if (card) card.scrollIntoView({ behavior: 'smooth', block: 'nearest' });\n"
        "    }\n"
        "  }\n",
        fp);

    fputs(
        "  document.querySelectorAll('[data-zoom]').forEach(btn => {\n"
        "    if (Number(btn.getAttribute('data-zoom')) === zoomLevel) btn.classList.add('active');\n"
        "    btn.addEventListener('click', () => {\n"
        "      zoomLevel = Number(btn.getAttribute('data-zoom'));\n"
        "      document.querySelectorAll('[data-zoom]').forEach(b => b.classList.remove('active'));\n"
        "      btn.classList.add('active');\n"
        "      renderLadder();\n"
        "    });\n"
        "  });\n"
        "  document.querySelectorAll('[data-tier]').forEach(btn => {\n"
        "    btn.addEventListener('click', () => {\n"
        "      tierFilter = Number(btn.getAttribute('data-tier'));\n"
        "      document.querySelectorAll('[data-tier]').forEach(b => b.classList.remove('active'));\n"
        "      btn.classList.add('active');\n"
        "      renderLadder();\n"
        "    });\n"
        "  });\n"
        "\n"
        "  /* Interactive Canvas DAG Layout (left-to-right by Tier) */\n"
        "  const canvas = document.getElementById('dag-canvas');\n"
        "  const ctx = canvas.getContext('2d');\n"
        "  const tierCols = [[], [], [], []];\n"
        "  steps.forEach(s => tierCols[Math.min(3, Math.max(0, s.tier))].push(s));\n"
        "  const pos = new Map();\n"
        "  const colX = [110, 340, 590, 820];\n"
        "  tierCols.forEach((col, t) => {\n"
        "    const gap = Math.max(36, Math.min(64, 420 / Math.max(1, col.length)));\n"
        "    const startY = Math.max(40, 250 - ((col.length - 1) * gap) / 2);\n"
        "    col.forEach((s, i) => pos.set(s.node_id, { x: colX[t], y: startY + i * gap, step: s }));\n"
        "  });\n"
        "  let camX = 0, camY = 0, camZoom = 1, dragging = false, lastX = 0, lastY = 0, moved = false;\n"
        "\n"
        "  function resizeCanvas() {\n"
        "    const r = canvas.parentElement.getBoundingClientRect();\n"
        "    const dpr = window.devicePixelRatio || 1;\n"
        "    canvas.width = Math.max(1, Math.floor(r.width * dpr));\n"
        "    canvas.height = Math.max(1, Math.floor(r.height * dpr));\n"
        "    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);\n"
        "    drawDag();\n"
        "  }\n"
        "  window.addEventListener('resize', resizeCanvas);\n"
        "\n"
        "  function drawDag() {\n"
        "    const cs = getComputedStyle(root);\n"
        "    const bg = cs.getPropertyValue('--surface-alt').trim();\n"
        "    const border = cs.getPropertyValue('--border').trim();\n"
        "    const ink = cs.getPropertyValue('--ink').trim();\n"
        "    const muted = cs.getPropertyValue('--muted').trim();\n"
        "    const tColors = [cs.getPropertyValue('--t0').trim(), cs.getPropertyValue('--t1').trim(), cs.getPropertyValue('--t2').trim(), cs.getPropertyValue('--t3').trim()];\n"
        "    const w = canvas.clientWidth, h = canvas.clientHeight;\n"
        "    ctx.fillStyle = bg;\n"
        "    ctx.fillRect(0, 0, w, h);\n"
        "    ctx.save();\n"
        "    ctx.translate(camX, camY);\n"
        "    ctx.scale(camZoom, camZoom);\n"
        "    const selObj = byStep.get(selectedStep);\n"
        "    const selNid = selObj ? selObj.node_id : -1;\n"
        "    ctx.font = '600 10px ui-monospace, Menlo, monospace';\n"
        "    ctx.fillStyle = muted;\n"
        "    ['T0 · GROUND FLOOR', 'T1 · BUILDING BLOCKS', 'T2 · STEPPING STONES', 'T3 · SUMMIT'].forEach((lbl, i) => {\n"
        "      ctx.fillText(lbl, colX[i] - 58, 22);\n"
        "    });\n"
        "    edges.forEach(e => {\n"
        "      const dep = pos.get(e[0]), pre = pos.get(e[1]);\n"
        "      if (!dep || !pre) return;\n"
        "      const hi = (e[0] === selNid || e[1] === selNid);\n"
        "      ctx.beginPath();\n"
        "      ctx.moveTo(pre.x, pre.y);\n"
        "      const mx = (pre.x + dep.x) / 2;\n"
        "      ctx.bezierCurveTo(mx, pre.y, mx, dep.y, dep.x, dep.y);\n"
        "      ctx.strokeStyle = hi ? tColors[0] : border;\n"
        "      ctx.lineWidth = hi ? 1.8 : 1;\n"
        "      ctx.stroke();\n"
        "    });\n"
        "    pos.forEach((p, nid) => {\n"
        "      const isSel = (nid === selNid);\n"
        "      const r = isSel ? 9 : 6.5;\n"
        "      ctx.beginPath();\n"
        "      ctx.arc(p.x, p.y, r, 0, Math.PI * 2);\n"
        "      ctx.fillStyle = tColors[p.step.tier] || ink;\n"
        "      ctx.fill();\n"
        "      if (isSel) { ctx.lineWidth = 2.5; ctx.strokeStyle = ink; ctx.stroke(); }\n"
        "      ctx.font = (isSel ? '600 ' : '') + '11px ui-monospace, Menlo, monospace';\n"
        "      ctx.fillStyle = ink;\n"
        "      const shortName = p.step.name.length > 26 ? p.step.name.slice(0, 25) + '…' : p.step.name;\n"
        "      ctx.fillText('#' + p.step.step + ' ' + shortName, p.x + 12, p.y + 4);\n"
        "    });\n"
        "    ctx.restore();\n"
        "  }\n",
        fp);

    fputs(
        "  canvas.addEventListener('mousedown', e => { dragging = true; moved = false; lastX = e.clientX; lastY = e.clientY; });\n"
        "  window.addEventListener('mouseup', () => { dragging = false; });\n"
        "  window.addEventListener('mousemove', e => {\n"
        "    if (!dragging) return;\n"
        "    const dx = e.clientX - lastX, dy = e.clientY - lastY;\n"
        "    if (Math.abs(dx) + Math.abs(dy) > 3) moved = true;\n"
        "    camX += dx; camY += dy; lastX = e.clientX; lastY = e.clientY;\n"
        "    drawDag();\n"
        "  });\n"
        "  canvas.addEventListener('wheel', e => {\n"
        "    e.preventDefault();\n"
        "    const rect = canvas.getBoundingClientRect();\n"
        "    const mx = e.clientX - rect.left, my = e.clientY - rect.top;\n"
        "    const f = (e.deltaY < 0) ? 1.12 : 0.89;\n"
        "    const nz = Math.max(0.35, Math.min(2.8, camZoom * f));\n"
        "    camX = mx - (mx - camX) * (nz / camZoom);\n"
        "    camY = my - (my - camY) * (nz / camZoom);\n"
        "    camZoom = nz;\n"
        "    drawDag();\n"
        "  }, { passive: false });\n"
        "  canvas.addEventListener('click', e => {\n"
        "    if (moved) return;\n"
        "    const rect = canvas.getBoundingClientRect();\n"
        "    const wx = (e.clientX - rect.left - camX) / camZoom;\n"
        "    const wy = (e.clientY - rect.top - camY) / camZoom;\n"
        "    let best = null, bestD = 22;\n"
        "    pos.forEach(p => {\n"
        "      const d = Math.hypot(p.x - wx, p.y - wy);\n"
        "      if (d < bestD) { bestD = d; best = p.step.step; }\n"
        "    });\n"
        "    if (best !== null) selectStep(best, true);\n"
        "  });\n"
        "  document.getElementById('dag-reset').addEventListener('click', () => { camX = 0; camY = 0; camZoom = 1; drawDag(); });\n"
        "\n"
        "  renderLadder();\n"
        "  renderInspector();\n"
        "  resizeCanvas();\n"
        "})();\n"
        "</script>\n",
        fp);
}

static void write_node_chips(FILE *fp, const TarskiDag *dag, const uint32_t *nodes, uint32_t count) {
    if (count == 0u) {
        fputs("<div class=\"meta-v\" style=\"color:var(--muted);margin-top:6px;\">(none)</div>", fp);
        return;
    }
    fputs("<div class=\"chip-list\">", fp);
    for (uint32_t i = 0u; i < count; ++i) {
        fputs("<span class=\"chip\">", fp);
        write_html_esc(fp, tarski_dag_node_name(dag, nodes[i]));
        fputs("</span>", fp);
    }
    fputs("</div>", fp);
}

bool tarski_report_write_html(const TarskiReceiptInput *in, const char *out_path) {
    if (!in || !in->dag || !in->audit || !out_path) {
        return false;
    }
    FILE *fp = fopen(out_path, "wb");
    if (!fp) return false;

    TarskiVerdict verdict = tarski_compute_verdict(in->gauntlet, in->audit, in->spec);
    const char *v_str = tarski_verdict_str(verdict);
    const char *v_cls = (verdict == TARSKI_VERDICT_VERIFIED) ? "v-ok"
        : ((verdict == TARSKI_VERDICT_AUDIT_ONLY) ? "v-warn" : "v-fail");
    const char *tsig = (in->sigs && in->audit->target_found)
        ? tarski_sig_get(in->sigs, in->audit->target_node)
        : NULL;

    char pk_hex[TARSKI_ED25519_PK_SIZE * 2u + 1u];
    pk_hex[0] = '\0';
    if (in->signing_seed) {
        uint8_t pk[TARSKI_ED25519_PK_SIZE];
        tarski_ed25519_public_key(pk, in->signing_seed);
        tarski_hex_encode(pk, TARSKI_ED25519_PK_SIZE, pk_hex);
    }

    fputs("<!DOCTYPE html>\n<html lang=\"en\" data-theme=\"light\">\n<head>\n"
          "<meta charset=\"utf-8\">\n"
          "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n"
          "<title>TARSKI Audit Certificate — ", fp);
    write_html_esc(fp, in->target_theorem ? in->target_theorem : "Target");
    fputs("</title>\n", fp);
    write_css(fp);
    fputs("</head>\n<body>\n<div class=\"wrap\">\n", fp);

    /* Top Institutional Header */
    fputs("  <header class=\"topbar\">\n    <div class=\"brand-row\">\n", fp);
    write_wordmark_svg(fp);
    fputs("      <span class=\"cert-label\">Cryptographic Proof Audit Certificate · v1.0.0</span>\n"
          "    </div>\n"
          "    <button id=\"theme-toggle\" type=\"button\" class=\"btn\">DARK MODE</button>\n"
          "  </header>\n", fp);

    /* Section 1: Verdict & Cryptographic Provenance */
    fputs("  <section class=\"card\">\n    <div class=\"verdict-bar\">\n      <div style=\"flex:1;min-width:280px;\">\n", fp);
    fprintf(fp, "        <span class=\"verdict-badge %s\">VERDICT: ", v_cls);
    write_html_esc(fp, v_str);
    fputs("</span>\n        <h1 class=\"target-name\">", fp);
    write_html_esc(fp, in->target_theorem ? in->target_theorem : "(unknown)");
    fputs("</h1>\n        <div class=\"sig-box\">", fp);
    write_html_esc(fp, (tsig && tsig[0]) ? tsig : "(formal signature unavailable)");
    fputs("</div>\n      </div>\n    </div>\n", fp);

    fputs("    <div class=\"meta-grid\">\n", fp);
    fputs("      <div><div class=\"meta-k\">Export NDJSON SHA-256</div><div class=\"meta-v\">", fp);
    write_html_esc(fp, (in->gauntlet && in->gauntlet->export_hashed) ? in->gauntlet->export_sha256 : "(unhashed)");
    fputs("</div></div>\n", fp);

    fputs("      <div><div class=\"meta-k\">Type AST SHA-256</div><div class=\"meta-v\">", fp);
    write_html_esc(fp, (in->spec && in->spec->actual_type_sha256[0]) ? in->spec->actual_type_sha256 : "(none)");
    fputs("</div></div>\n", fp);

    fputs("      <div><div class=\"meta-k\">Spec AST SHA-256</div><div class=\"meta-v\">", fp);
    write_html_esc(fp, (in->spec && in->spec->actual_spec_sha256[0]) ? in->spec->actual_spec_sha256 : "(none)");
    fputs("</div></div>\n", fp);

    fputs("      <div><div class=\"meta-k\">Canonical Spec Registry</div><div class=\"meta-v\">", fp);
    if (in->spec) {
        write_html_esc(fp, tarski_spec_status_str(in->spec->status));
        if (in->spec->reason[0]) {
            fputs(" — ", fp);
            write_html_esc(fp, in->spec->reason);
        }
    } else {
        fputs("SPEC_NONE", fp);
    }
    fputs("</div></div>\n", fp);

    fputs("      <div><div class=\"meta-k\">Receipt Ed25519-SHA256 Public Key</div><div class=\"meta-v\">", fp);
    write_html_esc(fp, pk_hex[0] ? pk_hex : "UNSIGNED (run `tarski keygen`)");
    fputs("</div></div>\n", fp);
    fputs("    </div>\n  </section>\n", fp);

    /* KPI Strip */
    uint32_t k_pass = in->gauntlet ? in->gauntlet->kernels_passed : 0u;
    uint32_t k_fail = in->gauntlet ? in->gauntlet->kernels_failed : 0u;
    fputs("  <section class=\"kpi-row\">\n", fp);
    fprintf(fp, "    <div class=\"kpi\"><div class=\"meta-k\">Kernel Consensus</div><div class=\"kpi-num\">%u PASS / %u FAIL</div></div>\n", k_pass, k_fail);
    fprintf(fp, "    <div class=\"kpi\"><div class=\"meta-k\">Reachable Declarations</div><div class=\"kpi-num\">%u</div></div>\n", in->audit->reachable_total);
    fprintf(fp, "    <div class=\"kpi\"><div class=\"meta-k\">Boilerplate Pruned</div><div class=\"kpi-num\">%u</div></div>\n", in->audit->boilerplate_pruned);
    fprintf(fp, "    <div class=\"kpi\"><div class=\"meta-k\">Load-Bearing Steps</div><div class=\"kpi-num\">%u</div></div>\n", in->audit->pruned_node_count);
    fprintf(fp, "    <div class=\"kpi\"><div class=\"meta-k\">Forbidden Axioms</div><div class=\"kpi-num\">%u</div></div>\n", in->audit->forbidden_axiom_count);
    fputs("  </section>\n", fp);

    /* Section 2: Kernel Consensus Matrix */
    fputs("  <section class=\"card\">\n"
          "    <div class=\"section-hd\"><h2 class=\"section-title\">Layer 2 · Multi-Kernel Consensus Matrix</h2></div>\n"
          "    <table>\n"
          "      <thead><tr><th>Kernel</th><th>Status</th><th>Exit Code</th><th>Wall Time</th><th>Peak RSS</th></tr></thead>\n"
          "      <tbody>\n", fp);
    if (in->gauntlet && in->gauntlet->kernel_count > 0u) {
        for (uint32_t i = 0u; i < in->gauntlet->kernel_count; ++i) {
            const TarskiKernelReport *kr = &in->gauntlet->kernels[i];
            const char *pcls = (kr->status == TARSKI_KERNEL_PASS) ? "v-ok"
                : ((kr->status == TARSKI_KERNEL_SKIPPED) ? "v-warn" : "v-fail");
            fputs("        <tr><td class=\"mono\">", fp);
            write_html_esc(fp, kr->name);
            fprintf(fp, "</td><td><span class=\"pill %s\">", pcls);
            write_html_esc(fp, tarski_kernel_status_str(kr->status));
            fprintf(fp, "</span></td><td class=\"mono\">%d</td><td class=\"mono\">%llu ms</td><td class=\"mono\">%.1f MB (%llu KB)</td></tr>\n",
                    kr->exit_code,
                    (unsigned long long)kr->duration_ms,
                    (double)kr->peak_rss_kb / 1024.0,
                    (unsigned long long)kr->peak_rss_kb);
        }
    } else {
        fputs("        <tr><td colspan=\"5\" class=\"mono\">No kernel runs recorded.</td></tr>\n", fp);
    }
    fputs("      </tbody>\n    </table>\n  </section>\n", fp);

    /* Axiom & Custom Definition Audit */
    fputs("  <section class=\"two-col\">\n"
          "    <div class=\"card\" style=\"margin-bottom:0;\">\n"
          "      <div class=\"section-hd\"><h2 class=\"section-title\">Layer 3 · Axiom Surface</h2></div>\n"
          "      <div class=\"meta-k\">Allowed Standard Axioms</div>\n", fp);
    write_node_chips(fp, in->dag, in->audit->allowed_axioms, in->audit->allowed_axiom_count);
    fputs("      <div class=\"meta-k\" style=\"margin-top:14px;\">Forbidden Axioms</div>\n", fp);
    write_node_chips(fp, in->dag, in->audit->forbidden_axioms, in->audit->forbidden_axiom_count);
    fputs("    </div>\n"
          "    <div class=\"card\" style=\"margin-bottom:0;\">\n"
          "      <div class=\"section-hd\"><h2 class=\"section-title\">Layer 4 · Custom Definitions</h2></div>\n"
          "      <div class=\"meta-k\">Non-Boilerplate Domain Definitions</div>\n", fp);
    write_node_chips(fp, in->dag, in->audit->custom_defs, in->audit->custom_def_count);
    fputs("    </div>\n  </section>\n", fp);

    /* Section 3: Interactive First-Principles Ladder */
    fputs("  <section class=\"card\">\n"
          "    <div class=\"section-hd\">\n"
          "      <h2 class=\"section-title\">First-Principles Proof Ladder (Bottom-Up Topological Order)</h2>\n"
          "      <div class=\"controls\">\n"
          "        <button type=\"button\" class=\"btn\" data-zoom=\"1\">L1 · First Principles</button>\n"
          "        <button type=\"button\" class=\"btn\" data-zoom=\"2\">L2 · Conceptual</button>\n"
          "        <button type=\"button\" class=\"btn\" data-zoom=\"3\">L3 · Formal AST</button>\n"
          "      </div>\n"
          "    </div>\n"
          "    <div id=\"trust-banner\" class=\"trust-banner\"></div>\n"
          "    <div class=\"controls\" style=\"margin-bottom:14px;\">\n"
          "      <button type=\"button\" class=\"btn active\" data-tier=\"-1\">All Tiers</button>\n"
          "      <button type=\"button\" class=\"btn\" data-tier=\"0\">T0 · Ground Floor</button>\n"
          "      <button type=\"button\" class=\"btn\" data-tier=\"1\">T1 · Building Blocks</button>\n"
          "      <button type=\"button\" class=\"btn\" data-tier=\"2\">T2 · Stepping Stones</button>\n"
          "      <button type=\"button\" class=\"btn\" data-tier=\"3\">T3 · Summit</button>\n"
          "    </div>\n"
          "    <div id=\"ladder-list\" class=\"ladder-list\"></div>\n"
          "  </section>\n", fp);

    /* Section 4: Interactive Proof DAG Canvas + Node Inspector */
    fputs("  <section class=\"card\">\n"
          "    <div class=\"section-hd\">\n"
          "      <h2 class=\"section-title\">Interactive Proof Dependency DAG &amp; Node Inspector</h2>\n"
          "      <div class=\"controls\">\n"
          "        <span class=\"meta-k\">DRAG TO PAN · SCROLL TO ZOOM · CLICK NODE TO INSPECT</span>\n"
          "        <button id=\"dag-reset\" type=\"button\" class=\"btn\">Reset View</button>\n"
          "      </div>\n"
          "    </div>\n"
          "    <div class=\"dag-layout\">\n"
          "      <div class=\"canvas-box\"><canvas id=\"dag-canvas\"></canvas></div>\n"
          "      <aside id=\"inspector\" class=\"inspector\"></aside>\n"
          "    </div>\n"
          "  </section>\n", fp);

    fputs("  <footer class=\"footer\">\n"
          "    <span>TARSKI v1.0.0 · Zero-Trust Lean 4 Verification &amp; Proof Decompilation Engine</span>\n"
          "    <span>Single-file offline HTML5 certificate · Zero external assets</span>\n"
          "  </footer>\n"
          "</div>\n", fp);

    write_embedded_data_json(fp, in);
    write_js_app(fp);
    fputs("</body>\n</html>\n", fp);

    bool ok = !ferror(fp);
    if (fclose(fp) != 0) ok = false;
    return ok;
}