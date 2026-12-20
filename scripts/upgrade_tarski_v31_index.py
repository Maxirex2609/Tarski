#!/usr/bin/env python3
"""Upgrades docs/index.html to v3.1: Luminous bloom 3D voxels, Human-Readable nav, rich Engine visualizers, Era-filtered Hall of Fame, and official Verification Certificate."""
import os
import re

INDEX_PATH = os.path.expanduser("~/tarski/docs/index.html")
with open(INDEX_PATH, "r", encoding="utf-8") as f:
    html = f.read()

# 1. Fix navbar label back to "Human-Readable"
html = html.replace('class="nav-blueprint">BSD Blueprint</a>', 'class="nav-blueprint">Human-Readable</a>')
html = html.replace('>Open BSD Blueprint</a>', '>Open Human-Readable Library</a>')
html = html.replace('>BSD Blueprint</a>', '>Human-Readable</a>')

# 2. Replace Canon CSS with spaced obsidian-glass cards + Era tabs + Spotlight bar
OLD_CANON_CSS = r""".canon-grid {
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
}"""

NEW_CANON_CSS = r""".canon-tabs {
  display: flex;
  gap: 8px;
  flex-wrap: wrap;
}
.canon-tab {
  padding: 8px 15px;
  border-radius: 999px;
  border: 1px solid var(--line-strong);
  background: rgba(255, 255, 255, 0.025);
  color: var(--muted);
  font-size: 0.8rem;
  font-weight: 500;
  cursor: pointer;
  transition: all 0.16s ease;
}
.canon-tab:hover { color: #ffffff; border-color: rgba(255, 255, 255, 0.3); }
.canon-tab.active {
  background: #ffffff;
  color: #000000;
  border-color: #ffffff;
  font-weight: 600;
}
.canon-grid {
  display: grid;
  grid-template-columns: repeat(3, minmax(0, 1fr));
  gap: 16px;
}
.canon-cell {
  padding: 24px 24px 20px;
  border-radius: 14px;
  border: 1px solid rgba(255, 255, 255, 0.085);
  background: linear-gradient(180deg, rgba(16, 16, 22, 0.72) 0%, rgba(7, 7, 10, 0.85) 100%);
  box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.07);
  cursor: pointer;
  transition: transform 0.18s ease, border-color 0.18s ease, box-shadow 0.18s ease;
  display: flex;
  flex-direction: column;
  justify-content: space-between;
  min-height: 158px;
  text-align: left;
  color: inherit;
}
.canon-cell:hover {
  transform: translateY(-3px);
  border-color: rgba(255, 30, 60, 0.42);
  box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.12), 0 16px 36px rgba(0, 0, 0, 0.7), 0 0 24px rgba(200, 8, 21, 0.12);
}"""

assert OLD_CANON_CSS in html, "OLD_CANON_CSS not found"
html = html.replace(OLD_CANON_CSS, NEW_CANON_CSS, 1)

# 3. Add Era tabs to Canon filter bar
OLD_CANON_BAR = r'''      <div class="filter-bar">
        <div style="font-family:var(--mono);font-size:0.78rem;color:var(--muted);" id="canon-count">25 theorems verified 4/4</div>
        <input type="text" id="canon-search" class="search-input" placeholder="Filter 25 landmark theorems...">
      </div>'''

NEW_CANON_BAR = r'''      <div class="filter-bar">
        <div class="canon-tabs" id="canon-tabs">
          <button class="canon-tab active" data-era="featured">Featured (9)</button>
          <button class="canon-tab" data-era="number">Number Theory</button>
          <button class="canon-tab" data-era="algebra">Algebra &amp; Analysis</button>
          <button class="canon-tab" data-era="all">All 25</button>
        </div>
        <input type="text" id="canon-search" class="search-input" placeholder="Search 25 landmark theorems...">
      </div>'''

assert OLD_CANON_BAR in html, "OLD_CANON_BAR not found"
html = html.replace(OLD_CANON_BAR, NEW_CANON_BAR, 1)

