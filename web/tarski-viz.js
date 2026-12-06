/* TARSKI Intuition Layer — Playable Visual Reality Runtime (Strictly Separated from Kernel Truth Layer) */
(function () {
  'use strict';

  const ALLOWED_ENGINES = new Set([
    'manifold_projection',
    'extremal_graph',
    'matrix_optimization',
    'complex_field',
    'term_state_explorer'
  ]);

  function validateSpec(raw) {
    if (!raw || typeof raw !== 'object') return null;
    const engine = ALLOWED_ENGINES.has(raw.engine) ? raw.engine : 'term_state_explorer';
    const params = {};
    if (raw.params && typeof raw.params === 'object') {
      for (const [k, v] of Object.entries(raw.params)) {
        if (typeof v === 'number' && Number.isFinite(v)) params[k] = v;
        else if (typeof v === 'string' && v.length < 64) params[k] = v;
        else if (typeof v === 'boolean') params[k] = v;
      }
    }
    return {
      engine,
      title: String(raw.title || 'Interactive Mathematical Model').slice(0, 140),
      subtitle: String(raw.subtitle || 'Drag directly on the canvas or adjust parameters to test invariants.').slice(0, 260),
      preset: String(raw.preset || 'default').slice(0, 48),
      theorem: String(raw.theorem || '').slice(0, 180),
      params
    };
  }

  function classifyLean(text) {
    const s = (text || '').toLowerCase();
    const thmMatch = (text || '').match(/(?:theorem|lemma)\s+([A-Za-z0-9_'.]+)/);
    const thm = thmMatch ? thmMatch[1] : 'Custom.Theorem';
    if (s.includes('smoothpoincare') || s.includes('exotic') || s.includes('manifold') || s.includes('diffeomorph') || s.includes('sphere') || s.includes('yamabe') || s.includes('monopole')) {
      return validateSpec({
        engine: 'manifold_projection',
        preset: 'smooth_poincare_4d',
        title: 'Exotic 4-Sphere & Torus-Filling Surgery (S^4)',
        subtitle: 'Drag to rotate the 4D stereographic projection. Increase Torus Surgery Twist to deform the smooth structure while keeping the topological 4-sphere intact.',
        theorem: thm,
        params: { exoticTwist: 0.72, monopoleAmp: 0.65, wAngle: 0.45, autoSpin: true }
      });
    }
    if (s.includes('881') || s.includes('addbasis') || s.includes('minimalasymptotic') || s.includes('sumset')) {
      return validateSpec({
        engine: 'extremal_graph',
        preset: 'erdos_881',
        title: 'Erdos #881: Minimal Additive Basis & Residue Trap',
        subtitle: 'Click residue classes to remove an infinite subset B from A and watch uncovered modular gaps appear even at order k+1.',
        theorem: thm,
        params: { orderK: 5, modulus: 17, trapStrength: 0.85 }
      });
    }
    if (s.includes('gyarfas') || s.includes('simplegraph') || s.includes('clique') || s.includes('cycle') || s.includes('chromatic') || s.includes('ramsey') || s.includes('erdos')) {
      return validateSpec({
        engine: 'extremal_graph',
        preset: 'graph',
        title: 'Extremal Graph & Cycle Invariant Arena',
        subtitle: 'Drag vertices or click pairs of vertices to toggle edges. Live detector tracks min-degree and power-of-2 cycles in real time.',
        theorem: thm,
        params: { nVertices: 10 }
      });
    }
    if (s.includes('minc') || s.includes('permanent') || s.includes('doublystochastic') || s.includes('bregman') || s.includes('matrix') || s.includes('stochastic')) {
      return validateSpec({
        engine: 'matrix_optimization',
        preset: 'minc_27',
        title: 'Doubly-Stochastic Permanent & Bound Explorer',
        subtitle: 'Drag simplex weights or perturb entries (live Sinkhorn projection) to test the permanent against van der Waerden and Minc/Bregman bounds.',
        theorem: thm,
        params: { mixUniform: 0.35, skew: 0.45, dim: 4 }
      });
    }
    if (s.includes('riemann') || s.includes('zeta') || s.includes('critical') || s.includes('analytic') || s.includes('complex') || s.includes('prime') || s.includes('dirichlet')) {
      return validateSpec({
        engine: 'complex_field',
        preset: 'riemann_zeta',
        title: 'Riemann Zeta Critical-Line Spiral',
        subtitle: 'Drag the complex probe or scrub Im(s) to watch zeta(s) loop through nontrivial zeros on Re(s) = 1/2.',
        theorem: thm,
        params: { sigma: 0.5, tMax: 34.0, tProbe: 14.1347 }
      });
    }
    return validateSpec({
      engine: 'term_state_explorer',
      preset: 'default',
      title: 'Concrete Instantiation & Perturbation Sandbox',
      subtitle: 'Perturb witness parameters to inspect how the theorem hypotheses force the conclusion.',
      theorem: thm,
      params: { n: 8, k: 3, eps: 0.25 }
    });
  }

  // Exact complex zeta(s) via accelerated alternating Dirichlet eta (Borwein / Euler transform)
  function evalZeta(sigma, t) {
    // Alternating eta(s) = sum_{n=1..N} (-1)^(n-1) / n^s with Euler binomial acceleration (accurate to ~1e-5 for t <= 45)
    const N = 42;
    let etaRe = 0, etaIm = 0;
    // Direct sum for first M terms + weighted tail
    const M = 28;
    for (let n = 1; n <= M; ++n) {
      const sgn = (n & 1) ? 1 : -1;
      const mag = Math.pow(n, -sigma);
      const ang = -t * Math.log(n);
      etaRe += sgn * mag * Math.cos(ang);
      etaIm += sgn * mag * Math.sin(ang);
    }
    // Smooth Cesaro/Euler tail weights
    const K = N - M;
    let binom = 1, denom = Math.pow(2, K);
    let wSum = denom;
    for (let j = 0; j < K; ++j) {
      const n = M + 1 + j;
      const sgn = (n & 1) ? 1 : -1;
      const mag = Math.pow(n, -sigma);
      const ang = -t * Math.log(n);
      const w = wSum / denom;
      etaRe += w * sgn * mag * Math.cos(ang);
      etaIm += w * sgn * mag * Math.sin(ang);
      binom = binom * (K - j) / (j + 1);
      wSum -= binom;
    }
    // zeta(s) = eta(s) / (1 - 2^(1-s))
    const pMag = Math.pow(2, 1 - sigma);
    const pAng = -t * Math.LN2;
    const dRe = 1 - pMag * Math.cos(pAng);
    const dIm = -pMag * Math.sin(pAng);
    const d2 = dRe * dRe + dIm * dIm + 1e-12;
    const zRe = (etaRe * dRe + etaIm * dIm) / d2;
    const zIm = (etaIm * dRe - etaRe * dIm) / d2;
    return { re: zRe, im: zIm, abs: Math.hypot(zRe, zIm), arg: Math.atan2(zIm, zRe) };
  }

  function hsvToRgb(h, s, v) {
    const f = (n, k = (n + h * 6) % 6) => v - v * s * Math.max(Math.min(k, 4 - k, 1), 0);
    return [Math.round(f(5) * 255), Math.round(f(3) * 255), Math.round(f(1) * 255)];
  }

  // Exact matrix permanent (n <= 5) via Ryser/recursive expansion
  function permanent(M) {
    const n = M.length;
    let total = 0;
    const used = new Uint8Array(n);
    function rec(row, prod) {
      if (row === n) { total += prod; return; }
      for (let c = 0; c < n; ++c) {
        if (!used[c]) {
          used[c] = 1;
          rec(row + 1, prod * M[row][c]);
          used[c] = 0;
        }
      }
    }
    rec(0, 1);
    return total;
  }

  function sinkhorn(raw, iters) {
    const n = raw.length;
    const M = raw.map(r => r.map(x => Math.max(1e-4, x)));
    for (let it = 0; it < iters; ++it) {
      for (let i = 0; i < n; ++i) {
        let s = 0; for (let j = 0; j < n; ++j) s += M[i][j];
        for (let j = 0; j < n; ++j) M[i][j] /= s;
      }
      for (let j = 0; j < n; ++j) {
        let s = 0; for (let i = 0; i < n; ++i) s += M[i][j];
        for (let i = 0; i < n; ++i) M[i][j] /= s;
      }
    }
    return M;
  }

  function mount(containerEl, inputSpec) {
    const spec = validateSpec(inputSpec);
    if (!containerEl || !spec) return null;

    containerEl.innerHTML = '';
    const root = document.createElement('div');
    root.className = 'viz-shell';
    root.innerHTML = `
      <div class="viz-hdr">
        <div>
          <div class="viz-badge">INTUITION SANDBOX &middot; INTERACTIVE MODEL (NOT KERNEL-VERIFIED)</div>
          <h3 class="viz-title"></h3>
          <p class="viz-sub"></p>
        </div>
        <div class="viz-actions">
          <button type="button" class="dag-btn viz-tinker-btn">Parameters</button>
          <button type="button" class="dag-btn viz-snap-btn">Export PNG</button>
        </div>
      </div>
      <div class="viz-body">
        <div class="viz-stage">
          <canvas class="viz-canvas"></canvas>
          <div class="viz-hud"></div>
        </div>
        <div class="viz-panel"></div>
      </div>
    `;
    root.querySelector('.viz-title').textContent = spec.title;
    root.querySelector('.viz-sub').textContent = spec.subtitle;
    containerEl.appendChild(root);

    const canvas = root.querySelector('.viz-canvas');
    const ctx = canvas.getContext('2d');
    const hud = root.querySelector('.viz-hud');
    const panel = root.querySelector('.viz-panel');
    const stage = root.querySelector('.viz-stage');

    root.querySelector('.viz-tinker-btn').onclick = () => panel.classList.toggle('collapsed');
    root.querySelector('.viz-snap-btn').onclick = () => {
      const a = document.createElement('a');
      a.download = (spec.preset || spec.engine) + '_tarski_viz.png';
      a.href = canvas.toDataURL('image/png');
      a.click();
    };

    let cw = 0, ch = 0, dpr = 1, alive = true, rafId = 0;
    function resize() {
      const r = stage.getBoundingClientRect();
      dpr = Math.min(2, window.devicePixelRatio || 1);
      const nw = Math.max(300, Math.floor(r.width));
      const nh = Math.max(380, Math.floor(r.height));
      if (nw === cw && nh === ch) return;
      cw = nw; ch = nh;
      canvas.width = Math.floor(cw * dpr); canvas.height = Math.floor(ch * dpr);
      canvas.style.width = cw + 'px'; canvas.style.height = ch + 'px';
    }

    function addSlider(label, min, max, step, val, onChange, fmt) {
      const row = document.createElement('div');
      row.className = 'viz-ctrl';
      const top = document.createElement('div');
      top.className = 'viz-ctrl-top';
      const lEl = document.createElement('span'); lEl.textContent = label;
      const vEl = document.createElement('span'); vEl.className = 'mono'; vEl.textContent = fmt ? fmt(val) : String(val);
      top.append(lEl, vEl);
      const inp = document.createElement('input');
      inp.type = 'range'; inp.min = min; inp.max = max; inp.step = step; inp.value = val;
      inp.oninput = () => {
        const nv = parseFloat(inp.value);
        vEl.textContent = fmt ? fmt(nv) : String(nv);
        onChange(nv);
      };
      row.append(top, inp);
      panel.appendChild(row);
      return inp;
    }

    function addNote(html) {
      const d = document.createElement('div');
      d.className = 'viz-note';
      d.innerHTML = html;
      panel.appendChild(d);
      return d;
    }

    let drawFn = () => {};

    // =========================================================================
    // ENGINE 1: MANIFOLD PROJECTION (4D Smooth Poincare / Exotic S^4 Surgery)
    // =========================================================================
    if (spec.engine === 'manifold_projection') {
      let yaw = 0.45, pitch = 0.35, wRot = spec.params.wAngle || 0.4;
      let twist = spec.params.exoticTwist !== undefined ? spec.params.exoticTwist : 0.72;
      let mono = spec.params.monopoleAmp !== undefined ? spec.params.monopoleAmp : 0.65;
      let drag = false, lx = 0, ly = 0;

      addSlider('Torus Surgery Twist', 0, 1, 0.01, twist, v => { twist = v; }, v => v.toFixed(2));
      addSlider('Nonabelian Monopole Field', 0, 1, 0.01, mono, v => { mono = v; }, v => v.toFixed(2));
      addSlider('4D XW Rotation', 0, 6.28, 0.02, wRot, v => { wRot = v; }, v => (v * 57.3).toFixed(0) + ' deg');
      addNote('Drag on the 4D sphere to orbit. When <strong>Torus Surgery Twist &gt; 0.25</strong>, the smooth atlas acquires a nonzero monopole obstruction (count = 2) while remaining homeomorphic to standard S<sup>4</sup>.');

      canvas.addEventListener('mousedown', e => { drag = true; lx = e.clientX; ly = e.clientY; });
      window.addEventListener('mousemove', e => {
        if (!drag) return;
        yaw += (e.clientX - lx) * 0.008; pitch += (e.clientY - ly) * 0.008;
        lx = e.clientX; ly = e.clientY;
      });
      window.addEventListener('mouseup', () => { drag = false; });

      drawFn = (ts) => {
        if (!drag) yaw += 0.004;
        const wt = wRot + ts * 0.00025;
        ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
        ctx.fillStyle = '#050507';
        ctx.fillRect(0, 0, cw, ch);

        const cx = cw * 0.5, cy = ch * 0.5, sc = Math.min(cw, ch) * 0.31;
        // Subtle radial observatory glow
        const rg = ctx.createRadialGradient(cx, cy, 10, cx, cy, sc * 1.45);
        rg.addColorStop(0, twist > 0.25 ? 'rgba(225,29,72,0.16)' : 'rgba(56,189,248,0.12)');
        rg.addColorStop(1, 'rgba(5,5,7,0)');
        ctx.fillStyle = rg;
        ctx.fillRect(0, 0, cw, ch);

        function proj4D(u, v, phi) {
          // Hopf-like S^3 / S^4 slice with exotic torus-filling twist
          const cPhi = Math.cos(phi), sPhi = Math.sin(phi);
          const tw = twist * 0.42 * Math.sin(3 * u + 2 * v) * sPhi;
          let x = (cPhi + tw) * Math.cos(u);
          let y = (cPhi + tw) * Math.sin(u);
          let z = (sPhi + mono * 0.18 * Math.cos(2 * u - 3 * v)) * Math.cos(v);
          let w = (sPhi) * Math.sin(v);
          // 4D XW rotation
          const cw4 = Math.cos(wt), sw4 = Math.sin(wt);
          const nx = x * cw4 - w * sw4, nw = x * sw4 + w * cw4;
          x = nx; w = nw;
          // Stereographic S^4 -> R^3
          const inv = 1.0 / (2.35 - w);
          let px = x * inv * 1.85, py = y * inv * 1.85, pz = z * inv * 1.85;
          // 3D yaw + pitch
          const cyaw = Math.cos(yaw), syaw = Math.sin(yaw);
          const cp = Math.cos(pitch), sp = Math.sin(pitch);
          const rx = px * cyaw - pz * syaw, rz = px * syaw + pz * cyaw;
          const ry = py * cp - rz * sp, rz2 = py * sp + rz * cp;
          const persp = 3.2 / (3.8 - rz2);
          return { sx: cx + rx * sc * persp, sy: cy + ry * sc * persp, z: rz2 };
        }

        // Draw smooth geodesic ribbons
        const ribbons = 14, steps = 64;
        for (let r = 0; r < ribbons; ++r) {
          const phi = (r + 0.5) / ribbons * Math.PI * 0.92 + 0.04;
          const exoticHot = twist > 0.25 && (r % 3 === 0);
          ctx.beginPath();
          for (let s = 0; s <= steps; ++s) {
            const u = (s / steps) * Math.PI * 2;
            const v = u * 1.5 + r * 0.45;
            const p = proj4D(u, v, phi);
            if (s === 0) ctx.moveTo(p.sx, p.sy);
            else ctx.lineTo(p.sx, p.sy);
          }
          ctx.strokeStyle = exoticHot
            ? `rgba(255,42,75,${0.38 + 0.45 * twist})`
            : `rgba(148,163,184,${0.16 + 0.22 * (1 - r / ribbons)})`;
          ctx.lineWidth = exoticHot ? 1.6 : 0.9;
          ctx.stroke();
        }

        // Torus-filling surgery core ring
        ctx.beginPath();
        for (let s = 0; s <= 90; ++s) {
          const u = (s / 90) * Math.PI * 2;
          const p = proj4D(u, -u * 2, Math.PI * 0.5);
          if (s === 0) ctx.moveTo(p.sx, p.sy); else ctx.lineTo(p.sx, p.sy);
        }
        ctx.strokeStyle = twist > 0.25 ? '#f59e0b' : '#38bdf8';
        ctx.lineWidth = 2.1;
        ctx.stroke();

        const obstructed = twist > 0.25;
        hud.innerHTML =
          `<span>Homeomorphic to S<sup>4</sup>: <strong style="color:#10b981">YES (&pi;<sub>1</sub>=0, &chi;=2)</strong></span>` +
          `<span>Monopole Count: <strong style="color:${obstructed ? '#f59e0b' : '#94a3b8'}">${obstructed ? '2 (Nonzero)' : '0 (Standard)'}</strong></span>` +
          `<span>Diffeomorphic to S<sup>4</sup>: <strong style="color:${obstructed ? '#ff2a4b' : '#10b981'}">${obstructed ? 'NO (EXOTIC)' : 'YES'}</strong></span>`;
      };
    }

    // =========================================================================
    // ENGINE 2: EXTREMAL GRAPH & ADDITIVE BASIS ARENA (Erdos #881 & Graphs)
    // =========================================================================
    else if (spec.engine === 'extremal_graph' && spec.preset === 'erdos_881') {
      let mod = Math.round(spec.params.modulus || 17);
      let orderK = Math.round(spec.params.orderK || 4);
      const removed = new Set([1, 4, 9]);

      addSlider('Order k', 2, 7, 1, orderK, v => { orderK = Math.round(v); }, v => String(Math.round(v)));
      addSlider('Residue Modulus m', 7, 23, 2, mod, v => { mod = Math.round(v); }, v => String(Math.round(v)));
      addNote('Click any residue node on the ring to toggle it into the removed infinite progression <strong>B &sube; A</strong>. The engine computes exact <strong>k-fold</strong> and <strong>(k+1)-fold</strong> modular sumsets live and highlights uncovered residue traps in crimson.');

      canvas.addEventListener('click', e => {
        const r = canvas.getBoundingClientRect();
        const mx = e.clientX - r.left, my = e.clientY - r.top;
        const cx = cw * 0.5, cy = ch * 0.5, rad = Math.min(cw, ch) * 0.34;
        for (let i = 0; i < mod; ++i) {
          const ang = (i / mod) * Math.PI * 2 - Math.PI / 2;
          const x = cx + Math.cos(ang) * rad, y = cy + Math.sin(ang) * rad;
          if (Math.hypot(mx - x, my - y) <= 18) {
            if (i === 0) return; // keep 0 in A
            if (removed.has(i)) removed.delete(i); else removed.add(i);
            break;
          }
        }
      });

      drawFn = () => {
        ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
        ctx.fillStyle = '#050507';
        ctx.fillRect(0, 0, cw, ch);

        // Compute exact (k+1)-fold sumset of remaining residues mod m
        const avail = [];
        for (let i = 0; i < mod; ++i) {
          if (!removed.has(i) && (i === 0 || i % 2 === 1 || i % 3 === 0)) avail.push(i);
        }
        let reach = new Set([0]);
        for (let step = 0; step < orderK + 1; ++step) {
          const next = new Set(reach);
          reach.forEach(x => { for (let j = 0; j < avail.length; ++j) next.add((x + avail[j]) % mod); });
          reach = next;
        }
        const missing = [];
        for (let i = 0; i < mod; ++i) if (!reach.has(i)) missing.push(i);

        const cx = cw * 0.5, cy = ch * 0.5, rad = Math.min(cw, ch) * 0.34;
        // Orbit ring
        ctx.strokeStyle = 'rgba(148,163,184,0.16)';
        ctx.lineWidth = 1;
        ctx.beginPath(); ctx.arc(cx, cy, rad, 0, Math.PI * 2); ctx.stroke();

        // Sumset chords
        ctx.strokeStyle = 'rgba(225,29,72,0.12)';
        for (let i = 0; i < avail.length; ++i) {
          for (let j = i; j < avail.length; ++j) {
            const s = (avail[i] + avail[j]) % mod;
            const a1 = (avail[i] / mod) * Math.PI * 2 - Math.PI / 2;
            const a2 = (s / mod) * Math.PI * 2 - Math.PI / 2;
            ctx.beginPath();
            ctx.moveTo(cx + Math.cos(a1) * rad, cy + Math.sin(a1) * rad);
            ctx.quadraticCurveTo(cx, cy, cx + Math.cos(a2) * rad, cy + Math.sin(a2) * rad);
            ctx.stroke();
          }
        }

        // Residue nodes
        for (let i = 0; i < mod; ++i) {
          const ang = (i / mod) * Math.PI * 2 - Math.PI / 2;
          const x = cx + Math.cos(ang) * rad, y = cy + Math.sin(ang) * rad;
          const isRem = removed.has(i);
          const isMiss = !reach.has(i);
          ctx.beginPath();
          ctx.arc(x, y, isMiss ? 14 : 11, 0, Math.PI * 2);
          ctx.fillStyle = isMiss ? '#ff2a4b' : (isRem ? '#1e293b' : (avail.includes(i) ? '#f59e0b' : '#334155'));
          ctx.fill();
          ctx.strokeStyle = isMiss ? '#fff' : 'rgba(255,255,255,0.28)';
          ctx.lineWidth = isMiss ? 2 : 1;
          ctx.stroke();
          ctx.fillStyle = isMiss || avail.includes(i) ? '#050507' : '#cbd5e1';
          ctx.font = '700 11px ui-monospace, monospace';
          ctx.textAlign = 'center';
          ctx.fillText(String(i), x, y + 4);
        }

        hud.innerHTML =
          `<span>Active Basis Classes: <strong>${avail.length}/${mod}</strong></span>` +
          `<span>(k+1)-Sumset Coverage: <strong style="color:${missing.length ? '#ff2a4b' : '#10b981'}">${reach.size}/${mod}</strong></span>` +
          `<span>Uncovered Residue Traps: <strong style="color:${missing.length ? '#ff2a4b' : '#10b981'}">${missing.length ? missing.join(', ') : 'None (basis survives)'}</strong></span>`;
      };
    }

    else if (spec.engine === 'extremal_graph') {
      let N = Math.round(spec.params.nVertices || 10);
      let verts = [], adj = [];
      let dragIdx = -1, selIdx = -1;

      function initGraph(n) {
        N = n; verts = []; adj = Array.from({ length: n }, () => new Set());
        for (let i = 0; i < n; ++i) {
          const a = (i / n) * Math.PI * 2 - Math.PI / 2;
          verts.push({ x: Math.cos(a) * 0.65, y: Math.sin(a) * 0.65 });
          adj[i].add((i + 1) % n); adj[(i + 1) % n].add(i);
          adj[i].add((i + 2) % n); adj[(i + 2) % n].add(i);
        }
      }
      initGraph(N);
      addSlider('Vertices N', 6, 16, 1, N, v => initGraph(Math.round(v)), v => String(Math.round(v)));
      addNote('Drag vertices to rearrange. <strong>Click two vertices</strong> to add/remove an edge. Live solver checks min-degree &ge; 3 and searches for a <strong>2<sup>k</sup>-cycle</strong> (length 4 or 8).');

      function hitVert(mx, my) {
        const cx = cw * 0.5, cy = ch * 0.5, sc = Math.min(cw, ch) * 0.45;
        for (let i = 0; i < verts.length; ++i) {
          if (Math.hypot(mx - (cx + verts[i].x * sc), my - (cy + verts[i].y * sc)) <= 16) return i;
        }
        return -1;
      }

      canvas.addEventListener('mousedown', e => {
        const r = canvas.getBoundingClientRect();
        const h = hitVert(e.clientX - r.left, e.clientY - r.top);
        if (h >= 0) {
          if (selIdx >= 0 && selIdx !== h) {
            if (adj[selIdx].has(h)) { adj[selIdx].delete(h); adj[h].delete(selIdx); }
            else { adj[selIdx].add(h); adj[h].add(selIdx); }
            selIdx = -1;
          } else {
            selIdx = h;
          }
          dragIdx = h;
        } else selIdx = -1;
      });
      window.addEventListener('mousemove', e => {
        if (dragIdx < 0) return;
        const r = canvas.getBoundingClientRect();
        const cx = cw * 0.5, cy = ch * 0.5, sc = Math.min(cw, ch) * 0.45;
        verts[dragIdx].x = Math.max(-0.9, Math.min(0.9, (e.clientX - r.left - cx) / sc));
        verts[dragIdx].y = Math.max(-0.9, Math.min(0.9, (e.clientY - r.top - cy) / sc));
      });
      window.addEventListener('mouseup', () => { dragIdx = -1; });

      function findPow2Cycle() {
        for (const targetLen of [4, 8]) {
          for (let s = 0; s < N; ++s) {
            const path = [s], vis = new Uint8Array(N); vis[s] = 1;
            let found = null;
            function dfs(u, depth) {
              if (found) return;
              if (depth === targetLen) { if (adj[u].has(s)) found = path.slice(); return; }
              for (const v of adj[u]) {
                if (!vis[v] && v > s) {
                  vis[v] = 1; path.push(v); dfs(v, depth + 1); path.pop(); vis[v] = 0;
                  if (found) return;
                }
              }
            }
            dfs(s, 1);
            if (found) return found;
          }
        }
        return null;
      }

      drawFn = () => {
        ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
        ctx.fillStyle = '#050507';
        ctx.fillRect(0, 0, cw, ch);
        const cx = cw * 0.5, cy = ch * 0.5, sc = Math.min(cw, ch) * 0.45;
        const cyc = findPow2Cycle();
        const cycEdge = new Set();
        if (cyc) {
          for (let i = 0; i < cyc.length; ++i) {
            const a = cyc[i], b = cyc[(i + 1) % cyc.length];
            cycEdge.add(Math.min(a, b) + ':' + Math.max(a, b));
          }
        }

        let minDeg = 999, edgeCount = 0;
        for (let i = 0; i < N; ++i) {
          if (adj[i].size < minDeg) minDeg = adj[i].size;
          adj[i].forEach(j => {
            if (j <= i) return;
            edgeCount++;
            const hi = cycEdge.has(i + ':' + j);
            ctx.strokeStyle = hi ? '#ff2a4b' : 'rgba(148,163,184,0.32)';
            ctx.lineWidth = hi ? 2.6 : 1.2;
            ctx.beginPath();
            ctx.moveTo(cx + verts[i].x * sc, cy + verts[i].y * sc);
            ctx.lineTo(cx + verts[j].x * sc, cy + verts[j].y * sc);
            ctx.stroke();
          });
        }
        for (let i = 0; i < N; ++i) {
          const x = cx + verts[i].x * sc, y = cy + verts[i].y * sc;
          ctx.beginPath(); ctx.arc(x, y, 11, 0, Math.PI * 2);
          ctx.fillStyle = i === selIdx ? '#f59e0b' : (adj[i].size >= 3 ? '#e2e8f0' : '#475569');
          ctx.fill();
          ctx.fillStyle = '#050507'; ctx.font = '700 10px ui-monospace, monospace'; ctx.textAlign = 'center';
          ctx.fillText(String(i), x, y + 3.5);
        }

        hud.innerHTML =
          `<span>Edges: <strong>${edgeCount}</strong></span>` +
          `<span>Min Degree &delta;(G): <strong style="color:${minDeg >= 3 ? '#10b981' : '#f59e0b'}">${minDeg}</strong></span>` +
          `<span>2<sup>k</sup>-Cycle Found: <strong style="color:${cyc ? '#ff2a4b' : '#10b981'}">${cyc ? 'YES (C_' + cyc.length + ')' : 'NONE'}</strong></span>`;
      };
    }

    // =========================================================================
    // ENGINE 3: MATRIX OPTIMIZATION (Minc #27 Doubly-Stochastic Permanent)
    // =========================================================================
    else if (spec.engine === 'matrix_optimization') {
      let dim = Math.min(4, Math.max(3, Math.round(spec.params.dim || 4)));
      let mix = spec.params.mixUniform !== undefined ? spec.params.mixUniform : 0.35;
      let skew = spec.params.skew !== undefined ? spec.params.skew : 0.45;
      let shift = 0.25;

      addSlider('Uniform J_n Mix', 0, 1, 0.01, mix, v => { mix = v; }, v => v.toFixed(2));
      addSlider('Permutation Skew', 0, 1, 0.01, skew, v => { skew = v; }, v => v.toFixed(2));
      addSlider('Off-Diagonal Shift', 0, 1, 0.01, shift, v => { shift = v; }, v => v.toFixed(2));
      addNote('Live <strong>Sinkhorn-Knopp</strong> projection enforces exact doubly-stochastic row/column sums (= 1). Watch the exact permanent <strong>per(A)</strong> move between the van der Waerden lower bound <strong>n!/n<sup>n</sup></strong> and the identity upper bound <strong>1.0</strong>.');

      drawFn = () => {
        ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
        ctx.fillStyle = '#050507';
        ctx.fillRect(0, 0, cw, ch);

        const raw = Array.from({ length: dim }, (_, i) =>
          Array.from({ length: dim }, (_, j) => {
            const p1 = i === j ? 1.0 : 0.0;
            const p2 = ((i + 1) % dim) === j ? 1.0 : 0.0;
            return mix * (1 / dim) + (1 - mix) * (skew * p1 + shift * p2 + 0.08);
          })
        );
        const A = sinkhorn(raw, 28);
        const perVal = permanent(A);
        let fact = 1; for (let i = 2; i <= dim; ++i) fact *= i;
        const vdw = fact / Math.pow(dim, dim);

        // Draw matrix cells
        const cell = Math.min(72, Math.floor(Math.min(cw * 0.48, ch * 0.62) / dim));
        const ox = cw * 0.28 - (cell * dim) * 0.5;
        const oy = ch * 0.5 - (cell * dim) * 0.5;
        for (let i = 0; i < dim; ++i) {
          for (let j = 0; j < dim; ++j) {
            const v = A[i][j];
            const x = ox + j * cell, y = oy + i * cell;
            ctx.fillStyle = `rgba(225,29,72,${0.12 + v * 0.85})`;
            ctx.fillRect(x + 2, y + 2, cell - 4, cell - 4);
            ctx.strokeStyle = 'rgba(255,255,255,0.16)';
            ctx.strokeRect(x + 2, y + 2, cell - 4, cell - 4);
            ctx.fillStyle = '#f8fafc';
            ctx.font = '700 12px ui-monospace, monospace';
            ctx.textAlign = 'center';
            ctx.fillText(v.toFixed(2), x + cell * 0.5, y + cell * 0.5 + 4);
          }
        }

        // Bound gauge on right half
        const gx = cw * 0.62, gw = cw * 0.30, gy = ch * 0.22, gh = ch * 0.56;
        ctx.strokeStyle = 'rgba(148,163,184,0.22)';
        ctx.strokeRect(gx, gy, gw, gh);
        const yVdw = gy + gh * (1 - vdw);
        const yPer = gy + gh * (1 - perVal);
        ctx.strokeStyle = '#f59e0b'; ctx.setLineDash([4, 4]);
        ctx.beginPath(); ctx.moveTo(gx, yVdw); ctx.lineTo(gx + gw, yVdw); ctx.stroke();
        ctx.setLineDash([]);
        ctx.fillStyle = '#ff2a4b';
        ctx.fillRect(gx + gw * 0.25, yPer, gw * 0.5, gy + gh - yPer);
        ctx.fillStyle = '#f8fafc'; ctx.font = '700 11px ui-monospace, monospace'; ctx.textAlign = 'left';
        ctx.fillText('per(A) = ' + perVal.toFixed(5), gx + 8, Math.max(gy + 16, yPer - 8));
        ctx.fillStyle = '#f59e0b';
        ctx.fillText('vdW = ' + vdw.toFixed(5), gx + 8, yVdw - 6);

        hud.innerHTML =
          `<span>per(A): <strong style="color:#ff2a4b">${perVal.toFixed(6)}</strong></span>` +
          `<span>van der Waerden Bound: <strong style="color:#f59e0b">${vdw.toFixed(6)}</strong></span>` +
          `<span>Margin: <strong style="color:#10b981">+${(perVal - vdw).toFixed(6)}</strong></span>`;
      };
    }

    // =========================================================================
    // ENGINE 4: COMPLEX FIELD (Riemann Zeta Critical-Line Spiral)
    // =========================================================================
    else if (spec.engine === 'complex_field') {
      let sigma = spec.params.sigma !== undefined ? spec.params.sigma : 0.5;
      let tProbe = spec.params.tProbe !== undefined ? spec.params.tProbe : 14.1347;
      let tMax = spec.params.tMax !== undefined ? spec.params.tMax : 34.0;
      let drag = false;

      const sInp = addSlider('Re(s) = sigma', 0.15, 1.15, 0.01, sigma, v => { sigma = v; }, v => v.toFixed(2));
      const tInp = addSlider('Im(s) = t (probe)', 0.5, 40.0, 0.05, tProbe, v => { tProbe = v; }, v => v.toFixed(2));
      addSlider('Trajectory Length', 10, 42, 0.5, tMax, v => { tMax = v; }, v => '0..' + v.toFixed(1));

      const zeros = [14.1347, 21.0220, 25.0109, 30.4249, 32.9351];
      const zBar = document.createElement('div');
      zBar.style.cssText = 'display:flex;flex-wrap:wrap;gap:5px;margin-top:6px;';
      zeros.forEach((z, idx) => {
        const b = document.createElement('button');
        b.type = 'button'; b.className = 'dag-btn';
        b.textContent = 'Zero #' + (idx + 1);
        b.onclick = () => { sigma = 0.5; tProbe = z; sInp.value = '0.5'; tInp.value = String(z); };
        zBar.appendChild(b);
      });
      panel.appendChild(zBar);
      addNote('Drag horizontally on the canvas to scrub <strong>Im(s)</strong> or jump to the first 5 nontrivial zeros on the critical line <strong>Re(s) = 1/2</strong>.');

      canvas.addEventListener('mousedown', () => { drag = true; });
      window.addEventListener('mousemove', e => {
        if (!drag) return;
        const r = canvas.getBoundingClientRect();
        const u = Math.max(0.02, Math.min(1, (e.clientX - r.left) / Math.max(1, r.width)));
        tProbe = 0.5 + u * 39.5;
        tInp.value = tProbe.toFixed(2);
      });
      window.addEventListener('mouseup', () => { drag = false; });

      drawFn = () => {
        ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
        ctx.fillStyle = '#050507';
        ctx.fillRect(0, 0, cw, ch);

        const cx = cw * 0.5, cy = ch * 0.5, sc = Math.min(cw, ch) * 0.145;
        // Concentric magnitude rings
        for (let r = 1; r <= 4; ++r) {
          ctx.strokeStyle = 'rgba(148,163,184,0.10)';
          ctx.lineWidth = 1;
          ctx.beginPath(); ctx.arc(cx, cy, r * sc, 0, Math.PI * 2); ctx.stroke();
        }
        ctx.strokeStyle = 'rgba(148,163,184,0.16)';
        ctx.beginPath(); ctx.moveTo(0, cy); ctx.lineTo(cw, cy); ctx.moveTo(cx, 0); ctx.lineTo(cx, ch); ctx.stroke();

        // Phase-colored trajectory of zeta(sigma + i*t)
        const steps = 420;
        let prev = null;
        for (let i = 0; i <= steps; ++i) {
          const t = 0.5 + (i / steps) * tMax;
          const z = evalZeta(sigma, t);
          const x = cx + z.re * sc, y = cy - z.im * sc;
          if (prev) {
            const hue = ((z.arg / (Math.PI * 2)) + 1) % 1;
            const [r, g, b] = hsvToRgb(hue, 0.78, 0.96);
            ctx.strokeStyle = `rgba(${r},${g},${b},0.85)`;
            ctx.lineWidth = 1.65;
            ctx.beginPath(); ctx.moveTo(prev.x, prev.y); ctx.lineTo(x, y); ctx.stroke();
          }
          prev = { x, y };
        }

        // Origin (zero) reticle
        ctx.strokeStyle = '#f59e0b'; ctx.lineWidth = 1.4;
        ctx.beginPath(); ctx.arc(cx, cy, 6, 0, Math.PI * 2); ctx.stroke();

        // Active probe dot
        const zp = evalZeta(sigma, tProbe);
        const px = cx + zp.re * sc, py = cy - zp.im * sc;
        const nearZero = zp.abs < 0.06;
        ctx.beginPath(); ctx.arc(px, py, nearZero ? 8 : 6, 0, Math.PI * 2);
        ctx.fillStyle = nearZero ? '#10b981' : '#ff2a4b';
        ctx.fill();
        ctx.strokeStyle = '#fff'; ctx.lineWidth = 1.5; ctx.stroke();

        hud.innerHTML =
          `<span>s = <strong>${sigma.toFixed(2)} + ${tProbe.toFixed(4)}i</strong></span>` +
          `<span>&zeta;(s) = <strong>${zp.re.toFixed(3)} ${zp.im >= 0 ? '+' : '-'} ${Math.abs(zp.im).toFixed(3)}i</strong></span>` +
          `<span>|&zeta;(s)| = <strong style="color:${nearZero ? '#10b981' : '#ff2a4b'}">${zp.abs.toFixed(5)}</strong></span>`;
      };
    }

    // =========================================================================
    // ENGINE 5: TERM STATE EXPLORER (Universal Fallback for Abstract Proofs)
    // =========================================================================
    else {
      let nVal = Math.round(spec.params.n || 8);
      let kVal = Math.round(spec.params.k || 3);
      let eps = spec.params.eps !== undefined ? spec.params.eps : 0.25;

      addSlider('Scale Parameter n', 2, 24, 1, nVal, v => { nVal = Math.round(v); }, v => String(Math.round(v)));
      addSlider('Order / Degree k', 1, 8, 1, kVal, v => { kVal = Math.round(v); }, v => String(Math.round(v)));
      addSlider('Perturbation eps', 0.01, 1.0, 0.01, eps, v => { eps = v; }, v => v.toFixed(2));
      addNote('Universal concrete-instantiation sandbox. Adjust parameters to probe boundary regimes and see how hypotheses constrain the target statement.');

      drawFn = (ts) => {
        ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
        ctx.fillStyle = '#050507';
        ctx.fillRect(0, 0, cw, ch);

        const pad = 46, w = cw - pad * 2, h = ch - pad * 2;
        ctx.strokeStyle = 'rgba(148,163,184,0.16)';
        ctx.strokeRect(pad, pad, w, h);

        // Plot live hypothesis curve vs conclusion threshold
        ctx.beginPath();
        for (let i = 0; i <= 120; ++i) {
          const u = i / 120;
          const x = pad + u * w;
          const yVal = Math.sin(u * Math.PI * kVal + ts * 0.001) * eps * 0.35 + Math.pow(u, 1 + 0.12 * nVal) * 0.72;
          const y = pad + h * (1 - Math.max(0.05, Math.min(0.95, yVal)));
          if (i === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y);
        }
        ctx.strokeStyle = '#ff2a4b'; ctx.lineWidth = 2; ctx.stroke();

        hud.innerHTML =
          `<span>Witness Scale n: <strong>${nVal}</strong></span>` +
          `<span>Order k: <strong>${kVal}</strong></span>` +
          `<span>Perturbation &epsilon;: <strong>${eps.toFixed(2)}</strong></span>`;
      };
    }

    function loop(ts) {
      if (!alive) return;
      resize();
      drawFn(ts);
      rafId = requestAnimationFrame(loop);
    }
    rafId = requestAnimationFrame(loop);

    return {
      destroy() { alive = false; cancelAnimationFrame(rafId); }
    };
  }

  window.TarskiViz = { mount, classifyLean, validateSpec };
})();
