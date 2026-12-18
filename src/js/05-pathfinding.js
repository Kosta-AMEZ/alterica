// ======================= PATHFINDING =======================
// A* on the control grid itself (3px cells), so narrow mountain passes are found exactly
const _g = new Float32Array(NC), _from = new Int32Array(NC), _stamp = new Uint32Array(NC), _closed = new Uint32Array(NC);
let _gen = 1;
const HEAPMAX = NC * 2;
const _heapN = new Int32Array(HEAPMAX), _heapF = new Float32Array(HEAPMAX);
const DXS = [1, -1, 0, 0, 1, 1, -1, -1], DYS = [0, 0, 1, -1, 1, -1, 1, -1];
function lineClear(oi, x0, y0, x1, y1) {
  // exact grid traversal: every cell the segment touches must be enterable
  let gx = Math.floor(x0 / CELL), gy = Math.floor(y0 / CELL);
  const ex = Math.floor(x1 / CELL), ey = Math.floor(y1 / CELL);
  const dx = x1 - x0, dy = y1 - y0;
  const sx = dx > 0 ? 1 : -1, sy = dy > 0 ? 1 : -1;
  const tdx = dx !== 0 ? Math.abs(CELL / dx) : Infinity, tdy = dy !== 0 ? Math.abs(CELL / dy) : Infinity;
  let tmx = dx !== 0 ? ((sx > 0 ? (gx + 1) * CELL - x0 : x0 - gx * CELL) / Math.abs(dx)) : Infinity;
  let tmy = dy !== 0 ? ((sy > 0 ? (gy + 1) * CELL - y0 : y0 - gy * CELL) / Math.abs(dy)) : Infinity;
  for (let guard = 0; guard < 4000; guard++) {
    if (gx < 0 || gy < 0 || gx >= GW || gy >= GH) return false;
    if (guard > 0 && !canEnterCell(oi, gy * GW + gx)) return false;
    if (gx === ex && gy === ey) return true;
    if (Math.abs(tmx - tmy) < 1e-9) { // passing exactly through a corner: both side cells must be open
      if (!canEnterCell(oi, gy * GW + gx + sx) || !canEnterCell(oi, (gy + sy) * GW + gx)) return false;
      gx += sx; gy += sy; tmx += tdx; tmy += tdy;
    } else if (tmx < tmy) { gx += sx; tmx += tdx; } else { gy += sy; tmy += tdy; }
    if (tmx > 1 + 1e-9 && tmy > 1 + 1e-9 && !(gx === ex && gy === ey)) { if (!canEnterCell(oi, gy * GW + gx)) return false; return true; }
  }
  return true;
}
function nearestEnterable(oi, x, y, rmax) {
  const gx = Math.floor(x / CELL), gy = Math.floor(y / CELL);
  for (let r = 0; r <= rmax; r++) {
    let best = -1, bd = 1e9;
    for (let dy = -r; dy <= r; dy++) for (let dx = -r; dx <= r; dx++) {
      if (Math.max(Math.abs(dx), Math.abs(dy)) !== r) continue;
      const X = gx + dx, Y = gy + dy; if (X < 0 || Y < 0 || X >= GW || Y >= GH) continue;
      const c = Y * GW + X; if (canEnterCell(oi, c) && dx * dx + dy * dy < bd) { bd = dx * dx + dy * dy; best = c; }
    }
    if (best >= 0) return best;
  }
  return -1;
}
function findPath(oi, x0, y0, x1, y1, maxIter) {
  if (!canEnterCell(oi, cellOf(x1, y1))) return null;
  if (lineClear(oi, x0, y0, x1, y1)) return [[x1, y1]];
  let s = cellOf(x0, y0);
  if (!canEnterCell(oi, s)) { s = nearestEnterable(oi, x0, y0, 3); if (s < 0) return null; }
  const t = cellOf(x1, y1);
  _gen++; if (_gen > 4e9) { _gen = 1; _stamp.fill(0); _closed.fill(0); }
  const tx = t % GW, ty = (t / GW) | 0;
  let hn = 0;
  const push = (n, f) => { if (hn >= HEAPMAX) return; let i = hn++; while (i > 0) { const p = (i - 1) >> 1; if (_heapF[p] <= f) break; _heapN[i] = _heapN[p]; _heapF[i] = _heapF[p]; i = p; } _heapN[i] = n; _heapF[i] = f; };
  const pop = () => { const r = _heapN[0]; const ln = _heapN[--hn], lf = _heapF[hn]; let i = 0; for (;;) { let c = 2 * i + 1; if (c >= hn) break; if (c + 1 < hn && _heapF[c + 1] < _heapF[c]) c++; if (_heapF[c] >= lf) break; _heapN[i] = _heapN[c]; _heapF[i] = _heapF[c]; i = c; } _heapN[i] = ln; _heapF[i] = lf; return r; };
  _g[s] = 0; _stamp[s] = _gen; _from[s] = -1; push(s, 0);
  let found = false, iter = 0; const lim = maxIter || 150000;
  while (hn > 0 && iter++ < lim) {
    const u = pop();
    if (_closed[u] === _gen) continue; _closed[u] = _gen;
    if (u === t) { found = true; break; }
    const ux = u % GW, uy = (u / GW) | 0, gu = _g[u];
    for (let k = 0; k < 8; k++) {
      const vx = ux + DXS[k], vy = uy + DYS[k]; if (vx < 0 || vy < 0 || vx >= GW || vy >= GH) continue;
      const v = vy * GW + vx; if (_closed[v] === _gen || !canEnterCell(oi, v)) continue;
      if (k >= 4 && (!canEnterCell(oi, uy * GW + vx) || !canEnterCell(oi, vy * GW + ux))) continue;
      const ng = gu + (k >= 4 ? 1.414 : 1) / cellMove[v];
      if (_stamp[v] !== _gen || ng < _g[v]) { _stamp[v] = _gen; _g[v] = ng; _from[v] = u; const ddx = Math.abs(vx - tx), ddy = Math.abs(vy - ty); push(v, ng + (Math.max(ddx, ddy) + 0.414 * Math.min(ddx, ddy)) * 1.25); }
    }
  }
  if (!found) return null;
  const nodes = []; let x = t;
  while (x !== -1) { nodes.push(x); x = _from[x]; }
  nodes.reverse();
  const pts = nodes.map(n => [(n % GW) * CELL + CELL / 2, ((n / GW) | 0) * CELL + CELL / 2]);
  pts[pts.length - 1] = [x1, y1];
  // string pulling (greedy forward)
  const out = []; let ax = x0, ay = y0, i = 0;
  while (i < pts.length) {
    let j = i;
    while (j + 1 < pts.length && lineClear(oi, ax, ay, pts[j + 1][0], pts[j + 1][1])) j++;
    out.push(pts[j]); ax = pts[j][0]; ay = pts[j][1]; i = j + 1;
  }
  return out;
}
function orderDot(d, x, y, maxIter) {
  let path = findPath(d.oi, d.x, d.y, x, y, maxIter);
  if (!path && !canEnterCell(d.oi, cellOf(x, y))) {
    const c = nearestEnterable(d.oi, x, y, 6);
    if (c >= 0) { x = (c % GW) * CELL + CELL / 2; y = Math.floor(c / GW) * CELL + CELL / 2; path = findPath(d.oi, d.x, d.y, x, y, maxIter); }
  }
  if (!path) return false;
  d.path = path; d.tx = x; d.ty = y; d.rp = 0; d.sx = d.x; d.sy = d.y; d.st = G.hour; return true;
}