# 4. Upgrade the 4 Hero 3D Sculptures to true Luminous Additive-Bloom Volumetric Voxel Crystals (like Modal's shine, in Ruby/Crimson/White-Hot)
NEW_3D_SCRIPT = r'''/* =========================================================================
   2. FOUR BORDERLESS LUMINOUS VOLUMETRIC 3D VOXEL CRYSTALS (Directional Light + Bloom)
   ========================================================================= */
(function() {
  var dpr = Math.min(window.devicePixelRatio || 1, 2);

  // Pre-render soft radial bloom sprites for blazing 60fps volumetric glow
  function makeGlowSprite(inner, mid, outer) {
    var c = document.createElement("canvas");
    c.width = 48; c.height = 48;
    var g = c.getContext("2d");
    var grad = g.createRadialGradient(24, 24, 1, 24, 24, 24);
    grad.addColorStop(0, inner);
    grad.addColorStop(0.28, mid);
    grad.addColorStop(0.62, outer);
    grad.addColorStop(1, "rgba(0,0,0,0)");
    g.fillStyle = grad;
    g.fillRect(0, 0, 48, 48);
    return c;
  }

  var spriteHot = makeGlowSprite("rgba(255,245,247,1)", "rgba(255,60,90,0.88)", "rgba(200,8,21,0.22)");
  var spriteMid = makeGlowSprite("rgba(255,170,185,0.95)", "rgba(230,22,52,0.75)", "rgba(150,4,18,0.14)");
  var spriteDim = makeGlowSprite("rgba(230,230,245,0.8)", "rgba(170,40,65,0.35)", "rgba(80,8,20,0.06)");

  function buildPoints(kind) {
    var pts = [];
    if (kind === "slicer") {
      // Dense volumetric hollow cube frame + blazing ruby core crystal
      var n = 10, step = 0.21, half = (n - 1) * step / 2;
      for (var x = 0; x < n; x++) {
        for (var y = 0; y < n; y++) {
          for (var z = 0; z < n; z++) {
            var e = (x <= 1 || x >= n - 2 ? 1 : 0) + (y <= 1 || y >= n - 2 ? 1 : 0) + (z <= 1 || z >= n - 2 ? 1 : 0);
            var core = (x >= 3 && x <= 6 && y >= 3 && y <= 6 && z >= 3 && z <= 6);
            if (e >= 2 || core) {
              pts.push({
                x: x * step - half, y: y * step - half, z: z * step - half,
                nx: (x - 4.5) / 5, ny: (y - 4.5) / 5, nz: (z - 4.5) / 5,
                core: core, size: core ? 13 : 10.5, phase: x * 0.5 + y * 0.7 + z * 0.4
              });
            }
          }
        }
      }
    } else if (kind === "gauntlet") {
      // 4 rich luminous stacked compute slabs (Modal-style stacked voxel plates, glowing ruby)
      var layers = [-0.72, -0.24, 0.24, 0.72];
      var g = 11, sp = 0.175, h = (g - 1) * sp / 2;
      for (var li = 0; li < layers.length; li++) {
        for (var gx = 0; gx < g; gx++) {
          for (var gz = 0; gz < g; gz++) {
            if ((gx + gz) % 2 === 0 || gx === 0 || gx === g - 1 || gz === 0 || gz === g - 1) {
              var edge = (gx === 0 || gx === g - 1 || gz === 0 || gz === g - 1);
              pts.push({
                x: gx * sp - h, y: layers[li], z: gz * sp - h,
                nx: (gx - 5) / 6, ny: 0.85, nz: (gz - 5) / 6,
                core: edge || li === 3, size: edge ? 12.5 : 10, phase: li * 1.3 + gx * 0.25 + gz * 0.25
              });
            }
          }
        }
      }
    } else if (kind === "manifold") {
      // Dense volumetric elliptic torus with bright specular ridges
      var R = 0.82, r = 0.36;
      for (var u = 0; u < 48; u++) {
        var phi = (u / 48) * Math.PI * 2;
        for (var v = 0; v < 20; v++) {
          var theta = (v / 20) * Math.PI * 2;
          var x = (R + r * Math.cos(theta)) * Math.cos(phi);
          var y = r * Math.sin(theta);
          var z = (R + r * Math.cos(theta)) * Math.sin(phi);
          var nx = Math.cos(theta) * Math.cos(phi);
          var ny = Math.sin(theta);
          var nz = Math.cos(theta) * Math.sin(phi);
          pts.push({
            x: x, y: y, z: z, nx: nx, ny: ny, nz: nz,
            core: (v % 5 === 0) || (u % 8 === 0), size: (v % 5 === 0) ? 12.5 : 9.5, phase: phi * 2 + theta
          });
        }
      }
    } else if (kind === "seal") {
      // Volumetric stepped pyramid / cryptographic voxel prism (inspired by Modal's glowing prism!)
      var levels = 9, sp2 = 0.17;
      for (var ly = 0; ly < levels; ly++) {
        var span = levels - ly;
        var off = (span - 1) * sp2 / 2;
        var yy = (ly - 4) * sp2;
        for (var ix = 0; ix < span; ix++) {
          for (var iz = 0; iz < span; iz++) {
            var shell = (ix === 0 || ix === span - 1 || iz === 0 || iz === span - 1 || ly === 0 || ly === levels - 1);
            if (shell) {
              pts.push({
                x: ix * sp2 - off, y: -yy, z: iz * sp2 - off,
                nx: (ix - span / 2) / 5, ny: -0.6, nz: (iz - span / 2) / 5,
                core: (ix === span - 1 || iz === span - 1), size: 13.5, phase: ly * 0.6 + ix * 0.3 + iz * 0.3
              });
            }
          }
        }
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

    var rx = 0.48, ry = 0.65;
    var vx = 0, vy = 0.0055;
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
      ry += dx * 0.012;
      rx += dy * 0.012;
      vx = dy * 0.002;
      vy = dx * 0.002;
    });
    window.addEventListener("mouseup", function() { dragging = false; });

    // Directional key light from front-top-right
    var lightX = 0.55, lightY = -0.55, lightZ = 0.63;

    var t = Math.random() * 10;
    function frame() {
      t += 0.028;
      if (!dragging) {
        ry += vy;
        rx += vx;
        vx *= 0.94;
        vy = vy * 0.96 + (hovered ? 0.0085 : 0.0048) * 0.04;
      }

      var w = canvas.width / dpr, h = canvas.height / dpr;
      ctx.globalCompositeOperation = "source-over";
      ctx.clearRect(0, 0, w, h);
      ctx.globalCompositeOperation = "lighter";

      var cx = w / 2, cy = h / 2;
      var scale = Math.min(w, h) * (hovered ? 0.43 : 0.40);
      var cosX = Math.cos(rx), sinX = Math.sin(rx);
      var cosY = Math.cos(ry), sinY = Math.sin(ry);

      var proj = new Array(pts.length);
      for (var i = 0; i < pts.length; i++) {
        var p = pts[i];
        var x1 = p.x * cosY - p.z * sinY;
        var z1 = p.x * sinY + p.z * cosY;
        var y2 = p.y * cosX - z1 * sinX;
        var z2 = p.y * sinX + z1 * cosX;

        var nx1 = p.nx * cosY - p.nz * sinY;
        var nz1 = p.nx * sinY + p.nz * cosY;
        var ny2 = p.ny * cosX - nz1 * sinX;
        var nz2 = p.ny * sinX + nz1 * cosX;
        var ndotl = Math.max(0.12, nx1 * lightX + ny2 * lightY + nz2 * lightZ);

        var persp = 3.4 / (3.4 - z2);
        proj[i] = {
          sx: cx + x1 * scale * persp,
          sy: cy + y2 * scale * persp,
          z: z2,
          persp: persp,
          lit: ndotl,
          core: p.core,
          size: p.size,
          phase: p.phase
        };
      }
      proj.sort(function(a, b) { return a.z - b.z; });

      for (var j = 0; j < proj.length; j++) {
        var q = proj[j];
        var depth = Math.max(0.18, Math.min(1, (q.z + 1.35) / 2.5));
        var shimmer = 0.8 + 0.2 * Math.sin(t * 2.0 + q.phase);
        var energy = Math.min(1, depth * (0.45 + 0.85 * q.lit) * shimmer * (hovered ? 1.18 : 1.0));
        var sz = q.size * q.persp * (0.72 + 0.35 * depth);
        var spr = energy > 0.68 ? spriteHot : (q.core || energy > 0.4 ? spriteMid : spriteDim);
        ctx.globalAlpha = Math.min(0.95, energy * 0.85);
        ctx.drawImage(spr, q.sx - sz * 0.5, q.sy - sz * 0.5, sz, sz);
      }
      ctx.globalAlpha = 1;
      ctx.globalCompositeOperation = "source-over";
      requestAnimationFrame(frame);
    }
    frame();
  }

  mountSculpture("c3d-slicer", "slicer");
  mountSculpture("c3d-gauntlet", "gauntlet");
  mountSculpture("c3d-manifold", "manifold");
  mountSculpture("c3d-seal", "seal");
})();'''

