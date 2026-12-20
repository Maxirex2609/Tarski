#!/usr/bin/env python3
"""Upgrades docs/index.html to v4.0: Hardware-accelerated Three.js WebGL instanced voxel sculptures + Global Ctrl+K Command Palette."""
import os
import re

INDEX_PATH = os.path.expanduser("~/tarski/docs/index.html")
with open(INDEX_PATH, "r", encoding="utf-8") as f:
    html = f.read()

# 1. Inject Three.js r160 UMD in <head> (idempotent)
THREE_TAG = '<script src="https://cdnjs.cloudflare.com/ajax/libs/three.js/r128/three.min.js"></script>'
if "three.js/r128" not in html:
    html = html.replace("</head>", THREE_TAG + "\n</head>", 1)

# 2. Add Command Palette CSS + subtle Cmd+K button in navbar
CMDP_CSS = r"""/* Global Ctrl+K Command Palette */
.nav-right { display: flex; align-items: center; gap: 8px; }
.nav-cmdk {
  display: inline-flex; align-items: center; gap: 6px;
  padding: 6px 12px; border-radius: 999px;
  border: 1px solid rgba(255,255,255,0.14);
  background: rgba(255,255,255,0.035);
  color: #a1a1aa; font-family: var(--mono); font-size: 0.74rem;
  cursor: pointer; transition: all 0.15s ease;
}
.nav-cmdk:hover { color: #ffffff; border-color: rgba(255,255,255,0.32); background: rgba(255,255,255,0.07); }
.cmdk-backdrop {
  position: fixed; inset: 0; z-index: 300;
  background: rgba(0,0,0,0.78); backdrop-filter: blur(18px);
  display: none; align-items: flex-start; justify-content: center;
  padding: 11vh 20px 20px;
}
.cmdk-backdrop.open { display: flex; }
.cmdk-box {
  width: 100%; max-width: 660px; border-radius: 16px;
  background: rgba(9,9,13,0.96);
  border: 1px solid rgba(255,255,255,0.16);
  box-shadow: 0 32px 90px rgba(0,0,0,0.92), 0 0 0 1px rgba(255,30,60,0.15);
  overflow: hidden;
}
.cmdk-top {
  display: flex; align-items: center; gap: 12px;
  padding: 14px 18px; border-bottom: 1px solid var(--line);
}
.cmdk-input {
  flex: 1; background: transparent; border: 0; outline: none;
  color: #ffffff; font-family: var(--sans); font-size: 0.98rem;
}
.cmdk-esc {
  font-family: var(--mono); font-size: 0.68rem; color: var(--dim);
  border: 1px solid var(--line-strong); padding: 3px 7px; border-radius: 5px;
}
.cmdk-list { max-height: 410px; overflow-y: auto; padding: 8px; }
.cmdk-item {
  width: 100%; text-align: left; border: 0; background: transparent;
  padding: 11px 14px; border-radius: 9px; cursor: pointer;
  display: flex; justify-content: space-between; align-items: center; gap: 12px;
  color: #d4d4d8; transition: background 0.1s ease;
}
.cmdk-item:hover, .cmdk-item.sel { background: rgba(200,8,21,0.18); color: #ffffff; }
.cmdk-it-title { font-size: 0.9rem; font-weight: 500; color: #ffffff; }
.cmdk-it-sub { font-family: var(--mono); font-size: 0.72rem; color: var(--muted); margin-top: 2px; }
.cmdk-it-tag {
  font-family: var(--mono); font-size: 0.67rem; text-transform: uppercase;
  padding: 3px 8px; border-radius: 999px; border: 1px solid var(--line-strong);
  color: #a1a1aa; white-space: nowrap;
}
.cmdk-foot {
  padding: 10px 16px; border-top: 1px solid var(--line);
  display: flex; justify-content: space-between;
  font-family: var(--mono); font-size: 0.7rem; color: var(--dim);
}
"""

if "/* Global Ctrl+K Command Palette */" not in html:
    html = html.replace("</style>", CMDP_CSS + "\n</style>", 1)

# Add Ctrl+K button next to GitHub in navbar
OLD_NAV_GH = '<a class="nav-gh" href="https://github.com/Maxirex2609/Tarski" target="_blank" rel="noopener">GitHub</a>'
NEW_NAV_RIGHT = '<div class="nav-right"><button class="nav-cmdk" id="open-cmdk" title="Search everything">Search <span>Ctrl K</span></button>' + OLD_NAV_GH + '</div>'
if 'id="open-cmdk"' not in html and OLD_NAV_GH in html:
    html = html.replace(OLD_NAV_GH, NEW_NAV_RIGHT, 1)

