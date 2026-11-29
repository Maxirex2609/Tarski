#include "ledger/html_report.h"

#include <stdio.h>
#include <string.h>

static void write_html_escaped(FILE *fp, const char *s) {
    if (!s) {
        return;
    }
    for (const char *p = s; *p != '\0'; ++p) {
        switch (*p) {
            case '&':  fputs("&amp;", fp);  break;
            case '<':  fputs("&lt;", fp);   break;
            case '>':  fputs("&gt;", fp);   break;
            case '"':  fputs("&quot;", fp); break;
            case '\'': fputs("&#39;", fp);  break;
            default:   fputc(*p, fp);       break;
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
                case '<':  fputs("\\u003c", fp); break;
                case '>':  fputs("\\u003e", fp); break;
                case '/':  fputs("\\/", fp);  break;
                case '\n': fputs("\\n", fp);  break;
                case '\r': fputs("\\r", fp);  break;
                case '\t': fputs("\\t", fp);  break;
                default:
                    if (ch < 0x20u) {
                        fprintf(fp, "\\u%04x", (unsigned int)ch);
                    } else {
                        fputc((int)ch, fp);
                    }
                    break;
            }
        }
    }
    fputc('"', fp);
}

static const char *verdict_css_class(TarskiVerdict v) {
    switch (v) {
        case TARSKI_VERDICT_VERIFIED:   return "badge-pass";
        case TARSKI_VERDICT_AUDIT_ONLY: return "badge-warn";
        default:                        return "badge-fail";
    }
}

static const char *kernel_css_class(TarskiKernelStatus s) {
    switch (s) {
        case TARSKI_KERNEL_PASS:    return "pill-pass";
        case TARSKI_KERNEL_SKIPPED: return "pill-skip";
        default:                    return "pill-fail";
    }
}

static const char *spec_css_class(TarskiSpecStatus s) {
    switch (s) {
        case TARSKI_SPEC_MATCH:    return "pill-pass";
        case TARSKI_SPEC_MISMATCH: return "pill-fail";
        default:                   return "pill-skip";
    }
}

static void write_node_chips(FILE *fp, const TarskiDag *dag, const uint32_t *nodes, uint32_t count, const char *cls, const char *empty_msg) {
    if (count == 0u) {
        fprintf(fp, "<span class=\"muted\">%s</span>", empty_msg);
        return;
    }
    for (uint32_t i = 0u; i < count; ++i) {
        fprintf(fp, "<span class=\"chip %s\">", cls);
        write_html_escaped(fp, tarski_dag_node_name(dag, nodes[i]));
        fputs("</span>", fp);
    }
}

