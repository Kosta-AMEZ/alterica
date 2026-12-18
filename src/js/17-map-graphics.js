// ======================= MAP GRAPHICS =======================
let SH8, INK8, IDS, FLAGS, TER_RGB, MAPCV, MAPCTX, MAPIMG, OWNIDX, TERR = null, TERR_W = 0, TERR_H = 0;
function terrainAt(x, y) { if (!TERR) return 'plains'; const h = Math.min(TERR_H - 1, (y | 0) >> 1) * TERR_W + Math.min(TERR_W - 1, (x | 0) >> 1); return Object.keys(TERRAIN)[TERR[h]] || 'plains'; }
const VIEW = { x: 0, y: 0, z: 0.5, mode: 'political', hi: null, sel: null, sel2: null, selDots: new Set(), hover: -1, viewer: null };
let LABELS = [], labelsDirty = true, lastLabels = 0;

// how each kind of ground tints a nation's colour, so the terrain under an army is easy to read: [r, g, b, strength]
const TERRAIN_TINT = { plains: null, farmland: [240, 226, 150, 0.12], forest: [30, 70, 34, 0.26], hills: [200, 176, 128, 0.22], mountains: [150, 140, 128, 0.3], marsh: [60, 120, 126, 0.26] };
const TINT_ARR = Object.keys(TERRAIN).map(t => TERRAIN_TINT[t]);
function hash2(x, y, s) { let h = Math.imul(x, 374761393) + Math.imul(y, 668265263) + Math.imul(s || 0, 2246822519); h = Math.imul(h ^ (h >>> 13), 1274126177); h ^= h >>> 16; return (h >>> 0) / 4294967296; }
function vnoise(x, y, s) {
  const xi = Math.floor(x), yi = Math.floor(y), xf = x - xi, yf = y - yi;
  const u = xf * xf * (3 - 2 * xf), v = yf * yf * (3 - 2 * yf);
  const a = hash2(xi, yi, s), b = hash2(xi + 1, yi, s), c = hash2(xi, yi + 1, s), d = hash2(xi + 1, yi + 1, s);
  return a + (b - a) * u + (c - a) * v + (a - b - c + d) * u * v;
}
function fbm(x, y, s, oct) { let t = 0, a = 0.5, f = 1, n = 0; for (let i = 0; i < oct; i++) { t += vnoise(x * f, y * f, s + i * 17) * a; n += a; a *= 0.5; f *= 2; } return t / n; }
function boxBlur(src, w, h, r) {
  const tmp = new Float32Array(w * h), out = new Float32Array(w * h), k = 1 / (2 * r + 1);
  for (let y = 0; y < h; y++) {
    let acc = 0; const o = y * w;
    for (let x = -r; x <= r; x++) acc += src[o + clamp(x, 0, w - 1)];
    for (let x = 0; x < w; x++) { tmp[o + x] = acc * k; acc += src[o + Math.min(w - 1, x + r + 1)] - src[o + Math.max(0, x - r)]; }
  }
  for (let x = 0; x < w; x++) {
    let acc = 0;
    for (let y = -r; y <= r; y++) acc += tmp[clamp(y, 0, h - 1) * w + x];
    for (let y = 0; y < h; y++) { out[y * w + x] = acc * k; acc += tmp[Math.min(h - 1, y + r + 1) * w + x] - tmp[Math.max(0, y - r) * w + x]; }
  }
  return out;
}

function initMapGraphics(progress) {
  return new Promise((resolve, reject) => {
    const img = new Image();
    img.onload = () => {
      const cv = document.createElement('canvas'); cv.width = MW; cv.height = MH;
      const cx = cv.getContext('2d', { willReadFrequently: true }); cx.drawImage(img, 0, 0);
      const px = cx.getImageData(0, 0, MW, MH).data;
      IDS = new Uint16Array(NPIX); FLAGS = new Uint8Array(NPIX);
      for (let i = 0, j = 0; i < NPIX; i++, j += 4) { IDS[i] = px[j] | (px[j + 1] << 8); FLAGS[i] = px[j + 2]; }
      setTimeout(() => { buildTerrain(); resolve(); }, 10);
    };
    img.onerror = reject;
    img.src = IDPNG;
  });
}