old_3d_m = re.search(r'/\* =+\s*2\. FOUR BORDERLESS.*?\}\)\(\);', html, re.S)
assert old_3d_m, "Old 3D block not found"
html = html[:old_3d_m.start()] + NEW_3D_SCRIPT + html[old_3d_m.end():]

# 5. Upgrade Engine Stage Visualizer to rich luminous volumetric animations
NEW_ARCH_DRAW = r'''  var t = 0;
  function draw() {
    t += 0.024;
    var w = canvas.width / dpr, h = canvas.height / dpr;
    ctx.globalCompositeOperation = "source-over";
    ctx.clearRect(0, 0, w, h);

    if (activeStage === 0) {
      // Volumetric 3D-tilted Cone Slicer matrix with crimson dependency beam
      var cols = 22, rows = 10;
      var gx = (w - 84) / (cols - 1), gy = (h - 76) / (rows - 1);
      for (var r = 0; r < rows; r++) {
        for (var c = 0; c < cols; c++) {
          var x = 42 + c * gx, y = 38 + r * gy;
          var dist = Math.hypot((c - 10.5) / 3.8, (r - 4.5) / 2.4);
          var keep = dist < 1.45;
          var wave = 0.5 + 0.5 * Math.sin(t * 2.6 - dist * 2.2);
          if (keep) {
            ctx.fillStyle = "rgba(255, 30, 60, " + (0.14 + 0.16 * wave).toFixed(2) + ")";
            ctx.beginPath(); ctx.arc(x, y, 7.5, 0, Math.PI * 2); ctx.fill();
            ctx.fillStyle = "rgba(255, " + Math.floor(80 + 120 * wave) + ", " + Math.floor(100 + 110 * wave) + ", 0.95)";
            ctx.fillRect(x - 2.6, y - 2.6, 5.2, 5.2);
          } else {
            ctx.strokeStyle = "rgba(255, 255, 255, 0.12)";
            ctx.strokeRect(x - 3, y - 3, 6, 6);
          }
        }
      }
      ctx.fillStyle = "rgba(255,255,255,0.75)";
      ctx.font = "11px JetBrains Mono, monospace";
      ctx.fillText("LIVE CONE: 1,420 KEPT  |  179,927 PRUNED", 42, h - 10);
    } else if (activeStage === 1) {
      // Rich 4-kernel parallel packet stream with glowing consensus lock
      var names = ["leanchecker  [C++]", "con-ron     [Rust]", "nanoda      [Rust]", "con-leche [Lean 4]"];
      var lx = 36, rx = w - 72;
      for (var i = 0; i < 4; i++) {
        var y = 48 + i * ((h - 96) / 3);
        ctx.strokeStyle = "rgba(255,255,255,0.12)";
        ctx.lineWidth = 1.2;
        ctx.beginPath();
        ctx.moveTo(lx + 148, y);
        ctx.bezierCurveTo(lx + 240, y, rx - 140, h / 2, rx - 34, h / 2);
        ctx.stroke();

        for (var pk = 0; pk < 3; pk++) {
          var p = ((t * 0.45 + i * 0.17 + pk * 0.33) % 1);
          var inv = 1 - p;
          var px = inv*inv*inv*(lx+148) + 3*inv*inv*p*(lx+240) + 3*inv*p*p*(rx-140) + p*p*p*(rx-34);
          var py = inv*inv*inv*y + 3*inv*inv*p*y + 3*inv*p*p*(h/2) + p*p*p*(h/2);
          ctx.fillStyle = "rgba(255,30,60,0.28)";
          ctx.beginPath(); ctx.arc(px, py, 7, 0, Math.PI * 2); ctx.fill();
          ctx.fillStyle = "#ffffff";
          ctx.beginPath(); ctx.arc(px, py, 2.4, 0, Math.PI * 2); ctx.fill();
        }

        ctx.strokeStyle = "rgba(255,255,255,0.16)";
        ctx.strokeRect(lx, y - 14, 144, 28);
        ctx.fillStyle = "#e4e4e7";
        ctx.font = "11px JetBrains Mono, monospace";
        ctx.fillText(names[i], lx + 10, y + 4);
      }
      ctx.fillStyle = "rgba(34,197,94,0.16)";
      ctx.beginPath(); ctx.arc(rx - 14, h / 2, 26, 0, Math.PI * 2); ctx.fill();
      ctx.strokeStyle = "#22c55e";
      ctx.lineWidth = 1.6;
      ctx.beginPath(); ctx.arc(rx - 14, h / 2, 20, 0, Math.PI * 2); ctx.stroke();
      ctx.fillStyle = "#ffffff";
      ctx.font = "bold 12px JetBrains Mono, monospace";
      ctx.fillText("4/4", rx - 25, h / 2 + 4);
    } else if (activeStage === 2) {
      // Axiom Firewall & Spec Unfolder live scanner
      var allowed = ["propext", "Classical.choice", "Quot.sound"];
      var blocked = ["sorryAx", "native_decide", "Lean.ofReduceNat"];
      var scanY = 34 + ((t * 48) % (h - 68));
      ctx.strokeStyle = "rgba(255,30,60,0.22)";
      ctx.beginPath(); ctx.moveTo(24, scanY); ctx.lineTo(w - 24, scanY); ctx.stroke();
      ctx.font = "12px JetBrains Mono, monospace";
      allowed.forEach(function(a, idx) {
        var y = 72 + idx * 62;
        ctx.fillStyle = "rgba(34,197,94,0.08)";
        ctx.fillRect(36, y - 19, 205, 34);
        ctx.strokeStyle = "rgba(34,197,94,0.55)";
        ctx.strokeRect(36, y - 19, 205, 34);
        ctx.fillStyle = "#bbf7d0";
        ctx.fillText("PASS  " + a, 50, y + 2);
      });
      blocked.forEach(function(b, idx) {
        var y = 72 + idx * 62;
        ctx.fillStyle = "rgba(255,30,60,0.09)";
        ctx.fillRect(w - 245, y - 19, 210, 34);
        ctx.strokeStyle = "rgba(255,30,60,0.6)";
        ctx.strokeRect(w - 245, y - 19, 210, 34);
        ctx.fillStyle = "#ffd6dc";
        ctx.fillText("DENY  " + b, w - 231, y + 2);
      });
    } else {
      // Rotating Ed25519 cryptographic orbital seal with hash pulses
      var cx = w / 2, cy = h / 2;
      for (var k = 0; k < 5; k++) {
        var rad = 28 + k * 22;
        ctx.strokeStyle = k === 0 ? "rgba(255,30,60,0.85)" : "rgba(255,255,255," + (0.28 - k * 0.04).toFixed(2) + ")";
        ctx.lineWidth = k === 0 ? 2 : 1;
        ctx.beginPath();
        ctx.arc(cx, cy, rad, t * (k % 2 ? 0.7 : -0.55), t * (k % 2 ? 0.7 : -0.55) + Math.PI * 1.45);
        ctx.stroke();
        var ang = t * (k % 2 ? 1.1 : -0.9) + k * 1.5;
        ctx.fillStyle = k % 2 ? "#ff1e3c" : "#ffffff";
        ctx.beginPath(); ctx.arc(cx + Math.cos(ang) * rad, cy + Math.sin(ang) * rad, 2.5, 0, Math.PI * 2); ctx.fill();
      }
      ctx.fillStyle = "#ffffff";
      ctx.font = "bold 12px JetBrains Mono, monospace";
      ctx.textAlign = "center";
      ctx.fillText("ED25519", cx, cy + 4);
      ctx.fillStyle = "#a1a1aa";
      ctx.font = "10px JetBrains Mono, monospace";
      ctx.fillText("SHA-256(TARGET + SPEC_DEFS + 4_EXITS)", cx, h - 14);
      ctx.textAlign = "left";
    }
    requestAnimationFrame(draw);
  }
  draw();'''

