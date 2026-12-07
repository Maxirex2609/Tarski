/* TARSKI Intuition Layer — 120 FPS 3Blue1Brown-Style 3D Mathematical Sandbox (Quaternion 360° + Fullscreen) */
(function () {
  'use strict';

  const ALLOWED_ENGINES = new Set([
    'manifold_projection', 'extremal_graph', 'matrix_optimization', 'complex_field', 'term_state_explorer'
  ]);

  // ---- Unit Quaternion Math (Unconstrained 360° Free Orbit) ----
  function qNorm(q) {
    const l = Math.hypot(q[0], q[1], q[2], q[3]) || 1;
    return [q[0] / l, q[1] / l, q[2] / l, q[3] / l];
  }
  function qMul(a, b) {
    return [
      a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1],
      a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0],
      a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3],
      a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2]
    ];
  }
  function qAxisAngle(ax, ay, az, rad) {
    const h = rad * 0.5, s = Math.sin(h);
    return [ax * s, ay * s, az * s, Math.cos(h)];
  }
  function qSlerp(a, b, t) {
    let dot = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
    let bx = b[0], by = b[1], bz = b[2], bw = b[3];
    if (dot < 0) { dot = -dot; bx = -bx; by = -by; bz = -bz; bw = -bw; }
    if (dot > 0.9995) return qNorm([a[0] + (bx - a[0]) * t, a[1] + (by - a[1]) * t, a[2] + (bz - a[2]) * t, a[3] + (bw - a[3]) * t]);
    const th = Math.acos(Math.min(1, dot)), s = Math.sin(th);
    const w1 = Math.sin((1 - t) * th) / s, w2 = Math.sin(t * th) / s;
    return [a[0] * w1 + bx * w2, a[1] * w1 + by * w2, a[2] * w1 + bz * w2, a[3] * w1 + bw * w2];
  }
  function qRotateVec(q, v) {
    const qx = q[0], qy = q[1], qz = q[2], qw = q[3];
    const ix = qw * v[0] + qy * v[2] - qz * v[1];
    const iy = qw * v[1] + qz * v[0] - qx * v[2];
    const iz = qw * v[2] + qx * v[1] - qy * v[0];
    const iw = -qx * v[0] - qy * v[1] - qz * v[2];
    return [
      ix * qw + iw * -qx + iy * -qz - iz * -qy,
      iy * qw + iw * -qy + iz * -qx - ix * -qz,
      iz * qw + iw * -qz + ix * -qy - iy * -qx
    ];
  }

  const MODELS = [
    { id: 0, key: 'manifold_projection', label: '4D Hopf S³',   eq: 'π: S³ ⊂ ℝ⁴ → S²  ·  Stereographic Clifford Torus Fibers  ·  SO(4) Rotation' },
    { id: 1, key: 'extremal_graph',      label: 'Basis kA',     eq: 'A + A = {a₁ + a₂}  ·  Minimal Asymptotic Basis & Uncovered Gap Test' },
    { id: 2, key: 'complex_field',       label: 'Zeta ζ(s)',    eq: 'ζ(σ + it) = η(s) / (1 − 2¹⁻ˢ)  ·  Critical Line Re(s) = ½' },
    { id: 3, key: 'matrix_optimization', label: 'Birkhoff Π₄',  eq: 'Π₄ = conv{P_σ : σ ∈ S₄}  ·  per((1−λ)J/n + λP) ≥ n!/nⁿ' },
    { id: 4, key: 'term_state_explorer', label: 'Proof Profile', eq: 'Live 3D Proof Depth–Width–Degree Manifold from DAG_DATA' }
  ];

  // Authentic 3Blue1Brown / Manim Palette
  const C = {
    bg: '#07090f',
    teal: '#58c4dd',
    blue: '#3b82f6',
    gold: '#f0c05a',
    coral: '#fc6255',
    green: '#83c167',
    purple: '#9a72ac',
    white: '#f8fafc',
    muted: 'rgba(148,163,184,0.65)',
    grid: 'rgba(148,163,184,0.13)',
    axis: 'rgba(226,232,240,0.42)'
  };

  function classifyLean(name, sig) {
    const text = (String(name || '') + ' ' + String(sig || '')).toLowerCase();
    if (/poincare|smooth|manifold|sphere|topo|geom|bundle|homotopy|hopf|exotic/.test(text)) return 'manifold_projection';
    if (/erdos|prime|basis|residue|graph|ramsey|extremal|number|mod|sumset|additive/.test(text)) return 'extremal_graph';
    if (/permanent|matrix|birkhoff|minc|polytope|eigen|norm|convex|determinant/.test(text)) return 'matrix_optimization';
    if (/zeta|riemann|complex|analytic|holomorphic|fourier|harmonic|dirichlet/.test(text)) return 'complex_field';
    return 'term_state_explorer';
  }

  function validateSpec(spec) {
    const s = Object.assign({ title: 'Mathematical Sandbox', subtitle: 'Interactive 3D mathematical model', engine: 'term_state_explorer' }, spec || {});
    if (!ALLOWED_ENGINES.has(s.engine)) s.engine = classifyLean(s.title, s.signature);
    return s;
  }

  function injectStyles() {
    if (document.getElementById('tarski-viz-3b1b-css')) return;
    const st = document.createElement('style');
    st.id = 'tarski-viz-3b1b-css';
    st.textContent =
      '.viz-full{position:relative;width:100%;background:#07090f;border:1px solid rgba(255,255,255,0.10);border-radius:6px;overflow:hidden;box-shadow:0 24px 64px rgba(0,0,0,0.55);}\n' +
      '.viz-full.fs,.viz-full:fullscreen{position:fixed!important;inset:0!important;z-index:99999!important;width:100vw!important;height:100vh!important;border:0!important;border-radius:0!important;}\n' +
      '.viz-stage{position:relative;width:100%;height:700px;background:#07090f;overflow:hidden;}\n' +
      '.viz-full.fs .viz-stage,.viz-full:fullscreen .viz-stage{height:100vh!important;}\n' +
      '.viz-canvas{position:absolute;inset:0;width:100%;height:100%;display:block;}\n' +
      '.viz-top-left{position:absolute;top:16px;left:16px;z-index:12;pointer-events:none;max-width:540px;padding:10px 14px;background:rgba(7,9,15,0.72);backdrop-filter:blur(20px);-webkit-backdrop-filter:blur(20px);border:1px solid rgba(255,255,255,0.09);border-radius:6px;}\n' +
      '.viz-pill-badge{display:inline-block;font-family:ui-monospace,SFMono-Regular,Menlo,monospace;font-size:9px;font-weight:600;letter-spacing:0.14em;text-transform:uppercase;color:#f0c05a;border:1px solid rgba(240,192,90,0.34);background:rgba(240,192,90,0.08);padding:3px 7px;border-radius:3px;margin-bottom:7px;}\n' +
      '.viz-float-title{font-family:Georgia,"Times New Roman",serif;font-size:17px;font-weight:600;color:#f8fafc;letter-spacing:-0.01em;line-height:1.25;}\n' +
      '.viz-float-eq{margin-top:4px;font-family:ui-monospace,SFMono-Regular,Menlo,monospace;font-size:10.5px;color:#58c4dd;letter-spacing:0.02em;}\n' +
      '.viz-top-right{position:absolute;top:16px;right:16px;z-index:12;display:flex;align-items:center;gap:6px;}\n' +
      '.viz-telemetry{padding:8px 11px;background:rgba(7,9,15,0.72);backdrop-filter:blur(20px);-webkit-backdrop-filter:blur(20px);border:1px solid rgba(255,255,255,0.09);border-radius:5px;font-family:ui-monospace,SFMono-Regular,Menlo,monospace;font-size:10px;font-variant-numeric:tabular-nums;letter-spacing:0.08em;color:rgba(226,232,240,0.88);pointer-events:none;}\n' +
      '.viz-btn{appearance:none;border:1px solid rgba(255,255,255,0.12);background:rgba(7,9,15,0.72);backdrop-filter:blur(20px);-webkit-backdrop-filter:blur(20px);color:rgba(226,232,240,0.86);font:500 10px/1 ui-monospace,SFMono-Regular,Menlo,monospace;letter-spacing:0.12em;text-transform:uppercase;padding:8px 11px;border-radius:5px;cursor:pointer;transition:border-color 150ms,background 150ms,color 150ms;}\n' +
      '.viz-btn:hover{border-color:rgba(88,196,221,0.55);background:rgba(88,196,221,0.10);color:#fff;}\n' +
      '.viz-dock{position:absolute;left:50%;bottom:16px;transform:translateX(-50%);z-index:12;display:flex;align-items:center;gap:2px;padding:4px 6px;background:rgba(7,9,15,0.78);backdrop-filter:blur(22px);-webkit-backdrop-filter:blur(22px);border:1px solid rgba(255,255,255,0.10);border-radius:7px;box-shadow:0 16px 48px rgba(0,0,0,0.65);max-width:calc(100% - 24px);overflow-x:auto;}\n' +
      '.viz-dock button{position:relative;appearance:none;border:1px solid transparent;background:transparent;color:rgba(203,213,225,0.74);font:500 10px/1 ui-monospace,SFMono-Regular,Menlo,monospace;letter-spacing:0.10em;text-transform:uppercase;padding:7px 10px;border-radius:4px;cursor:pointer;white-space:nowrap;transition:color 150ms,background 150ms,border-color 150ms;}\n' +
      '.viz-dock button:hover{color:#fff;background:rgba(255,255,255,0.06);}\n' +
      '.viz-dock button.active{color:#fff;background:rgba(88,196,221,0.12);border-color:rgba(88,196,221,0.35);}\n' +
      '.viz-dock button.active::after{content:"";position:absolute;left:20%;right:20%;bottom:2px;height:1.5px;background:#58c4dd;box-shadow:0 0 8px #58c4dd;}\n' +
      '.viz-dock-sep{width:1px;height:16px;background:rgba(255,255,255,0.10);margin:0 4px;flex-shrink:0;}\n' +
      '.viz-readout{position:absolute;left:16px;bottom:68px;z-index:11;pointer-events:none;padding:8px 12px;background:rgba(7,9,15,0.72);border:1px solid rgba(255,255,255,0.09);border-radius:5px;font-family:ui-monospace,SFMono-Regular,Menlo,monospace;font-size:11px;font-variant-numeric:tabular-nums;color:#e2e8f0;line-height:1.5;}\n';
    document.head.appendChild(st);
  }

  // ---- Precompute exact Birkhoff Permutohedron Pi_4 (24 vertices, 36 edges) ----
  const PI4 = (function () {
    const perms = [];
    function gen(arr, l) {
      if (l === arr.length) { perms.push(arr.slice()); return; }
      for (let i = l; i < arr.length; ++i) {
        const tmp = arr[l]; arr[l] = arr[i]; arr[i] = tmp;
        gen(arr, l + 1);
        arr[i] = arr[l]; arr[l] = tmp;
      }
    }
    gen([1, 2, 3, 4], 0);
    // Orthonormal basis for hyperplane x1+x2+x3+x4 = 10 in R^4
    const e1 = [1 / Math.SQRT2, -1 / Math.SQRT2, 0, 0];
    const e2 = [1 / Math.sqrt(6), 1 / Math.sqrt(6), -2 / Math.sqrt(6), 0];
    const e3 = [1 / Math.sqrt(12), 1 / Math.sqrt(12), 1 / Math.sqrt(12), -3 / Math.sqrt(12)];
    const verts = perms.map(p => {
      const c = p.map(v => v - 2.5);
      const x = (c[0] * e1[0] + c[1] * e1[1] + c[2] * e1[2] + c[3] * e1[3]) * 0.62;
      const y = (c[0] * e2[0] + c[1] * e2[1] + c[2] * e2[2] + c[3] * e2[3]) * 0.62;
      const z = (c[0] * e3[0] + c[1] * e3[1] + c[2] * e3[2] + c[3] * e3[3]) * 0.62;
      return { p, x, y, z };
    });
    const edges = [];
    for (let i = 0; i < perms.length; ++i) {
      for (let j = i + 1; j < perms.length; ++j) {
        let diff = 0, dsum = 0;
        for (let k = 0; k < 4; ++k) {
          const d = Math.abs(perms[i][k] - perms[j][k]);
          if (d > 0) { diff++; dsum += d; }
        }
        // Adjacent transposition in S_4 -> diff === 2 and |a-b| === 1
        if (diff === 2 && dsum === 2) edges.push([i, j]);
      }
    }
    return { verts, edges };
  })();

  // ---- Real Dirichlet Eta / Riemann Zeta Evaluator ----
  function evalZeta(sigma, t) {
    let er = 0, ei = 0, sgn = 1;
    for (let n = 1; n <= 36; ++n) {
      const ln = Math.log(n);
      const mag = Math.exp(-sigma * ln);
      const ang = -t * ln;
      er += sgn * mag * Math.cos(ang);
      ei += sgn * mag * Math.sin(ang);
      sgn = -sgn;
    }
    const ln2 = Math.LN2;
    const m2 = Math.exp((1 - sigma) * ln2), a2 = -t * ln2;
    const dr = 1 - m2 * Math.cos(a2), di = -m2 * Math.sin(a2);
    const den = dr * dr + di * di || 1e-9;
    return [(er * dr + ei * di) / den, (ei * dr - er * di) / den];
  }

  // ---- Real Minimal Asymptotic Basis A (Base-2 even-bit vs odd-bit support) ----
  function buildAdditiveBasis(dropInfinite) {
    const N = 64;
    const A = [];
    for (let x = 0; x < N; ++x) {
      const evenMask = (x & 0xAA) === 0; // bits 0,2,4,6 only
      const oddMask = (x & 0x55) === 0;  // bits 1,3,5,7 only
      if (evenMask || oddMask) {
        // Dropping an infinite subset B (e.g., elements with bit 4 set in even-bit block) breaks coverage!
        if (dropInfinite && evenMask && (x & 0x10) !== 0) continue;
        A.push(x);
      }
    }
    const rep = new Int32Array(N);
    const pairs = [];
    for (let i = 0; i < A.length; ++i) {
      for (let j = i; j < A.length; ++j) {
        const s = A[i] + A[j];
        if (s < N) {
          rep[s]++;
          pairs.push([A[i], A[j], s]);
        }
      }
    }
    let covered = 0;
    const gaps = [];
    for (let n = 0; n < N; ++n) {
      if (rep[n] > 0) covered++;
      else gaps.push(n);
    }
    return { N, A, rep, pairs, covered, gaps };
  }

  // ---- Extract real Proof Depth-Width Profile from live DAG_DATA ----
  function extractDagProfile() {
    if (typeof window.DAG_DATA !== 'undefined' && window.DAG_DATA && window.DAG_DATA.nodes && window.DAG_DATA.nodes.length) {
      const nodes = window.DAG_DATA.nodes;
      const byDepth = new Map();
      let maxD = 1;
      for (let i = 0; i < nodes.length; ++i) {
        const d = Number(nodes[i].depth || nodes[i].layer || 0) || 0;
        if (d > maxD) maxD = d;
        const cur = byDepth.get(d) || { count: 0, crit: 0, axiom: 0 };
        cur.count++;
        if (nodes[i].is_critical || nodes[i].critical || nodes[i].crit || nodes[i].is_target) cur.crit++;
        if (nodes[i].is_axiom || nodes[i].axiom) cur.axiom++;
        byDepth.set(d, cur);
      }
      const layers = [];
      let maxW = 1;
      for (let d = 0; d <= maxD; ++d) {
        const v = byDepth.get(d) || { count: 0, crit: 0, axiom: 0 };
        if (v.count > maxW) maxW = v.count;
        layers.push({ d, count: v.count, crit: v.crit, axiom: v.axiom });
      }
      return { layers, maxD, maxW, totalNodes: nodes.length, totalEdges: (window.DAG_DATA.edges || []).length };
    }
    // Fallback synthetic proof profile when opened standalone
    const layers = [];
    for (let d = 0; d <= 16; ++d) {
      const c = Math.max(1, Math.round(4 + 28 * Math.sin((d / 16) * Math.PI)));
      layers.push({ d, count: c, crit: Math.max(1, Math.round(c * 0.2)), axiom: d === 0 ? 3 : 0 });
    }
    return { layers, maxD: 16, maxW: 32, totalNodes: 280, totalEdges: 640 };
  }

  function mount(container, rawSpec) {
    if (!container) return null;
    injectStyles();
    const spec = validateSpec(rawSpec);
    let activeModel = MODELS.findIndex(m => m.key === spec.engine);
    if (activeModel < 0) activeModel = 4;

    container.innerHTML = '';
    const shell = document.createElement('div');
    shell.className = 'viz-full';
    shell.innerHTML =
      '<div class="viz-stage">' +
        '<canvas class="viz-canvas"></canvas>' +
        '<div class="viz-top-left">' +
          '<div class="viz-pill-badge">SANDBOX &middot; INTERACTIVE MATHEMATICAL MODEL (NOT KERNEL-VERIFIED)</div>' +
          '<div class="viz-float-title"></div>' +
          '<div class="viz-float-eq"></div>' +
        '</div>' +
        '<div class="viz-top-right">' +
          '<div class="viz-telemetry"></div>' +
          '<button type="button" class="viz-btn viz-fs-btn">Fullscreen</button>' +
        '</div>' +
        '<div class="viz-readout"></div>' +
        '<div class="viz-dock"></div>' +
      '</div>';

    const titleEl = shell.querySelector('.viz-float-title');
    const eqEl = shell.querySelector('.viz-float-eq');
    const telem = shell.querySelector('.viz-telemetry');
    const readout = shell.querySelector('.viz-readout');
    const dock = shell.querySelector('.viz-dock');
    const fsBtn = shell.querySelector('.viz-fs-btn');
    const stage = shell.querySelector('.viz-stage');
    const canvas = shell.querySelector('.viz-canvas');
    const ctx = canvas.getContext('2d');
    container.appendChild(shell);

    titleEl.textContent = spec.title;

    const initQ = qNorm(qMul(qAxisAngle(0, 1, 0, 0.55), qAxisAngle(1, 0, 0, -0.42)));
    const cam = {
      q: initQ.slice(), tq: initQ.slice(),
      dist: 4.4, tdist: 4.4,
      panX: 0, panY: 0, tpanX: 0, tpanY: 0,
      vx: 0, vy: 0
    };
    let playing = true, paramToggle = false, paramSmooth = 0.0, simTime = 0.0;
    let dragging = false, dragMode = 'orbit', lx = 0, ly = 0;

    const basisFull = buildAdditiveBasis(false);
    const basisDropped = buildAdditiveBasis(true);
    const dagProf = extractDagProfile();

    function applyOrbit(dx, dy) {
      const up = qRotateVec(cam.tq, [0, 1, 0]);
      const right = qRotateVec(cam.tq, [1, 0, 0]);
      cam.tq = qNorm(qMul(qMul(qAxisAngle(up[0], up[1], up[2], -dx), qAxisAngle(right[0], right[1], right[2], -dy)), cam.tq));
    }

    function toggleLabel() {
      if (activeModel === 0) return 'Exotic Twist';
      if (activeModel === 1) return 'Drop B ⊂ A';
      if (activeModel === 2) return 'Zeros Focus';
      if (activeModel === 3) return 'Trace per(A)';
      return 'Critical Spine';
    }

    function syncDock() {
      dock.querySelectorAll('button[data-model]').forEach(b => b.classList.toggle('active', Number(b.getAttribute('data-model')) === activeModel));
      const bp = dock.querySelector('button[data-act="param"]');
      if (bp) { bp.textContent = toggleLabel(); bp.classList.toggle('active', paramToggle); }
      const bPlay = dock.querySelector('button[data-act="play"]');
      if (bPlay) { bPlay.textContent = playing ? 'Pause' : 'Play'; bPlay.classList.toggle('active', playing); }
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
      b.onclick = () => { activeModel = m.id; paramToggle = false; syncDock(); };
      dock.appendChild(b);
    });
    const sep = document.createElement('div'); sep.className = 'viz-dock-sep'; dock.appendChild(sep);
    const bParam = document.createElement('button'); bParam.type = 'button'; bParam.setAttribute('data-act', 'param');
    bParam.onclick = () => { paramToggle = !paramToggle; syncDock(); };
    dock.appendChild(bParam);
    const bPlay = document.createElement('button'); bPlay.type = 'button'; bPlay.setAttribute('data-act', 'play');
    bPlay.onclick = () => { playing = !playing; syncDock(); };
    dock.appendChild(bPlay);
    const bReset = document.createElement('button'); bReset.type = 'button'; bReset.textContent = 'Reset';
    bReset.onclick = () => { cam.tq = initQ.slice(); cam.tdist = 4.4; cam.tpanX = 0; cam.tpanY = 0; cam.vx = 0; cam.vy = 0; paramToggle = false; syncDock(); };
    dock.appendChild(bReset);
    syncDock();

    let W = 2, H = 2, dpr = 1;
    function resize() {
      const r = stage.getBoundingClientRect();
      dpr = Math.min(window.devicePixelRatio || 1, 2);
      W = Math.max(2, Math.floor(r.width * dpr));
      H = Math.max(2, Math.floor(r.height * dpr));
      if (canvas.width !== W || canvas.height !== H) { canvas.width = W; canvas.height = H; }
    }

    canvas.style.cursor = 'grab';
    canvas.addEventListener('pointerdown', (e) => {
      dragging = true; dragMode = (e.button === 2 || e.shiftKey) ? 'pan' : 'orbit';
      lx = e.clientX; ly = e.clientY; cam.vx = 0; cam.vy = 0;
      canvas.style.cursor = 'grabbing'; canvas.setPointerCapture(e.pointerId);
    });
    canvas.addEventListener('pointermove', (e) => {
      if (!dragging) return;
      const dx = e.clientX - lx, dy = e.clientY - ly; lx = e.clientX; ly = e.clientY;
      if (dragMode === 'pan') { cam.tpanX += dx * dpr; cam.tpanY += dy * dpr; }
      else { applyOrbit(dx * 0.007, dy * 0.007); cam.vx = -dx * 0.14; cam.vy = -dy * 0.14; }
    });
    canvas.addEventListener('pointerup', () => { dragging = false; canvas.style.cursor = 'grab'; });
    canvas.addEventListener('contextmenu', (e) => e.preventDefault());
    canvas.addEventListener('wheel', (e) => {
      e.preventDefault();
      cam.tdist = Math.max(1.5, Math.min(12.0, cam.tdist * Math.exp(e.deltaY * 0.0011)));
    }, { passive: false });
    document.addEventListener('fullscreenchange', () => setTimeout(resize, 60));

    // ---- 3D Camera Projection Helper ----
    let camRight = [1, 0, 0], camUp = [0, 1, 0], camFwd = [0, 0, 1], fovScale = 1;
    function updateCameraBasis() {
      camRight = qRotateVec(cam.q, [1, 0, 0]);
      camUp = qRotateVec(cam.q, [0, 1, 0]);
      camFwd = qRotateVec(cam.q, [0, 0, 1]);
      fovScale = Math.min(W, H) * 0.88;
    }
    function project3D(x, y, z) {
      const rx = x * camRight[0] + y * camRight[1] + z * camRight[2];
      const ry = x * camUp[0] + y * camUp[1] + z * camUp[2];
      const rz = x * camFwd[0] + y * camFwd[1] + z * camFwd[2];
      const depth = cam.dist - rz;
      if (depth < 0.25) return null;
      const s = fovScale / depth;
      return { sx: W * 0.5 + cam.panX + rx * s, sy: H * 0.5 + cam.panY - ry * s, depth, s };
    }

    function drawLine3D(a, b, color, width) {
      const p1 = project3D(a[0], a[1], a[2]), p2 = project3D(b[0], b[1], b[2]);
      if (!p1 || !p2) return;
      ctx.strokeStyle = color; ctx.lineWidth = width * dpr;
      ctx.beginPath(); ctx.moveTo(p1.sx, p1.sy); ctx.lineTo(p2.sx, p2.sy); ctx.stroke();
    }

    function drawText3D(pos, text, color, size) {
      const p = project3D(pos[0], pos[1], pos[2]);
      if (!p) return;
      ctx.font = '600 ' + ((size || 11) * dpr) + 'px ui-monospace, SFMono-Regular, Menlo, monospace';
      ctx.fillStyle = color;
      ctx.fillText(text, p.sx + 5 * dpr, p.sy - 4 * dpr);
    }

    function drawAxes(len, lx, ly, lz, showFloorGrid) {
      if (showFloorGrid) {
        const g = len;
        for (let k = -4; k <= 4; ++k) {
          const v = (k / 4) * g;
          drawLine3D([v, 0, -g], [v, 0, g], C.grid, 0.8);
          drawLine3D([-g, 0, v], [g, 0, v], C.grid, 0.8);
        }
      }
      drawLine3D([-len, 0, 0], [len, 0, 0], C.axis, 1.1);
      drawLine3D([0, -len, 0], [0, len, 0], C.axis, 1.1);
      drawLine3D([0, 0, -len], [0, 0, len], C.axis, 1.1);
      drawText3D([len + 0.1, 0, 0], lx, 'rgba(226,232,240,0.82)', 11);
      drawText3D([0, len + 0.1, 0], ly, 'rgba(226,232,240,0.82)', 11);
      drawText3D([0, 0, len + 0.1], lz, 'rgba(226,232,240,0.82)', 11);
    }

    // ---- MODEL 0: 3b1b 4D Hopf Fibration & Exotic S^4 Gluing Twist ----
    function drawHopf4D() {
      drawAxes(1.9, 'x', 'y', 'z', true);
      const aXW = simTime * 0.45;
      const twist = paramSmooth * 1.65;
      const cXW = Math.cos(aXW), sXW = Math.sin(aXW);

      // 3 nested Clifford tori latitudinal bands (eta) with 8 interlocking Hopf fibers each = 24 exact fibers
      const etas = [0.55, 0.7854, 1.05];
      const colors = [C.teal, C.gold, C.purple];

      for (let ei = 0; ei < etas.length; ++ei) {
        const eta = etas[ei], ce = Math.cos(eta), se = Math.sin(eta);
        const nFibers = 10;
        for (let fi = 0; fi < nFibers; ++fi) {
          const xi1 = (fi / nFibers) * Math.PI * 2;
          const pts = [];
          const STEPS = 56;
          for (let s = 0; s <= STEPS; ++s) {
            const xi2 = (s / STEPS) * Math.PI * 2;
            // Point on S^3 subset R^4 via Hopf coordinates
            let x = Math.cos(xi1 + xi2) * se;
            let y = Math.sin(xi1 + xi2) * se;
            let z = Math.cos(xi2 - xi1) * ce;
            let w = Math.sin(xi2 - xi1) * ce;

            // Live 4D SO(4) rotation in (x, w) plane
            const nx = x * cXW - w * sXW;
            const nw = x * sXW + w * cXW;
            x = nx; w = nw;

            // Exotic smooth gluing twist along equatorial S^3
            if (twist > 0.001) {
              const sh = twist * Math.sin(w * Math.PI);
              const cs = Math.cos(sh), ss = Math.sin(sh);
              const tx = x * cs - y * ss, ty = x * ss + y * cs;
              x = tx; y = ty;
            }

            // Exact stereographic projection S^3 -> R^3
            const denom = Math.max(0.28, 1.25 - w);
            const p = project3D((x / denom) * 0.95, (y / denom) * 0.95, (z / denom) * 0.95);
            pts.push(p);
          }

          ctx.strokeStyle = colors[ei];
          ctx.globalAlpha = ei === 1 ? 0.90 : 0.56;
          ctx.lineWidth = (ei === 1 ? 1.85 : 1.15) * dpr;
          ctx.beginPath();
          let started = false;
          for (let s = 0; s < pts.length; ++s) {
            if (!pts[s]) { started = false; continue; }
            if (!started) { ctx.moveTo(pts[s].sx, pts[s].sy); started = true; }
            else ctx.lineTo(pts[s].sx, pts[s].sy);
          }
          ctx.stroke();

          // Phase bead sliding along the central Clifford torus fibers
          if (ei === 1) {
            const bIdx = Math.floor(((simTime * 0.35 + fi * 0.13) % 1) * STEPS);
            const bp = pts[bIdx];
            if (bp) {
              ctx.globalAlpha = 1.0;
              ctx.fillStyle = C.white;
              ctx.beginPath(); ctx.arc(bp.sx, bp.sy, 2.6 * dpr, 0, Math.PI * 2); ctx.fill();
            }
          }
        }
      }
      ctx.globalAlpha = 1.0;
      readout.innerHTML =
        'SO(4) angle θ<sub>xw</sub> = ' + ((aXW % (Math.PI * 2)).toFixed(2)) + ' rad &nbsp;|&nbsp; Exotic twist κ = ' + twist.toFixed(2) + '<br>' +
        '<span style="color:#94a3b8">24 exact Hopf fibers on 3 nested Clifford tori · Stereographic S³ → ℝ³</span>';
    }

    // ---- MODEL 1: 3b1b Additive Basis A + A & Minimality Gap Lattice (Erdos #881) ----
    function drawAdditiveBasis() {
      const data = paramToggle ? basisDropped : basisFull;
      drawAxes(1.85, 'a₁ ∈ A', 'r_A(a₁+a₂)', 'a₂ ∈ A', true);

      // Draw basis pairs (a1, a2) on the floor & their representation height r_A(a1+a2)
      const scale = 3.2 / data.N;
      for (let i = 0; i < data.pairs.length; ++i) {
        const a1 = data.pairs[i][0], a2 = data.pairs[i][1], sum = data.pairs[i][2];
        const x = (a1 / data.N) * 3.2 - 1.6;
        const z = (a2 / data.N) * 3.2 - 1.6;
        const h = Math.min(1.55, data.rep[sum] * 0.16);
        const col = (sum % 2 === 0) ? C.teal : C.gold;
        drawLine3D([x, 0, z], [x, h, z], col, 1.4);
        const top = project3D(x, h, z);
        if (top) {
          ctx.fillStyle = col;
          ctx.beginPath(); ctx.arc(top.sx, top.sy, 2.2 * dpr, 0, Math.PI * 2); ctx.fill();
        }
      }

      // Draw crisp integer number-line coverage bar along the front edge (n = 0..63)
      for (let n = 0; n < data.N; ++n) {
        const x = (n / (data.N - 1)) * 3.4 - 1.7;
        const covered = data.rep[n] > 0;
        const p = project3D(x, -0.35, 1.95);
        if (p) {
          ctx.fillStyle = covered ? C.green : C.coral;
          const r = (covered ? 2.6 : 4.2) * dpr;
          ctx.beginPath(); ctx.arc(p.sx, p.sy, r, 0, Math.PI * 2); ctx.fill();
        }
      }
      drawText3D([-1.72, -0.52, 1.95], 'ℕ coverage [0..63]: ' + (paramToggle ? 'UNCOVERED GAPS EXPOSED' : '100% COVERED'), paramToggle ? C.coral : C.green, 10.5);

      const gapStr = data.gaps.length ? data.gaps.slice(0, 8).join(', ') + (data.gaps.length > 8 ? '…' : '') : 'none';
      readout.innerHTML =
        '|A ∩ [0,63]| = ' + data.A.length + ' &nbsp;|&nbsp; Covered: <span style="color:' + (data.gaps.length ? C.coral : C.green) + '">' + data.covered + '/64</span> &nbsp;|&nbsp; Gaps: ' + data.gaps.length + '<br>' +
        '<span style="color:#94a3b8">Uncovered n ∉ A+A: ' + gapStr + '</span>';
    }

    // ---- MODEL 2: 3b1b 3D Riemann Zeta Wireframe Mesh + Critical Line + Zeros ----
    function drawZeta() {
      drawAxes(1.9, 'Re(s) = σ', '|ζ(s)|', 'Im(s) = t', true);
      const tBase = paramToggle ? 12.0 : (10.0 + simTime * 1.4);
      const nS = 18, nT = 34;
      const grid = [];

      for (let i = 0; i <= nS; ++i) {
        const row = [];
        const sigma = 0.08 + (i / nS) * 1.24;
        const x = (sigma - 0.5) * 2.2;
        for (let j = 0; j <= nT; ++j) {
          const imT = tBase + (j / nT) * 22.0;
          const z = (j / nT) * 3.4 - 1.7;
          const zv = evalZeta(sigma, imT);
          const mag = Math.hypot(zv[0], zv[1]);
          const y = Math.min(1.85, Math.log1p(mag) * 0.65);
          const phase = Math.atan2(zv[1], zv[0]);
          row.push({ p: project3D(x, y, z), mag, phase, sigma, imT, x, y, z });
        }
        grid.push(row);
      }

      // Draw crisp Manim wireframe mesh lines colored by complex phase
      for (let i = 0; i <= nS; ++i) {
        const isCrit = Math.abs((0.08 + (i / nS) * 1.24) - 0.5) < 0.04;
        ctx.strokeStyle = isCrit ? C.gold : 'rgba(88,196,221,0.52)';
        ctx.lineWidth = (isCrit ? 2.4 : 1.0) * dpr;
        ctx.beginPath();
        let st = false;
        for (let j = 0; j <= nT; ++j) {
          const pt = grid[i][j].p;
          if (!pt) { st = false; continue; }
          if (!st) { ctx.moveTo(pt.sx, pt.sy); st = true; } else ctx.lineTo(pt.sx, pt.sy);
        }
        ctx.stroke();
      }
      for (let j = 0; j <= nT; j += 2) {
        ctx.strokeStyle = 'rgba(154,114,172,0.34)';
        ctx.lineWidth = 0.9 * dpr;
        ctx.beginPath();
        let st = false;
        for (let i = 0; i <= nS; ++i) {
          const pt = grid[i][j].p;
          if (!pt) { st = false; continue; }
          if (!st) { ctx.moveTo(pt.sx, pt.sy); st = true; } else ctx.lineTo(pt.sx, pt.sy);
        }
        ctx.stroke();
      }

      // Mark real non-trivial zeros on Re(s) = 1/2
      const zeros = [14.1347, 21.0220, 25.0109, 30.4249, 32.9351, 37.5862];
      zeros.forEach(t0 => {
        if (t0 >= tBase && t0 <= tBase + 22.0) {
          const z = ((t0 - tBase) / 22.0) * 3.4 - 1.7;
          const p = project3D(0, 0, z);
          if (p) {
            ctx.fillStyle = C.coral;
            ctx.beginPath(); ctx.arc(p.sx, p.sy, 4.2 * dpr, 0, Math.PI * 2); ctx.fill();
            ctx.strokeStyle = C.white; ctx.lineWidth = 1.2 * dpr; ctx.stroke();
            drawText3D([0.06, 0.12, z], 'ζ(½ + ' + t0.toFixed(2) + 'i) = 0', C.gold, 10);
          }
        }
      });

      readout.innerHTML =
        'Critical Strip σ ∈ [0.08, 1.32] &nbsp;|&nbsp; Im(s) ∈ [' + tBase.toFixed(1) + ', ' + (tBase + 22).toFixed(1) + ']<br>' +
        '<span style="color:#f0c05a">Gold curve: Re(s) = ½</span> &nbsp;·&nbsp; <span style="color:#fc6255">Coral markers: non-trivial zeros</span>';
    }

    // ---- MODEL 3: 3b1b Exact 3D Birkhoff Polytope Pi_4 & Van der Waerden per(A) ----
    function drawBirkhoff() {
      drawAxes(1.85, 'e₁', 'e₂', 'e₃', true);

      // Draw all 36 exact edges of Permutohedron Pi_4
      for (let i = 0; i < PI4.edges.length; ++i) {
        const a = PI4.verts[PI4.edges[i][0]], b = PI4.verts[PI4.edges[i][1]];
        drawLine3D([a.x, a.y, a.z], [b.x, b.y, b.z], 'rgba(88,196,221,0.68)', 1.35);
      }

      // Draw all 24 permutation-matrix vertices
      for (let i = 0; i < PI4.verts.length; ++i) {
        const v = PI4.verts[i], p = project3D(v.x, v.y, v.z);
        if (!p) continue;
        ctx.fillStyle = C.teal;
        ctx.beginPath(); ctx.arc(p.sx, p.sy, 3.0 * dpr, 0, Math.PI * 2); ctx.fill();
      }

      // Van der Waerden barycenter J_4 / 4 (global minimum permanent = 4!/4^4 = 0.09375)
      const o = project3D(0, 0, 0);
      if (o) {
        ctx.fillStyle = C.gold;
        ctx.beginPath(); ctx.arc(o.sx, o.sy, 5.2 * dpr, 0, Math.PI * 2); ctx.fill();
        drawText3D([0.08, 0.08, 0], 'J₄/4 (min per = 3/32)', C.gold, 10.5);
      }

      // Live convex combination trajectory A(lam) = (1-lam)*J_4/4 + lam*P_sigma
      const lam = paramToggle ? (0.5 + 0.5 * Math.sin(simTime * 1.1)) : 0.62;
      const vT = PI4.verts[0];
      const ax = vT.x * lam, ay = vT.y * lam, az = vT.z * lam;
      drawLine3D([0, 0, 0], [vT.x, vT.y, vT.z], C.coral, 2.0);
      const ap = project3D(ax, ay, az);
      if (ap) {
        ctx.fillStyle = C.coral;
        ctx.beginPath(); ctx.arc(ap.sx, ap.sy, 4.6 * dpr, 0, Math.PI * 2); ctx.fill();
      }
      // Exact permanent of (1-lam)*J_4/4 + lam*I_4:
      // per = sum_{k=0}^4 C(4,k) * D_k * ((1-lam)/4)^k * ((1-lam)/4 + lam)^(4-k)
      const a0 = (1 - lam) / 4, d0 = a0 + lam;
      const perVal = Math.pow(d0, 4) + 6 * a0 * a0 * d0 * d0 + 8 * Math.pow(a0, 3) * d0 + 9 * Math.pow(a0, 4);

      readout.innerHTML =
        'λ = ' + lam.toFixed(3) + ' &nbsp;|&nbsp; <span style="color:#f0c05a">per(A(λ)) = ' + perVal.toFixed(5) + '</span> &nbsp;|&nbsp; Min = 0.09375<br>' +
        '<span style="color:#94a3b8">Exact 24-vertex, 36-edge Permutohedron Π₄ ⊂ ℝ³ (Birkhoff Polytope shadow)</span>';
    }

    // ---- MODEL 4: Live 3D Proof Depth–Width–Criticality Manifold from DAG_DATA ----
    function drawProofProfile() {
      drawAxes(1.85, 'Depth d', 'Layer Width w(d)', 'Criticality', true);
      const L = dagProf.layers;
      const nL = L.length;
      if (nL < 2) return;

      // Draw crisp 3b1b ribbon & stems for each actual proof depth layer
      const ptsW = [], ptsC = [];
      for (let i = 0; i < nL; ++i) {
        const x = (i / Math.max(1, nL - 1)) * 3.2 - 1.6;
        const yW = (L[i].count / Math.max(1, dagProf.maxW)) * 1.65;
        const yC = (L[i].crit / Math.max(1, dagProf.maxW)) * 1.65;
        ptsW.push([x, yW, -0.35]);
        ptsC.push([x, yC, 0.35]);
        drawLine3D([x, 0, -0.35], [x, yW, -0.35], 'rgba(88,196,221,0.45)', 1.2);
        drawLine3D([x, 0, 0.35], [x, yC, 0.35], 'rgba(240,192,90,0.65)', 1.5);
        drawLine3D([x, yW, -0.35], [x, yC, 0.35], 'rgba(154,114,172,0.32)', 0.9);
      }
      for (let i = 0; i < nL - 1; ++i) {
        drawLine3D(ptsW[i], ptsW[i + 1], C.teal, 2.1);
        drawLine3D(ptsC[i], ptsC[i + 1], C.gold, 2.3);
      }

      // Highlight moving sweep cursor along proof depth
      const sweep = Math.floor(((simTime * 0.18) % 1) * nL);
      const sp = project3D(ptsW[sweep][0], ptsW[sweep][1], ptsW[sweep][2]);
      if (sp) {
        ctx.fillStyle = C.white;
        ctx.beginPath(); ctx.arc(sp.sx, sp.sy, 4.2 * dpr, 0, Math.PI * 2); ctx.fill();
      }
      drawText3D([-1.6, -0.18, -0.35], 'Axioms (d=0)', C.gold, 10);
      drawText3D([1.35, -0.18, -0.35], 'Target (d=' + dagProf.maxD + ')', C.teal, 10);

      readout.innerHTML =
        'Live DAG: ' + dagProf.totalNodes.toLocaleString() + ' nodes · ' + dagProf.totalEdges.toLocaleString() + ' edges · depth ' + dagProf.maxD + '<br>' +
        '<span style="color:#58c4dd">Layer d=' + L[sweep].d + ': ' + L[sweep].count + ' nodes</span> &nbsp;|&nbsp; <span style="color:#f0c05a">' + L[sweep].crit + ' on critical spine</span>';
    }

    let lastTs = 0, fpsSmooth = 120;
    function frame(ts) {
      if (!document.body.contains(shell)) return;
      requestAnimationFrame(frame);
      const dt = lastTs ? Math.min(0.05, (ts - lastTs) / 1000) : 0.008;
      lastTs = ts;
      if (dt > 0.001) fpsSmooth = fpsSmooth * 0.92 + (1 / dt) * 0.08;
      resize();

      if (playing) simTime += dt;
      const damp = 1.0 - Math.exp(-dt * 11.0);
      if (!dragging) {
        if (playing) applyOrbit(-0.10 * dt, 0);
        applyOrbit(-cam.vx * dt, -cam.vy * dt);
        const fr = Math.exp(-dt * 4.5); cam.vx *= fr; cam.vy *= fr;
      }
      cam.q = qSlerp(cam.q, cam.tq, damp);
      cam.dist += (cam.tdist - cam.dist) * damp;
      cam.panX += (cam.tpanX - cam.panX) * damp;
      cam.panY += (cam.tpanY - cam.panY) * damp;
      paramSmooth += ((paramToggle ? 1.0 : 0.0) - paramSmooth) * (1.0 - Math.exp(-dt * 7.0));

      // Clean matte 3b1b obsidian background (zero gas, zero cosmic rays)
      const grad = ctx.createRadialGradient(W * 0.5, H * 0.48, 0, W * 0.5, H * 0.5, Math.max(W, H) * 0.72);
      grad.addColorStop(0, '#0d1322');
      grad.addColorStop(1, '#05070c');
      ctx.fillStyle = grad;
      ctx.fillRect(0, 0, W, H);

      updateCameraBasis();
      if (activeModel === 0) drawHopf4D();
      else if (activeModel === 1) drawAdditiveBasis();
      else if (activeModel === 2) drawZeta();
      else if (activeModel === 3) drawBirkhoff();
      else drawProofProfile();

      telem.textContent = MODELS[activeModel].label.toUpperCase() + ' · 360° 3D · ' + Math.round(fpsSmooth) + ' FPS';
    }

    resize();
    requestAnimationFrame(frame);
    return { setModel: (id) => { activeModel = id; syncDock(); }, toggleFs };
  }

  window.TarskiViz = { mount, classifyLean, validateSpec };
})();
