#!/usr/bin/env python3
"""Upgrades docs/index.html to v4.1: Custom WebGL GLSL high-density crimson/obsidian micro-voxel particle sculptures + non-blocking tooltip."""
import os
import re

INDEX_PATH = os.path.expanduser("~/tarski/docs/index.html")
with open(INDEX_PATH, "r", encoding="utf-8") as f:
    html = f.read()

# 1. Move hover tooltip cleanly below the sculpture so it NEVER blocks the 3D model
OLD_TT = r""".sculpture-tooltip {
  position: absolute;
  bottom: 42px;
  left: 50%;
  transform: translateX(-50%) translateY(8px);"""

NEW_TT = r""".sculpture-tooltip {
  position: absolute;
  top: 282px;
  left: 50%;
  transform: translateX(-50%) translateY(6px);"""

if OLD_TT in html:
    html = html.replace(OLD_TT, NEW_TT, 1)

# 2. Replace the chunky BoxGeometry InstancedMesh with a custom GLSL high-density micro-voxel ShaderMaterial
GLSL_3D_JS = r'''/* =========================================================================
   2. FOUR CUSTOM GLSL MICRO-VOXEL 3D SCULPTURES (Obsidian + Layered Crimson)
   ========================================================================= */
(function() {
  if (typeof THREE === "undefined") return;

  var VERT = [
    "attribute float aShade;",
    "attribute float aPhase;",
    "attribute float aSize;",
    "uniform float uTime;",
    "uniform float uHover;",
    "uniform float uPixelRatio;",
    "varying float vShade;",
    "varying float vDepth;",
    "varying float vPulse;",
    "void main() {",
    "  vec3 p = position;",
    "  float wave = sin(uTime * 2.1 + aPhase + p.y * 3.2) * (0.018 + 0.032 * uHover);",
    "  p += normalize(position + vec3(0.0001)) * wave;",
    "  vec4 mv = modelViewMatrix * vec4(p, 1.0);",
    "  float dist = max(1.5, -mv.z);",
    "  gl_Position = projectionMatrix * mv;",
    "  gl_PointSize = aSize * uPixelRatio * (3.6 / dist) * (1.0 + 0.16 * uHover);",
    "  vDepth = clamp((mv.z + 6.4) / 2.6, 0.12, 1.0);",
    "  vShade = aShade;",
    "  vPulse = 0.5 + 0.5 * sin(uTime * 2.4 + aPhase);",
    "}"
  ].join("\n");

  var FRAG = [
    "uniform float uHover;",
    "varying float vShade;",
    "varying float vDepth;",
    "varying float vPulse;",
    "void main() {",
    "  vec2 uv = gl_PointCoord - vec2(0.5);",
    "  float d = max(abs(uv.x), abs(uv.y));",
    "  if (d > 0.48) discard;",
    "  float edge = smoothstep(0.48, 0.14, d);",
    "  float lum = clamp(vShade * 0.72 + vDepth * 0.42 + vPulse * 0.16 + uHover * 0.18, 0.0, 1.0);",
    "  vec3 cDark  = vec3(0.11, 0.09, 0.10);",
    "  vec3 cDeep  = vec3(0.46, 0.02, 0.07);",
    "  vec3 cCrim  = vec3(0.86, 0.04, 0.14);",
    "  vec3 cHot   = vec3(1.00, 0.22, 0.34);",
    "  vec3 cSpark = vec3(1.00, 0.76, 0.80);",
    "  vec3 col = mix(cDark, cDeep, smoothstep(0.12, 0.42, lum));",
    "  col = mix(col, cCrim, smoothstep(0.38, 0.70, lum));",
    "  col = mix(col, cHot,  smoothstep(0.68, 0.90, lum));",
    "  col = mix(col, cSpark, smoothstep(0.90, 1.00, lum));",
    "  float alpha = edge * (0.28 + 0.72 * vDepth);",
    "  gl_FragColor = vec4(col, alpha);",
    "}"
  ].join("\n");

  function buildCloud(kind) {
    var pos = [], shade = [], phase = [], size = [];
    function pushPt(x, y, z, sh, sz) {
      pos.push(x, y, z);
      shade.push(sh);
      phase.push(x * 2.3 + y * 3.1 + z * 1.9);
      size.push(sz);
    }

    if (kind === "slicer") {
      // Dense 3D hollow architectural cube frame + glowing inner ruby core (like Modal's cube)
      var n = 20, step = 0.098, half = (n - 1) * step / 2;
      for (var x = 0; x < n; x++) {
        for (var y = 0; y < n; y++) {
          for (var z = 0; z < n; z++) {
            var bx = (x <= 2 || x >= n - 3) ? 1 : 0;
            var by = (y <= 2 || y >= n - 3) ? 1 : 0;
            var bz = (z <= 2 || z >= n - 3) ? 1 : 0;
            var onEdge = (bx + by + bz >= 2);
            var inCore = (x >= 7 && x <= 12 && y >= 7 && y <= 12 && z >= 7 && z <= 12);
            if ((onEdge && Math.random() < 0.72) || (inCore && Math.random() < 0.55)) {
              var j = 0.015;
              var px = x * step - half + (Math.random() - 0.5) * j;
              var py = y * step - half + (Math.random() - 0.5) * j;
              var pz = z * step - half + (Math.random() - 0.5) * j;
              var lit = inCore ? (0.72 + Math.random() * 0.28) : (0.25 + 0.55 * ((px + py + 1.8) / 3.6));
              pushPt(px, py, pz, lit, inCore ? 4.4 : 3.5);
            }
          }
        }
      }
    } else if (kind === "gauntlet") {
      // 4 dense stacked volumetric plates (4 independent kernels, rich crimson/obsidian depth)
      var layers = [-0.72, -0.24, 0.24, 0.72];
      var g = 22, sp = 0.088, h = (g - 1) * sp / 2;
      for (var li = 0; li < layers.length; li++) {
        for (var gx = 0; gx < g; gx++) {
          for (var gz = 0; gz < g; gz++) {
            var rim = (gx <= 1 || gx >= g - 2 || gz <= 1 || gz >= g - 2);
            if (rim || Math.random() < 0.58) {
              var px2 = gx * sp - h + (Math.random() - 0.5) * 0.014;
              var py2 = layers[li] + (Math.random() - 0.5) * 0.055;
              var pz2 = gz * sp - h + (Math.random() - 0.5) * 0.014;
              var lit2 = rim ? (0.68 + 0.28 * (li / 3)) : (0.2 + 0.55 * (li / 3) + Math.random() * 0.15);
              pushPt(px2, py2, pz2, lit2, rim ? 4.2 : 3.3);
            }
          }
        }
      }
    } else if (kind === "manifold") {
      // 3,200-particle volumetric elliptic torus with luminous meridian filaments
      var R = 0.84, r = 0.37;
      for (var i = 0; i < 3200; i++) {
        var phi = Math.random() * Math.PI * 2;
        var theta = Math.random() * Math.PI * 2;
        var rr = r * (0.88 + 0.14 * Math.random());
        var px3 = (R + rr * Math.cos(theta)) * Math.cos(phi);
        var py3 = rr * Math.sin(theta);
        var pz3 = (R + rr * Math.cos(theta)) * Math.sin(phi);
        var ny = Math.sin(theta), nx = Math.cos(theta) * Math.cos(phi);
        var lit3 = 0.28 + 0.68 * Math.max(0, 0.5 * nx + 0.7 * ny + 0.4);
        pushPt(px3, py3, pz3, lit3, (i % 7 === 0) ? 4.2 : 3.1);
      }
    } else if (kind === "seal") {
      // Dense stepped volumetric voxel prism (like Modal's terraced crystal, in glowing crimson/obsidian)
      var steps = 16, sp3 = 0.105;
      for (var ly = 0; ly < steps; ly++) {
        var span = steps - ly;
        var off = (span - 1) * sp3 / 2;
        var yy = (ly - steps / 2) * sp3 * 0.95;
        for (var ix = 0; ix < span; ix++) {
          for (var iz = 0; iz < span; iz++) {
            var shell = (ix <= 1 || ix >= span - 2 || iz <= 1 || iz >= span - 2 || ly === 0 || ly >= steps - 2);
            if (shell && Math.random() < 0.78) {
              var px4 = ix * sp3 - off + (Math.random() - 0.5) * 0.015;
              var pz4 = iz * sp3 - off + (Math.random() - 0.5) * 0.015;
              var frontFace = (ix >= span - 2 || iz >= span - 2) ? 0.38 : 0.0;
              var lit4 = Math.min(1.0, 0.24 + (ly / steps) * 0.45 + frontFace + Math.random() * 0.14);
              pushPt(px4, -yy, pz4, lit4, frontFace > 0 ? 4.4 : 3.4);
            }
          }
        }
      }
    }

    var gOut = new THREE.BufferGeometry();
    gOut.setAttribute("position", new THREE.Float32BufferAttribute(pos, 3));
    gOut.setAttribute("aShade", new THREE.Float32BufferAttribute(shade, 1));
    gOut.setAttribute("aPhase", new THREE.Float32BufferAttribute(phase, 1));
    gOut.setAttribute("aSize", new THREE.Float32BufferAttribute(size, 1));
    return gOut;
  }

  function mountCloud(canvasId, kind) {
    var canvas = document.getElementById(canvasId);
    if (!canvas) return;
    var slot = canvas.parentElement;

    var renderer;
    try {
      renderer = new THREE.WebGLRenderer({ canvas: canvas, antialias: true, alpha: true, powerPreference: "high-performance" });
    } catch (e) { return; }
    var dpr = Math.min(window.devicePixelRatio || 1, 2);
    renderer.setPixelRatio(dpr);

    var scene = new THREE.Scene();
    var camera = new THREE.PerspectiveCamera(34, 1, 0.1, 40);
    camera.position.set(0, 0.15, 4.9);

    var geom = buildCloud(kind);
    var uniforms = {
      uTime: { value: Math.random() * 10 },
      uHover: { value: 0 },
      uPixelRatio: { value: dpr }
    };
    var mat = new THREE.ShaderMaterial({
      vertexShader: VERT,
      fragmentShader: FRAG,
      uniforms: uniforms,
      transparent: true,
      depthWrite: false,
      blending: THREE.AdditiveBlending
    });

    var points = new THREE.Points(geom, mat);
    points.rotation.set(0.42, 0.65, 0);
    scene.add(points);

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
    var vx = 0, vy = 0.0052;
    slot.addEventListener("mouseenter", function() { hovered = true; });
    slot.addEventListener("mouseleave", function() { hovered = false; dragging = false; });
    slot.addEventListener("mousedown", function(e) { dragging = true; lx = e.clientX; ly = e.clientY; });
    window.addEventListener("mousemove", function(e) {
      if (!dragging) return;
      var dx = e.clientX - lx, dy = e.clientY - ly;
      lx = e.clientX; ly = e.clientY;
      points.rotation.y += dx * 0.011;
      points.rotation.x += dy * 0.011;
      vx = dy * 0.002; vy = dx * 0.002;
    });
    window.addEventListener("mouseup", function() { dragging = false; });

    function animate() {
      uniforms.uTime.value += 0.022;
      uniforms.uHover.value += ((hovered ? 1.0 : 0.0) - uniforms.uHover.value) * 0.08;
      if (!dragging) {
        points.rotation.y += vy;
        points.rotation.x += vx;
        vx *= 0.93;
        vy = vy * 0.95 + (hovered ? 0.0105 : 0.005) * 0.05;
      }
      renderer.render(scene, camera);
      requestAnimationFrame(animate);
    }
    animate();
  }

  mountCloud("c3d-slicer", "slicer");
  mountCloud("c3d-gauntlet", "gauntlet");
  mountCloud("c3d-manifold", "manifold");
  mountCloud("c3d-seal", "seal");
})();'''

old_m = re.search(r'/\* =+\s*2\. FOUR HARDWARE-ACCELERATED.*?\}\)\(\);', html, re.S)
assert old_m, "Old WebGL block not found"
html = html[:old_m.start()] + GLSL_3D_JS + html[old_m.end():]

assert "\u2014" not in html and "\u2013" not in html, "Em/en dash detected!"
with open(INDEX_PATH, "w", encoding="utf-8") as f:
    f.write(html)
print("Upgraded docs/index.html to v4.1 (Custom GLSL Crimson/Obsidian Micro-Voxel Sculptures + Non-Blocking Tooltip).")