function buildTerrain() {
  // heights, shading and noise are computed at half resolution and sampled; colours at full resolution
  const TT = Object.keys(TERRAIN);
  const HW = MW >> 1, HH = MH >> 1, HN = HW * HH;
  const tIdxOf = (x, y, id) => {
    let t;
    if (id >= 2) { t = PROV[id - 2].terrain; if (t === 'mountains') t = 'hills'; }
    else { const v = fbm(x / 220, y / 220, 99, 3); t = v > 0.66 ? 'mountains' : v > 0.57 ? 'hills' : v > 0.47 ? 'forest' : v < 0.3 ? 'marsh' : 'plains'; }
    return TT.indexOf(t);
  };
  const baseH = new Float32Array(HN), amp = new Float32Array(HN), wildT = new Uint8Array(HN);
  TERR = new Uint8Array(HN); TERR_W = HW; TERR_H = HH;
  const PVF = new Float32Array(HN), PVH = new Float32Array(HN), PVM = new Float32Array(HN), WD = null;
  // water distance first (for marsh patches near water)
  const dist = new Uint8Array(HN).fill(255), q = new Int32Array(HN); let qh = 0, qt = 0;
  for (let h = 0; h < HN; h++) { const i = (((h / HW) | 0) * 2) * MW + (h % HW) * 2; if (IDS[i] !== 0) { dist[h] = 0; q[qt++] = h; } }
  while (qh < qt) {
    const h = q[qh++], d = dist[h]; if (d >= 80) continue;
    const x = h % HW;
    if (x > 0 && dist[h - 1] === 255) { dist[h - 1] = d + 1; q[qt++] = h - 1; }
    if (x < HW - 1 && dist[h + 1] === 255) { dist[h + 1] = d + 1; q[qt++] = h + 1; }
    if (h >= HW && dist[h - HW] === 255) { dist[h - HW] = d + 1; q[qt++] = h - HW; }
    if (h + HW < HN && dist[h + HW] === 255) { dist[h + HW] = d + 1; q[qt++] = h + HW; }
  }
  // inland distance from water/rivers (for marsh)
  const wd = new Uint8Array(HN).fill(255); qh = 0; qt = 0;
  for (let h = 0; h < HN; h++) { const i = (((h / HW) | 0) * 2) * MW + (h % HW) * 2; if (IDS[i] === 0 || (FLAGS[i] & 1)) { wd[h] = 0; q[qt++] = h; } }
  while (qh < qt) {
    const h = q[qh++], d = wd[h]; if (d >= 30) continue;
    const x = h % HW;
    if (x > 0 && wd[h - 1] === 255) { wd[h - 1] = d + 1; q[qt++] = h - 1; }
    if (x < HW - 1 && wd[h + 1] === 255) { wd[h + 1] = d + 1; q[qt++] = h + 1; }
    if (h >= HW && wd[h - HW] === 255) { wd[h - HW] = d + 1; q[qt++] = h - HW; }
    if (h + HW < HN && wd[h + HW] === 255) { wd[h + HW] = d + 1; q[qt++] = h + HW; }
  }
  const I = n => TT.indexOf(n);
  for (let y = 0; y < HH; y++) for (let x = 0; x < HW; x++) {
    const h = y * HW + x, i = (y * 2) * MW + x * 2, id = IDS[i];
    if (id === 0) { baseH[h] = -0.15; continue; }
    let ti = tIdxOf(x * 2, y * 2, id);
    if (id >= 2) {
      // patches of other terrain inside a province
      const vf = fbm(x / 24, y / 24, 41, 3), vh = fbm(x / 30, y / 30, 43, 3), vm = fbm(x / 18, y / 18, 47, 3);
      PVF[h] = vf; PVH[h] = vh; PVM[h] = vm;
      const t0 = TT[ti];
      if (t0 === 'plains' || t0 === 'farmland') { if (vh > 0.66) ti = I('hills'); else if (vf > 0.64) ti = I('forest'); else if (vm > 0.66 && wd[h] < 12) ti = I('marsh'); }
      else if (t0 === 'forest') { if (vf < 0.34) ti = I(vm > 0.5 ? 'farmland' : 'plains'); else if (vh > 0.7) ti = I('hills'); }
      else if (t0 === 'hills') { if (vh < 0.33) ti = I('plains'); else if (vf > 0.66) ti = I('forest'); }
      else if (t0 === 'marsh') { if (vm < 0.32) ti = I('plains'); else if (vf > 0.7) ti = I('forest'); }
    }
    TERR[h] = ti;
    const t = TT[ti];
    if (id < 2) wildT[h] = ti;
    baseH[h] = TERRAIN[t].h; amp[h] = TERRAIN[t].amp;
    if (id < 2 && t === 'mountains') { baseH[h] = 0.85; amp[h] = 0.4; }
    if (id >= 2) { const ma = (FLAGS[i] >> 4) / 15; if (ma > 0) { baseH[h] += ma * 0.75; amp[h] += ma * 0.3; } }
  }
  const bh = boxBlur(boxBlur(baseH, HW, HH, 9), HW, HH, 9);
  const ba = boxBlur(amp, HW, HH, 7);
  const hgt = new Float32Array(HN), cnz = new Float32Array(HN), wnz = new Float32Array(HN), snz = new Float32Array(HN);
  for (let y = 0; y < HH; y++) for (let x = 0; x < HW; x++) {
    const h = y * HW + x;
    const n = fbm(x / 16, y / 16, 7, 4) - 0.5;
    const ridge = 1 - Math.abs(fbm(x / 30, y / 30, 3, 3) * 2 - 1);
    hgt[h] = bh[h] + ba[h] * (n * 2 + ridge * 0.8);
    if (baseH[h] < 0) wnz[h] = fbm(x / 40, y / 40, 5, 3) - 0.5;
    else { cnz[h] = fbm(x / 9, y / 9, 11, 3) - 0.5; snz[h] = fbm(x / 5, y / 5, 31, 2) - 0.5; }
  }
  const shade = new Float32Array(HN);
  for (let y = 0; y < HH; y++) for (let x = 0; x < HW; x++) {
    const h = y * HW + x, hh = hgt[h];
    const gx = (x > 0 ? hgt[h - 1] : hh) - (x < HW - 1 ? hgt[h + 1] : hh);
    const gy = (y > 0 ? hgt[h - HW] : hh) - (y < HH - 1 ? hgt[h + HW] : hh);
    shade[h] = clamp(1 + (gx * 0.8 + gy) * 9, 0.55, 1.45);
  }
  TER_RGB = new Uint8ClampedArray(NPIX * 3);
  SH8 = new Uint8Array(NPIX); INK8 = new Uint8Array(NPIX);
  const TC = TT.map(t => TERRAIN[t].col);
  // ---- engraved atlas symbols: returns ink strength 0..1 for a pixel of a given terrain ----
  const cellJ = (cx, cy, s) => [hash2(cx, cy, s) - 0.5, hash2(cx, cy, s + 1) - 0.5];
  const inkFor = (t, x, y) => {
    if (t === 'forest') { // little trees: round crown on a short trunk
      const C = 8, cx = Math.floor(x / C + (Math.floor(y / C) % 2) * 0.5), cy = Math.floor(y / C);
      if (hash2(cx, cy, 71) > 0.78) return 0;
      const [jx, jy] = cellJ(cx, cy, 73), ox = (cx + 0.5 - (cy % 2) * 0.5) * C + jx * 3, oy = (cy + 0.5) * C + jy * 3;
      const dx = x - ox, dy = y - oy, d = Math.hypot(dx, dy + 1.2);
      if (d < 2.3) return d > 1.5 ? 0.85 : 0.45;
      if (Math.abs(dx) < 0.6 && dy > 0.6 && dy < 3) return 0.8;
      return 0;
    }
    if (t === 'hills') { // humps
      const C = 11, cx = Math.floor(x / C + (Math.floor(y / C) % 2) * 0.5), cy = Math.floor(y / C);
      if (hash2(cx, cy, 81) > 0.7) return 0;
      const [jx, jy] = cellJ(cx, cy, 83), ox = (cx + 0.5 - (cy % 2) * 0.5) * C + jx * 3, oy = (cy + 0.6) * C + jy * 2;
      const dx = x - ox, dy = y - oy, d = Math.hypot(dx * 0.8, dy);
      if (dy <= 0.3 && Math.abs(d - 3.4) < 0.65) return 0.8;
      if (dy <= 0 && dx > 0.5 && d < 3.2 && ((x + y) & 1)) return 0.3; // shaded flank
      return 0;
    }
    if (t === 'marsh') { // reeds and water lines
      const C = 9, cx = Math.floor(x / C + (Math.floor(y / C) % 2) * 0.5), cy = Math.floor(y / C);
      if (hash2(cx, cy, 91) > 0.75) return 0;
      const ox = (cx + 0.5 - (cy % 2) * 0.5) * C, oy = (cy + 0.5) * C, dx = x - ox, dy = y - oy;
      if (Math.abs(dy - 1.5) < 0.5 && Math.abs(dx) < 3.5) return 0.6;
      if (dy < 1 && dy > -3 && (Math.abs(dx) < 0.5 || Math.abs(dx - 1.6 - dy * 0.3) < 0.45 || Math.abs(dx + 1.6 + dy * 0.3) < 0.45)) return 0.65;
      return 0;
    }
    if (t === 'farmland') { const v = (x * 0.7 + y * 0.35) % 6; return v < 0.7 && hash2(x >> 4, y >> 4, 95) < 0.6 ? 0.12 : 0; }
    return 0;
  };
  for (let y = 0; y < MH; y++) for (let x = 0; x < MW; x++) {
    const i = y * MW + x, id = IDS[i], o = i * 3;
    const hx = Math.min(HW - 1, x >> 1), hy = Math.min(HH - 1, y >> 1), h = hy * HW + hx;
    let r, g, b;
    if (id === 0) {
      const lake = FLAGS[i] & 2;
      const t = Math.pow(Math.min(dist[h] / 70, 1), 0.7);
      let nz = wnz[h] * 14;
      // pale paper sea, lighter along the shore with a fine engraved contour line offshore
      // distance to shore sampled smoothly so the halo and contour lines are not stepped
      const fx = Math.min(HW - 1.001, x / 2), fy = Math.min(HH - 1.001, y / 2), x0 = fx | 0, y0 = fy | 0, ax = fx - x0, ay = fy - y0, h0 = y0 * HW + x0;
      const dd = (dist[h0] * (1 - ax) + dist[h0 + 1] * ax) * (1 - ay) + (dist[h0 + HW] * (1 - ax) + dist[h0 + HW + 1] * ax) * ay;
      if (lake) { r = 192; g = 208; b = 216; }
      else { r = 204 - 10 * t; g = 213 - 9 * t; b = 218 - 6 * t; }
      if (dd <= 6) { const k = 1 - dd / 6.5; r += 18 * k; g += 15 * k; b += 12 * k; }
      if (!lake) for (const [L, K] of [[8, 1], [16, 0.5]]) { const e = Math.max(0, 1 - Math.abs(dd - L) / 0.75); if (e > 0) { r -= 24 * K * e; g -= 19 * K * e; b -= 15 * K * e; } }
      nz *= 0.35;
      r += nz; g += nz; b += nz;
    } else {
      let ti = id >= 2 ? TERR[h] : wildT[h];
      if (id >= 2) {
        // classify patches at full resolution from interpolated noise, so their edges are smooth
        const fx = Math.min(HW - 1.001, x / 2), fy = Math.min(HH - 1.001, y / 2), x0 = fx | 0, y0 = fy | 0, ax = fx - x0, ay = fy - y0, h0 = y0 * HW + x0;
        const bl = A => (A[h0] * (1 - ax) + A[h0 + 1] * ax) * (1 - ay) + (A[h0 + HW] * (1 - ax) + A[h0 + HW + 1] * ax) * ay;
        const vf = bl(PVF), vh = bl(PVH), vm = bl(PVM);
        let t0 = PROV[id - 2].terrain; if (t0 === 'mountains') t0 = 'hills';
        let tn = t0;
        if (t0 === 'plains' || t0 === 'farmland') { if (vh > 0.66) tn = 'hills'; else if (vf > 0.64) tn = 'forest'; else if (vm > 0.66 && wd[h] < 12) tn = 'marsh'; }
        else if (t0 === 'forest') { if (vf < 0.34) tn = vm > 0.5 ? 'farmland' : 'plains'; else if (vh > 0.7) tn = 'hills'; }
        else if (t0 === 'hills') { if (vh < 0.33) tn = 'plains'; else if (vf > 0.66) tn = 'forest'; }
        else if (t0 === 'marsh') { if (vm < 0.32) tn = 'plains'; else if (vf > 0.7) tn = 'forest'; }
        ti = TT.indexOf(tn);
      }
      const c = TC[ti], t = TT[ti];
      const nz = 1 + cnz[h] * 0.22;
      r = c[0] * nz; g = c[1] * nz; b = c[2] * nz;
      if (t === 'forest' && hash2(x >> 1, y >> 1, 3) < 0.3) { r *= 0.78; g *= 0.82; b *= 0.78; }
      if (t === 'farmland') { const hv = hash2(Math.floor(x / 12 + Math.floor(y / 12) * 0.5), Math.floor(y / 12), 8); r *= 0.92 + hv * 0.16; g *= 0.94 + hv * 0.12; }
      if (t === 'marsh' && hash2(x >> 2, y >> 1, 4) < 0.15) { r = r * 0.8 + 20; g = g * 0.85 + 35; b = b * 0.8 + 45; }
      const fx2 = Math.min(HW - 1.001, x / 2), fy2 = Math.min(HH - 1.001, y / 2), x02 = fx2 | 0, y02 = fy2 | 0, ax2 = fx2 - x02, ay2 = fy2 - y02, h02 = y02 * HW + x02;
      const bil = A => (A[h02] * (1 - ax2) + A[h02 + 1] * ax2) * (1 - ay2) + (A[h02 + HW] * (1 - ax2) + A[h02 + HW + 1] * ax2) * ay2;
      const hh = bil(hgt), sh = bil(shade);
      r *= sh; g *= sh; b *= sh;
      if (id >= 2) {
        const ma = (FLAGS[i] >> 4) / 15;
        if (ma > 0) { const m = Math.min(1, ma * 1.3), rn = 0.9 + bil(cnz) * 0.5; r += (124 * rn - r) * m; g += (112 * rn - g) * m; b += (100 * rn - b) * m; }
        if (FLAGS[i] & 8) {
          r = r * 0.6 + 18; g = g * 0.52 + 10; b = b * 0.48 + 4;
          const sn = clamp((hh - 1.08) * 4 + bil(snz) * 0.9, 0, 1) * 0.7;
          r += (232 - r) * sn; g += (234 - g) * sn; b += (240 - b) * sn;
          const edge = !(FLAGS[i - 1] & 8) || !(FLAGS[i + 1] & 8) || !(FLAGS[i - MW] & 8) || !(FLAGS[i + MW] & 8);
          if (edge) { r *= 0.55; g *= 0.5; b *= 0.48; }
        }
      }
      else if (hh > 1.0) { const s = Math.min(1, (hh - 1.0) * 4); r += (235 - r) * s; g += (235 - g) * s; b += (240 - b) * s; }
      // relief for the coloured map modes: soft hillshade plus paper grain
      const relief = (1 + (sh - 1) * (id === 1 ? 0.4 : 0.6)) * (1 + snz[h] * 0.06 + (hash2(x, y, 5) - 0.5) * 0.03);
      SH8[i] = clamp(relief * 128, 0, 255);
      INK8[i] = ti; // terrain kind, used to tint the coloured map modes
      if (FLAGS[i] & 1) { r *= 0.9; g *= 0.94; b *= 0.96; } // river bed, drawn over by vector rivers
      if (id === 1) { // unclaimed wilds: bare cream paper with relief and a hint of the terrain
        const tn = TERRAIN_TINT[t]; r = 222; g = 212; b = 188;
        if (tn) { r += (tn[0] - r) * tn[3] * 0.6; g += (tn[1] - g) * tn[3] * 0.6; b += (tn[2] - b) * tn[3] * 0.6; }
        r *= relief; g *= relief; b *= relief;
      } else { r = r * 0.85 + 222 * 0.15; g = g * 0.85 + 212 * 0.15; b = b * 0.85 + 188 * 0.15; }
    }
    TER_RGB[o] = r; TER_RGB[o + 1] = g; TER_RGB[o + 2] = b;
  }
  MAPCV = document.createElement('canvas'); MAPCV.width = MW * S; MAPCV.height = MH * S;
  MAPCTX = MAPCV.getContext('2d');
  MAPIMG = MAPCTX.createImageData(MW * S, MH * S);
  OWNIDX = new Int16Array(NP + 2);
}

