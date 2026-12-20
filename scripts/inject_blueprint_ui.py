#!/usr/bin/env python3
"""Injects the interactive Tao-style Paper-to-Lean Blueprint Bridge into docs/proofs.html."""
import os
import re

HTML_PATH = os.path.expanduser("~/tarski/docs/proofs.html")
with open(HTML_PATH, "r", encoding="utf-8") as f:
    html = f.read()

KATEX_HEAD = """<!-- TARSKI_KATEX_START -->
<link rel="stylesheet" href="https://cdn.jsdelivr.net/npm/katex@0.16.11/dist/katex.min.css" crossorigin="anonymous">
<script defer src="https://cdn.jsdelivr.net/npm/katex@0.16.11/dist/katex.min.js" crossorigin="anonymous"></script>
<script defer src="https://cdn.jsdelivr.net/npm/katex@0.16.11/dist/contrib/auto-render.min.js" crossorigin="anonymous"></script>
<style>
.bp-section {
  margin: 28px 0 36px;
  padding: 24px;
  border-radius: 20px;
  background: rgba(12, 12, 15, 0.78);
  border: 1px solid rgba(255, 255, 255, 0.09);
  box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.08), 0 20px 50px rgba(0, 0, 0, 0.65);
  backdrop-filter: blur(22px);
}
.bp-header {
  display: flex;
  flex-wrap: wrap;
  justify-content: space-between;
  align-items: flex-end;
  gap: 16px;
  margin-bottom: 18px;
}
.bp-title {
  margin: 0;
  font-size: 1.45rem;
  font-weight: 700;
  letter-spacing: -0.02em;
  color: #ffffff;
}
.bp-sub {
  margin: 6px 0 0;
  font-size: 0.92rem;
  color: #a1a1aa;
  max-width: 760px;
  line-height: 1.5;
}
.bp-stats {
  display: grid;
  grid-template-columns: repeat(4, minmax(0, 1fr));
  gap: 12px;
  margin-bottom: 18px;
}
.bp-stat {
  padding: 14px 16px;
  border-radius: 14px;
  background: rgba(255, 255, 255, 0.03);
  border: 1px solid rgba(255, 255, 255, 0.08);
}
.bp-stat-val {
  font-size: 1.35rem;
  font-weight: 700;
  color: #ffffff;
  font-variant-numeric: tabular-nums;
}
.bp-stat-val.crimson { color: #ff2e4c; }
.bp-stat-lbl {
  margin-top: 3px;
  font-size: 0.78rem;
  color: #a1a1aa;
}
.bp-grid {
  display: grid;
  grid-template-columns: 240px 330px minmax(0, 1fr);
  gap: 14px;
  align-items: stretch;
}
.bp-col {
  display: flex;
  flex-direction: column;
  border-radius: 16px;
  background: rgba(6, 6, 8, 0.85);
  border: 1px solid rgba(255, 255, 255, 0.08);
  overflow: hidden;
  min-height: 620px;
  max-height: 760px;
}
.bp-col-head {
  padding: 12px 14px;
  border-bottom: 1px solid rgba(255, 255, 255, 0.07);
  background: rgba(255, 255, 255, 0.02);
  font-size: 0.76rem;
  font-weight: 600;
  letter-spacing: 0.06em;
  text-transform: uppercase;
  color: #d4d4d8;
}
.bp-scroll {
  overflow-y: auto;
  flex: 1;
  padding: 8px;
}
.bp-part-lbl {
  padding: 8px 8px 4px;
  font-size: 0.68rem;
  font-weight: 700;
  text-transform: uppercase;
  letter-spacing: 0.07em;
  color: #ff2e4c;
}
.bp-ch-btn {
  width: 100%;
  text-align: left;
  padding: 9px 10px;
  margin-bottom: 4px;
  border-radius: 10px;
  border: 1px solid transparent;
  background: transparent;
  color: #e4e4e7;
  cursor: pointer;
  transition: background 0.15s ease, border-color 0.15s ease;
}
.bp-ch-btn:hover {
  background: rgba(255, 255, 255, 0.05);
}
.bp-ch-btn.active {
  background: rgba(200, 8, 21, 0.18);
  border-color: rgba(255, 30, 60, 0.45);
}
.bp-ch-top {
  display: flex;
  justify-content: space-between;
  font-size: 0.74rem;
  color: #a1a1aa;
  margin-bottom: 2px;
}
.bp-ch-name {
  font-size: 0.82rem;
  font-weight: 600;
  color: #ffffff;
  line-height: 1.3;
}
.bp-controls {
  padding: 10px;
  border-bottom: 1px solid rgba(255, 255, 255, 0.07);
  display: flex;
  flex-direction: column;
  gap: 8px;
}
.bp-search {
  width: 100%;
  box-sizing: border-box;
  padding: 8px 10px;
  border-radius: 10px;
  border: 1px solid rgba(255, 255, 255, 0.12);
  background: rgba(255, 255, 255, 0.04);
  color: #ffffff;
  font-size: 0.83rem;
  outline: none;
}
.bp-search:focus {
  border-color: rgba(255, 30, 60, 0.6);
}
.bp-pills {
  display: flex;
  flex-wrap: wrap;
  gap: 5px;
}
.bp-pill {
  padding: 4px 8px;
  border-radius: 999px;
  font-size: 0.71rem;
  font-weight: 600;
  border: 1px solid rgba(255, 255, 255, 0.12);
  background: rgba(255, 255, 255, 0.03);
  color: #d4d4d8;
  cursor: pointer;
}
.bp-pill.active {
  background: #c80815;
  border-color: #ff1e3c;
  color: #ffffff;
}
.bp-stmt-btn {
  width: 100%;
  text-align: left;
  padding: 10px;
  margin-bottom: 5px;
  border-radius: 10px;
  border: 1px solid rgba(255, 255, 255, 0.05);
  background: rgba(255, 255, 255, 0.02);
  color: #e4e4e7;
  cursor: pointer;
}
.bp-stmt-btn:hover {
  background: rgba(255, 255, 255, 0.05);
}
.bp-stmt-btn.active {
  background: rgba(200, 8, 21, 0.16);
  border-color: rgba(255, 30, 60, 0.5);
}
.bp-stmt-meta {
  display: flex;
  justify-content: space-between;
  align-items: center;
  gap: 6px;
  font-size: 0.71rem;
  color: #a1a1aa;
  margin-bottom: 3px;
}
.bp-kind {
  font-weight: 700;
  color: #f4f4f5;
  text-transform: uppercase;
  letter-spacing: 0.04em;
}
.bp-stmt-title {
  font-size: 0.83rem;
  font-weight: 600;
  color: #ffffff;
  line-height: 1.3;
}
.bp-dot {
  display: inline-block;
  width: 7px;
  height: 7px;
  border-radius: 50%;
  margin-right: 5px;
}
.bp-dot.spine { background: #ff1e3c; }
.bp-dot.direct { background: #22c55e; }
.bp-dot.subtree { background: #f59e0b; }
.bp-dot.outside { background: #71717a; }
.bp-detail {
  padding: 18px;
  overflow-y: auto;
  flex: 1;
}
.bp-badge-row {
  display: flex;
  flex-wrap: wrap;
  gap: 8px;
  margin-bottom: 12px;
  align-items: center;
}
.bp-badge {
  padding: 4px 10px;
  border-radius: 999px;
  font-size: 0.73rem;
  font-weight: 600;
  border: 1px solid rgba(255, 255, 255, 0.14);
  background: rgba(255, 255, 255, 0.04);
  color: #e4e4e7;
}
.bp-badge.spine { background: rgba(200, 8, 21, 0.22); border-color: rgba(255, 30, 60, 0.5); color: #ffd6dc; }
.bp-badge.direct { background: rgba(34, 197, 94, 0.14); border-color: rgba(34, 197, 94, 0.4); color: #bbf7d0; }
.bp-badge.subtree { background: rgba(245, 158, 11, 0.14); border-color: rgba(245, 158, 11, 0.4); color: #fde68a; }
.bp-detail-h {
  margin: 0 0 10px;
  font-size: 1.18rem;
  font-weight: 700;
  color: #ffffff;
}
.bp-math-box {
  padding: 16px;
  border-radius: 14px;
  background: rgba(255, 255, 255, 0.03);
  border: 1px solid rgba(255, 255, 255, 0.09);
  color: #f4f4f5;
  font-size: 0.93rem;
  line-height: 1.65;
  overflow-x: auto;
  margin-bottom: 16px;
}
.bp-subhead {
  margin: 16px 0 8px;
  font-size: 0.75rem;
  font-weight: 700;
  text-transform: uppercase;
  letter-spacing: 0.06em;
  color: #a1a1aa;
}
.bp-dep-wrap {
  display: flex;
  flex-wrap: wrap;
  gap: 6px;
  margin-bottom: 10px;
}
.bp-dep-chip {
  padding: 5px 10px;
  border-radius: 8px;
  border: 1px solid rgba(255, 255, 255, 0.12);
  background: rgba(255, 255, 255, 0.04);
  color: #e4e4e7;
  font-size: 0.76rem;
  cursor: pointer;
}
.bp-dep-chip:hover {
  border-color: #ff1e3c;
  color: #ffffff;
}
.bp-lean-card {
  padding: 12px 14px;
  border-radius: 12px;
  background: rgba(255, 255, 255, 0.025);
  border: 1px solid rgba(255, 255, 255, 0.09);
  margin-bottom: 10px;
}
.bp-lean-top {
  display: flex;
  justify-content: space-between;
  align-items: center;
  gap: 10px;
  flex-wrap: wrap;
}
.bp-lean-mod {
  font-family: ui-monospace, SFMono-Regular, Menlo, monospace;
  font-size: 0.8rem;
  color: #ff6b81;
  word-break: break-all;
}
.bp-lean-link {
  font-size: 0.76rem;
  font-weight: 600;
  color: #ffffff;
  text-decoration: none;
  padding: 4px 10px;
  border-radius: 999px;
  background: rgba(200, 8, 21, 0.25);
  border: 1px solid rgba(255, 30, 60, 0.45);
}
.bp-lean-link:hover {
  background: #c80815;
}
.bp-lean-sig {
  margin: 8px 0 0;
  padding: 8px 10px;
  border-radius: 8px;
  background: rgba(0, 0, 0, 0.55);
  font-family: ui-monospace, SFMono-Regular, Menlo, monospace;
  font-size: 0.76rem;
  color: #d4d4d8;
  overflow-x: auto;
  white-space: pre-wrap;
  word-break: break-word;
}
.bp-note {
  font-size: 0.82rem;
  color: #a1a1aa;
  margin: 6px 0 12px;
  line-height: 1.45;
}
@media (max-width: 1080px) {
  .bp-grid { grid-template-columns: 1fr; }
  .bp-col { min-height: 320px; max-height: 480px; }
  .bp-stats { grid-template-columns: repeat(2, minmax(0, 1fr)); }
}
</style>
<!-- TARSKI_KATEX_END -->"""