# 3. Replace the 2D canvas 3D sculptures with True WebGL Three.js Instanced Voxel Sculptures
WEBGL_3D_JS = r'''/* =========================================================================
   2. FOUR HARDWARE-ACCELERATED WEBGL THREE.JS VOLUMETRIC VOXEL SCULPTURES
   ========================================================================= */
(function() {
  if (typeof THREE === "undefined") return;

  function buildVoxelData(kind) {
    var voxels = [];
    if (kind === "slicer") {
      // 9x9x9 hollow architectural voxel frame + blazing inner ruby core
      var n = 9, step = 0.23, half = (n - 1) * step / 2;
      for (var x = 0; x < n; x++) {
        for (var y = 0; y < n; y++) {
          for (var z = 0; z < n; z++) {
            var e = (x <= 1 || x >= n - 2 ? 1 : 0) + (y <= 1 || y >= n - 2 ? 1 : 0) + (z <= 1 || z >= n - 2 ? 1 : 0);
            var core = (x >= 3 && x <= 5 && y >= 3 && y <= 5 && z >= 3 && z <= 5);
            if (e >= 2 || core) {
              voxels.push({
                x: x * step - half, y: y * step - half, z: z * step - half,
                scale: core ? 0.18 : 0.145,
                core: core,
                phase: x * 0.6 + y * 0.8 + z * 0.5
              });
            }
          }
        }
      }
    } else if (kind === "gauntlet") {
      // 4 stacked volumetric voxel compute slabs (4 independent kernels)
      var layers = [-0.72, -0.24, 0.24, 0.72];
      var g = 9, sp = 0.21, h = (g - 1) * sp / 2;
      for (var li = 0; li < layers.length; li++) {
        for (var gx = 0; gx < g; gx++) {
          for (var gz = 0; gz < g; gz++) {
            if ((gx + gz) % 2 === 0 || gx === 0 || gx === g - 1 || gz === 0 || gz === g - 1) {
              var rim = (gx === 0 || gx === g - 1 || gz === 0 || gz === g - 1);
              voxels.push({
                x: gx * sp - h, y: layers[li], z: gz * sp - h,
                scale: rim ? 0.15 : 0.135,
                core: rim || li === 3,
                layer: li,
                phase: li * 1.4 + gx * 0.3 + gz * 0.3
              });
            }
          }
        }
      }
    } else if (kind === "manifold") {
      // High-density 3D parametric elliptic torus (y^2 = x^3 + ax + b over C)
      var R = 0.86, r = 0.36;
      for (var u = 0; u < 38; u++) {
        var phi = (u / 38) * Math.PI * 2;
        for (var v = 0; v < 16; v++) {
          var theta = (v / 16) * Math.PI * 2;
          voxels.push({
            x: (R + r * Math.cos(theta)) * Math.cos(phi),
            y: r * Math.sin(theta),
            z: (R + r * Math.cos(theta)) * Math.sin(phi),
            scale: (v % 4 === 0) ? 0.125 : 0.095,
            core: (v % 4 === 0) || (u % 8 === 0),
            phase: phi * 2 + theta
          });
        }
      }
    } else if (kind === "seal") {
      // Stepped volumetric voxel prism / cryptographic ziggurat (Modal-beating ruby shine)
      var levels = 9, sp2 = 0.19;
      for (var ly = 0; ly < levels; ly++) {
        var span = levels - ly;
        var off = (span - 1) * sp2 / 2;
        var yy = (ly - 4) * sp2;
        for (var ix = 0; ix < span; ix++) {
          for (var iz = 0; iz < span; iz++) {
            var shell = (ix === 0 || ix === span - 1 || iz === 0 || iz === span - 1 || ly === 0 || ly === levels - 1);
            if (shell) {
              voxels.push({
                x: ix * sp2 - off, y: -yy, z: iz * sp2 - off,
                scale: 0.155,
                core: (ix === span - 1 || iz === span - 1 || ly >= levels - 2),
                phase: ly * 0.55 + ix * 0.25 + iz * 0.25
              });
            }
          }
        }
      }
    }
    return voxels;
  }

  function mountWebGLSculpture(canvasId, kind) {
    var canvas = document.getElementById(canvasId);
    if (!canvas) return;
    var slot = canvas.parentElement;

    var renderer;
    try {
      renderer = new THREE.WebGLRenderer({ canvas: canvas, antialias: true, alpha: true, powerPreference: "high-performance" });
    } catch (e) {
      return;
    }
    renderer.setPixelRatio(Math.min(window.devicePixelRatio || 1, 2));
    renderer.toneMapping = THREE.ACESFilmicToneMapping;
    renderer.toneMappingExposure = 1.35;

    var scene = new THREE.Scene();
    var camera = new THREE.PerspectiveCamera(34, 1, 0.1, 40);
    camera.position.set(0, 0.2, 5.1);

    // Dramatic 3-point physical studio lighting for intense ruby/white-hot specular shine
    var amb = new THREE.AmbientLight(0x3a0710, 0.9);
    scene.add(amb);

    var keyLight = new THREE.DirectionalLight(0xfff1f3, 2.2);
    keyLight.position.set(3.2, 4.0, 3.8);
    scene.add(keyLight);

    var crimsonCore = new THREE.PointLight(0xff1e3c, 3.4, 12, 1.4);
    crimsonCore.position.set(-1.6, 1.2, 2.2);
    scene.add(crimsonCore);

    var rimLight = new THREE.DirectionalLight(0xdbe8ff, 1.2);
    rimLight.position.set(-3.5, -2.5, -2.5);
    scene.add(rimLight);

    var voxels = buildVoxelData(kind);
    var geom = new THREE.BoxGeometry(1, 1, 1);
    var mat = new THREE.MeshPhysicalMaterial({
      color: 0xffffff,
      metalness: 0.38,
      roughness: 0.16,
      clearcoat: 1.0,
      clearcoatRoughness: 0.1,
      emissive: 0x3a030c,
      emissiveIntensity: 0.72
    });

    var mesh = new THREE.InstancedMesh(geom, mat, voxels.length);
    var dummy = new THREE.Object3D();
    var colHot = new THREE.Color(0xff4d6d);
    var colRuby = new THREE.Color(0xd90429);
    var colSilver = new THREE.Color(0xd4d4dc);

    for (var i = 0; i < voxels.length; i++) {
      var v = voxels[i];
      dummy.position.set(v.x, v.y, v.z);
      dummy.scale.setScalar(v.scale);
      dummy.updateMatrix();
      mesh.setMatrixAt(i, dummy.matrix);
      mesh.setColorAt(i, v.core ? (i % 3 === 0 ? colHot : colRuby) : colSilver);
    }
    mesh.instanceMatrix.needsUpdate = true;
    if (mesh.instanceColor) mesh.instanceColor.needsUpdate = true;

    var group = new THREE.Group();
    group.add(mesh);
    group.rotation.set(0.42, 0.62, 0);
    scene.add(group);

    function resize() {
      var r = canvas.getBoundingClientRect();
      var w = Math.max(1, r.width), h = Math.max(1, r.height);
      renderer.setSize(w, h, false);
      camera.aspect = w / h;
      camera.updateProjectionMatrix();
    }
    resize();
    window.addEventListener("resize", resize);

    var hovered = false, dragging = false, lx = 0, ly = 0;
    var vx = 0, vy = 0.006;
    slot.addEventListener("mouseenter", function() { hovered = true; });
    slot.addEventListener("mouseleave", function() { hovered = false; dragging = false; });
    slot.addEventListener("mousedown", function(e) { dragging = true; lx = e.clientX; ly = e.clientY; });
    window.addEventListener("mousemove", function(e) {
      if (!dragging) return;
      var dx = e.clientX - lx, dy = e.clientY - ly;
      lx = e.clientX; ly = e.clientY;
      group.rotation.y += dx * 0.012;
      group.rotation.x += dy * 0.012;
      vx = dy * 0.002; vy = dx * 0.002;
    });
    window.addEventListener("mouseup", function() { dragging = false; });

    var t = Math.random() * 8;
    var targetScale = 1.0;
    function animate() {
      t += 0.025;
      if (!dragging) {
        group.rotation.y += vy;
        group.rotation.x += vx;
        vx *= 0.93;
        vy = vy * 0.95 + (hovered ? 0.011 : 0.0055) * 0.05;
      }
      var desired = hovered ? 1.09 : 1.0;
      targetScale += (desired - targetScale) * 0.1;
      group.scale.setScalar(targetScale);

      // Orbit the crimson highlight light smoothly for living metallic shine
      crimsonCore.position.x = Math.cos(t * 0.9) * 2.4;
      crimsonCore.position.y = Math.sin(t * 0.7) * 1.8;
      crimsonCore.intensity = hovered ? 4.8 : 3.4;

      // Subtle living voxel wave on gauntlet & slicer
      if (kind === "gauntlet" || kind === "slicer") {
        for (var j = 0; j < voxels.length; j++) {
          var v2 = voxels[j];
          var pulse = 1 + 0.14 * Math.sin(t * 2.4 + v2.phase);
          dummy.position.set(v2.x, v2.y + (kind === "gauntlet" ? Math.sin(t * 1.8 + v2.phase) * 0.025 : 0), v2.z);
          dummy.scale.setScalar(v2.scale * (v2.core ? pulse : 1));
          dummy.updateMatrix();
          mesh.setMatrixAt(j, dummy.matrix);
        }
        mesh.instanceMatrix.needsUpdate = true;
      }

      renderer.render(scene, camera);
      requestAnimationFrame(animate);
    }
    animate();
  }

  mountWebGLSculpture("c3d-slicer", "slicer");
  mountWebGLSculpture("c3d-gauntlet", "gauntlet");
  mountWebGLSculpture("c3d-manifold", "manifold");
  mountWebGLSculpture("c3d-seal", "seal");
})();'''

