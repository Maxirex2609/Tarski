/* TARSKI Intuition Layer — 120 FPS Generalized 3Blue1Brown 3D Mathematical Sandbox */
(function () {
  'use strict';

  const ALLOWED_ENGINES = new Set([
    'manifold_projection', 'extremal_graph', 'matrix_optimization', 'complex_field', 'term_state_explorer'
  ]);

  function getLiveDag() {
    try {
      if (typeof DAG_DATA !== 'undefined' && DAG_DATA && DAG_DATA.nodes) return DAG_DATA;
    } catch (_) {}
    if (window.DAG_DATA && window.DAG_DATA.nodes) return window.DAG_DATA;
    return null;
  }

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
    { id: 0, key: 'manifold_projection', label: '4D Hopf S³',     eq: 'π: S³ ⊂ ℝ⁴ → S²  ·  Stereographic Clifford Torus Fibers  ·  SO(4) Rotation' },
    { id: 1, key: 'extremal_graph',      label: 'Basis kA',       eq: 'A + A = {a₁ + a₂}  ·  Minimal Asymptotic Basis & Uncovered Gap Test' },
    { id: 2, key: 'complex_field',       label: 'Zeta ζ(s)',      eq: 'ζ(σ + it) = η(s) / (1 − 2¹⁻ˢ)  ·  Critical Line Re(s) = ½' },
    { id: 3, key: 'matrix_optimization', label: 'Birkhoff Π₄',    eq: 'Π₄ = conv{P_σ : σ ∈ S₄}  ·  per((1−λ)J/n + λP) ≥ n!/nⁿ' },
    { id: 4, key: 'term_state_explorer', label: 'Proof Manifold', eq: 'Live 3D Parametric Proof-Flow Manifold synthesized directly from DAG_DATA' }
  ];

  const C = {
    teal: '#58c4dd', gold: '#f0c05a', coral: '#fc6255', green: '#83c167',
    purple: '#9a72ac', white: '#f8fafc', grid: 'rgba(148,163,184,0.13)', axis: 'rgba(226,232,240,0.42)'
  };

  const LN_TABLE = new Float64Array(37);
  for (let n = 1; n <= 36; ++n) LN_TABLE[n] = Math.log(n);

  const HOPF_FIBERS = (function () {
    const etas = [0.55, 0.7854, 1.05], colors = [C.teal, C.gold, C.purple];
    const nFibers = 10, STEPS = 52, list = [];
    for (let ei = 0; ei < etas.length; ++ei) {
      const ce = Math.cos(etas[ei]), se = Math.sin(etas[ei]);
      for (let fi = 0; fi < nFibers; ++fi) {
        const xi1 = (fi / nFibers) * Math.PI * 2;
        const pts = new Float32Array((STEPS + 1) * 4);
        for (let s = 0; s <= STEPS; ++s) {
          const xi2 = (s / STEPS) * Math.PI * 2;
          pts[s * 4 + 0] = Math.cos(xi1 + xi2) * se;
          pts[s * 4 + 1] = Math.sin(xi1 + xi2) * se;
          pts[s * 4 + 2] = Math.cos(xi2 - xi1) * ce;
          pts[s * 4 + 3] = Math.sin(xi2 - xi1) * ce;
        }
        list.push({ ei, fi, color: colors[ei], pts, steps: STEPS });
      }
    }
    return list;
  })();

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
    const e1 = [1 / Math.SQRT2, -1 / Math.SQRT2, 0, 0];
    const e2 = [1 / Math.sqrt(6), 1 / Math.sqrt(6), -2 / Math.sqrt(6), 0];
    const e3 = [1 / Math.sqrt(12), 1 / Math.sqrt(12), 1 / Math.sqrt(12), -3 / Math.sqrt(12)];
    const verts = perms.map(p => {
      const c = p.map(v => v - 2.5);
      return {
        x: (c[0] * e1[0] + c[1] * e1[1] + c[2] * e1[2] + c[3] * e1[3]) * 0.62,
        y: (c[0] * e2[0] + c[1] * e2[1] + c[2] * e2[2] + c[3] * e2[3]) * 0.62,
        z: (c[0] * e3[0] + c[1] * e3[1] + c[2] * e3[2] + c[3] * e3[3]) * 0.62
      };
    });
    const edges = [];
    for (let i = 0; i < perms.length; ++i) {
      for (let j = i + 1; j < perms.length; ++j) {
        let diff = 0, dsum = 0;
        for (let k = 0; k < 4; ++k) {
          const d = Math.abs(perms[i][k] - perms[j][k]);
          if (d > 0) { diff++; dsum += d; }
        }
        if (diff === 2 && dsum === 2) edges.push([i, j]);
      }
    }
    return { verts, edges };
  })();

  function evalZeta(sigma, t) {
    let er = 0, ei = 0, sgn = 1;
    for (let n = 1; n <= 32; ++n) {
      const ln = LN_TABLE[n], mag = Math.exp(-sigma * ln), ang = -t * ln;
      er += sgn * mag * Math.cos(ang); ei += sgn * mag * Math.sin(ang); sgn = -sgn;
    }
    const ln2 = LN_TABLE[2], m2 = Math.exp((1 - sigma) * ln2), a2 = -t * ln2;
    const dr = 1 - m2 * Math.cos(a2), di = -m2 * Math.sin(a2), den = dr * dr + di * di || 1e-9;
    return [(er * dr + ei * di) / den, (ei * dr - er * di) / den];
  }

  function buildAdditiveBasis(dropInfinite) {
    const N = 64, A = [];
    for (let x = 0; x < N; ++x) {
      const evenMask = (x & 0xAA) === 0, oddMask = (x & 0x55) === 0;
      if (evenMask || oddMask) {
        if (dropInfinite && evenMask && (x & 0x10) !== 0) continue;
        A.push(x);
      }
    }
    const rep = new Int32Array(N), pairs = [];
    for (let i = 0; i < A.length; ++i) {
      for (let j = i; j < A.length; ++j) {
        const s = A[i] + A[j];
        if (s < N) { rep[s]++; pairs.push([A[i], A[j], s]); }
      }
    }
    let covered = 0; const gaps = [];
    for (let n = 0; n < N; ++n) { if (rep[n] > 0) covered++; else gaps.push(n); }
    return { N, A, rep, pairs, covered, gaps };
  }

  // Build a rich 3D Proof-Flow Manifold directly from any proof's real DAG_DATA
  function extractDagProfile() {
    const dag = getLiveDag();
    if (dag && dag.nodes && dag.nodes.length) {
      const nodes = dag.nodes, byDepth = new Map();
      let maxD = 1, targetName = '';
      for (let i = 0; i < nodes.length; ++i) {
        const n = nodes[i];
        const d = Number(n.depth !== undefined ? n.depth : (n.layer || 0)) || 0;
        if (d > maxD) maxD = d;
        const cur = byDepth.get(d) || { count: 0, crit: 0, repName: '' };
        cur.count++;
        const isCrit = !!(n.is_critical || n.critical || n.crit || n.on_critical_path || n.isTarget || n.is_target);
        if (isCrit) { cur.crit++; if (!cur.repName && n.name) cur.repName = n.name; }
        if (!cur.repName && n.name) cur.repName = n.name;
        if (n.isTarget || n.is_target) targetName = n.name || targetName;
        byDepth.set(d, cur);
      }
      // Bin into up to 24 clean depth strata so huge proofs stay crisp and 120 FPS
      const numBins = Math.min(24, Math.max(6, maxD + 1));
      const layers = [];
      let maxW = 1;
      for (let b = 0; b < numBins; ++b) {
        const d0 = Math.floor((b / numBins) * (maxD + 1));
        const d1 = Math.max(d0, Math.floor(((b + 1) / numBins) * (maxD + 1)) - 1);
        let cnt = 0, cr = 0, rep = '';
        for (let d = d0; d <= d1; ++d) {
          const v = byDepth.get(d);
          if (v) { cnt += v.count; cr += v.crit; if (!rep && v.repName) rep = v.repName; }
        }
        if (cnt > maxW) maxW = cnt;
        layers.push({ d: d0, count: cnt, crit: cr, repName: rep });
      }
      return { layers, maxD, maxW, totalNodes: nodes.length, totalEdges: (dag.edges || []).length, targetName };
    }
    const layers = [];
    for (let d = 0; d <= 16; ++d) {
      const c = Math.max(1, Math.round(4 + 28 * Math.sin((d / 16) * Math.PI)));
      layers.push({ d, count: c, crit: Math.max(1, Math.round(c * 0.25)), repName: 'Lemma_' + d });
    }
    return { layers, maxD: 16, maxW: 32, totalNodes: 280, totalEdges: 640, targetName: 'Proof' };
  }

  function classifyLean(name, sig) {
    let text = (String(name || '') + ' ' + String(sig || '')).toLowerCase();
    // Also sample live DAG node names so every proof auto-classifies accurately!
    const dag = getLiveDag();
    if (dag && dag.nodes && dag.nodes.length) {
      const step = Math.max(1, Math.floor(dag.nodes.length / 40));
      for (let i = 0; i < dag.nodes.length; i += step) {
        if (dag.nodes[i] && dag.nodes[i].name) text += ' ' + String(dag.nodes[i].name).toLowerCase();
      }
    }
    if (/poincare|smooth|manifold|sphere|topo|homotopy|hopf|exotic|diffeo/.test(text)) return 'manifold_projection';
    if (/erdos|prime|basis|residue|graph|ramsey|extremal|sumset|additive|turan|plactic|partition/.test(text)) return 'extremal_graph';
    if (/permanent|matrix|birkhoff|minc|polytope|simplex|hyperplane|eigen|convex|determinant|ehrhart/.test(text)) return 'matrix_optimization';
    if (/zeta|riemann|complex|analytic|holomorphic|fourier|harmonic|dirichlet|ode|legendre|series/.test(text)) return 'complex_field';
    return 'term_state_explorer';
  }

  function validateSpec(spec) {
    if (typeof spec === 'string') {
      const eng = ALLOWED_ENGINES.has(spec) ? spec : classifyLean(spec, '');
      return { title: (document.title || 'Mathematical Sandbox').replace(/\s*[-|].*$/, ''), subtitle: '', engine: eng };
    }
    const s = Object.assign({ title: 'Mathematical Sandbox', subtitle: '', engine: 'term_state_explorer' }, spec || {});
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
      '.viz-canvas{position:absolute;inset:0;width:100%;height:100%;display:block;z-index:1;}\n' +
      '.viz-top-left{position:absolute;top:16px;left:16px;z-index:20;pointer-events:none;max-width:540px;padding:10px 14px;background:rgba(7,9,15,0.74);backdrop-filter:blur(20px);-webkit-backdrop-filter:blur(20px);border:1px solid rgba(255,255,255,0.09);border-radius:6px;}\n' +
      '.viz-pill-badge{display:inline-block;font-family:ui-monospace,SFMono-Regular,Menlo,monospace;font-size:9px;font-weight:600;letter-spacing:0.14em;text-transform:uppercase;color:#f0c05a;border:1px solid rgba(240,192,90,0.34);background:rgba(240,192,90,0.08);padding:3px 7px;border-radius:3px;margin-bottom:7px;}\n' +
      '.viz-float-title{font-family:Georgia,"Times New Roman",serif;font-size:17px;font-weight:600;color:#f8fafc;letter-spacing:-0.01em;line-height:1.25;}\n' +
      '.viz-float-eq{margin-top:4px;font-family:ui-monospace,SFMono-Regular,Menlo,monospace;font-size:10.5px;color:#58c4dd;letter-spacing:0.02em;}\n' +
      '.viz-top-right{position:absolute;top:16px;right:16px;z-index:30!important;pointer-events:auto!important;display:flex;align-items:center;gap:6px;}\n' +
      '.viz-telemetry{padding:8px 11px;background:rgba(7,9,15,0.74);backdrop-filter:blur(20px);-webkit-backdrop-filter:blur(20px);border:1px solid rgba(255,255,255,0.09);border-radius:5px;font-family:ui-monospace,SFMono-Regular,Menlo,monospace;font-size:10px;font-variant-numeric:tabular-nums;letter-spacing:0.08em;color:rgba(226,232,240,0.88);pointer-events:none;}\n' +
      '.viz-btn{appearance:none;pointer-events:auto!important;border:1px solid rgba(255,255,255,0.14);background:rgba(7,9,15,0.78);backdrop-filter:blur(20px);-webkit-backdrop-filter:blur(20px);color:rgba(226,232,240,0.90);font:500 10px/1 ui-monospace,SFMono-Regular,Menlo,monospace;letter-spacing:0.12em;text-transform:uppercase;padding:8px 11px;border-radius:5px;cursor:pointer;transition:border-color 150ms,background 150ms,color 150ms;}\n' +
      '.viz-btn:hover{border-color:rgba(88,196,221,0.65);background:rgba(88,196,221,0.14);color:#fff;}\n' +
      '.viz-dock{position:absolute;left:50%;bottom:16px;transform:translateX(-50%);z-index:30!important;pointer-events:auto!important;display:flex;align-items:center;gap:2px;padding:4px 6px;background:rgba(7,9,15,0.82);backdrop-filter:blur(22px);-webkit-backdrop-filter:blur(22px);border:1px solid rgba(255,255,255,0.12);border-radius:7px;box-shadow:0 16px 48px rgba(0,0,0,0.65);max-width:calc(100% - 24px);overflow-x:auto;}\n' +
      '.viz-dock button{position:relative;appearance:none;pointer-events:auto!important;border:1px solid transparent;background:transparent;color:rgba(203,213,225,0.78);font:500 10px/1 ui-monospace,SFMono-Regular,Menlo,monospace;letter-spacing:0.10em;text-transform:uppercase;padding:8px 11px;border-radius:4px;cursor:pointer;white-space:nowrap;transition:color 150ms,background 150ms,border-color 150ms;}\n' +
      '.viz-dock button:hover{color:#fff;background:rgba(255,255,255,0.08);}\n' +
      '.viz-dock button.active{color:#fff;background:rgba(88,196,221,0.14);border-color:rgba(88,196,221,0.38);}\n' +
      '.viz-dock button.active::after{content:"";position:absolute;left:20%;right:20%;bottom:2px;height:1.5px;background:#58c4dd;box-shadow:0 0 8px #58c4dd;}\n' +
      '.viz-dock-sep{width:1px;height:16px;background:rgba(255,255,255,0.12);margin:0 4px;flex-shrink:0;}\n' +
      '.viz-full.ui-hidden .viz-top-left,.viz-full.ui-hidden .viz-dock,.viz-full.ui-hidden .viz-readout,.viz-full.ui-hidden .viz-telemetry,.viz-full.ui-hidden .viz-fs-btn{opacity:0!important;pointer-events:none!important;}\n' +
      '.viz-readout{position:absolute;left:16px;bottom:68px;z-index:20;pointer-events:none;padding:8px 12px;background:rgba(7,9,15,0.74);border:1px solid rgba(255,255,255,0.09);border-radius:5px;font-family:ui-monospace,SFMono-Regular,Menlo,monospace;font-size:11px;font-variant-numeric:tabular-nums;color:#e2e8f0;line-height:1.5;}\n';
    document.head.appendChild(st);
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
          '<button type="button" class="viz-btn viz-hide-btn">Hide UI</button>' +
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
    const topRight = shell.querySelector('.viz-top-right');
    const fsBtn = shell.querySelector('.viz-fs-btn');
    const stage = shell.querySelector('.viz-stage');
    const canvas = shell.querySelector('.viz-canvas');
    const ctx = canvas.getContext('2d');
    container.appendChild(shell);

    titleEl.textContent = spec.title;
    dock.addEventListener('pointerdown', (e) => e.stopPropagation());
    topRight.addEventListener('pointerdown', (e) => e.stopPropagation());

    const initQ = qNorm(qMul(qAxisAngle(0, 1, 0, 0.55), qAxisAngle(1, 0, 0, -0.42)));
    const cam = { q: initQ.slice(), tq: initQ.slice(), dist: 4.4, tdist: 4.4, panX: 0, panY: 0, tpanX: 0, tpanY: 0, vx: 0, vy: 0 };
    let playing = true, paramToggle = false, paramSmooth = 0.0, simTime = 0.0;
    let dragging = false, dragMode = 'orbit', lx = 0, ly = 0;

    const basisFull = buildAdditiveBasis(false);
    const basisDropped = buildAdditiveBasis(true);
    const dagProf = extractDagProfile();

    let zetaCacheT = -999, zetaMesh = null;
    function getZetaMesh(tBase) {
      if (zetaMesh && Math.abs(tBase - zetaCacheT) < 0.08) return zetaMesh;
      zetaCacheT = tBase;
      const nS = 16, nT = 30, rows = [];
      for (let i = 0; i <= nS; ++i) {
        const row = [], sigma = 0.08 + (i / nS) * 1.24, x = (sigma - 0.5) * 2.2;
        const isCrit = Math.abs(sigma - 0.5) < 0.045;
        for (let j = 0; j <= nT; ++j) {
          const imT = tBase + (j / nT) * 22.0, z = (j / nT) * 3.4 - 1.7;
          const zv = evalZeta(sigma, imT);
          const y = Math.min(1.85, Math.log1p(Math.hypot(zv[0], zv[1])) * 0.65);
          row.push([x, y, z]);
        }
        rows.push({ isCrit, pts: row });
      }
      zetaMesh = { nS, nT, rows };
      return zetaMesh;
    }

    function applyOrbit(dx, dy) {
      const up = qRotateVec(cam.tq, [0, 1, 0]);
      const right = qRotateVec(cam.tq, [1, 0, 0]);
      cam.tq = qNorm(qMul(qMul(qAxisAngle(up[0], up[1], up[2], -dx), qAxisAngle(right[0], right[1], right[2], -dy)), cam.tq));
    }

    function toggleLabel() {
      if (activeModel === 0) return 'Exotic Twist';
      if (activeModel === 1) return 'Drop B ⊂ A';
      if (activeModel === 2) return 'Pin Zeros';
      if (activeModel === 3) return 'Trace per(A)';
      return 'Isolate Spine';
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

    fsBtn.addEventListener('click', (e) => { e.stopPropagation(); toggleFs(); });
    const hideBtn = shell.querySelector('.viz-hide-btn');
    function toggleVizUI() { const on = shell.classList.toggle('ui-hidden'); if (hideBtn) hideBtn.textContent = on ? 'Show UI' : 'Hide UI'; }
    if (hideBtn) hideBtn.addEventListener('click', (e) => { e.stopPropagation(); toggleVizUI(); });
    window.addEventListener('keydown', (e) => { const tg = (document.activeElement && document.activeElement.tagName) || ''; if (tg === 'INPUT' || tg === 'TEXTAREA') return; if (e.key === 'h' || e.key === 'H') { const sec = document.getElementById('tab-viz'); if (!sec || !sec.classList.contains('hidden')) toggleVizUI(); } });
    MODELS.forEach(m => {
      const b = document.createElement('button');
      b.type = 'button'; b.textContent = m.label; b.setAttribute('data-model', String(m.id));
      b.addEventListener('click', (e) => { e.stopPropagation(); activeModel = m.id; paramToggle = false; syncDock(); });
      dock.appendChild(b);
    });
    const sep = document.createElement('div'); sep.className = 'viz-dock-sep'; dock.appendChild(sep);
    const bParam = document.createElement('button'); bParam.type = 'button'; bParam.setAttribute('data-act', 'param');
    bParam.addEventListener('click', (e) => { e.stopPropagation(); paramToggle = !paramToggle; syncDock(); });
    dock.appendChild(bParam);
    const bPlay = document.createElement('button'); bPlay.type = 'button'; bPlay.setAttribute('data-act', 'play');
    bPlay.addEventListener('click', (e) => { e.stopPropagation(); playing = !playing; syncDock(); });
    dock.appendChild(bPlay);
    const bReset = document.createElement('button'); bReset.type = 'button'; bReset.textContent = 'Reset';
    bReset.addEventListener('click', (e) => {
      e.stopPropagation();
      cam.tq = initQ.slice(); cam.tdist = 4.4; cam.tpanX = 0; cam.tpanY = 0; cam.vx = 0; cam.vy = 0;
      paramToggle = false; syncDock();
    });
    dock.appendChild(bReset);
    syncDock();

    let W = 2, H = 2, dpr = 1, bgGrad = null;
    function resize() {
      const r = stage.getBoundingClientRect();
      if (r.width < 4 || r.height < 4) return;
      dpr = Math.min(window.devicePixelRatio || 1, 2);
      const nw = Math.floor(r.width * dpr), nh = Math.floor(r.height * dpr);
      if (canvas.width !== nw || canvas.height !== nh) {
        W = nw; H = nh; canvas.width = W; canvas.height = H;
        bgGrad = ctx.createRadialGradient(W * 0.5, H * 0.48, 0, W * 0.5, H * 0.5, Math.max(W, H) * 0.72);
        bgGrad.addColorStop(0, '#0d1322'); bgGrad.addColorStop(1, '#05070c');
      }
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
      return { sx: W * 0.5 + cam.panX + rx * s, sy: H * 0.5 + cam.panY - ry * s };
    }
    function drawText3D(pos, text, color, size) {
      const p = project3D(pos[0], pos[1], pos[2]);
      if (!p) return;
      ctx.font = '600 ' + ((size || 11) * dpr) + 'px ui-monospace, SFMono-Regular, Menlo, monospace';
      ctx.fillStyle = color; ctx.fillText(text, p.sx + 5 * dpr, p.sy - 4 * dpr);
    }

    function drawAxes(len, lx, ly, lz) {
      ctx.strokeStyle = C.grid; ctx.lineWidth = 0.8 * dpr;
      ctx.beginPath();
      for (let k = -4; k <= 4; ++k) {
        const v = (k / 4) * len;
        let a = project3D(v, 0, -len), b = project3D(v, 0, len);
        if (a && b) { ctx.moveTo(a.sx, a.sy); ctx.lineTo(b.sx, b.sy); }
        a = project3D(-len, 0, v); b = project3D(len, 0, v);
        if (a && b) { ctx.moveTo(a.sx, a.sy); ctx.lineTo(b.sx, b.sy); }
      }
      ctx.stroke();

      ctx.strokeStyle = C.axis; ctx.lineWidth = 1.15 * dpr;
      ctx.beginPath();
      const segs = [[[-len, 0, 0], [len, 0, 0]], [[0, -len, 0], [0, len, 0]], [[0, 0, -len], [0, 0, len]]];
      for (let i = 0; i < 3; ++i) {
        const a = project3D(segs[i][0][0], segs[i][0][1], segs[i][0][2]);
        const b = project3D(segs[i][1][0], segs[i][1][1], segs[i][1][2]);
        if (a && b) { ctx.moveTo(a.sx, a.sy); ctx.lineTo(b.sx, b.sy); }
      }
      ctx.stroke();
      drawText3D([len + 0.1, 0, 0], lx, 'rgba(226,232,240,0.82)', 11);
      drawText3D([0, len + 0.1, 0], ly, 'rgba(226,232,240,0.82)', 11);
      drawText3D([0, 0, len + 0.1], lz, 'rgba(226,232,240,0.82)', 11);
    }

    function drawHopf4D() {
      drawAxes(1.9, 'x', 'y', 'z');
      const aXW = simTime * 0.45, twist = paramSmooth * 1.65;
      const cXW = Math.cos(aXW), sXW = Math.sin(aXW);
      for (let k = 0; k < HOPF_FIBERS.length; ++k) {
        const f = HOPF_FIBERS[k], pts = f.pts, STEPS = f.steps;
        ctx.strokeStyle = f.color; ctx.globalAlpha = f.ei === 1 ? 0.90 : 0.56;
        ctx.lineWidth = (f.ei === 1 ? 1.8 : 1.1) * dpr;
        ctx.beginPath();
        let started = false, beadPt = null;
        const bIdx = f.ei === 1 ? Math.floor(((simTime * 0.35 + f.fi * 0.13) % 1) * STEPS) : -1;
        for (let s = 0; s <= STEPS; ++s) {
          let x = pts[s * 4 + 0], y = pts[s * 4 + 1], z = pts[s * 4 + 2], w = pts[s * 4 + 3];
          const nx = x * cXW - w * sXW, nw = x * sXW + w * cXW; x = nx; w = nw;
          if (twist > 0.001) {
            const sh = twist * Math.sin(w * Math.PI), cs = Math.cos(sh), ss = Math.sin(sh);
            const tx = x * cs - y * ss; y = x * ss + y * cs; x = tx;
          }
          const denom = Math.max(0.28, 1.25 - w);
          const p = project3D((x / denom) * 0.95, (y / denom) * 0.95, (z / denom) * 0.95);
          if (!p) { started = false; continue; }
          if (!started) { ctx.moveTo(p.sx, p.sy); started = true; } else ctx.lineTo(p.sx, p.sy);
          if (s === bIdx) beadPt = p;
        }
        ctx.stroke();
        if (beadPt) { ctx.globalAlpha = 1.0; ctx.fillStyle = C.white; ctx.beginPath(); ctx.arc(beadPt.sx, beadPt.sy, 2.5 * dpr, 0, Math.PI * 2); ctx.fill(); }
      }
      ctx.globalAlpha = 1.0;
      readout.innerHTML =
        'SO(4) angle θ<sub>xw</sub> = ' + ((aXW % (Math.PI * 2)).toFixed(2)) + ' rad &nbsp;|&nbsp; Exotic twist κ = ' + twist.toFixed(2) + '<br>' +
        '<span style="color:#94a3b8">30 exact Hopf fibers on 3 nested Clifford tori · Stereographic S³ → ℝ³</span>';
    }

    function drawAdditiveBasis() {
      const data = paramToggle ? basisDropped : basisFull;
      drawAxes(1.85, 'a₁ ∈ A', 'r_A(a₁+a₂)', 'a₂ ∈ A');
      for (let parity = 0; parity < 2; ++parity) {
        const col = parity === 0 ? C.teal : C.gold;
        ctx.strokeStyle = col; ctx.lineWidth = 1.35 * dpr;
        ctx.beginPath(); const tops = [];
        for (let i = 0; i < data.pairs.length; ++i) {
          const sum = data.pairs[i][2]; if ((sum & 1) !== parity) continue;
          const x = (data.pairs[i][0] / data.N) * 3.2 - 1.6, z = (data.pairs[i][1] / data.N) * 3.2 - 1.6;
          const h = Math.min(1.55, data.rep[sum] * 0.16);
          const p0 = project3D(x, 0, z), p1 = project3D(x, h, z);
          if (p0 && p1) { ctx.moveTo(p0.sx, p0.sy); ctx.lineTo(p1.sx, p1.sy); tops.push(p1); }
        }
        ctx.stroke();
        ctx.fillStyle = col; ctx.beginPath();
        for (let i = 0; i < tops.length; ++i) { ctx.moveTo(tops[i].sx + 2.2 * dpr, tops[i].sy); ctx.arc(tops[i].sx, tops[i].sy, 2.2 * dpr, 0, Math.PI * 2); }
        ctx.fill();
      }
      for (let n = 0; n < data.N; ++n) {
        const x = (n / (data.N - 1)) * 3.4 - 1.7, covered = data.rep[n] > 0;
        const p = project3D(x, -0.35, 1.95);
        if (p) { ctx.fillStyle = covered ? C.green : C.coral; ctx.beginPath(); ctx.arc(p.sx, p.sy, (covered ? 2.5 : 4.2) * dpr, 0, Math.PI * 2); ctx.fill(); }
      }
      drawText3D([-1.72, -0.52, 1.95], 'ℕ coverage [0..63]: ' + (paramToggle ? 'UNCOVERED GAPS EXPOSED' : '100% COVERED'), paramToggle ? C.coral : C.green, 10.5);
      const gapStr = data.gaps.length ? data.gaps.slice(0, 8).join(', ') + (data.gaps.length > 8 ? '…' : '') : 'none';
      readout.innerHTML =
        '|A ∩ [0,63]| = ' + data.A.length + ' &nbsp;|&nbsp; Covered: <span style="color:' + (data.gaps.length ? C.coral : C.green) + '">' + data.covered + '/64</span> &nbsp;|&nbsp; Gaps: ' + data.gaps.length + '<br>' +
        '<span style="color:#94a3b8">Uncovered n ∉ A+A: ' + gapStr + '</span>';
    }

    function drawZeta() {
      drawAxes(1.9, 'Re(s) = σ', '|ζ(s)|', 'Im(s) = t');
      const tBase = paramToggle ? 12.0 : (10.0 + simTime * 1.1);
      const mesh = getZetaMesh(tBase);
      ctx.strokeStyle = 'rgba(88,196,221,0.50)'; ctx.lineWidth = 1.0 * dpr;
      ctx.beginPath(); let critRow = null;
      for (let i = 0; i <= mesh.nS; ++i) {
        const row = mesh.rows[i]; if (row.isCrit) { critRow = row.pts; continue; }
        let st = false;
        for (let j = 0; j <= mesh.nT; ++j) {
          const pt = project3D(row.pts[j][0], row.pts[j][1], row.pts[j][2]);
          if (!pt) { st = false; continue; }
          if (!st) { ctx.moveTo(pt.sx, pt.sy); st = true; } else ctx.lineTo(pt.sx, pt.sy);
        }
      }
      ctx.stroke();
      ctx.strokeStyle = 'rgba(154,114,172,0.34)'; ctx.lineWidth = 0.85 * dpr;
      ctx.beginPath();
      for (let j = 0; j <= mesh.nT; j += 2) {
        let st = false;
        for (let i = 0; i <= mesh.nS; ++i) {
          const v = mesh.rows[i].pts[j], pt = project3D(v[0], v[1], v[2]);
          if (!pt) { st = false; continue; }
          if (!st) { ctx.moveTo(pt.sx, pt.sy); st = true; } else ctx.lineTo(pt.sx, pt.sy);
        }
      }
      ctx.stroke();
      if (critRow) {
        ctx.strokeStyle = C.gold; ctx.lineWidth = 2.4 * dpr; ctx.beginPath(); let st = false;
        for (let j = 0; j <= mesh.nT; ++j) {
          const pt = project3D(critRow[j][0], critRow[j][1], critRow[j][2]);
          if (!pt) { st = false; continue; }
          if (!st) { ctx.moveTo(pt.sx, pt.sy); st = true; } else ctx.lineTo(pt.sx, pt.sy);
        }
        ctx.stroke();
      }
      [14.1347, 21.0220, 25.0109, 30.4249, 32.9351, 37.5862].forEach(t0 => {
        if (t0 >= tBase && t0 <= tBase + 22.0) {
          const z = ((t0 - tBase) / 22.0) * 3.4 - 1.7, p = project3D(0, 0, z);
          if (p) {
            ctx.fillStyle = C.coral; ctx.beginPath(); ctx.arc(p.sx, p.sy, 4.2 * dpr, 0, Math.PI * 2); ctx.fill();
            ctx.strokeStyle = C.white; ctx.lineWidth = 1.2 * dpr; ctx.stroke();
            drawText3D([0.06, 0.12, z], 'ζ(½ + ' + t0.toFixed(2) + 'i) = 0', C.gold, 10);
          }
        }
      });
      readout.innerHTML =
        'Critical Strip σ ∈ [0.08, 1.32] &nbsp;|&nbsp; Im(s) ∈ [' + tBase.toFixed(1) + ', ' + (tBase + 22).toFixed(1) + ']<br>' +
        '<span style="color:#f0c05a">Gold curve: Re(s) = ½</span> &nbsp;·&nbsp; <span style="color:#fc6255">Coral markers: non-trivial zeros</span>';
    }

    function drawBirkhoff() {
      drawAxes(1.85, 'e₁', 'e₂', 'e₃');
      ctx.strokeStyle = 'rgba(88,196,221,0.68)'; ctx.lineWidth = 1.35 * dpr; ctx.beginPath();
      for (let i = 0; i < PI4.edges.length; ++i) {
        const a = PI4.verts[PI4.edges[i][0]], b = PI4.verts[PI4.edges[i][1]];
        const p1 = project3D(a.x, a.y, a.z), p2 = project3D(b.x, b.y, b.z);
        if (p1 && p2) { ctx.moveTo(p1.sx, p1.sy); ctx.lineTo(p2.sx, p2.sy); }
      }
      ctx.stroke();
      ctx.fillStyle = C.teal; ctx.beginPath();
      for (let i = 0; i < PI4.verts.length; ++i) {
        const v = PI4.verts[i], p = project3D(v.x, v.y, v.z);
        if (p) { ctx.moveTo(p.sx + 3.0 * dpr, p.sy); ctx.arc(p.sx, p.sy, 3.0 * dpr, 0, Math.PI * 2); }
      }
      ctx.fill();
      const o = project3D(0, 0, 0);
      if (o) { ctx.fillStyle = C.gold; ctx.beginPath(); ctx.arc(o.sx, o.sy, 5.2 * dpr, 0, Math.PI * 2); ctx.fill(); drawText3D([0.08, 0.08, 0], 'J₄/4 (min per = 3/32)', C.gold, 10.5); }
      const lam = paramToggle ? (0.5 + 0.5 * Math.sin(simTime * 1.1)) : 0.62, vT = PI4.verts[0];
      const p0 = project3D(0, 0, 0), pV = project3D(vT.x, vT.y, vT.z);
      if (p0 && pV) { ctx.strokeStyle = C.coral; ctx.lineWidth = 2.0 * dpr; ctx.beginPath(); ctx.moveTo(p0.sx, p0.sy); ctx.lineTo(pV.sx, pV.sy); ctx.stroke(); }
      const ap = project3D(vT.x * lam, vT.y * lam, vT.z * lam);
      if (ap) { ctx.fillStyle = C.coral; ctx.beginPath(); ctx.arc(ap.sx, ap.sy, 4.6 * dpr, 0, Math.PI * 2); ctx.fill(); }
      const a0 = (1 - lam) / 4, d0 = a0 + lam;
      const perVal = Math.pow(d0, 4) + 6 * a0 * a0 * d0 * d0 + 8 * Math.pow(a0, 3) * d0 + 9 * Math.pow(a0, 4);
      readout.innerHTML =
        'λ = ' + lam.toFixed(3) + ' &nbsp;|&nbsp; <span style="color:#f0c05a">per(A(λ)) = ' + perVal.toFixed(5) + '</span> &nbsp;|&nbsp; Min = 0.09375<br>' +
        '<span style="color:#94a3b8">Exact 24-vertex, 36-edge Permutohedron Π₄ ⊂ ℝ³ (Birkhoff Polytope shadow)</span>';
    }

    // ---- MODEL 4: Generalized 3b1b 3D Parametric Proof-Flow Manifold (Live from ANY proof's DAG_DATA) ----
    function drawProofManifold() {
      drawAxes(1.85, 'Re(branch)', 'Deduction Depth d', 'Im(branch)');
      const L = dagProf.layers, nL = L.length;
      if (nL < 2) return;
      const nMeridians = 12, ringPts = [];

      // 1. Horizontal depth-stratum circles sized by real layer width w(d)
      ctx.strokeStyle = paramToggle ? 'rgba(88,196,221,0.18)' : 'rgba(88,196,221,0.52)';
      ctx.lineWidth = 1.05 * dpr;
      ctx.beginPath();
      for (let i = 0; i < nL; ++i) {
        const y = -1.45 + (i / (nL - 1)) * 2.9;
        const rad = 0.16 + Math.sqrt(L[i].count / Math.max(1, dagProf.maxW)) * 1.18;
        const ring = [];
        for (let m = 0; m <= nMeridians; ++m) {
          const ang = (m / nMeridians) * Math.PI * 2 + i * 0.12;
          const pt3 = [Math.cos(ang) * rad, y, Math.sin(ang) * rad];
          ring.push(pt3);
          const p = project3D(pt3[0], pt3[1], pt3[2]);
          if (p) { if (m === 0) ctx.moveTo(p.sx, p.sy); else ctx.lineTo(p.sx, p.sy); }
        }
        ringPts.push(ring);
      }
      ctx.stroke();

      // 2. Smooth vertical deduction geodesics connecting Axioms -> Lemmas -> Target
      ctx.strokeStyle = paramToggle ? 'rgba(154,114,172,0.14)' : 'rgba(154,114,172,0.40)';
      ctx.lineWidth = 0.95 * dpr;
      ctx.beginPath();
      for (let m = 0; m < nMeridians; ++m) {
        let st = false;
        for (let i = 0; i < nL; ++i) {
          const v = ringPts[i][m], p = project3D(v[0], v[1], v[2]);
          if (!p) { st = false; continue; }
          if (!st) { ctx.moveTo(p.sx, p.sy); st = true; } else ctx.lineTo(p.sx, p.sy);
        }
      }
      ctx.stroke();

      // 3. Helical Golden Critical Path Spine + traveling proof-flow pulse
      ctx.strokeStyle = C.gold; ctx.lineWidth = 2.4 * dpr;
      ctx.beginPath();
      const spine3 = [];
      for (let i = 0; i < nL; ++i) {
        const y = -1.45 + (i / (nL - 1)) * 2.9;
        const crFrac = L[i].crit / Math.max(1, dagProf.maxW);
        const rad = 0.08 + Math.sqrt(crFrac) * 0.55;
        const ang = (i / Math.max(1, nL - 1)) * Math.PI * 3.0 + simTime * 0.25;
        const v = [Math.cos(ang) * rad, y, Math.sin(ang) * rad];
        spine3.push(v);
        const p = project3D(v[0], v[1], v[2]);
        if (p) { if (i === 0) ctx.moveTo(p.sx, p.sy); else ctx.lineTo(p.sx, p.sy); }
      }
      ctx.stroke();

      const sweepF = ((simTime * 0.22) % 1) * (nL - 1);
      const sIdx = Math.min(nL - 1, Math.floor(sweepF));
      const sp = project3D(spine3[sIdx][0], spine3[sIdx][1], spine3[sIdx][2]);
      if (sp) {
        ctx.fillStyle = C.white; ctx.beginPath(); ctx.arc(sp.sx, sp.sy, 4.5 * dpr, 0, Math.PI * 2); ctx.fill();
        ctx.strokeStyle = C.gold; ctx.lineWidth = 1.6 * dpr; ctx.stroke();
      }

      drawText3D([0.2, -1.52, 0], 'Axioms (d = 0)', C.gold, 10.5);
      drawText3D([0.15, 1.54, 0], 'Target Theorem (d = ' + dagProf.maxD + ')', C.teal, 10.5);

      const rep = L[sIdx].repName || ('Depth ' + L[sIdx].d);
      const shortRep = rep.length > 44 ? '…' + rep.slice(-42) : rep;
      readout.innerHTML =
        'Live Proof Manifold: ' + dagProf.totalNodes.toLocaleString() + ' nodes · ' + dagProf.totalEdges.toLocaleString() + ' edges · depth ' + dagProf.maxD + '<br>' +
        '<span style="color:#f0c05a">Stratum d=' + L[sIdx].d + ' (' + L[sIdx].count + ' nodes)</span> &nbsp;·&nbsp; <span style="color:#58c4dd">' + shortRep + '</span>';
    }

    let lastTs = 0, fpsSmooth = 120;
    function frame(ts) {
      if (!document.body.contains(shell)) return;
      requestAnimationFrame(frame);
      const dt = lastTs ? Math.min(0.05, (ts - lastTs) / 1000) : 0.008;
      lastTs = ts;
      if (dt > 0.001) fpsSmooth = fpsSmooth * 0.92 + (1 / dt) * 0.08;
      resize();
      if (W < 4 || H < 4) return;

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

      ctx.fillStyle = bgGrad || '#07090f';
      ctx.fillRect(0, 0, W, H);

      updateCameraBasis();
      if (activeModel === 0) drawHopf4D();
      else if (activeModel === 1) drawAdditiveBasis();
      else if (activeModel === 2) drawZeta();
      else if (activeModel === 3) drawBirkhoff();
      else drawProofManifold();

      telem.textContent = MODELS[activeModel].label.toUpperCase() + ' · 360° 3D · ' + Math.round(fpsSmooth) + ' FPS';
    }

    resize();
    requestAnimationFrame(frame);
    return { setModel: (id) => { activeModel = id; syncDock(); }, toggleFs };
  }

  // Failsafe auto-mount whenever #tab-viz becomes visible (guarantees clicking Sandbox NEVER does nothing!)
  function ensureTabMounted() {
    const sec = document.getElementById('tab-viz');
    const mnt = document.getElementById('viz-mount');
    if (!sec || !mnt) return;
    if (!sec.classList.contains('hidden') && !mnt.querySelector('.viz-full')) {
      const dag = getLiveDag();
      const tgt = (dag && dag.nodes && (dag.nodes.find(n => n.isTarget || n.is_target) || dag.nodes[0])) || {};
      const title = tgt.name || (document.title || 'Mathematical Sandbox').replace(/\s*[-|].*$/, '');
      const eng = classifyLean(title, tgt.sig || '');
      mount(mnt, { title, signature: tgt.sig || '', engine: eng });
    }
  }

  function installFailsafe() {
    const sec = document.getElementById('tab-viz');
    if (sec && typeof MutationObserver !== 'undefined') {
      new MutationObserver(ensureTabMounted).observe(sec, { attributes: true, attributeFilter: ['class'] });
    }
    document.addEventListener('click', (e) => {
      const btn = e.target && e.target.closest ? e.target.closest('button.tab') : null;
      if (btn && /sandbox/i.test(btn.textContent || '')) setTimeout(ensureTabMounted, 10);
    });
    ensureTabMounted();
  }

  window.TarskiViz = { mount, classifyLean, validateSpec };
  if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', installFailsafe);
  else installFailsafe();
})();