// ----- per-mode province colours -----
const MODECOL = new Uint8Array((NP + 2) * 3), MODEA = new Float32Array(NP + 2), MODECOL2 = new Uint8Array((NP + 2) * 3), MODESH2 = new Float32Array(NP + 2);
function diploColor(viewer, k) {
  if (!viewer) return ccol(k);
  if (k === viewer) return [70, 170, 70];
  if (atWar(viewer, k)) return [205, 50, 45];
  if (isAlly(viewer, k)) return [70, 120, 225];
  if (sameSide(viewer, k)) return [110, 150, 230];
  if (hasNap(viewer, k)) return [120, 200, 215];
  if (truceUntil(viewer, k)) return [225, 200, 90];
  const r = rel(viewer, k);
  return r > 50 ? [170, 200, 170] : r < -50 ? [200, 150, 140] : [165, 165, 165];
}
function prepModeColors() {
  const mode = VIEW.mode, viewer = G ? (G.player || VIEW.viewer) : null;
  for (let id = 2; id < NP + 2; id++) {
    const p = id - 2, ow = G ? G.owner[p] : PROV[p].country;
    let c, a = 0.62;
    if (mode === 'terrain') { c = [0, 0, 0]; a = 0; }
    else if (mode === 'diplomatic') { c = diploColor(viewer, ow).map((v, i) => v * 0.7 + [226, 216, 194][i] * 0.3); a = 0.7; }
    else if (G && ECON_MODES.includes(mode)) { c = econModeColor(mode, p); a = 0.78; }
    else c = ccol(ow);
    if (VIEW.hi && ow !== VIEW.hi && mode === 'political') { const l = (c[0] + c[1] + c[2]) / 3; c = [l * 0.35 + 55, l * 0.35 + 55, l * 0.35 + 58]; a = 0.75; }
    MODECOL[id * 3] = c[0]; MODECOL[id * 3 + 1] = c[1]; MODECOL[id * 3 + 2] = c[2]; MODEA[id] = a;
    MODESH2[id] = 0;
    if (G && mode === 'culture') { // second culture shown as diagonal stripes
      const by = {}; let tot = 0; for (const x of G.pops[p]) { by[x.c] = (by[x.c] || 0) + x.n; tot += x.n; }
      const ks = Object.keys(by).sort((a, b) => by[b] - by[a]);
      if (ks.length > 1 && tot > 0 && by[ks[1]] / tot >= 0.2) { const c2 = ccol(ks[1]); MODECOL2[id * 3] = c2[0]; MODECOL2[id * 3 + 1] = c2[1]; MODECOL2[id * 3 + 2] = c2[2]; MODESH2[id] = by[ks[1]] / tot; }
    }
    OWNIDX[id] = CKEYS.indexOf(ow);
  }
  OWNIDX[0] = -1; OWNIDX[1] = -2;
}
function bfac(id, n, terr) {
  if (id === 0) return 1.1;
  if (n === 0) return 0.6;
  if (id >= 2 && n >= 2) return OWNIDX[n] !== OWNIDX[id] ? (terr ? 0.4 : 0.22) : (terr ? 0.85 : 0.76);
  if (id >= 2 && n === 1) return 0.3;
  if (id === 1 && n >= 2) return 0.45;
  return 1;
}
function renderRegion(x0, y0, x1, y1) {
  // borders, coasts and rivers are drawn as smooth vectors on top, so the raster only holds colour
  x0 = Math.max(0, x0); y0 = Math.max(0, y0); x1 = Math.min(MW - 1, x1); y1 = Math.min(MH - 1, y1);
  const D = MAPIMG.data;
  for (let y = y0; y <= y1; y++) {
    for (let x = x0; x <= x1; x++) {
      const i = y * MW + x, id = IDS[i], t3 = i * 3;
      let r = TER_RGB[t3], g = TER_RGB[t3 + 1], b = TER_RGB[t3 + 2];
      if (id >= 2 && MODEA[id] > 0) {
        const fl = FLAGS[i], k = id * 3, rel = SH8[i] / 128;
        let cr = MODECOL[k], cg = MODECOL[k + 1], cb = MODECOL[k + 2];
        const s2 = MODESH2[id];
        if (s2 > 0 && ((x - y) % 18 + 18) % 18 < 18 * Math.min(0.5, Math.max(0.18, s2))) { cr = MODECOL2[k]; cg = MODECOL2[k + 1]; cb = MODECOL2[k + 2]; }
        const tn = TINT_ARR[INK8[i]];
        if (tn) { const m = tn[3]; cr += (tn[0] - cr) * m; cg += (tn[1] - cg) * m; cb += (tn[2] - cb) * m; }
        const ma = (fl >> 4) / 15;
        if (fl & 8) { // impassable peaks: dark rock with pale snow, the nation colour only faintly
          // carved rock from the relief map (keeps ridges and snow), a trace of the owner's colour
          const l = (r + g + b) / 3;
          if (l > 185) { r = r * 0.9 + cr * 0.1; g = g * 0.9 + cg * 0.1; b = b * 0.9 + cb * 0.1; } // snow
          else { const v = 40 + l * 0.95; r = v * 0.95 * 0.88 + cr * 0.12; g = v * 0.95 * 0.88 + cg * 0.12; b = v * 1.02 * 0.88 + cb * 0.12; } // grey stone
        } else {
          if (ma > 0) { const m = Math.min(0.6, ma * 0.6); cr += (150 - cr) * m; cg += (138 - cg) * m; cb += (122 - cb) * m; } // stony slopes
          r = cr * rel; g = cg * rel; b = cb * rel;
        }
      }
      const o = i * 4;
      D[o] = r; D[o + 1] = g; D[o + 2] = b; D[o + 3] = 255;
    }
  }
  MAPCTX.putImageData(MAPIMG, 0, 0, x0, y0, x1 - x0 + 1, y1 - y0 + 1);
  BASE_VER++; MIP_STALE = true;
}
function renderAll() { bordersDirty = true; prepModeColors(); renderRegion(0, 0, MW - 1, MH - 1); dirty.clear(); labelsDirty = true; }
function flushDirty() {
  if (!dirty.size) return;
  prepModeColors();
  // merge into a few boxes
  let boxes = [];
  for (const p of dirty) { const b = PROV[p].bbox; boxes.push([b[0] - 1, b[1] - 1, b[2] + 1, b[3] + 1]); }
  dirty.clear(); bordersDirty = true;
  if (boxes.length > 40) { renderRegion(0, 0, MW - 1, MH - 1); }
  else for (const b of boxes) renderRegion(b[0], b[1], b[2], b[3]);
  labelsDirty = true;
}