old_3d_m = re.search(r'/\* =+\s*2\. FOUR BORDERLESS.*?\}\)\(\);', html, re.S)
assert old_3d_m, "3D block not found in docs/index.html"
html = html[:old_3d_m.start()] + WEBGL_3D_JS + html[old_3d_m.end():]

# 4. Inject Global Ctrl+K Command Palette HTML + JS before </body>
CMDP_HTML_JS = r'''<!-- TARSKI_CMDK_START -->
<div class="cmdk-backdrop" id="cmdk-modal">
  <div class="cmdk-box">
    <div class="cmdk-top">
      <input type="text" class="cmdk-input" id="cmdk-input" placeholder="Search 25 Canon theorems, 1,000 proofs, 597 BSD statements..." autocomplete="off">
      <span class="cmdk-esc">ESC</span>
    </div>
    <div class="cmdk-list" id="cmdk-list"></div>
    <div class="cmdk-foot">
      <span>Up/Down to navigate · Enter to open</span>
      <span>TARSKI Global Index</span>
    </div>
  </div>
</div>
<script>
(function() {
  var modal = document.getElementById("cmdk-modal");
  var input = document.getElementById("cmdk-input");
  var listEl = document.getElementById("cmdk-list");
  var openBtn = document.getElementById("open-cmdk");
  var items = [];
  var loaded = false;
  var selIdx = 0;
  var currentMatches = [];

  function esc(s) {
    return String(s || "").replace(/&/g,"&amp;").replace(/</g,"&lt;").replace(/>/g,"&gt;");
  }

  function loadIndex() {
    if (loaded) return;
    loaded = true;
    items = [
      { title: "Open Human-Readable BSD Blueprint Encyclopedia", sub: "597 KaTeX statements · 13,162 Lean cone files", tag: "PAGE", action: function() { window.location.href = "proofs.html"; } },
      { title: "Jump to C17 Engine Architecture", sub: "decompiler/cone_slice.c · gauntlet/runner.c", tag: "SECTION", action: function() { close(); window.location.hash = "#engine"; } },
      { title: "Jump to 25 / 25 Hall of Fame", sub: "Landmark theorems verified 4/4", tag: "SECTION", action: function() { close(); window.location.hash = "#canon"; } },
      { title: "Jump to 1,000 Audited Proofs Ledger", sub: "Complete multi-kernel verification feed", tag: "SECTION", action: function() { close(); window.location.hash = "#ledger"; } }
    ];

    function fJson(a, b) { return fetch(a).then(function(r){ if(!r.ok) throw 0; return r.json(); }).catch(function(){ return fetch(b).then(function(r){ return r.json(); }); }); }

    fJson("../benchmarks/hall_of_fame_results.json", "https://raw.githubusercontent.com/Maxirex2609/Tarski/main/benchmarks/hall_of_fame_results.json").then(function(d) {
      var arr = Array.isArray(d) ? d : (d.results || d.theorems || d.items || []);
      arr.forEach(function(x) {
        items.push({
          title: x.title || x.name || x.slug,
          sub: (x.author || "") + " · " + (x.target || x.module || ""),
          tag: "CANON 4/4",
          action: function() { close(); window.location.hash = "#canon"; var s = document.getElementById("canon-search"); if(s){ s.value = x.title || ""; s.dispatchEvent(new Event("input")); } }
        });
      });
      render();
    }).catch(function(){});

    fJson("../benchmarks/live_feed.json", "https://raw.githubusercontent.com/Maxirex2609/Tarski/main/benchmarks/live_feed.json").then(function(d) {
      var arr = Array.isArray(d) ? d : (d.proofs || d.results || d.items || []);
      arr.forEach(function(x) {
        items.push({
          title: x.title || x.slug,
          sub: x.module || x.target || "",
          tag: "LEDGER 4/4",
          action: function() { close(); window.location.hash = "#ledger"; var s = document.getElementById("ledger-search"); if(s){ s.value = x.title || x.slug || ""; s.dispatchEvent(new Event("input")); } }
        });
      });
      render();
    }).catch(function(){});

    fJson("data/bsd_blueprint.json", "https://raw.githubusercontent.com/Maxirex2609/Tarski/main/docs/data/bsd_blueprint.json").then(function(d) {
      (d.statements || []).forEach(function(st) {
        items.push({
          title: st.kind + " " + st.num + (st.title ? (": " + st.title) : ""),
          sub: "BSD Ch." + st.chapter + " · " + st.id + " · " + st.lean_tier,
          tag: "BSD PAPER",
          action: function() { window.location.href = "proofs.html#stmt=" + encodeURIComponent(st.id); }
        });
      });
      render();
    }).catch(function(){});
  }

  function render() {
    var q = (input.value || "").trim().toLowerCase();
    currentMatches = items.filter(function(it) {
      if (!q) return true;
      return (it.title + " " + it.sub + " " + it.tag).toLowerCase().indexOf(q) !== -1;
    }).slice(0, 18);
    if (selIdx >= currentMatches.length) selIdx = 0;
    listEl.innerHTML = currentMatches.map(function(it, i) {
      return '<button class="cmdk-item ' + (i === selIdx ? 'sel' : '') + '" data-i="' + i + '">' +
        '<div><div class="cmdk-it-title">' + esc(it.title) + '</div><div class="cmdk-it-sub">' + esc(it.sub) + '</div></div>' +
        '<span class="cmdk-it-tag">' + esc(it.tag) + '</span></button>';
    }).join("") || '<div style="padding:20px;color:#71717a;font-size:0.85rem;">No matching theorems, proofs, or statements.</div>';

    listEl.querySelectorAll(".cmdk-item").forEach(function(btn) {
      btn.addEventListener("click", function() {
        var idx = parseInt(btn.getAttribute("data-i"), 10);
        if (currentMatches[idx]) currentMatches[idx].action();
      });
    });
  }

  function open() {
    loadIndex();
    modal.classList.add("open");
    input.value = "";
    selIdx = 0;
    render();
    setTimeout(function() { input.focus(); }, 20);
  }
  function close() { modal.classList.remove("open"); }

  if (openBtn) openBtn.addEventListener("click", open);
  modal.addEventListener("click", function(e) { if (e.target === modal) close(); });
  input.addEventListener("input", function() { selIdx = 0; render(); });
  window.addEventListener("keydown", function(e) {
    if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === "k") {
      e.preventDefault();
      if (modal.classList.contains("open")) close(); else open();
    } else if (modal.classList.contains("open")) {
      if (e.key === "Escape") close();
      else if (e.key === "ArrowDown") { e.preventDefault(); selIdx = (selIdx + 1) % Math.max(1, currentMatches.length); render(); }
      else if (e.key === "ArrowUp") { e.preventDefault(); selIdx = (selIdx - 1 + Math.max(1, currentMatches.length)) % Math.max(1, currentMatches.length); render(); }
      else if (e.key === "Enter" && currentMatches[selIdx]) { e.preventDefault(); currentMatches[selIdx].action(); }
    }
  });
})();
</script>
<!-- TARSKI_CMDK_END -->'''

html = re.sub(r'<!-- TARSKI_CMDK_START -->.*?<!-- TARSKI_CMDK_END -->\s*', '', html, flags=re.S)
pos = html.rfind("</body>"); assert pos != -1; html = html[:pos] + CMDP_HTML_JS + "\n" + html[pos:]

assert "\u2014" not in html and "\u2013" not in html, "Em/en dash detected!"
with open(INDEX_PATH, "w", encoding="utf-8") as f:
    f.write(html)
print("Upgraded docs/index.html to v4.0 (WebGL Three.js Voxel Sculptures + Global Ctrl+K Command Palette).")