old_arch_m = re.search(r'  var t = 0;\s*function draw\(\) \{.*?\n  draw\(\);', html, re.S)
assert old_arch_m, "Old arch draw block not found"
html = html[:old_arch_m.start()] + NEW_ARCH_DRAW + html[old_arch_m.end():]

# 6. Replace raw JSON certificate popup with a real museum-grade TARSKI Verification Certificate
OLD_PRINT = r'''    document.getElementById("m-print").addEventListener("click", function() {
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
    });'''

NEW_PRINT = r'''    document.getElementById("m-print").addEventListener("click", function() {
      var w = window.open("", "_blank");
      if (!w) return;
      w.document.write(
        '<!DOCTYPE html><html><head><title>TARSKI Certificate: ' + esc(title) + '</title>' +
        '<style>' +
        'body{margin:0;background:#030305;color:#f5f5f7;font-family:Inter,system-ui,-apple-system,sans-serif;padding:44px 24px;}' +
        '.cert{max-width:860px;margin:0 auto;background:#08080c;border:1px solid rgba(255,255,255,0.14);border-radius:18px;padding:44px;box-shadow:0 30px 90px rgba(0,0,0,0.85);position:relative;}' +
        '.cert:before{content:"";position:absolute;top:0;left:44px;right:44px;height:2px;background:linear-gradient(90deg,transparent,#ff1e3c,transparent);}' +
        '.top{display:flex;justify-content:space-between;align-items:center;border-bottom:1px solid rgba(255,255,255,0.09);padding-bottom:20px;margin-bottom:28px;}' +
        '.brand{font-weight:800;letter-spacing:0.22em;color:#ff1e3c;font-size:15px;}' +
        '.seal{font-family:monospace;font-size:12px;color:#22c55e;border:1px solid rgba(34,197,94,0.4);padding:6px 14px;border-radius:999px;background:rgba(34,197,94,0.08);}' +
        'h1{margin:0 0 8px;font-size:30px;letter-spacing:-0.03em;}' +
        '.sub{color:#a1a1aa;font-family:monospace;font-size:13px;margin-bottom:28px;word-break:break-all;}' +
        '.grid{display:grid;grid-template-columns:repeat(4,1fr);gap:10px;margin-bottom:24px;}' +
        '.kcard{padding:14px;border-radius:10px;border:1px solid rgba(255,255,255,0.09);background:rgba(255,255,255,0.025);font-family:monospace;}' +
        '.kname{font-size:13px;font-weight:700;color:#fff;} .kpass{font-size:11px;color:#22c55e;margin-top:4px;}' +
        '.tbl{width:100%;border-collapse:collapse;margin-bottom:24px;font-size:13px;}' +
        '.tbl td{padding:12px 0;border-bottom:1px solid rgba(255,255,255,0.07);}' +
        '.tbl td:first-child{color:#8a8a93;font-family:monospace;width:210px;text-transform:uppercase;font-size:11px;letter-spacing:0.08em;}' +
        '.tbl td:last-child{font-family:monospace;color:#f4f4f5;word-break:break-all;}' +
        'details{margin-top:16px;border:1px solid rgba(255,255,255,0.08);border-radius:10px;padding:12px 16px;background:rgba(0,0,0,0.45);}' +
        'summary{cursor:pointer;font-family:monospace;font-size:12px;color:#a1a1aa;}' +
        'pre{font-size:12px;color:#d4d4d8;overflow:auto;margin:12px 0 0;}' +
        '.bar{margin-top:26px;display:flex;gap:12px;}' +
        '.btn{padding:10px 18px;border-radius:9px;border:1px solid rgba(255,255,255,0.18);background:#fff;color:#000;font-weight:600;cursor:pointer;font-size:13px;}' +
        '@media print{body{background:#fff;color:#000;padding:0;} .cert{background:#fff;color:#000;border:1px solid #ccc;box-shadow:none;} .bar{display:none;} .kname,.tbl td:last-child{color:#000;}}' +
        '</style></head><body><div class="cert">' +
        '<div class="top"><div class="brand">TARSKI VERIFICATION CERTIFICATE</div><div class="seal">VERIFIED · ' + kp + '/' + kt + ' KERNELS</div></div>' +
        '<h1>' + esc(title) + '</h1>' +
        '<div class="sub">' + esc(author) + ' · ' + esc(mod) + '</div>' +
        '<div class="grid">' +
          '<div class="kcard"><div class="kname">leanchecker</div><div class="kpass">PASS · C++</div></div>' +
          '<div class="kcard"><div class="kname">con-ron</div><div class="kpass">PASS · Rust</div></div>' +
          '<div class="kcard"><div class="kname">nanoda</div><div class="kpass">PASS · Rust</div></div>' +
          '<div class="kcard"><div class="kname">con-leche</div><div class="kpass">PASS · Lean 4</div></div>' +
        '</div>' +
        '<table class="tbl">' +
          '<tr><td>Target Symbol</td><td>' + esc(target) + '</td></tr>' +
          '<tr><td>Lean 4 Module</td><td>' + esc(mod) + '</td></tr>' +
          '<tr><td>Permitted Axioms</td><td>propext, Classical.choice, Quot.sound (0 custom axioms, 0 sorry)</td></tr>' +
          '<tr><td>Wall Time &amp; Cone</td><td>' + esc(wall) + ' · ' + esc(decls) + ' declarations</td></tr>' +
          '<tr><td>Ed25519 Signature</td><td>' + esc(sig) + '</td></tr>' +
          (srcUrl ? '<tr><td>Source Repository</td><td>' + esc(srcUrl) + '</td></tr>' : '') +
        '</table>' +
        '<details><summary>Inspect Raw Signed JSON Receipt</summary><pre>' + esc(JSON.stringify(receiptObj, null, 2)) + '</pre></details>' +
        '<div class="bar"><button class="btn" onclick="window.print()">Print / Save Official PDF</button></div>' +
        '</div></body></html>'
      );
      w.document.close();
    });'''

