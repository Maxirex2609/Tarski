/* TARSKI Intuition Layer — 120 FPS 3D Mathematical Volumetric Reality Engine (WebGL2 HDR Bloom) */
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

  const MODELS = [
    { id: 0, key: 'manifold_projection', label: '4D Hopf S³', eq: 'π: S³ ⊂ ℝ⁴ → S²  ·  Clifford Torus |z₁|²=|z₂|²=½  ·  SO(4) twist κ' },
    { id: 1, key: 'extremal_graph',      label: 'Basis kA',   eq: 'kA = {a₁+…+aₖ} (mod M)  ·  Minimal Asymptotic Basis Coverage' },
    { id: 2, key: 'complex_field',       label: 'Zeta ζ(s)',  eq: 'ζ(σ+it) = η(s)/(1−2¹⁻ˢ)  ·  Critical Line Re(s) = ½' },
    { id: 3, key: 'matrix_optimization', label: 'Birkhoff Π₄', eq: 'Bₙ = conv{P_σ : σ∈Sₙ}  ·  per(A) ≥ n!/nⁿ (Van der Waerden)' },
    { id: 4, key: 'term_state_explorer', label: 'Spectral Yₗᵐ', eq: 'r(θ,φ) = 1 + α·Re(Yₗᵐ(θ,φ))  ·  Live DAG Spectral Modes' }
  ];

  const PALETTES = [
    { name: 'Sapphire & Gold',  accent: '#f59e0b', a: [0.20, 0.56, 1.00], b: [1.00, 0.64, 0.20], core: [1.00, 0.97, 0.88] },
    { name: 'Ice & Crimson',    accent: '#60a5fa', a: [0.36, 0.74, 1.00], b: [1.00, 0.30, 0.24], core: [0.96, 0.98, 1.00] },
    { name: 'Solar & Amber',    accent: '#fbbf24', a: [1.00, 0.74, 0.24], b: [0.26, 0.78, 0.86], core: [1.00, 0.98, 0.90] },
    { name: 'Prism & Violet',   accent: '#c084fc', a: [0.74, 0.30, 1.00], b: [0.16, 0.88, 1.00], core: [0.98, 0.95, 1.00] },
    { name: 'Emerald & Quartz', accent: '#34d399', a: [0.16, 0.86, 0.66], b: [0.32, 0.54, 1.00], core: [0.94, 1.00, 0.97] }
  ];

  function classifyLean(name, sig) {
    const text = (String(name || '') + ' ' + String(sig || '')).toLowerCase();
    if (/poincare|smooth|manifold|sphere|topo|geom|bundle|homotopy|hopf|exotic/.test(text)) return 'manifold_projection';
    if (/erdos|prime|basis|residue|graph|ramsey|extremal|number|mod|sumset|additive/.test(text)) return 'extremal_graph';
    if (/permanent|matrix|birkhoff|minc|polytope|eigen|norm|convex|determinant/.test(text)) return 'matrix_optimization';
    if (/zeta|riemann|complex|analytic|holomorphic|fourier|harmonic|dirichlet/.test(text)) return 'complex_field';
    return 'term_state_explorer';
  }

  function validateSpec(spec) {
    const s = Object.assign({ title: 'Live Mathematical Reality', subtitle: 'Procedural 3D mathematical model synthesized from live proof structure', engine: 'term_state_explorer' }, spec || {});
    if (!ALLOWED_ENGINES.has(s.engine)) s.engine = classifyLean(s.title, s.signature);
    return s;
  }

  function injectStyles() {
    if (document.getElementById('tarski-viz-cosmic-css')) return;
    const st = document.createElement('style');
    st.id = 'tarski-viz-cosmic-css';
    st.textContent =
      '.viz-full{position:relative;width:100%;background:#020308;border:1px solid rgba(255,255,255,0.09);border-radius:6px;overflow:hidden;box-shadow:0 24px 64px rgba(0,0,0,0.6);}\n' +
      '.viz-full.fs,.viz-full:fullscreen{position:fixed!important;inset:0!important;z-index:99999!important;width:100vw!important;height:100vh!important;border:0!important;border-radius:0!important;}\n' +
      '.viz-stage{position:relative;width:100%;height:720px;background:#020308;overflow:hidden;}\n' +
      '.viz-full.fs .viz-stage,.viz-full:fullscreen .viz-stage{height:100vh!important;}\n' +
      '.viz-gl,.viz-2d{position:absolute;inset:0;width:100%;height:100%;display:block;}\n' +
      '.viz-2d{pointer-events:none;}\n' +
      '.viz-top-left{position:absolute;top:16px;left:16px;z-index:12;pointer-events:none;max-width:540px;padding:10px 14px;background:rgba(4,7,14,0.58);backdrop-filter:blur(22px) saturate(140%);-webkit-backdrop-filter:blur(22px) saturate(140%);border:1px solid rgba(255,255,255,0.09);border-radius:6px;}\n' +
      '.viz-pill-badge{display:inline-block;font-family:ui-monospace,SFMono-Regular,Menlo,monospace;font-size:9px;font-weight:600;letter-spacing:0.14em;text-transform:uppercase;color:#fbbf24;border:1px solid rgba(251,191,36,0.34);background:rgba(251,191,36,0.07);padding:3px 7px;border-radius:3px;margin-bottom:7px;}\n' +
      '.viz-float-title{font-family:-apple-system,BlinkMacSystemFont,"Inter",sans-serif;font-size:15px;font-weight:600;color:#f8fafc;letter-spacing:-0.01em;line-height:1.25;}\n' +
      '.viz-float-eq{margin-top:4px;font-family:ui-monospace,SFMono-Regular,Menlo,monospace;font-size:10.5px;color:rgba(226,232,240,0.84);letter-spacing:0.02em;}\n' +
      '.viz-top-right{position:absolute;top:16px;right:16px;z-index:12;display:flex;align-items:center;gap:6px;}\n' +
      '.viz-telemetry{padding:8px 11px;background:rgba(4,7,14,0.58);backdrop-filter:blur(20px);-webkit-backdrop-filter:blur(20px);border:1px solid rgba(255,255,255,0.09);border-radius:5px;font-family:ui-monospace,SFMono-Regular,Menlo,monospace;font-size:10px;font-variant-numeric:tabular-nums;letter-spacing:0.08em;color:rgba(226,232,240,0.86);pointer-events:none;}\n' +
      '.viz-btn{appearance:none;border:1px solid rgba(255,255,255,0.10);background:rgba(4,7,14,0.58);backdrop-filter:blur(20px);-webkit-backdrop-filter:blur(20px);color:rgba(226,232,240,0.84);font:500 10px/1 ui-monospace,SFMono-Regular,Menlo,monospace;letter-spacing:0.12em;text-transform:uppercase;padding:8px 11px;border-radius:5px;cursor:pointer;transition:border-color 150ms,background 150ms,color 150ms;}\n' +
      '.viz-btn:hover{border-color:rgba(255,255,255,0.30);background:rgba(255,255,255,0.08);color:#fff;}\n' +
      '.viz-dock{position:absolute;left:50%;bottom:16px;transform:translateX(-50%);z-index:12;display:flex;align-items:center;gap:2px;padding:4px 6px;background:rgba(4,7,14,0.64);backdrop-filter:blur(24px) saturate(150%);-webkit-backdrop-filter:blur(24px) saturate(150%);border:1px solid rgba(255,255,255,0.10);border-radius:7px;box-shadow:0 16px 48px rgba(0,0,0,0.68);max-width:calc(100% - 24px);overflow-x:auto;}\n' +
      '.viz-dock button{position:relative;appearance:none;border:1px solid transparent;background:transparent;color:rgba(203,213,225,0.72);font:500 10px/1 ui-monospace,SFMono-Regular,Menlo,monospace;letter-spacing:0.10em;text-transform:uppercase;padding:7px 10px;border-radius:4px;cursor:pointer;white-space:nowrap;transition:color 150ms,background 150ms,border-color 150ms;}\n' +
      '.viz-dock button:hover{color:#fff;background:rgba(255,255,255,0.06);}\n' +
      '.viz-dock button.active{color:#fff;background:rgba(255,255,255,0.09);border-color:rgba(255,255,255,0.22);}\n' +
      '.viz-dock button.active::after{content:"";position:absolute;left:20%;right:20%;bottom:2px;height:1.5px;background:var(--viz-accent,#f59e0b);box-shadow:0 0 8px var(--viz-accent,#f59e0b);}\n' +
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

  // 5 True 3D Mathematical Raymarchers with Subtle Cosmic Stardust & HDR Optical Aesthetics
  const FS_MATH_3D = `#version 300 es
precision highp float;
in vec2 vUv;
out vec4 fragColor;
uniform vec2 uRes, uPtr;
uniform vec3 uCamPos, uCamFwd, uCamRight, uCamUp;
uniform vec3 uColA, uColB, uCore;
uniform float uTime, uSeed, uPerturb, uModeL, uModeM, uEntropy;
uniform int uModel;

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
mat2 rot2(float a) { float c = cos(a), s = sin(a); return mat2(c, -s, s, c); }

// Subtle deep-observatory cosmic backdrop (refined, never overpowering the math)
vec3 subtleCosmos(vec3 rd) {
  vec3 bg = vec3(0.006, 0.009, 0.018);
  // Very faint nebula wash
  float wash = exp(-abs(rd.y) * 3.2) * (0.5 + 0.5 * sin(rd.x * 2.5 + rd.z * 2.1 + uSeed * 0.02));
  bg += mix(uColA, uColB, 0.5) * wash * 0.045;
  // Crisp pinpoint background stars
  vec3 p = rd * 135.0;
  vec3 id = floor(p), f = fract(p) - 0.5;
  float h = hash13(id + uSeed * 0.11);
  if (h > 0.972) {
    vec3 d = f - (vec3(fract(h * 17.1), fract(h * 31.7), fract(h * 59.3)) - 0.5) * 0.5;
    float tw = 0.75 + 0.25 * sin(uTime * (1.4 + fract(h * 13.7) * 2.5) + h * 62.8);
    bg += mix(vec3(0.75, 0.86, 1.0), vec3(1.0, 0.90, 0.76), fract(h * 7.3)) * exp(-length(d) * 26.0) * tw * 0.55;
  }
  return bg;
}

// ============================================================================
// MODEL 0: 4D HOPF FIBRATION & EXOTIC S^4 GLUING TWIST (Stereographic S^3 -> R^3)
// ============================================================================
vec3 renderHopf4D(vec3 ro, vec3 rd, float j) {
  vec3 acc = vec3(0.0);
  float t = 0.25 + j * 0.06;
  float twist = uPerturb * 1.45;
  float aXW = uTime * 0.28 + uPtr.x * 0.8;
  float aYZ = uTime * 0.19 + uPtr.y * 0.6;

  for (int i = 0; i < 64; ++i) {
    vec3 p = ro + rd * t;
    float r2 = dot(p, p);
    if (r2 < 12.0) {
      // Exact inverse stereographic projection R^3 -> S^3 subset R^4
      vec4 q = vec4(2.0 * p, r2 - 1.0) / (r2 + 1.0);
      // True 4D SO(4) isoclinic rotation
      q.xw = rot2(aXW) * q.xw;
      q.yz = rot2(aYZ) * q.yz;
      // Exotic smooth gluing shear along the equatorial S^3 twist
      float shear = twist * sin(q.w * 3.14159);
      q.xy = rot2(shear) * q.xy;

      // Exact Hopf map pi: S^3 -> S^2
      vec3 hopf = vec3(
        2.0 * (q.x * q.z + q.y * q.w),
        2.0 * (q.y * q.z - q.x * q.w),
        q.x * q.x + q.y * q.y - q.z * q.z - q.w * q.w
      );

      // Nested Clifford Tori |z1|^2 - |z2|^2 = const (hopf.z = const)
      float shell1 = exp(-abs(hopf.z) * 18.0);
      float shell2 = exp(-abs(abs(hopf.z) - 0.52) * 20.0) * 0.65;
      // Discrete glowing Hopf fiber circles (constant point on S^2)
      float phi = atan(hopf.y, hopf.x);
      float fibers = pow(0.5 + 0.5 * cos(phi * (10.0 + floor(uEntropy * 6.0)) + uTime * 0.8), 10.0);
      float meridians = pow(0.5 + 0.5 * cos(atan(q.y, q.x) * 8.0 - atan(q.w, q.z) * 8.0), 12.0);

      // Jacobian brightness correction from stereographic projection
      float jac = 1.6 / (1.0 + r2 * 0.65);
      float dens = (shell1 * (0.28 + 1.6 * fibers) + shell2 * (0.20 + 1.2 * meridians)) * jac;

      vec3 fCol = mix(uColA, uColB, 0.5 + 0.5 * sin(phi * 2.0 + hopf.z * 3.0));
      fCol = mix(fCol, uCore, clamp(fibers * shell1 * 0.85, 0.0, 1.0));
      acc += fCol * dens * 0.062;
    }
    t += 0.088;
  }
  return subtleCosmos(rd) + acc;
}

// ============================================================================
// MODEL 1: ADDITIVE BASIS kA (mod M) & MINIMALITY GAP LATTICE (Erdos #881)
// ============================================================================
vec3 renderAdditiveBasis(vec3 ro, vec3 rd, float j) {
  vec3 acc = vec3(0.0);
  float t = 0.25 + j * 0.06;
  float R = 1.28, r0 = 0.48;

  for (int i = 0; i < 64; ++i) {
    vec3 p = ro + rd * t;
    float dXY = length(p.xz);
    vec2 q = vec2(dXY - R, p.y);
    float torusDist = length(q) - r0;

    if (abs(torusDist) < 0.22) {
      float u = atan(p.z, p.x);          // Residue class mod p1
      float v = atan(q.y, q.x);          // Residue class mod p2
      float su = u * 12.0 / 6.28318;
      float sv = v * 8.0 / 6.28318;

      // Crisp modular lattice grid representing Z/M Z
      vec2 gu = abs(fract(vec2(su, sv)) - 0.5);
      float grid = exp(-min(gu.x, gu.y) * 28.0);
      float node = exp(-length(gu) * 14.0);

      // Deterministic basis A (digit-support residue blocks) & k-fold sumset kA
      vec2 cell = floor(vec2(su, sv));
      float hCell = hash12(cell + uSeed * 0.07);
      float inBasisA = step(0.76, hCell);
      // Perturbation (Drop infinite subset B subset A): creates dark uncovered residue voids!
      float droppedBlock = step(0.45, sin(u * 2.0 + 0.5)) * step(0.25, cos(v * 2.0)) * uPerturb;
      float covered = clamp(1.0 - droppedBlock * 0.92, 0.0, 1.0);

      float shell = exp(-abs(torusDist) * 24.0);
      vec3 c = mix(uColA, uColB, inBasisA);
      // Highlight uncovered minimality gaps in warning crimson-amber when B is dropped
      if (droppedBlock > 0.5) c = vec3(1.0, 0.16, 0.18) * (0.35 + 0.65 * grid);
      else c = mix(c, uCore, node * (0.45 + 0.55 * inBasisA));

      float wave = 0.72 + 0.28 * sin(u * 3.0 - v * 2.0 - uTime * 2.2);
      acc += c * shell * (grid * 0.65 + node * (0.6 + 1.4 * inBasisA) * covered) * wave * 0.075;
    }
    // Inner glowing sumset resonance chords connecting basis residues
    float coreR = length(p);
    if (coreR < 1.15) {
      float ang = atan(p.z, p.x);
      float chord = exp(-abs(p.y) * 22.0) * pow(0.5 + 0.5 * cos(ang * 12.0 - uTime * 1.4), 14.0) * smoothstep(1.15, 0.2, coreR);
      acc += uColB * chord * (1.0 - uPerturb * 0.5) * 0.04;
    }
    t += 0.082;
  }
  return subtleCosmos(rd) + acc;
}

// ============================================================================
// MODEL 2: TRUE PER-PIXEL COMPLEX ZETA MANIFOLD |zeta(sigma + it)| & Re(s)=1/2
// ============================================================================
vec2 cdiv(vec2 a, vec2 b) { return vec2(a.x * b.x + a.y * b.y, a.y * b.x - a.x * b.y) / max(1e-5, dot(b, b)); }
vec2 evalZeta(vec2 s) {
  // Alternating Dirichlet eta series: converges across the entire critical strip Re(s) > 0!
  vec2 eta = vec2(0.0);
  float signN = 1.0;
  for (int n = 1; n <= 22; ++n) {
    float ln = log(float(n));
    float mag = exp(-s.x * ln);
    float ang = -s.y * ln;
    eta += signN * mag * vec2(cos(ang), sin(ang));
    signN = -signN;
  }
  // zeta(s) = eta(s) / (1 - 2^(1-s))
  float ln2 = 0.69314718;
  float m2 = exp((1.0 - s.x) * ln2);
  float a2 = -s.y * ln2;
  vec2 denom = vec2(1.0 - m2 * cos(a2), -m2 * sin(a2));
  return cdiv(eta, denom);
}

vec3 renderZeta(vec3 ro, vec3 rd, float j) {
  vec3 acc = vec3(0.0);
  float t = 0.35 + j * 0.06;
  float tScroll = 14.1347 + uTime * 0.75 + uPerturb * 12.0;

  for (int i = 0; i < 64; ++i) {
    vec3 p = ro + rd * t;
    if (abs(p.x) < 2.2 && abs(p.z) < 2.4 && abs(p.y) < 1.6) {
      // Map x -> sigma in [-0.4, 1.8], z -> t along imaginary axis
      float sigma = 0.5 + p.x * 0.68;
      float imagT = tScroll + p.z * 5.2;
      vec2 z = evalZeta(vec2(sigma, imagT));
      float mag = length(z);
      float phase = atan(z.y, z.x);
      float surfY = 0.42 * log(1.0 + mag) - 0.52;

      float distSurf = abs(p.y - surfY);
      float sheet = exp(-distSurf * 24.0);

      // Phase-colored analytic manifold + crisp (sigma, t) coordinate contours
      float gridS = exp(-abs(fract(sigma * 2.0) - 0.5) * 32.0);
      float gridT = exp(-abs(fract(imagT * 0.5) - 0.5) * 32.0);
      float contour = exp(-abs(fract(mag * 1.5) - 0.5) * 24.0);

      // True complex argument coloring (refined astronomical palette)
      vec3 phCol = 0.5 + 0.5 * cos(phase + vec3(0.0, 2.094, 4.188));
      vec3 col = mix(uColA, uColB, phCol.x * 0.65 + phCol.z * 0.35);
      col = mix(col, uCore, clamp(contour * 0.55 + max(gridS, gridT) * 0.35, 0.0, 1.0));

      // Non-trivial zero singularity beacon (|zeta| -> 0 near Re(s) = 1/2)
      float zeroGlow = exp(-mag * 7.5) * exp(-abs(sigma - 0.5) * 10.0) * sheet;
      col += vec3(1.0, 0.96, 0.80) * zeroGlow * 2.8;

      acc += col * sheet * (0.25 + 0.75 * max(max(gridS, gridT), contour)) * 0.085;

      // Razor-sharp golden Critical Line plane Re(s) = 1/2
      float critLine = exp(-abs(sigma - 0.5) * 65.0) * exp(-abs(p.y - surfY) * 6.0);
      acc += vec3(1.0, 0.82, 0.32) * critLine * 0.055;
    }
    t += 0.082;
  }
  return subtleCosmos(rd) + acc;
}

// ============================================================================
// MODEL 3: BIRKHOFF POLYTOPE (3D Permutohedron Pi_4) & PERMANENT ENERGY FIELD
// ============================================================================
float sdPermutohedron(vec3 p, float s) {
  // Exact Truncated Octahedron = 3D Permutohedron Pi_4 (intersection of cube + octahedron)
  vec3 a = abs(p);
  float dCube = max(a.x, max(a.y, a.z)) - s;
  float dOct = (a.x + a.y + a.z - s * 1.5) * 0.57735027;
  return max(dCube, dOct);
}

vec3 renderBirkhoff(vec3 ro, vec3 rd, float j) {
  vec3 acc = vec3(0.0);
  float t = 0.25 + j * 0.05;
  float spin = uTime * 0.22;

  for (int i = 0; i < 64; ++i) {
    vec3 p = ro + rd * t;
    vec3 q = p;
    q.xz = rot2(spin) * q.xz;
    q.xy = rot2(spin * 0.45) * q.xy;

    float d = sdPermutohedron(q, 1.15);
    float shell = exp(-abs(d) * 28.0);

    // Highlight exact polyhedral edges & permutation-matrix vertices
    vec3 a = abs(q);
    float dCube = max(a.x, max(a.y, a.z)) - 1.15;
    float dOct = (a.x + a.y + a.z - 1.15 * 1.5) * 0.57735027;
    float edgeGlow = exp(-abs(dCube - dOct) * 24.0) * shell;
    // Internal nested Van der Waerden permanent iso-surfaces (min at center J_n/n)
    float r = length(q);
    float iso = exp(-abs(fract(r * 3.5 - uTime * 0.25) - 0.5) * 22.0) * step(d, 0.02);
    float barycenter = exp(-r * r * (10.0 - uPerturb * 4.0));

    vec3 col = mix(uColA, uColB, smoothstep(0.2, 1.3, r));
    col = mix(col, uCore, clamp(edgeGlow * 1.4 + barycenter * 1.1, 0.0, 1.0));
    acc += col * (shell * 0.35 + edgeGlow * 1.2 + iso * 0.28 + barycenter * 0.85) * 0.068;
    t += 0.078;
  }
  return subtleCosmos(rd) + acc;
}

// ============================================================================
// MODEL 4: LIVE SPECTRAL PROOF VARIETY Y_l^m(theta, phi) FROM PROOF DAG
// ============================================================================
vec3 renderSpectralVariety(vec3 ro, vec3 rd, float j) {
  vec3 acc = vec3(0.0);
  float t = 0.25 + j * 0.05;
  float L = uModeL;
  float M = uModeM;

  for (int i = 0; i < 64; ++i) {
    vec3 p = ro + rd * t;
    vec3 q = p;
    q.xz = rot2(uTime * 0.20) * q.xz;
    float r = length(q);
    if (r > 0.05 && r < 2.2) {
      float theta = acos(clamp(q.y / r, -1.0, 1.0));
      float phi = atan(q.z, q.x);
      // Real spherical harmonic nodal amplitude Re(Y_l^m)
      float ylm = cos(M * phi + uTime * 0.35) * sin(L * theta + uPerturb * 1.8) * pow(max(0.0, sin(theta)), 0.65);
      float targetR = 1.05 + 0.36 * ylm;
      float dSurf = abs(r - targetR);
      float shell = exp(-dSurf * 26.0);

      // Crisp nodal lines (where Y_l^m = 0) + spherical coordinate geodesics
      float nodal = exp(-abs(ylm) * 16.0) * shell;
      float latLon = max(exp(-abs(fract(theta * 3.8) - 0.5) * 28.0), exp(-abs(fract(phi * 2.5) - 0.5) * 28.0)) * shell;

      vec3 col = mix(uColA, uColB, smoothstep(-0.6, 0.6, ylm));
      col = mix(col, uCore, clamp(nodal * 1.3 + latLon * 0.55, 0.0, 1.0));
      acc += col * (shell * 0.32 + nodal * 1.15 + latLon * 0.45) * 0.072;
    }
    t += 0.078;
  }
  return subtleCosmos(rd) + acc;
}

void main() {
  vec2 uv = (gl_FragCoord.xy - 0.5 * uRes) / min(uRes.x, uRes.y);
  vec3 rd = normalize(uCamFwd + uv.x * uCamRight * 0.92 + uv.y * uCamUp * 0.92);
  float j = hash12(gl_FragCoord.xy + fract(uTime) * 100.0);

  vec3 col = vec3(0.0);
  if (uModel == 0) col = renderHopf4D(uCamPos, rd, j);
  else if (uModel == 1) col = renderAdditiveBasis(uCamPos, rd, j);
  else if (uModel == 2) col = renderZeta(uCamPos, rd, j);
  else if (uModel == 3) col = renderBirkhoff(uCamPos, rd, j);
  else col = renderSpectralVariety(uCamPos, rd, j);

  fragColor = vec4(col, 1.0);
}`;

  const VS_DUST = `#version 300 es
precision highp float;
layout(location=0) in vec3 aPos;
layout(location=1) in vec4 aSeed;
uniform mat4 uVP;
uniform float uTime, uDpr;
out vec4 vSeed;
out float vDepth;
void main() {
  vec3 p = aPos;
  float r = length(p.xz) + 0.1;
  float ang = uTime * (0.04 + aSeed.y * 0.08) / (0.5 + r * 0.7);
  float ca = cos(ang), sa = sin(ang);
  vec3 q = vec3(p.x * ca - p.z * sa, p.y + sin(uTime * 0.5 + aSeed.x * 30.0) * 0.015, p.x * sa + p.z * ca);
  vec4 clip = uVP * vec4(q, 1.0);
  gl_Position = clip;
  vDepth = clamp(1.0 / max(0.35, clip.w), 0.12, 1.4);
  vSeed = aSeed;
  gl_PointSize = clamp((0.65 + aSeed.z * 1.55) * vDepth * uDpr, 1.0, 4.0);
}`;

  const FS_DUST = `#version 300 es
precision highp float;
in vec4 vSeed;
in float vDepth;
uniform vec3 uColA, uColB, uCore;
uniform float uTime;
out vec4 fragColor;
void main() {
  vec2 d = gl_PointCoord - 0.5;
  float r2 = dot(d, d);
  if (r2 > 0.25) discard;
  float core = exp(-r2 * 40.0);
  float tw = 0.72 + 0.28 * sin(uTime * (1.2 + vSeed.y * 3.0) + vSeed.x * 62.8);
  vec3 col = mix(mix(uColA, uColB, vSeed.w), uCore, core * 0.65);
  float a = core * tw * (0.14 + 0.26 * vDepth);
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
  fragColor = vec4(c * smoothstep(0.45, 1.30, lum), 1.0);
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
    vec2 off = uDir * float(i) * 1.5;
    acc += texture(uTex, vUv + off).rgb * w[i] + texture(uTex, vUv - off).rgb * w[i];
  }
  fragColor = vec4(acc, 1.0);
}`;

  const FS_COMP = `#version 300 es
precision highp float;
in vec2 vUv;
uniform sampler2D uScene, uBloom;
out vec4 fragColor;
vec3 acesFilm(vec3 x) { return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0); }
void main() {
  vec2 d = vUv - 0.5;
  float r2 = dot(d, d);
  vec2 ca = d * 0.0055 * r2;
  vec3 sc = vec3(texture(uScene, vUv + ca).r, texture(uScene, vUv).g, texture(uScene, vUv - ca).b);
  vec3 hdr = sc + texture(uBloom, vUv).rgb * 0.72;
  vec3 col = acesFilm(hdr * 1.10) * (1.0 - r2 * 0.34);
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
    const modeL = 3.0 + (h % 5);
    const modeM = 2.0 + ((h >>> 3) % 5);

    let defaultModel = MODELS.findIndex(m => m.key === spec.engine);
    if (defaultModel < 0) defaultModel = 4;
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
          '<div class="viz-float-eq"></div>' +
        '</div>' +
        '<div class="viz-top-right">' +
          '<div class="viz-telemetry"></div>' +
          '<button type="button" class="viz-btn viz-fs-btn">Fullscreen</button>' +
        '</div>' +
        '<div class="viz-dock"></div>' +
      '</div>';

    const titleEl = shell.querySelector('.viz-float-title');
    const eqEl = shell.querySelector('.viz-float-eq');
    titleEl.textContent = spec.title;
    eqEl.textContent = MODELS[defaultModel].eq;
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

    const pMath = prog(VS_FULL, FS_MATH_3D);
    const pDust = prog(VS_DUST, FS_DUST);
    const pBright = prog(VS_FULL, FS_BRIGHT);
    const pBlur = prog(VS_FULL, FS_BLUR);
    const pComp = prog(VS_FULL, FS_COMP);
    if (!pMath || !pDust || !pBright || !pBlur || !pComp) return null;

    // Subtle 14,000 ambient stardust specks (keeps mathematical object crystal clear)
    const PCOUNT = 14000;
    const posArr = new Float32Array(PCOUNT * 3);
    const seedArr = new Float32Array(PCOUNT * 4);
    const prng = mulberry32(h ^ 0xA5A5A5A5);
    for (let i = 0; i < PCOUNT; ++i) {
      const u1 = prng(), u2 = prng(), u3 = prng(), u4 = prng();
      const rad = 1.4 + Math.pow(u1, 0.7) * 3.0;
      const ang = u2 * Math.PI * 2;
      posArr[i * 3 + 0] = Math.cos(ang) * rad;
      posArr[i * 3 + 1] = (u3 - 0.5) * 2.2;
      posArr[i * 3 + 2] = Math.sin(ang) * rad;
      seedArr[i * 4 + 0] = u1; seedArr[i * 4 + 1] = u2;
      seedArr[i * 4 + 2] = Math.pow(u3, 2.4); seedArr[i * 4 + 3] = u4;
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

    let activeModel = defaultModel, perturbOn = false, perturbVal = 0.0;
    const cam = { yaw: 0.45, pitch: 0.34, dist: 3.15, tyaw: 0.45, tpitch: 0.34, tdist: 3.15, vyaw: 0, vpitch: 0 };
    let dragging = false, lx = 0, ly = 0, ptrX = 0, ptrY = 0;

    function perturbLabel() {
      if (activeModel === 0) return 'Exotic Twist';
      if (activeModel === 1) return 'Drop B ⊂ A';
      if (activeModel === 2) return 'Shift t';
      if (activeModel === 3) return 'Min Core';
      return 'Shift Mode';
    }
    function syncDock() {
      dock.querySelectorAll('button[data-model]').forEach(b => b.classList.toggle('active', Number(b.getAttribute('data-model')) === activeModel));
      const bp = dock.querySelector('button[data-act="perturb"]');
      if (bp) { bp.textContent = perturbLabel(); bp.classList.toggle('active', perturbOn); }
      eqEl.textContent = MODELS[activeModel].eq;
    }
    function toggleFs() {
      if (document.fullscreenElement) document.exitFullscreen();
      else if (shell.requestFullscreen) shell.requestFullscreen();
      else shell.classList.toggle('fs');
      setTimeout(resize, 70);
    }

    fsBtn.onclick = toggleFs;
    MODELS.forEach(m => {
      const b = document.createElement('button');
      b.type = 'button'; b.textContent = m.label; b.setAttribute('data-model', String(m.id));
      b.onclick = () => { activeModel = m.id; perturbOn = false; syncDock(); };
      dock.appendChild(b);
    });
    const sep = document.createElement('div'); sep.className = 'viz-dock-sep'; dock.appendChild(sep);
    const bPert = document.createElement('button'); bPert.type = 'button'; bPert.setAttribute('data-act', 'perturb');
    bPert.onclick = () => { perturbOn = !perturbOn; syncDock(); };
    dock.appendChild(bPert);
    const bReset = document.createElement('button'); bReset.type = 'button'; bReset.textContent = 'Reset';
    bReset.onclick = () => { cam.tyaw = 0.45; cam.tpitch = 0.34; cam.tdist = 3.15; cam.vyaw = 0; cam.vpitch = 0; perturbOn = false; syncDock(); };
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
      if (dragging) {
        const dx = e.clientX - lx, dy = e.clientY - ly; lx = e.clientX; ly = e.clientY;
        cam.tyaw -= dx * 0.0065; cam.tpitch = Math.max(-1.35, Math.min(1.35, cam.tpitch + dy * 0.0065));
        cam.vyaw = -dx * 0.14; cam.vpitch = dy * 0.14;
      }
    });
    glCanvas.addEventListener('pointerup', () => { dragging = false; glCanvas.style.cursor = 'grab'; });
    glCanvas.addEventListener('wheel', (e) => {
      e.preventDefault();
      cam.tdist = Math.max(1.4, Math.min(6.8, cam.tdist * Math.exp(e.deltaY * 0.0011)));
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
        cam.tyaw += (0.055 + cam.vyaw) * dt;
        cam.tpitch = Math.max(-1.35, Math.min(1.35, cam.tpitch + cam.vpitch * dt));
        const fr = Math.exp(-dt * 4.5); cam.vyaw *= fr; cam.vpitch *= fr;
      }
      cam.yaw += (cam.tyaw - cam.yaw) * damp;
      cam.pitch += (cam.tpitch - cam.pitch) * damp;
      cam.dist += (cam.tdist - cam.dist) * damp;
      perturbVal += ((perturbOn ? 1.0 : 0.0) - perturbVal) * (1.0 - Math.exp(-dt * 6.0));

      const ex = Math.sin(cam.yaw) * Math.cos(cam.pitch) * cam.dist;
      const ey = Math.sin(cam.pitch) * cam.dist;
      const ez = Math.cos(cam.yaw) * Math.cos(cam.pitch) * cam.dist;
      const fl = Math.hypot(ex, ey, ez) || 1;
      const fwd = [-ex / fl, -ey / fl, -ez / fl];
      let rx = -fwd[2], ry = 0, rz = fwd[0];
      const rl = Math.hypot(rx, ry, rz) || 1; rx /= rl; rz /= rl;
      const up = [ry * fwd[2] - rz * fwd[1], rz * fwd[0] - rx * fwd[2], rx * fwd[1] - ry * fwd[0]];

      mat4Perspective(projM, 0.82, fbW / Math.max(1, fbH), 0.05, 40.0);
      mat4LookAt(viewM, [ex, ey, ez], [0, 0, 0], [0, 1, 0]);
      mat4Mul(vpM, projM, viewM);

      const tSec = ts * 0.001, dpr = Math.min(window.devicePixelRatio || 1, 1.5);

      gl.bindFramebuffer(gl.FRAMEBUFFER, fboScene);
      gl.viewport(0, 0, fbW, fbH);
      gl.disable(gl.DEPTH_TEST); gl.disable(gl.BLEND);

      gl.useProgram(pMath); gl.bindVertexArray(vaoQuad);
      gl.uniform2f(gl.getUniformLocation(pMath, 'uRes'), fbW, fbH);
      gl.uniform2f(gl.getUniformLocation(pMath, 'uPtr'), ptrX, ptrY);
      gl.uniform3f(gl.getUniformLocation(pMath, 'uCamPos'), ex, ey, ez);
      gl.uniform3fv(gl.getUniformLocation(pMath, 'uCamFwd'), fwd);
      gl.uniform3f(gl.getUniformLocation(pMath, 'uCamRight'), rx, ry, rz);
      gl.uniform3fv(gl.getUniformLocation(pMath, 'uCamUp'), up);
      gl.uniform3fv(gl.getUniformLocation(pMath, 'uColA'), pal.a);
      gl.uniform3fv(gl.getUniformLocation(pMath, 'uColB'), pal.b);
      gl.uniform3fv(gl.getUniformLocation(pMath, 'uCore'), pal.core);
      gl.uniform1f(gl.getUniformLocation(pMath, 'uTime'), tSec);
      gl.uniform1f(gl.getUniformLocation(pMath, 'uSeed'), h % 9973);
      gl.uniform1f(gl.getUniformLocation(pMath, 'uPerturb'), perturbVal);
      gl.uniform1f(gl.getUniformLocation(pMath, 'uModeL'), modeL);
      gl.uniform1f(gl.getUniformLocation(pMath, 'uModeM'), modeM);
      gl.uniform1f(gl.getUniformLocation(pMath, 'uEntropy'), entropy);
      gl.uniform1i(gl.getUniformLocation(pMath, 'uModel'), activeModel);
      gl.drawArrays(gl.TRIANGLES, 0, 3);

      gl.enable(gl.BLEND); gl.blendFunc(gl.ONE, gl.ONE);
      gl.useProgram(pDust); gl.bindVertexArray(vaoDust);
      gl.uniformMatrix4fv(gl.getUniformLocation(pDust, 'uVP'), false, vpM);
      gl.uniform1f(gl.getUniformLocation(pDust, 'uTime'), tSec);
      gl.uniform1f(gl.getUniformLocation(pDust, 'uDpr'), dpr);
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
        gl.uniform2f(uDir, (1.0 + pass * 0.75) / bw, 0.0); gl.drawArrays(gl.TRIANGLES, 0, 3);
        gl.bindFramebuffer(gl.FRAMEBUFFER, fboA); gl.bindTexture(gl.TEXTURE_2D, texB);
        gl.uniform2f(uDir, 0.0, (1.0 + pass * 0.75) / bh); gl.drawArrays(gl.TRIANGLES, 0, 3);
      }

      gl.bindFramebuffer(gl.FRAMEBUFFER, null); gl.viewport(0, 0, fbW, fbH);
      gl.useProgram(pComp);
      gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, texScene); gl.uniform1i(gl.getUniformLocation(pComp, 'uScene'), 0);
      gl.activeTexture(gl.TEXTURE1); gl.bindTexture(gl.TEXTURE_2D, texA); gl.uniform1i(gl.getUniformLocation(pComp, 'uBloom'), 1);
      gl.drawArrays(gl.TRIANGLES, 0, 3);

      telem.textContent = MODELS[activeModel].label.toUpperCase() + ' · ' + Math.round(fpsSmooth) + ' FPS';
    }

    resize();
    requestAnimationFrame(frame);
    return { setModel: (id) => { activeModel = id; syncDock(); }, toggleFs };
  }

  window.TarskiViz = { mount, classifyLean, validateSpec };
})();