// ----- country labels -----
// Labels are placed by searching inside each nation's own land for the largest
// rotated box that fits the name, avoiding cities.
const LG = 2, LW = Math.ceil(GW / LG), LH = Math.ceil(GH / LG);
function computeLabels() {
  LABELS = []; BASE_VER++;
  if (!G) return;
  const own = new Int8Array(LW * LH).fill(-1);
  for (let y = 0; y < LH; y++) for (let x = 0; x < LW; x++) {
    const c = Math.min(GH - 1, y * LG) * GW + Math.min(GW - 1, x * LG), p = cellProv[c];
    if (p >= 0) own[y * LW + x] = OWNI[p];
  }
  const D = new Float32Array(LW * LH);
  const ucity = CITIES.map(ct => [ct.x / CELL / LG, ct.y / CELL / LG]);
  for (const k of CKEYS) {
    if (!G.c[k].alive) continue;
    const ki = CIDX[k];
    // chamfer distance transform inside the country
    for (let i = 0; i < D.length; i++) D[i] = own[i] === ki ? 1e6 : 0;
    for (let y = 0; y < LH; y++) for (let x = 0; x < LW; x++) { const i = y * LW + x; if (!D[i]) continue; let v = D[i]; if (x > 0) v = Math.min(v, D[i - 1] + 1); if (y > 0) { v = Math.min(v, D[i - LW] + 1); if (x > 0) v = Math.min(v, D[i - LW - 1] + 1.414); if (x < LW - 1) v = Math.min(v, D[i - LW + 1] + 1.414); } D[i] = v; }
    for (let y = LH - 1; y >= 0; y--) for (let x = LW - 1; x >= 0; x--) { const i = y * LW + x; if (!D[i]) continue; let v = D[i]; if (x < LW - 1) v = Math.min(v, D[i + 1] + 1); if (y < LH - 1) { v = Math.min(v, D[i + LW] + 1); if (x < LW - 1) v = Math.min(v, D[i + LW + 1] + 1.414); if (x > 0) v = Math.min(v, D[i + LW - 1] + 1.414); } D[i] = v; }
    // candidate centres: best interior points, spaced apart
    const cand = [];
    for (let i = 0; i < D.length; i++) if (D[i] >= 1.5) cand.push(i);
    if (!cand.length) { let bi = -1, bv = 0; for (let i = 0; i < D.length; i++) if (D[i] > bv) { bv = D[i]; bi = i; } if (bi < 0) continue; cand.push(bi); }
    cand.sort((a, b) => D[b] - D[a]);
    const picks = [];
    for (const i of cand) { const x = i % LW, y = (i / LW) | 0; if (picks.every(([px, py]) => (px - x) ** 2 + (py - y) ** 2 > 16)) picks.push([x, y]); if (picks.length >= 36) break; }
    const name = cname(k).toUpperCase(), n = name.length;
    const inside = (x, y) => { const xi = Math.round(x), yi = Math.round(y); return xi >= 0 && yi >= 0 && xi < LW && yi < LH && own[yi * LW + xi] === ki; };
    const fits = (cx, cy, ca, sa, s) => {
      const hl = n * 0.46 * s, hh = 0.36 * s;
      for (let t = -hl; t <= hl; t += 0.8) for (const o of [-hh, 0, hh]) if (!inside(cx + ca * t - sa * o, cy + sa * t + ca * o)) return false;
      return true;
    };
    const cityHits = (cx, cy, ca, sa, s) => { const hl = n * 0.46 * s + 1, hh = 0.36 * s + 1; let h = 0; for (const [x, y] of ucity) { const dx = x - cx, dy = y - cy, u = dx * ca + dy * sa, v = -dx * sa + dy * ca; if (Math.abs(u) <= hl && Math.abs(v) <= hh) h++; } return h; };
    let best = null;
    for (const [cx, cy] of picks) for (let ang = -0.5; ang <= 0.501; ang += 0.125) {
      const ca = Math.cos(ang), sa = Math.sin(ang);
      let lo = 0, hi = 7;
      if (!fits(cx, cy, ca, sa, 0.9)) continue;
      lo = 0.9;
      for (let it = 0; it < 8; it++) { const m = (lo + hi) / 2; if (fits(cx, cy, ca, sa, m)) lo = m; else hi = m; }
      const score = lo * (1 - 0.12 * cityHits(cx, cy, ca, sa, lo)) - Math.abs(ang) * 0.15;
      if (!best || score > best.score) best = { score, cx, cy, ang, s: lo };
    }
    if (!best) { const [cx, cy] = picks[0]; best = { cx, cy, ang: 0, s: 0.9 }; }
    const unit = LG * CELL * S;
    LABELS.push({ k, x: (best.cx + 0.5) * unit, y: (best.cy + 0.5) * unit, ang: best.ang, size: best.s * unit, name });
  }
}

