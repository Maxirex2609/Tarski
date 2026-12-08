/* TARSKI Truth Layer — 120 FPS Mathematical 3D Proof Graph (Any-Color Theme + Harmonic Click Waves + Hide UI) */
(function () {
  'use strict';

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

  // ---- Color Theme Synthesis (turns ANY chosen hex color into a harmonious mathematical palette) ----
  function hexToRgb(hex) {
    const m = /^#?([0-9a-f]{6})$/i.exec(String(hex || '').trim());
    if (!m) return [0.345, 0.769, 0.867];
    const n = parseInt(m[1], 16);
    return [((n >> 16) & 255) / 255, ((n >> 8) & 255) / 255, (n & 255) / 255];
  }
  function rgbToHsl(r, g, b) {
    const mx = Math.max(r, g, b), mn = Math.min(r, g, b), l = (mx + mn) * 0.5;
    let h = 0, s = 0;
    if (mx !== mn) {
      const d = mx - mn;
      s = l > 0.5 ? d / (2 - mx - mn) : d / (mx + mn);
      if (mx === r) h = (g - b) / d + (g < b ? 6 : 0);
      else if (mx === g) h = (b - r) / d + 2;
      else h = (r - g) / d + 4;
      h /= 6;
    }
    return [h, s, l];
  }
  function hslToRgb(h, s, l) {
    h = ((h % 1) + 1) % 1;
    if (s === 0) return [l, l, l];
    const q = l < 0.5 ? l * (1 + s) : l + s - l * s, p = 2 * l - q;
    const f = (t) => {
      t = ((t % 1) + 1) % 1;
      if (t < 1 / 6) return p + (q - p) * 6 * t;
      if (t < 1 / 2) return q;
      if (t < 2 / 3) return p + (q - p) * (2 / 3 - t) * 6;
      return p;
    };
    return [f(h + 1 / 3), f(h), f(h - 1 / 3)];
  }
  function buildThemeFromHex(hex) {
    const rgb = hexToRgb(hex);
    const hsl = rgbToHsl(rgb[0], rgb[1], rgb[2]);
    const h = hsl[0], s = Math.max(0.45, Math.min(0.92, hsl[1])), l = Math.max(0.46, Math.min(0.70, hsl[2]));
    return {
      hex: hex,
      primary: hslToRgb(h, s, l),
      secondary: hslToRgb(h + 0.11, s * 0.85, l * 0.92),
      crit: hslToRgb(h + 0.48, Math.min(0.95, s + 0.1), 0.62),      // complementary highlight for critical spine
      axiom: hslToRgb(h + 0.16, Math.min(0.95, s + 0.08), 0.68),    // warm harmonic for axioms
      bgTint: hslToRgb(h, s * 0.55, 0.16),
      core: [0.98, 0.99, 1.00]
    };
  }

  const DEFAULT_HEXES = ['#58c4dd', '#f0c05a', '#34d399', '#c084fc', '#fb7185', '#60a5fa'];

  const LAYOUTS = [
    { id: 0, key: 'spiral',     label: 'Spiral' },
    { id: 1, key: 'concentric', label: 'Concentric' },
    { id: 2, key: 'clusters',   label: 'Clusters' },
    { id: 3, key: 'funnel',     label: 'Funnel' },
    { id: 4, key: 'radial',     label: 'Radial' }
  ];

  // ---- Unit Quaternion Math (Unconstrained 360° Free Orbit) ----
  function qNorm(q) { const l = Math.hypot(q[0], q[1], q[2], q[3]) || 1; return [q[0] / l, q[1] / l, q[2] / l, q[3] / l]; }
  function qMul(a, b) {
    return [
      a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1],
      a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0],
      a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3],
      a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2]
    ];
  }
  function qAxisAngle(ax, ay, az, rad) { const h = rad * 0.5, s = Math.sin(h); return [ax * s, ay * s, az * s, Math.cos(h)]; }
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
    const ix = qw * v[0] + qy * v[2] - qz * v[1], iy = qw * v[1] + qz * v[0] - qx * v[2], iz = qw * v[2] + qx * v[1] - qy * v[0];
    const iw = -qx * v[0] - qy * v[1] - qz * v[2];
    return [
      ix * qw + iw * -qx + iy * -qz - iz * -qy,
      iy * qw + iw * -qy + iz * -qx - ix * -qz,
      iz * qw + iw * -qz + ix * -qy - iy * -qx
    ];
  }

  let glCanvas = null, hudCanvas = null, gl = null, hudCtx = null;
  let nodes = [], edges = [], adjOut = [], adjIn = [];
  let targetIdx = 0, maxDepth = 1, proofDNA = null, theme = null;
  let searchQuery = '';
  let activeLayout = 0, prevLayout = 0, morphBlend = 1.0;
  let is2D = false, blend2D = 0.0;
  let traceActive = false, traceProgress = 1.0;
  let hoverIdx = -1, selectedIdx = -1;
  let coneMask = null, uiHidden = false;

  // Interactive Mathematical Click Waves (up to 4 simultaneous harmonic ripples!)
  const clickWaves = []; // { sx, sy, ndcX, ndcY, t, isNode, label }
  let gpuWavePos = [0, 0], gpuWaveAge = 9.0;

  const initQ = qNorm(qMul(qAxisAngle(0, 1, 0, 0.42), qAxisAngle(1, 0, 0, -0.32)));
  const cam = {
    q: initQ.slice(), tq: initQ.slice(),
    dist: 3.15, tdist: 3.15,
    panX: 0, panY: 0, panZ: 0, tpanX: 0, tpanY: 0, tpanZ: 0,
    vx: 0, vy: 0, autoSpin: 0.035
  };

  let dragging = false, dragMode = 'orbit', lastX = 0, lastY = 0, downX = 0, downY = 0;
  let pointerNdcX = 0, pointerNdcY = 0, pointerActive = false;
  let viewProj = new Float32Array(16), projArr = null;

  let progBg, progField, progEdges, progNodes, progBright, progBlur, progComp;
  let vaoQuad, vaoField, vaoEdges, vaoNodes;
  let vboFieldPosA, vboFieldPosB, vboNodePosA, vboNodePosB, vboNodeMeta, vboEdgePosA, vboEdgePosB;
  let fieldCount = 26000, edgeVertCount = 0;
  let fboScene, texScene, fboBloomA, texBloomA, fboBloomB, texBloomB;
  let fbW = 0, fbH = 0, bloomW = 0, bloomH = 0, useFloatFBO = false;
  let layoutNodePos = [], layout2DPos = null, layoutFieldPos = [], layoutEdgePos = [];
  let lastTs = 0, fpsSmooth = 120, metaPlateEl = null;

  function injectStyles() {
    if (document.getElementById('tarski-dag-math-css')) return;
    const st = document.createElement('style');
    st.id = 'tarski-dag-math-css';
    st.textContent =
      '.dag-stage{position:relative;}\n' +
      '.dag-stage .dag-toolbar,.dag-stage .dag-ign-bar{display:none!important;}\n' +
      '.dag-wrap{position:relative;background:#04060c!important;height:680px!important;overflow:hidden;border:1px solid rgba(255,255,255,0.09)!important;border-radius:6px;box-shadow:0 24px 64px rgba(0,0,0,0.55);}\n' +
      '.dag-stage.fs,.dag-stage:fullscreen{position:fixed!important;inset:0!important;z-index:99999!important;width:100vw!important;height:100vh!important;padding:0!important;background:#04060c!important;}\n' +
      '.dag-stage.fs .dag-wrap,.dag-stage:fullscreen .dag-wrap{height:100vh!important;border:0!important;border-radius:0!important;}\n' +
      '.dag-glass-tl{position:absolute;top:16px;left:16px;z-index:20;pointer-events:none;padding:9px 13px;background:rgba(5,8,15,0.64);backdrop-filter:blur(22px);-webkit-backdrop-filter:blur(22px);border:1px solid rgba(255,255,255,0.09);border-radius:6px;transition:opacity 200ms;}\n' +
      '.dag-glass-kicker{font-family:ui-monospace,SFMono-Regular,Menlo,monospace;font-size:9.5px;letter-spacing:0.15em;text-transform:uppercase;color:rgba(226,232,240,0.72);display:flex;align-items:center;gap:7px;}\n' +
      '.dag-glass-dot{width:6px;height:6px;border-radius:50%;display:inline-block;background:var(--dag-accent,#58c4dd);box-shadow:0 0 8px var(--dag-accent,#58c4dd);}\n' +
      '.dag-glass-stats{margin-top:4px;font-family:ui-monospace,SFMono-Regular,Menlo,monospace;font-size:10.5px;font-variant-numeric:tabular-nums;color:rgba(248,250,252,0.88);letter-spacing:0.04em;}\n' +
      '.dag-glass-tr{position:absolute;top:16px;right:16px;z-index:30;display:flex;align-items:center;gap:6px;}\n' +
      '.dag-icon-btn{appearance:none;border:1px solid rgba(255,255,255,0.12);background:rgba(5,8,15,0.68);backdrop-filter:blur(20px);-webkit-backdrop-filter:blur(20px);color:rgba(226,232,240,0.86);font:500 10px/1 ui-monospace,SFMono-Regular,Menlo,monospace;letter-spacing:0.12em;text-transform:uppercase;padding:8px 11px;border-radius:5px;cursor:pointer;transition:border-color 150ms,background 150ms,color 150ms;}\n' +
      '.dag-icon-btn:hover{border-color:var(--dag-accent,#58c4dd);background:rgba(255,255,255,0.08);color:#fff;}\n' +
      '.dag-dock{position:absolute;left:50%;bottom:16px;transform:translateX(-50%);z-index:30;display:flex;align-items:center;gap:2px;padding:4px 7px;background:rgba(5,8,15,0.72);backdrop-filter:blur(24px);-webkit-backdrop-filter:blur(24px);border:1px solid rgba(255,255,255,0.11);border-radius:7px;box-shadow:0 16px 48px rgba(0,0,0,0.65);max-width:calc(100% - 24px);overflow-x:auto;transition:opacity 200ms,transform 200ms;}\n' +
      '.dag-dock input[type=text]{width:138px;background:rgba(255,255,255,0.04);border:1px solid rgba(255,255,255,0.10);border-radius:4px;padding:6px 9px;color:#f8fafc;font:400 11px/1 ui-monospace,SFMono-Regular,Menlo,monospace;outline:none;transition:border-color 150ms,width 180ms;}\n' +
      '.dag-dock input[type=text]:focus{border-color:var(--dag-accent,#58c4dd);width:176px;}\n' +
      '.dag-color-wrap{display:flex;align-items:center;gap:4px;padding:0 4px;}\n' +
      '.dag-color-pick{width:22px;height:22px;padding:0;border:1px solid rgba(255,255,255,0.28);border-radius:4px;background:transparent;cursor:pointer;}\n' +
      '.dag-color-pick::-webkit-color-swatch-wrapper{padding:1px;}\n' +
      '.dag-color-pick::-webkit-color-swatch{border:0;border-radius:2px;}\n' +
      '.dag-dock button{position:relative;appearance:none;border:1px solid transparent;background:transparent;color:rgba(203,213,225,0.76);font:500 10px/1 ui-monospace,SFMono-Regular,Menlo,monospace;letter-spacing:0.10em;text-transform:uppercase;padding:7px 9px;border-radius:4px;cursor:pointer;white-space:nowrap;transition:color 150ms,background 150ms,border-color 150ms;}\n' +
      '.dag-dock button:hover{color:#fff;background:rgba(255,255,255,0.07);}\n' +
      '.dag-dock button.active{color:#fff;background:rgba(255,255,255,0.09);border-color:rgba(255,255,255,0.22);}\n' +
      '.dag-dock button.active::after{content:"";position:absolute;left:22%;right:22%;bottom:2px;height:1.5px;background:var(--dag-accent,#58c4dd);box-shadow:0 0 8px var(--dag-accent,#58c4dd);}\n' +
      '.dag-dock-sep{width:1px;height:16px;background:rgba(255,255,255,0.11);margin:0 4px;flex-shrink:0;}\n' +
      '.dag-wrap.ui-hidden .dag-glass-tl,.dag-wrap.ui-hidden .dag-dock,.dag-wrap.ui-hidden .dag-hide-target{opacity:0!important;pointer-events:none!important;}\n' +
      '#dag-hud{margin-top:8px;font-family:ui-monospace,SFMono-Regular,Menlo,monospace;font-size:11px;color:rgba(148,163,184,0.88);letter-spacing:0.03em;}\n';
    document.head.appendChild(st);
  }

  function parseGraph() {
    if (typeof DAG_DATA === 'undefined' || !DAG_DATA || !DAG_DATA.nodes) return false;
    nodes = []; edges = [];
    const idToIdx = new Map();
    let maxD = 0, critCount = 0, axiomCount = 0;
    const areaMap = new Map();

    for (let i = 0; i < DAG_DATA.nodes.length; ++i) {
      const raw = DAG_DATA.nodes[i];
      const id = String(raw.id !== undefined ? raw.id : i);
      const name = String(raw.name || raw.label || id);
      const depth = Number(raw.depth !== undefined ? raw.depth : (raw.layer || 0)) || 0;
      const isTarget = !!(raw.is_target || raw.target || raw.isTarget || raw.kind === 'target' || (i === 0 && raw.depth === 0 && raw.role === 'target'));
      const isAxiom = !!(raw.is_axiom || raw.axiom || raw.kind === 'axiom' || raw.role === 'axiom');
      const isCrit = !!(raw.is_critical || raw.critical || raw.crit || raw.on_critical_path || isTarget);
      const area = String(raw.area || raw.module || (name.indexOf('.') > 0 ? name.split('.')[0] : 'core'));
      if (!areaMap.has(area)) areaMap.set(area, areaMap.size);
      if (depth > maxD) maxD = depth;
      if (isCrit) critCount++;
      if (isAxiom) axiomCount++;
      const idx = nodes.length;
      idToIdx.set(id, idx);
      nodes.push({ idx, id, name, depth, isTarget, isAxiom, isCrit, area, areaIdx: areaMap.get(area), degIn: 0, degOut: 0 });
    }

    targetIdx = nodes.findIndex(n => n.isTarget);
    if (targetIdx < 0) {
      let best = 0;
      for (let i = 1; i < nodes.length; ++i) if (nodes[i].depth > nodes[best].depth) best = i;
      targetIdx = best;
      if (nodes[targetIdx]) { nodes[targetIdx].isTarget = true; nodes[targetIdx].isCrit = true; }
    }

    adjOut = Array.from({ length: nodes.length }, () => []);
    adjIn = Array.from({ length: nodes.length }, () => []);
    const rawEdges = DAG_DATA.edges || [];
    for (let i = 0; i < rawEdges.length; ++i) {
      const e = rawEdges[i];
      const u = Array.isArray(e) ? idToIdx.get(String(e[0])) : idToIdx.get(String(e.from !== undefined ? e.from : e.source));
      const v = Array.isArray(e) ? idToIdx.get(String(e[1])) : idToIdx.get(String(e.to !== undefined ? e.to : e.target));
      if (u === undefined || v === undefined || u === v) continue;
      const isCrit = !!(e.is_critical || e.critical || (nodes[u].isCrit && nodes[v].isCrit));
      edges.push({ u, v, isCrit });
      adjOut[u].push(v); adjIn[v].push(u);
      nodes[u].degOut++; nodes[v].degIn++;
    }

    maxDepth = Math.max(1, maxD);
    coneMask = new Uint8Array(nodes.length);

    const targetName = (nodes[targetIdx] && nodes[targetIdx].name) || (DAG_DATA.target) || 'TarskiProof';
    const h = hashStr(targetName + '|' + nodes.length + '|' + edges.length + '|' + maxDepth + '|' + areaMap.size);
    const rng = mulberry32(h);
    const branching = edges.length / Math.max(1, nodes.length);
    const areaCount = Math.max(1, areaMap.size);

    let defaultLayout = h % 5;
    if (/poincare|smooth|manifold|sphere|topo|geom/i.test(targetName)) defaultLayout = (h % 2 === 0) ? 2 : 0;
    else if (/erdos|prime|number|basis|mod|arith|residue/i.test(targetName)) defaultLayout = (h % 2 === 0) ? 1 : 4;
    else if (/false|disproof|counterexample|contra/i.test(targetName) && branching < 2.2) defaultLayout = 3;
    else if (areaCount >= 8 && nodes.length > 250) defaultLayout = 0;

    let savedHex = DEFAULT_HEXES[(h >>> 3) % DEFAULT_HEXES.length];
    try { const s = localStorage.getItem('tarski_dag_color'); if (s && /^#[0-9a-f]{6}$/i.test(s)) savedHex = s; } catch (_) {}
    theme = buildThemeFromHex(savedHex);

    proofDNA = { hash: h, seed: h % 9973, targetName, defaultLayout, arms: 3 + (h % 4), twist: 2.4 + rng() * 2.1, areaCount };
    activeLayout = defaultLayout; prevLayout = defaultLayout; morphBlend = 1.0;
    buildAllLayouts();
    return true;
  }

  function buildAllLayouts() {
    const N = nodes.length, arms = proofDNA.arms, twist = proofDNA.twist;
    layoutNodePos = [0, 1, 2, 3, 4].map(() => new Float32Array(N * 3));
    layout2DPos = new Float32Array(N * 3);

    const depthBuckets = new Map();
    for (let i = 0; i < N; ++i) {
      const d = nodes[i].depth;
      if (!depthBuckets.has(d)) depthBuckets.set(d, []);
      depthBuckets.get(d).push(i);
    }
    const rankInDepth = new Float32Array(N);
    depthBuckets.forEach((arr) => { for (let k = 0; k < arr.length; ++k) rankInDepth[arr[k]] = (k + 0.5) / arr.length; });

    const numClusters = Math.min(5, Math.max(3, Math.min(proofDNA.areaCount, 5)));
    const clusterCenters = [];
    const prng = mulberry32(proofDNA.hash ^ 0x9E3779B9);
    for (let p = 0; p < numClusters; ++p) {
      const a = (p / numClusters) * Math.PI * 2 + 0.35;
      const rad = 0.55 + prng() * 0.45;
      clusterCenters.push([Math.cos(a) * rad, Math.sin(a) * rad]);
    }

    for (let i = 0; i < N; ++i) {
      const n = nodes[i];
      const rng = mulberry32(proofDNA.hash ^ Math.imul(i + 1, 2654435761));
      const tDepth = n.isTarget ? 0.0 : Math.min(1.0, Math.max(0.04, (maxDepth - n.depth) / maxDepth));
      const rNorm = n.isTarget ? 0.0 : (n.isAxiom ? 0.88 + rng() * 0.22 : (0.12 + 0.84 * Math.pow(tDepth, 0.78)));
      const rank = rankInDepth[i];

      const arm = n.areaIdx % arms;
      const spiralA = (arm / arms) * Math.PI * 2 + rNorm * twist + (rng() - 0.5) * (0.36 + 0.34 * rNorm);
      const rad0 = n.isTarget ? 0.0 : (0.08 + rNorm * 1.40);
      layoutNodePos[0][i * 3 + 0] = Math.cos(spiralA) * rad0;
      layoutNodePos[0][i * 3 + 1] = (rng() - 0.5) * (0.26 * Math.exp(-rNorm * 2.5) + 0.05) + (n.isCrit ? 0.03 : 0);
      layoutNodePos[0][i * 3 + 2] = Math.sin(spiralA) * rad0;

      const band = Math.floor(rNorm * 8) / 8;
      const rad1 = n.isTarget ? 0.0 : (0.26 + band * 1.18 + (rng() - 0.5) * 0.038);
      const ang1 = rank * Math.PI * 2 + band * 2.1 + (rng() - 0.5) * 0.1;
      const x1 = Math.cos(ang1) * rad1, z1 = Math.sin(ang1) * rad1;
      layoutNodePos[1][i * 3 + 0] = x1;
      layoutNodePos[1][i * 3 + 1] = (rng() - 0.5) * (n.isTarget ? 0.0 : 0.028) + z1 * 0.16;
      layoutNodePos[1][i * 3 + 2] = z1 * 0.98;

      const pc = clusterCenters[n.areaIdx % numClusters];
      const h2 = n.isTarget ? 1.05 : (-0.95 + (1.0 - rNorm) * 1.92);
      const sp2 = n.isTarget ? 0.0 : (0.13 + 0.26 * Math.pow(rNorm, 0.9));
      const a2 = rng() * Math.PI * 2, r2 = Math.sqrt(rng()) * sp2;
      layoutNodePos[2][i * 3 + 0] = n.isTarget ? 0.0 : (pc[0] + (h2 + 0.95) * 0.18 + Math.cos(a2) * r2);
      layoutNodePos[2][i * 3 + 1] = h2;
      layoutNodePos[2][i * 3 + 2] = n.isTarget ? 0.0 : (pc[1] + Math.sin(a2) * r2);

      const z3 = n.isTarget ? -1.25 : (-1.15 + rNorm * 2.55);
      const fR = n.isTarget ? 0.0 : (0.12 + Math.pow(rNorm, 1.35) * 1.28);
      const ang3 = rank * Math.PI * 2 + rNorm * 5.2 + (rng() - 0.5) * 0.16;
      layoutNodePos[3][i * 3 + 0] = Math.cos(ang3) * fR;
      layoutNodePos[3][i * 3 + 1] = Math.sin(ang3) * fR;
      layoutNodePos[3][i * 3 + 2] = z3;

      const rays = 6 + (proofDNA.hash % 4);
      const rayIdx = n.areaIdx % rays;
      const phi = (rayIdx / rays) * Math.PI * 2 + (rng() - 0.5) * 0.12;
      const elev = ((rayIdx % 3) - 1) * 0.42 + (rng() - 0.5) * 0.14;
      const rad4 = n.isTarget ? 0.0 : (0.16 + rNorm * 1.44);
      layoutNodePos[4][i * 3 + 0] = Math.cos(phi) * Math.cos(elev) * rad4 + Math.sin(rNorm * 9.0 + rayIdx) * 0.07;
      layoutNodePos[4][i * 3 + 1] = Math.sin(elev) * rad4 + Math.cos(rNorm * 7.0 + rayIdx) * 0.05;
      layoutNodePos[4][i * 3 + 2] = Math.sin(phi) * Math.cos(elev) * rad4;

      layout2DPos[i * 3 + 0] = n.isTarget ? 0.0 : (rank - 0.5) * 2.55;
      layout2DPos[i * 3 + 1] = n.isTarget ? 1.0 : (1.0 - rNorm) * 1.9 - 0.95;
      layout2DPos[i * 3 + 2] = 0.0;
    }

    layoutFieldPos = [0, 1, 2, 3, 4].map(() => new Float32Array(fieldCount * 3));
    const drng = mulberry32(proofDNA.hash ^ 0xCAFEBABE);
    for (let i = 0; i < fieldCount; ++i) {
      const u1 = drng(), u2 = drng(), u3 = drng(), u4 = drng();
      const rNorm = Math.pow(u1, 0.72);
      const a0 = ((i % arms) / arms) * Math.PI * 2 + rNorm * twist + (u2 - 0.5) * (0.36 + 0.45 * rNorm);
      const rad0 = 0.04 + rNorm * 1.65;
      layoutFieldPos[0][i * 3 + 0] = Math.cos(a0) * rad0;
      layoutFieldPos[0][i * 3 + 1] = (u3 - 0.5) * (0.28 * Math.exp(-rNorm * 2.4) + 0.04);
      layoutFieldPos[0][i * 3 + 2] = Math.sin(a0) * rad0;

      const lane = Math.floor(u1 * 18) / 18;
      const rad1 = 0.24 + lane * 1.44 + (u2 - 0.5) * 0.016;
      const a1 = u3 * Math.PI * 2, x1 = Math.cos(a1) * rad1, z1 = Math.sin(a1) * rad1;
      layoutFieldPos[1][i * 3 + 0] = x1;
      layoutFieldPos[1][i * 3 + 1] = (u4 - 0.5) * 0.012 + z1 * 0.16;
      layoutFieldPos[1][i * 3 + 2] = z1 * 0.98;

      const pc = clusterCenters[i % numClusters];
      const h2 = -1.1 + u1 * 2.25, tap = 0.30 * (1.0 - (h2 + 1.1) / 2.9) + 0.06;
      const a2 = u2 * Math.PI * 2, r2 = Math.pow(u3, 0.55) * tap;
      layoutFieldPos[2][i * 3 + 0] = pc[0] + (h2 + 1.1) * 0.18 + Math.cos(a2) * r2;
      layoutFieldPos[2][i * 3 + 1] = h2;
      layoutFieldPos[2][i * 3 + 2] = pc[1] + Math.sin(a2) * r2;

      const z3 = -1.35 + u1 * 2.95, rad3 = 0.08 + Math.pow(u1, 1.28) * 1.54 + (u2 - 0.5) * 0.08;
      const a3 = u3 * Math.PI * 2 + u1 * 4.6;
      layoutFieldPos[3][i * 3 + 0] = Math.cos(a3) * rad3;
      layoutFieldPos[3][i * 3 + 1] = Math.sin(a3) * rad3;
      layoutFieldPos[3][i * 3 + 2] = z3;

      const rays = 6 + (proofDNA.hash % 4), rayIdx = i % rays;
      const phi = (rayIdx / rays) * Math.PI * 2 + (u2 - 0.5) * (0.07 + 0.18 * u1);
      const elev = ((rayIdx % 3) - 1) * 0.42 + (u3 - 0.5) * (0.08 + 0.22 * u1);
      const rad4 = 0.06 + Math.pow(u1, 0.85) * 1.66;
      layoutFieldPos[4][i * 3 + 0] = Math.cos(phi) * Math.cos(elev) * rad4;
      layoutFieldPos[4][i * 3 + 1] = Math.sin(elev) * rad4;
      layoutFieldPos[4][i * 3 + 2] = Math.sin(phi) * Math.cos(elev) * rad4;
    }

    const SUB = 4, maxDrawEdges = Math.min(edges.length, 4500);
    edgeVertCount = maxDrawEdges * SUB * 2;
    layoutEdgePos = [0, 1, 2, 3, 4].map(() => new Float32Array(edgeVertCount * 3));
    for (let m = 0; m < 5; ++m) {
      const np = layoutNodePos[m], ep = layoutEdgePos[m];
      let ptr = 0;
      for (let ei = 0; ei < maxDrawEdges; ++ei) {
        const e = edges[ei];
        const ux = np[e.u * 3], uy = np[e.u * 3 + 1], uz = np[e.u * 3 + 2];
        const vx = np[e.v * 3], vy = np[e.v * 3 + 1], vz = np[e.v * 3 + 2];
        const mx = (ux + vx) * 0.5 * 1.07, my = (uy + vy) * 0.5 + 0.06, mz = (uz + vz) * 0.5 * 1.07;
        for (let s = 0; s < SUB; ++s) {
          const t0 = s / SUB, t1 = (s + 1) / SUB;
          const a0 = (1 - t0) * (1 - t0), b0 = 2 * (1 - t0) * t0, c0 = t0 * t0;
          const a1 = (1 - t1) * (1 - t1), b1 = 2 * (1 - t1) * t1, c1 = t1 * t1;
          ep[ptr++] = a0 * ux + b0 * mx + c0 * vx; ep[ptr++] = a0 * uy + b0 * my + c0 * vy; ep[ptr++] = a0 * uz + b0 * mz + c0 * vz;
          ep[ptr++] = a1 * ux + b1 * mx + c1 * vx; ep[ptr++] = a1 * uy + b1 * my + c1 * vy; ep[ptr++] = a1 * uz + b1 * mz + c1 * vz;
        }
      }
    }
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
    out[0] = xx; out[1] = yx; out[2] = zx; out[3] = 0;
    out[4] = xy; out[5] = yy; out[6] = zy; out[7] = 0;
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

  function compileShader(type, src) {
    const sh = gl.createShader(type); gl.shaderSource(sh, src); gl.compileShader(sh);
    if (!gl.getShaderParameter(sh, gl.COMPILE_STATUS)) { console.error(gl.getShaderInfoLog(sh)); gl.deleteShader(sh); return null; }
    return sh;
  }
  function createProg(vsSrc, fsSrc) {
    const vs = compileShader(gl.VERTEX_SHADER, vsSrc), fs = compileShader(gl.FRAGMENT_SHADER, fsSrc);
    if (!vs || !fs) return null;
    const p = gl.createProgram(); gl.attachShader(p, vs); gl.attachShader(p, fs); gl.linkProgram(p);
    gl.deleteShader(vs); gl.deleteShader(fs);
    return gl.getProgramParameter(p, gl.LINK_STATUS) ? p : null;
  }

  const VS_FULL = `#version 300 es
precision highp float;
const vec2 POS[3] = vec2[3](vec2(-1.0,-1.0), vec2(3.0,-1.0), vec2(-1.0,3.0));
out vec2 vUv;
void main() { vec2 p = POS[gl_VertexID]; vUv = p * 0.5 + 0.5; gl_Position = vec4(p, 0.0, 1.0); }`;

  // Clean Mathematical Blueprint / Harmonic Field Background (zero space/stars!)
  const FS_BG = `#version 300 es
precision highp float;
in vec2 vUv;
out vec4 fragColor;
uniform vec2 uRes, uWavePos;
uniform float uTime, uWaveAge;
uniform vec3 uBgTint, uAccent;
void main() {
  vec2 uv = (gl_FragCoord.xy - 0.5 * uRes) / min(uRes.x, uRes.y);
  float r = length(uv);
  vec3 col = vec3(0.014, 0.018, 0.032) + uBgTint * exp(-r * r * 2.4) * 0.65;

  // Subtle mathematical polar / blueprint coordinate reticle
  float rings = exp(-abs(fract(r * 4.5) - 0.5) * 42.0) * 0.045 * smoothstep(1.2, 0.1, r);
  vec2 g = abs(fract(uv * 6.0) - 0.5);
  float grid = exp(-min(g.x, g.y) * 55.0) * 0.028 * smoothstep(1.1, 0.15, r);
  col += uAccent * (rings + grid);

  // Damped harmonic wave interference on click: A * exp(-gamma * d) * cos(k*d - w*t)
  if (uWaveAge < 3.2) {
    vec2 wUv = uWavePos * vec2(uRes.x / min(uRes.x, uRes.y), uRes.y / min(uRes.x, uRes.y)) * 0.5;
    float d = length(uv - wUv);
    float front = uWaveAge * 0.68;
    float env = exp(-abs(d - front) * 14.0) * exp(-uWaveAge * 1.15);
    float harmonic = pow(0.5 + 0.5 * cos((d - front) * 42.0), 4.0);
    col += uAccent * env * (0.45 + 0.75 * harmonic) * 0.55;
  }
  fragColor = vec4(col, 1.0);
}`;

  // Phase-space deduction field particles (reacts to mathematical harmonic click wave!)
  const VS_FIELD = `#version 300 es
precision highp float;
layout(location=0) in vec3 aPosA;
layout(location=1) in vec3 aPosB;
layout(location=2) in vec4 aSeed;
uniform mat4 uVP;
uniform float uTime, uMorph, uBlend2D, uDpr, uPtrActive, uTrace, uWaveAge;
uniform vec2 uPointer, uWavePos;
out vec4 vSeed;
out float vDepth, vPulse;
void main() {
  vec3 p = mix(aPosA, aPosB, uMorph);
  float r = length(p.xz) + 0.08;
  float ang = uTime * (0.045 + aSeed.y * 0.09) / (0.4 + r * 0.85);
  float ca = cos(ang), sa = sin(ang);
  vec3 q = vec3(p.x * ca - p.z * sa, p.y, p.x * sa + p.z * ca);
  q.y += sin(uTime * 0.6 + aSeed.x * 36.0 + r * 3.0) * 0.014;
  q.z *= (1.0 - uBlend2D * 0.88);
  vec4 clip = uVP * vec4(q, 1.0);
  vec2 ndc = clip.xy / max(0.001, clip.w);

  // Harmonic wave displacement from click point
  float wAmp = 0.0;
  if (uWaveAge < 3.2) {
    vec2 dw = ndc - uWavePos;
    float wd = length(dw) + 0.001;
    float front = uWaveAge * 1.1;
    float env = exp(-abs(wd - front) * 8.0) * exp(-uWaveAge * 1.1);
    float osc = cos((wd - front) * 28.0) * env;
    clip.xy += (dw / wd) * osc * 0.075 * clip.w;
    wAmp = abs(env) * 1.5;
  }

  gl_Position = clip;
  vDepth = clamp(1.0 / max(0.3, clip.w), 0.12, 1.6);
  vSeed = aSeed;
  float waveR = uTrace * 1.9;
  float trP = exp(-abs(r - waveR) * 7.5) * step(0.01, uTrace) * step(uTrace, 0.99);
  vPulse = clamp(trP + wAmp, 0.0, 2.0);
  gl_PointSize = clamp((0.75 + aSeed.z * 1.7) * vDepth * uDpr * (1.0 + vPulse * 0.9), 1.0, 5.5);
}`;

  const FS_FIELD = `#version 300 es
precision highp float;
in vec4 vSeed;
in float vDepth, vPulse;
uniform vec3 uFieldA, uFieldB, uCoreCol;
uniform float uTime;
out vec4 fragColor;
void main() {
  vec2 d = gl_PointCoord - 0.5;
  float r2 = dot(d, d);
  if (r2 > 0.25) discard;
  float core = exp(-r2 * 36.0);
  vec3 col = mix(mix(uFieldA, uFieldB, vSeed.w), uCoreCol, clamp(core * 0.55 + vPulse * 0.55, 0.0, 1.0));
  float alpha = core * (0.20 + 0.34 * vDepth) * (1.0 + vPulse * 1.6);
  fragColor = vec4(col * alpha, alpha);
}`;

  const VS_EDGES = `#version 300 es
precision highp float;
layout(location=0) in vec3 aPosA;
layout(location=1) in vec3 aPosB;
layout(location=2) in vec3 aMeta;
uniform mat4 uVP;
uniform float uMorph, uBlend2D;
out vec3 vMeta;
void main() {
  vec3 p = mix(aPosA, aPosB, uMorph);
  p.z *= (1.0 - uBlend2D * 0.95);
  gl_Position = uVP * vec4(p, 1.0);
  vMeta = aMeta;
}`;

  const FS_EDGES = `#version 300 es
precision highp float;
in vec3 vMeta;
uniform float uTime, uDim;
uniform vec3 uCritCol, uBaseCol;
out vec4 fragColor;
void main() {
  float pulse = pow(max(0.0, sin((vMeta.x * 6.2831 - uTime * (1.3 + vMeta.y * 1.1) + vMeta.z * 6.2831))), 12.0);
  vec3 col = mix(uBaseCol, uCritCol, vMeta.y);
  float a = mix(0.065, 0.30, vMeta.y) * uDim + pulse * mix(0.16, 0.80, vMeta.y);
  fragColor = vec4(col * a, a);
}`;

  const VS_NODES = `#version 300 es
precision highp float;
layout(location=0) in vec2 aQuad;
layout(location=1) in vec3 aPosA;
layout(location=2) in vec3 aPosB;
layout(location=3) in vec4 aMeta;
uniform mat4 uVP;
uniform vec2 uRes;
uniform float uMorph, uBlend2D, uTime, uTrace;
out vec2 vUv;
out vec4 vMeta;
out float vVis;
void main() {
  vec3 p = mix(aPosA, aPosB, uMorph);
  p.z *= (1.0 - uBlend2D * 0.98);
  vec4 clip = uVP * vec4(p, 1.0);
  float vis = step(aMeta.z, uTrace + 0.02);
  float pop = smoothstep(aMeta.z - 0.08, aMeta.z + 0.02, uTrace);
  float pxSize = aMeta.y * (1.0 + aMeta.w * 0.65) * pop;
  vec2 offset = aQuad * (pxSize / uRes) * 2.0 * clip.w;
  gl_Position = vec4(clip.xy + offset, clip.z, clip.w);
  vUv = aQuad; vMeta = aMeta; vVis = vis * pop;
}`;

  // Precision Mathematical Node Glyphs (geometric rings & theorem diamonds — ZERO star spikes!)
  const FS_NODES = `#version 300 es
precision highp float;
in vec2 vUv;
in vec4 vMeta;
in float vVis;
uniform vec3 uCoreCol, uCritCol, uAxiomCol, uNormCol;
out vec4 fragColor;
void main() {
  if (vVis <= 0.01) discard;
  vec2 p = vUv;
  float r = length(p);
  if (r > 1.0) discard;
  float kind = vMeta.x, hl = vMeta.w;
  vec3 col = uNormCol;
  if (kind > 2.5) col = uCoreCol;
  else if (kind > 1.5) col = uCritCol;
  else if (kind > 0.5) col = uAxiomCol;

  float disc = exp(-r * r * 32.0) * 1.65;
  float ring = 0.0;
  if (kind > 2.5) {
    // Target Theorem: precision double geometric diamond + outer circle
    float diam = abs(p.x) + abs(p.y);
    ring = exp(-abs(diam - 0.58) * 26.0) * 1.15 + exp(-abs(r - 0.82) * 30.0) * 0.75;
  } else if (kind > 0.5 || hl > 0.85) {
    // Axiom / Critical / Focused node: crisp mathematical orbital ring
    ring = exp(-abs(r - 0.62) * 28.0) * 0.90;
  }
  float glow = exp(-r * 4.8) * (0.34 + 0.28 * hl);
  float intensity = (disc + ring + glow) * (0.45 + 0.72 * hl) * vVis;
  vec3 finalCol = mix(col, uCoreCol, clamp(disc * 0.55 + ring * 0.45, 0.0, 1.0));
  fragColor = vec4(finalCol * intensity, intensity);
}`;

  const FS_BRIGHT = `#version 300 es
precision highp float;
in vec2 vUv;
uniform sampler2D uTex;
out vec4 fragColor;
void main() {
  vec3 c = texture(uTex, vUv).rgb;
  float lum = dot(c, vec3(0.2126, 0.7152, 0.0722));
  fragColor = vec4(c * smoothstep(0.46, 1.32, lum), 1.0);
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
  vec3 hdr = texture(uScene, vUv).rgb + texture(uBloom, vUv).rgb * 0.65;
  vec3 col = acesFilm(hdr * 1.06) * (1.0 - r2 * 0.30);
  fragColor = vec4(pow(col, vec3(1.0 / 2.2)), 1.0);
}`;

  function createFBO(w, h) {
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

  function ensureFBOs(w, h) {
    if (w === fbW && h === fbH && fboScene) return;
    fbW = Math.max(2, w); fbH = Math.max(2, h);
    bloomW = Math.max(2, Math.floor(fbW / 2)); bloomH = Math.max(2, Math.floor(fbH / 2));
    [fboScene, fboBloomA, fboBloomB].forEach(f => f && gl.deleteFramebuffer(f));
    [texScene, texBloomA, texBloomB].forEach(t => t && gl.deleteTexture(t));
    const s = createFBO(fbW, fbH); fboScene = s.fbo; texScene = s.tex;
    const a = createFBO(bloomW, bloomH); fboBloomA = a.fbo; texBloomA = a.tex;
    const b = createFBO(bloomW, bloomH); fboBloomB = b.fbo; texBloomB = b.tex;
  }

  function initWebGL() {
    gl = glCanvas.getContext('webgl2', { antialias: false, alpha: false, powerPreference: 'high-performance' });
    if (!gl) return false;
    useFloatFBO = !!gl.getExtension('EXT_color_buffer_float');
    progBg = createProg(VS_FULL, FS_BG);
    progField = createProg(VS_FIELD, FS_FIELD);
    progEdges = createProg(VS_EDGES, FS_EDGES);
    progNodes = createProg(VS_NODES, FS_NODES);
    progBright = createProg(VS_FULL, FS_BRIGHT);
    progBlur = createProg(VS_FULL, FS_BLUR);
    progComp = createProg(VS_FULL, FS_COMP);
    if (!progBg || !progField || !progEdges || !progNodes || !progBright || !progBlur || !progComp) return false;

    vaoQuad = gl.createVertexArray();

    vaoField = gl.createVertexArray();
    gl.bindVertexArray(vaoField);
    vboFieldPosA = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, vboFieldPosA);
    gl.bufferData(gl.ARRAY_BUFFER, layoutFieldPos[activeLayout], gl.DYNAMIC_DRAW);
    gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 3, gl.FLOAT, false, 0, 0);
    vboFieldPosB = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, vboFieldPosB);
    gl.bufferData(gl.ARRAY_BUFFER, layoutFieldPos[activeLayout], gl.DYNAMIC_DRAW);
    gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 3, gl.FLOAT, false, 0, 0);

    const fSeeds = new Float32Array(fieldCount * 4);
    const srng = mulberry32(proofDNA.hash ^ 0x517CC1B7);
    for (let i = 0; i < fieldCount; ++i) {
      fSeeds[i * 4 + 0] = srng(); fSeeds[i * 4 + 1] = srng();
      fSeeds[i * 4 + 2] = Math.pow(srng(), 2.3); fSeeds[i * 4 + 3] = srng();
    }
    const vboFSeed = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, vboFSeed);
    gl.bufferData(gl.ARRAY_BUFFER, fSeeds, gl.STATIC_DRAW);
    gl.enableVertexAttribArray(2); gl.vertexAttribPointer(2, 4, gl.FLOAT, false, 0, 0);

    vaoEdges = gl.createVertexArray();
    gl.bindVertexArray(vaoEdges);
    vboEdgePosA = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, vboEdgePosA);
    gl.bufferData(gl.ARRAY_BUFFER, layoutEdgePos[activeLayout], gl.DYNAMIC_DRAW);
    gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 3, gl.FLOAT, false, 0, 0);
    vboEdgePosB = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, vboEdgePosB);
    gl.bufferData(gl.ARRAY_BUFFER, layoutEdgePos[activeLayout], gl.DYNAMIC_DRAW);
    gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 3, gl.FLOAT, false, 0, 0);

    const edgeMeta = new Float32Array(edgeVertCount * 3);
    const SUB = 4, maxDrawEdges = Math.floor(edgeVertCount / (SUB * 2));
    let ep = 0;
    for (let ei = 0; ei < maxDrawEdges; ++ei) {
      const crit = edges[ei].isCrit ? 1.0 : 0.0, sd = (ei * 0.6180339) % 1.0;
      for (let s = 0; s < SUB; ++s) {
        edgeMeta[ep++] = s / SUB; edgeMeta[ep++] = crit; edgeMeta[ep++] = sd;
        edgeMeta[ep++] = (s + 1) / SUB; edgeMeta[ep++] = crit; edgeMeta[ep++] = sd;
      }
    }
    const vboEdgeMeta = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, vboEdgeMeta);
    gl.bufferData(gl.ARRAY_BUFFER, edgeMeta, gl.STATIC_DRAW);
    gl.enableVertexAttribArray(2); gl.vertexAttribPointer(2, 3, gl.FLOAT, false, 0, 0);

    vaoNodes = gl.createVertexArray();
    gl.bindVertexArray(vaoNodes);
    const vboQuad = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, vboQuad);
    gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([-1, -1, 1, -1, -1, 1, 1, 1]), gl.STATIC_DRAW);
    gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 2, gl.FLOAT, false, 0, 0);

    vboNodePosA = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, vboNodePosA);
    gl.bufferData(gl.ARRAY_BUFFER, layoutNodePos[activeLayout], gl.DYNAMIC_DRAW);
    gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 3, gl.FLOAT, false, 0, 0); gl.vertexAttribDivisor(1, 1);

    vboNodePosB = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, vboNodePosB);
    gl.bufferData(gl.ARRAY_BUFFER, layoutNodePos[activeLayout], gl.DYNAMIC_DRAW);
    gl.enableVertexAttribArray(2); gl.vertexAttribPointer(2, 3, gl.FLOAT, false, 0, 0); gl.vertexAttribDivisor(2, 1);

    vboNodeMeta = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, vboNodeMeta);
    gl.bufferData(gl.ARRAY_BUFFER, new Float32Array(nodes.length * 4), gl.DYNAMIC_DRAW);
    gl.enableVertexAttribArray(3); gl.vertexAttribPointer(3, 4, gl.FLOAT, false, 0, 0); gl.vertexAttribDivisor(3, 1);

    gl.bindVertexArray(null);
    updateNodeMeta();
    return true;
  }

  function computeCone(rootIdx) {
    coneMask.fill(0);
    if (rootIdx < 0) return { up: 0, down: 0 };
    let up = 0, down = 0;
    const q = [rootIdx]; coneMask[rootIdx] = 1;
    while (q.length) { const u = q.pop(); for (const v of adjOut[u]) if (!coneMask[v]) { coneMask[v] = 1; down++; q.push(v); } }
    const q2 = [rootIdx];
    while (q2.length) { const u = q2.pop(); for (const v of adjIn[u]) if (!coneMask[v]) { coneMask[v] = 1; up++; q2.push(v); } }
    return { up, down };
  }

  function updateNodeMeta() {
    if (!gl || !vboNodeMeta) return;
    const N = nodes.length, meta = new Float32Array(N * 4);
    const focus = selectedIdx >= 0 ? selectedIdx : hoverIdx;
    const hasFocus = focus >= 0, hasSearch = searchQuery.length > 0;
    if (hasFocus) computeCone(focus);

    for (let i = 0; i < N; ++i) {
      const n = nodes[i];
      let kind = 0, sz = 8 + Math.min(12, Math.sqrt(n.degIn + n.degOut) * 2.2);
      if (n.isTarget) { kind = 3; sz = 44; }
      else if (n.isCrit) { kind = 2; sz = 20; }
      else if (n.isAxiom) { kind = 1; sz = 22; }

      let hl = 0.50;
      if (hasSearch) hl = n.name.toLowerCase().includes(searchQuery) ? 1.35 : 0.07;
      else if (hasFocus) hl = (i === focus) ? 1.50 : (coneMask[i] ? 0.92 : 0.10);
      else if (n.isTarget || n.isCrit || n.isAxiom) hl = 0.96;

      meta[i * 4 + 0] = kind;
      meta[i * 4 + 1] = sz;
      meta[i * 4 + 2] = Math.max(0.0, Math.min(1.0, n.isTarget ? 1.0 : (1.0 - (maxDepth - n.depth) / maxDepth)));
      meta[i * 4 + 3] = hl;
    }
    gl.bindBuffer(gl.ARRAY_BUFFER, vboNodeMeta);
    gl.bufferSubData(gl.ARRAY_BUFFER, 0, meta);
  }

  function applyThemeHex(hex) {
    theme = buildThemeFromHex(hex);
    try { localStorage.setItem('tarski_dag_color', hex); } catch (_) {}
    const wrap = glCanvas && glCanvas.parentElement;
    if (wrap) wrap.style.setProperty('--dag-accent', hex);
  }

  function switchLayout(newId, force2D) {
    if (force2D !== undefined) is2D = !!force2D;
    else {
      is2D = false;
      if (newId !== activeLayout) {
        prevLayout = activeLayout; activeLayout = newId; morphBlend = 0.0;
        if (gl) {
          gl.bindBuffer(gl.ARRAY_BUFFER, vboFieldPosA); gl.bufferSubData(gl.ARRAY_BUFFER, 0, layoutFieldPos[prevLayout]);
          gl.bindBuffer(gl.ARRAY_BUFFER, vboFieldPosB); gl.bufferSubData(gl.ARRAY_BUFFER, 0, layoutFieldPos[activeLayout]);
          gl.bindBuffer(gl.ARRAY_BUFFER, vboNodePosA); gl.bufferSubData(gl.ARRAY_BUFFER, 0, layoutNodePos[prevLayout]);
          gl.bindBuffer(gl.ARRAY_BUFFER, vboNodePosB); gl.bufferSubData(gl.ARRAY_BUFFER, 0, layoutNodePos[activeLayout]);
          gl.bindBuffer(gl.ARRAY_BUFFER, vboEdgePosA); gl.bufferSubData(gl.ARRAY_BUFFER, 0, layoutEdgePos[prevLayout]);
          gl.bindBuffer(gl.ARRAY_BUFFER, vboEdgePosB); gl.bufferSubData(gl.ARRAY_BUFFER, 0, layoutEdgePos[activeLayout]);
        }
      }
    }
    if (is2D) { cam.tq = [0, 0, 0, 1]; cam.tdist = 2.85; cam.tpanX = 0; cam.tpanY = 0; cam.tpanZ = 0; }
    syncDockButtons();
  }

  function syncDockButtons() {
    const wrap = glCanvas && glCanvas.parentElement;
    if (!wrap) return;
    wrap.querySelectorAll('.dag-dock button[data-layout]').forEach(b => {
      b.classList.toggle('active', !is2D && Number(b.getAttribute('data-layout')) === activeLayout);
    });
    const b2d = wrap.querySelector('.dag-dock button[data-mode="2d"]');
    if (b2d) b2d.classList.toggle('active', is2D);
  }

  function toggleHideUI() {
    const wrap = glCanvas && glCanvas.parentElement;
    if (!wrap) return;
    uiHidden = !uiHidden;
    wrap.classList.toggle('ui-hidden', uiHidden);
    const b = wrap.querySelector('.dag-hide-btn');
    if (b) b.textContent = uiHidden ? 'Show UI' : 'Hide UI';
  }

  function buildGlassUI() {
    const wrap = glCanvas.parentElement;
    if (!wrap || wrap.querySelector('.dag-dock')) return;
    wrap.style.setProperty('--dag-accent', theme.hex);

    const tl = document.createElement('div');
    tl.className = 'dag-glass-tl';
    tl.innerHTML =
      '<div class="dag-glass-kicker"><span class="dag-glass-dot"></span><span class="dag-kicker-txt">PROOF GRAPH &middot; ' + LAYOUTS[activeLayout].label.toUpperCase() + '</span></div>' +
      '<div class="dag-glass-stats">' + nodes.length.toLocaleString() + ' NODES &middot; ' + edges.length.toLocaleString() + ' EDGES &middot; 120 FPS</div>';
    wrap.appendChild(tl);
    metaPlateEl = tl;

    const tr = document.createElement('div');
    tr.className = 'dag-glass-tr';
    const bHide = document.createElement('button');
    bHide.type = 'button'; bHide.className = 'dag-icon-btn dag-hide-btn'; bHide.textContent = 'Hide UI';
    bHide.addEventListener('click', (e) => { e.stopPropagation(); toggleHideUI(); });
    const bReset = document.createElement('button');
    bReset.type = 'button'; bReset.className = 'dag-icon-btn dag-hide-target'; bReset.textContent = 'Reset';
    bReset.addEventListener('click', (e) => { e.stopPropagation(); window.dagReset(); });
    const bFs = document.createElement('button');
    bFs.type = 'button'; bFs.className = 'dag-icon-btn dag-hide-target'; bFs.textContent = 'Fullscreen';
    bFs.addEventListener('click', (e) => { e.stopPropagation(); window.dagToggleFs(); });
    tr.appendChild(bHide); tr.appendChild(bReset); tr.appendChild(bFs);
    wrap.appendChild(tr);

    const dock = document.createElement('div');
    dock.className = 'dag-dock';

    const inp = document.createElement('input');
    inp.type = 'text'; inp.placeholder = 'Filter lemma (/)';
    inp.addEventListener('input', () => { searchQuery = inp.value.trim().toLowerCase(); updateNodeMeta(); });
    dock.appendChild(inp);

    const sep0 = document.createElement('div'); sep0.className = 'dag-dock-sep'; dock.appendChild(sep0);

    // Any-Color Live Theme Picker
    const cWrap = document.createElement('div');
    cWrap.className = 'dag-color-wrap';
    const cPick = document.createElement('input');
    cPick.type = 'color'; cPick.className = 'dag-color-pick'; cPick.value = theme.hex; cPick.title = 'Choose any theme color';
    cPick.addEventListener('input', (e) => applyThemeHex(e.target.value));
    cWrap.appendChild(cPick);
    dock.appendChild(cWrap);

    const sep1 = document.createElement('div'); sep1.className = 'dag-dock-sep'; dock.appendChild(sep1);

    LAYOUTS.forEach(m => {
      const b = document.createElement('button');
      b.type = 'button'; b.textContent = m.label; b.setAttribute('data-layout', String(m.id));
      b.addEventListener('click', (e) => { e.stopPropagation(); switchLayout(m.id); });
      dock.appendChild(b);
    });

    const sep2 = document.createElement('div'); sep2.className = 'dag-dock-sep'; dock.appendChild(sep2);

    const b2d = document.createElement('button');
    b2d.type = 'button'; b2d.textContent = '2D'; b2d.setAttribute('data-mode', '2d');
    b2d.addEventListener('click', (e) => { e.stopPropagation(); switchLayout(activeLayout, !is2D); });
    dock.appendChild(b2d);

    const bTr = document.createElement('button');
    bTr.type = 'button'; bTr.textContent = 'Trace';
    bTr.addEventListener('click', (e) => { e.stopPropagation(); window.dagToggleIgnite(); });
    dock.appendChild(bTr);

    wrap.appendChild(dock);
    syncDockButtons();
  }

  function resize() {
    if (!glCanvas || !glCanvas.parentElement) return;
    const rect = glCanvas.parentElement.getBoundingClientRect();
    if (rect.width < 4 || rect.height < 4) return;
    const dpr = Math.min(window.devicePixelRatio || 1, 2);
    const w = Math.floor(rect.width * dpr), h = Math.floor(rect.height * dpr);
    if (glCanvas.width !== w || glCanvas.height !== h) {
      glCanvas.width = w; glCanvas.height = h;
      glCanvas.style.width = rect.width + 'px'; glCanvas.style.height = rect.height + 'px';
    }
    if (hudCanvas && (hudCanvas.width !== w || hudCanvas.height !== h)) {
      hudCanvas.width = w; hudCanvas.height = h;
      hudCanvas.style.width = rect.width + 'px'; hudCanvas.style.height = rect.height + 'px';
    }
    if (gl) ensureFBOs(w, h);
  }

  function projectPoint(x, y, z, w, h) {
    const cx = viewProj[0] * x + viewProj[4] * y + viewProj[8] * z + viewProj[12];
    const cy = viewProj[1] * x + viewProj[5] * y + viewProj[9] * z + viewProj[13];
    const cw = viewProj[3] * x + viewProj[7] * y + viewProj[11] * z + viewProj[15];
    if (cw <= 0.05) return null;
    return [(cx / cw * 0.5 + 0.5) * w, (-cy / cw * 0.5 + 0.5) * h];
  }

  function projectNodes(w, h) {
    const N = nodes.length;
    if (!projArr || projArr.length !== N * 3) projArr = new Float32Array(N * 3);
    const pA = layoutNodePos[prevLayout], pB = layoutNodePos[activeLayout];
    const m = morphBlend, zScale = 1.0 - blend2D * 0.98;
    for (let i = 0; i < N; ++i) {
      const x = pA[i * 3] + (pB[i * 3] - pA[i * 3]) * m;
      const y = pA[i * 3 + 1] + (pB[i * 3 + 1] - pA[i * 3 + 1]) * m;
      const z = (pA[i * 3 + 2] + (pB[i * 3 + 2] - pA[i * 3 + 2]) * m) * zScale;
      const cx = viewProj[0] * x + viewProj[4] * y + viewProj[8] * z + viewProj[12];
      const cy = viewProj[1] * x + viewProj[5] * y + viewProj[9] * z + viewProj[13];
      const cw = viewProj[3] * x + viewProj[7] * y + viewProj[11] * z + viewProj[15];
      if (cw > 0.05) {
        projArr[i * 3 + 0] = (cx / cw * 0.5 + 0.5) * w;
        projArr[i * 3 + 1] = (-cy / cw * 0.5 + 0.5) * h;
        projArr[i * 3 + 2] = cw;
      } else projArr[i * 3 + 2] = -1;
    }
  }

  function pickNode(px, py) {
    if (!projArr) return -1;
    let best = -1, bestD2 = 24 * 24;
    const dpr = Math.min(window.devicePixelRatio || 1, 2);
    const sx = px * dpr, sy = py * dpr;
    for (let i = 0; i < nodes.length; ++i) {
      if (projArr[i * 3 + 2] <= 0) continue;
      const dx = projArr[i * 3 + 0] - sx, dy = projArr[i * 3 + 1] - sy;
      const d2 = dx * dx + dy * dy;
      if (d2 < bestD2) { bestD2 = d2; best = i; }
    }
    return best;
  }

  function drawHudOverlay(w, h, dt) {
    if (!hudCtx || !projArr) return;
    hudCtx.clearRect(0, 0, w, h);
    const dpr = Math.min(window.devicePixelRatio || 1, 2);

    // 1. Crisp 3D Mathematical Coordinate Axes & Depth-Stratum Reference Rings
    const axLen = 1.65;
    hudCtx.strokeStyle = 'rgba(226, 232, 240, 0.14)';
    hudCtx.lineWidth = 1.0 * dpr;
    hudCtx.beginPath();
    const axes = [[[-axLen, 0, 0], [axLen, 0, 0]], [[0, -axLen, 0], [0, axLen, 0]], [[0, 0, -axLen], [0, 0, axLen]]];
    for (let i = 0; i < 3; ++i) {
      const a = projectPoint(axes[i][0][0], axes[i][0][1], axes[i][0][2], w, h);
      const b = projectPoint(axes[i][1][0], axes[i][1][1], axes[i][1][2], w, h);
      if (a && b) { hudCtx.moveTo(a[0], a[1]); hudCtx.lineTo(b[0], b[1]); }
    }
    // Equatorial depth reference ring
    let ringSt = false;
    for (let s = 0; s <= 48; ++s) {
      const ang = (s / 48) * Math.PI * 2;
      const pt = projectPoint(Math.cos(ang) * 1.48, 0, Math.sin(ang) * 1.48, w, h);
      if (!pt) { ringSt = false; continue; }
      if (!ringSt) { hudCtx.moveTo(pt[0], pt[1]); ringSt = true; } else hudCtx.lineTo(pt[0], pt[1]);
    }
    hudCtx.stroke();

    // 2. Mesmerizing Mathematical Click Ripples (Geometric Phase Rings + Harmonic Compass + Formula)
    for (let i = clickWaves.length - 1; i >= 0; --i) {
      const cw = clickWaves[i];
      cw.t += dt;
      if (cw.t > 2.2) { clickWaves.splice(i, 1); continue; }
      const p = cw.t / 2.2;
      const alpha = (1.0 - p) * (1.0 - p);
      const baseR = (18 + cw.t * 175) * dpr;

      hudCtx.save();
      hudCtx.translate(cw.sx * dpr, cw.sy * dpr);
      // Concentric Fibonacci / harmonic phase rings
      const ratios = [1.0, 0.618, 0.382];
      for (let k = 0; k < ratios.length; ++k) {
        const rr = baseR * ratios[k];
        hudCtx.strokeStyle = theme.hex;
        hudCtx.globalAlpha = alpha * (0.75 - k * 0.18);
        hudCtx.lineWidth = (k === 0 ? 1.5 : 1.0) * dpr;
        hudCtx.beginPath();
        hudCtx.arc(0, 0, rr, 0, Math.PI * 2);
        hudCtx.stroke();
      }
      // Rotating geometric inscribed hexagon / vector ticks
      hudCtx.globalAlpha = alpha * 0.55;
      hudCtx.lineWidth = 1.0 * dpr;
      hudCtx.beginPath();
      const rot = cw.t * 0.9;
      for (let v = 0; v <= 6; ++v) {
        const a = rot + (v / 6) * Math.PI * 2;
        const x = Math.cos(a) * baseR * 0.618, y = Math.sin(a) * baseR * 0.618;
        if (v === 0) hudCtx.moveTo(x, y); else hudCtx.lineTo(x, y);
      }
      hudCtx.stroke();

      if (cw.label) {
        hudCtx.globalAlpha = Math.min(1, alpha * 1.4);
        hudCtx.font = '600 ' + (10 * dpr) + 'px ui-monospace, SFMono-Regular, Menlo, monospace';
        hudCtx.fillStyle = '#f8fafc';
        hudCtx.fillText(cw.label, 12 * dpr, -12 * dpr);
      }
      hudCtx.restore();
    }

    // 3. Node Labels
    const drawLabel = (idx, accent) => {
      if (idx < 0 || projArr[idx * 3 + 2] <= 0) return;
      const x = projArr[idx * 3 + 0], y = projArr[idx * 3 + 1];
      const n = nodes[idx];
      const label = n.name.length > 48 ? '…' + n.name.slice(-46) : n.name;
      hudCtx.font = '500 ' + (10.5 * dpr) + 'px ui-monospace, SFMono-Regular, Menlo, monospace';
      const tw = hudCtx.measureText(label).width;
      const padX = 9 * dpr, boxH = 21 * dpr;
      const bx = Math.min(w - tw - padX * 2 - 10, Math.max(10, x + 15 * dpr));
      const by = Math.max(10, y - boxH * 0.5);

      hudCtx.strokeStyle = accent; hudCtx.lineWidth = 1 * dpr;
      hudCtx.beginPath(); hudCtx.moveTo(x + 4 * dpr, y); hudCtx.lineTo(bx, by + boxH * 0.5); hudCtx.stroke();
      hudCtx.fillStyle = 'rgba(4, 7, 14, 0.84)';
      hudCtx.beginPath(); hudCtx.roundRect(bx, by, tw + padX * 2, boxH, 3 * dpr); hudCtx.fill(); hudCtx.stroke();
      hudCtx.fillStyle = '#f8fafc'; hudCtx.textBaseline = 'middle';
      hudCtx.fillText(label, bx + padX, by + boxH * 0.52);
    };

    if (!uiHidden && targetIdx >= 0) drawLabel(targetIdx, theme.hex);
    if (selectedIdx >= 0 && selectedIdx !== targetIdx) drawLabel(selectedIdx, '#f0c05a');
    if (hoverIdx >= 0 && hoverIdx !== selectedIdx && hoverIdx !== targetIdx) drawLabel(hoverIdx, 'rgba(255, 255, 255, 0.72)');

    if (metaPlateEl) {
      const k = metaPlateEl.querySelector('.dag-kicker-txt');
      const s = metaPlateEl.querySelector('.dag-glass-stats');
      const ratio = (edges.length / Math.max(1, nodes.length)).toFixed(2);
      if (k) k.textContent = 'PROOF GRAPH · ' + (is2D ? '2D PLANAR' : LAYOUTS[activeLayout].label.toUpperCase()) + ' · E/V=' + ratio;
      if (s) s.textContent = nodes.length.toLocaleString() + ' NODES · ' + edges.length.toLocaleString() + ' EDGES · ' + Math.round(fpsSmooth) + ' FPS';
    }

    const hud = document.getElementById('dag-hud');
    if (hud) {
      const f = selectedIdx >= 0 ? nodes[selectedIdx] : (hoverIdx >= 0 ? nodes[hoverIdx] : nodes[targetIdx]);
      if (f) {
        const role = f.isTarget ? 'TARGET' : (f.isAxiom ? 'AXIOM' : (f.isCrit ? 'CRITICAL' : 'LEMMA'));
        hud.textContent = role + ' · ' + f.name + '  |  depth ' + f.depth + ' · in ' + f.degIn + ' · out ' + f.degOut;
      }
    }
  }

  function applyOrbitDelta(dx, dy) {
    const up = qRotateVec(cam.tq, [0, 1, 0]);
    const right = qRotateVec(cam.tq, [1, 0, 0]);
    cam.tq = qNorm(qMul(qMul(qAxisAngle(up[0], up[1], up[2], -dx), qAxisAngle(right[0], right[1], right[2], -dy)), cam.tq));
  }

  function render(ts) {
    requestAnimationFrame(render);
    const dt = lastTs ? Math.min(0.05, (ts - lastTs) / 1000) : 0.008;
    lastTs = ts;
    if (dt > 0.001) fpsSmooth = fpsSmooth * 0.92 + (1 / dt) * 0.08;

    resize();
    if (!gl || !fboScene) return;
    const tSec = ts * 0.001;
    const damp = 1.0 - Math.exp(-dt * 11.0);
    if (gpuWaveAge < 9.0) gpuWaveAge += dt;

    if (!dragging && !is2D) {
      applyOrbitDelta(-(cam.autoSpin + cam.vx) * dt, -cam.vy * dt);
      const fr = Math.exp(-dt * 4.5); cam.vx *= fr; cam.vy *= fr;
    }
    cam.q = qSlerp(cam.q, cam.tq, damp);
    cam.dist += (cam.tdist - cam.dist) * damp;
    cam.panX += (cam.tpanX - cam.panX) * damp;
    cam.panY += (cam.tpanY - cam.panY) * damp;
    cam.panZ += (cam.tpanZ - cam.panZ) * damp;

    if (morphBlend < 1.0) morphBlend = Math.min(1.0, morphBlend + dt * 1.9);
    const sm = morphBlend * morphBlend * (3.0 - 2.0 * morphBlend);
    blend2D += ((is2D ? 1.0 : 0.0) - blend2D) * (1.0 - Math.exp(-dt * 8.0));

    if (traceActive) {
      traceProgress += dt * 0.34;
      if (traceProgress >= 1.05) { traceProgress = 1.0; traceActive = false; }
    }

    const proj = new Float32Array(16), view = new Float32Array(16);
    mat4Perspective(proj, 0.80, fbW / Math.max(1, fbH), 0.05, 50.0);
    const fwdDir = qRotateVec(cam.q, [0, 0, 1]);
    const upDir = qRotateVec(cam.q, [0, 1, 0]);
    const eye = [cam.panX + fwdDir[0] * cam.dist, cam.panY + fwdDir[1] * cam.dist, cam.panZ + fwdDir[2] * cam.dist];
    mat4LookAt(view, eye, [cam.panX, cam.panY, cam.panZ], upDir);
    mat4Mul(viewProj, proj, view);
    const dpr = Math.min(window.devicePixelRatio || 1, 2);

    gl.bindFramebuffer(gl.FRAMEBUFFER, fboScene);
    gl.viewport(0, 0, fbW, fbH);
    gl.disable(gl.DEPTH_TEST); gl.disable(gl.BLEND);

    gl.useProgram(progBg); gl.bindVertexArray(vaoQuad);
    gl.uniform2f(gl.getUniformLocation(progBg, 'uRes'), fbW, fbH);
    gl.uniform2f(gl.getUniformLocation(progBg, 'uWavePos'), gpuWavePos[0], gpuWavePos[1]);
    gl.uniform1f(gl.getUniformLocation(progBg, 'uTime'), tSec);
    gl.uniform1f(gl.getUniformLocation(progBg, 'uWaveAge'), gpuWaveAge);
    gl.uniform3fv(gl.getUniformLocation(progBg, 'uBgTint'), theme.bgTint);
    gl.uniform3fv(gl.getUniformLocation(progBg, 'uAccent'), theme.primary);
    gl.drawArrays(gl.TRIANGLES, 0, 3);

    gl.enable(gl.BLEND); gl.blendFunc(gl.ONE, gl.ONE);

    gl.useProgram(progField); gl.bindVertexArray(vaoField);
    gl.uniformMatrix4fv(gl.getUniformLocation(progField, 'uVP'), false, viewProj);
    gl.uniform1f(gl.getUniformLocation(progField, 'uTime'), tSec);
    gl.uniform1f(gl.getUniformLocation(progField, 'uMorph'), sm);
    gl.uniform1f(gl.getUniformLocation(progField, 'uBlend2D'), blend2D);
    gl.uniform1f(gl.getUniformLocation(progField, 'uDpr'), dpr);
    gl.uniform2f(gl.getUniformLocation(progField, 'uPointer'), pointerNdcX, pointerNdcY);
    gl.uniform2f(gl.getUniformLocation(progField, 'uWavePos'), gpuWavePos[0], gpuWavePos[1]);
    gl.uniform1f(gl.getUniformLocation(progField, 'uPtrActive'), pointerActive ? 1.0 : 0.0);
    gl.uniform1f(gl.getUniformLocation(progField, 'uTrace'), traceActive ? traceProgress : 0.0);
    gl.uniform1f(gl.getUniformLocation(progField, 'uWaveAge'), gpuWaveAge);
    gl.uniform3fv(gl.getUniformLocation(progField, 'uFieldA'), theme.primary);
    gl.uniform3fv(gl.getUniformLocation(progField, 'uFieldB'), theme.secondary);
    gl.uniform3fv(gl.getUniformLocation(progField, 'uCoreCol'), theme.core);
    gl.drawArrays(gl.POINTS, 0, fieldCount);

    if (edgeVertCount > 0) {
      gl.useProgram(progEdges); gl.bindVertexArray(vaoEdges);
      gl.uniformMatrix4fv(gl.getUniformLocation(progEdges, 'uVP'), false, viewProj);
      gl.uniform1f(gl.getUniformLocation(progEdges, 'uMorph'), sm);
      gl.uniform1f(gl.getUniformLocation(progEdges, 'uBlend2D'), blend2D);
      gl.uniform1f(gl.getUniformLocation(progEdges, 'uTime'), tSec);
      gl.uniform3fv(gl.getUniformLocation(progEdges, 'uCritCol'), theme.crit);
      gl.uniform3fv(gl.getUniformLocation(progEdges, 'uBaseCol'), theme.primary);
      gl.uniform1f(gl.getUniformLocation(progEdges, 'uDim'), (selectedIdx >= 0 || hoverIdx >= 0) ? 0.40 : 1.0);
      gl.drawArrays(gl.LINES, 0, edgeVertCount);
    }

    gl.useProgram(progNodes); gl.bindVertexArray(vaoNodes);
    gl.uniformMatrix4fv(gl.getUniformLocation(progNodes, 'uVP'), false, viewProj);
    gl.uniform2f(gl.getUniformLocation(progNodes, 'uRes'), fbW, fbH);
    gl.uniform1f(gl.getUniformLocation(progNodes, 'uMorph'), sm);
    gl.uniform1f(gl.getUniformLocation(progNodes, 'uBlend2D'), blend2D);
    gl.uniform1f(gl.getUniformLocation(progNodes, 'uTime'), tSec);
    gl.uniform1f(gl.getUniformLocation(progNodes, 'uTrace'), traceActive ? traceProgress : 1.0);
    gl.uniform3fv(gl.getUniformLocation(progNodes, 'uCoreCol'), theme.core);
    gl.uniform3fv(gl.getUniformLocation(progNodes, 'uCritCol'), theme.crit);
    gl.uniform3fv(gl.getUniformLocation(progNodes, 'uAxiomCol'), theme.axiom);
    gl.uniform3fv(gl.getUniformLocation(progNodes, 'uNormCol'), theme.primary);
    gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 4, nodes.length);

    gl.disable(gl.BLEND); gl.bindVertexArray(vaoQuad); gl.viewport(0, 0, bloomW, bloomH);
    gl.bindFramebuffer(gl.FRAMEBUFFER, fboBloomA);
    gl.useProgram(progBright);
    gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, texScene);
    gl.uniform1i(gl.getUniformLocation(progBright, 'uTex'), 0);
    gl.drawArrays(gl.TRIANGLES, 0, 3);

    gl.useProgram(progBlur);
    const uDir = gl.getUniformLocation(progBlur, 'uDir');
    gl.uniform1i(gl.getUniformLocation(progBlur, 'uTex'), 0);
    for (let pass = 0; pass < 2; ++pass) {
      gl.bindFramebuffer(gl.FRAMEBUFFER, fboBloomB); gl.bindTexture(gl.TEXTURE_2D, texBloomA);
      gl.uniform2f(uDir, (1.0 + pass * 0.7) / bloomW, 0.0); gl.drawArrays(gl.TRIANGLES, 0, 3);
      gl.bindFramebuffer(gl.FRAMEBUFFER, fboBloomA); gl.bindTexture(gl.TEXTURE_2D, texBloomB);
      gl.uniform2f(uDir, 0.0, (1.0 + pass * 0.7) / bloomH); gl.drawArrays(gl.TRIANGLES, 0, 3);
    }

    gl.bindFramebuffer(gl.FRAMEBUFFER, null);
    gl.viewport(0, 0, fbW, fbH);
    gl.useProgram(progComp);
    gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, texScene); gl.uniform1i(gl.getUniformLocation(progComp, 'uScene'), 0);
    gl.activeTexture(gl.TEXTURE1); gl.bindTexture(gl.TEXTURE_2D, texBloomA); gl.uniform1i(gl.getUniformLocation(progComp, 'uBloom'), 1);
    gl.drawArrays(gl.TRIANGLES, 0, 3);

    projectNodes(fbW, fbH);
    drawHudOverlay(fbW, fbH, dt);
  }

  function triggerMathWave(lx, ly, rect, hitIdx) {
    const ndcX = (lx / Math.max(1, rect.width)) * 2.0 - 1.0;
    const ndcY = -((ly / Math.max(1, rect.height)) * 2.0 - 1.0);
    gpuWavePos = [ndcX, ndcY];
    gpuWaveAge = 0.0;

    let label = 'ψ(r,t) = e^(−γr) cos(kr − ωt)';
    if (hitIdx >= 0) {
      const c = computeCone(hitIdx);
      label = 'Cone(v): ' + c.up + ' deps · ' + c.down + ' derived';
      traceActive = true; traceProgress = 0.0;
    }
    clickWaves.push({ sx: lx, sy: ly, t: 0.0, label });
    if (clickWaves.length > 4) clickWaves.shift();
  }

  function bindEvents() {
    const target = (glCanvas && glCanvas.parentElement) || glCanvas;
    if (glCanvas) glCanvas.style.pointerEvents = 'none';
    if (hudCanvas) hudCanvas.style.pointerEvents = 'none';
    target.style.cursor = 'grab';

    target.addEventListener('pointerdown', (e) => {
      if (e.target && e.target.closest && e.target.closest('.dag-dock, .dag-glass-tr')) return;
      dragging = true;
      dragMode = (e.button === 2 || e.shiftKey || is2D) ? 'pan' : 'orbit';
      lastX = downX = e.clientX; lastY = downY = e.clientY;
      cam.vx = 0; cam.vy = 0;
      target.style.cursor = 'grabbing';
      target.setPointerCapture(e.pointerId);
    });
    target.addEventListener('pointermove', (e) => {
      const rect = target.getBoundingClientRect();
      const lx = e.clientX - rect.left, ly = e.clientY - rect.top;
      pointerNdcX = (lx / Math.max(1, rect.width)) * 2.0 - 1.0;
      pointerNdcY = -((ly / Math.max(1, rect.height)) * 2.0 - 1.0);
      pointerActive = true;
      if (dragging) {
        const dx = e.clientX - lastX, dy = e.clientY - lastY;
        lastX = e.clientX; lastY = e.clientY;
        if (dragMode === 'pan') {
          const right = qRotateVec(cam.q, [1, 0, 0]), up = qRotateVec(cam.q, [0, 1, 0]), s = cam.tdist * 0.0018;
          cam.tpanX += (-dx * right[0] + dy * up[0]) * s;
          cam.tpanY += (-dx * right[1] + dy * up[1]) * s;
          cam.tpanZ += (-dx * right[2] + dy * up[2]) * s;
        } else {
          applyOrbitDelta(dx * 0.0068, dy * 0.0068);
          cam.vx = -dx * 0.14; cam.vy = -dy * 0.14;
        }
      } else {
        const hit = pickNode(lx, ly);
        if (hit !== hoverIdx) { hoverIdx = hit; target.style.cursor = hit >= 0 ? 'pointer' : 'grab'; updateNodeMeta(); }
      }
    });
    target.addEventListener('pointerup', (e) => {
      if (!dragging) return;
      dragging = false;
      target.style.cursor = hoverIdx >= 0 ? 'pointer' : 'grab';
      if (Math.hypot(e.clientX - downX, e.clientY - downY) < 5) {
        const rect = target.getBoundingClientRect();
        const lx = e.clientX - rect.left, ly = e.clientY - rect.top;
        const hit = pickNode(lx, ly);
        selectedIdx = (hit === selectedIdx) ? -1 : hit;
        updateNodeMeta();
        triggerMathWave(lx, ly, rect, hit);
      }
    });
    target.addEventListener('pointerleave', () => { pointerActive = false; });
    target.addEventListener('contextmenu', (e) => e.preventDefault());
    target.addEventListener('dblclick', (e) => {
      if (e.target && e.target.closest && e.target.closest('.dag-dock, .dag-glass-tr')) return;
      const rect = target.getBoundingClientRect();
      const hit = pickNode(e.clientX - rect.left, e.clientY - rect.top);
      if (hit >= 0) {
        const p = layoutNodePos[activeLayout];
        cam.tpanX = p[hit * 3]; cam.tpanY = p[hit * 3 + 1]; cam.tpanZ = p[hit * 3 + 2]; cam.tdist = 1.25;
        selectedIdx = hit; updateNodeMeta();
      } else window.dagReset();
    });
    target.addEventListener('wheel', (e) => {
      e.preventDefault();
      cam.tdist = Math.max(0.45, Math.min(10.0, cam.tdist * Math.exp(e.deltaY * 0.0011)));
    }, { passive: false });

    window.addEventListener('keydown', (e) => {
      const tag = (document.activeElement && document.activeElement.tagName) || '';
      if (tag === 'INPUT' || tag === 'TEXTAREA') return;
      if (e.key === '/') {
        e.preventDefault();
        const i = (glCanvas && glCanvas.parentElement && glCanvas.parentElement.querySelector('.dag-dock input[type=text]')) || document.getElementById('dag-search');
        if (i) { i.focus(); i.select(); }
      } else if (e.key === 'h' || e.key === 'H') {
        const sec = document.getElementById('tab-dag');
        if (!sec || !sec.classList.contains('hidden')) toggleHideUI();
      }
    });
    document.addEventListener('fullscreenchange', () => setTimeout(resize, 60));
  }

  function boot() {
    glCanvas = document.getElementById('dag-canvas');
    hudCanvas = document.getElementById('dag-hud-canvas');
    if (!glCanvas || !parseGraph()) return;
    injectStyles();
    if (hudCanvas) hudCtx = hudCanvas.getContext('2d');
    if (!initWebGL()) return;
    buildGlassUI();
    bindEvents();
    resize();
    requestAnimationFrame(render);
  }

  window.initDag = function () { if (!gl) boot(); };
  window.drawDag = function () { const i = document.getElementById('dag-search'); searchQuery = i ? i.value.trim().toLowerCase() : ''; updateNodeMeta(); };
  window.dagSearch = function () { window.drawDag(); };
  window.dagToggleIgnite = function () { traceActive = true; traceProgress = 0.0; };
  window.dagReset = function () {
    const inp = glCanvas && glCanvas.parentElement && glCanvas.parentElement.querySelector('.dag-dock input[type=text]');
    if (inp) inp.value = '';
    searchQuery = ''; selectedIdx = -1; hoverIdx = -1; is2D = false;
    cam.tq = initQ.slice(); cam.tdist = 3.15; cam.tpanX = 0; cam.tpanY = 0; cam.tpanZ = 0; cam.vx = 0; cam.vy = 0;
    syncDockButtons(); updateNodeMeta();
  };
  window.dagToggleFs = function () {
    const st = document.getElementById('dag-stage') || (glCanvas && glCanvas.parentElement);
    if (!st) return;
    if (document.fullscreenElement) document.exitFullscreen();
    else if (st.requestFullscreen) st.requestFullscreen();
    else st.classList.toggle('fs');
    setTimeout(resize, 80);
  };
  window.TarskiDagGL = { boot, switchLayout, applyThemeHex, toggleHideUI };

  if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', boot);
  else boot();
})();
