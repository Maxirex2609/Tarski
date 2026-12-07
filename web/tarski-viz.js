/* TARSKI Intuition Layer — 120 FPS 3D Volumetric Raymarched Cosmic Reality Engine (WebGL2 HDR Bloom) */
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
    { id: 0, key: 'singularity', label: 'Singularity' },
    { id: 1, key: 'nebula', label: 'Nebula' },
    { id: 2, key: 'warp', label: 'Warp' },
    { id: 3, key: 'galaxy', label: 'Galaxy' },
    { id: 4, key: 'rift', label: 'Rift' }
  ];

  const PALETTES = [
    { name: 'JWST Pillars', accent: '#f59e0b', a: [1.00, 0.56, 0.16], b: [0.16, 0.52, 1.00], core: [1.00, 0.96, 0.86] },
    { name: 'Saturnian Rings', accent: '#60a5fa', a: [0.36, 0.70, 1.00], b: [0.98, 0.30, 0.18], core: [0.96, 0.98, 1.00] },
    { name: 'Golden Spiral', accent: '#fbbf24', a: [1.00, 0.74, 0.24], b: [0.85, 0.38, 0.10], core: [1.00, 0.98, 0.90] },
    { name: 'Chromatic Rift', accent: '#c084fc', a: [0.76, 0.24, 1.00], b: [0.14, 0.88, 1.00], core: [0.98, 0.95, 1.00] },
    { name: 'Carina Deep', accent: '#fb7185', a: [0.98, 0.30, 0.50], b: [0.12, 0.78, 0.88], core: [1.00, 0.95, 0.97] }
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
    const s = Object.assign({ title: 'Live Proof Reality', subtitle: '3D volumetric cosmic field synthesized from live proof topology', engine: 'term_state_explorer' }, spec || {});
    if (!ALLOWED_ENGINES.has(s.engine)) s.engine = classifyLean(s.title, s.signature);
    return s;
  }

  function injectStyles() {
    if (document.getElementById('tarski-viz-cosmic-css')) return;
    const st = document.createElement('style');
    st.id = 'tarski-viz-cosmic-css';
    st.textContent =
      '.viz-full{position:relative;width:100%;background:#010206;border:1px solid rgba(255,255,255,0.09);border-radius:6px;overflow:hidden;box-shadow:0 24px 64px rgba(0,0,0,0.6);}\n' +
      '.viz-full.fs,.viz-full:fullscreen{position:fixed!important;inset:0!important;z-index:99999!important;width:100vw!important;height:100vh!important;border:0!important;border-radius:0!important;}\n' +
      '.viz-stage{position:relative;width:100%;height:720px;background:#010206;overflow:hidden;}\n' +
      '.viz-full.fs .viz-stage,.viz-full:fullscreen .viz-stage{height:100vh!important;}\n' +
      '.viz-gl,.viz-2d{position:absolute;inset:0;width:100%;height:100%;display:block;}\n' +
      '.viz-2d{pointer-events:none;}\n' +
      '.viz-top-left{position:absolute;top:16px;left:16px;z-index:12;pointer-events:none;max-width:520px;padding:10px 14px;background:rgba(4,7,14,0.56);backdrop-filter:blur(22px) saturate(140%);-webkit-backdrop-filter:blur(22px) saturate(140%);border:1px solid rgba(255,255,255,0.09);border-radius:6px;}\n' +
      '.viz-pill-badge{display:inline-block;font-family:ui-monospace,SFMono-Regular,Menlo,monospace;font-size:9px;font-weight:600;letter-spacing:0.14em;text-transform:uppercase;color:#fbbf24;border:1px solid rgba(251,191,36,0.34);background:rgba(251,191,36,0.07);padding:3px 7px;border-radius:3px;margin-bottom:7px;}\n' +
      '.viz-float-title{font-family:-apple-system,BlinkMacSystemFont,"Inter",sans-serif;font-size:15px;font-weight:600;color:#f8fafc;letter-spacing:-0.01em;line-height:1.25;}\n' +
      '.viz-float-sub{margin-top:3px;font-family:ui-monospace,SFMono-Regular,Menlo,monospace;font-size:10.5px;color:rgba(148,163,184,0.88);line-height:1.4;}\n' +
      '.viz-top-right{position:absolute;top:16px;right:16px;z-index:12;display:flex;align-items:center;gap:6px;}\n' +
      '.viz-telemetry{padding:8px 11px;background:rgba(4,7,14,0.56);backdrop-filter:blur(20px);-webkit-backdrop-filter:blur(20px);border:1px solid rgba(255,255,255,0.09);border-radius:5px;font-family:ui-monospace,SFMono-Regular,Menlo,monospace;font-size:10px;font-variant-numeric:tabular-nums;letter-spacing:0.08em;color:rgba(226,232,240,0.86);pointer-events:none;}\n' +
      '.viz-btn{appearance:none;border:1px solid rgba(255,255,255,0.10);background:rgba(4,7,14,0.58);backdrop-filter:blur(20px);-webkit-backdrop-filter:blur(20px);color:rgba(226,232,240,0.84);font:500 10px/1 ui-monospace,SFMono-Regular,Menlo,monospace;letter-spacing:0.12em;text-transform:uppercase;padding:8px 11px;border-radius:5px;cursor:pointer;transition:border-color 150ms,background 150ms,color 150ms;}\n' +
      '.viz-btn:hover{border-color:rgba(255,255,255,0.30);background:rgba(255,255,255,0.08);color:#fff;}\n' +
      '.viz-dock{position:absolute;left:50%;bottom:16px;transform:translateX(-50%);z-index:12;display:flex;align-items:center;gap:2px;padding:4px 6px;background:rgba(4,7,14,0.62);backdrop-filter:blur(24px) saturate(150%);-webkit-backdrop-filter:blur(24px) saturate(150%);border:1px solid rgba(255,255,255,0.10);border-radius:7px;box-shadow:0 16px 48px rgba(0,0,0,0.68);max-width:calc(100% - 24px);overflow-x:auto;}\n' +
      '.viz-dock button{position:relative;appearance:none;border:1px solid transparent;background:transparent;color:rgba(203,213,225,0.72);font:500 10px/1 ui-monospace,SFMono-Regular,Menlo,monospace;letter-spacing:0.11em;text-transform:uppercase;padding:7px 10px;border-radius:4px;cursor:pointer;white-space:nowrap;transition:color 150ms,background 150ms,border-color 150ms;}\n' +
      '.viz-dock button:hover{color:#fff;background:rgba(255,255,255,0.06);}\n' +
      '.viz-dock button.active{color:#fff;background:rgba(255,255,255,0.09);border-color:rgba(255,255,255,0.22);}\n' +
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

  // True 3D Volumetric Raymarched Cosmic Engine (5 distinct 3D raymarched phenomena)
  const FS_RAYMARCH = `#version 300 es
precision highp float;
in vec2 vUv;
out vec4 fragColor;
uniform vec2 uRes, uPtr;
uniform vec3 uCamPos, uCamFwd, uCamRight, uCamUp;
uniform vec3 uColA, uColB, uCore;
uniform float uTime, uSeed, uPulse, uGravity, uEntropy;
uniform int uLens;

float hash12(vec2 p) {
  vec3 p3 = fract(vec3(p.xyx) * 0.1031);
  p3 += dot(p3, p3.yzx + 33.33);
  return fract((p3.x + p3.y) * p3.z);
}
float hash13(vec3 p3) {
  p3 = fract(p3 * 0.1031);
  p3 += dot(p3, p3.zyx + 31.32);
  return fract((p3.x + p3.y) * p3.z);
}
// Ultra-fast organic 3D Gyroid FBM (zero texture lookups, silky 120 FPS volumetric filaments)
float gyroid(vec3 p) {
  return dot(sin(p), cos(p.yzx));
}
float fbm3(vec3 p) {
  float v = 0.0, a = 0.52;
  for (int i = 0; i < 4; ++i) {
    v += a * gyroid(p);
    p = p * 2.03 + vec3(1.7, 2.3, 1.1);
    a *= 0.48;
  }
  return v;
}
mat2 rot2(float a) { float c = cos(a), s = sin(a); return mat2(c, -s, s, c); }

vec3 starfield(vec3 rd) {
  vec3 col = vec3(0.0);
  // 2 parallax-free spherical star layers + JWST 6-point spikes on brightest stars
  for (int layer = 0; layer < 2; ++layer) {
    float scale = (layer == 0) ? 90.0 : 170.0;
    vec3 p = rd * scale;
    vec3 id = floor(p);
    vec3 f = fract(p) - 0.5;
    float h = hash13(id + uSeed * 0.13 + float(layer) * 19.0);
    if (h > 0.968) {
      vec3 off = (vec3(fract(h * 17.1), fract(h * 31.7), fract(h * 59.3)) - 0.5) * 0.55;
      vec3 d = f - off;
      float dist = length(d);
      float tw = 0.72 + 0.28 * sin(uTime * (1.8 + fract(h * 13.7) * 3.5) + h * 62.8);
      float s = exp(-dist * 22.0) * tw * (0.45 + 1.1 * fract(h * 7.3));
      if (layer == 0 && h > 0.9945) {
        // 6-point JWST diffraction spikes in tangent plane
        vec2 sp = d.xy;
        float sp1 = exp(-abs(sp.y) * 48.0) * exp(-abs(sp.x) * 4.0);
        vec2 r60 = mat2(0.5, -0.866, 0.866, 0.5) * sp;
        vec2 r120 = mat2(-0.5, -0.866, 0.866, -0.5) * sp;
        s += (sp1 + exp(-abs(r60.y) * 48.0) * exp(-abs(r60.x) * 4.0) + exp(-abs(r120.y) * 48.0) * exp(-abs(r120.x) * 4.0)) * 0.85 * tw;
      }
      vec3 sc = mix(vec3(0.72, 0.86, 1.0), vec3(1.0, 0.88, 0.70), fract(h * 23.1));
      col += sc * s;
    }
  }
  return col;
}

// 0: INTERSTELLAR GRAVITATIONAL-LENSED SINGULARITY & MULTI-BAND ACCRETION DISK
vec3 renderSingularity(vec3 ro, vec3 rd, float j) {
  vec3 pos = ro;
  vec3 dir = rd;
  vec3 acc = vec3(0.0);
  float rs = 0.44;
  float absorbed = 0.0;
  float dt = 0.075;

  for (int i = 0; i < 64; ++i) {
    float r = length(pos);
    if (r < rs) { absorbed = 1.0; break; }
    if (r > 10.0) break;

    // Relativistic light bending around the Schwarzschild photon sphere
    vec3 grav = -pos * (0.42 / (r * r * r + 0.03));
    dir = normalize(dir + grav * dt);

    // Thin volumetric tilted accretion disk crossing y ~ 0
    float diskH = abs(pos.y);
    if (diskH < 0.16 && r > rs * 1.32 && r < 2.85) {
      float ang = atan(pos.z, pos.x);
      float spin = ang + uTime * (0.85 / pow(r, 0.7)) + uSeed * 0.1;
      // Razor-sharp concentric Saturnian/Interstellar striations + turbulence
      float bands = 0.55 + 0.45 * sin(r * (22.0 + uEntropy * 14.0) + fbm3(vec3(cos(spin) * 2.0, pos.y * 6.0, sin(spin) * 2.0)) * 1.4);
      float turb = 0.5 + 0.5 * fbm3(vec3(pos.x * 2.4, pos.y * 8.0, pos.z * 2.4) + vec3(0.0, 0.0, uTime * 0.4));
      float radialFade = smoothstep(rs * 1.32, rs * 1.75, r) * smoothstep(2.85, 1.1, r);
      float vertFade = exp(-diskH * diskH * 190.0);
      float dens = radialFade * vertFade * bands * (0.55 + 0.65 * turb);

      // Relativistic Doppler beaming (approaching side hotter/brighter)
      vec3 vel = normalize(vec3(-pos.z, 0.0, pos.x));
      float doppler = clamp(1.0 + dot(vel, -rd) * 0.58, 0.45, 1.85);
      vec3 diskCol = mix(uColB, uColA, smoothstep(2.4, 0.8, r));
      diskCol = mix(diskCol, uCore, smoothstep(1.15, 0.58, r) * 0.85);
      acc += diskCol * dens * doppler * 0.24;
    }

    // Photon ring glow right outside event horizon
    float photon = exp(-abs(r - rs * 1.42) * 16.0) * 0.022;
    acc += uCore * photon;

    pos += dir * (dt * (0.75 + 0.22 * r) * (0.92 + 0.16 * j));
  }
  vec3 bg = starfield(dir) * (1.0 - absorbed);
  return bg + acc;
}

// 1: JWST VOLUMETRIC NEBULA PILLARS (3D Raymarched Backlit Dust Columns)
vec3 renderNebula(vec3 ro, vec3 rd, float j) {
  vec3 acc = vec3(0.0);
  float trans = 1.0;
  float t = 0.35 + j * 0.08;

  for (int i = 0; i < 44; ++i) {
    vec3 p = ro + rd * t;
    // Sculpt 3 rising tilted cosmic dust pillars (Pillars of Creation silhouette)
    vec3 q = p;
    q.x -= q.y * 0.28;
    float p1 = length(q.xz - vec2(-0.55, -0.15)) - (0.48 - q.y * 0.12);
    float p2 = length(q.xz - vec2(0.10, 0.18)) - (0.52 - q.y * 0.14);
    float p3 = length(q.xz - vec2(0.68, -0.22)) - (0.44 - q.y * 0.11);
    float pillarField = min(p1, min(p2, p3));

    float n = fbm3(p * 1.75 + vec3(0.0, -uTime * 0.08, uSeed * 0.07));
    float d = smoothstep(0.45, -0.45, pillarField + n * 0.46) * smoothstep(1.8, -0.6, p.y) * smoothstep(-1.9, -0.8, p.y);

    if (d > 0.004) {
      // Rim-light approximation: sample slightly toward backlit sapphire star core behind pillars
      float rim = clamp(1.0 - d * 1.35, 0.0, 1.0);
      float backlit = exp(-length(p - vec3(0.1, 0.6, -1.2)) * 0.85);
      vec3 dustCol = mix(uColA * 0.45, uColA * 1.55, rim);
      dustCol += uColB * backlit * (0.8 + rim * 1.4);
      dustCol += uCore * pow(rim, 3.0) * backlit * 0.9;

      float alpha = d * 0.11;
      acc += dustCol * alpha * trans;
      trans *= (1.0 - alpha * 0.72);
      if (trans < 0.04) break;
    }
    t += 0.11;
  }
  // Luminous sapphire ionized starlight behind the pillars
  float backGlow = exp(-length(rd.xy - vec2(0.05, 0.12)) * 2.2);
  vec3 bg = starfield(rd) + uColB * backGlow * 0.38;
  return acc + bg * trans;
}

// 2: RELATIVISTIC 3D WORMHOLE / HYPERSPACE LIGHT TUNNEL
vec3 renderWarp(vec3 ro, vec3 rd, float j) {
  vec3 acc = vec3(0.0);
  float t = 0.15 + j * 0.06;
  for (int i = 0; i < 42; ++i) {
    vec3 p = ro + rd * t;
    // Curved tunnel centerline
    float z = p.z - uTime * 2.4;
    vec2 center = vec2(sin(z * 0.35 + uSeed * 0.1) * 0.55, cos(z * 0.28) * 0.45);
    vec2 rel = p.xy - center;
    float r = length(rel);
    float ang = atan(rel.y, rel.x);

    float wall = exp(-abs(r - (1.05 + 0.18 * sin(z * 0.7))) * 5.2);
    float streaks = pow(0.5 + 0.5 * gyroid(vec3(ang * 4.5, z * 0.55, r * 3.0)), 3.2);
    float rings = pow(0.5 + 0.5 * sin(z * 3.2 + ang * 2.0), 4.0);
    vec3 c = mix(uColB, uColA, 0.5 + 0.5 * sin(ang * 2.0 + z * 0.4));
    c = mix(c, uCore, rings * 0.65);
    acc += c * wall * (0.28 + streaks * 1.35) * 0.11 * exp(-t * 0.18);
    t += 0.15;
  }
  return starfield(rd) * 0.65 + acc;
}

// 3: 3D VOLUMETRIC GOLDEN SPIRAL GALAXY WITH DARK DUST LANES
vec3 renderGalaxy(vec3 ro, vec3 rd, float j) {
  vec3 acc = vec3(0.0);
  float trans = 1.0;
  float t = 0.25 + j * 0.07;
  float arms = 2.0 + floor(mod(uSeed, 3.0));

  for (int i = 0; i < 46; ++i) {
    vec3 p = ro + rd * t;
    float r = length(p.xz);
    float disk = exp(-abs(p.y) * (5.5 + r * 3.2)) * exp(-r * 0.68);
    if (disk > 0.008 && r < 4.0) {
      float ang = atan(p.z, p.x);
      float spiral = sin(ang * arms - log(r + 0.12) * 5.2 - uTime * 0.35);
      float armMask = smoothstep(-0.35, 0.85, spiral);
      float n = 0.5 + 0.5 * fbm3(p * 2.2 + vec3(uTime * 0.06, 0.0, uSeed * 0.1));
      float core = exp(-dot(p, p) * 2.4);
      float dens = disk * (0.22 + 0.88 * armMask * n) + core * 0.85;

      vec3 col = mix(uColB, uColA, smoothstep(2.2, 0.35, r));
      col = mix(col, uCore, clamp(core * 1.4 + armMask * n * 0.4, 0.0, 1.0));
      float a = dens * 0.10;
      acc += col * a * trans;
      trans *= (1.0 - a * 0.32);
      if (trans < 0.05) break;
    }
    t += 0.12;
  }
  return acc + starfield(rd) * trans;
}

// 4: 3D DIMENSIONAL CHROMATIC SHATTER / RIFT
vec3 renderRift(vec3 ro, vec3 rd, float j) {
  vec3 acc = vec3(0.0);
  float t = 0.20 + j * 0.05;
  for (int i = 0; i < 40; ++i) {
    vec3 p = ro + rd * t;
    float r = length(p);
    vec3 q = p;
    q.xy *= rot2(uTime * 0.18 + r * 0.35);
    q.yz *= rot2(uTime * 0.12 - r * 0.25);
    // Sharp crystalline fracture ridges
    float g1 = abs(gyroid(q * 2.6 + uSeed * 0.05));
    float g2 = abs(gyroid(q * 4.8 - vec3(uTime * 0.3)));
    float crack = exp(-g1 * 18.0) + exp(-g2 * 22.0) * 0.7;
    float falloff = exp(-r * 0.85);
    vec3 c = mix(uColA, uColB, 0.5 + 0.5 * sin(r * 3.0 + g1 * 6.0));
    c = mix(c, uCore, exp(-r * 2.2));
    acc += c * crack * falloff * 0.16;
    t += 0.13;
  }
  float core = exp(-length(cross(ro, rd)) * 6.5) * 1.1;
  return starfield(rd) * 0.75 + acc + uCore * core;
}

void main() {
  vec2 uv = (gl_FragCoord.xy - 0.5 * uRes) / min(uRes.x, uRes.y);
  // Subtle gravitational lens deflection toward pointer
  vec2 ptrUv = uPtr * vec2(uRes.x / min(uRes.x, uRes.y), uRes.y / min(uRes.x, uRes.y)) * 0.5;
  vec2 dp = uv - ptrUv;
  uv -= dp * (uGravity * 0.065 * exp(-length(dp) * 3.6));

  vec3 rd = normalize(uCamFwd + uv.x * uCamRight * 0.95 + uv.y * uCamUp * 0.95);
  float j = hash12(gl_FragCoord.xy + fract(uTime) * 100.0);

  vec3 col = vec3(0.0);
  if (uLens == 0) col = renderSingularity(uCamPos, rd, j);
  else if (uLens == 1) col = renderNebula(uCamPos, rd, j);
  else if (uLens == 2) col = renderWarp(uCamPos, rd, j);
  else if (uLens == 3) col = renderGalaxy(uCamPos, rd, j);
  else col = renderRift(uCamPos, rd, j);

  // Shockwave pulse ring
  float shock = exp(-abs(length(uv) - uPulse * 1.35) * 16.0) * step(0.01, uPulse) * step(uPulse, 0.99);
  col += uCore * shock * 0.85;
  fragColor = vec4(col, 1.0);
}`;

  const VS_DUST = `#version 300 es
precision highp float;
layout(location=0) in vec3 aPos;
layout(location=1) in vec4 aSeed;
uniform mat4 uVP;
uniform float uTime, uDpr, uPulse, uGravity;
uniform vec2 uPtr;
out vec4 vSeed;
out float vDepth, vEnergy;
void main() {
  vec3 p = aPos;
  float r = length(p.xz) + 0.08;
  float ang = uTime * (0.10 + aSeed.y * 0.22) / (0.35 + r * 0.85);
  float ca = cos(ang), sa = sin(ang);
  vec3 q = vec3(p.x * ca - p.z * sa, p.y + sin(uTime * 0.8 + aSeed.x * 40.0) * 0.02, p.x * sa + p.z * ca);
  vec4 clip = uVP * vec4(q, 1.0);
  vec2 ndc = clip.xy / max(0.001, clip.w);
  vec2 dp = uPtr - ndc;
  float well = uGravity * exp(-length(dp) * 3.8);
  clip.xy += (dp * 0.10 + vec2(-dp.y, dp.x) * 0.05) * well * clip.w;
  gl_Position = clip;
  vDepth = clamp(1.0 / max(0.3, clip.w), 0.14, 1.8);
  vSeed = aSeed;
  float shock = exp(-abs(r - uPulse * 2.4) * 7.0) * step(0.01, uPulse) * step(uPulse, 0.99);
  vEnergy = clamp(shock * 1.4 + well * 0.9, 0.0, 2.0);
  gl_PointSize = clamp((0.75 + aSeed.z * 2.0) * vDepth * uDpr * (1.0 + vEnergy * 0.7), 1.0, 5.5);
}`;

  const FS_DUST = `#version 300 es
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
  float core = exp(-r2 * 36.0);
  float tw = 0.72 + 0.28 * sin(uTime * (1.6 + vSeed.y * 4.0) + vSeed.x * 62.8);
  vec3 col = mix(mix(uColA, uColB, vSeed.w), uCore, clamp(core * 0.7 + vEnergy * 0.6, 0.0, 1.0));
  float a = core * tw * (0.28 + 0.45 * vDepth) * (1.0 + vEnergy * 1.2);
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
  fragColor = vec4(c * smoothstep(0.42, 1.30, lum), 1.0);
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
    vec2 off = uDir * float(i) * 1.65;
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
  vec3 hdr = sc + texture(uBloom, vUv).rgb * 0.85;
  vec3 col = acesFilm(hdr * 1.12) * (1.0 - r2 * 0.36);
  fragColor = vec4(pow(col, vec3(1.0 / 2.2)), 1.0);
}`;

  function mount(container, rawSpec) {
    if (!container) return null;
    injectStyles();
    const spec = validateSpec(rawSpec);
    const dagNodes = (typeof window.DAG_DATA !== 'undefined' && window.DAG_DATA && window.DAG_DATA.nodes) ? window.DAG_DATA.nodes.length : 0;
    const dagEdges = (typeof window.DAG_DATA !== 'undefined' && window.DAG_DATA && window.DAG_DATA.edges) ? window.DAG_DATA.edges.length : 0;

    const h = hashStr(String(spec.title) + '|' + String(spec.signature || '') + '|' + dagNodes + '|' + dagEdges);
    const entropy = Math.min(1.0, (dagEdges / Math.max(1, dagNodes || 1)) / 4.0);

    let defaultLens = h % 5;
    if (spec.engine === 'manifold_projection') defaultLens = 1;      // 3D Volumetric Nebula Pillars
    else if (spec.engine === 'extremal_graph') defaultLens = 0;      // Gravitational-Lensed Singularity
    else if (spec.engine === 'matrix_optimization') defaultLens = 3; // 3D Spiral Galaxy
    else if (spec.engine === 'complex_field') defaultLens = 4;       // 3D Chromatic Rift

    const pal = PALETTES[(h >>> 2) % PALETTES.length];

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
    shell.querySelector('.viz-float-sub').textContent = spec.subtitle + (dagNodes ? (' · Volumetric field from ' + dagNodes.toLocaleString() + ' nodes') : '');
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

    const pRay = prog(VS_FULL, FS_RAYMARCH);
    const pDust = prog(VS_DUST, FS_DUST);
    const pBright = prog(VS_FULL, FS_BRIGHT);
    const pBlur = prog(VS_FULL, FS_BLUR);
    const pComp = prog(VS_FULL, FS_COMP);
    if (!pRay || !pDust || !pBright || !pBlur || !pComp) return null;

    // 30,000 orbital micro-dust sparks layered over the 3D volumetric raymarch
    const PCOUNT = 30000;
    const posArr = new Float32Array(PCOUNT * 3);
    const seedArr = new Float32Array(PCOUNT * 4);
    const prng = mulberry32(h ^ 0xA5A5A5A5);
    for (let i = 0; i < PCOUNT; ++i) {
      const u1 = prng(), u2 = prng(), u3 = prng(), u4 = prng();
      const rad = 0.65 + Math.pow(u1, 0.7) * 2.6;
      const ang = u2 * Math.PI * 2;
      posArr[i * 3 + 0] = Math.cos(ang) * rad;
      posArr[i * 3 + 1] = (u3 - 0.5) * (0.45 * Math.exp(-rad * 0.45) + 0.08);
      posArr[i * 3 + 2] = Math.sin(ang) * rad;
      seedArr[i * 4 + 0] = u1; seedArr[i * 4 + 1] = u2;
      seedArr[i * 4 + 2] = Math.pow(u3, 2.5); seedArr[i * 4 + 3] = u4;
    }

    const vaoQuad = gl.createVertexArray();
    const vaoDust = gl.createVertexArray();
    gl.bindVertexArray(vaoDust);
    const vboP = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, vboP);
    gl.bufferData(gl.ARRAY_BUFFER, posArr, gl.STATIC_DRAW);
    gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 3, gl.FLOAT, false, 0, 0);
    const vboS = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, vboS);
    gl.bufferData(gl.ARRAY_BUFFER, seedArr, gl.STATIC_DRAW);
    gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 4, gl.FLOAT, false, 0, 0);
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
      const dpr = Math.min(window.devicePixelRatio || 1, 1.5);
      const w = Math.max(2, Math.floor(rect.width * dpr));
      const h = Math.max(2, Math.floor(rect.height * dpr));
      if (glCanvas.width !== w || glCanvas.height !== h) { glCanvas.width = w; glCanvas.height = h; }
      if (w !== fbW || h !== fbH) {
        fbW = w; fbH = h; bw = Math.max(2, Math.floor(w / 2)); bh = Math.max(2, Math.floor(h / 2));
        [fboScene, fboA, fboB].forEach(f => f && gl.deleteFramebuffer(f));
        [texScene, texA, texB].forEach(t => t && gl.deleteTexture(t));
        const s = mkFBO(fbW, fbH); fboScene = s.fbo; texScene = s.tex;
        const a = mkFBO(bw, bh); fboA = a.fbo; texA = a.tex;
        const b = mkFBO(bw, bh); fboB = b.fbo; texB = b.tex;
      }
    }

    let activeLens = defaultLens, pulse = 0.0, pulsing = false, gravityWell = true;
    const cam = { yaw: 0.35, pitch: 0.24, dist: 3.3, tyaw: 0.35, tpitch: 0.24, tdist: 3.3, vyaw: 0, vpitch: 0 };
    let dragging = false, lx = 0, ly = 0, ptrX = 0, ptrY = 0, ptrOn = false;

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
      b.type = 'button'; b.textContent = l.label; b.setAttribute('data-lens', String(l.id));
      b.onclick = () => { activeLens = l.id; syncDock(); };
      dock.appendChild(b);
    });
    const sep = document.createElement('div'); sep.className = 'viz-dock-sep'; dock.appendChild(sep);
    const bPulse = document.createElement('button'); bPulse.type = 'button'; bPulse.textContent = 'Pulse';
    bPulse.onclick = () => { pulsing = true; pulse = 0.0; };
    dock.appendChild(bPulse);
    const bGrav = document.createElement('button'); bGrav.type = 'button'; bGrav.textContent = 'Lens'; bGrav.setAttribute('data-act', 'grav');
    bGrav.onclick = () => { gravityWell = !gravityWell; syncDock(); };
    dock.appendChild(bGrav);
    const bReset = document.createElement('button'); bReset.type = 'button'; bReset.textContent = 'Reset';
    bReset.onclick = () => { cam.tyaw = 0.35; cam.tpitch = 0.24; cam.tdist = 3.3; cam.vyaw = 0; cam.vpitch = 0; };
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
        cam.tyaw -= dx * 0.0065; cam.tpitch = Math.max(-1.35, Math.min(1.35, cam.tpitch + dy * 0.0065));
        cam.vyaw = -dx * 0.14; cam.vpitch = dy * 0.14;
      }
    });
    glCanvas.addEventListener('pointerup', () => { dragging = false; glCanvas.style.cursor = 'grab'; });
    glCanvas.addEventListener('pointerleave', () => { ptrOn = false; });
    glCanvas.addEventListener('wheel', (e) => {
      e.preventDefault();
      cam.tdist = Math.max(1.3, Math.min(6.8, cam.tdist * Math.exp(e.deltaY * 0.0011)));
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
        cam.tyaw += (0.075 + cam.vyaw) * dt;
        cam.tpitch = Math.max(-1.35, Math.min(1.35, cam.tpitch + cam.vpitch * dt));
        const fr = Math.exp(-dt * 4.5); cam.vyaw *= fr; cam.vpitch *= fr;
      }
      cam.yaw += (cam.tyaw - cam.yaw) * damp;
      cam.pitch += (cam.tpitch - cam.pitch) * damp;
      cam.dist += (cam.tdist - cam.dist) * damp;
      if (pulsing) { pulse += dt * 0.45; if (pulse >= 1.05) { pulse = 0.0; pulsing = false; } }

      const ex = Math.sin(cam.yaw) * Math.cos(cam.pitch) * cam.dist;
      const ey = Math.sin(cam.pitch) * cam.dist;
      const ez = Math.cos(cam.yaw) * Math.cos(cam.pitch) * cam.dist;
      const fl = Math.hypot(ex, ey, ez) || 1;
      const fwd = [-ex / fl, -ey / fl, -ez / fl];
      let rx = -fwd[2], ry = 0, rz = fwd[0];
      const rl = Math.hypot(rx, ry, rz) || 1; rx /= rl; rz /= rl;
      const up = [ry * fwd[2] - rz * fwd[1], rz * fwd[0] - rx * fwd[2], rx * fwd[1] - ry * fwd[0]];

      mat4Perspective(projM, 0.85, fbW / Math.max(1, fbH), 0.05, 40.0);
      mat4LookAt(viewM, [ex, ey, ez], [0, 0, 0], [0, 1, 0]);
      mat4Mul(vpM, projM, viewM);

      const tSec = ts * 0.001, dpr = Math.min(window.devicePixelRatio || 1, 1.5);
      const grav = (gravityWell && ptrOn) ? 1.0 : 0.0;

      gl.bindFramebuffer(gl.FRAMEBUFFER, fboScene);
      gl.viewport(0, 0, fbW, fbH);
      gl.disable(gl.DEPTH_TEST); gl.disable(gl.BLEND);

      gl.useProgram(pRay); gl.bindVertexArray(vaoQuad);
      gl.uniform2f(gl.getUniformLocation(pRay, 'uRes'), fbW, fbH);
      gl.uniform2f(gl.getUniformLocation(pRay, 'uPtr'), ptrX, ptrY);
      gl.uniform3f(gl.getUniformLocation(pRay, 'uCamPos'), ex, ey, ez);
      gl.uniform3fv(gl.getUniformLocation(pRay, 'uCamFwd'), fwd);
      gl.uniform3f(gl.getUniformLocation(pRay, 'uCamRight'), rx, ry, rz);
      gl.uniform3fv(gl.getUniformLocation(pRay, 'uCamUp'), up);
      gl.uniform3fv(gl.getUniformLocation(pRay, 'uColA'), pal.a);
      gl.uniform3fv(gl.getUniformLocation(pRay, 'uColB'), pal.b);
      gl.uniform3fv(gl.getUniformLocation(pRay, 'uCore'), pal.core);
      gl.uniform1f(gl.getUniformLocation(pRay, 'uTime'), tSec);
      gl.uniform1f(gl.getUniformLocation(pRay, 'uSeed'), h % 9973);
      gl.uniform1f(gl.getUniformLocation(pRay, 'uPulse'), pulsing ? pulse : 0.0);
      gl.uniform1f(gl.getUniformLocation(pRay, 'uGravity'), grav);
      gl.uniform1f(gl.getUniformLocation(pRay, 'uEntropy'), entropy);
      gl.uniform1i(gl.getUniformLocation(pRay, 'uLens'), activeLens);
      gl.drawArrays(gl.TRIANGLES, 0, 3);

      gl.enable(gl.BLEND); gl.blendFunc(gl.ONE, gl.ONE);
      gl.useProgram(pDust); gl.bindVertexArray(vaoDust);
      gl.uniformMatrix4fv(gl.getUniformLocation(pDust, 'uVP'), false, vpM);
      gl.uniform1f(gl.getUniformLocation(pDust, 'uTime'), tSec);
      gl.uniform1f(gl.getUniformLocation(pDust, 'uDpr'), dpr);
      gl.uniform1f(gl.getUniformLocation(pDust, 'uPulse'), pulsing ? pulse : 0.0);
      gl.uniform1f(gl.getUniformLocation(pDust, 'uGravity'), grav);
      gl.uniform2f(gl.getUniformLocation(pDust, 'uPtr'), ptrX, ptrY);
      gl.uniform3fv(gl.getUniformLocation(pDust, 'uColA'), pal.a);
      gl.uniform3fv(gl.getUniformLocation(pDust, 'uColB'), pal.b);
      gl.uniform3fv(gl.getUniformLocation(pDust, 'uCore'), pal.core);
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
        gl.uniform2f(uDir, (1.0 + pass * 0.85) / bw, 0.0); gl.drawArrays(gl.TRIANGLES, 0, 3);
        gl.bindFramebuffer(gl.FRAMEBUFFER, fboA); gl.bindTexture(gl.TEXTURE_2D, texB);
        gl.uniform2f(uDir, 0.0, (1.0 + pass * 0.85) / bh); gl.drawArrays(gl.TRIANGLES, 0, 3);
      }

      gl.bindFramebuffer(gl.FRAMEBUFFER, null); gl.viewport(0, 0, fbW, fbH);
      gl.useProgram(pComp);
      gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, texScene); gl.uniform1i(gl.getUniformLocation(pComp, 'uScene'), 0);
      gl.activeTexture(gl.TEXTURE1); gl.bindTexture(gl.TEXTURE_2D, texA); gl.uniform1i(gl.getUniformLocation(pComp, 'uBloom'), 1);
      gl.uniform1f(gl.getUniformLocation(pComp, 'uChroma'), activeLens === 4 ? 0.018 : 0.008);
      gl.drawArrays(gl.TRIANGLES, 0, 3);

      telem.textContent = LENSES[activeLens].label.toUpperCase() + ' · 3D VOLUMETRIC · ' + Math.round(fpsSmooth) + ' FPS';
    }

    resize();
    requestAnimationFrame(frame);
    return { setLens: (id) => { activeLens = id; syncDock(); }, toggleFs };
  }

  window.TarskiViz = { mount, classifyLean, validateSpec };
})();
