/* TARSKI Truth Layer — WebGL2 Instanced Proof DAG Engine (with Canvas 2D fallback) */
(function () {
  'use strict';

  const COL = {
    bg: [5/255, 5/255, 7/255],
    crimson: [225/255, 29/255, 72/255],
    crimsonBright: [1.0, 42/255, 75/255],
    silver: [226/255, 232/255, 240/255],
    mutedSilver: [148/255, 163/255, 184/255],
    gold: [245/255, 158/255, 11/255],
    ghost: [51/255, 65/255, 85/255],
    edgeBase: [71/255, 85/255, 105/255]
  };

  let ready = false, useGL = false, gl = null, glCanvas = null, hudCanvas = null, hudCtx = null;
  let nodes = [], nodeMap = new Map(), deps = new Map(), rev = new Map(), edges = [];
  let spineSet = new Set(), spineEdges = [], maxDepth = 0;
  let camX = 0, camY = 0, camZ = 1, tCamX = 0, tCamY = 0, tCamZ = 1;
  let vx = 0, vy = 0, dragging = false, dragNode = null, dragMoved = false, lastX = 0, lastY = 0;
  let hoverId = null, selectedId = null, kindFilter = 'all', spineOnly = false, showGhosts = true;
  let depthLimit = 999999, searchQuery = '';
  let cachedFocus = -1, coneUp = null, coneDn = null, coneAll = null;
  let cw = 0, ch = 0, dpr = 1, fps = 60, fpsFrames = 0, lastFpsT = 0;

  // Ignition Mode (Proof Verification Replay)
  let ignPlaying = false, ignProgress = 1.0, ignLastTs = 0, ignDoneFlash = 0;

  // WebGL2 resources
  let nodeProg = null, edgeProg = null, nodeVao = null, edgeVao = null;
  let nodeInstBuf = null, nodeInstData = null, edgeVertBuf = null, edgeVertData = null, edgeVertCount = 0;
  let uNodeRes, uNodeCam, uEdgeRes, uEdgeCam;

  function compileShader(type, src) {
    const sh = gl.createShader(type);
    gl.shaderSource(sh, src);
    gl.compileShader(sh);
    if (!gl.getShaderParameter(sh, gl.COMPILE_STATUS)) {
      console.warn('TARSKI WebGL2 shader error:', gl.getShaderInfoLog(sh));
      gl.deleteShader(sh);
      return null;
    }
    return sh;
  }

  function linkProgram(vsSrc, fsSrc) {
    const vs = compileShader(gl.VERTEX_SHADER, vsSrc);
    const fs = compileShader(gl.FRAGMENT_SHADER, fsSrc);
    if (!vs || !fs) return null;
    const p = gl.createProgram();
    gl.attachShader(p, vs);
    gl.attachShader(p, fs);
    gl.linkProgram(p);
    if (!gl.getProgramParameter(p, gl.LINK_STATUS)) {
      console.warn('TARSKI WebGL2 link error:', gl.getProgramInfoLog(p));
      return null;
    }
    return p;
  }

  function initWebGL2() {
    gl = glCanvas.getContext('webgl2', { antialias: true, alpha: false, preserveDrawingBuffer: true });
    if (!gl) return false;

    const nodeVS = `#version 300 es
      layout(location=0) in vec2 aQuad;
      layout(location=1) in vec2 aPos;
      layout(location=2) in float aRad;
      layout(location=3) in vec4 aCol;
      layout(location=4) in float aGlow;
      uniform vec2 uRes;
      uniform vec3 uCam;
      out vec2 vUv;
      out vec4 vCol;
      out float vGlow;
      void main(){
        vec2 screen = vec2(uRes.x * 0.5 + uCam.x + aPos.x * uCam.z, uCam.y + aPos.y * uCam.z);
        float pxRad = max(2.2, aRad * uCam.z) * (1.0 + aGlow * 1.15);
        vec2 p = screen + aQuad * pxRad;
        vec2 ndc = vec2((p.x / uRes.x) * 2.0 - 1.0, 1.0 - (p.y / uRes.y) * 2.0);
        gl_Position = vec4(ndc, 0.0, 1.0);
        vUv = aQuad;
        vCol = aCol;
        vGlow = aGlow;
      }`;

    const nodeFS = `#version 300 es
      precision mediump float;
      in vec2 vUv;
      in vec4 vCol;
      in float vGlow;
      out vec4 oCol;
      void main(){
        float d = length(vUv);
        if (d > 1.0) discard;
        float core = smoothstep(0.46, 0.28, d);
        float ring = smoothstep(0.56, 0.44, d) - core;
        float halo = exp(-d * d * (3.6 - vGlow * 1.4)) * (0.28 + 0.52 * vGlow);
        vec3 rgb = vCol.rgb * (0.85 + 0.35 * core) + vec3(1.0) * (core * 0.22 * vGlow);
        float alpha = clamp((core + ring * 0.75 + halo) * vCol.a, 0.0, 1.0);
        oCol = vec4(rgb * alpha, alpha);
      }`;

    const edgeVS = `#version 300 es
      layout(location=0) in vec2 aPos;
      layout(location=1) in vec4 aCol;
      uniform vec2 uRes;
      uniform vec3 uCam;
      out vec4 vCol;
      void main(){
        vec2 p = vec2(uRes.x * 0.5 + uCam.x + aPos.x * uCam.z, uCam.y + aPos.y * uCam.z);
        vec2 ndc = vec2((p.x / uRes.x) * 2.0 - 1.0, 1.0 - (p.y / uRes.y) * 2.0);
        gl_Position = vec4(ndc, 0.0, 1.0);
        vCol = aCol;
      }`;

    const edgeFS = `#version 300 es
      precision mediump float;
      in vec4 vCol;
      out vec4 oCol;
      void main(){
        oCol = vec4(vCol.rgb * vCol.a, vCol.a);
      }`;

    nodeProg = linkProgram(nodeVS, nodeFS);
    edgeProg = linkProgram(edgeVS, edgeFS);
    if (!nodeProg || !edgeProg) return false;

    uNodeRes = gl.getUniformLocation(nodeProg, 'uRes');
    uNodeCam = gl.getUniformLocation(nodeProg, 'uCam');
    uEdgeRes = gl.getUniformLocation(edgeProg, 'uRes');
    uEdgeCam = gl.getUniformLocation(edgeProg, 'uCam');

    // Instanced quad VAO
    nodeVao = gl.createVertexArray();
    gl.bindVertexArray(nodeVao);
    const quadBuf = gl.createBuffer();
    gl.bindBuffer(gl.ARRAY_BUFFER, quadBuf);
    gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([-1,-1, 1,-1, -1,1, -1,1, 1,-1, 1,1]), gl.STATIC_DRAW);
    gl.enableVertexAttribArray(0);
    gl.vertexAttribPointer(0, 2, gl.FLOAT, false, 0, 0);

    nodeInstBuf = gl.createBuffer();
    gl.bindBuffer(gl.ARRAY_BUFFER, nodeInstBuf);
    const stride = 8 * 4; // x, y, rad, r, g, b, a, glow
    gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 2, gl.FLOAT, false, stride, 0);  gl.vertexAttribDivisor(1, 1);
    gl.enableVertexAttribArray(2); gl.vertexAttribPointer(2, 1, gl.FLOAT, false, stride, 8);  gl.vertexAttribDivisor(2, 1);
    gl.enableVertexAttribArray(3); gl.vertexAttribPointer(3, 4, gl.FLOAT, false, stride, 12); gl.vertexAttribDivisor(3, 1);
    gl.enableVertexAttribArray(4); gl.vertexAttribPointer(4, 1, gl.FLOAT, false, stride, 28); gl.vertexAttribDivisor(4, 1);

    // Edge VAO (pos2 + rgba4)
    edgeVao = gl.createVertexArray();
    gl.bindVertexArray(edgeVao);
    edgeVertBuf = gl.createBuffer();
    gl.bindBuffer(gl.ARRAY_BUFFER, edgeVertBuf);
    gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 2, gl.FLOAT, false, 24, 0);
    gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 4, gl.FLOAT, false, 24, 8);
    gl.bindVertexArray(null);

    gl.enable(gl.BLEND);
    gl.blendFunc(gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
    return true;
  }

  function classifyKind(n) {
    const k = (n.kind || '').toLowerCase();
    const nm = n.name || '';
    if (k.includes('axiom') || nm === 'propext' || nm === 'Classical.choice' || nm === 'Quot.sound') return 2; // axiom
    if (k.includes('theorem') || k.includes('thm')) return 1; // theorem
    return 0; // def/ind
  }

  function computeLayout() {
    if (typeof DAG_DATA === 'undefined' || !DAG_DATA || !DAG_DATA.nodes) return;
    nodes = []; nodeMap.clear(); deps.clear(); rev.clear(); edges = []; spineSet.clear(); spineEdges = [];

    for (let i = 0; i < DAG_DATA.nodes.length; ++i) {
      const raw = DAG_DATA.nodes[i];
      const kl = classifyKind(raw);
      const isGhost = !!(raw.flags && (raw.flags & 2));
      const n = {
        id: raw.id, name: raw.name, _nl: (raw.name || '').toLowerCase(),
        shortName: (raw.name || '').split('.').slice(-2).join('.'),
        kind: raw.kind || 'def', _kl: kl, flags: raw.flags || 0,
        isTarget: !!raw.isTarget, isGhost: isGhost,
        sig: raw.sig || '', ai1: raw.ai1 || '', ai2: raw.ai2 || '',
        depth: 0, x: 0, y: 0, rad: raw.isTarget ? 11 : (kl === 2 ? 8.5 : (kl === 1 ? 6.2 : 5.0)),
        axioms: null, inSpine: false
      };
      nodes.push(n);
      nodeMap.set(n.id, n);
      deps.set(n.id, []);
      rev.set(n.id, []);
    }

    for (let i = 0; i < DAG_DATA.edges.length; ++i) {
      const e = DAG_DATA.edges[i];
      if (!nodeMap.has(e.from) || !nodeMap.has(e.to) || e.from === e.to) continue;
      deps.get(e.from).push(e.to);
      rev.get(e.to).push(e.from);
      edges.push({ from: e.from, to: e.to, u: nodeMap.get(e.from), v: nodeMap.get(e.to), inSpine: false });
    }

    // Bottom-up topological depth: axioms/leaves = 0, target = maxDepth
    const memo = new Map(), vis = new Set();
    function getDepth(id) {
      if (memo.has(id)) return memo.get(id);
      if (vis.has(id)) return 0;
      vis.add(id);
      let d = 0;
      const arr = deps.get(id) || [];
      for (let i = 0; i < arr.length; ++i) {
        const cd = getDepth(arr[i]) + 1;
        if (cd > d) d = cd;
      }
      memo.set(id, d);
      return d;
    }
    maxDepth = 0;
    for (let i = 0; i < nodes.length; ++i) {
      nodes[i].depth = getDepth(nodes[i].id);
      if (nodes[i].depth > maxDepth) maxDepth = nodes[i].depth;
    }
    const target = nodes.find(n => n.isTarget) || nodes[nodes.length - 1];
    if (target) {
      target.depth = Math.max(target.depth, maxDepth);
      maxDepth = target.depth;
    }

    // Critical Proof Spine: longest path from target down to axioms
    if (target) {
      let cur = target;
      const seen = new Set();
      while (cur && !seen.has(cur.id)) {
        seen.add(cur.id);
        cur.inSpine = true;
        spineSet.add(cur.id);
        const ch = deps.get(cur.id) || [];
        let best = null, bestD = -1;
        for (let i = 0; i < ch.length; ++i) {
          const cn = nodeMap.get(ch[i]);
          if (cn && !seen.has(cn.id) && cn.depth > bestD) { bestD = cn.depth; best = cn; }
        }
        if (best) {
          spineEdges.push({ from: cur.id, to: best.id });
        }
        cur = best;
      }
      for (let i = 0; i < edges.length; ++i) {
        if (spineSet.has(edges[i].from) && spineSet.has(edges[i].to)) edges[i].inSpine = true;
      }
    }

    // Group by layer (bottom-up: depth 0 at bottom, maxDepth at top)
    const layers = new Map();
    for (let i = 0; i < nodes.length; ++i) {
      const d = nodes[i].depth;
      if (!layers.has(d)) layers.set(d, []);
      layers.get(d).push(nodes[i]);
    }
    const rowGap = Math.max(68, Math.min(110, 900 / Math.max(1, maxDepth + 1)));
    layers.forEach((arr, d) => {
      arr.sort((a, b) => (b.inSpine ? 1 : 0) - (a.inSpine ? 1 : 0) || (b._kl - a._kl) || a.id - b.id);
      const colGap = arr.length > 60 ? 28 : (arr.length > 20 ? 44 : 78);
      const y = (maxDepth - d) * rowGap;
      const span = (arr.length - 1) * colGap;
      for (let i = 0; i < arr.length; ++i) {
        arr[i].x = -span * 0.5 + i * colGap;
        arr[i].y = y + ((i % 2) * 8 - 4);
      }
    });

    // 3 passes of barycenter relaxation + non-overlapping spacing
    for (let pass = 0; pass < 3; ++pass) {
      layers.forEach((arr) => {
        if (arr.length <= 1) return;
        for (let i = 0; i < arr.length; ++i) {
          const n = arr[i];
          const nb = (deps.get(n.id) || []).concat(rev.get(n.id) || []);
          if (!nb.length) continue;
          let sx = 0, cnt = 0;
          for (let j = 0; j < nb.length; ++j) {
            const m = nodeMap.get(nb[j]);
            if (m) { sx += m.x; cnt++; }
          }
          if (cnt) n._tx = n.x * 0.35 + (sx / cnt) * 0.65;
          else n._tx = n.x;
        }
        arr.sort((a, b) => a._tx - b._tx);
        const minGap = arr.length > 60 ? 24 : 38;
        for (let i = 1; i < arr.length; ++i) {
          if (arr[i]._tx - arr[i - 1]._tx < minGap) arr[i]._tx = arr[i - 1]._tx + minGap;
        }
        const mid = (arr[0]._tx + arr[arr.length - 1]._tx) * 0.5;
        for (let i = 0; i < arr.length; ++i) arr[i].x = arr[i]._tx - mid;
      });
    }

    nodeInstData = new Float32Array(Math.max(1, nodes.length) * 8);
    // 6 segments per curved edge => 12 vertices per edge => 12 * 6 floats
    edgeVertData = new Float32Array(Math.max(1, edges.length) * 12 * 6);

    depthLimit = maxDepth;
    const dSlider = document.getElementById('dag-depth');
    if (dSlider) { dSlider.max = String(maxDepth); dSlider.value = String(maxDepth); }
    const dLbl = document.getElementById('dag-depth-val');
    if (dLbl) dLbl.textContent = 'Depth ' + maxDepth + '/' + maxDepth;
  }

  function collectCone(startId, adj) {
    const res = new Set([startId]);
    const q = [startId];
    for (let i = 0; i < q.length; ++i) {
      const arr = adj.get(q[i]);
      if (!arr) continue;
      for (let j = 0; j < arr.length; ++j) {
        if (!res.has(arr[j])) { res.add(arr[j]); q.push(arr[j]); }
      }
    }
    return res;
  }

  function getAxiomFootprint(nid) {
    const n = nodeMap.get(nid);
    if (!n) return [];
    if (n.axioms) return n.axioms;
    const cone = collectCone(nid, deps);
    const axs = [];
    cone.forEach(id => {
      const m = nodeMap.get(id);
      if (m && m._kl === 2) axs.push(m.name);
    });
    n.axioms = axs;
    return axs;
  }

  function updateFocusCache() {
    const fid = selectedId !== null ? selectedId : hoverId;
    if (fid === cachedFocus) return;
    cachedFocus = fid;
    if (fid === null) { coneUp = coneDn = coneAll = null; return; }
    coneUp = collectCone(fid, deps);
    coneDn = collectCone(fid, rev);
    coneAll = new Set([...coneUp, ...coneDn]);
  }

  function nodeVisible(n) {
    if (n.depth > depthLimit) return false;
    if (spineOnly && !n.inSpine) return false;
    if (!showGhosts && n.isGhost) return false;
    if (kindFilter === 'thm' && n._kl !== 1) return false;
    if (kindFilter === 'ax' && n._kl !== 2) return false;
    if (kindFilter === 'def' && n._kl !== 0) return false;
    return true;
  }

  function resize() {
    if (!glCanvas || !hudCanvas) return;
    const r = glCanvas.parentElement.getBoundingClientRect();
    dpr = Math.min(2, window.devicePixelRatio || 1);
    const nw = Math.max(300, Math.floor(r.width));
    const nh = Math.max(300, Math.floor(r.height));
    if (nw === cw && nh === ch) return;
    cw = nw; ch = nh;
    glCanvas.width = Math.floor(cw * dpr); glCanvas.height = Math.floor(ch * dpr);
    hudCanvas.width = Math.floor(cw * dpr); hudCanvas.height = Math.floor(ch * dpr);
    glCanvas.style.width = cw + 'px'; glCanvas.style.height = ch + 'px';
    hudCanvas.style.width = cw + 'px'; hudCanvas.style.height = ch + 'px';
    if (useGL && gl) gl.viewport(0, 0, glCanvas.width, glCanvas.height);
  }

  function screenToWorld(cx, cy) {
    const r = hudCanvas.getBoundingClientRect();
    return { x: (cx - r.left - cw * 0.5 - camX) / camZ, y: (cy - r.top - camY) / camZ };
  }

  function worldToScreen(wx, wy) {
    return { x: cw * 0.5 + camX + wx * camZ, y: camY + wy * camZ };
  }

  function nearestNode(wx, wy, maxPx) {
    const mr = maxPx / Math.max(0.05, camZ);
    let best = null, bd = mr * mr;
    for (let i = nodes.length - 1; i >= 0; --i) {
      const n = nodes[i];
      if (!nodeVisible(n)) continue;
      const dx = wx - n.x, dy = wy - n.y, d2 = dx * dx + dy * dy;
      if (d2 < bd) { bd = d2; best = n; }
    }
    return best;
  }

  function drawGridAndOverlay(ts) {
    hudCtx.setTransform(dpr, 0, 0, dpr, 0, 0);
    hudCtx.clearRect(0, 0, cw, ch);

    // Hairline observatory coordinate grid
    const step = camZ < 0.25 ? 240 : (camZ < 0.6 ? 120 : 60);
    const pxStep = step * camZ;
    if (pxStep >= 24) {
      hudCtx.strokeStyle = 'rgba(148,163,184,0.06)';
      hudCtx.lineWidth = 1;
      hudCtx.beginPath();
      const ox = ((cw * 0.5 + camX) % pxStep + pxStep) % pxStep;
      const oy = ((camY) % pxStep + pxStep) % pxStep;
      for (let x = ox; x < cw; x += pxStep) { hudCtx.moveTo(x, 0); hudCtx.lineTo(x, ch); }
      for (let y = oy; y < ch; y += pxStep) { hudCtx.moveTo(0, y); hudCtx.lineTo(cw, y); }
      hudCtx.stroke();
    }

    // Ignition Wave horizontal energy beam
    const waveDepth = ignProgress * (maxDepth + 0.5);
    if (ignPlaying || ignProgress < 0.999) {
      const target = nodes.find(n => n.isTarget);
      const yMin = target ? target.y : 0;
      const yMax = nodes.length ? Math.max(...nodes.map(n => n.y)) : 400;
      const wy = yMax - (ignProgress) * (yMax - yMin);
      const sy = worldToScreen(0, wy).y;
      const g = hudCtx.createLinearGradient(0, sy - 28, 0, sy + 28);
      g.addColorStop(0, 'rgba(225,29,72,0)');
      g.addColorStop(0.5, 'rgba(255,42,75,0.28)');
      g.addColorStop(1, 'rgba(225,29,72,0)');
      hudCtx.fillStyle = g;
      hudCtx.fillRect(0, sy - 28, cw, 56);
    }

    // Ignition completion kernel checkmarks banner
    if (ignDoneFlash > 0) {
      const a = Math.min(1, ignDoneFlash);
      hudCtx.save();
      hudCtx.globalAlpha = a;
      hudCtx.fillStyle = 'rgba(5,5,7,0.88)';
      hudCtx.strokeStyle = 'rgba(225,29,72,0.85)';
      hudCtx.lineWidth = 1;
      const bw = 340, bh = 32, bx = (cw - bw) * 0.5, by = 14;
      hudCtx.fillRect(bx, by, bw, bh);
      hudCtx.strokeRect(bx, by, bw, bh);
      hudCtx.fillStyle = '#f8fafc';
      hudCtx.font = '700 11px ui-monospace, monospace';
      hudCtx.textAlign = 'center';
      hudCtx.fillText('VERIFICATION WAVE COMPLETE · KERNELS CHECKED', cw * 0.5, by + 20);
      hudCtx.restore();
    }

    // Zoom-adaptive LOD Labels (zero text soup!)
    const showAllLabels = camZ >= 0.72;
    const showSpineLabels = camZ >= 0.28;
    hudCtx.font = '500 10.5px ui-monospace, monospace';
    hudCtx.textAlign = 'left';
    let drawn = 0;
    const placed = [];

    for (let i = 0; i < nodes.length && drawn < 120; ++i) {
      const n = nodes[i];
      if (!nodeVisible(n)) continue;
      const isHi = (n.id === selectedId || n.id === hoverId || n.isTarget);
      const isSearchHit = searchQuery && n._nl.includes(searchQuery);
      if (!isHi && !isSearchHit && !(showSpineLabels && n.inSpine) && !showAllLabels) continue;
      if (coneAll && !coneAll.has(n.id) && !isHi) continue;

      const s = worldToScreen(n.x, n.y);
      if (s.x < -80 || s.x > cw + 80 || s.y < -30 || s.y > ch + 30) continue;

      // Simple screen-space collision box to prevent overlapping text
      const lx = s.x + Math.max(6, n.rad * camZ) + 5;
      const ly = s.y + 3.5;
      let clash = false;
      if (!isHi) {
        for (let k = 0; k < placed.length; ++k) {
          if (Math.abs(lx - placed[k][0]) < 115 && Math.abs(ly - placed[k][1]) < 15) { clash = true; break; }
        }
      }
      if (clash) continue;
      placed.push([lx, ly]);
      drawn++;

      const lbl = n.isTarget ? n.name : n.shortName;
      hudCtx.fillStyle = n.isTarget ? '#ff2a4b' : (n._kl === 2 ? '#fbbf24' : (n.inSpine ? '#f8fafc' : 'rgba(226,232,240,0.82)'));
      if (isHi) hudCtx.font = '700 11.5px ui-monospace, monospace';
      else hudCtx.font = '500 10.5px ui-monospace, monospace';
      hudCtx.fillText(lbl, lx, ly);
    }

    // Fallback 2D rendering if WebGL2 unavailable
    if (!useGL) {
      // Draw edges + nodes on hudCtx underneath labels (simple clean fallback)
      hudCtx.save();
      hudCtx.globalCompositeOperation = 'destination-over';
      for (let i = 0; i < edges.length; ++i) {
        const e = edges[i];
        if (!nodeVisible(e.u) || !nodeVisible(e.v)) continue;
        const p1 = worldToScreen(e.u.x, e.u.y), p2 = worldToScreen(e.v.x, e.v.y);
        const active = coneAll ? (coneAll.has(e.from) && coneAll.has(e.to)) : e.inSpine;
        hudCtx.strokeStyle = active ? 'rgba(225,29,72,0.55)' : 'rgba(100,116,139,0.12)';
        hudCtx.lineWidth = active ? 1.4 : 0.7;
        hudCtx.beginPath();
        const my = (p1.y + p2.y) * 0.5;
        hudCtx.moveTo(p1.x, p1.y);
        hudCtx.bezierCurveTo(p1.x, my, p2.x, my, p2.x, p2.y);
        hudCtx.stroke();
      }
      for (let i = 0; i < nodes.length; ++i) {
        const n = nodes[i];
        if (!nodeVisible(n)) continue;
        const p = worldToScreen(n.x, n.y);
        const dim = coneAll && !coneAll.has(n.id);
        hudCtx.fillStyle = n.isTarget || n.inSpine ? (dim ? 'rgba(225,29,72,0.12)' : '#ff2a4b')
          : (n._kl === 2 ? (dim ? 'rgba(245,158,11,0.12)' : '#f59e0b') : (dim ? 'rgba(148,163,184,0.1)' : '#e2e8f0'));
        hudCtx.beginPath();
        hudCtx.arc(p.x, p.y, Math.max(2.2, n.rad * camZ), 0, Math.PI * 2);
        hudCtx.fill();
      }
      hudCtx.fillStyle = '#050507';
      hudCtx.fillRect(0, 0, cw, ch);
      hudCtx.restore();
    }
  }

  function renderWebGL2(ts) {
    gl.clearColor(COL.bg[0], COL.bg[1], COL.bg[2], 1.0);
    gl.clear(gl.COLOR_BUFFER_BIT);

    const waveDepth = ignProgress * (maxDepth + 0.5);
    const hasSearch = searchQuery.length > 0;
    const fid = selectedId !== null ? selectedId : hoverId;

    // 1. Pack curved cubic Bézier edges into edgeVertData
    let ev = 0;
    const SEGS = 6;
    for (let i = 0; i < edges.length; ++i) {
      const e = edges[i];
      if (!nodeVisible(e.u) || !nodeVisible(e.v)) continue;
      if (e.u.depth > waveDepth && e.v.depth > waveDepth && ignProgress < 0.999) continue;

      const inCone = coneAll ? (coneAll.has(e.from) && coneAll.has(e.to)) : false;
      const active = coneAll ? inCone : e.inSpine;
      let r, g, b, a;
      if (active) {
        r = COL.crimsonBright[0]; g = COL.crimsonBright[1]; b = COL.crimsonBright[2];
        a = coneAll ? 0.72 : 0.42;
      } else if (coneAll) {
        r = COL.edgeBase[0]; g = COL.edgeBase[1]; b = COL.edgeBase[2]; a = 0.04;
      } else {
        r = COL.edgeBase[0]; g = COL.edgeBase[1]; b = COL.edgeBase[2]; a = 0.14;
      }
      // Ignition pulse brighten near wave front
      if (ignProgress < 0.999 && Math.abs(e.u.depth - waveDepth) < 1.5) {
        r = COL.crimsonBright[0]; g = COL.crimsonBright[1]; b = COL.crimsonBright[2]; a = Math.max(a, 0.85);
      }

      const x0 = e.u.x, y0 = e.u.y, x3 = e.v.x, y3 = e.v.y;
      const my = (y0 + y3) * 0.5;
      let px = x0, py = y0;
      for (let s = 1; s <= SEGS; ++s) {
        const t = s / SEGS, u = 1 - t;
        const bx = u*u*u*x0 + 3*u*u*t*x0 + 3*u*t*t*x3 + t*t*t*x3;
        const by = u*u*u*y0 + 3*u*u*t*my + 3*u*t*t*my + t*t*t*y3;
        edgeVertData[ev++] = px; edgeVertData[ev++] = py; edgeVertData[ev++] = r; edgeVertData[ev++] = g; edgeVertData[ev++] = b; edgeVertData[ev++] = a;
        edgeVertData[ev++] = bx; edgeVertData[ev++] = by; edgeVertData[ev++] = r; edgeVertData[ev++] = g; edgeVertData[ev++] = b; edgeVertData[ev++] = a;
        px = bx; py = by;
      }
    }
    edgeVertCount = ev / 6;

    if (edgeVertCount > 0) {
      gl.useProgram(edgeProg);
      gl.uniform2f(uEdgeRes, cw, ch);
      gl.uniform3f(uEdgeCam, camX, camY, camZ);
      gl.bindVertexArray(edgeVao);
      gl.bindBuffer(gl.ARRAY_BUFFER, edgeVertBuf);
      gl.bufferData(gl.ARRAY_BUFFER, edgeVertData.subarray(0, ev), gl.DYNAMIC_DRAW);
      gl.drawArrays(gl.LINES, 0, edgeVertCount);
    }

    // 2. Pack instanced nodes
    let ni = 0, visCount = 0;
    const pulse = 0.5 + 0.5 * Math.sin(ts * 0.004);
    for (let i = 0; i < nodes.length; ++i) {
      const n = nodes[i];
      if (!nodeVisible(n)) continue;
      let col = COL.silver;
      if (n.isTarget || n.inSpine) col = COL.crimsonBright;
      else if (n._kl === 2) col = COL.gold;
      else if (n.isGhost) col = COL.ghost;
      else if (n._kl === 0) col = COL.mutedSilver;

      let alpha = n.isGhost ? 0.25 : 0.92;
      let glow = n.isTarget ? (0.85 + 0.15 * pulse) : (n.inSpine ? 0.55 : (n._kl === 2 ? 0.5 : 0.15));

      if (coneAll && !coneAll.has(n.id)) { alpha = 0.10; glow = 0.0; }
      if (hasSearch) {
        if (n._nl.includes(searchQuery)) { glow = 1.0; alpha = 1.0; }
        else { alpha *= 0.16; glow = 0.0; }
      }
      if (n.id === fid) { glow = 1.0; alpha = 1.0; }

      if (ignProgress < 0.999) {
        if (n.depth > waveDepth) { alpha *= 0.08; glow = 0.0; }
        else if (Math.abs(n.depth - waveDepth) < 1.2) { glow = 1.0; alpha = 1.0; }
      }

      nodeInstData[ni++] = n.x;
      nodeInstData[ni++] = n.y;
      nodeInstData[ni++] = n.rad;
      nodeInstData[ni++] = col[0];
      nodeInstData[ni++] = col[1];
      nodeInstData[ni++] = col[2];
      nodeInstData[ni++] = alpha;
      nodeInstData[ni++] = glow;
      visCount++;
    }

    if (visCount > 0) {
      gl.useProgram(nodeProg);
      gl.uniform2f(uNodeRes, cw, ch);
      gl.uniform3f(uNodeCam, camX, camY, camZ);
      gl.bindVertexArray(nodeVao);
      gl.bindBuffer(gl.ARRAY_BUFFER, nodeInstBuf);
      gl.bufferData(gl.ARRAY_BUFFER, nodeInstData.subarray(0, ni), gl.DYNAMIC_DRAW);
      gl.drawArraysInstanced(gl.TRIANGLES, 0, 6, visCount);
    }
    gl.bindVertexArray(null);
  }

  function frame(ts) {
    if (!ready) return;
    resize();
    updateFocusCache();

    // Smooth inertial camera
    if (!dragging) {
      tCamX += vx; tCamY += vy;
      vx *= 0.88; vy *= 0.88;
      if (Math.abs(vx) < 0.05) vx = 0;
      if (Math.abs(vy) < 0.05) vy = 0;
    }
    camX += (tCamX - camX) * 0.16;
    camY += (tCamY - camY) * 0.16;
    camZ += (tCamZ - camZ) * 0.16;

    // Ignition Mode timeline
    if (ignPlaying) {
      const dt = ignLastTs ? Math.min(0.05, (ts - ignLastTs) * 0.001) : 0.016;
      ignProgress += dt * 0.18;
      if (ignProgress >= 1.0) {
        ignProgress = 1.0;
        ignPlaying = false;
        ignDoneFlash = 2.4;
        const pb = document.getElementById('dag-ign-btn');
        if (pb) pb.textContent = 'Play Ignition';
      }
      const sc = document.getElementById('dag-ign-scrub');
      if (sc) sc.value = String(Math.round(ignProgress * 100));
    }
    ignLastTs = ts;
    if (ignDoneFlash > 0) ignDoneFlash = Math.max(0, ignDoneFlash - 0.015);

    if (useGL && gl) renderWebGL2(ts);
    drawGridAndOverlay(ts);

    fpsFrames++;
    if (ts - lastFpsT >= 500) {
      fps = Math.round(fpsFrames * 1000 / Math.max(1, ts - lastFpsT));
      fpsFrames = 0; lastFpsT = ts;
      const hud = document.getElementById('dag-hud');
      if (hud) hud.textContent = (useGL ? 'WebGL2' : 'Canvas2D') + ' · ' + fps + ' FPS · ' + Math.round(camZ * 100) + '% · ' + nodes.length + ' nodes';
    }
    requestAnimationFrame(frame);
  }

  function openNodeInspector(n) {
    selectedId = n.id;
    cachedFocus = -1;
    const elName = document.getElementById('ins-name');
    const elMeta = document.getElementById('ins-meta');
    const elSig = document.getElementById('ins-sig');
    const elAi = document.getElementById('ins-ai');
    if (!elName) return;

    const up = (deps.get(n.id) || []).map(id => nodeMap.get(id)).filter(Boolean);
    const dn = (rev.get(n.id) || []).map(id => nodeMap.get(id)).filter(Boolean);
    const axs = getAxiomFootprint(n.id);

    elName.textContent = n.name;
    elMeta.innerHTML =
      '<span class="tier-badge">' + n.kind + '</span>' +
      (n.isTarget ? ' <span class="pill ok">Target Theorem</span>' : '') +
      (n.inSpine ? ' <span class="tier-badge" style="border-color:#e11d48;color:#ff2a4b">Critical Spine</span>' : '') +
      '<div style="font-size:11.5px;color:var(--muted);margin-top:8px">Depth <strong>' + n.depth + '/' + maxDepth + '</strong> &middot; ' + up.length + ' deps &middot; ' + dn.length + ' dependents</div>' +
      '<div style="font-size:11px;color:#f59e0b;margin-top:4px">Axiom footprint: ' + (axs.length ? axs.join(', ') : 'none (constructive)') + '</div>';

    elSig.textContent = n.sig || '(signature unavailable)';
    let extra = '';
    if (up.length) {
      extra += '<div style="font-size:10.5px;font-weight:700;letter-spacing:0.08em;text-transform:uppercase;color:var(--muted);margin-top:10px">Depends On (' + up.length + ')</div><div class="ins-deps">' +
        up.slice(0, 28).map(x => '<button type="button" class="ins-dep" onclick="focusNodeById(' + x.id + ')">' + x.name + '</button>').join('') + '</div>';
    }
    if (dn.length) {
      extra += '<div style="font-size:10.5px;font-weight:700;letter-spacing:0.08em;text-transform:uppercase;color:var(--muted);margin-top:8px">Used By (' + dn.length + ')</div><div class="ins-deps">' +
        dn.slice(0, 28).map(x => '<button type="button" class="ins-dep" onclick="focusNodeById(' + x.id + ')">' + x.name + '</button>').join('') + '</div>';
    }
    elAi.innerHTML = (n.ai1 ? '<div class="ai-box"><div class="ai-tag">UNVERIFIED_AI_EXPLANATION</div><p style="font-size:13px;margin-bottom:6px">' + n.ai1 + '</p><p style="font-size:12px;color:var(--muted)">' + n.ai2 + '</p></div>' : '') + extra;
    document.getElementById('inspector').classList.add('open');
  }

  function fitBox(list, snap) {
    if (!list.length) return;
    resize();
    let x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9;
    for (let i = 0; i < list.length; ++i) {
      const n = list[i];
      if (n.x < x0) x0 = n.x; if (n.x > x1) x1 = n.x;
      if (n.y < y0) y0 = n.y; if (n.y > y1) y1 = n.y;
    }
    const gw = Math.max(220, x1 - x0 + 140), gh = Math.max(160, y1 - y0 + 140);
    tCamZ = Math.max(0.05, Math.min(1.5, Math.min(cw / gw, ch / gh)));
    tCamX = -((x0 + x1) * 0.5) * tCamZ;
    tCamY = (ch - (y0 + y1) * tCamZ) * 0.5;
    if (snap) { camX = tCamX; camY = tCamY; camZ = tCamZ; }
  }

  function bindEvents() {
    hudCanvas.addEventListener('mousedown', e => {
      const w = screenToWorld(e.clientX, e.clientY);
      dragNode = nearestNode(w.x, w.y, 14);
      dragging = true; dragMoved = false; lastX = e.clientX; lastY = e.clientY; vx = 0; vy = 0;
    });
    window.addEventListener('mousemove', e => {
      if (dragging) {
        const dx = e.clientX - lastX, dy = e.clientY - lastY;
        if (Math.hypot(dx, dy) > 3) dragMoved = true;
        if (dragNode) { dragNode.x += dx / camZ; dragNode.y += dy / camZ; }
        else { tCamX += dx; tCamY += dy; vx = dx * 0.45; vy = dy * 0.45; }
        lastX = e.clientX; lastY = e.clientY;
        return;
      }
      if (!hudCanvas) return;
      const r = hudCanvas.getBoundingClientRect();
      if (e.clientX < r.left || e.clientX > r.right || e.clientY < r.top || e.clientY > r.bottom) {
        if (hoverId !== null) { hoverId = null; }
        return;
      }
      const w = screenToWorld(e.clientX, e.clientY);
      const hit = nearestNode(w.x, w.y, 14);
      hoverId = hit ? hit.id : null;
      hudCanvas.style.cursor = hit ? 'pointer' : 'grab';
      const tip = document.getElementById('dag-tip');
      if (tip) {
        if (hit) {
          tip.style.display = 'block';
          tip.style.left = Math.min(cw - 290, e.clientX - r.left + 14) + 'px';
          tip.style.top = Math.min(ch - 80, e.clientY - r.top + 14) + 'px';
          tip.innerHTML = '<strong>' + hit.name + '</strong><br><span style="color:var(--muted)">' + hit.kind + ' · depth ' + hit.depth + '/' + maxDepth + '</span>';
        } else {
          tip.style.display = 'none';
        }
      }
    });
    window.addEventListener('mouseup', () => {
      if (dragging && !dragMoved && dragNode) openNodeInspector(dragNode);
      dragging = false; dragNode = null;
    });
    hudCanvas.addEventListener('wheel', e => {
      e.preventDefault();
      const r = hudCanvas.getBoundingClientRect();
      const mx = e.clientX - r.left - cw * 0.5, my = e.clientY - r.top;
      const f = e.deltaY < 0 ? 1.15 : 0.87;
      const nz = Math.max(0.05, Math.min(4.5, tCamZ * f));
      const ratio = nz / tCamZ;
      tCamX = mx - (mx - tCamX) * ratio;
      tCamY = my - (my - tCamY) * ratio;
      tCamZ = nz;
    }, { passive: false });

    // Keyboard shortcuts: '/' for fuzzy search, 'F' for fullscreen, 'Space' for Ignition
    window.addEventListener('keydown', e => {
      const dagSec = document.getElementById('tab-dag');
      if (!dagSec || dagSec.classList.contains('hidden')) return;
      const tag = (document.activeElement && document.activeElement.tagName) || '';
      if (e.key === '/' && tag !== 'INPUT' && tag !== 'TEXTAREA') {
        e.preventDefault();
        const inp = document.getElementById('dag-search');
        if (inp) { inp.focus(); inp.select(); }
      } else if (e.key === 'Escape') {
        window.closeInspector();
      } else if ((e.key === 'f' || e.key === 'F') && tag !== 'INPUT') {
        window.toggleDagFullscreen();
      }
    });
  }

  // Public API expected by html_report.c toolbar
  window.initDag = function () {
    if (ready) return;
    glCanvas = document.getElementById('dag-canvas');
    hudCanvas = document.getElementById('dag-hud-canvas');
    if (!glCanvas || !hudCanvas) return;
    hudCtx = hudCanvas.getContext('2d');
    computeLayout();
    useGL = initWebGL2();
    resize();
    fitBox(nodes, true);
    bindEvents();
    ready = true;
    requestAnimationFrame(frame);
  };
  window.drawDag = function () {
    const inp = document.getElementById('dag-search');
    searchQuery = inp ? inp.value.trim().toLowerCase() : '';
  };
  window.cacheDagTheme = function () {};
  window.scheduleDraw = function () {};
  window.closeInspector = function () {
    selectedId = null; cachedFocus = -1;
    const ins = document.getElementById('inspector');
    if (ins) ins.classList.remove('open');
  };
  window.focusNodeById = function (id) {
    const n = nodeMap.get(id);
    if (!n) return;
    tCamZ = Math.max(tCamZ, 1.05);
    tCamX = -n.x * tCamZ;
    tCamY = ch * 0.5 - n.y * tCamZ;
    openNodeInspector(n);
  };
  window.focusTargetNode = function () {
    const t = nodes.find(n => n.isTarget) || nodes[0];
    if (t) window.focusNodeById(t.id);
  };
  window.focusCriticalSpine = function () {
    const sp = nodes.filter(n => n.inSpine);
    fitBox(sp.length ? sp : nodes, false);
  };
  window.toggleSpineOnly = function (btn) {
    spineOnly = !spineOnly;
    if (btn) btn.classList.toggle('active', spineOnly);
    fitBox(spineOnly ? nodes.filter(n => n.inSpine) : nodes, false);
  };
  window.setDagDepth = function (v) {
    depthLimit = parseInt(v, 10);
    const lbl = document.getElementById('dag-depth-val');
    if (lbl) lbl.textContent = 'Depth ' + depthLimit + '/' + maxDepth;
  };
  window.toggleIgnition = function () {
    const btn = document.getElementById('dag-ign-btn');
    if (ignPlaying) {
      ignPlaying = false;
      if (btn) btn.textContent = 'Play Ignition';
      return;
    }
    if (ignProgress >= 0.99) ignProgress = 0.0;
    ignPlaying = true;
    ignLastTs = performance.now();
    if (btn) btn.textContent = 'Pause';
  };
  window.scrubIgnition = function (v) {
    ignPlaying = false;
    ignProgress = Math.max(0, Math.min(1, parseFloat(v) / 100));
    const btn = document.getElementById('dag-ign-btn');
    if (btn) btn.textContent = 'Play Ignition';
  };
  window.setDagKind = function (k, el) {
    kindFilter = k;
    document.querySelectorAll('.dag-btn[data-kf]').forEach(b => b.classList.remove('active'));
    if (el) el.classList.add('active');
  };
  window.jumpSearchNode = function () {
    const q = (document.getElementById('dag-search').value || '').trim().toLowerCase();
    if (!q) return;
    const hit = nodes.find(n => n._nl.includes(q));
    if (hit) window.focusNodeById(hit.id);
  };
  window.zoomDag = function (f) {
    const nz = Math.max(0.05, Math.min(4.5, tCamZ * f));
    const cy = ch * 0.5;
    tCamY = cy - (cy - tCamY) * (nz / tCamZ);
    tCamX = tCamX * (nz / tCamZ);
    tCamZ = nz;
  };
  window.resetDagView = function () {
    selectedId = null; hoverId = null; cachedFocus = -1; spineOnly = false;
    ignPlaying = false; ignProgress = 1.0; depthLimit = maxDepth;
    const inp = document.getElementById('dag-search'); if (inp) inp.value = '';
    searchQuery = '';
    const dSlider = document.getElementById('dag-depth'); if (dSlider) dSlider.value = String(maxDepth);
    const sc = document.getElementById('dag-ign-scrub'); if (sc) sc.value = '100';
    window.setDagKind('all', document.querySelector('.dag-btn[data-kf=all]'));
    fitBox(nodes, false);
  };
  window.toggleDagFullscreen = function () {
    const st = document.getElementById('dag-stage');
    if (!st) return;
    if (document.fullscreenElement === st) { document.exitFullscreen().catch(() => {}); st.classList.remove('fs'); }
    else if (st.classList.contains('fs')) { st.classList.remove('fs'); }
    else if (st.requestFullscreen) { st.requestFullscreen().catch(() => { st.classList.add('fs'); }); }
    else { st.classList.add('fs'); }
    setTimeout(() => { cw = 0; ch = 0; resize(); fitBox(nodes, false); }, 80);
  };
})();
