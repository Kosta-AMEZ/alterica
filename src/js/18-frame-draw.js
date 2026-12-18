// ======================= FRAME DRAW =======================
// ----- occupation overlay (control grid) -----
let OVL, OVLCTX, OVLIMG, lastOvl = 0;
function initOverlay() { OVL = document.createElement('canvas'); OVL.width = GW; OVL.height = GH; OVLCTX = OVL.getContext('2d'); OVLIMG = OVLCTX.createImageData(GW, GH); }
function ovlColor(c, D) {
  const o = c * 4, p = cellProv[c], x = CTRL[c] - 1;
  if (p < 0 || x < 0 || x === OWNI[p] || !G) { D[o + 3] = 0; return; }
  const viewer = G.player || VIEW.viewer;
  const col = VIEW.mode === 'diplomatic' ? diploColor(viewer, ALL[x]) : ccol(ALL[x]);
  D[o] = col[0] * 0.92; D[o + 1] = col[1] * 0.92; D[o + 2] = col[2] * 0.92; D[o + 3] = 150;
}
// ----- front lines (between territories of nations at war) -----
let FRONT_PATH = null, frontDirty = true, lastFront = 0;
function buildFronts() {
  const adj = new Map(); let ne = 0;
  const V = (x, y) => y * (GW + 1) + x;
  const add = (a, b) => { (adj.get(a) || adj.set(a, []).get(a)).push(b); (adj.get(b) || adj.set(b, []).get(b)).push(a); ne++; };
  for (let y = 0; y < GH; y++) for (let x = 0; x < GW; x++) {
    const c = y * GW + x, a = CTRL[c] - 1; if (a < 0) continue;
    if (x + 1 < GW) { const b = CTRL[c + 1] - 1; if (b >= 0 && b !== a && WARM[a * NA + b]) add(V(x + 1, y), V(x + 1, y + 1)); }
    if (y + 1 < GH) { const b = CTRL[c + GW] - 1; if (b >= 0 && b !== a && WARM[a * NA + b]) add(V(x, y + 1), V(x + 1, y + 1)); }
  }
  const path = new Path2D();
  if (!ne) { if (FRONT_PATH) BASE_VER++; FRONT_PATH = null; return; }
  const used = new Set(), ek = (a, b) => a < b ? a * 1e6 + b : b * 1e6 + a;
  const starts = [...adj.keys()].sort((a, b) => (adj.get(a).length === 2) - (adj.get(b).length === 2));
  const W1 = GW + 1, sc = CELL * S;
  for (const s of starts) for (const n0 of adj.get(s)) {
    if (used.has(ek(s, n0))) continue;
    const line = [s]; let cur = s, nxt = n0;
    for (;;) { used.add(ek(cur, nxt)); line.push(nxt); const cand = adj.get(nxt).filter(v => !used.has(ek(nxt, v))); if (!cand.length) break; cur = nxt; nxt = cand[0]; }
    let pts = line.map(v => [(v % W1) * sc, Math.floor(v / W1) * sc]);
    if (pts.length < 3) continue; // ignore specks
    pts = rdp(pts, sc * 0.75); // straighten the cell staircase first
    for (let it = 0; it < 4 && pts.length > 2; it++) { // Chaikin smoothing
      const o = [pts[0]];
      for (let i = 0; i < pts.length - 1; i++) { const [ax, ay] = pts[i], [bx, by] = pts[i + 1]; o.push([ax * 0.75 + bx * 0.25, ay * 0.75 + by * 0.25], [ax * 0.25 + bx * 0.75, ay * 0.25 + by * 0.75]); }
      o.push(pts[pts.length - 1]); pts = o;
    }
    path.moveTo(pts[0][0], pts[0][1]); for (let i = 1; i < pts.length; i++) path.lineTo(pts[i][0], pts[i][1]);
  }
  FRONT_PATH = path; BASE_VER++;
}
function rdp(pts, eps) { // Ramer-Douglas-Peucker simplification
  if (pts.length < 3) return pts;
  const keep = new Uint8Array(pts.length); keep[0] = keep[pts.length - 1] = 1;
  const st = [[0, pts.length - 1]];
  while (st.length) {
    const [i0, i1] = st.pop(); const [ax, ay] = pts[i0], [bx, by] = pts[i1]; const dx = bx - ax, dy = by - ay, L = Math.hypot(dx, dy) || 1;
    let bi = -1, bd = eps;
    for (let i = i0 + 1; i < i1; i++) { const d = Math.abs((pts[i][0] - ax) * dy - (pts[i][1] - ay) * dx) / L; if (d > bd) { bd = d; bi = i; } }
    if (bi >= 0) { keep[bi] = 1; st.push([i0, bi], [bi, i1]); }
  }
  return pts.filter((_, i) => keep[i]);
}
// occupation tint is blurred once per update so its edges are soft
let OVLB = null, OVLBCTX = null, ovlBlurDirty = true;
function blurOverlay() {
  if (!OVLB) { OVLB = document.createElement('canvas'); OVLB.width = GW; OVLB.height = GH; OVLBCTX = OVLB.getContext('2d'); }
  OVLBCTX.clearRect(0, 0, GW, GH); OVLBCTX.filter = 'blur(1.2px)'; OVLBCTX.drawImage(OVL, 0, 0); OVLBCTX.filter = 'none';
  ovlBlurDirty = false;
}
// Occupation tint: drawn at twice the control-grid resolution, each pixel blending its four nearest
// cells and keeping the colour only past the halfway mark, so edges come out smooth instead of stepped.
let OVLH = null, OVLHCTX = null, OVLHIMG = null;
const OVL_COL = new Uint8Array(NA * 3);
function ovlPrepColors() {
  const viewer = G.player || VIEW.viewer;
  for (let x = 0; x < NA; x++) { const col = VIEW.mode === 'diplomatic' ? diploColor(viewer, ALL[x]) : ccol(ALL[x]); OVL_COL[x * 3] = col[0]; OVL_COL[x * 3 + 1] = col[1]; OVL_COL[x * 3 + 2] = col[2]; }
}
const occAt = (gx, gy) => { gx = gx < 0 ? 0 : gx >= GW ? GW - 1 : gx; gy = gy < 0 ? 0 : gy >= GH ? GH - 1 : gy; const c = gy * GW + gx, p = cellProv[c], x = CTRL[c] - 1; return p < 0 || x < 0 || x === OWNI[p] ? -1 : x; };
function ovlHiRegion(cx0, cy0, cx1, cy1) {
  const OW = GW * 2, OH = GH * 2, D = OVLHIMG.data;
  const u0 = Math.max(0, cx0 * 2 - 2), v0 = Math.max(0, cy0 * 2 - 2), u1 = Math.min(OW - 1, cx1 * 2 + 3), v1 = Math.min(OH - 1, cy1 * 2 + 3);
  const vals = [0, 0, 0, 0], wts = [0, 0, 0, 0];
  for (let v = v0; v <= v1; v++) {
    const fy = (v + 0.5) / 2 - 0.5, y0 = Math.floor(fy), ay = fy - y0;
    const my = Math.min(MH - 1, v * 2 + 1);
    for (let u = u0; u <= u1; u++) {
      const o = (v * OW + u) * 4;
      const mx = Math.min(MW - 1, u * 2 + 1);
      if (IDS[my * MW + mx] < 2) { D[o + 3] = 0; continue; } // only over province land
      const fx = (u + 0.5) / 2 - 0.5, x0 = Math.floor(fx), ax = fx - x0;
      const a = occAt(x0, y0), b = occAt(x0 + 1, y0), c = occAt(x0, y0 + 1), d = occAt(x0 + 1, y0 + 1);
      if (a < 0 && b < 0 && c < 0 && d < 0) { D[o + 3] = 0; continue; }
      vals[0] = a; wts[0] = (1 - ax) * (1 - ay); vals[1] = b; wts[1] = ax * (1 - ay); vals[2] = c; wts[2] = (1 - ax) * ay; vals[3] = d; wts[3] = ax * ay;
      let best = -1, bw = 0;
      for (let i = 0; i < 4; i++) { if (vals[i] < 0) continue; let w = 0; for (let j = 0; j < 4; j++) if (vals[j] === vals[i]) w += wts[j]; if (w > bw) { bw = w; best = vals[i]; } }
      if (best < 0 || bw < 0.5) { D[o + 3] = 0; continue; }
      D[o] = OVL_COL[best * 3]; D[o + 1] = OVL_COL[best * 3 + 1]; D[o + 2] = OVL_COL[best * 3 + 2]; D[o + 3] = 105;
    }
  }
  OVLHCTX.putImageData(OVLHIMG, 0, 0, u0, v0, u1 - u0 + 1, v1 - v0 + 1); BASE_VER++;
}
function flushOverlay(now) {
  if (!G) return;
  if (!OVLH) { OVLH = document.createElement('canvas'); OVLH.width = GW * 2; OVLH.height = GH * 2; OVLHCTX = OVLH.getContext('2d'); OVLHIMG = OVLHCTX.createImageData(GW * 2, GH * 2); }
  if ((frontDirty || ctrlDirty.length || ctrlAllDirty) && now - lastFront > 250) { frontDirty = false; lastFront = now; buildFronts(); }
  if (ctrlAllDirty) { ovlPrepColors(); ovlHiRegion(0, 0, GW - 1, GH - 1); ctrlAllDirty = false; ctrlDirty.length = 0; lastOvl = now; return; }
  if (!ctrlDirty.length || now - lastOvl < 90) return;
  ovlPrepColors();
  let x0 = GW, y0 = GH, x1 = 0, y1 = 0;
  for (const c of ctrlDirty) { const x = c % GW, y = (c / GW) | 0; if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
  ctrlDirty.length = 0; lastOvl = now;
  ovlHiRegion(x0, y0, x1, y1);
}

let DOT_HITS = [];
function worldToScreen(x, y) { return [(x - VIEW.x) * VIEW.z, (y - VIEW.y) * VIEW.z]; }
function screenToWorld(x, y) { return [x / VIEW.z + VIEW.x, y / VIEW.z + VIEW.y]; }
// the army under the pointer, if any (each army is 1,000 men at full strength)
function dotUnderMouse(mx, my) { const rr = Math.max(DOT.R * 1.7, 7.5 / (VIEW.z * S)); let b = null, bd = rr * rr; for (const d of G.dots) { const q = (d.x - mx) ** 2 + (d.y - my) ** 2; if (q < bd) { bd = q; b = d; } } return b; }
function provAtScreen(sx, sy) {
  const [wx, wy] = screenToWorld(sx, sy); const x = Math.floor(wx / S), y = Math.floor(wy / S);
  if (x < 0 || y < 0 || x >= MW || y >= MH) return -3;
  return IDS[y * MW + x] - 2;
}
function mapAtScreen(sx, sy) { const [wx, wy] = screenToWorld(sx, sy); return [wx / S, wy / S]; }
function pc(p) { return [PROV[p].cx * S + S / 2, PROV[p].cy * S + S / 2]; }
function drawPolys(ctx, lines) {
  for (const ln of lines) {
    if (Array.isArray(ln[0])) { ctx.moveTo(ln[0][0], ln[0][1]); for (let i = 1; i < ln.length; i++) ctx.lineTo(ln[i][0], ln[i][1]); }
    else { ctx.moveTo(ln[0] * S, ln[1] * S); for (let i = 2; i < ln.length; i += 2) ctx.lineTo(ln[i] * S, ln[i + 1] * S); }
  }
}
let DRAG_LINE = null, DRAG_BOX = null, HI_PATH = null;
// ----- smooth vector geometry: borders, coasts, rivers -----
function chaikin(pts, it, closed) {
  for (let k = 0; k < it && pts.length > 2; k++) {
    const o = [pts[0]];
    for (let i = 0; i < pts.length - 1; i++) {
      const a = pts[i], b = pts[i + 1];
      o.push(a.map((v, j) => v * 0.75 + b[j] * 0.25), a.map((v, j) => v * 0.25 + b[j] * 0.75));
    }
    o.push(pts[pts.length - 1]); pts = o;
  }
  return pts;
}
let STATEB_PATH = null;
let SBORD = null, POUTS = null, COAST_PATH = null, WILD_PATH = null, PROVB_PATH = null, CTRYB_PATH = null, bordersDirty = true;
let RIVER_BUCKETS = null, RIVER_FADE = [];
function initVectors() {
  SBORD = []; POUTS = Array.from({ length: NP }, () => []);
  COAST_PATH = new Path2D(); WILD_PATH = new Path2D();
  for (const [a, b, lines] of MAPDATA.borders) {
    for (const ln of lines) {
      const pts = []; for (let i = 0; i < ln.length; i += 2) pts.push([ln[i] * S, ln[i + 1] * S]);
      const sp = chaikin(pts, 3);
      const kind = (a === 0 || b === 0) ? 'coast' : (a === 1 || b === 1) ? 'wild' : 'prov';
      const rec = { a, b, sp, kind };
      SBORD.push(rec);
      if (a >= 2) POUTS[a - 2].push(sp); if (b >= 2) POUTS[b - 2].push(sp);
      const P = kind === 'coast' ? COAST_PATH : kind === 'wild' ? WILD_PATH : null;
      if (P) { P.moveTo(sp[0][0], sp[0][1]); for (let i = 1; i < sp.length; i++) P.lineTo(sp[i][0], sp[i][1]); }
    }
  }
  // rivers: smoothed, bucketed by width so each bucket is one stroke
  const NB = 10; RIVER_BUCKETS = Array.from({ length: NB }, (_, i) => ({ w: 0, p: new Path2D(), n: 0, wsum: 0 }));
  let wmax = 0.1; for (const rv of MAPDATA.rivers) for (let i = 2; i < rv.length; i += 3) wmax = Math.max(wmax, rv[i]);
  RIVER_FADE = [];
  const wet = (x, y) => { let n = 0; for (let dy = -7; dy <= 7; dy += 2) for (let dx = -7; dx <= 7; dx += 2) { const xx = Math.round(x + dx), yy = Math.round(y + dy); if (xx >= 0 && yy >= 0 && xx < MW && yy < MH && IDS[yy * MW + xx] === 0) n++; } return n; };
  for (const rv of MAPDATA.rivers) {
    const pts = []; for (let i = 0; i < rv.length; i += 3) pts.push([rv[i] * S, rv[i + 1] * S, rv[i + 2] * S]);
    let sp = chaikin(pts, 3);
    // the end that meets the sea or a lake fades out into the water
    const wa = wet(pts[0][0] / S, pts[0][1] / S), wb = wet(pts[pts.length - 1][0] / S, pts[pts.length - 1][1] / S);
    if (wa > wb && wa > 0) sp = sp.slice().reverse();
    const mouth = Math.max(wa, wb) > 0;
    if (mouth) { // carry the river on to the nearest shore and a little way out into the water
      const L = sp[sp.length - 1], lx = L[0] / S, ly = L[1] / S;
      let bx = 0, by = 0, bd = 1e9;
      for (let dy = -30; dy <= 30; dy++) for (let dx = -30; dx <= 30; dx++) {
        const q = dx * dx + dy * dy; if (q >= bd || q > 900) continue;
        const xx = Math.round(lx + dx), yy = Math.round(ly + dy);
        if (xx >= 0 && yy >= 0 && xx < MW && yy < MH && IDS[yy * MW + xx] === 0) { bd = q; bx = dx; by = dy; }
      }
      if (bd < 1e9) {
        const d = Math.sqrt(bd) || 1, ux = bx / d, uy = by / d, out = (d + 1.5) * S;
        for (let u = Math.min(2 * S, out); u <= out + 1e-6; u += Math.max(0.5, Math.min(2 * S, out - u) || 2 * S)) sp.push([L[0] + ux * u, L[1] + uy * u, L[2]]);
      }
    }
    const along = new Float32Array(sp.length); // distance back from the mouth
    for (let i = sp.length - 2; i >= 0; i--) along[i] = along[i + 1] + Math.hypot(sp[i + 1][0] - sp[i][0], sp[i + 1][1] - sp[i][1]);
    const F = 34 * S + sp[sp.length - 1][2] * 7;
    for (let i = 0; i < sp.length - 1; i++) {
      const w = (sp[i][2] + sp[i + 1][2]) / 2, bi = Math.min(NB - 1, Math.floor(w / (wmax * S) * NB));
      const B = RIVER_BUCKETS[bi]; B.p.moveTo(sp[i][0], sp[i][1]); B.p.lineTo(sp[i + 1][0], sp[i + 1][1]); B.wsum += w; B.n++;
    }
  }
  for (const B of RIVER_BUCKETS) B.w = B.n ? B.wsum / B.n : 0;
}
function ownerOfId(id) { return id >= 2 ? (G ? G.owner[id - 2] : PROV[id - 2].country) : null; }
function buildBorderPaths() {
  PROVB_PATH = new Path2D(); CTRYB_PATH = new Path2D(); STATEB_PATH = new Path2D();
  for (const r of SBORD) {
    if (r.kind !== 'prov') continue;
    const same = ownerOfId(r.a) === ownerOfId(r.b);
    const P = !same ? CTRYB_PATH : r.a >= 2 && r.b >= 2 && PSTATE[r.a - 2] !== PSTATE[r.b - 2] ? STATEB_PATH : PROVB_PATH, sp = r.sp;
    P.moveTo(sp[0][0], sp[0][1]); for (let i = 1; i < sp.length; i++) P.lineTo(sp[i][0], sp[i][1]);
  }
  bordersDirty = false; BASE_VER++;
}
function drawVectors(ctx, z, now, animate) {
  if (!SBORD) initVectors();
  if (bordersDirty || !PROVB_PATH) buildBorderPaths();
  ctx.lineCap = 'round'; ctx.lineJoin = 'round';
  // rivers
  if (RIVER_BUCKETS) {
    for (const B of RIVER_BUCKETS) { if (!B.n) continue; ctx.strokeStyle = '#6e8fae'; ctx.lineWidth = Math.max(B.w * 0.85, 0.7 / z); ctx.stroke(B.p); }
    ctx.strokeStyle = '#6e8fae';
    for (const f of RIVER_FADE) { ctx.globalAlpha = f[5] * f[5]; ctx.lineWidth = Math.max(f[4] * 0.85, 0.7 / z); ctx.beginPath(); ctx.moveTo(f[0], f[1]); ctx.lineTo(f[2], f[3]); ctx.stroke(); }
    ctx.globalAlpha = 1;
    if (z > 0.35) {
      ctx.setLineDash([5, 9]); ctx.lineDashOffset = typeof animate === 'number' ? animate : animate ? -(now / 1000 * 7) % 14 : 0;
      for (const B of RIVER_BUCKETS) { if (!B.n || B.w * z < 1.4) continue; ctx.strokeStyle = 'rgba(236,242,246,0.35)'; ctx.lineWidth = Math.max(B.w * 0.32, 0.5 / z); ctx.stroke(B.p); }
      ctx.setLineDash([]);
    }
  }
  // coastline, province and country borders
  ctx.strokeStyle = 'rgba(34,30,28,0.88)'; ctx.lineWidth = Math.max(1.3, 0.95 / z); ctx.stroke(COAST_PATH);
  ctx.strokeStyle = 'rgba(45,32,20,0.24)'; ctx.lineWidth = Math.max(0.6, 0.55 / z); ctx.stroke(PROVB_PATH);
  ctx.strokeStyle = 'rgba(45,32,20,0.45)'; ctx.lineWidth = Math.max(1.0, 0.8 / z); ctx.stroke(STATEB_PATH);
  ctx.strokeStyle = 'rgba(240,230,205,0.35)'; ctx.lineWidth = Math.max(3.6, 2.6 / z); ctx.stroke(CTRYB_PATH); // pale halo
  ctx.strokeStyle = 'rgba(18,10,6,0.95)'; ctx.lineWidth = Math.max(2.1, 1.45 / z); ctx.stroke(CTRYB_PATH); ctx.stroke(WILD_PATH);
}
function countryOutline(k) {
  if (!SBORD) initVectors();
  const p = new Path2D();
  for (const rec of SBORD) {
    const ka = rec.a >= 2 ? PROV[rec.a - 2].country : null, kb = rec.b >= 2 ? PROV[rec.b - 2].country : null;
    if ((ka === k) === (kb === k)) continue;
    const sp = rec.sp; p.moveTo(sp[0][0], sp[0][1]); for (let i = 1; i < sp.length; i++) p.lineTo(sp[i][0], sp[i][1]);
  }
  return { k, p };
}

// Base layer cache (see drawFrame) and its invalidation counter
let BASECV = null, BASECTX = null, BASE_KEY = '', BASE_VER = 0;
// Country names, letter-spaced along each nation's label box. Glyph widths are measured once per label.
function drawCountryLabels(ctx, z) {
  const alpha = clamp((0.95 - z) / 0.35, 0, 1);
  ctx.textAlign = 'center'; ctx.textBaseline = 'middle';
  ctx.strokeStyle = `rgba(240,232,212,${0.35 * alpha})`; ctx.fillStyle = `rgba(30,22,16,${0.82 * alpha})`;
  for (const L of LABELS) {
    ctx.save(); ctx.translate(L.x, L.y); ctx.rotate(L.ang);
    ctx.font = `600 ${L.size}px Cinzel, 'Old Standard TT', Georgia, serif`;
    if (!L.glyphs) { const chars = L.name.split(''); L.glyphs = { chars, widths: chars.map(c => ctx.measureText(c).width) }; }
    const { chars, widths } = L.glyphs, sp = L.size * 0.26;
    const tot = widths.reduce((a, b) => a + b, 0) + sp * (chars.length - 1);
    let x = -tot / 2;
    ctx.lineWidth = L.size * 0.09;
    for (let i = 0; i < chars.length; i++) { ctx.strokeText(chars[i], x + widths[i] / 2, 0); ctx.fillText(chars[i], x + widths[i] / 2, 0); x += widths[i] + sp; }
    ctx.restore();
  }
}
// The full-size map is 3782 x 3162. Scaling it down that far every frame is slow, so smaller
// copies are kept for zoomed-out views and refreshed when the map changes.
let MIPS = [], MIP_STALE = true, MIP_T = 0;
function drawMapImage(ctx, scale) {
  if (scale >= 0.75) { ctx.imageSmoothingEnabled = true; ctx.imageSmoothingQuality = 'high'; ctx.drawImage(MAPCV, 0, 0); return; }
  const now = performance.now();
  if (MIP_STALE && (now - MIP_T > 400 || !MIPS.length)) {
    MIP_STALE = false; MIP_T = now;
    let src = MAPCV; MIPS = [];
    for (let f = 2; f <= 8; f *= 2) {
      const c = document.createElement('canvas'); c.width = Math.ceil(MW * S / f); c.height = Math.ceil(MH * S / f);
      const cx = c.getContext('2d'); cx.imageSmoothingEnabled = true; cx.imageSmoothingQuality = 'high';
      cx.drawImage(src, 0, 0, c.width, c.height); MIPS.push({ f, c }); src = c;
    }
  }
  // pick the smallest copy that is still at least as detailed as the screen
  let pick = null; for (const m of MIPS) if (1 / m.f >= scale) pick = m;
  ctx.imageSmoothingEnabled = true; ctx.imageSmoothingQuality = 'high';
  if (pick) ctx.drawImage(pick.c, 0, 0, MW * S, MH * S); else ctx.drawImage(MAPCV, 0, 0);
}
function drawFrame(ctx, W, H, now) {
  ctx.setTransform(DPR, 0, 0, DPR, 0, 0);
  ctx.fillStyle = '#c9d2d7'; ctx.fillRect(0, 0, W, H);
  const z = VIEW.z;
  ctx.setTransform(z * DPR, 0, 0, z * DPR, -VIEW.x * z * DPR, -VIEW.y * z * DPR);
  if (!G) {
    drawMapImage(ctx, z * DPR);
    drawVectors(ctx, z, now, false);
    if (VIEW.hi) {
      if (!HI_PATH || HI_PATH.k !== VIEW.hi) HI_PATH = countryOutline(VIEW.hi);
      ctx.lineJoin = 'round'; ctx.lineCap = 'round';
      ctx.strokeStyle = 'rgba(255,214,90,0.35)'; ctx.lineWidth = 9 / z; ctx.stroke(HI_PATH.p);
      ctx.strokeStyle = '#ffd65a'; ctx.lineWidth = 2.4 / z; ctx.stroke(HI_PATH.p);
    }
    return;
  }
  flushOverlay(now);
  if (labelsDirty && now - lastLabels > 600) { computeLabels(); labelsDirty = false; lastLabels = now; }
  if (bordersDirty) buildBorderPaths();
  // The map, occupation tint, rivers, borders, front lines and country names only change now and
  // then, so they are drawn into a screen-sized cache and copied each frame. The cache is redrawn
  // when the camera moves, when any of those layers change, or when the river current ticks on.
  const animate = !paused && !modalOpen;
  const dashStep = 1 / Math.max(z, 0.35);   // move the river current one screen pixel at a time
  const phase = animate && z > 0.35 ? Math.round((now / 1000 * 7) % 14 / dashStep) : 0;
  const key = VIEW.x + ',' + VIEW.y + ',' + z + ',' + W + ',' + H + ',' + DPR + ',' + BASE_VER + ',' + phase;
  if (!BASECV || BASECV.width !== CV.width || BASECV.height !== CV.height) { BASECV = document.createElement('canvas'); BASECV.width = CV.width; BASECV.height = CV.height; BASECTX = BASECV.getContext('2d'); BASE_KEY = ''; }
  if (BASE_KEY !== key) {
    BASE_KEY = key;
    const b = BASECTX;
    b.setTransform(DPR, 0, 0, DPR, 0, 0);
    b.fillStyle = '#c9d2d7'; b.fillRect(0, 0, W, H);
    b.setTransform(z * DPR, 0, 0, z * DPR, -VIEW.x * z * DPR, -VIEW.y * z * DPR);
    drawMapImage(b, z * DPR);
    b.imageSmoothingEnabled = true;
    b.drawImage(OVLH, 0, 0, GW * CELL * S, GH * CELL * S);
    drawVectors(b, z, now, -(phase * dashStep));
    if (FRONT_PATH) {
      b.lineCap = 'round'; b.lineJoin = 'round';
      b.strokeStyle = 'rgba(25,12,6,0.8)'; b.lineWidth = Math.max(2.6 / z, 1.5); b.stroke(FRONT_PATH);
      b.setLineDash([7 / z, 5 / z]); b.strokeStyle = '#ff5a36'; b.lineWidth = Math.max(1.5 / z, 0.9); b.stroke(FRONT_PATH); b.setLineDash([]);
    }
    if (z < 0.95) drawCountryLabels(b, z);
  }
  ctx.setTransform(DPR, 0, 0, DPR, 0, 0);
  ctx.drawImage(BASECV, 0, 0, W, H);
  ctx.setTransform(z * DPR, 0, 0, z * DPR, -VIEW.x * z * DPR, -VIEW.y * z * DPR);

  if (VIEW.sel != null && VIEW.sel >= 0) {
    ctx.beginPath(); drawPolys(ctx, POUTS ? POUTS[VIEW.sel] : POUT[VIEW.sel]);
    ctx.strokeStyle = 'rgba(255,255,255,0.95)'; ctx.lineWidth = 3 / z; ctx.stroke();
    ctx.strokeStyle = 'rgba(0,0,0,0.6)'; ctx.lineWidth = 1 / z; ctx.stroke();
  }
  if (VIEW.mode === 'population' && VIEW.sel != null && VIEW.sel >= 0 && G.migr) drawMigration(ctx, z, VIEW.sel);
  if (VIEW.hover >= 0 && VIEW.hover !== VIEW.sel && z > 0.5) {
    ctx.beginPath(); drawPolys(ctx, POUTS ? POUTS[VIEW.hover] : POUT[VIEW.hover]);
    ctx.strokeStyle = 'rgba(255,255,255,0.35)'; ctx.lineWidth = 1.5 / z; ctx.stroke();
  }
  // paths of own selected / moving dots
  ctx.lineCap = 'round'; ctx.lineJoin = 'round';
  for (const d of G.dots) {
    if (d.o !== G.player || !d.path.length) continue;
    const sel = VIEW.selDots.has(d.id);
    ctx.strokeStyle = sel ? 'rgba(150,255,150,0.85)' : 'rgba(120,230,120,0.35)'; ctx.lineWidth = (sel ? 1.6 : 1) / z;
    const it0 = (typeof INTERP === 'number' && !paused && !modalOpen) ? INTERP : 1;
    const sx0 = d.px == null ? d.x : d.px + (d.x - d.px) * it0, sy0 = d.py == null ? d.y : d.py + (d.y - d.py) * it0;
    ctx.beginPath(); ctx.moveTo(sx0 * S, sy0 * S); for (const [x, y] of d.path) ctx.lineTo(x * S, y * S); ctx.stroke();
    if (sel) { const [x, y] = d.path[d.path.length - 1]; ctx.fillStyle = 'rgba(150,255,150,0.85)'; ctx.beginPath(); ctx.arc(x * S, y * S, 2.5 / z, 0, 7); ctx.fill(); }
  }
  // cities
  const cs = Math.max(DOT.R * S * 1.1, 4 / z);
  CITIES.forEach((ct, i) => {
    const x = ct.x * S, y = ct.y * S, k = CITYCTRL[i];
    const fill = k >= 0 ? rgb(ccol(ALL[k])) : '#888';
    const capNow = ct.p === G.c[G.owner[ct.p]].capital;
    if (capNow) {
      const rr = cs * 2.0;
      ctx.beginPath(); for (let j = 0; j < 10; j++) { const a = -Math.PI / 2 + j * Math.PI / 5, q = j % 2 ? rr * 0.45 : rr; ctx.lineTo(x + Math.cos(a) * q, y + Math.sin(a) * q); } ctx.closePath();
      ctx.fillStyle = fill; ctx.fill(); ctx.strokeStyle = 'rgba(0,0,0,0.8)'; ctx.lineWidth = 3 / z; ctx.stroke(); ctx.strokeStyle = '#ffd84a'; ctx.lineWidth = 1.6 / z; ctx.stroke();
    } else {
      ctx.fillStyle = fill; ctx.fillRect(x - cs, y - cs, cs * 2, cs * 2);
      ctx.strokeStyle = 'rgba(0,0,0,0.75)'; ctx.lineWidth = 2.6 / z; ctx.strokeRect(x - cs, y - cs, cs * 2, cs * 2);
      ctx.strokeStyle = '#f4efe2'; ctx.lineWidth = 1.2 / z; ctx.strokeRect(x - cs, y - cs, cs * 2, cs * 2);
    }
    if (k >= 0 && k !== OWNI[ct.p]) { ctx.strokeStyle = '#ff3b30'; ctx.lineWidth = 1.4 / z; ctx.beginPath(); ctx.moveTo(x - cs, y - cs); ctx.lineTo(x + cs, y + cs); ctx.stroke(); }
  });
  // dots
  DOT_HITS = [];
  const rd = Math.max(DOT.R * S * 0.8, 3.2 / z) * 1.3;
  const it = (typeof INTERP === 'number' && !paused && !modalOpen) ? INTERP : 1;
  for (const d of G.dots) {
    const ix = d.px == null ? d.x : d.px + (d.x - d.px) * it, iy = d.py == null ? d.y : d.py + (d.y - d.py) * it;
    const x = ix * S, y = iy * S;
    const col = ccol(d.o);
    ctx.fillStyle = rgb([col[0] * 0.42, col[1] * 0.42, col[2] * 0.42]); ctx.beginPath(); ctx.arc(x, y, rd, 0, 7); ctx.fill();
    ctx.fillStyle = rgb(col); ctx.beginPath(); ctx.moveTo(x, y); ctx.arc(x, y, rd, -Math.PI / 2, -Math.PI / 2 + Math.PI * 2 * clamp(d.hp / 100, 0, 1)); ctx.closePath(); ctx.fill();
    ctx.strokeStyle = '#0d0805'; ctx.lineWidth = Math.max(1.4 / z, 0.45); ctx.beginPath(); ctx.arc(x, y, rd, 0, 7); ctx.stroke();
    if (VIEW.selDots.has(d.id)) { ctx.strokeStyle = '#fff'; ctx.lineWidth = 1.6 / z; ctx.beginPath(); ctx.arc(x, y, rd + 1.6 / z, 0, 7); ctx.stroke(); }
    else if (d.eng) { ctx.strokeStyle = 'rgba(255,70,40,0.95)'; ctx.lineWidth = 1.2 / z; ctx.beginPath(); ctx.arc(x, y, rd + 1.3 / z, 0, 7); ctx.stroke(); }
  }
  // drag line preview (world coords stored in map px)
  if (DRAG_LINE) {
    ctx.strokeStyle = 'rgba(150,255,150,0.9)'; ctx.lineWidth = 2 / z; ctx.setLineDash([6 / z, 4 / z]);
    ctx.beginPath(); ctx.moveTo(DRAG_LINE[0] * S, DRAG_LINE[1] * S); ctx.lineTo(DRAG_LINE[2] * S, DRAG_LINE[3] * S); ctx.stroke(); ctx.setLineDash([]);
  }
  ctx.setTransform(DPR, 0, 0, DPR, 0, 0);
  // labels: cities & provinces
  ctx.textAlign = 'center'; ctx.textBaseline = 'middle';
  if (z >= 1.5) {
    ctx.font = 'italic 11px "Old Standard TT", Georgia, serif';
    for (let p = 0; p < NP; p++) {
      if (CITIES.some(c => c.p === p)) continue;
      const [sx, sy] = worldToScreen(...pc(p)); if (sx < -60 || sy < -30 || sx > W + 60 || sy > H + 30) continue;
      ctx.lineWidth = 3; ctx.strokeStyle = 'rgba(240,232,212,0.6)'; ctx.fillStyle = 'rgba(45,32,20,0.8)';
      ctx.strokeText(PROV[p].name, sx, sy + 16); ctx.fillText(PROV[p].name, sx, sy + 16);
    }
  }
  if (z >= 0.5) {
    ctx.font = `bold ${z > 1.5 ? 13 : 11}px "Old Standard TT", Georgia, serif`;
    CITIES.forEach(ct => {
      const [sx, sy] = worldToScreen(ct.x * S, ct.y * S); if (sx < -60 || sy < -30 || sx > W + 60 || sy > H + 30) return;
      ctx.lineWidth = 3.2; ctx.strokeStyle = 'rgba(242,234,214,0.85)'; ctx.fillStyle = ct.cap ? '#5e1018' : '#24180e';
      const yy = sy - cs * z - 9;
      ctx.strokeText(ct.name, sx, yy); ctx.fillText(ct.name, sx, yy);
    });
  }
}
// arrows for last month's migration to and from a province
function drawMigration(ctx, z, p) {
  const out = G.migr.filter(m => m[0] === p), inn = G.migr.filter(m => m[1] === p);
  const arrow = (a, b, n, col) => {
    const [x0, y0] = pc(a), [x1, y1] = pc(b), dx = x1 - x0, dy = y1 - y0, L = Math.hypot(dx, dy) || 1;
    const bend = Math.min(60, L * 0.18), mx = (x0 + x1) / 2 - dy / L * bend, my = (y0 + y1) / 2 + dx / L * bend;
    const w = Math.max(1.6, Math.min(7, 1 + Math.log10(Math.max(10, n)) * 1.4)) / Math.sqrt(z) * 1.2;
    const ex = x1 - (x1 - mx) / Math.hypot(x1 - mx, y1 - my) * 6 / z, ey = y1 - (y1 - my) / Math.hypot(x1 - mx, y1 - my) * 6 / z;
    ctx.lineCap = 'round';
    ctx.strokeStyle = 'rgba(255,248,230,0.7)'; ctx.lineWidth = w + 2.4 / z; ctx.beginPath(); ctx.moveTo(x0, y0); ctx.quadraticCurveTo(mx, my, ex, ey); ctx.stroke();
    ctx.strokeStyle = col; ctx.lineWidth = w; ctx.beginPath(); ctx.moveTo(x0, y0); ctx.quadraticCurveTo(mx, my, ex, ey); ctx.stroke();
    const ang = Math.atan2(y1 - my, x1 - mx), hs = Math.max(9 / z, w * 2.6);
    ctx.fillStyle = col; ctx.strokeStyle = 'rgba(255,248,230,0.8)'; ctx.lineWidth = 1.2 / z;
    ctx.beginPath(); ctx.moveTo(x1, y1); ctx.lineTo(x1 - Math.cos(ang - 0.45) * hs, y1 - Math.sin(ang - 0.45) * hs); ctx.lineTo(x1 - Math.cos(ang + 0.45) * hs, y1 - Math.sin(ang + 0.45) * hs); ctx.closePath(); ctx.stroke(); ctx.fill();
    ctx.font = `bold ${12 / z}px 'Old Standard TT', Georgia, serif`; ctx.textAlign = 'center'; ctx.textBaseline = 'middle';
    ctx.lineWidth = 3 / z; ctx.strokeStyle = 'rgba(245,236,214,0.9)'; ctx.fillStyle = col;
    ctx.strokeText(fmtPop(n), mx, my); ctx.fillText(fmtPop(n), mx, my);
  };
  for (const m of out) arrow(m[0], m[1], m[2], '#8e1a12');
  for (const m of inn) arrow(m[0], m[1], m[2], '#2f6b24');
}
function drawStar(ctx, x, y, r, col) {
  ctx.beginPath();
  for (let i = 0; i < 10; i++) { const a = -Math.PI / 2 + i * Math.PI / 5, rr = i % 2 ? r * 0.45 : r; ctx.lineTo(x + Math.cos(a) * rr, y + Math.sin(a) * rr); }
  ctx.closePath(); ctx.fillStyle = col; ctx.fill(); ctx.strokeStyle = 'rgba(0,0,0,0.7)'; ctx.lineWidth = 1; ctx.stroke();
}

