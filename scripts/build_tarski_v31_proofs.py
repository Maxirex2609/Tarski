#!/usr/bin/env python3
"""Rebuilds docs/proofs.html (v3.2) as a Modal GPU-Glossary-grade Mathematical Reference & Paper-to-Lean Blueprint Shell."""
import os
import re

INDEX_PATH = os.path.expanduser("~/tarski/docs/index.html")
PROOFS_PATH = os.path.expanduser("~/tarski/docs/proofs.html")

with open(INDEX_PATH, "r", encoding="utf-8") as f:
    idx_html = f.read()

logo_m = re.search(r'<svg[^>]*aria-label="TARSKI"[^>]*>.*?</svg>', idx_html, re.S)
TARSKI_LOGO_SVG = logo_m.group(0) if logo_m else '<svg width="146" height="24" viewBox="0 0 146 24" aria-label="TARSKI" fill="#C80815"><text x="0" y="20" font-family="sans-serif" font-weight="800" font-size="22">TARSKI</text></svg>'

HTML = r'''<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>TARSKI | Human-Readable Mathematical Blueprint</title>
<link rel="preconnect" href="https://fonts.googleapis.com">
<link rel="preconnect" href="https://fonts.gstatic.com" crossorigin>
<link href="https://fonts.googleapis.com/css2?family=Inter:wght@400;500;600;700&family=JetBrains+Mono:wght@400;500;600&family=Newsreader:ital,opsz,wght@0,6..72,400;1,6..72,400&display=swap" rel="stylesheet">
<link rel="stylesheet" href="https://cdn.jsdelivr.net/npm/katex@0.16.11/dist/katex.min.css" crossorigin="anonymous">
<script defer src="https://cdn.jsdelivr.net/npm/katex@0.16.11/dist/katex.min.js" crossorigin="anonymous"></script>
<script defer src="https://cdn.jsdelivr.net/npm/katex@0.16.11/dist/contrib/auto-render.min.js" crossorigin="anonymous"></script>
<style>
:root {
  --bg: #000000;
  --sidebar: #050507;
  --surface: #0a0a0e;
  --line: rgba(255, 255, 255, 0.085);
  --line-strong: rgba(255, 255, 255, 0.16);
  --text: #f4f4f6;
  --muted: #8f8f99;
  --dim: #585862;
  --crimson: #c80815;
  --crimson-hi: #ff1e3c;
  --emerald: #22c55e;
  --amber: #f59e0b;
  --sans: 'Inter', -apple-system, BlinkMacSystemFont, sans-serif;
  --mono: 'JetBrains Mono', ui-monospace, SFMono-Regular, monospace;
  --serif: 'Newsreader', Georgia, serif;
}

* { box-sizing: border-box; }
html, body {
  margin: 0;
  padding: 0;
  background: var(--bg);
  color: var(--text);
  font-family: var(--sans);
  -webkit-font-smoothing: antialiased;
  height: 100%;
  overflow: hidden;
}

#math-rain {
  position: fixed;
  inset: 0;
  width: 100vw;
  height: 100vh;
  z-index: 0;
  pointer-events: none;
}

/* Consistent Top Bar */
.topbar {
  position: fixed;
  top: 0;
  left: 0;
  right: 0;
  height: 60px;
  z-index: 50;
  display: flex;
  align-items: center;
  justify-content: space-between;
  padding: 0 24px;
  background: rgba(5, 5, 8, 0.86);
  border-bottom: 1px solid var(--line);
  backdrop-filter: blur(22px);
}
.topbar-left {
  display: flex;
  align-items: center;
  gap: 18px;
}
.topbar-logo { display: flex; align-items: center; text-decoration: none; }
.topbar-logo svg { height: 18px; width: auto; display: block; }
.topbar-sep { width: 1px; height: 18px; background: var(--line-strong); }
.topbar-section {
  font-family: var(--mono);
  font-size: 0.76rem;
  color: var(--muted);
  letter-spacing: 0.04em;
}
.topbar-nav {
  display: flex;
  align-items: center;
  gap: 6px;
}
.topbar-nav a {
  text-decoration: none;
  color: #a1a1aa;
  font-size: 0.83rem;
  font-weight: 500;
  padding: 6px 13px;
  border-radius: 999px;
  transition: all 0.15s ease;
}
.topbar-nav a:hover { color: #ffffff; background: rgba(255, 255, 255, 0.06); }
.topbar-nav a.active {
  color: #ffffff;
  background: rgba(200, 8, 21, 0.18);
  border: 1px solid rgba(255, 30, 60, 0.38);
}
.topbar-gh {
  text-decoration: none;
  color: #f4f4f5;
  font-size: 0.8rem;
  font-weight: 500;
  padding: 6px 14px;
  border-radius: 999px;
  border: 1px solid var(--line-strong);
  background: rgba(255, 255, 255, 0.04);
}
.topbar-gh:hover { background: #ffffff; color: #000000; }

/* Two-Column GPU-Glossary Encyclopedia Shell */
.shell {
  position: relative;
  z-index: 2;
  display: grid;
  grid-template-columns: 300px minmax(0, 1fr);
  height: calc(100vh - 60px);
  margin-top: 60px;
}

/* Left Table of Contents Sidebar */
.sidebar {
  background: rgba(5, 5, 8, 0.9);
  border-right: 1px solid var(--line);
  display: flex;
  flex-direction: column;
  height: 100%;
  overflow: hidden;
  backdrop-filter: blur(18px);
}
.sb-search-wrap {
  padding: 16px 16px 12px;
  border-bottom: 1px solid var(--line);
}
.sb-search {
  width: 100%;
  padding: 9px 12px;
  border-radius: 8px;
  border: 1px solid var(--line-strong);
  background: rgba(255, 255, 255, 0.035);
  color: #ffffff;
  font-family: var(--mono);
  font-size: 0.78rem;
  outline: none;
}
.sb-search:focus { border-color: rgba(255, 30, 60, 0.55); }
.sb-tree {
  flex: 1;
  overflow-y: auto;
  padding: 14px 12px 32px;
}
.sb-group {
  font-family: var(--mono);
  font-size: 0.66rem;
  font-weight: 600;
  letter-spacing: 0.12em;
  text-transform: uppercase;
  color: var(--dim);
  padding: 16px 10px 6px;
}
.sb-group:first-child { padding-top: 4px; }
.sb-item {
  width: 100%;
  text-align: left;
  border: 0;
  background: transparent;
  color: #a1a1aa;
  font-family: var(--sans);
  font-size: 0.83rem;
  padding: 8px 10px;
  border-radius: 7px;
  cursor: pointer;
  display: flex;
  align-items: baseline;
  justify-content: space-between;
  gap: 8px;
  transition: background 0.12s ease, color 0.12s ease;
  line-height: 1.35;
}
.sb-item:hover { background: rgba(255, 255, 255, 0.045); color: #ffffff; }
.sb-item.active {
  background: rgba(200, 8, 21, 0.18);
  color: #ffffff;
  font-weight: 500;
  box-shadow: inset 2px 0 0 var(--crimson-hi);
}
.sb-num {
  font-family: var(--mono);
  font-size: 0.72rem;
  color: var(--dim);
  min-width: 24px;
}
.sb-item.active .sb-num { color: var(--crimson-hi); }
.sb-meta {
  font-family: var(--mono);
  font-size: 0.68rem;
  color: var(--dim);
  white-space: nowrap;
}

/* Spacious Right Reading Canvas */
.reader {
  height: 100%;
  overflow-y: auto;
  padding: 48px 64px 96px;
  background: rgba(2, 2, 4, 0.68);
}
.reader-inner {
  max-width: 920px;
  margin: 0 auto;
}
.crumb {
  font-family: var(--mono);
  font-size: 0.76rem;
  color: var(--dim);
  margin-bottom: 18px;
  display: flex;
  align-items: center;
  gap: 8px;
  flex-wrap: wrap;
}
.crumb button {
  background: transparent;
  border: 0;
  color: #a1a1aa;
  font-family: var(--mono);
  font-size: 0.76rem;
  cursor: pointer;
  padding: 0;
}
.crumb button:hover { color: #ffffff; text-decoration: underline; }
.doc-h1 {
  margin: 0 0 14px;
  font-size: clamp(1.9rem, 3.2vw, 2.75rem);
  font-weight: 600;
  letter-spacing: -0.032em;
  line-height: 1.12;
  color: #ffffff;
}
.doc-lead {
  margin: 0 0 32px;
  font-size: 1.04rem;
  line-height: 1.65;
  color: #a1a1aa;
  max-width: 780px;
}

/* Interactive Dot-Matrix Emblem Stage (Landing View) */
.emblem-stage {
  margin: 8px 0 36px;
  border: 1px solid var(--line);
  border-radius: 14px;
  background: rgba(6, 6, 9, 0.85);
  overflow: hidden;
  position: relative;
}
#emblem-canvas {
  width: 100%;
  height: 290px;
  display: block;
}
.emblem-foot {
  padding: 12px 18px;
  border-top: 1px solid var(--line);
  display: flex;
  justify-content: space-between;
  align-items: center;
  font-family: var(--mono);
  font-size: 0.73rem;
  color: var(--muted);
}

/* Clean Telemetry Strip */
.tel-grid {
  display: grid;
  grid-template-columns: repeat(4, minmax(0, 1fr));
  border-top: 1px solid var(--line);
  border-left: 1px solid var(--line);
  margin: 28px 0 36px;
}
.tel-cell {
  padding: 18px 20px;
  border-right: 1px solid var(--line);
  border-bottom: 1px solid var(--line);
  background: rgba(8, 8, 12, 0.65);
}
.tel-val {
  font-size: 1.45rem;
  font-weight: 600;
  color: #ffffff;
  font-variant-numeric: tabular-nums;
}
.tel-val.crimson { color: var(--crimson-hi); }
.tel-lbl {
  margin-top: 4px;
  font-size: 0.76rem;
  color: var(--muted);
  line-height: 1.4;
}

/* Clean Filter Pills */
.pill-row {
  display: flex;
  flex-wrap: wrap;
  gap: 8px;
  margin-bottom: 24px;
}
.pill {
  padding: 7px 14px;
  border-radius: 999px;
  border: 1px solid var(--line-strong);
  background: rgba(255, 255, 255, 0.025);
  color: #a1a1aa;
  font-size: 0.8rem;
  font-weight: 500;
  cursor: pointer;
  transition: all 0.14s ease;
}
.pill:hover { color: #ffffff; border-color: rgba(255, 255, 255, 0.3); }
.pill.active {
  background: #ffffff;
  color: #000000;
  border-color: #ffffff;
  font-weight: 600;
}

/* Spacious Statement List Rows */
.stmt-list {
  border-top: 1px solid var(--line);
}
.stmt-row {
  width: 100%;
  text-align: left;
  background: transparent;
  border: 0;
  border-bottom: 1px solid var(--line);
  padding: 18px 14px;
  cursor: pointer;
  display: grid;
  grid-template-columns: 120px minmax(0, 1fr) 150px;
  gap: 16px;
  align-items: center;
  transition: background 0.14s ease;
}
.stmt-row:hover { background: rgba(255, 255, 255, 0.035); }
.sr-kind {
  font-family: var(--mono);
  font-size: 0.74rem;
  font-weight: 600;
  color: #e4e4e7;
}
.sr-title {
  font-size: 0.96rem;
  font-weight: 500;
  color: #ffffff;
  line-height: 1.4;
}
.sr-sub {
  font-family: var(--mono);
  font-size: 0.73rem;
  color: var(--dim);
  margin-top: 3px;
}
.sr-right {
  text-align: right;
  font-family: var(--mono);
  font-size: 0.73rem;
  color: var(--muted);
}

/* Status Dots & Badges */
.dot {
  display: inline-block;
  width: 7px;
  height: 7px;
  border-radius: 50%;
  margin-right: 6px;
}
.dot.spine { background: var(--crimson-hi); }
.dot.direct { background: var(--emerald); }
.dot.subtree { background: var(--amber); }
.dot.outside { background: #71717a; }

.tag-row {
  display: flex;
  flex-wrap: wrap;
  gap: 8px;
  margin-bottom: 22px;
}
.tag {
  font-family: var(--mono);
  font-size: 0.73rem;
  padding: 5px 11px;
  border-radius: 6px;
  border: 1px solid var(--line-strong);
  background: rgba(255, 255, 255, 0.03);
  color: #d4d4d8;
}
.tag.spine { border-color: rgba(255, 30, 60, 0.5); color: #ffd6dc; background: rgba(200, 8, 21, 0.16); }
.tag.direct { border-color: rgba(34, 197, 94, 0.45); color: #bbf7d0; background: rgba(34, 197, 94, 0.1); }
.tag.subtree { border-color: rgba(245, 158, 11, 0.45); color: #fde68a; background: rgba(245, 158, 11, 0.1); }

/* Publication-Grade Math Reading Box */
.math-card {
  padding: 28px 32px;
  border-radius: 12px;
  border: 1px solid var(--line-strong);
  background: rgba(10, 10, 15, 0.88);
  font-family: var(--serif);
  font-size: 1.12rem;
  line-height: 1.75;
  color: #f4f4f6;
  overflow-x: auto;
  margin-bottom: 32px;
}
.sec-h2 {
  margin: 34px 0 12px;
  font-family: var(--mono);
  font-size: 0.74rem;
  font-weight: 600;
  letter-spacing: 0.12em;
  text-transform: uppercase;
  color: var(--muted);
}
.dep-chips {
  display: flex;
  flex-wrap: wrap;
  gap: 8px;
  margin-bottom: 16px;
}
.dep-chip {
  padding: 7px 12px;
  border-radius: 8px;
  border: 1px solid var(--line-strong);
  background: rgba(255, 255, 255, 0.03);
  color: #e4e4e7;
  font-size: 0.82rem;
  cursor: pointer;
  transition: border-color 0.14s ease, color 0.14s ease;
}
.dep-chip:hover { border-color: var(--crimson-hi); color: #ffffff; }

/* Code / Lean Anchor Blocks */
.lean-block {
  border: 1px solid var(--line-strong);
  border-radius: 10px;
  background: rgba(8, 8, 12, 0.9);
  margin-bottom: 14px;
  overflow: hidden;
}
.lean-block-head {
  padding: 11px 16px;
  border-bottom: 1px solid var(--line);
  background: rgba(255, 255, 255, 0.02);
  display: flex;
  justify-content: space-between;
  align-items: center;
  gap: 12px;
  flex-wrap: wrap;
}
.lean-mod {
  font-family: var(--mono);
  font-size: 0.8rem;
  color: #ff6b81;
  word-break: break-all;
}
.lean-gh {
  font-family: var(--mono);
  font-size: 0.74rem;
  color: #ffffff;
  text-decoration: none;
  padding: 4px 11px;
  border-radius: 6px;
  border: 1px solid var(--line-strong);
  background: rgba(255, 255, 255, 0.05);
}
.lean-gh:hover { background: #ffffff; color: #000000; }
.lean-code {
  margin: 0;
  padding: 14px 16px;
  font-family: var(--mono);
  font-size: 0.8rem;
  line-height: 1.55;
  color: #d4d4d8;
  overflow-x: auto;
  white-space: pre-wrap;
  word-break: break-word;
}

/* Rosetta & Cone Tables */
.rosetta-card {
  padding: 22px 24px;
  border-bottom: 1px solid var(--line);
}
.rosetta-head {
  display: flex;
  justify-content: space-between;
  align-items: baseline;
  gap: 12px;
  margin-bottom: 8px;
}
.rosetta-name {
  font-family: var(--mono);
  font-size: 1.05rem;
  font-weight: 600;
  color: #ffffff;
}
.rosetta-role {
  font-family: var(--mono);
  font-size: 0.72rem;
  color: var(--crimson-hi);
  text-transform: uppercase;
}
.rosetta-desc {
  margin: 0 0 12px;
  font-size: 0.94rem;
  line-height: 1.6;
  color: #c4c4cc;
}
table.cone-tbl {
  width: 100%;
  border-collapse: collapse;
  font-size: 0.84rem;
}
table.cone-tbl th {
  text-align: left;
  padding: 11px 12px;
  font-family: var(--mono);
  font-size: 0.7rem;
  text-transform: uppercase;
  letter-spacing: 0.08em;
  color: var(--dim);
  border-bottom: 1px solid var(--line-strong);
}
table.cone-tbl td {
  padding: 12px;
  border-bottom: 1px solid var(--line);
  font-family: var(--mono);
  font-size: 0.78rem;
  color: #d4d4d8;
}
table.cone-tbl td a { color: #ff6b81; text-decoration: none; }
table.cone-tbl td a:hover { text-decoration: underline; }

.btn-white {
  display: inline-flex;
  align-items: center;
  gap: 8px;
  padding: 10px 18px;
  border-radius: 8px;
  background: #ffffff;
  color: #000000;
  font-weight: 600;
  font-size: 0.84rem;
  border: 0;
  cursor: pointer;
  text-decoration: none;
}
.btn-white:hover { background: #e4e4e7; }

@media (max-width: 960px) {
  html, body { overflow: auto; height: auto; }
  .shell { grid-template-columns: 1fr; height: auto; }
  .sidebar { height: auto; border-right: 0; border-bottom: 1px solid var(--line); }
  .reader { padding: 28px 20px 64px; height: auto; }
  .tel-grid { grid-template-columns: repeat(2, minmax(0, 1fr)); }
  .stmt-row { grid-template-columns: 1fr; gap: 6px; }
  .sr-right { text-align: left; }
  .topbar-nav { display: none; }
}
</style>
</head>
<body>

<canvas id="math-rain"></canvas>

<header class="topbar">
  <div class="topbar-left">
    <a href="index.html" class="topbar-logo">__TARSKI_LOGO__</a>
    <div class="topbar-sep"></div>
    <span class="topbar-section">BSD Blueprint &amp; Cone Encyclopedia</span>
  </div>
  <nav class="topbar-nav">
    <a href="index.html#engine">Engine</a>
    <a href="index.html#canon">Canon</a>
    <a href="index.html#ledger">1,000 Audits</a>
    <a href="index.html#soundness">Soundness</a>
    <a href="proofs.html" class="active">Human-Readable</a>
  </nav>
  <a class="topbar-gh" href="https://github.com/Maxirex2609/Tarski" target="_blank" rel="noopener">GitHub</a>
</header>

<div class="shell">
  <aside class="sidebar">
    <div class="sb-search-wrap">
      <input type="text" id="sb-search" class="sb-search" placeholder="Search 597 statements or labels...">
    </div>
    <div class="sb-tree" id="sb-tree">Loading table of contents...</div>
  </aside>

  <main class="reader" id="reader-scroll">
    <div class="reader-inner" id="reader">Loading TARSKI Blueprint...</div>
  </main>
</div>

<script>
/* Subtle ambient math rain behind the reading canvas */
(function() {
  var c = document.getElementById("math-rain");
  var ctx = c.getContext("2d");
  var W = 0, H = 0, dpr = Math.min(window.devicePixelRatio || 1, 2);
  var SYM = ["rank E(ℚ) = ord L(E,s)", "ζ(s) = ∏(1-p⁻ˢ)⁻¹", "Γ ⊢ φ", "Gal(ℚ̄/ℚ)", "III(E/ℚ)", "y² = x³+ax+b", "propext", "Quot.sound", "H¹(G_ℚ, E[p∞])", "⟨P, Q⟩_NT"];
  var drops = [];
  function resize() {
    W = window.innerWidth; H = window.innerHeight;
    c.width = Math.floor(W * dpr); c.height = Math.floor(H * dpr);
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
  }
  function init() {
    drops = [];
    for (var i = 0; i < 34; i++) {
      drops.push({ x: Math.random() * W, y: Math.random() * H, s: 0.18 + Math.random() * 0.25, sz: 12 + (i % 3) * 2, txt: SYM[i % SYM.length], ph: Math.random() * 6 });
    }
  }
  window.addEventListener("resize", function() { resize(); init(); });
  resize(); init();
  var t = 0;
  function tick() {
    t += 0.01;
    ctx.clearRect(0, 0, W, H);
    for (var i = 0; i < drops.length; i++) {
      var d = drops[i];
      d.y += d.s;
      if (d.y > H + 30) { d.y = -20; d.x = Math.random() * W; }
      ctx.font = "italic " + d.sz + "px Newsreader, Georgia, serif";
      ctx.fillStyle = (i % 9 === 0) ? "rgba(255,30,60,0.065)" : "rgba(235,235,245,0.045)";
      ctx.fillText(d.txt, d.x + Math.sin(t + d.ph) * 6, d.y);
    }
    requestAnimationFrame(tick);
  }
  tick();
})();

/* Main GPU-Glossary Style Encyclopedia Controller */
(function() {
  var bpData = null;
  var fullData = null;
  var stmtById = {};
  var currentView = { type: "overview" }; // overview | target | chapter | stmt | top_cited | rosetta | hubs | cone | search
  var activeChapterFilter = "major";
  var navHistory = [];

  function esc(s) {
    return String(s == null ? "" : s)
      .replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;").replace(/"/g, "&quot;");
  }

  function tierCls(t) {
    if (t === "Verified Spine Anchor") return "spine";
    if (t === "Direct Lean Match") return "direct";
    if (t === "Chapter Subtree Scope") return "subtree";
    return "outside";
  }

  function fetchJson(rel, raw) {
    return fetch(rel).then(function(r) {
      if (!r.ok) throw new Error(r.status);
      return r.json();
    }).catch(function() {
      return fetch(raw).then(function(r) { return r.json(); });
    });
  }

  function renderMath(el) {
    if (window.renderMathInElement && el) {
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

  function scrollTop() {
    var sc = document.getElementById("reader-scroll");
    if (sc) sc.scrollTop = 0;
  }

  function renderSidebar() {
    var box = document.getElementById("sb-tree");
    if (!box || !bpData) return;

    function btn(idKey, label, num, meta, viewObj) {
      var isAct = (currentView.type === viewObj.type && (viewObj.num == null || currentView.num === viewObj.num));
      return '<button class="sb-item ' + (isAct ? 'active' : '') + '" data-v="' + esc(idKey) + '">' +
        '<span style="display:flex;gap:8px;align-items:baseline;">' +
        (num ? '<span class="sb-num">' + esc(num) + '</span>' : '') +
        '<span>' + esc(label) + '</span></span>' +
        (meta ? '<span class="sb-meta">' + esc(meta) + '</span>' : '') +
        '</button>';
    }

    var html = '<div class="sb-group">Start Here</div>';
    html += btn("overview", "Overview & Telemetry", "", "896 pp", { type: "overview" });
    html += btn("target", "Exact Target Statement", "", "WeakBSD", { type: "target" });
    html += btn("top_cited", "Most-Cited Paper Spine", "", "Top 15", { type: "top_cited" });

    var lastPart = "";
    bpData.chapters.forEach(function(ch) {
      if (ch.part !== lastPart) {
        lastPart = ch.part;
        html += '<div class="sb-group">' + esc(ch.part) + '</div>';
      }
      html += btn("ch:" + ch.num, ch.title, String(ch.num).padStart(2, "0"), ch.statement_count + "", { type: "chapter", num: ch.num });
    });

    html += '<div class="sb-group">Lean 4 Codebase Tools</div>';
    html += btn("rosetta", "Rosetta Stone Glossary", "", "18 defs", { type: "rosetta" });
    html += btn("hubs", "Top 110 Hub Modules", "", "Fan-in", { type: "hubs" });
    html += btn("cone", "All 13,162 Cone Files", "", "Search", { type: "cone" });

    box.innerHTML = html;
    box.querySelectorAll(".sb-item").forEach(function(el) {
      el.addEventListener("click", function() {
        var k = el.getAttribute("data-v");
        if (k.indexOf("ch:") === 0) {
          go({ type: "chapter", num: parseInt(k.slice(3), 10) });
        } else {
          go({ type: k });
        }
      });
    });
  }

  function go(view, skipHist) {
    if (!skipHist && currentView) navHistory.push(currentView);
    currentView = view;
    renderSidebar();
    renderMain();
    scrollTop();
  }

  function mountEmblemCanvas() {
    var canvas = document.getElementById("emblem-canvas");
    if (!canvas) return;
    var ctx = canvas.getContext("2d");
    var dpr = Math.min(window.devicePixelRatio || 1, 2);
    var mouse = { x: -999, y: -999 };
    var pts = [];

    function resize() {
      var r = canvas.getBoundingClientRect();
      canvas.width = Math.max(1, Math.floor(r.width * dpr));
      canvas.height = Math.max(1, Math.floor(r.height * dpr));
      ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    }
    resize();
    canvas.addEventListener("mousemove", function(e) {
      var r = canvas.getBoundingClientRect();
      mouse.x = e.clientX - r.left; mouse.y = e.clientY - r.top;
    });
    canvas.addEventListener("mouseleave", function() { mouse.x = -999; mouse.y = -999; });

    // Elliptic curve y^2 = x^3 - x + 0.65 rendered as an interactive luminous dot-matrix emblem
    var w0 = canvas.width / dpr, h0 = canvas.height / dpr;
    for (var gx = 28; gx < w0 - 28; gx += 12) {
      for (var gy = 22; gy < h0 - 22; gy += 12) {
        var x = (gx - w0 * 0.5) / 115;
        var y = (gy - h0 * 0.5) / 85;
        var rhs = x * x * x - x + 0.52;
        var dCurve = Math.abs(y * y - rhs);
        if (dCurve < 0.28 || (Math.abs(x) < 0.04 && Math.abs(y) < 1.15) || (Math.abs(y) < 0.04 && Math.abs(x) < 2.2)) {
          pts.push({ x: gx, y: gy, onCurve: dCurve < 0.28, ph: gx * 0.05 + gy * 0.05 });
        }
      }
    }

    var t = 0;
    function frame() {
      if (!document.getElementById("emblem-canvas")) return;
      t += 0.03;
      var w = canvas.width / dpr, h = canvas.height / dpr;
      ctx.clearRect(0, 0, w, h);
      for (var i = 0; i < pts.length; i++) {
        var p = pts[i];
        var dist = Math.hypot(p.x - mouse.x, p.y - mouse.y);
        var boost = dist < 110 ? (1 - dist / 110) : 0;
        var wave = 0.5 + 0.5 * Math.sin(t * 2 + p.ph);
        if (p.onCurve) {
          var a = 0.35 + 0.45 * wave + boost * 0.5;
          ctx.fillStyle = "rgba(255, " + Math.floor(30 + 180 * boost) + ", " + Math.floor(60 + 160 * boost) + ", " + Math.min(1, a).toFixed(2) + ")";
          var sz = 3.2 + boost * 2.5;
          ctx.fillRect(p.x - sz / 2, p.y - sz / 2, sz, sz);
        } else {
          ctx.fillStyle = "rgba(255,255,255," + (0.1 + boost * 0.3).toFixed(2) + ")";
          ctx.fillRect(p.x - 1.2, p.y - 1.2, 2.4, 2.4);
        }
      }
      requestAnimationFrame(frame);
    }
    frame();
  }

  function renderMain() {
    var el = document.getElementById("reader");
    if (!el || !bpData) return;

    if (currentView.type === "overview") {
      var m = bpData.meta;
      var matched = (m.by_tier["Verified Spine Anchor"] || 0) + (m.by_tier["Direct Lean Match"] || 0);
      el.innerHTML =
        '<div class="crumb">/human-readable / bsd-blueprint</div>' +
        '<h1 class="doc-h1">Birch and Swinnerton-Dyer<br>Paper-to-Lean Blueprint</h1>' +
        '<p class="doc-lead">OpenAI published an 896-page manuscript and 13,162 Lean 4 files for the weak BSD rank equality, with zero cross-links between them. This encyclopedia parses every chapter, 597 formal statements, and 349 internal paper citations, bridging them directly to verified Lean 4 code.</p>' +
        '<div class="emblem-stage">' +
          '<canvas id="emblem-canvas"></canvas>' +
          '<div class="emblem-foot"><span>E(ℚ) : y² = x³ - x + c  ·  rank E(ℚ) = ord_{s=1} L(E, s)</span><span>Move cursor across curve</span></div>' +
        '</div>' +
        '<div class="tel-grid">' +
          '<div class="tel-cell"><div class="tel-val">13,162</div><div class="tel-lbl">Exact WeakBSD Cone Files (1,818,206 lines)</div></div>' +
          '<div class="tel-cell"><div class="tel-val">0</div><div class="tel-lbl">Static sorry, custom axiom, or unsafe hits</div></div>' +
          '<div class="tel-cell"><div class="tel-val">' + matched + ' / ' + m.total_statements + '</div><div class="tel-lbl">Paper Statements Anchored to Lean 4</div></div>' +
          '<div class="tel-cell"><div class="tel-val crimson">nanoda: false</div><div class="tel-lbl">Disabled in OpenAI BSD.json; 4-kernel binary replay pending</div></div>' +
        '</div>' +
        '<div style="display:flex;gap:12px;flex-wrap:wrap;">' +
          '<button class="btn-white" id="start-ch1">Start Reading Chapter 1 -&gt;</button>' +
          '<button class="pill" id="jump-main-thm">Jump to Main Theorem (thm:main)</button>' +
          '<button class="pill" id="jump-rosetta">Open Rosetta Stone</button>' +
        '</div>';
      mountEmblemCanvas();
      document.getElementById("start-ch1").addEventListener("click", function() { go({ type: "chapter", num: 1 }); });
      document.getElementById("jump-main-thm").addEventListener("click", function() { go({ type: "stmt", id: "thm:main" }); });
      document.getElementById("jump-rosetta").addEventListener("click", function() { go({ type: "rosetta" }); });
      return;
    }

    if (currentView.type === "target") {
      el.innerHTML =
        '<div class="crumb">/human-readable / bsd-blueprint / target-statement</div>' +
        '<h1 class="doc-h1">Exact Target Statement (WeakBSD)</h1>' +
        '<p class="doc-lead">Every symbol in the challenge statement comes directly from standard Mathlib with zero custom specification definitions. That eliminates specification gaming at the theorem boundary.</p>' +
        '<div class="lean-block">' +
          '<div class="lean-block-head"><span class="lean-mod">ComparatorChallenges/BSD.lean · WeierstrassCurve.Affine.Rat.weakBSD</span><a class="lean-gh" href="https://github.com/openai/math/blob/main/lean/ComparatorChallenges/BSD.lean" target="_blank" rel="noopener">Open on GitHub</a></div>' +
          '<pre class="lean-code">def HasMeromorphicContinuation (E : WeierstrassCurve K) (L : ℂ → ℂ) : Prop :=\n  Meromorphic L ∧ ∀ s : ℂ, 3 / 2 < s.re → L s = E.LSeries s\n\ndef WeakBSD : Prop :=\n  ∃ L : ℂ → ℂ,\n    HasMeromorphicContinuation E L ∧\n    meromorphicOrderAt L 1 = Module.finrank ℤ E.Point\n\ntheorem weakBSD (E : Affine ℚ) [E.IsElliptic] : E.WeakBSD</pre>' +
        '</div>' +
        '<div class="sec-h2">Honest Verification Status</div>' +
        '<div class="tel-grid" style="grid-template-columns:repeat(2,1fr);">' +
          '<div class="tel-cell"><div class="tel-val">Static Audit: Clean</div><div class="tel-lbl">0 static sorry, 0 custom axiom, 0 native_decide, 0 unsafe across all 13,162 cone files.</div></div>' +
          '<div class="tel-cell"><div class="tel-val crimson">Binary Replay: Pending</div><div class="tel-lbl">OpenAI BSD.json set enable_nanoda: false and shipped no prebuilt .olean cache. Full 4-kernel binary replay requires compiling all 13,162 files on a high-RAM server.</div></div>' +
        '</div>';
      return;
    }

    if (currentView.type === "chapter") {
      var ch = bpData.chapters.find(function(c) { return c.num === currentView.num; });
      if (!ch) return;
      var stmts = bpData.statements.filter(function(s) {
        if (s.chapter !== ch.num) return false;
        if (activeChapterFilter === "major") return ["Theorem", "Proposition", "Conjecture", "Assumption"].indexOf(s.kind) !== -1;
        if (activeChapterFilter === "lemmas") return ["Lemma", "Corollary"].indexOf(s.kind) !== -1;
        if (activeChapterFilter === "defs") return s.kind === "Definition";
        return true;
      });
      if (activeChapterFilter === "cited") {
        stmts = bpData.statements.filter(function(s) { return s.chapter === ch.num; });
        stmts.sort(function(a, b) { return b.used_by.length - a.used_by.length; });
      }

      var leanInfo = ch.lean_files > 0 ? (ch.lean_files.toLocaleString() + " Lean files in WeakBSD cone") : "Outside WeakBSD transitive cone (applications)";
      var html =
        '<div class="crumb"><button id="c-home">/human-readable</button> / <span>chapter-' + String(ch.num).padStart(2, "0") + '</span></div>' +
        '<h1 class="doc-h1">Chapter ' + ch.num + '. ' + esc(ch.title) + '</h1>' +
        '<p class="doc-lead">' + esc(ch.part) + ' · ' + ch.statement_count + ' formal statements starting at main.tex L' + ch.start_line + ' · ' + esc(leanInfo) + '.</p>' +
        '<div class="pill-row" id="ch-pills">' +
          '<button class="pill ' + (activeChapterFilter === "major" ? "active" : "") + '" data-f="major">Theorems &amp; Propositions</button>' +
          '<button class="pill ' + (activeChapterFilter === "lemmas" ? "active" : "") + '" data-f="lemmas">Lemmas &amp; Corollaries</button>' +
          '<button class="pill ' + (activeChapterFilter === "defs" ? "active" : "") + '" data-f="defs">Definitions</button>' +
          '<button class="pill ' + (activeChapterFilter === "cited" ? "active" : "") + '" data-f="cited">Most Cited</button>' +
          '<button class="pill ' + (activeChapterFilter === "all" ? "active" : "") + '" data-f="all">All (' + ch.statement_count + ')</button>' +
        '</div>' +
        '<div class="stmt-list">';

      if (!stmts.length) {
        html += '<div style="padding:24px 0;color:var(--muted);">No statements match this filter in Chapter ' + ch.num + '. Switch to All to see every statement.</div>';
      } else {
        stmts.forEach(function(s) {
          var tc = tierCls(s.lean_tier);
          var rightTxt = s.used_by.length ? ("cited " + s.used_by.length + "x") : ("L" + s.tex_line);
          html += '<button class="stmt-row" data-sid="' + esc(s.id) + '">' +
            '<div class="sr-kind"><span class="dot ' + tc + '"></span>' + esc(s.kind + ' ' + s.num) + '</div>' +
            '<div><div class="sr-title">' + esc(s.title || s.id) + '</div><div class="sr-sub">' + esc(s.lean_tier) + (s.has_proof ? (' · Proof: ' + s.proof_lines + ' lines') : '') + '</div></div>' +
            '<div class="sr-right">' + esc(rightTxt) + ' -&gt;</div>' +
            '</button>';
        });
      }
      html += '</div>';
      el.innerHTML = html;

      document.getElementById("c-home").addEventListener("click", function() { go({ type: "overview" }); });
      el.querySelectorAll("#ch-pills .pill").forEach(function(p) {
        p.addEventListener("click", function() { activeChapterFilter = p.getAttribute("data-f"); renderMain(); });
      });
      el.querySelectorAll(".stmt-row").forEach(function(r) {
        r.addEventListener("click", function() { go({ type: "stmt", id: r.getAttribute("data-sid") }); });
      });
      return;
    }

    if (currentView.type === "stmt") {
      var s = stmtById[currentView.id];
      if (!s) return;
      var ch2 = bpData.chapters.find(function(c) { return c.num === s.chapter; });
      var tc2 = tierCls(s.lean_tier);

      var html2 =
        '<div class="crumb"><button id="c-home">/human-readable</button> / <button id="c-ch">chapter-' + String(s.chapter).padStart(2, "0") + '</button> / <span>' + esc(s.id) + '</span></div>' +
        '<div class="tag-row">' +
          '<span class="tag ' + tc2 + '">' + esc(s.lean_tier) + '</span>' +
          '<span class="tag">Chapter ' + s.chapter + ': ' + esc(ch2 ? ch2.title : '') + '</span>' +
          '<span class="tag">main.tex L' + s.tex_line + '</span>' +
          (s.has_proof ? '<span class="tag">Proof: ' + s.proof_lines + ' lines</span>' : '') +
        '</div>' +
        '<h1 class="doc-h1">' + esc(s.kind + ' ' + s.num) + (s.title ? (': ' + esc(s.title)) : '') + '</h1>' +
        '<div class="math-card" id="stmt-math">' + esc(s.latex) + '</div>';

      html2 += '<div class="sec-h2">Paper Dependency Graph (Click to Jump)</div>';
      if (s.uses.length) {
        html2 += '<div style="font-size:0.84rem;color:var(--muted);margin-bottom:8px;">Uses (' + s.uses.length + ' upstream statements):</div><div class="dep-chips">';
        s.uses.forEach(function(uid) {
          var u = stmtById[uid];
          if (!u) return;
          html2 += '<button class="dep-chip" data-jump="' + esc(uid) + '">' + esc(u.kind + ' ' + u.num + (u.title ? (': ' + u.title) : '')) + '</button>';
        });
        html2 += '</div>';
      }
      if (s.used_by.length) {
        html2 += '<div style="font-size:0.84rem;color:var(--muted);margin-bottom:8px;">Used By (' + s.used_by.length + ' downstream statements):</div><div class="dep-chips">';
        s.used_by.forEach(function(did) {
          var d = stmtById[did];
          if (!d) return;
          html2 += '<button class="dep-chip" data-jump="' + esc(did) + '">' + esc(d.kind + ' ' + d.num + (d.title ? (': ' + d.title) : '')) + '</button>';
        });
        html2 += '</div>';
      }
      if (!s.uses.length && !s.used_by.length) {
        html2 += '<div style="font-size:0.88rem;color:var(--dim);margin-bottom:12px;">No direct \\ref/\\cref edges to other numbered statements recorded in this block.</div>';
      }

      html2 += '<div class="sec-h2">Lean 4 Formalization Bridge</div>';
      html2 += '<p style="font-size:0.92rem;color:#a1a1aa;margin:0 0 16px;line-height:1.55;">' + esc(s.lean_note) + '</p>';

      if (s.lean_anchors && s.lean_anchors.length) {
        s.lean_anchors.forEach(function(a) {
          var terms = (a.matched_terms && a.matched_terms.length) ? ('Matched terms: ' + a.matched_terms.join(", ")) : "";
          html2 += '<div class="lean-block">' +
            '<div class="lean-block-head"><span class="lean-mod">' + esc(a.mod) + ' : L' + a.line + '</span>' +
            '<a class="lean-gh" href="' + esc(a.url) + '" target="_blank" rel="noopener">Open on GitHub</a></div>' +
            '<pre class="lean-code">' + esc(a.sig || a.decl) + (terms ? ('\n-- ' + terms) : '') + '</pre>' +
            '</div>';
        });
      }

      el.innerHTML = html2;
      renderMath(document.getElementById("stmt-math"));
      document.getElementById("c-home").addEventListener("click", function() { go({ type: "overview" }); });
      document.getElementById("c-ch").addEventListener("click", function() { go({ type: "chapter", num: s.chapter }); });
      el.querySelectorAll(".dep-chip").forEach(function(chp) {
        chp.addEventListener("click", function() { go({ type: "stmt", id: chp.getAttribute("data-jump") }); });
      });
      return;
    }

    if (currentView.type === "top_cited") {
      var list = bpData.meta.top_paper_hubs || [];
      var h = '<div class="crumb">/human-readable / most-cited-spine</div>' +
        '<h1 class="doc-h1">Most-Cited Load-Bearing Theorems</h1>' +
        '<p class="doc-lead">Ranked by how many later proofs in the 896-page manuscript explicitly cite them via \\ref or \\cref. Click any theorem to read its statement and Lean 4 anchor.</p>' +
        '<div class="stmt-list">';
      list.forEach(function(item) {
        var s = stmtById[item.id];
        var tc = s ? tierCls(s.lean_tier) : "subtree";
        h += '<button class="stmt-row" data-sid="' + esc(item.id) + '">' +
          '<div class="sr-kind"><span class="dot ' + tc + '"></span>' + esc(item.kind + ' ' + item.num) + '</div>' +
          '<div><div class="sr-title">' + esc(item.title || item.id) + '</div><div class="sr-sub">Chapter ' + item.chapter + ' · ' + esc(s ? s.lean_tier : '') + '</div></div>' +
          '<div class="sr-right">cited ' + item.used_by_count + 'x -&gt;</div>' +
          '</button>';
      });
      h += '</div>';
      el.innerHTML = h;
      el.querySelectorAll(".stmt-row").forEach(function(r) {
        r.addEventListener("click", function() { go({ type: "stmt", id: r.getAttribute("data-sid") }); });
      });
      return;
    }

    if (currentView.type === "rosetta") {
      var rlist = (fullData && fullData.rosetta) ? fullData.rosetta : [];
      var h2 = '<div class="crumb">/human-readable / rosetta-stone</div>' +
        '<h1 class="doc-h1">Rosetta Stone: Decoding OpenAI\'s Internal Lean Names</h1>' +
        '<p class="doc-lead">AI-generated Lean 4 proofs introduce compact internal abstractions like CalBase, PadSupply, Rig, and IsoSatService. Each entry below pairs the raw Lean definition directly from openai/math with its exact file location.</p>';
      rlist.forEach(function(item) {
        var name = item.name || item.symbol || "Symbol";
        var mod = item.module || item.mod || "";
        var line = item.line || 1;
        var snip = item.snippet || item.code || item.sig || "";
        var gh = "https://github.com/openai/math/blob/main/lean/" + mod.replace(/\./g, "/") + ".lean#L" + line;
        h2 += '<div class="rosetta-card">' +
          '<div class="rosetta-head"><span class="rosetta-name">' + esc(name) + '</span><span class="rosetta-role">' + esc(item.kind || "definition") + '</span></div>' +
          (item.plain ? '<p class="rosetta-desc">' + esc(item.plain) + '</p>' : '') +
          '<div class="lean-block"><div class="lean-block-head"><span class="lean-mod">' + esc(mod) + ' : L' + line + '</span><a class="lean-gh" href="' + esc(gh) + '" target="_blank" rel="noopener">Open on GitHub</a></div>' +
          '<pre class="lean-code">' + esc(snip) + '</pre></div></div>';
      });
      el.innerHTML = h2;
      return;
    }

    if (currentView.type === "hubs") {
      var hubs = (fullData && fullData.hubs) ? fullData.hubs : [];
      var h3 = '<div class="crumb">/human-readable / top-hubs</div>' +
        '<h1 class="doc-h1">Top 110 Load-Bearing Lean Modules</h1>' +
        '<p class="doc-lead">Ranked by fan-in (how many other modules inside the 13,162-file WeakBSD cone directly import them). If you want to audit the proof infrastructure, start here.</p>' +
        '<table class="cone-tbl"><thead><tr><th>Module</th><th>Fan-In</th><th>Depth</th><th>Lines</th><th>Source</th></tr></thead><tbody>';
      hubs.slice(0, 110).forEach(function(hb) {
        var mod = hb.module || hb.mod || "";
        var fullMod = mod.indexOf("OAI.") === 0 ? mod : ("OAI.NumberTheory." + mod);
        var gh = "https://github.com/openai/math/blob/main/lean/" + fullMod.replace(/\./g, "/") + ".lean";
        h3 += '<tr><td>' + esc(mod) + '</td><td>' + (hb.fan_in || 0) + '</td><td>' + (hb.depth || 0) + '</td><td>' + (hb.lines || 0) + '</td><td><a href="' + esc(gh) + '" target="_blank" rel="noopener">GitHub -&gt;</a></td></tr>';
      });
      h3 += '</tbody></table>';
      el.innerHTML = h3;
      return;
    }

    if (currentView.type === "cone") {
      var cone = (fullData && fullData.all_cone) ? fullData.all_cone : [];
      el.innerHTML =
        '<div class="crumb">/human-readable / all-13162-cone-files</div>' +
        '<h1 class="doc-h1">Search All 13,162 WeakBSD Cone Files</h1>' +
        '<p class="doc-lead">Every Lean 4 file transitively imported by WeierstrassCurve.Affine.Rat.weakBSD. Zero static sorry, zero custom axioms, zero unsafe declarations.</p>' +
        '<input type="text" id="cone-q" class="sb-search" style="max-width:460px;margin-bottom:20px;" placeholder="Filter by module, chapter (C12), or theorem name...">' +
        '<div id="cone-count" style="font-family:var(--mono);font-size:0.76rem;color:var(--muted);margin-bottom:12px;"></div>' +
        '<table class="cone-tbl"><thead><tr><th>Module</th><th>Depth</th><th>Fan-In</th><th>Lines</th><th>Key Declarations</th></tr></thead><tbody id="cone-tbody"></tbody></table>';

      function drawCone() {
        var q = (document.getElementById("cone-q").value || "").trim().toLowerCase();
        var filtered = cone.filter(function(r) {
          if (!q) return true;
          return (String(r[0]) + " " + String(r[4] || "")).toLowerCase().indexOf(q) !== -1;
        });
        document.getElementById("cone-count").textContent = "Showing first " + Math.min(80, filtered.length) + " of " + filtered.length.toLocaleString() + " matching files";
        var tb = document.getElementById("cone-tbody");
        var out = "";
        filtered.slice(0, 80).forEach(function(r) {
          var mod = String(r[0]);
          var fullMod = mod.indexOf("OAI.") === 0 ? mod : ("OAI.NumberTheory." + mod);
          var gh = "https://github.com/openai/math/blob/main/lean/" + fullMod.replace(/\./g, "/") + ".lean";
          out += '<tr><td><a href="' + esc(gh) + '" target="_blank" rel="noopener">' + esc(mod) + '</a></td><td>' + r[1] + '</td><td>' + r[2] + '</td><td>' + r[3] + '</td><td style="color:var(--muted);">' + esc(String(r[4] || "").slice(0, 64)) + '</td></tr>';
        });
        tb.innerHTML = out;
      }
      document.getElementById("cone-q").addEventListener("input", drawCone);
      drawCone();
      return;
    }

    if (currentView.type === "search") {
      var q = (currentView.q || "").trim().toLowerCase();
      var hits = bpData.statements.filter(function(s) {
        return (s.id + " " + s.num + " " + s.kind + " " + s.title + " " + s.latex).toLowerCase().indexOf(q) !== -1;
      }).slice(0, 60);
      var hs = '<div class="crumb">/human-readable / search</div>' +
        '<h1 class="doc-h1">Search Results: "' + esc(currentView.q) + '"</h1>' +
        '<p class="doc-lead">Showing ' + hits.length + ' matching statements across all 16 chapters.</p>' +
        '<div class="stmt-list">';
      hits.forEach(function(s) {
        hs += '<button class="stmt-row" data-sid="' + esc(s.id) + '">' +
          '<div class="sr-kind"><span class="dot ' + tierCls(s.lean_tier) + '"></span>' + esc(s.kind + ' ' + s.num) + '</div>' +
          '<div><div class="sr-title">' + esc(s.title || s.id) + '</div><div class="sr-sub">Chapter ' + s.chapter + ' · ' + esc(s.lean_tier) + '</div></div>' +
          '<div class="sr-right">Open -&gt;</div></button>';
      });
      hs += '</div>';
      el.innerHTML = hs;
      el.querySelectorAll(".stmt-row").forEach(function(r) {
        r.addEventListener("click", function() { go({ type: "stmt", id: r.getAttribute("data-sid") }); });
      });
    }
  }

  document.getElementById("sb-search").addEventListener("input", function() {
    var val = this.value.trim();
    if (val.length >= 2) {
      go({ type: "search", q: val }, true);
    } else if (currentView.type === "search") {
      go({ type: "overview" }, true);
    }
  });

  Promise.all([
    fetchJson("data/bsd_blueprint.json", "https://raw.githubusercontent.com/Maxirex2609/Tarski/main/docs/data/bsd_blueprint.json"),
    fetchJson("data/bsd_full_graph.json", "https://raw.githubusercontent.com/Maxirex2609/Tarski/main/docs/data/bsd_full_graph.json")
  ]).then(function(res) {
    bpData = res[0];
    fullData = res[1];
    bpData.statements.forEach(function(s) { stmtById[s.id] = s; });
    renderSidebar();
    renderMain();
  }).catch(function(err) {
    document.getElementById("reader").textContent = "Failed to load blueprint data: " + err;
  });
})();
</script>
</body>
</html>
'''

HTML = HTML.replace("__TARSKI_LOGO__", TARSKI_LOGO_SVG, 1)
assert "\u2014" not in HTML and "\u2013" not in HTML, "Em/en dash detected!"

with open(PROOFS_PATH, "w", encoding="utf-8") as f:
    f.write(HTML)
print(f"Wrote TARSKI v3.2 GPU-Glossary Blueprint Shell to {PROOFS_PATH} ({len(HTML):,} bytes)")
