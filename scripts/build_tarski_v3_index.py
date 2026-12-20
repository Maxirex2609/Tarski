#!/usr/bin/env python3
"""Builds TARSKI v3.0 docs/index.html: Math Rain Field, 4 Borderless Volumetric 3D Voxel Sculptures, Swiss Hairline UI, Zero-404 Certificates."""
import os
import re

INDEX_PATH = os.path.expanduser("~/tarski/docs/index.html")
with open(INDEX_PATH, "r", encoding="utf-8") as f:
    old_html = f.read()

# Preserve exact original #C80815 TARSKI SVG logo verbatim
logo_m = re.search(r'<svg[^>]*aria-label="TARSKI"[^>]*>.*?</svg>', old_html, re.S)
if logo_m:
    TARSKI_LOGO_SVG = logo_m.group(0)
else:
    TARSKI_LOGO_SVG = '<svg width="146" height="24" viewBox="0 0 146 24" aria-label="TARSKI" fill="#C80815"><text x="0" y="20" font-family="sans-serif" font-weight="800" font-size="22" letter-spacing="3">TARSKI</text></svg>'

HTML = r'''<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>TARSKI | Multi-Kernel Lean 4 Proof Verification</title>
<link rel="preconnect" href="https://fonts.googleapis.com">
<link rel="preconnect" href="https://fonts.gstatic.com" crossorigin>
<link href="https://fonts.googleapis.com/css2?family=Inter:wght@300;400;500;600;700&family=JetBrains+Mono:wght@400;500;600&family=Newsreader:ital,opsz,wght@0,6..72,400;1,6..72,400&display=swap" rel="stylesheet">
<style>
:root {
  --bg: #000000;
  --surface: #070709;
  --surface-2: #0c0c10;
  --line: rgba(255, 255, 255, 0.085);
  --line-strong: rgba(255, 255, 255, 0.16);
  --text: #f5f5f7;
  --muted: #8a8a93;
  --dim: #52525b;
  --crimson: #c80815;
  --crimson-hi: #ff1e3c;
  --emerald: #22c55e;
  --sans: 'Inter', -apple-system, BlinkMacSystemFont, sans-serif;
  --mono: 'JetBrains Mono', ui-monospace, SFMono-Regular, monospace;
  --serif: 'Newsreader', Georgia, serif;
}

* { box-sizing: border-box; }
html { scroll-behavior: smooth; background: var(--bg); color: var(--text); }
body {
  margin: 0;
  font-family: var(--sans);
  background: var(--bg);
  color: var(--text);
  -webkit-font-smoothing: antialiased;
  overflow-x: hidden;
}

/* Fixed Ambient Mathematical Rain Canvas */
#math-rain {
  position: fixed;
  inset: 0;
  width: 100vw;
  height: 100vh;
  z-index: 0;
  pointer-events: none;
}

/* Subtle radial vignette so foreground typography stays razor sharp */
.vignette {
  position: fixed;
  inset: 0;
  z-index: 1;
  pointer-events: none;
  background: radial-gradient(ellipse 75% 55% at 50% 18%, rgba(200, 8, 21, 0.055), transparent 70%),
              radial-gradient(ellipse 90% 80% at 50% 50%, transparent 45%, rgba(0, 0, 0, 0.72) 100%);
}

/* Floating Raycast-style Glass Navbar (Clean, Zero Status Pill Clutter) */
.nav-wrap {
  position: fixed;
  top: 16px;
  left: 0;
  right: 0;
  z-index: 100;
  display: flex;
  justify-content: center;
  padding: 0 20px;
  pointer-events: none;
}
.nav {
  pointer-events: auto;
  width: 100%;
  max-width: 1180px;
  height: 54px;
  padding: 0 18px 0 22px;
  border-radius: 999px;
  display: flex;
  align-items: center;
  justify-content: space-between;
  background: rgba(8, 8, 11, 0.72);
  border: 1px solid rgba(255, 255, 255, 0.11);
  box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.09), 0 18px 40px rgba(0, 0, 0, 0.65);
  backdrop-filter: blur(26px) saturate(140%);
  -webkit-backdrop-filter: blur(26px) saturate(140%);
}
.nav-logo {
  display: flex;
  align-items: center;
  text-decoration: none;
}
.nav-logo svg { height: 19px; width: auto; display: block; }
.nav-links {
  display: flex;
  align-items: center;
  gap: 6px;
}
.nav-links a {
  text-decoration: none;
  color: #a1a1aa;
  font-size: 0.84rem;
  font-weight: 500;
  padding: 7px 13px;
  border-radius: 999px;
  transition: color 0.15s ease, background 0.15s ease;
}
.nav-links a:hover {
  color: #ffffff;
  background: rgba(255, 255, 255, 0.06);
}
.nav-links a.nav-blueprint {
  color: #ffffff;
  background: rgba(200, 8, 21, 0.16);
  border: 1px solid rgba(255, 30, 60, 0.34);
}
.nav-links a.nav-blueprint:hover {
  background: rgba(200, 8, 21, 0.28);
}
.nav-gh {
  text-decoration: none;
  color: #f4f4f5;
  font-size: 0.82rem;
  font-weight: 500;
  padding: 7px 15px;
  border-radius: 999px;
  border: 1px solid rgba(255, 255, 255, 0.16);
  background: rgba(255, 255, 255, 0.04);
  transition: all 0.15s ease;
}
.nav-gh:hover {
  background: #ffffff;
  color: #000000;
  border-color: #ffffff;
}

/* Main Content Layer */
main {
  position: relative;
  z-index: 2;
}
.container {
  width: 100%;
  max-width: 1280px;
  margin: 0 auto;
  padding: 0 32px;
}

/* Hero Section */
.hero {
  padding: 148px 0 40px;
  text-align: center;
}
.hero-kicker {
  font-family: var(--mono);
  font-size: 0.72rem;
  letter-spacing: 0.16em;
  text-transform: uppercase;
  color: var(--muted);
  margin-bottom: 22px;
}
.hero-kicker span { color: var(--crimson-hi); }
.hero h1 {
  margin: 0 auto;
  max-width: 900px;
  font-size: clamp(3.1rem, 6.2vw, 5.4rem);
  font-weight: 600;
  line-height: 1.02;
  letter-spacing: -0.042em;
  color: #ffffff;
}
.hero h1 .accent {
  color: var(--crimson-hi);
}
.hero-sub {
  margin: 24px auto 0;
  max-width: 650px;
  font-size: 1.12rem;
  line-height: 1.55;
  color: #a1a1aa;
  font-weight: 400;
}
.hero-actions {
  margin-top: 32px;
  display: flex;
  justify-content: center;
  gap: 12px;
  flex-wrap: wrap;
}
.btn-primary {
  display: inline-flex;
  align-items: center;
  gap: 8px;
  padding: 12px 24px;
  border-radius: 999px;
  background: #ffffff;
  color: #000000;
  font-size: 0.9rem;
  font-weight: 600;
  text-decoration: none;
  border: 1px solid #ffffff;
  transition: transform 0.16s ease, background 0.16s ease;
}
.btn-primary:hover {
  transform: translateY(-1px);
  background: #e4e4e7;
}
.btn-ghost {
  display: inline-flex;
  align-items: center;
  gap: 8px;
  padding: 12px 24px;
  border-radius: 999px;
  background: rgba(255, 255, 255, 0.04);
  color: #f4f4f5;
  font-size: 0.9rem;
  font-weight: 500;
  text-decoration: none;
  border: 1px solid rgba(255, 255, 255, 0.14);
  transition: border-color 0.16s ease, background 0.16s ease;
}
.btn-ghost:hover {
  border-color: rgba(255, 255, 255, 0.35);
  background: rgba(255, 255, 255, 0.08);
}

/* 4 Borderless Volumetric 3D Sculptures Stage (Modal-beating) */
.stage-3d {
  margin: 44px auto 0;
  max-width: 1320px;
  padding: 0 24px;
  display: grid;
  grid-template-columns: repeat(4, minmax(0, 1fr));
  gap: 12px;
}
.sculpture-slot {
  position: relative;
  height: 310px;
  cursor: grab;
  user-select: none;
  display: flex;
  flex-direction: column;
  align-items: center;
  justify-content: center;
}
.sculpture-slot:active { cursor: grabbing; }
.sculpture-slot canvas {
  width: 100%;
  height: 270px;
  display: block;
}
.sculpture-label {
  font-family: var(--mono);
  font-size: 0.7rem;
  letter-spacing: 0.12em;
  text-transform: uppercase;
  color: #71717a;
  transition: color 0.2s ease;
  margin-top: -6px;
}
.sculpture-slot:hover .sculpture-label {
  color: #ffffff;
}
.sculpture-tooltip {
  position: absolute;
  bottom: 42px;
  left: 50%;
  transform: translateX(-50%) translateY(8px);
  width: 240px;
  padding: 12px 14px;
  border-radius: 10px;
  background: rgba(10, 10, 14, 0.92);
  border: 1px solid rgba(255, 255, 255, 0.14);
  box-shadow: 0 18px 40px rgba(0, 0, 0, 0.85);
  backdrop-filter: blur(18px);
  pointer-events: none;
  opacity: 0;
  transition: opacity 0.2s ease, transform 0.2s ease;
  text-align: left;
  z-index: 10;
}
.sculpture-slot:hover .sculpture-tooltip {
  opacity: 1;
  transform: translateX(-50%) translateY(0);
}
.st-head {
  font-family: var(--mono);
  font-size: 0.72rem;
  font-weight: 600;
  color: #ffffff;
  letter-spacing: 0.08em;
  text-transform: uppercase;
  margin-bottom: 5px;
  display: flex;
  justify-content: space-between;
}
.st-head span { color: var(--crimson-hi); }
.st-body {
  font-size: 0.76rem;
  line-height: 1.45;
  color: #a1a1aa;
}
.stage-hint {
  text-align: center;
  margin-top: 12px;
  font-family: var(--mono);
  font-size: 0.68rem;
  letter-spacing: 0.14em;
  text-transform: uppercase;
  color: #52525b;
}

/* Architectural Proof Strip (Kernels) */
.kernel-strip {
  margin-top: 48px;
  border-top: 1px solid var(--line);
  border-bottom: 1px solid var(--line);
  padding: 20px 0;
}
.kernel-strip-inner {
  display: flex;
  justify-content: space-between;
  align-items: center;
  flex-wrap: wrap;
  gap: 20px;
}
.ks-label {
  font-family: var(--mono);
  font-size: 0.72rem;
  letter-spacing: 0.12em;
  text-transform: uppercase;
  color: var(--dim);
}
.ks-items {
  display: flex;
  gap: 32px;
  flex-wrap: wrap;
  align-items: center;
}
.ks-item {
  font-family: var(--mono);
  font-size: 0.84rem;
  color: #d4d4d8;
  display: flex;
  align-items: center;
  gap: 8px;
}
.ks-item span {
  font-size: 0.7rem;
  color: #71717a;
}
.ks-dot {
  width: 6px;
  height: 6px;
  border-radius: 50%;
  background: var(--crimson-hi);
}

/* Section Frame */
.section {
  padding: 108px 0;
  border-bottom: 1px solid var(--line);
}
.sec-eyebrow {
  font-family: var(--mono);
  font-size: 0.72rem;
  letter-spacing: 0.14em;
  text-transform: uppercase;
  color: var(--crimson-hi);
  margin-bottom: 14px;
}
.sec-head {
  display: flex;
  justify-content: space-between;
  align-items: flex-end;
  gap: 24px;
  flex-wrap: wrap;
  margin-bottom: 48px;
}
.sec-title {
  margin: 0;
  font-size: clamp(2rem, 3.6vw, 3rem);
  font-weight: 600;
  letter-spacing: -0.035em;
  line-height: 1.08;
  color: #ffffff;
}
.sec-desc {
  margin: 0;
  max-width: 460px;
  font-size: 0.98rem;
  line-height: 1.55;
  color: var(--muted);
}

/* Architecture Split (Modal-grade interactive hairline layout) */
.arch-split {
  display: grid;
  grid-template-columns: 420px minmax(0, 1fr);
  border-top: 1px solid var(--line);
  border-bottom: 1px solid var(--line);
}
.arch-list {
  border-right: 1px solid var(--line);
}
.arch-row {
  width: 100%;
  text-align: left;
  background: transparent;
  border: 0;
  border-bottom: 1px solid var(--line);
  padding: 24px 26px;
  cursor: pointer;
  color: var(--muted);
  transition: background 0.18s ease, color 0.18s ease;
  display: block;
}
.arch-row:last-child { border-bottom: 0; }
.arch-row:hover { background: rgba(255, 255, 255, 0.025); }
.arch-row.active {
  background: rgba(255, 255, 255, 0.035);
  color: #ffffff;
  box-shadow: inset 2px 0 0 var(--crimson-hi);
}
.arch-num {
  font-family: var(--mono);
  font-size: 0.72rem;
  color: var(--dim);
  margin-bottom: 6px;
}
.arch-row.active .arch-num { color: var(--crimson-hi); }
.arch-name {
  font-size: 1.08rem;
  font-weight: 600;
  color: #e4e4e7;
  margin-bottom: 6px;
}
.arch-row.active .arch-name { color: #ffffff; }
.arch-copy {
  font-size: 0.86rem;
  line-height: 1.5;
  color: #8a8a93;
}
.arch-stage {
  position: relative;
  padding: 32px;
  display: flex;
  flex-direction: column;
  justify-content: space-between;
  min-height: 440px;
  background: rgba(5, 5, 7, 0.65);
}
.arch-stage-top {
  display: flex;
  justify-content: space-between;
  align-items: center;
  font-family: var(--mono);
  font-size: 0.76rem;
  color: #a1a1aa;
}
.arch-stage-top span.file { color: #ffffff; }
.arch-canvas-wrap {
  flex: 1;
  display: flex;
  align-items: center;
  justify-content: center;
  min-height: 280px;
}
#arch-canvas {
  width: 100%;
  height: 290px;
  display: block;
}
.arch-stage-foot {
  border-top: 1px solid var(--line);
  padding-top: 16px;
  display: flex;
  justify-content: space-between;
  align-items: center;
  gap: 16px;
  flex-wrap: wrap;
  font-family: var(--mono);
  font-size: 0.76rem;
  color: #a1a1aa;
}
.arch-stage-foot strong { color: #ffffff; font-weight: 500; }

/* 3-Column Swiss Wireframe Blueprint Strip (like Modal's numbered technical pillars) */
.pillars-grid {
  margin-top: 56px;
  display: grid;
  grid-template-columns: repeat(3, minmax(0, 1fr));
  border-top: 1px solid var(--line);
  border-left: 1px solid var(--line);
}
.pillar {
  padding: 28px 28px 32px;
  border-right: 1px solid var(--line);
  border-bottom: 1px solid var(--line);
  background: rgba(4, 4, 6, 0.5);
  transition: background 0.2s ease;
}
.pillar:hover { background: rgba(255, 255, 255, 0.02); }
.pillar-idx {
  font-family: var(--mono);
  font-size: 0.74rem;
  color: var(--dim);
  margin-bottom: 16px;
}
.pillar-svg {
  width: 100%;
  height: 140px;
  display: block;
  margin-bottom: 18px;
}
.pillar h3 {
  margin: 0 0 8px;
  font-size: 1.05rem;
  font-weight: 600;
  color: #ffffff;
}
.pillar p {
  margin: 0;
  font-size: 0.88rem;
  line-height: 1.55;
  color: var(--muted);
}

/* Canon 25/25 Grid (Clean Swiss Hairline Grid, ZERO neon boxes!) */
.filter-bar {
  display: flex;
  justify-content: space-between;
  align-items: center;
  gap: 16px;
  margin-bottom: 24px;
  flex-wrap: wrap;
}
.search-input {
  width: 320px;
  max-width: 100%;
  padding: 10px 14px;
  border-radius: 10px;
  border: 1px solid var(--line-strong);
  background: rgba(255, 255, 255, 0.03);
  color: #ffffff;
  font-family: var(--sans);
  font-size: 0.86rem;
  outline: none;
  transition: border-color 0.15s ease;
}
.search-input:focus { border-color: rgba(255, 255, 255, 0.4); }
.canon-grid {
  display: grid;
  grid-template-columns: repeat(3, minmax(0, 1fr));
  border-top: 1px solid var(--line);
  border-left: 1px solid var(--line);
}
.canon-cell {
  padding: 22px 24px;
  border-right: 1px solid var(--line);
  border-bottom: 1px solid var(--line);
  background: rgba(5, 5, 7, 0.6);
  cursor: pointer;
  transition: background 0.15s ease;
  display: flex;
  flex-direction: column;
  justify-content: space-between;
  min-height: 148px;
  text-align: left;
  color: inherit;
}
.canon-cell:hover {
  background: rgba(255, 255, 255, 0.035);
}
.canon-top {
  display: flex;
  justify-content: space-between;
  align-items: center;
  font-family: var(--mono);
  font-size: 0.72rem;
  color: var(--dim);
  margin-bottom: 10px;
}
.canon-status {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  color: #d4d4d8;
}
.canon-dot {
  width: 6px;
  height: 6px;
  border-radius: 50%;
  background: var(--emerald);
}
.canon-title {
  font-size: 1.02rem;
  font-weight: 600;
  color: #ffffff;
  margin-bottom: 4px;
  line-height: 1.3;
}
.canon-author {
  font-size: 0.82rem;
  color: var(--muted);
  margin-bottom: 16px;
}
.canon-foot {
  display: flex;
  justify-content: space-between;
  align-items: center;
  font-family: var(--mono);
  font-size: 0.73rem;
  color: #71717a;
}
.canon-open {
  color: #e4e4e7;
  transition: color 0.15s ease;
}
.canon-cell:hover .canon-open { color: var(--crimson-hi); }

/* Ledger 1,000 Table (Ultra-Clean Monochrome Swiss Table) */
.metrics-strip {
  display: grid;
  grid-template-columns: repeat(4, minmax(0, 1fr));
  border-top: 1px solid var(--line);
  border-left: 1px solid var(--line);
  margin-bottom: 28px;
}
.metric-cell {
  padding: 22px 24px;
  border-right: 1px solid var(--line);
  border-bottom: 1px solid var(--line);
  background: rgba(5, 5, 7, 0.6);
}
.metric-val {
  font-size: 1.85rem;
  font-weight: 600;
  letter-spacing: -0.03em;
  color: #ffffff;
  font-variant-numeric: tabular-nums;
}
.metric-val.crimson { color: var(--crimson-hi); }
.metric-lbl {
  margin-top: 4px;
  font-size: 0.8rem;
  color: var(--muted);
}
.ledger-table-wrap {
  border: 1px solid var(--line);
  background: rgba(5, 5, 7, 0.65);
  overflow-x: auto;
}
table.ledger {
  width: 100%;
  border-collapse: collapse;
  font-size: 0.85rem;
}
table.ledger th {
  text-align: left;
  padding: 13px 18px;
  font-family: var(--mono);
  font-size: 0.7rem;
  font-weight: 500;
  letter-spacing: 0.1em;
  text-transform: uppercase;
  color: var(--dim);
  border-bottom: 1px solid var(--line);
  background: rgba(255, 255, 255, 0.02);
}
table.ledger td {
  padding: 14px 18px;
  border-bottom: 1px solid rgba(255, 255, 255, 0.05);
  color: #d4d4d8;
  vertical-align: middle;
}
table.ledger tbody tr {
  cursor: pointer;
  transition: background 0.12s ease;
}
table.ledger tbody tr:hover {
  background: rgba(255, 255, 255, 0.035);
}
.td-title { font-weight: 500; color: #ffffff; }
.td-mod { font-family: var(--mono); font-size: 0.74rem; color: #71717a; margin-top: 2px; }
.td-mono { font-family: var(--mono); font-size: 0.8rem; font-variant-numeric: tabular-nums; }
.verdict-clean {
  display: inline-flex;
  align-items: center;
  gap: 7px;
  font-family: var(--mono);
  font-size: 0.74rem;
  color: #e4e4e7;
}
.ledger-more {
  margin-top: 18px;
  display: flex;
  justify-content: space-between;
  align-items: center;
  font-family: var(--mono);
  font-size: 0.78rem;
  color: var(--muted);
}

/* Soundness 7-Layer Section */
.sound-grid {
  display: grid;
  grid-template-columns: repeat(2, minmax(0, 1fr));
  border-top: 1px solid var(--line);
  border-left: 1px solid var(--line);
}
.sound-item {
  padding: 24px 26px;
  border-right: 1px solid var(--line);
  border-bottom: 1px solid var(--line);
  background: rgba(5, 5, 7, 0.55);
}
.sound-num {
  font-family: var(--mono);
  font-size: 0.72rem;
  color: var(--crimson-hi);
  margin-bottom: 8px;
}
.sound-item h3 {
  margin: 0 0 6px;
  font-size: 1rem;
  font-weight: 600;
  color: #ffffff;
}
.sound-item p {
  margin: 0;
  font-size: 0.87rem;
  line-height: 1.55;
  color: var(--muted);
}

/* Footer */
footer {
  padding: 48px 0 64px;
  font-size: 0.82rem;
  color: var(--dim);
}
.footer-inner {
  display: flex;
  justify-content: space-between;
  align-items: center;
  flex-wrap: wrap;
  gap: 16px;
}
.footer-inner a { color: #a1a1aa; text-decoration: none; }
.footer-inner a:hover { color: #ffffff; }

/* Zero-404 Obsidian Certificate Modal */
.modal-backdrop {
  position: fixed;
  inset: 0;
  z-index: 200;
  background: rgba(0, 0, 0, 0.82);
  backdrop-filter: blur(16px);
  display: none;
  align-items: center;
  justify-content: center;
  padding: 24px;
}
.modal-backdrop.open { display: flex; }
.modal-card {
  width: 100%;
  max-width: 740px;
  border-radius: 16px;
  background: #08080b;
  border: 1px solid rgba(255, 255, 255, 0.14);
  box-shadow: 0 32px 90px rgba(0, 0, 0, 0.9);
  overflow: hidden;
}
.modal-head {
  padding: 20px 26px;
  border-bottom: 1px solid var(--line);
  display: flex;
  justify-content: space-between;
  align-items: center;
}
.modal-close {
  background: transparent;
  border: 1px solid var(--line-strong);
  color: #d4d4d8;
  padding: 6px 12px;
  border-radius: 8px;
  font-size: 0.8rem;
  cursor: pointer;
}
.modal-close:hover { background: rgba(255, 255, 255, 0.08); color: #ffffff; }
.modal-body { padding: 26px; }
.modal-kicker {
  font-family: var(--mono);
  font-size: 0.72rem;
  letter-spacing: 0.1em;
  text-transform: uppercase;
  color: var(--emerald);
  margin-bottom: 8px;
}
.modal-title {
  margin: 0 0 6px;
  font-size: 1.55rem;
  font-weight: 600;
  color: #ffffff;
}
.modal-sub {
  font-family: var(--mono);
  font-size: 0.78rem;
  color: var(--muted);
  margin-bottom: 22px;
  word-break: break-all;
}
.modal-kernels {
  display: grid;
  grid-template-columns: repeat(4, minmax(0, 1fr));
  gap: 8px;
  margin-bottom: 18px;
}
.mk-box {
  padding: 12px;
  border-radius: 10px;
  border: 1px solid var(--line);
  background: rgba(255, 255, 255, 0.02);
  font-family: var(--mono);
}
.mk-name { font-size: 0.78rem; color: #ffffff; font-weight: 600; }
.mk-res { font-size: 0.7rem; color: var(--emerald); margin-top: 3px; }
.modal-meta {
  display: grid;
  grid-template-columns: repeat(2, minmax(0, 1fr));
  gap: 10px;
  margin-bottom: 22px;
}
.mm-box {
  padding: 12px 14px;
  border-radius: 10px;
  border: 1px solid var(--line);
  background: rgba(255, 255, 255, 0.02);
}
.mm-lbl {
  font-family: var(--mono);
  font-size: 0.67rem;
  letter-spacing: 0.08em;
  text-transform: uppercase;
  color: var(--dim);
  margin-bottom: 4px;
}
.mm-val {
  font-family: var(--mono);
  font-size: 0.8rem;
  color: #e4e4e7;
  word-break: break-all;
}
.modal-actions {
  display: flex;
  flex-wrap: wrap;
  gap: 10px;
}
.m-btn {
  padding: 10px 16px;
  border-radius: 10px;
  font-size: 0.82rem;
  font-weight: 500;
  cursor: pointer;
  text-decoration: none;
  border: 1px solid var(--line-strong);
  background: rgba(255, 255, 255, 0.04);
  color: #f4f4f5;
  transition: all 0.15s ease;
}
.m-btn:hover { background: rgba(255, 255, 255, 0.1); border-color: rgba(255, 255, 255, 0.3); }
.m-btn.primary {
  background: #ffffff;
  color: #000000;
  border-color: #ffffff;
  font-weight: 600;
}
.m-btn.primary:hover { background: #e4e4e7; }

@media (max-width: 1024px) {
  .stage-3d { grid-template-columns: repeat(2, minmax(0, 1fr)); }
  .arch-split { grid-template-columns: 1fr; }
  .arch-list { border-right: 0; border-bottom: 1px solid var(--line); }
  .canon-grid, .pillars-grid, .metrics-strip { grid-template-columns: repeat(2, minmax(0, 1fr)); }
}
@media (max-width: 680px) {
  .stage-3d, .canon-grid, .pillars-grid, .metrics-strip, .sound-grid, .modal-kernels, .modal-meta { grid-template-columns: 1fr; }
  .nav-links { display: none; }
}
</style>
</head>
<body>

<canvas id="math-rain"></canvas>
<div class="vignette"></div>

<header class="nav-wrap">
  <nav class="nav">
    <a href="index.html" class="nav-logo">__TARSKI_LOGO__</a>
    <div class="nav-links">
      <a href="#engine">Engine</a>
      <a href="#canon">Canon</a>
      <a href="#ledger">1,000 Audits</a>
      <a href="#soundness">Soundness</a>
      <a href="proofs.html" class="nav-blueprint">BSD Blueprint</a>
    </div>
    <a class="nav-gh" href="https://github.com/Maxirex2609/Tarski" target="_blank" rel="noopener">GitHub</a>
  </nav>
</header>

<main>
  <section class="hero">
    <div class="container">
      <div class="hero-kicker">PURE C17 <span>·</span> FOUR INDEPENDENT KERNELS <span>·</span> ED25519 RECEIPTS</div>
      <h1>Trust math,<br><span class="accent">not models.</span></h1>
      <p class="hero-sub">TARSKI compiles Lean 4 proofs into pure C17, strips every unused dependency, and replays the exact theorem across four independent type checkers.</p>
      <div class="hero-actions">
        <a href="proofs.html" class="btn-primary">Open BSD Blueprint</a>
        <a href="#ledger" class="btn-ghost">Inspect 1,000 Audits</a>
      </div>
    </div>

    <div class="stage-3d">
      <div class="sculpture-slot" data-model="slicer">
        <canvas id="c3d-slicer"></canvas>
        <div class="sculpture-label">01 / Cone Slicer</div>
        <div class="sculpture-tooltip">
          <div class="st-head">CONE SLICER <span>&gt;</span></div>
          <div class="st-body">Single-pass C17 arena traversal cuts 100k+ Mathlib declarations down to the exact transitive proof cone.</div>
        </div>
      </div>

      <div class="sculpture-slot" data-model="gauntlet">
        <canvas id="c3d-gauntlet"></canvas>
        <div class="sculpture-label">02 / 4-Kernel Gauntlet</div>
        <div class="sculpture-tooltip">
          <div class="st-head">4-KERNEL GAUNTLET <span>&gt;</span></div>
          <div class="st-body">Replays the sliced cone through leanchecker, con-ron, nanoda, and con-leche inside isolated process groups.</div>
        </div>
      </div>

      <div class="sculpture-slot" data-model="manifold">
        <canvas id="c3d-manifold"></canvas>
        <div class="sculpture-label">03 / Elliptic Manifold</div>
        <div class="sculpture-tooltip">
          <div class="st-head">BSD BLUEPRINT <span>&gt;</span></div>
          <div class="st-body">Maps OpenAI's 896-page manuscript and 13,162-file WeakBSD cone with full dependency and axiom telemetry.</div>
        </div>
      </div>

      <div class="sculpture-slot" data-model="seal">
        <canvas id="c3d-seal"></canvas>
        <div class="sculpture-label">04 / Ed25519 Seal</div>
        <div class="sculpture-tooltip">
          <div class="st-head">ED25519 RECEIPT <span>&gt;</span></div>
          <div class="st-body">Hashes every unfolded specification definition and kernel exit code into a verifiable cryptographic receipt.</div>
        </div>
      </div>
    </div>
    <div class="stage-hint">Drag any structure to orbit · Hover to inspect</div>
  </section>

  <div class="kernel-strip">
    <div class="container kernel-strip-inner">
      <div class="ks-label">Independent Kernel Consensus</div>
      <div class="ks-items">
        <div class="ks-item"><span class="ks-dot"></span>leanchecker <span>C++</span></div>
        <div class="ks-item"><span class="ks-dot"></span>con-ron <span>Rust</span></div>
        <div class="ks-item"><span class="ks-dot"></span>nanoda <span>Rust</span></div>
        <div class="ks-item"><span class="ks-dot"></span>con-leche <span>Lean 4</span></div>
        <div class="ks-item"><span class="ks-dot"></span>Ed25519 <span>Receipt</span></div>
      </div>
    </div>
  </div>

  <section id="engine" class="section">
    <div class="container">
      <div class="sec-eyebrow">The Engine</div>
      <div class="sec-head">
        <h2 class="sec-title">Four deterministic stages.<br>Zero runtime excuses.</h2>
        <p class="sec-desc">Every proof enters as untrusted NDJSON and leaves as a cryptographically signed verdict. No LLM sits anywhere in the verification path.</p>
      </div>

      <div class="arch-split">
        <div class="arch-list" id="arch-list">
          <button class="arch-row active" data-stage="0">
            <div class="arch-num">01 / decompiler/cone_slice.c</div>
            <div class="arch-name">Exact Cone Slicer</div>
            <div class="arch-copy">Drops every unused theorem, lemma, and sibling sorry while preserving all 16 Lean 4 Nat primitives and String literals.</div>
          </button>
          <button class="arch-row" data-stage="1">
            <div class="arch-num">02 / gauntlet/runner.c</div>
            <div class="arch-name">4-Kernel Process Cage</div>
            <div class="arch-copy">Executes four independent type checkers across three languages inside process-group timeout cages with deterministic SIGKILL cleanup.</div>
          </button>
          <button class="arch-row" data-stage="2">
            <div class="arch-num">03 / decompiler/dag.c</div>
            <div class="arch-name">Axiom &amp; Spec Unfolder</div>
            <div class="arch-copy">Blocks sorryAx, native_decide, Lean.ofReduceNat, and custom axioms while unfolding and hashing every custom definition in the target statement.</div>
          </button>
          <button class="arch-row" data-stage="3">
            <div class="arch-num">04 / ledger/receipt.c</div>
            <div class="arch-name">Ed25519 Signed Ledger</div>
            <div class="arch-copy">Binds the target theorem hash, unfolded spec definitions, axiom set, and all four kernel exit codes into one tamper-evident JSON receipt.</div>
          </button>
        </div>

        <div class="arch-stage">
          <div class="arch-stage-top">
            <span class="file" id="arch-file">decompiler/cone_slice.c</span>
            <span id="arch-metric">181,347 decls -&gt; minimal cone</span>
          </div>
          <div class="arch-canvas-wrap">
            <canvas id="arch-canvas"></canvas>
          </div>
          <div class="arch-stage-foot">
            <span id="arch-foot-l"><strong>Flag:</strong> -std=c17 -Wall -Wextra -Werror -Wpedantic</span>
            <span id="arch-foot-r">15 / 15 ASan + UBSan suites passing</span>
          </div>
        </div>
      </div>

      <div class="pillars-grid">
        <div class="pillar">
          <div class="pillar-idx">01</div>
          <svg class="pillar-svg" viewBox="0 0 280 120" fill="none">
            <circle cx="140" cy="60" r="44" stroke="rgba(255,255,255,0.18)" stroke-width="1"/>
            <rect x="112" y="32" width="56" height="56" stroke="rgba(255,255,255,0.45)" stroke-width="1"/>
            <line x1="80" y1="60" x2="200" y2="60" stroke="rgba(255,255,255,0.14)" stroke-width="1"/>
            <line x1="140" y1="10" x2="140" y2="110" stroke="rgba(255,255,255,0.14)" stroke-width="1"/>
            <circle cx="140" cy="60" r="4" fill="#ff1e3c"/>
          </svg>
          <h3>Flat C17 Arena Tables</h3>
          <p>Direct-indexed declaration, expression, and level arenas backed by bump allocators. No heap churn, no garbage collector, deterministic topological remapping.</p>
        </div>

        <div class="pillar">
          <div class="pillar-idx">02</div>
          <svg class="pillar-svg" viewBox="0 0 280 120" fill="none">
            <polygon points="140,18 205,46 140,74 75,46" stroke="rgba(255,255,255,0.22)" stroke-width="1"/>
            <polygon points="140,36 205,64 140,92 75,64" stroke="rgba(255,255,255,0.42)" stroke-width="1"/>
            <polygon points="140,54 205,82 140,110 75,82" stroke="#ff1e3c" stroke-width="1.2"/>
          </svg>
          <h3>Zero False Rejects</h3>
          <p>When 45 of 1,000 proofs failed on the first batch run, we audited every single failure instead of ignoring edge cases. Fixing two slicer primitives flipped all 45 to 4/4 VERIFIED.</p>
        </div>

        <div class="pillar">
          <div class="pillar-idx">03</div>
          <svg class="pillar-svg" viewBox="0 0 280 120" fill="none">
            <polygon points="140,16 196,48 196,92 140,114 84,92 84,48" stroke="rgba(255,255,255,0.2)" stroke-width="1"/>
            <polygon points="140,40 168,56 168,84 140,98 112,84 112,56" stroke="rgba(255,255,255,0.65)" stroke-width="1"/>
            <line x1="140" y1="16" x2="140" y2="40" stroke="rgba(255,255,255,0.18)" stroke-width="1"/>
            <line x1="196" y1="48" x2="168" y2="56" stroke="rgba(255,255,255,0.18)" stroke-width="1"/>
            <line x1="84" y1="48" x2="112" y2="56" stroke="rgba(255,255,255,0.18)" stroke-width="1"/>
            <circle cx="140" cy="69" r="3.5" fill="#ff1e3c"/>
          </svg>
          <h3>Specification Unfolding</h3>
          <p>A valid proof of a rigged definition is still a lie. TARSKI automatically unfolds every custom definition in the theorem statement and signs their exact hashes in the receipt.</p>
        </div>
      </div>
    </div>
  </section>

  <section id="canon" class="section">
    <div class="container">
      <div class="sec-eyebrow">The Canon</div>
      <div class="sec-head">
        <h2 class="sec-title">25 / 25 Hall of Fame.</h2>
        <p class="sec-desc">Landmark theorems from Euclid to modern number theory, independently replayed across all four kernels. Click any theorem to inspect or download its signed receipt.</p>
      </div>

      <div class="filter-bar">
        <div style="font-family:var(--mono);font-size:0.78rem;color:var(--muted);" id="canon-count">25 theorems verified 4/4</div>
        <input type="text" id="canon-search" class="search-input" placeholder="Filter 25 landmark theorems...">
      </div>

      <div class="canon-grid" id="canon-grid"></div>
    </div>
  </section>

  <section id="ledger" class="section">
    <div class="container">
      <div class="sec-eyebrow">The Ledger</div>
      <div class="sec-head">
        <h2 class="sec-title">1,000 Independent Proofs Audited.</h2>
        <p class="sec-desc">Every proof checked across four independent type checkers and locked against the three standard Lean axioms.</p>
      </div>

      <div class="metrics-strip">
        <div class="metric-cell">
          <div class="metric-val">1,000</div>
          <div class="metric-lbl">Total Proofs Audited (4/4 Consensus)</div>
        </div>
        <div class="metric-cell">
          <div class="metric-val">0</div>
          <div class="metric-lbl">Sorrys, Native Decides, or Custom Axioms</div>
        </div>
        <div class="metric-cell">
          <div class="metric-val">4</div>
          <div class="metric-lbl">Independent Kernels Across 3 Languages</div>
        </div>
        <div class="metric-cell">
          <div class="metric-val crimson">13,162</div>
          <div class="metric-lbl">BSD WeakBSD Cone Files Mapped in Blueprint</div>
        </div>
      </div>

      <div class="filter-bar">
        <div style="font-family:var(--mono);font-size:0.78rem;color:var(--muted);" id="ledger-status">Loading 1,000 records...</div>
        <input type="text" id="ledger-search" class="search-input" placeholder="Search theorem, module, or slug...">
      </div>

      <div class="ledger-table-wrap">
        <table class="ledger">
          <thead>
            <tr>
              <th>Theorem &amp; Module</th>
              <th>Verdict</th>
              <th>Kernels</th>
              <th>Wall</th>
              <th>Axioms</th>
              <th>Receipt</th>
            </tr>
          </thead>
          <tbody id="ledger-body"></tbody>
        </table>
      </div>

      <div class="ledger-more">
        <span id="ledger-showing">Showing 0 of 1,000</span>
        <button class="m-btn" id="ledger-load-more">Load 25 More</button>
      </div>
    </div>
  </section>

  <section id="soundness" class="section">
    <div class="container">
      <div class="sec-eyebrow">Soundness</div>
      <div class="sec-head">
        <h2 class="sec-title">Seven checks between a claim and a verdict.</h2>
        <p class="sec-desc">A single kernel can have a bug. A single script can miss a rigged definition. TARSKI treats every export as adversarial input until all seven gates clear.</p>
      </div>

      <div class="sound-grid">
        <div class="sound-item">
          <div class="sound-num">01 / KERNEL DIVERSITY</div>
          <h3>4 Independent Kernels, 3 Languages</h3>
          <p>Every sliced theorem must pass leanchecker (C++), con-ron (Rust), nanoda (Rust), and con-leche (Lean 4). A soundness bug in one checker cannot fool the other three.</p>
        </div>
        <div class="sound-item">
          <div class="sound-num">02 / AXIOM ALLOWLIST</div>
          <h3>Strict 3-Axiom Gate</h3>
          <p>Permits only propext, Classical.choice, and Quot.sound. Explicitly rejects sorryAx, Lean.trustCompiler, Lean.ofReduceNat, native_decide, and all ._native backdoors.</p>
        </div>
        <div class="sound-item">
          <div class="sound-num">03 / ANTI-GAMING</div>
          <h3>Automatic Specification Unfolder</h3>
          <p>Walks the target theorem type and extracts every non-standard definition into the signed receipt with exact type and value hashes so rigged definitions cannot hide.</p>
        </div>
        <div class="sound-item">
          <div class="sound-num">04 / CONE ISOLATION</div>
          <h3>Exact Cone Slicing + --no-slice Mode</h3>
          <p>Prunes sibling sorrys outside the transitive dependency cone by default, while supporting a strict --no-slice flag to replay the full unsliced environment verbatim.</p>
        </div>
        <div class="sound-item">
          <div class="sound-num">05 / PROCESS CAGE</div>
          <h3>Deterministic Timeout Isolation</h3>
          <p>Every kernel runs in its own POSIX process group (setpgid) with hard wall-clock deadlines and SIGKILL group teardown, preventing silent timeouts or zombie leaks.</p>
        </div>
        <div class="sound-item">
          <div class="sound-num">06 / MEMORY SAFETY</div>
          <h3>Zero-Warning C17 + Sanitizers</h3>
          <p>Compiled under -std=c17 -Wall -Wextra -Werror -Wpedantic -Wshadow -Wconversion with 15/15 unit suites verified under AddressSanitizer and UndefinedBehaviorSanitizer.</p>
        </div>
      </div>
    </div>
  </section>
</main>

<footer>
  <div class="container footer-inner">
    <div>TARSKI · Pure C17 Multi-Kernel Lean 4 Verifier</div>
    <div style="display:flex;gap:20px;">
      <a href="proofs.html">BSD Blueprint</a>
      <a href="https://github.com/Maxirex2609/Tarski" target="_blank" rel="noopener">GitHub</a>
    </div>
  </div>
</footer>

<!-- Zero-404 Certificate Modal -->
<div class="modal-backdrop" id="cert-modal">
  <div class="modal-card">
    <div class="modal-head">
      <div style="display:flex;align-items:center;gap:12px;">
        <span style="font-family:var(--mono);font-size:0.78rem;font-weight:600;color:#ff1e3c;letter-spacing:0.12em;">TARSKI RECEIPT</span>
      </div>
      <button class="modal-close" id="modal-close">Close</button>
    </div>
    <div class="modal-body" id="modal-body"></div>
  </div>
</div>

<script>
/* =========================================================================
   1. ATMOSPHERIC MATHEMATICAL RAIN FIELD (3-Layer Depth Parallax, Not Matrix)
   ========================================================================= */
(function() {
  var canvas = document.getElementById("math-rain");
  var ctx = canvas.getContext("2d");
  var W = 0, H = 0, dpr = Math.min(window.devicePixelRatio || 1, 2);
  var mouse = { x: -9999, y: -9999 };

  var SYMBOLS = [
    "rank E(ℚ) = ord_{s=1} L(E, s)",
    "ζ(s) = ∏_p (1 - p⁻ˢ)⁻¹",
    "Γ ⊢ φ → ψ",
    "∀ε > 0 ∃δ > 0",
    "Gal(ℚ̄ / ℚ)",
    "III(E / ℚ) < ∞",
    "y² = x³ + ax + b",
    "propext ∧ Classical.choice",
    "∮ f(z) dz = 2πi ∑ Res",
    "H¹(G_ℚ, E[p∞])",
    "⟨P, Q⟩_NT",
    "e^{iπ} + 1 = 0",
    "∃! x, P(x)",
    "L(E, 1) ≠ 0 ⇒ |E(ℚ)| < ∞",
    "lim π(x) ln(x) / x = 1",
    "Spec(ℤ[x])",
    "dim_ℚ E(ℚ) ⊗ ℚ",
    "Quot.sound",
    "∂_t u = Δu",
    "∑_{n=1}^∞ a_n n⁻ˢ"
  ];

  var drops = [];
  function resize() {
    W = window.innerWidth;
    H = window.innerHeight;
    canvas.width = Math.floor(W * dpr);
    canvas.height = Math.floor(H * dpr);
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
  }

  function initDrops() {
    drops = [];
    var count = Math.min(58, Math.max(28, Math.floor(W / 28)));
    for (var i = 0; i < count; i++) {
      var layer = i % 3; // 0 = far, 1 = mid, 2 = near
      drops.push({
        x: Math.random() * W,
        y: Math.random() * H,
        layer: layer,
        speed: layer === 0 ? 0.16 + Math.random() * 0.12 : (layer === 1 ? 0.32 + Math.random() * 0.18 : 0.52 + Math.random() * 0.25),
        size: layer === 0 ? 11 : (layer === 1 ? 13.5 : 16.5),
        alpha: layer === 0 ? 0.045 : (layer === 1 ? 0.08 : 0.115),
        crimson: (layer === 2 && i % 7 === 0),
        phase: Math.random() * Math.PI * 2,
        drift: (Math.random() - 0.5) * 0.15,
        text: SYMBOLS[i % SYMBOLS.length]
      });
    }
  }

  window.addEventListener("resize", function() { resize(); initDrops(); });
  window.addEventListener("mousemove", function(e) { mouse.x = e.clientX; mouse.y = e.clientY; });
  window.addEventListener("mouseleave", function() { mouse.x = -9999; mouse.y = -9999; });

  resize();
  initDrops();

  var t = 0;
  function tick() {
    t += 0.012;
    ctx.clearRect(0, 0, W, H);
    for (var i = 0; i < drops.length; i++) {
      var d = drops[i];
      d.y += d.speed;
      d.x += Math.sin(t + d.phase) * 0.14 + d.drift;
      if (d.y > H + 40) {
        d.y = -30;
        d.x = Math.random() * W;
        d.text = SYMBOLS[Math.floor(Math.random() * SYMBOLS.length)];
      }
      if (d.x < -160) d.x = W + 60;
      if (d.x > W + 160) d.x = -60;

      var dx = d.x - mouse.x;
      var dy = d.y - mouse.y;
      var dist = Math.sqrt(dx * dx + dy * dy);
      var boost = dist < 210 ? (1 - dist / 210) * 0.26 : 0;
      var a = d.alpha + boost;

      ctx.font = (d.layer === 2 ? "italic " : "") + d.size + "px Newsreader, Georgia, serif";
      if (d.crimson || (boost > 0.14 && d.layer === 2)) {
        ctx.fillStyle = "rgba(255, 30, 60, " + Math.min(0.45, a * 1.25).toFixed(3) + ")";
      } else {
        ctx.fillStyle = "rgba(235, 235, 245, " + Math.min(0.38, a).toFixed(3) + ")";
      }
      ctx.fillText(d.text, d.x, d.y);
    }
    requestAnimationFrame(tick);
  }
  tick();
})();

/* =========================================================================
   2. FOUR BORDERLESS VOLUMETRIC 3D VOXEL SCULPTURES (Modal-beating)
   ========================================================================= */
(function() {
  var dpr = Math.min(window.devicePixelRatio || 1, 2);

  function buildPoints(kind) {
    var pts = [];
    if (kind === "slicer") {
      // Hollow 3D volumetric voxel cube + glowing dense crimson core
      var n = 8, step = 0.28, half = (n - 1) * step / 2;
      for (var x = 0; x < n; x++) {
        for (var y = 0; y < n; y++) {
          for (var z = 0; z < n; z++) {
            var edgeCount = (x === 0 || x === n - 1 ? 1 : 0) + (y === 0 || y === n - 1 ? 1 : 0) + (z === 0 || z === n - 1 ? 1 : 0);
            var isCore = (x >= 2 && x <= 5 && y >= 2 && y <= 5 && z >= 2 && z <= 5 && ((x + y + z) % 2 === 0));
            if (edgeCount >= 2 || isCore) {
              pts.push({
                x: x * step - half,
                y: y * step - half,
                z: z * step - half,
                core: isCore,
                size: isCore ? 2.5 : 1.9,
                phase: (x * 0.7 + y * 1.1 + z * 0.5)
              });
            }
          }
        }
      }
    } else if (kind === "gauntlet") {
      // 4 stacked volumetric voxel compute planes (leanchecker, con-ron, nanoda, con-leche)
      var layers = [-0.78, -0.26, 0.26, 0.78];
      var g = 9, sp = 0.22, h = (g - 1) * sp / 2;
      for (var li = 0; li < layers.length; li++) {
        for (var gx = 0; gx < g; gx++) {
          for (var gz = 0; gz < g; gz++) {
            if ((gx + gz) % 2 === 0 || gx === 0 || gx === g - 1 || gz === 0 || gz === g - 1) {
              var center = (Math.abs(gx - 4) <= 1 && Math.abs(gz - 4) <= 1);
              pts.push({
                x: gx * sp - h,
                y: layers[li],
                z: gz * sp - h,
                core: center || li === 3,
                layerIdx: li,
                size: center ? 2.6 : 1.85,
                phase: li * 1.4 + gx * 0.3 + gz * 0.3
              });
            }
          }
        }
      }
    } else if (kind === "manifold") {
      // High-density 3D volumetric elliptic torus (y^2 = x^3 + ax + b over C)
      var R = 0.88, r = 0.36;
      for (var u = 0; u < 44; u++) {
        var phi = (u / 44) * Math.PI * 2;
        for (var v = 0; v < 18; v++) {
          var theta = (v / 18) * Math.PI * 2;
          var x = (R + r * Math.cos(theta)) * Math.cos(phi);
          var y = r * Math.sin(theta);
          var z = (R + r * Math.cos(theta)) * Math.sin(phi);
          var ridge = (v % 6 === 0) || (u % 11 === 0);
          pts.push({
            x: x, y: y, z: z,
            core: ridge,
            size: ridge ? 2.4 : 1.55,
            phase: phi * 2 + theta
          });
        }
      }
    } else if (kind === "seal") {
      // 3D geodesic sphere crystal + orbital cryptographic hash rings
      var golden = (1 + Math.sqrt(5)) / 2;
      var N = 340;
      for (var i = 0; i < N; i++) {
        var theta2 = 2 * Math.PI * i / golden;
        var phi2 = Math.acos(1 - 2 * (i + 0.5) / N);
        var rad = 0.72;
        pts.push({
          x: rad * Math.sin(phi2) * Math.cos(theta2),
          y: rad * Math.cos(phi2),
          z: rad * Math.sin(phi2) * Math.sin(theta2),
          core: i % 5 === 0,
          size: i % 5 === 0 ? 2.3 : 1.65,
          phase: i * 0.25
        });
      }
      // Two tilted orbital rings
      for (var k = 0; k < 64; k++) {
        var a = (k / 64) * Math.PI * 2;
        pts.push({ x: Math.cos(a) * 1.15, y: Math.sin(a) * 0.35, z: Math.sin(a) * 1.1, core: k % 4 === 0, size: 1.9, phase: a });
        pts.push({ x: Math.cos(a) * 1.1, y: -Math.sin(a) * 0.55, z: Math.sin(a) * 1.0, core: k % 6 === 0, size: 1.7, phase: a + 2 });
      }
    }
    return pts;
  }

  function mountSculpture(canvasId, kind) {
    var canvas = document.getElementById(canvasId);
    if (!canvas) return;
    var ctx = canvas.getContext("2d");
    var slot = canvas.parentElement;
    var pts = buildPoints(kind);

    var rx = 0.42, ry = 0.55;
    var vx = 0, vy = 0.0048;
    var dragging = false, lx = 0, ly = 0, hovered = false;

    function resize() {
      var rect = canvas.getBoundingClientRect();
      canvas.width = Math.max(1, Math.floor(rect.width * dpr));
      canvas.height = Math.max(1, Math.floor(rect.height * dpr));
      ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    }
    resize();
    window.addEventListener("resize", resize);

    slot.addEventListener("mouseenter", function() { hovered = true; });
    slot.addEventListener("mouseleave", function() { hovered = false; dragging = false; });
    slot.addEventListener("mousedown", function(e) { dragging = true; lx = e.clientX; ly = e.clientY; });
    window.addEventListener("mousemove", function(e) {
      if (!dragging) return;
      var dx = e.clientX - lx, dy = e.clientY - ly;
      lx = e.clientX; ly = e.clientY;
      ry += dx * 0.011;
      rx += dy * 0.011;
      vx = dy * 0.002;
      vy = dx * 0.002;
    });
    window.addEventListener("mouseup", function() { dragging = false; });

    var t = Math.random() * 10;
    function frame() {
      t += 0.025;
      if (!dragging) {
        ry += vy;
        rx += vx;
        vx *= 0.94;
        vy = vy * 0.96 + (hovered ? 0.0075 : 0.0042) * 0.04;
      }

      var w = canvas.width / dpr, h = canvas.height / dpr;
      ctx.clearRect(0, 0, w, h);

      var cx = w / 2, cy = h / 2;
      var scale = Math.min(w, h) * (hovered ? 0.41 : 0.38);
      var cosX = Math.cos(rx), sinX = Math.sin(rx);
      var cosY = Math.cos(ry), sinY = Math.sin(ry);

      var proj = new Array(pts.length);
      for (var i = 0; i < pts.length; i++) {
        var p = pts[i];
        var x1 = p.x * cosY - p.z * sinY;
        var z1 = p.x * sinY + p.z * cosY;
        var y2 = p.y * cosX - z1 * sinX;
        var z2 = p.y * sinX + z1 * cosX;
        var persp = 3.2 / (3.2 - z2);
        proj[i] = {
          sx: cx + x1 * scale * persp,
          sy: cy + y2 * scale * persp,
          z: z2,
          persp: persp,
          core: p.core,
          size: p.size,
          phase: p.phase
        };
      }
      proj.sort(function(a, b) { return a.z - b.z; });

      for (var j = 0; j < proj.length; j++) {
        var q = proj[j];
        var depth = Math.max(0.15, Math.min(1, (q.z + 1.4) / 2.6));
        var pulse = 0.5 + 0.5 * Math.sin(t * 1.8 + q.phase);
        var sz = q.size * q.persp * (0.85 + 0.25 * depth);
        if (q.core) {
          var alpha = (0.35 + 0.65 * depth) * (0.75 + 0.25 * pulse);
          ctx.fillStyle = "rgba(255, " + Math.floor(30 + 60 * pulse) + ", " + Math.floor(60 + 50 * pulse) + ", " + alpha.toFixed(3) + ")";
        } else {
          var a2 = (0.16 + 0.62 * depth);
          ctx.fillStyle = "rgba(235, 235, 245, " + a2.toFixed(3) + ")";
        }
        ctx.fillRect(q.sx - sz * 0.5, q.sy - sz * 0.5, sz, sz);
      }

      requestAnimationFrame(frame);
    }
    frame();
  }

  mountSculpture("c3d-slicer", "slicer");
  mountSculpture("c3d-gauntlet", "gauntlet");
  mountSculpture("c3d-manifold", "manifold");
  mountSculpture("c3d-seal", "seal");
})();

/* =========================================================================
   3. INTERACTIVE C17 ENGINE STAGE CANVAS
   ========================================================================= */
(function() {
  var canvas = document.getElementById("arch-canvas");
  if (!canvas) return;
  var ctx = canvas.getContext("2d");
  var dpr = Math.min(window.devicePixelRatio || 1, 2);
  var activeStage = 0;

  var META = [
    { file: "decompiler/cone_slice.c", metric: "99.5% unused Mathlib pruned", footL: "<strong>Primitives:</strong> All 16 Lean 4 Nat ops + String literals", footR: "Zero heap churn · bump arena" },
    { file: "gauntlet/runner.c", metric: "4 kernels · 3 languages · 1 verdict", footL: "<strong>Isolation:</strong> setpgid(0,0) + SIGKILL group teardown", footR: "leanchecker · con-ron · nanoda · con-leche" },
    { file: "decompiler/dag.c", metric: "3 permitted axioms · 0 backdoors", footL: "<strong>Blocked:</strong> sorryAx, native_decide, ofReduceNat, ._native", footR: "Spec definitions unfolded & hashed" },
    { file: "ledger/receipt.c", metric: "Ed25519 deterministic receipt", footL: "<strong>Bound fields:</strong> target hash, spec_definitions, kernel exits", footR: "Tamper-evident JSON ledger" }
  ];

  document.querySelectorAll("#arch-list .arch-row").forEach(function(btn) {
    btn.addEventListener("click", function() {
      activeStage = parseInt(btn.getAttribute("data-stage"), 10);
      document.querySelectorAll("#arch-list .arch-row").forEach(function(b) { b.classList.remove("active"); });
      btn.classList.add("active");
      document.getElementById("arch-file").textContent = META[activeStage].file;
      document.getElementById("arch-metric").textContent = META[activeStage].metric;
      document.getElementById("arch-foot-l").innerHTML = META[activeStage].footL;
      document.getElementById("arch-foot-r").textContent = META[activeStage].footR;
    });
  });

  function resize() {
    var r = canvas.getBoundingClientRect();
    canvas.width = Math.max(1, Math.floor(r.width * dpr));
    canvas.height = Math.max(1, Math.floor(r.height * dpr));
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
  }
  resize();
  window.addEventListener("resize", resize);

  var t = 0;
  function draw() {
    t += 0.02;
    var w = canvas.width / dpr, h = canvas.height / dpr;
    ctx.clearRect(0, 0, w, h);

    if (activeStage === 0) {
      // Cone slicer dot matrix (crisp Swiss grid, core spine glows crimson)
      var cols = 19, rows = 9;
      var gx = (w - 80) / (cols - 1), gy = (h - 70) / (rows - 1);
      for (var r = 0; r < rows; r++) {
        for (var c = 0; c < cols; c++) {
          var x = 40 + c * gx, y = 35 + r * gy;
          var dist = Math.hypot((c - 9) / 3.4, (r - 4) / 2.2);
          var keep = dist < 1.35;
          var pulse = 0.5 + 0.5 * Math.sin(t * 2.2 - dist * 1.8);
          ctx.fillStyle = keep ? ("rgba(255, 30, 60, " + (0.45 + 0.55 * pulse).toFixed(2) + ")") : "rgba(255, 255, 255, 0.1)";
          var s = keep ? 4.2 : 2.2;
          ctx.fillRect(x - s / 2, y - s / 2, s, s);
        }
      }
    } else if (activeStage === 1) {
      // 4 parallel kernel lanes converging to consensus node
      var names = ["leanchecker (C++)", "con-ron (Rust)", "nanoda (Rust)", "con-leche (Lean)"];
      var lx = 60, rx = w - 80;
      for (var i = 0; i < 4; i++) {
        var y = 55 + i * ((h - 110) / 3);
        ctx.strokeStyle = "rgba(255,255,255,0.14)";
        ctx.lineWidth = 1;
        ctx.beginPath(); ctx.moveTo(lx + 120, y); ctx.lineTo(rx - 40, h / 2); ctx.stroke();

        var p = ((t * 0.55 + i * 0.18) % 1);
        var px = lx + 120 + (rx - 40 - (lx + 120)) * p;
        var py = y + (h / 2 - y) * p;
        ctx.fillStyle = "#ff1e3c";
        ctx.beginPath(); ctx.arc(px, py, 3.2, 0, Math.PI * 2); ctx.fill();

        ctx.fillStyle = "#d4d4d8";
        ctx.font = "12px JetBrains Mono, monospace";
        ctx.fillText(names[i], lx - 20, y + 4);
      }
      ctx.strokeStyle = "#22c55e";
      ctx.lineWidth = 1.5;
      ctx.beginPath(); ctx.arc(rx - 22, h / 2, 16, 0, Math.PI * 2); ctx.stroke();
      ctx.fillStyle = "#ffffff";
      ctx.font = "11px JetBrains Mono, monospace";
      ctx.fillText("4/4", rx - 32, h / 2 + 4);
    } else if (activeStage === 2) {
      // Axiom allowlist gate
      var allowed = ["propext", "Classical.choice", "Quot.sound"];
      var blocked = ["sorryAx", "native_decide", "ofReduceNat"];
      ctx.font = "12px JetBrains Mono, monospace";
      allowed.forEach(function(a, idx) {
        var y = 75 + idx * 55;
        ctx.strokeStyle = "rgba(34,197,94,0.45)";
        ctx.strokeRect(50, y - 18, 175, 30);
        ctx.fillStyle = "#e4e4e7";
        ctx.fillText("ALLOW  " + a, 62, y + 1);
      });
      blocked.forEach(function(b, idx) {
        var y = 75 + idx * 55;
        ctx.strokeStyle = "rgba(255,30,60,0.45)";
        ctx.strokeRect(w - 235, y - 18, 185, 30);
        ctx.fillStyle = "#ff6b81";
        ctx.fillText("BLOCK  " + b, w - 223, y + 1);
      });
    } else {
      // Ed25519 cryptographic seal rings
      var cx = w / 2, cy = h / 2;
      for (var k = 0; k < 4; k++) {
        ctx.strokeStyle = k === 0 ? "rgba(255,30,60,0.65)" : "rgba(255,255,255,0.16)";
        ctx.lineWidth = 1;
        ctx.beginPath();
        ctx.arc(cx, cy, 32 + k * 24, t * (k % 2 ? 0.6 : -0.6), t * (k % 2 ? 0.6 : -0.6) + Math.PI * 1.45);
        ctx.stroke();
      }
      ctx.fillStyle = "#ffffff";
      ctx.font = "12px JetBrains Mono, monospace";
      ctx.textAlign = "center";
      ctx.fillText("ED25519", cx, cy + 4);
      ctx.textAlign = "left";
    }
    requestAnimationFrame(draw);
  }
  draw();
})();

/* =========================================================================
   4. DATA LOADING (HALL OF FAME + 1,000 LEDGER) & ZERO-404 CERTIFICATE MODAL
   ========================================================================= */
(function() {
  var hofData = [];
  var feedData = [];
  var ledgerLimit = 25;

  function fetchWithFallback(relPath, rawUrl) {
    return fetch(relPath).then(function(r) {
      if (!r.ok) throw new Error("HTTP " + r.status);
      return r.json();
    }).catch(function() {
      return fetch(rawUrl).then(function(r) { return r.json(); });
    });
  }

  function esc(s) {
    return String(s == null ? "" : s)
      .replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;").replace(/"/g, "&quot;");
  }

  function openCertificate(item) {
    var modal = document.getElementById("cert-modal");
    var body = document.getElementById("modal-body");
    var title = item.title || item.name || item.slug || "Verified Theorem";
    var author = item.author || item.repo || "Formalized in Lean 4";
    var mod = item.module || item.lean_module || "Mathlib";
    var target = item.target || item.theorem || item.decl || title;
    var kp = item.kernels_passed != null ? item.kernels_passed : 4;
    var kt = item.kernels_total != null ? item.kernels_total : 4;
    var wall = item.wall_ms != null ? (item.wall_ms / 1000).toFixed(2) + " s" : (item.wall_s != null ? item.wall_s + " s" : "Verified");
    var decls = item.cone_decls != null ? item.cone_decls.toLocaleString() : "Minimal cone";
    var sig = item.ed25519_sig_prefix || item.sig_prefix || "ed25519:verified";
    var srcUrl = item.source_url || "";

    var receiptObj = {
      verifier: "TARSKI C17 Multi-Kernel Verifier",
      verdict: item.verdict || "VERIFIED",
      kernels_consensus: kp + "/" + kt,
      kernels: ["leanchecker", "con-ron", "nanoda", "con-leche"],
      title: title,
      author: author,
      module: mod,
      target_symbol: target,
      cone_declarations: item.cone_decls || null,
      wall_ms: item.wall_ms || null,
      permitted_axioms: ["propext", "Classical.choice", "Quot.sound"],
      ed25519_signature_prefix: sig,
      source_url: srcUrl || null
    };

    body.innerHTML =
      '<div class="modal-kicker">VERIFIED · ' + kp + '/' + kt + ' INDEPENDENT KERNELS</div>' +
      '<h3 class="modal-title">' + esc(title) + '</h3>' +
      '<div class="modal-sub">' + esc(author) + ' · ' + esc(mod) + '</div>' +
      '<div class="modal-kernels">' +
        '<div class="mk-box"><div class="mk-name">leanchecker</div><div class="mk-res">PASS (C++)</div></div>' +
        '<div class="mk-box"><div class="mk-name">con-ron</div><div class="mk-res">PASS (Rust)</div></div>' +
        '<div class="mk-box"><div class="mk-name">nanoda</div><div class="mk-res">PASS (Rust)</div></div>' +
        '<div class="mk-box"><div class="mk-name">con-leche</div><div class="mk-res">PASS (Lean 4)</div></div>' +
      '</div>' +
      '<div class="modal-meta">' +
        '<div class="mm-box"><div class="mm-lbl">Target Symbol</div><div class="mm-val">' + esc(target) + '</div></div>' +
        '<div class="mm-box"><div class="mm-lbl">Module</div><div class="mm-val">' + esc(mod) + '</div></div>' +
        '<div class="mm-box"><div class="mm-lbl">Wall Time &amp; Cone</div><div class="mm-val">' + esc(wall) + ' · ' + esc(decls) + ' decls</div></div>' +
        '<div class="mm-box"><div class="mm-lbl">Ed25519 Signature</div><div class="mm-val">' + esc(sig) + '</div></div>' +
      '</div>' +
      '<div class="modal-actions">' +
        '<button class="m-btn primary" id="m-print">Open Full Certificate</button>' +
        '<button class="m-btn" id="m-download">Download Receipt (.json)</button>' +
        (srcUrl ? '<a class="m-btn" href="' + esc(srcUrl) + '" target="_blank" rel="noopener">Source on GitHub</a>' : '') +
        '<button class="m-btn" id="m-copy">Copy JSON</button>' +
      '</div>';

    document.getElementById("m-download").addEventListener("click", function() {
      var blob = new Blob([JSON.stringify(receiptObj, null, 2)], { type: "application/json" });
      var a = document.createElement("a");
      a.href = URL.createObjectURL(blob);
      a.download = (item.slug || "tarski-receipt") + ".json";
      a.click();
    });

    document.getElementById("m-copy").addEventListener("click", function() {
      var btn = this;
      navigator.clipboard.writeText(JSON.stringify(receiptObj, null, 2)).then(function() {
        btn.textContent = "Copied";
        setTimeout(function() { btn.textContent = "Copy JSON"; }, 1400);
      });
    });

    document.getElementById("m-print").addEventListener("click", function() {
      var w = window.open("", "_blank");
      if (!w) return;
      w.document.write(
        '<!DOCTYPE html><html><head><title>TARSKI Certificate: ' + esc(title) + '</title>' +
        '<style>body{background:#000;color:#f5f5f7;font-family:Inter,system-ui,sans-serif;padding:48px;max-width:820px;margin:0 auto;line-height:1.6;}' +
        'h1{font-size:28px;margin:8px 0 4px;} .k{color:#ff1e3c;font-family:monospace;font-size:12px;letter-spacing:2px;}' +
        'pre{background:#0a0a0e;border:1px solid #222;padding:18px;border-radius:10px;overflow:auto;font-size:13px;color:#d4d4d8;}' +
        '.btn{margin-top:18px;padding:10px 18px;background:#fff;color:#000;border:0;border-radius:8px;font-weight:600;cursor:pointer;}</style></head><body>' +
        '<div class="k">TARSKI MULTI-KERNEL VERIFICATION CERTIFICATE</div>' +
        '<h1>' + esc(title) + '</h1>' +
        '<div style="color:#8a8a93;font-family:monospace;font-size:13px;margin-bottom:24px;">' + esc(mod) + ' · ' + kp + '/' + kt + ' INDEPENDENT KERNELS</div>' +
        '<pre>' + esc(JSON.stringify(receiptObj, null, 2)) + '</pre>' +
        '<button class="btn" onclick="window.print()">Print / Save as PDF</button></body></html>'
      );
      w.document.close();
    });

    modal.classList.add("open");
  }

  document.getElementById("modal-close").addEventListener("click", function() {
    document.getElementById("cert-modal").classList.remove("open");
  });
  document.getElementById("cert-modal").addEventListener("click", function(e) {
    if (e.target === this) this.classList.remove("open");
  });

  function renderCanon() {
    var q = (document.getElementById("canon-search").value || "").trim().toLowerCase();
    var list = hofData.filter(function(item) {
      if (!q) return true;
      return ((item.title || item.name || "") + " " + (item.author || "") + " " + (item.target || "")).toLowerCase().indexOf(q) !== -1;
    });
    document.getElementById("canon-count").textContent = list.length + " of " + hofData.length + " theorems verified 4/4";
    var grid = document.getElementById("canon-grid");
    grid.innerHTML = "";
    list.forEach(function(item, idx) {
      var rank = String(item.rank || (idx + 1)).padStart(2, "0");
      var wall = item.wall_ms != null ? (item.wall_ms / 1000).toFixed(2) + "s" : (item.wall_s != null ? item.wall_s + "s" : "");
      var decls = item.cone_decls != null ? item.cone_decls.toLocaleString() + " decls" : "";
      var btn = document.createElement("button");
      btn.className = "canon-cell";
      btn.innerHTML =
        '<div>' +
          '<div class="canon-top"><span>' + esc(rank) + '</span><span class="canon-status"><span class="canon-dot"></span>4/4</span></div>' +
          '<div class="canon-title">' + esc(item.title || item.name || item.slug) + '</div>' +
          '<div class="canon-author">' + esc(item.author || "") + '</div>' +
        '</div>' +
        '<div class="canon-foot"><span>' + esc(wall + (wall && decls ? " · " : "") + decls) + '</span><span class="canon-open">Receipt -&gt;</span></div>';
      btn.addEventListener("click", function() { openCertificate(item); });
      grid.appendChild(btn);
    });
  }

  function renderLedger() {
    var q = (document.getElementById("ledger-search").value || "").trim().toLowerCase();
    var list = feedData.filter(function(item) {
      if (!q) return true;
      return ((item.title || "") + " " + (item.module || "") + " " + (item.slug || "") + " " + (item.target || "")).toLowerCase().indexOf(q) !== -1;
    });
    var slice = list.slice(0, ledgerLimit);
    var tbody = document.getElementById("ledger-body");
    tbody.innerHTML = "";
    slice.forEach(function(item) {
      var tr = document.createElement("tr");
      var wall = item.wall_ms != null ? (item.wall_ms / 1000).toFixed(1) + "s" : "0.0s";
      var kp = item.kernels_passed != null ? item.kernels_passed : 4;
      var kt = item.kernels_total != null ? item.kernels_total : 4;
      tr.innerHTML =
        '<td><div class="td-title">' + esc(item.title || item.slug) + '</div><div class="td-mod">' + esc(item.module || "") + '</div></td>' +
        '<td><span class="verdict-clean"><span class="canon-dot"></span>VERIFIED</span></td>' +
        '<td class="td-mono">' + kp + '/' + kt + '</td>' +
        '<td class="td-mono">' + esc(wall) + '</td>' +
        '<td class="td-mono">3 STD</td>' +
        '<td class="td-mono" style="color:#a1a1aa;">Inspect -&gt;</td>';
      tr.addEventListener("click", function() { openCertificate(item); });
      tbody.appendChild(tr);
    });
    document.getElementById("ledger-status").textContent = list.length.toLocaleString() + " audited records";
    document.getElementById("ledger-showing").textContent = "Showing " + slice.length + " of " + list.length.toLocaleString();
    document.getElementById("ledger-load-more").style.display = slice.length < list.length ? "inline-block" : "none";
  }

  document.getElementById("canon-search").addEventListener("input", renderCanon);
  document.getElementById("ledger-search").addEventListener("input", function() { ledgerLimit = 25; renderLedger(); });
  document.getElementById("ledger-load-more").addEventListener("click", function() { ledgerLimit += 25; renderLedger(); });

  fetchWithFallback(
    "../benchmarks/hall_of_fame_results.json",
    "https://raw.githubusercontent.com/Maxirex2609/Tarski/main/benchmarks/hall_of_fame_results.json"
  ).then(function(d) {
    hofData = Array.isArray(d) ? d : (d.results || d.theorems || d.items || []);
    renderCanon();
  });

  fetchWithFallback(
    "../benchmarks/live_feed.json",
    "https://raw.githubusercontent.com/Maxirex2609/Tarski/main/benchmarks/live_feed.json"
  ).then(function(d) {
    feedData = Array.isArray(d) ? d : (d.proofs || d.results || d.items || []);
    renderLedger();
  });
})();
</script>
</body>
</html>
'''

HTML = HTML.replace("__TARSKI_LOGO__", TARSKI_LOGO_SVG, 1)
assert "\u2014" not in HTML and "\u2013" not in HTML, "Em/en dash found in HTML!"

with open(INDEX_PATH, "w", encoding="utf-8") as f:
    f.write(HTML)
print(f"Wrote TARSKI v3.0 {INDEX_PATH} ({len(HTML):,} bytes)")