BP_SECTION = r"""<!-- TARSKI_BLUEPRINT_START -->
<section id="bsd-blueprint-bridge" class="bp-section">
  <div class="bp-header">
    <div>
      <h2 class="bp-title">Paper-to-Lean Blueprint Bridge (896 Pages to 13,162 Lean Files)</h2>
      <p class="bp-sub">OpenAI's 62,370-line LaTeX manuscript contains zero references to its Lean 4 codebase. TARSKI parses all 16 chapters, 597 formal statements, and 349 internal citation edges, then links each statement to verified Lean 4 declarations inside the WeakBSD transitive cone.</p>
    </div>
  </div>

  <div class="bp-stats">
    <div class="bp-stat">
      <div class="bp-stat-val" id="bp-stat-stmts">597</div>
      <div class="bp-stat-lbl">Paper Statements (46 Thm, 37 Prop, 86 Lem, 418 Def)</div>
    </div>
    <div class="bp-stat">
      <div class="bp-stat-val" id="bp-stat-edges">349</div>
      <div class="bp-stat-lbl">Resolved Paper Dependency Edges (\ref / \cref)</div>
    </div>
    <div class="bp-stat">
      <div class="bp-stat-val" id="bp-stat-matched">433</div>
      <div class="bp-stat-lbl">Spine + Direct Lean Matches (25,530 Indexed Decls)</div>
    </div>
    <div class="bp-stat">
      <div class="bp-stat-val crimson">0</div>
      <div class="bp-stat-lbl">Lean Links Present Inside OpenAI's main.tex</div>
    </div>
  </div>

  <div class="bp-grid">
    <div class="bp-col">
      <div class="bp-col-head">Chapters (1 to 16)</div>
      <div class="bp-scroll" id="bp-chapters">Loading chapters...</div>
    </div>

    <div class="bp-col">
      <div class="bp-col-head">Statements &amp; Dependencies</div>
      <div class="bp-controls">
        <input type="text" id="bp-search" class="bp-search" placeholder="Search theorem, label (st:9.1), or term...">
        <div class="bp-pills" id="bp-pills">
          <button class="bp-pill active" data-filter="all">All</button>
          <button class="bp-pill" data-filter="major">Theorems &amp; Props</button>
          <button class="bp-pill" data-filter="lemmas">Lemmas &amp; Cor</button>
          <button class="bp-pill" data-filter="defs">Definitions</button>
          <button class="bp-pill" data-filter="cited">Most Cited</button>
        </div>
      </div>
      <div class="bp-scroll" id="bp-statements">Loading statements...</div>
    </div>

    <div class="bp-col">
      <div class="bp-col-head">Side-by-Side Paper Statement &amp; Lean 4 Anchor</div>
      <div class="bp-detail" id="bp-detail">Select any theorem, proposition, lemma, or definition to inspect its rendered statement, paper dependencies, and Lean 4 formalization.</div>
    </div>
  </div>
</section>

<script>
(function() {
  var bpData = null;
  var stmtById = {};
  var activeChapter = 0; // 0 = all chapters
  var activeFilter = "major";
  var activeStmtId = null;

  function tierClass(tier) {
    if (tier === "Verified Spine Anchor") return "spine";
    if (tier === "Direct Lean Match") return "direct";
    if (tier === "Chapter Subtree Scope") return "subtree";
    return "outside";
  }

  function escHtml(str) {
    return String(str || "")
      .replace(/&/g, "&amp;")
      .replace(/</g, "&lt;")
      .replace(/>/g, "&gt;")
      .replace(/"/g, "&quot;");
  }

  function renderMathIn(el) {
    if (window.renderMathInElement) {
      try {
        window.renderMathInElement(el, {
          delimiters: [
            {left: "$$", right: "$$", display: true},
            {left: "\\[", right: "\\]", display: true},
            {left: "$", right: "$", display: false},
            {left: "\\(", right: "\\)", display: false}
          ],
          throwOnError: false,
          strict: false
        });
      } catch (e) {}
    }
  }

  function renderChapters() {
    var box = document.getElementById("bp-chapters");
    if (!box || !bpData) return;
    var html = '<button class="bp-ch-btn ' + (activeChapter === 0 ? 'active' : '') + '" data-ch="0">' +
      '<div class="bp-ch-top"><span>ALL CHAPTERS</span><span>' + bpData.meta.total_statements + ' stmts</span></div>' +
      '<div class="bp-ch-name">Complete 896-Page Manuscript</div></button>';

    var lastPart = "";
    bpData.chapters.forEach(function(ch) {
      if (ch.part !== lastPart) {
        lastPart = ch.part;
        html += '<div class="bp-part-lbl">' + escHtml(ch.part) + '</div>';
      }
      var leanLbl = ch.lean_files > 0 ? (ch.lean_files.toLocaleString() + " Lean files") : "Outside cone";
      html += '<button class="bp-ch-btn ' + (activeChapter === ch.num ? 'active' : '') + '" data-ch="' + ch.num + '">' +
        '<div class="bp-ch-top"><span>Ch. ' + ch.num + '</span><span>' + ch.statement_count + ' stmts | ' + leanLbl + '</span></div>' +
        '<div class="bp-ch-name">' + escHtml(ch.title) + '</div></button>';
    });
    box.innerHTML = html;
    box.querySelectorAll(".bp-ch-btn").forEach(function(btn) {
      btn.addEventListener("click", function() {
        activeChapter = parseInt(btn.getAttribute("data-ch"), 10);
        renderChapters();
        renderStatements();
      });
    });
  }

  function getFilteredStatements() {
    if (!bpData) return [];
    var q = (document.getElementById("bp-search").value || "").trim().toLowerCase();
    var list = bpData.statements.filter(function(s) {
      if (activeChapter !== 0 && s.chapter !== activeChapter) return false;
      if (activeFilter === "major" && ["Theorem", "Proposition", "Conjecture", "Assumption"].indexOf(s.kind) === -1) return false;
      if (activeFilter === "lemmas" && ["Lemma", "Corollary"].indexOf(s.kind) === -1) return false;
      if (activeFilter === "defs" && s.kind !== "Definition") return false;
      if (q) {
        var hay = (s.id + " " + s.num + " " + s.kind + " " + s.title + " " + s.latex).toLowerCase();
        if (hay.indexOf(q) === -1) return false;
      }
      return true;
    });
    if (activeFilter === "cited") {
      list.sort(function(a, b) { return (b.used_by.length - a.used_by.length) || (a.chapter - b.chapter); });
    }
    return list;
  }

  function renderStatements() {
    var box = document.getElementById("bp-statements");
    if (!box || !bpData) return;
    var list = getFilteredStatements();
    if (!list.length) {
      box.innerHTML = '<div class="bp-note" style="padding:12px;">No matching statements in this filter.</div>';
      return;
    }
    var html = "";
    list.forEach(function(s) {
      var tc = tierClass(s.lean_tier);
      var titleText = s.title ? s.title : ("Label: " + s.id);
      var citeTag = s.used_by.length > 0 ? ("cited " + s.used_by.length + "x") : ("L" + s.tex_line);
      html += '<button class="bp-stmt-btn ' + (activeStmtId === s.id ? 'active' : '') + '" data-sid="' + escHtml(s.id) + '">' +
        '<div class="bp-stmt-meta"><span><span class="bp-dot ' + tc + '"></span><span class="bp-kind">' + escHtml(s.kind) + ' ' + escHtml(s.num) + '</span></span><span>' + escHtml(citeTag) + '</span></div>' +
        '<div class="bp-stmt-title">' + escHtml(titleText) + '</div></button>';
    });
    box.innerHTML = html;
    box.querySelectorAll(".bp-stmt-btn").forEach(function(btn) {
      btn.addEventListener("click", function() {
        selectStatement(btn.getAttribute("data-sid"));
      });
    });
  }

  function selectStatement(sid) {
    var s = stmtById[sid];
    if (!s) return;
    activeStmtId = sid;
    renderStatements();
    var box = document.getElementById("bp-detail");
    var tc = tierClass(s.lean_tier);
    var ch = bpData.chapters.find(function(c) { return c.num === s.chapter; });
    var chLabel = ch ? ("Chapter " + ch.num + ": " + ch.title) : ("Chapter " + s.chapter);

    var html = '<div class="bp-badge-row">' +
      '<span class="bp-badge">' + escHtml(chLabel) + '</span>' +
      '<span class="bp-badge ' + tc + '">' + escHtml(s.lean_tier) + '</span>' +
      '<span class="bp-badge">main.tex L' + s.tex_line + '</span>' +
      (s.has_proof ? '<span class="bp-badge">Proof: ' + s.proof_lines + ' lines</span>' : '') +
      '</div>';

    html += '<h3 class="bp-detail-h">' + escHtml(s.kind + ' ' + s.num) + (s.title ? (': ' + escHtml(s.title)) : '') + '</h3>';
    html += '<div class="bp-math-box" id="bp-math-render">' + escHtml(s.latex) + '</div>';

    html += '<div class="bp-subhead">Paper Dependency Graph (Click to Jump)</div>';
    if (s.uses.length) {
      html += '<div class="bp-note" style="margin-bottom:4px;">Uses (' + s.uses.length + ' upstream statements):</div><div class="bp-dep-wrap">';
      s.uses.forEach(function(uid) {
        var u = stmtById[uid];
        if (!u) return;
        html += '<button class="bp-dep-chip" data-jump="' + escHtml(uid) + '">' + escHtml(u.kind + ' ' + u.num + (u.title ? (': ' + u.title.slice(0, 32)) : '')) + '</button>';
      });
      html += '</div>';
    }
    if (s.used_by.length) {
      html += '<div class="bp-note" style="margin-bottom:4px;">Used By (' + s.used_by.length + ' downstream statements):</div><div class="bp-dep-wrap">';
      s.used_by.forEach(function(did) {
        var d = stmtById[did];
        if (!d) return;
        html += '<button class="bp-dep-chip" data-jump="' + escHtml(did) + '">' + escHtml(d.kind + ' ' + d.num + (d.title ? (': ' + d.title.slice(0, 32)) : '')) + '</button>';
      });
      html += '</div>';
    }
    if (!s.uses.length && !s.used_by.length) {
      html += '<div class="bp-note">No direct \\ref/\\cref edges to other numbered statements recorded in this block.</div>';
    }

    html += '<div class="bp-subhead">Lean 4 Formalization Bridge</div>';
    html += '<div class="bp-note">' + escHtml(s.lean_note) + '</div>';

    if (s.lean_anchors && s.lean_anchors.length) {
      s.lean_anchors.forEach(function(a) {
        var terms = (a.matched_terms && a.matched_terms.length) ? ('Matched terms: ' + a.matched_terms.join(", ")) : "";
        html += '<div class="bp-lean-card">' +
          '<div class="bp-lean-top"><span class="bp-lean-mod">' + escHtml(a.mod) + ' : L' + a.line + '</span>' +
          '<a class="bp-lean-link" href="' + escHtml(a.url) + '" target="_blank" rel="noopener">Open in GitHub</a></div>' +
          '<pre class="bp-lean-sig">' + escHtml(a.sig || a.decl) + '</pre>' +
          (terms ? '<div class="bp-note" style="margin:6px 0 0;">' + escHtml(terms) + '</div>' : '') +
          '</div>';
      });
    } else {
      html += '<div class="bp-note">No Lean files inside the WeakBSD transitive cone for this item.</div>';
    }

    box.innerHTML = html;
    renderMathIn(document.getElementById("bp-math-render"));
    box.querySelectorAll(".bp-dep-chip").forEach(function(chip) {
      chip.addEventListener("click", function() {
        var target = chip.getAttribute("data-jump");
        var t = stmtById[target];
        if (t) {
          activeChapter = 0;
          activeFilter = "all";
          syncPills();
          renderChapters();
          selectStatement(target);
        }
      });
    });
  }

  function syncPills() {
    document.querySelectorAll("#bp-pills .bp-pill").forEach(function(p) {
      p.classList.toggle("active", p.getAttribute("data-filter") === activeFilter);
    });
  }

  document.querySelectorAll("#bp-pills .bp-pill").forEach(function(p) {
    p.addEventListener("click", function() {
      activeFilter = p.getAttribute("data-filter");
      syncPills();
      renderStatements();
    });
  });

  var searchEl = document.getElementById("bp-search");
  if (searchEl) {
    searchEl.addEventListener("input", renderStatements);
  }

  fetch("data/bsd_blueprint.json")
    .then(function(r) { return r.json(); })
    .then(function(data) {
      bpData = data;
      data.statements.forEach(function(s) { stmtById[s.id] = s; });
      var matched = (data.meta.by_tier["Verified Spine Anchor"] || 0) + (data.meta.by_tier["Direct Lean Match"] || 0);
      document.getElementById("bp-stat-stmts").textContent = data.meta.total_statements.toLocaleString();
      document.getElementById("bp-stat-edges").textContent = data.meta.total_paper_dep_edges.toLocaleString();
      document.getElementById("bp-stat-matched").textContent = matched.toLocaleString();
      syncPills();
      renderChapters();
      renderStatements();
      if (stmtById["thm:main"]) {
        selectStatement("thm:main");
      } else if (data.statements.length) {
        selectStatement(data.statements[0].id);
      }
    })
    .catch(function(err) {
      var box = document.getElementById("bp-detail");
      if (box) box.textContent = "Failed to load data/bsd_blueprint.json: " + err;
    });
})();
</script>
<!-- TARSKI_BLUEPRINT_END -->"""

# Clean any prior injection so script is idempotent
html = re.sub(r'<!-- TARSKI_KATEX_START -->.*?<!-- TARSKI_KATEX_END -->\s*', '', html, flags=re.S)
html = re.sub(r'<!-- TARSKI_BLUEPRINT_START -->.*?<!-- TARSKI_BLUEPRINT_END -->\s*', '', html, flags=re.S)

# Inject KaTeX + styles before </head>
assert "</head>" in html, "</head> not found in docs/proofs.html"
html = html.replace("</head>", KATEX_HEAD + "\n</head>", 1)

# Inject Blueprint Bridge section right before </main> (or before </body> if no </main>)
if "</main>" in html:
    html = html.replace("</main>", "\n" + BP_SECTION + "\n</main>", 1)
else:
    html = html.replace("</body>", "\n" + BP_SECTION + "\n</body>", 1)

# Verify zero em/en dashes in our injected block
assert "\u2014" not in BP_SECTION and "\u2013" not in BP_SECTION, "Em/en dash detected!"

with open(HTML_PATH, "w", encoding="utf-8") as f:
    f.write(html)
print("Successfully injected interactive Paper-to-Lean Blueprint Bridge into docs/proofs.html")