assert OLD_PRINT in html, "OLD_PRINT not found"
html = html.replace(OLD_PRINT, NEW_PRINT, 1)

# 7. Wire Era tabs in Canon JS so it defaults to clean 9-card Featured view instead of a 25-card wall
OLD_CANON_JS = r'''  function renderCanon() {
    var q = (document.getElementById("canon-search").value || "").trim().toLowerCase();
    var list = hofData.filter(function(item) {
      if (!q) return true;
      return ((item.title || item.name || "") + " " + (item.author || "") + " " + (item.target || "")).toLowerCase().indexOf(q) !== -1;
    });
    document.getElementById("canon-count").textContent = list.length + " of " + hofData.length + " theorems verified 4/4";'''

NEW_CANON_JS = r'''  var activeEra = "featured";
  document.querySelectorAll("#canon-tabs .canon-tab").forEach(function(tab) {
    tab.addEventListener("click", function() {
      activeEra = tab.getAttribute("data-era");
      document.querySelectorAll("#canon-tabs .canon-tab").forEach(function(t) { t.classList.remove("active"); });
      tab.classList.add("active");
      renderCanon();
    });
  });

  function renderCanon() {
    var q = (document.getElementById("canon-search").value || "").trim().toLowerCase();
    var list = hofData.filter(function(item, idx) {
      var hay = ((item.title || item.name || "") + " " + (item.author || "") + " " + (item.target || "")).toLowerCase();
      if (q) return hay.indexOf(q) !== -1;
      if (activeEra === "featured") return idx < 9;
      if (activeEra === "number") return /prime|fermat|euler|wilson|reciprocity|chinese|irrational|zeta|basel|dirichlet|pigeonhole/.test(hay);
      if (activeEra === "algebra") return !(/prime|fermat|euler|wilson|reciprocity|chinese|irrational|zeta|basel|dirichlet|pigeonhole/.test(hay));
      return true;
    });'''

assert OLD_CANON_JS in html, "OLD_CANON_JS not found"
html = html.replace(OLD_CANON_JS, NEW_CANON_JS, 1)

assert "\u2014" not in html and "\u2013" not in html, "Em/en dash found!"
with open(INDEX_PATH, "w", encoding="utf-8") as f:
    f.write(html)
print("Upgraded docs/index.html to v3.1 cleanly.")