bool tarski_report_write_html(const TarskiReceiptInput *in, const char *out_path) {
    if (!in || !in->dag || !in->audit || !out_path) {
        return false;
    }
    FILE *fp = fopen(out_path, "wb");
    if (!fp) {
        return false;
    }

    TarskiVerdict verdict = tarski_compute_verdict(in->gauntlet, in->audit, in->spec);
    const TarskiAuditResult *a = in->audit;

    fputs("<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n<meta charset=\"utf-8\">\n", fp);
    fputs("<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">\n", fp);
    fputs("<title>TARSKI Audit Report — ", fp);
    write_html_escaped(fp, in->target_theorem ? in->target_theorem : "Unknown");
    fputs("</title>\n<style>\n", fp);

    fputs("*{box-sizing:border-box}body{margin:0;background:#0d1117;color:#e6edf3;font:14px/1.5 -apple-system,BlinkMacSystemFont,'Segoe UI',Roboto,sans-serif}\n", fp);
    fputs("header{padding:20px 28px;border-bottom:1px solid #30363d;display:flex;justify-content:space-between;align-items:center;flex-wrap:wrap;gap:12px;background:#161b22}\n", fp);
    fputs("h1{margin:0;font-size:20px;letter-spacing:.4px}h2{margin:0 0 12px;font-size:15px;color:#8b949e;text-transform:uppercase;letter-spacing:.8px}\n", fp);
    fputs(".mono{font-family:ui-monospace,SFMono-Regular,Menlo,Consolas,monospace;font-size:12px;word-break:break-all}\n", fp);
    fputs(".badge{padding:6px 14px;border-radius:999px;font-weight:700;font-size:13px;letter-spacing:.6px}\n", fp);
    fputs(".badge-pass{background:#123d2a;color:#3fb950;border:1px solid #2ea043}\n", fp);
    fputs(".badge-warn{background:#3b2e0a;color:#d29922;border:1px solid #9e6a03}\n", fp);
    fputs(".badge-fail{background:#49161b;color:#f85149;border:1px solid #da3633}\n", fp);
    fputs("main{max-width:1280px;margin:24px auto;padding:0 24px 48px;display:grid;gap:20px}\n", fp);
    fputs(".grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(200px,1fr));gap:14px}\n", fp);
    fputs(".card{background:#161b22;border:1px solid #30363d;border-radius:10px;padding:18px}\n", fp);
    fputs(".stat-val{font-size:26px;font-weight:700;margin-top:4px}.muted{color:#8b949e}\n", fp);
    fputs("table{width:100%;border-collapse:collapse}th,td{text-align:left;padding:9px 10px;border-bottom:1px solid #21262d}\n", fp);
    fputs("th{color:#8b949e;font-size:12px;text-transform:uppercase}\n", fp);
    fputs(".pill{display:inline-block;padding:2px 9px;border-radius:999px;font-size:12px;font-weight:600}\n", fp);
    fputs(".pill-pass{background:#123d2a;color:#3fb950}.pill-skip{background:#21262d;color:#8b949e}.pill-fail{background:#49161b;color:#f85149}\n", fp);
    fputs(".chip{display:inline-block;padding:3px 9px;margin:3px 6px 3px 0;border-radius:6px;font-family:ui-monospace,monospace;font-size:12px}\n", fp);
    fputs(".chip-ok{background:#123d2a;color:#3fb950;border:1px solid #238636}\n", fp);
    fputs(".chip-bad{background:#49161b;color:#ff7b72;border:1px solid #da3633}\n", fp);
    fputs(".chip-def{background:#3b2e0a;color:#e3b341;border:1px solid #9e6a03}\n", fp);
    fputs("#dag-wrap{position:relative;height:520px;background:#090c10;border:1px solid #30363d;border-radius:8px;overflow:hidden}\n", fp);
    fputs("#dag-canvas{width:100%;height:100%;display:block;cursor:grab}#dag-canvas:active{cursor:grabbing}\n", fp);
    fputs("#dag-bar{display:flex;justify-content:space-between;align-items:center;margin-bottom:10px;flex-wrap:wrap;gap:8px}\n", fp);
    fputs("button{background:#21262d;color:#e6edf3;border:1px solid #30363d;border-radius:6px;padding:5px 12px;cursor:pointer;font-size:12px}\n", fp);
    fputs("button:hover{background:#30363d}\n", fp);
    fputs(".legend{display:flex;gap:12px;font-size:12px;color:#8b949e;flex-wrap:wrap}\n", fp);
    fputs(".dot{display:inline-block;width:10px;height:10px;border-radius:50%;margin-right:5px;vertical-align:middle}\n", fp);
    fputs("#dag-info{position:absolute;bottom:10px;left:10px;background:rgba(22,27,34,.92);border:1px solid #30363d;padding:8px 12px;border-radius:6px;font-size:12px;pointer-events:none}\n", fp);
    fputs("</style>\n</head>\n<body>\n", fp);

    fputs("<header>\n<div><h1>TARSKI Verification &amp; Audit Ledger</h1><div class=\"mono muted\">Target: ", fp);
    write_html_escaped(fp, in->target_theorem ? in->target_theorem : "");
    fputs("</div></div>\n<div class=\"badge ", fp);
    fputs(verdict_css_class(verdict), fp);
    fputs("\">", fp);
    fputs(tarski_verdict_str(verdict), fp);
    fputs("</div>\n</header>\n<main>\n", fp);

    fputs("<section class=\"grid\">\n", fp);
    fprintf(fp, "<div class=\"card\"><div class=\"muted\">Reachable Decls</div><div class=\"stat-val\">%u</div></div>\n", a->reachable_total);
    fprintf(fp, "<div class=\"card\"><div class=\"muted\">Boilerplate Pruned</div><div class=\"stat-val\">%u</div></div>\n", a->boilerplate_pruned);
    fprintf(fp, "<div class=\"card\"><div class=\"muted\">Load-Bearing Nodes</div><div class=\"stat-val\">%u</div></div>\n", a->pruned_node_count);
    fprintf(fp, "<div class=\"card\"><div class=\"muted\">Custom Definitions</div><div class=\"stat-val\">%u</div></div>\n", a->custom_def_count);
    fputs("</section>\n", fp);

    fputs("<section class=\"card\"><h2>Cryptographic Provenance</h2><div class=\"mono\">Repo: ", fp);
    write_html_escaped(fp, in->repo_path ? in->repo_path : "");
    fputs("<br>Export SHA-256: ", fp);
    write_html_escaped(fp, (in->gauntlet && in->gauntlet->export_hashed) ? in->gauntlet->export_sha256 : "(not hashed)");
    fputs("</div></section>\n", fp);

    /* Layer 4: Canonical Spec Registry Card */
    TarskiSpecStatus sstat = in->spec ? in->spec->status : TARSKI_SPEC_NONE;
    fputs("<section class=\"card\"><h2>Layer 4 — Canonical Spec Registry</h2>\n", fp);
    fprintf(fp, "<p><span class=\"pill %s\">%s</span> ", spec_css_class(sstat), tarski_spec_status_str(sstat));
    if (in->spec && in->spec->reason[0] != '\0') {
        write_html_escaped(fp, in->spec->reason);
    }
    fputs("</p>\n<div class=\"mono\">Type AST SHA-256: ", fp);
    write_html_escaped(fp, (in->spec && in->spec->actual_type_sha256[0] != '\0') ? in->spec->actual_type_sha256 : "(none)");
    fputs("<br>Spec AST SHA-256: ", fp);
    write_html_escaped(fp, (in->spec && in->spec->actual_spec_sha256[0] != '\0') ? in->spec->actual_spec_sha256 : "(none)");
    fputs("</div></section>\n", fp);

    fputs("<section class=\"card\"><h2>Layer 2 — Multi-Kernel Gauntlet</h2>\n", fp);
    fputs("<table><thead><tr><th>Kernel</th><th>Status</th><th>Exit Code</th><th>Duration</th><th>Peak RSS</th></tr></thead><tbody>\n", fp);
    if (in->gauntlet && in->gauntlet->kernel_count > 0u) {
        for (uint32_t i = 0u; i < in->gauntlet->kernel_count; ++i) {
            const TarskiKernelReport *kr = &in->gauntlet->kernels[i];
            fputs("<tr><td class=\"mono\">", fp);
            write_html_escaped(fp, kr->name);
            fprintf(fp, "</td><td><span class=\"pill %s\">%s</span></td><td class=\"mono\">%d</td><td class=\"mono\">%llu ms</td><td class=\"mono\">%llu KB</td></tr>\n",
                    kernel_css_class(kr->status),
                    tarski_kernel_status_str(kr->status),
                    kr->exit_code,
                    (unsigned long long)kr->duration_ms,
                    (unsigned long long)kr->peak_rss_kb);
        }
    } else {
        fputs("<tr><td colspan=\"5\" class=\"muted\">No external kernels executed.</td></tr>\n", fp);
    }
    fputs("</tbody></table></section>\n", fp);

    fputs("<section class=\"card\"><h2>Layer 3 — Axiom Audit &amp; Custom Definitions</h2>\n", fp);
    fputs("<p><strong>Allowed Axioms:</strong> ", fp);
    write_node_chips(fp, in->dag, a->allowed_axioms, a->allowed_axiom_count, "chip-ok", "None");
    fputs("</p>\n<p><strong>Forbidden Axioms:</strong> ", fp);
    write_node_chips(fp, in->dag, a->forbidden_axioms, a->forbidden_axiom_count, "chip-bad", "None (PASS)");
    fputs("</p>\n<p><strong>Custom Definitions (Inspect for Spoofing):</strong> ", fp);
    write_node_chips(fp, in->dag, a->custom_defs, a->custom_def_count, "chip-def", "None");
    fputs("</p></section>\n", fp);

    fputs("<section class=\"card\"><div id=\"dag-bar\"><h2>Pruned Proof Dependency DAG</h2>\n", fp);
    fputs("<div class=\"legend\">", fp);
    fputs("<span><i class=\"dot\" style=\"background:#58a6ff\"></i>Target</span>", fp);
    fputs("<span><i class=\"dot\" style=\"background:#8957e5\"></i>Lemma/Thm</span>", fp);
    fputs("<span><i class=\"dot\" style=\"background:#d29922\"></i>Custom Def</span>", fp);
    fputs("<span><i class=\"dot\" style=\"background:#3fb950\"></i>Allowed Axiom</span>", fp);
    fputs("<span><i class=\"dot\" style=\"background:#f85149\"></i>Forbidden Axiom</span>", fp);
    fputs("<button id=\"btn-reset\" type=\"button\">Reset View</button></div></div>\n", fp);
    fputs("<div id=\"dag-wrap\"><canvas id=\"dag-canvas\"></canvas><div id=\"dag-info\">Drag to pan &bull; Scroll to zoom &bull; Click a node to inspect</div></div>\n", fp);
    fputs("</section>\n</main>\n", fp);

    fputs("<script>\nconst TARSKI_GRAPH = {\n  targetId: ", fp);
    fprintf(fp, "%u,\n  nodes: [\n", a->target_node);
    for (uint32_t i = 0u; i < a->pruned_node_count; ++i) {
        uint32_t nid = a->pruned_nodes[i];
        fprintf(fp, "    {id:%u,name:", nid);
        write_js_str(fp, tarski_dag_node_name(in->dag, nid));
        fputs(",kind:", fp);
        write_js_str(fp, tarski_decl_kind_str(in->dag->node_kind[nid]));
        fprintf(fp, ",flags:%u}%s\n",
                (unsigned int)in->dag->node_flags[nid],
                (i + 1u < a->pruned_node_count) ? "," : "");
    }
    fputs("  ],\n  edges: [\n", fp);
    for (uint32_t i = 0u; i < a->pruned_edge_count; ++i) {
        fprintf(fp, "    {from:%u,to:%u}%s\n",
                a->pruned_edges[i].from,
                a->pruned_edges[i].to,
                (i + 1u < a->pruned_edge_count) ? "," : "");
    }
    fputs("  ]\n};\n", fp);

    fputs("(function(){\n", fp);
    fputs("const cv=document.getElementById('dag-canvas'),ctx=cv.getContext('2d'),info=document.getElementById('dag-info');\n", fp);
    fputs("const nodes=TARSKI_GRAPH.nodes,edges=TARSKI_GRAPH.edges,byId=new Map();\n", fp);
    fputs("nodes.forEach((n,i)=>{n.idx=i;n.depth=-1;byId.set(n.id,n);});\n", fp);
    fputs("const adj=new Map();nodes.forEach(n=>adj.set(n.id,[]));\n", fp);
    fputs("edges.forEach(e=>{if(adj.has(e.from))adj.get(e.from).push(e.to);});\n", fp);
    fputs("const root=byId.get(TARSKI_GRAPH.targetId);\n", fp);
    fputs("if(root){const q=[root];root.depth=0;while(q.length){const u=q.shift();(adj.get(u.id)||[]).forEach(vid=>{const v=byId.get(vid);if(v&&v.depth<0){v.depth=u.depth+1;q.push(v);}});}}\n", fp);
    fputs("const layers=new Map();nodes.forEach(n=>{const d=n.depth<0?0:n.depth;if(!layers.has(d))layers.set(d,[]);layers.get(d).push(n);});\n", fp);
    fputs("layers.forEach((arr,d)=>{const span=(arr.length-1)*210;arr.forEach((n,i)=>{n.x=i*210-span/2;n.y=d*115;});});\n", fp);
    fputs("let ox=0,oy=60,scale=1,drag=false,lx=0,ly=0,sel=null;\n", fp);
    fputs("function nodeColor(n){if(n.id===TARSKI_GRAPH.targetId)return'#58a6ff';if(n.flags&4)return'#f85149';if(n.flags&2)return'#3fb950';if(n.flags&8)return'#d29922';return'#8957e5';}\n", fp);
    fputs("function resize(){const r=cv.parentElement.getBoundingClientRect();cv.width=r.width*devicePixelRatio;cv.height=r.height*devicePixelRatio;draw();}\n", fp);
    fputs("function resetView(){ox=cv.width/(2*devicePixelRatio);oy=70;scale=1;sel=null;draw();}\n", fp);
    fputs("function draw(){\n", fp);
    fputs("  const dpr=devicePixelRatio;ctx.setTransform(dpr,0,0,dpr,0,0);ctx.clearRect(0,0,cv.width/dpr,cv.height/dpr);\n", fp);
    fputs("  ctx.save();ctx.translate(ox,oy);ctx.scale(scale,scale);\n", fp);
    fputs("  edges.forEach(e=>{const a=byId.get(e.from),b=byId.get(e.to);if(!a||!b)return;const hi=sel&&(sel.id===a.id||sel.id===b.id);\n", fp);
    fputs("    ctx.strokeStyle=hi?'#58a6ff':'#30363d';ctx.lineWidth=hi?2.2:1.2;ctx.beginPath();ctx.moveTo(a.x,a.y+18);ctx.lineTo(b.x,b.y-18);ctx.stroke();\n", fp);
    fputs("    const ang=Math.atan2((b.y-18)-(a.y+18),b.x-a.x),ax=b.x-Math.cos(ang)*4,ay=(b.y-18)-Math.sin(ang)*4;\n", fp);
    fputs("    ctx.fillStyle=ctx.strokeStyle;ctx.beginPath();ctx.moveTo(ax,ay);ctx.lineTo(ax-7*Math.cos(ang-.4),ay-7*Math.sin(ang-.4));ctx.lineTo(ax-7*Math.cos(ang+.4),ay-7*Math.sin(ang+.4));ctx.closePath();ctx.fill();});\n", fp);
    fputs("  nodes.forEach(n=>{const c=nodeColor(n),w=Math.max(120,Math.min(240,n.name.length*7.4+24)),h=34;\n", fp);
    fputs("    ctx.fillStyle='#161b22';ctx.strokeStyle=(sel&&sel.id===n.id)?'#ffffff':c;ctx.lineWidth=(sel&&sel.id===n.id)?2.5:1.6;\n", fp);
    fputs("    ctx.beginPath();ctx.roundRect(n.x-w/2,n.y-h/2,w,h,7);ctx.fill();ctx.stroke();\n", fp);
    fputs("    ctx.fillStyle=c;ctx.beginPath();ctx.arc(n.x-w/2+12,n.y,4,0,Math.PI*2);ctx.fill();\n", fp);
    fputs("    ctx.fillStyle='#e6edf3';ctx.font='12px ui-monospace,monospace';ctx.textBaseline='middle';\n", fp);
    fputs("    const lbl=n.name.length>26?n.name.slice(0,25)+'…':n.name;ctx.fillText(lbl,n.x-w/2+22,n.y);});\n", fp);
    fputs("  ctx.restore();\n}\n", fp);
    fputs("function hit(mx,my){const x=(mx-ox)/scale,y=(my-oy)/scale;for(let i=nodes.length-1;i>=0;--i){const n=nodes[i],w=Math.max(120,Math.min(240,n.name.length*7.4+24));if(Math.abs(x-n.x)<=w/2&&Math.abs(y-n.y)<=18)return n;}return null;}\n", fp);
    fputs("cv.addEventListener('mousedown',e=>{drag=true;lx=e.clientX;ly=e.clientY;const r=cv.getBoundingClientRect(),h=hit(e.clientX-r.left,e.clientY-r.top);if(h){sel=h;info.textContent=h.name+' ['+h.kind+']';draw();}});\n", fp);
    fputs("window.addEventListener('mouseup',()=>{drag=false;});\n", fp);
    fputs("window.addEventListener('mousemove',e=>{if(!drag)return;ox+=e.clientX-lx;oy+=e.clientY-ly;lx=e.clientX;ly=e.clientY;draw();});\n", fp);
    fputs("cv.addEventListener('wheel',e=>{e.preventDefault();const f=e.deltaY<0?1.12:.89;scale=Math.max(.25,Math.min(3,scale*f));draw();},{passive:false});\n", fp);
    fputs("document.getElementById('btn-reset').addEventListener('click',resetView);\n", fp);
    fputs("window.addEventListener('resize',resize);resize();resetView();\n", fp);
    fputs("})();\n</script>\n</body>\n</html>\n", fp);

    bool ok = !ferror(fp);
    if (fclose(fp) != 0) {
        ok = false;
    }
    return ok;
}