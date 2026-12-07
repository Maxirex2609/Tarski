/* TARSKI Intuition Layer — 120 FPS Live Cosmic Reality Sandbox (WebGL2 HDR Bloom + 50k GPU Dust + Fullscreen) */
(function () {
  'use strict';

  const ALLOWED_ENGINES = new Set([
    'manifold_projection', 'extremal_graph', 'matrix_optimization', 'complex_field', 'term_state_explorer'
  ]);

  function hashStr(s) {
    let h = 2166136261 >>> 0;
    for (let i = 0; i < s.length; ++i) { h ^= s.charCodeAt(i); h = Math.imul(h, 16777619) >>> 0; }
    return h >>> 0;
  }

  function mulberry32(seed) {
    let a = seed >>> 0;
    return function () {
      a = (a + 0x6D2B79F5) >>> 0;
      let t = Math.imul(a ^ (a >>> 15), 1 | a);
      t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
      return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
    };
  }

  const LENSES = [
    { id: 0, key: 'nebula', label: 'Nebula Pillars' },
    { id: 1, key: 'accretion', label: 'Accretion Rings' },
    { id: 2, key: 'spiral', label: 'Spiral Galaxy' },
    { id: 3, key: 'singularity', label: 'Warp Tunnel' },
    { id: 4, key: 'rift', label: 'Chromatic Rift' }
  ];

  const PALETTES = [
    { name: 'JWST Pillars', accent: '#f59e0b', a: [0.96, 0.56, 0.16], b: [0.16, 0.50, 0.98], core: [1.00, 0.97, 0.88] },
    { name: 'Saturnian Rings', accent: '#60a5fa', a: [0.24, 0.62, 0.98], b: [0.94, 0.28, 0.22], core: [0.95, 0.98, 1.00] },
    { name: 'Golden Spiral', accent: '#fbbf24', a: [1.00, 0.76, 0.26], b: [0.68, 0.34, 0.10], core: [1.00, 0.98, 0.90] },
    { name: 'Chromatic Rift', accent: '#c084fc', a: [0.72, 0.24, 1.00], b: [0.14, 0.84, 1.00], core: [0.98, 0.95, 1.00] },
    { name: 'Carina Deep', accent: '#fb7185', a: [0.96, 0.28, 0.50], b: [0.12, 0.76, 0.86], core: [1.00, 0.96, 0.98] }
  ];

  function classifyLean(name, sig) {
    const text = (String(name || '') + ' ' + String(sig || '')).toLowerCase();
    if (/poincare|smooth|manifold|sphere|topo|geom|bundle|homotopy/.test(text)) return 'manifold_projection';
    if (/erdos|prime|basis|residue|graph|ramsey|extremal|number|mod/.test(text)) return 'extremal_graph';
    if (/permanent|matrix|birkhoff|minc|polytope|eigen|norm|convex/.test(text)) return 'matrix_optimization';
    if (/zeta|riemann|complex|analytic|holomorphic|fourier|harmonic/.test(text)) return 'complex_field';
    return 'term_state_explorer';
  }

  function validateSpec(spec) {
    const s = Object.assign({ title: 'Live Proof Reality', subtitle: 'Procedural cosmic field synthesized from live proof topology', engine: 'term_state_explorer' }, spec || {});
    if (!ALLOWED_ENGINES.has(s.engine)) s.engine = classifyLean(s.title, s.signature);
    return s;
  }

  function injectStyles() {
    if (document.getElementById('tarski-viz-cosmic-css')) return;
    const st = document.createElement('style');
    st.id = 'tarski-viz-cosmic-css';
    st.textContent =
      '.viz-full{position:relative;width:100%;background:#020307;border:1px solid rgba(255,255,255,0.09);border-radius:6px;overflow:hidden;box-shadow:0 24px 64px rgba(0,0,0,0.55);}\n' +
      '.viz-full.fs,.viz-full:fullscreen{position:fixed!important;inset:0!important;z-index:99999!important;width:100vw!important;height:100vh!important;border:0!important;border-radius:0!important;}\n' +
      '.viz-stage{position:relative;width:100%;height:700px;background:#020307;overflow:hidden;}\n' +
      '.viz-full.fs .viz-stage,.viz-full:fullscreen .viz-stage{height:100vh!important;}\n' +
      '.viz-gl,.viz-2d{position:absolute;inset:0;width:100%;height:100%;display:block;}\n' +
      '.viz-2d{pointer-events:none;}\n' +
      '.viz-top-left{position:absolute;top:16px;left:16px;z-index:12;pointer-events:none;max-width:520px;padding:10px 14px;background:rgba(5,8,15,0.56);backdrop-filter:blur(22px) saturate(140%);-webkit-backdrop-filter:blur(22px) saturate(140%);border:1px solid rgba(255,255,255,0.09);border-radius:6px;}\n' +
      '.viz-pill-badge{display:inline-block;font-family:ui-monospace,SFMono-Regular,Menlo,monospace;font-size:9px;font-weight:600;letter-spacing:0.14em;text-transform:uppercase;color:#fbbf24;border:1px solid rgba(251,191,36,0.34);background:rgba(251,191,36,0.07);padding:3px 7px;border-radius:3px;margin-bottom:7px;}\n' +
      '.viz-float-title{font-family:-apple-system,BlinkMacSystemFont,"Inter",sans-serif;font-size:15px;font-weight:600;color:#f8fafc;letter-spacing:-0.01em;line-height:1.25;}\n' +
      '.viz-float-sub{margin-top:3px;font-family:ui-monospace,SFMono-Regular,Menlo,monospace;font-size:10.5px;color:rgba(148,163,184,0.88);line-height:1.4;}\n' +
      '.viz-top-right{position:absolute;top:16px;right:16px;z-index:12;display:flex;align-items:center;gap:6px;}\n' +
      '.viz-telemetry{padding:8px 11px;background:rgba(5,8,15,0.56);backdrop-filter:blur(20px);-webkit-backdrop-filter:blur(20px);border:1px solid rgba(255,255,255,0.09);border-radius:5px;font-family:ui-monospace,SFMono-Regular,Menlo,monospace;font-size:10px;font-variant-numeric:tabular-nums;letter-spacing:0.08em;color:rgba(226,232,240,0.84);pointer-events:none;}\n' +
      '.viz-btn{appearance:none;border:1px solid rgba(255,255,255,0.10);background:rgba(5,8,15,0.58);backdrop-filter:blur(20px);-webkit-backdrop-filter:blur(20px);color:rgba(226,232,240,0.82);font:500 10px/1 ui-monospace,SFMono-Regular,Menlo,monospace;letter-spacing:0.12em;text-transform:uppercase;padding:8px 11px;border-radius:5px;cursor:pointer;transition:border-color 150ms,background 150ms,color 150ms;}\n' +
      '.viz-btn:hover{border-color:rgba(255,255,255,0.28);background:rgba(255,255,255,0.08);color:#fff;}\n' +
      '.viz-dock{position:absolute;left:50%;bottom:16px;transform:translateX(-50%);z-index:12;display:flex;align-items:center;gap:2px;padding:4px 6px;background:rgba(5,8,15,0.62);backdrop-filter:blur(24px) saturate(150%);-webkit-backdrop-filter:blur(24px) saturate(150%);border:1px solid rgba(255,255,255,0.10);border-radius:7px;box-shadow:0 16px 48px rgba(0,0,0,0.65);max-width:calc(100% - 24px);overflow-x:auto;}\n' +
      '.viz-dock button{position:relative;appearance:none;border:1px solid transparent;background:transparent;color:rgba(203,213,225,0.72);font:500 10px/1 ui-monospace,SFMono-Regular,Menlo,monospace;letter-spacing:0.11em;text-transform:uppercase;padding:7px 10px;border-radius:4px;cursor:pointer;white-space:nowrap;transition:color 150ms,background 150ms,border-color 150ms;}\n' +
      '.viz-dock button:hover{color:#fff;background:rgba(255,255,255,0.06);}\n' +
      '.viz-dock button.active{color:#fff;background:rgba(255,255,255,0.09);border-color:rgba(255,255,255,0.20);}\n' +
      '.viz-dock button.active::after{content:"";position:absolute;left:22%;right:22%;bottom:2px;height:1.5px;background:var(--viz-accent,#f59e0b);box-shadow:0 0 8px var(--viz-accent,#f59e0b);}\n' +
      '.viz-dock-sep{width:1px;height:16px;background:rgba(255,255,255,0.10);margin:0 4px;flex-shrink:0;}\n';
    document.head.appendChild(st);
  }

  function mat4Perspective(out, fovy, aspect, near, far) {
    const f = 1.0 / Math.tan(fovy * 0.5); out.fill(0);
    out[0] = f / Math.max(0.001, aspect); out[5] = f;
    out[10] = (far + near) / (near - far); out[11] = -1; out[14] = (2 * far * near) / (near - far);
  }
  function mat4LookAt(out, eye, center, up) {
    let zx = eye[0] - center[0], zy = eye[1] - center[1], zz = eye[2] - center[2];
    let zl = Math.hypot(zx, zy, zz) || 1; zx /= zl; zy /= zl; zz /= zl;
    let xx = up[1] * zz - up[2] * zy, xy = up[2] * zx - up[0] * zz, xz = up[0] * zy - up[1] * zx;
    let xl = Math.hypot(xx, xy, xz) || 1; xx /= xl; xy /= xl; xz /= xl;
    const yx = zy * xz - zz * xy, yy = zz * xx - zx * xz, yz = zx * xy - zy * xx;
    out[0] = xx; out[1] = yx; out[2] = zx; out[3] = 0; out[4] = xy; out[5] = yy; out[6] = zy; out[7] = 0;
    out[8] = xz; out[9] = yz; out[10] = zz; out[11] = 0;
    out[12] = -(xx * eye[0] + xy * eye[1] + xz * eye[2]);
    out[13] = -(yx * eye[0] + yy * eye[1] + yz * eye[2]);
    out[14] = -(zx * eye[0] + zy * eye[1] + zz * eye[2]);
    out[15] = 1;
  }
  function mat4Mul(out, a, b) {
    for (let c = 0; c < 4; ++c) {
      const b0 = b[c * 4], b1 = b[c * 4 + 1], b2 = b[c * 4 + 2], b3 = b[c * 4 + 3];
      out[c * 4 + 0] = a[0] * b0 + a[4] * b1 + a[8] * b2 + a[12] * b3;
      out[c * 4 + 1] = a[1] * b0 + a[5] * b1 + a[9] * b2 + a[13] * b3;
      out[c * 4 + 2] = a[2] * b0 + a[6] * b1 + a[10] * b2 + a[14] * b3;
      out[c * 4 + 3] = a[3] * b0 + a[7] * b1 + a[11] * b2 + a[15] * b3;
    }
  }

  const VS_FULL = `#version 300 es
precision highp float;
const vec2 POS[3] = vec2[3](vec2(-1.0,-1.0), vec2(3.0,-1.0), vec2(-1.0,3.0));
out vec2 vUv;
void main() { vec2 p = POS[gl_VertexID]; vUv = p * 0.5 + 0.5; gl_Position = vec4(p, 0.0, 1.0); }`;

  const FS_COSMOS_BG = `#version 300 es
precision highp float;
in vec2 vUv;
out vec4 fragColor;
uniform vec2 uRes, uCam, uPtr;
uniform float uTime, uSeed, uLens, uPulse, uGravity;
uniform vec3 uColA, uColB, uCore;

float hash21(vec2 p) { p = fract(p * vec2(123.34, 456.21)); p += dot(p, p + 45.32); return fract(p.x * p.y); }
float noise(vec2 p) {
  vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
  return mix(mix(hash21(i), hash21(i + vec2(1.0, 0.0)), f.x), mix(hash21(i + vec2(0.0, 1.0)), hash21(i + vec2(1.0, 1.0)), f.x), f.y);
}
float fbm(vec2 p) {
  float v = 0.0, a = 0.52;
  mat2 rot = mat2(0.80, 0.60, -0.60, 0.80);
  for (int i = 0; i < 6; ++i) { v += a * noise(p); p = rot * p * 2.02 + vec2(1.7, 9.2); a *= 0.5; }
  return v;
}
void main() {
  vec2 uv = (gl_FragCoord.xy - 0.5 * uRes) / min(uRes.x, uRes.y);
  // Subtle gravitational lens warp toward active cursor
  vec2 ptrUv = uPtr * vec2(uRes.x / min(uRes.x, uRes.y), uRes.y / min(uRes.x, uRes.y)) * 0.5;
  vec2 dp = uv - ptrUv;
  float pd = length(dp);
  uv -= dp * (uGravity * 0.08 * exp(-pd * 3.8));

  float r = length(uv);
  float ang = atan(uv.y, uv.x);
  float t = uTime * 0.045;
  vec2 p = uv * 1.55 + vec2(uCam.x * 0.20, uCam.y * 0.16);
  vec2 q = vec2(fbm(p + vec2(uSeed * 0.017, t)), fbm(p + vec2(4.2, 1.8 - t * 0.8)));
  vec2 w = vec2(fbm(p + 2.8 * q + vec2(1.7, 9.2 + t)), fbm(p + 2.8 * q + vec2(8.3, 2.8 - t * 0.6)));
  float f = fbm(p + 2.4 * w);

  vec3 col = vec3(0.004, 0.006, 0.014);
  col += uColA * pow(max(0.0, f - 0.26), 2.2) * 0.72;
  col += uColB * pow(max(0.0, length(q) - 0.40), 2.0) * 0.55;

  // Lens-specific volumetric phenomena
  if (uLens > 2.5 && uLens < 3.5) {
    // Warp Singularity vortex rings
    float tunnel = sin(10.0 / (r + 0.18) - uTime * 2.2 + ang * 3.0) * 0.5 + 0.5;
    float streaks = pow(max(0.0, fbm(vec2(ang * 4.0, r * 3.0 - uTime * 0.6))), 2.5);
    col += mix(uColB, uCore, tunnel) * streaks * exp(-r * 1.1) * 0.65;
  } else if (uLens > 3.5) {
    // Chromatic Rift fracture rays
    float rays = pow(abs(sin(ang * 5.0 + f * 2.4)), 14.0);
    col += mix(uColA, uColB, 0.5 + 0.5 * sin(ang * 3.0)) * rays * exp(-r * 0.9) * 0.85;
  }

  // Luminous galactic/singularity core + shockwave pulse
  float coreGlow = exp(-r * r * 5.5) * 0.48 + exp(-r * 2.4) * 0.18;
  float shock = exp(-abs(r - uPulse * 1.4) * 14.0) * step(0.01, uPulse) * step(uPulse, 0.99);
  col += uCore * (coreGlow + shock * 0.65);

  // Crisp deep-field background stars + rare JWST foreground spikes
  vec2 sg = (uv + uCam * 0.08) * 105.0;
  vec2 sid = floor(sg), sf = fract(sg) - 0.5;
  float h = hash21(sid + uSeed * 0.23);
  if (h > 0.962) {
    float tw = 0.68 + 0.32 * sin(uTime * (2.0 + fract(h * 17.3) * 3.8) + h * 62.0);
    vec2 sp = sf - (vec2(fract(h * 31.7), fract(h * 73.1)) - 0.5) * 0.5;
    float d = length(sp);
    float s = exp(-d * 24.0) * tw * (0.45 + 0.95 * fract(h * 11.3));
    if (h > 0.994) {
      float sp1 = exp(-abs(sp.y) * 52.0) * exp(-abs(sp.x) * 4.5);
      vec2 r60 = mat2(0.5, -0.866, 0.866, 0.5) * sp;
      vec2 r120 = mat2(-0.5, -0.866, 0.866, -0.5) * sp;
      s += (sp1 + exp(-abs(r60.y) * 52.0) * exp(-abs(r60.x) * 4.5) + exp(-abs(r120.y) * 52.0) * exp(-abs(r120.x) * 4.5)) * 0.65 * tw;
    }
    col += mix(vec3(0.76, 0.88, 1.0), vec3(1.0, 0.90, 0.76), fract(h * 5.7)) * s;
  }
  fragColor = vec4(col, 1.0);
}`;

  const VS_PARTICLES = `#version 300 es
precision highp float;
layout(location=0) in vec3 aPosA;
layout(location=1) in vec3 aPosB;
layout(location=2) in vec4 aSeed; // x:rand, y:speed, z:size, w:colorMix
uniform mat4 uVP;
uniform float uTime, uMorph, uDpr, uPulse, uGravity;
uniform vec2 uPtr;
out vec4 vSeed;
out float vDepth, vEnergy;
void main() {
  vec3 p = mix(aPosA, aPosB, uMorph);
  float r = length(p.xz) + 0.06;
  float ang = uTime * (0.09 + aSeed.y * 0.18) / (0.28 + r * 0.78);
  float ca = cos(ang), sa = sin(ang);
  vec3 q = vec3(p.x * ca - p.z * sa, p.y, p.x * sa + p.z * ca);
  q.y += sin(uTime * 0.85 + aSeed.x * 50.0 + r * 3.5) * 0.022;
  q.x += cos(uTime * 0.60 + aSeed.y * 35.0 + q.y * 2.5) * 0.016;

  vec4 clip = uVP * vec4(q, 1.0);
  vec2 ndc = clip.xy / max(0.001, clip.w);
  vec2 dp = uPtr - ndc;
  float pd = length(dp);
  // Live cursor gravity well + orbital swirl around pointer
  vec2 tang = vec2(-dp.y, dp.x);
  float well = uGravity * exp(-pd * 3.8);
  clip.xy += (dp * 0.12 + tang * 0.06) * well * clip.w;

  gl_Position = clip;
  vDepth = clamp(1.0 / max(0.28, clip.w), 0.15, 1.9);
  vSeed = aSeed;
  float shock = exp(-abs(r - uPulse * 2.1) * 7.0) * step(0.01, uPulse) * step(uPulse, 0.99);
  vEnergy = clamp(shock * 1.4 + well * 0.85, 0.0, 2.0);
  gl_PointSize = clamp((0.8 + aSeed.z * 2.4) * vDepth * uDpr * (1.0 + vEnergy * 0.85), 1.0, 7.5);
}`;

  const FS_PARTICLES = `#version 300 es
precision highp float;
in vec4 vSeed;
in float vDepth, vEnergy;
uniform vec3 uColA, uColB, uCore;
uniform float uTime;
out vec4 fragColor;
void main() {
  vec2 d = gl_PointCoord - 0.5;
  float r2 = dot(d, d);
  if (r2 > 0.25) discard;
  float core = exp(-r2 * 32.0);
  float halo = exp(-r2 * 8.5) * 0.40;
  float tw = 0.72 + 0.28 * sin(uTime * (1.6 + vSeed.y * 4.2) + vSeed.x * 62.8);
  vec3 col = mix(uColA, uColB, vSeed.w);
  col = mix(col, uCore, clamp(core * 0.72 + vEnergy * 0.65, 0.0, 1.0));
  float a = (core + halo) * tw * (0.26 + 0.46 * vDepth) * (1.0 + vEnergy * 1.4);
  fragColor = vec4(col * a, a);
}`;

  const FS_BRIGHT = `#version 300 es
precision highp float;
in vec2 vUv;
uniform sampler2D uTex;
out vec4 fragColor;
void main() {
  vec3 c = texture(uTex, vUv).rgb;
  float lum = dot(c, vec3(0.2126, 0.7152, 0.0722));
  fragColor = vec4(c * smoothstep(0.42, 1.25, lum), 1.0);
}`;

  const FS_BLUR = `#version 300 es
precision highp float;
in vec2 vUv;
uniform sampler2D uTex;
uniform vec2 uDir;
out vec4 fragColor;
void main() {
  const float w[5] = float[5](0.227027, 0.1945946, 0.1216216, 0.054054, 0.016216);
  vec3 acc = texture(uTex, vUv).rgb * w[0];
  for (int i = 1; i < 5; ++i) {
    vec2 off = uDir * float(i) * 1.6;
    acc += texture(uTex, vUv + off).rgb * w[i] + texture(uTex, vUv - off).rgb * w[i];
  }
  fragColor = vec4(acc, 1.0);
}`;

  const FS_COMP = `#version 300 es
precision highp float;
in vec2 vUv;
uniform sampler2D uScene, uBloom;
uniform float uChroma;
out vec4 fragColor;
vec3 acesFilm(vec3 x) { return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0); }
void main() {
  vec2 d = vUv - 0.5;
  float r2 = dot(d, d);
  vec2 ca = d * uChroma * r2;
  vec3 sc = vec3(texture(uScene, vUv + ca).r, texture(uScene, vUv).g, texture(uScene, vUv - ca).b);
  vec3 hdr = sc + texture(uBloom, vUv).rgb * 0.82;
  vec3 col = acesFilm(hdr * 1.08) * (1.0 - r2 * 0.36);
  fragColor = vec4(pow(col, vec3(1.0 / 2.2)), 1.0);
}`;

  function mount(container, rawSpec) {
    if (!container) return null;
    injectStyles();
    const spec = validateSpec(rawSpec);
    const dagNodes = (typeof window.DAG_DATA !== 'undefined' && window.DAG_DATA && window.DAG_DATA.nodes) ? window.DAG_DATA.nodes.length : 0;
    const dagEdges = (typeof window.DAG_DATA !== 'undefined' && window.DAG_DATA && window.DAG_DATA.edges) ? window.DAG_DATA.edges.length : 0;

    const h = hashStr(String(spec.title) + '|' + String(spec.signature || '') + '|' + dagNodes + '|' + dagEdges);
    const rng = mulberry32(h);

    let defaultLens = h % 5;
    if (spec.engine === 'manifold_projection') defaultLens = 0;      // Nebula Pillars
    else if (spec.engine === 'extremal_graph') defaultLens = 1;      // Accretion Rings
    else if (spec.engine === 'matrix_optimization') defaultLens = 2; // Spiral Galaxy
    else if (spec.engine === 'complex_field') defaultLens = 4;       // Chromatic Rift

    const pal = PALETTES[(h >>> 2) % PALETTES.length];
    const arms = 3 + (h % 4);
    const twist = 2.6 + rng() * 2.2;

    container.innerHTML = '';
    const shell = document.createElement('div');
    shell.className = 'viz-full';
    shell.style.setProperty('--viz-accent', pal.accent);
    shell.innerHTML =
      '<div class="viz-stage">' +
        '<canvas class="viz-gl"></canvas>' +
        '<canvas class="viz-2d"></canvas>' +
        '<div class="viz-top-left">' +
          '<div class="viz-pill-badge">INTUITION SANDBOX &middot; INTERACTIVE MODEL (NOT KERNEL-VERIFIED)</div>' +
          '<div class="viz-float-title"></div>' +
          '<div class="viz-float-sub"></div>' +
        '</div>' +
        '<div class="viz-top-right">' +
          '<div class="viz-telemetry"></div>' +
          '<button type="button" class="viz-btn viz-fs-btn">Fullscreen</button>' +
        '</div>' +
        '<div class="viz-dock"></div>' +
      '</div>';

    shell.querySelector('.viz-float-title').textContent = spec.title;
    shell.querySelector('.viz-float-sub').textContent = spec.subtitle + (dagNodes ? (' · Live field from ' + dagNodes.toLocaleString() + ' nodes') : '');
    container.appendChild(shell);

    const stage = shell.querySelector('.viz-stage');
    const glCanvas = shell.querySelector('.viz-gl');
    const telem = shell.querySelector('.viz-telemetry');
    const dock = shell.querySelector('.viz-dock');
    const fsBtn = shell.querySelector('.viz-fs-btn');

    const gl = glCanvas.getContext('webgl2', { antialias: false, alpha: false, powerPreference: 'high-performance' });
    if (!gl) { telem.textContent = 'WebGL2 unavailable'; return null; }
    const useFloatFBO = !!gl.getExtension('EXT_color_buffer_float');

    function compile(type, src) {
      const sh = gl.createShader(type); gl.shaderSource(sh, src); gl.compileShader(sh);
      if (!gl.getShaderParameter(sh, gl.COMPILE_STATUS)) { console.error(gl.getShaderInfoLog(sh)); gl.deleteShader(sh); return null; }
      return sh;
    }
    function prog(vs, fs) {
      const v = compile(gl.VERTEX_SHADER, vs), f = compile(gl.FRAGMENT_SHADER, fs);
      if (!v || !f) return null;
      const p = gl.createProgram(); gl.attachShader(p, v); gl.attachShader(p, f); gl.linkProgram(p);
      gl.deleteShader(v); gl.deleteShader(f);
      return gl.getProgramParameter(p, gl.LINK_STATUS) ? p : null;
    }

    const pBg = prog(VS_FULL, FS_COSMOS_BG);
    const pPts = prog(VS_PARTICLES, FS_PARTICLES);
    const pBright = prog(VS_FULL, FS_BRIGHT);
    const pBlur = prog(VS_FULL, FS_BLUR);
    const pComp = prog(VS_FULL, FS_COMP);
    if (!pBg || !pPts || !pBright || !pBlur || !pComp) return null;

    // Synthesize 50,000 GPU particles across 5 cosmic morphologies live from proof hash
    const PCOUNT = 50000;
    const lensPos = [0, 1, 2, 3, 4].map(() => new Float32Array(PCOUNT * 3));
    const seeds = new Float32Array(PCOUNT * 4);
    const prng = mulberry32(h ^ 0xA5A5A5A5);

    const pillarC = [[-0.55, -0.25], [0.05, 0.15], [0.58, -0.10], [-0.15, 0.55]];
    for (let i = 0; i < PCOUNT; ++i) {
      const u1 = prng(), u2 = prng(), u3 = prng(), u4 = prng();
      seeds[i * 4 + 0] = u1; seeds[i * 4 + 1] = u2;
      seeds[i * 4 + 2] = Math.pow(u3, 2.3); seeds[i * 4 + 3] = u4;

      // 0: Nebula Pillars (JWST Pillars of Creation)
      const pc = pillarC[i % pillarC.length];
      const py = -1.15 + u1 * 2.3;
      const taper = 0.36 * (1.0 - (py + 1.15) / 2.8) + 0.06;
      const a0 = u2 * Math.PI * 2, r0 = Math.pow(u3, 0.52) * taper;
      lensPos[0][i * 3 + 0] = pc[0] + (py + 1.15) * 0.22 + Math.sin(py * 3.4 + i % 5) * 0.07 + Math.cos(a0) * r0;
      lensPos[0][i * 3 + 1] = py;
      lensPos[0][i * 3 + 2] = pc[1] + Math.sin(a0) * r0;

      // 1: Saturnian Accretion Rings
      const lane = Math.floor(u1 * 26) / 26;
      const gap = (lane > 0.54 && lane < 0.60) ? 0.09 : 0.0;
      const r1 = 0.22 + (lane + gap) * 1.58 + (u2 - 0.5) * 0.018;
      const a1 = u3 * Math.PI * 2;
      const x1 = Math.cos(a1) * r1, z1 = Math.sin(a1) * r1;
      lensPos[1][i * 3 + 0] = x1;
      lensPos[1][i * 3 + 1] = (u4 - 0.5) * 0.014 + z1 * 0.18;
      lensPos[1][i * 3 + 2] = z1 * 0.98;

      // 2: Golden Spiral Galaxy
      const rNorm = Math.pow(u1, 0.70);
      const a2 = ((i % arms) / arms) * Math.PI * 2 + rNorm * twist + (u2 - 0.5) * (0.38 + 0.55 * rNorm);
      const r2 = 0.03 + rNorm * 1.72;
      lensPos[2][i * 3 + 0] = Math.cos(a2) * r2;
      lensPos[2][i * 3 + 1] = (u3 - 0.5) * (0.34 * Math.exp(-rNorm * 2.4) + 0.045);
      lensPos[2][i * 3 + 2] = Math.sin(a2) * r2;

      // 3: Relativistic Warp Tunnel
      const z3 = -1.5 + u1 * 3.2;
      const r3 = 0.07 + Math.pow(u1, 1.25) * 1.65 + (u2 - 0.5) * 0.10;
      const a3 = u3 * Math.PI * 2 + u1 * 5.2;
      lensPos[3][i * 3 + 0] = Math.cos(a3) * r3;
      lensPos[3][i * 3 + 1] = Math.sin(a3) * r3;
      lensPos[3][i * 3 + 2] = z3;

      // 4: Chromatic Rift Fracture
      const rays = 7 + (h % 4);
      const ri = i % rays;
      const phi = (ri / rays) * Math.PI * 2 + (u2 - 0.5) * (0.07 + 0.18 * u1);
      const elev = ((ri % 3) - 1) * 0.42 + (u3 - 0.5) * (0.08 + 0.24 * u1);
      const r4 = 0.05 + Math.pow(u1, 0.82) * 1.78;
      lensPos[4][i * 3 + 0] = Math.cos(phi) * Math.cos(elev) * r4;
      lensPos[4][i * 3 + 1] = Math.sin(elev) * r4;
      lensPos[4][i * 3 + 2] = Math.sin(phi) * Math.cos(elev) * r4;
    }

    const vaoQuad = gl.createVertexArray();
    const vaoPts = gl.createVertexArray();
    gl.bindVertexArray(vaoPts);
    const vboA = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, vboA);
    gl.bufferData(gl.ARRAY_BUFFER, lensPos[defaultLens], gl.DYNAMIC_DRAW);
    gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 3, gl.FLOAT, false, 0, 0);

    const vboB = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, vboB);
    gl.bufferData(gl.ARRAY_BUFFER, lensPos[defaultLens], gl.DYNAMIC_DRAW);
    gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 3, gl.FLOAT, false, 0, 0);

    const vboS = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, vboS);
    gl.bufferData(gl.ARRAY_BUFFER, seeds, gl.STATIC_DRAW);
    gl.enableVertexAttribArray(2); gl.vertexAttribPointer(2, 4, gl.FLOAT, false, 0, 0);
    gl.bindVertexArray(null);

    let fboScene, texScene, fboA, texA, fboB, texB, fbW = 0, fbH = 0, bw = 0, bh = 0;
    function mkFBO(w, h) {
      const fbo = gl.createFramebuffer(), tex = gl.createTexture();
      gl.bindTexture(gl.TEXTURE_2D, tex);
      gl.texImage2D(gl.TEXTURE_2D, 0, useFloatFBO ? gl.RGBA16F : gl.RGBA8, w, h, 0, gl.RGBA, useFloatFBO ? gl.HALF_FLOAT : gl.UNSIGNED_BYTE, null);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
      gl.bindFramebuffer(gl.FRAMEBUFFER, fbo);
      gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, tex, 0);
      gl.bindFramebuffer(gl.FRAMEBUFFER, null);
      return { fbo, tex };
    }

    function resize() {
      const rect = stage.getBoundingClientRect();
      const dpr = Math.min(window.devicePixelRatio || 1, 2);
      const w = Math.max(2, Math.floor(rect.width * dpr));
      const h = Math.max(2, Math.floor(rect.height * dpr));
      if (glCanvas.width !== w || glCanvas.height !== h) {
        glCanvas.width = w; glCanvas.height = h;
      }
      if (w !== fbW || h !== fbH) {
        fbW = w; fbH = h; bw = Math.max(2, Math.floor(w / 2)); bh = Math.max(2, Math.floor(h / 2));
        [fboScene, fboA, fboB].forEach(f => f && gl.deleteFramebuffer(f));
        [texScene, texA, texB].forEach(t => t && gl.deleteTexture(t));
        const s = mkFBO(fbW, fbH); fboScene = s.fbo; texScene = s.tex;
        const a = mkFBO(bw, bh); fboA = a.fbo; texA = a.tex;
        const b = mkFBO(bw, bh); fboB = b.fbo; texB = b.tex;
      }
    }

    let activeLens = defaultLens, prevLens = defaultLens, morph = 1.0;
    let pulse = 0.0, pulsing = false, gravityWell = true;
    const cam = { yaw: 0.35, pitch: 0.28, dist: 2.95, tyaw: 0.35, tpitch: 0.28, tdist: 2.95, vyaw: 0, vpitch: 0 };
    let dragging = false, lx = 0, ly = 0, ptrX = 0, ptrY = 0, ptrOn = false;

    function setLens(id) {
      if (id === activeLens) return;
      prevLens = activeLens; activeLens = id; morph = 0.0;
      gl.bindBuffer(gl.ARRAY_BUFFER, vboA); gl.bufferSubData(gl.ARRAY_BUFFER, 0, lensPos[prevLens]);
      gl.bindBuffer(gl.ARRAY_BUFFER, vboB); gl.bufferSubData(gl.ARRAY_BUFFER, 0, lensPos[activeLens]);
      syncDock();
    }
    function syncDock() {
      dock.querySelectorAll('button[data-lens]').forEach(b => b.classList.toggle('active', Number(b.getAttribute('data-lens')) === activeLens));
      const bg = dock.querySelector('button[data-act="grav"]');
      if (bg) bg.classList.toggle('active', gravityWell);
    }
    function toggleFs() {
      if (document.fullscreenElement) document.exitFullscreen();
      else if (shell.requestFullscreen) shell.requestFullscreen();
      else shell.classList.toggle('fs');
      setTimeout(resize, 70);
    }

    fsBtn.onclick = toggleFs;
    LENSES.forEach(l => {
      const b = document.createElement('button');
      b.type = 'button'; b.textContent = l.label.split(' ')[0]; b.setAttribute('data-lens', String(l.id));
      b.onclick = () => setLens(l.id);
      dock.appendChild(b);
    });
    const sep = document.createElement('div'); sep.className = 'viz-dock-sep'; dock.appendChild(sep);
    const bPulse = document.createElement('button'); bPulse.type = 'button'; bPulse.textContent = 'Pulse';
    bPulse.onclick = () => { pulsing = true; pulse = 0.0; };
    dock.appendChild(bPulse);
    const bGrav = document.createElement('button'); bGrav.type = 'button'; bGrav.textContent = 'Gravity'; bGrav.setAttribute('data-act', 'grav');
    bGrav.onclick = () => { gravityWell = !gravityWell; syncDock(); };
    dock.appendChild(bGrav);
    const bReset = document.createElement('button'); bReset.type = 'button'; bReset.textContent = 'Reset';
    bReset.onclick = () => { cam.tyaw = 0.35; cam.tpitch = 0.28; cam.tdist = 2.95; cam.vyaw = 0; cam.vpitch = 0; };
    dock.appendChild(bReset);
    syncDock();

    glCanvas.style.cursor = 'grab';
    glCanvas.addEventListener('pointerdown', (e) => {
      dragging = true; lx = e.clientX; ly = e.clientY; cam.vyaw = 0; cam.vpitch = 0;
      glCanvas.style.cursor = 'grabbing'; glCanvas.setPointerCapture(e.pointerId);
    });
    glCanvas.addEventListener('pointermove', (e) => {
      const r = glCanvas.getBoundingClientRect();
      ptrX = ((e.clientX - r.left) / Math.max(1, r.width)) * 2.0 - 1.0;
      ptrY = -(((e.clientY - r.top) / Math.max(1, r.height)) * 2.0 - 1.0);
      ptrOn = true;
      if (dragging) {
        const dx = e.clientX - lx, dy = e.clientY - ly; lx = e.clientX; ly = e.clientY;
        cam.tyaw -= dx * 0.0065; cam.tpitch = Math.max(-1.4, Math.min(1.4, cam.tpitch + dy * 0.0065));
        cam.vyaw = -dx * 0.14; cam.vpitch = dy * 0.14;
      }
    });
    glCanvas.addEventListener('pointerup', () => { dragging = false; glCanvas.style.cursor = 'grab'; });
    glCanvas.addEventListener('pointerleave', () => { ptrOn = false; });
    glCanvas.addEventListener('wheel', (e) => {
      e.preventDefault();
      cam.tdist = Math.max(0.7, Math.min(7.5, cam.tdist * Math.exp(e.deltaY * 0.0011)));
    }, { passive: false });
    document.addEventListener('fullscreenchange', () => setTimeout(resize, 60));

    let lastTs = 0, fpsSmooth = 120;
    const projM = new Float32Array(16), viewM = new Float32Array(16), vpM = new Float32Array(16);

    function frame(ts) {
      if (!document.body.contains(shell)) return;
      requestAnimationFrame(frame);
      const dt = lastTs ? Math.min(0.05, (ts - lastTs) / 1000) : 0.008;
      lastTs = ts;
      if (dt > 0.001) fpsSmooth = fpsSmooth * 0.92 + (1 / dt) * 0.08;
      resize();
      if (!fboScene) return;

      const damp = 1.0 - Math.exp(-dt * 10.5);
      if (!dragging) {
        cam.tyaw += (0.06 + cam.vyaw) * dt;
        cam.tpitch = Math.max(-1.4, Math.min(1.4, cam.tpitch + cam.vpitch * dt));
        const fr = Math.exp(-dt * 4.5); cam.vyaw *= fr; cam.vpitch *= fr;
      }
      cam.yaw += (cam.tyaw - cam.yaw) * damp;
      cam.pitch += (cam.tpitch - cam.pitch) * damp;
      cam.dist += (cam.tdist - cam.dist) * damp;
      if (morph < 1.0) morph = Math.min(1.0, morph + dt * 1.8);
      const sm = morph * morph * (3.0 - 2.0 * morph);
      if (pulsing) { pulse += dt * 0.45; if (pulse >= 1.05) { pulse = 0.0; pulsing = false; } }

      mat4Perspective(projM, 0.80, fbW / Math.max(1, fbH), 0.05, 40.0);
      const ex = Math.sin(cam.yaw) * Math.cos(cam.pitch) * cam.dist;
      const ey = Math.sin(cam.pitch) * cam.dist;
      const ez = Math.cos(cam.yaw) * Math.cos(cam.pitch) * cam.dist;
      mat4LookAt(viewM, [ex, ey, ez], [0, 0, 0], [0, 1, 0]);
      mat4Mul(vpM, projM, viewM);

      const tSec = ts * 0.001, dpr = Math.min(window.devicePixelRatio || 1, 2);
      const grav = (gravityWell && ptrOn) ? 1.0 : 0.0;

      gl.bindFramebuffer(gl.FRAMEBUFFER, fboScene);
      gl.viewport(0, 0, fbW, fbH);
      gl.disable(gl.DEPTH_TEST); gl.disable(gl.BLEND);

      gl.useProgram(pBg); gl.bindVertexArray(vaoQuad);
      gl.uniform2f(gl.getUniformLocation(pBg, 'uRes'), fbW, fbH);
      gl.uniform2f(gl.getUniformLocation(pBg, 'uCam'), cam.yaw, cam.pitch);
      gl.uniform2f(gl.getUniformLocation(pBg, 'uPtr'), ptrX, ptrY);
      gl.uniform1f(gl.getUniformLocation(pBg, 'uTime'), tSec);
      gl.uniform1f(gl.getUniformLocation(pBg, 'uSeed'), h % 9973);
      gl.uniform1f(gl.getUniformLocation(pBg, 'uLens'), activeLens);
      gl.uniform1f(gl.getUniformLocation(pBg, 'uPulse'), pulsing ? pulse : 0.0);
      gl.uniform1f(gl.getUniformLocation(pBg, 'uGravity'), grav);
      gl.uniform3fv(gl.getUniformLocation(pBg, 'uColA'), pal.a);
      gl.uniform3fv(gl.getUniformLocation(pBg, 'uColB'), pal.b);
      gl.uniform3fv(gl.getUniformLocation(pBg, 'uCore'), pal.core);
      gl.drawArrays(gl.TRIANGLES, 0, 3);

      gl.enable(gl.BLEND); gl.blendFunc(gl.ONE, gl.ONE);
      gl.useProgram(pPts); gl.bindVertexArray(vaoPts);
      gl.uniformMatrix4fv(gl.getUniformLocation(pPts, 'uVP'), false, vpM);
      gl.uniform1f(gl.getUniformLocation(pPts, 'uTime'), tSec);
      gl.uniform1f(gl.getUniformLocation(pPts, 'uMorph'), sm);
      gl.uniform1f(gl.getUniformLocation(pPts, 'uDpr'), dpr);
      gl.uniform1f(gl.getUniformLocation(pPts, 'uPulse'), pulsing ? pulse : 0.0);
      gl.uniform1f(gl.getUniformLocation(pPts, 'uGravity'), grav);
      gl.uniform2f(gl.getUniformLocation(pPts, 'uPtr'), ptrX, ptrY);
      gl.uniform3fv(gl.getUniformLocation(pPts, 'uColA'), pal.a);
      gl.uniform3fv(gl.getUniformLocation(pPts, 'uColB'), pal.b);
      gl.uniform3fv(gl.getUniformLocation(pPts, 'uCore'), pal.core);
      gl.drawArrays(gl.POINTS, 0, PCOUNT);

      gl.disable(gl.BLEND); gl.bindVertexArray(vaoQuad); gl.viewport(0, 0, bw, bh);
      gl.bindFramebuffer(gl.FRAMEBUFFER, fboA);
      gl.useProgram(pBright); gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, texScene);
      gl.uniform1i(gl.getUniformLocation(pBright, 'uTex'), 0);
      gl.drawArrays(gl.TRIANGLES, 0, 3);

      gl.useProgram(pBlur);
      const uDir = gl.getUniformLocation(pBlur, 'uDir');
      gl.uniform1i(gl.getUniformLocation(pBlur, 'uTex'), 0);
      for (let pass = 0; pass < 2; ++pass) {
        gl.bindFramebuffer(gl.FRAMEBUFFER, fboB); gl.bindTexture(gl.TEXTURE_2D, texA);
        gl.uniform2f(uDir, (1.0 + pass * 0.8) / bw, 0.0); gl.drawArrays(gl.TRIANGLES, 0, 3);
        gl.bindFramebuffer(gl.FRAMEBUFFER, fboA); gl.bindTexture(gl.TEXTURE_2D, texB);
        gl.uniform2f(uDir, 0.0, (1.0 + pass * 0.8) / bh); gl.drawArrays(gl.TRIANGLES, 0, 3);
      }

      gl.bindFramebuffer(gl.FRAMEBUFFER, null); gl.viewport(0, 0, fbW, fbH);
      gl.useProgram(pComp);
      gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, texScene); gl.uniform1i(gl.getUniformLocation(pComp, 'uScene'), 0);
      gl.activeTexture(gl.TEXTURE1); gl.bindTexture(gl.TEXTURE_2D, texA); gl.uniform1i(gl.getUniformLocation(pComp, 'uBloom'), 1);
      gl.uniform1f(gl.getUniformLocation(pComp, 'uChroma'), activeLens === 4 ? 0.016 : 0.007);
      gl.drawArrays(gl.TRIANGLES, 0, 3);

      telem.textContent = LENSES[activeLens].label.toUpperCase() + ' · 50K PARTICLES · ' + Math.round(fpsSmooth) + ' FPS';
    }

    resize();
    requestAnimationFrame(frame);
    return { setLens, toggleFs };
  }

  window.TarskiViz = { mount, classifyLean, validateSpec };
})();
