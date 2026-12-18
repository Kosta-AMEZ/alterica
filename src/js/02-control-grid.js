// ======================= CONTROL GRID =======================
const CELL = 4, GW = Math.ceil(MW / CELL), GH = Math.ceil(MH / CELL), NC = GW * GH;
let cellProv, cellMove, cellDef, cellRiver, cityZone, cityAt, provCells, cellsOfCountry;
let OWNI = new Int8Array(NP);         // political owner index per province
let CTRL = new Uint8Array(NC);        // controller index+1 per cell (0 = not land)
const ctrlDirty = [];
let ctrlAllDirty = true;
function initGrid() {
  cellProv = new Int16Array(NC).fill(-1); cellMove = new Float32Array(NC); cellDef = new Float32Array(NC).fill(1);
  cellRiver = new Uint8Array(NC); cityZone = new Int16Array(NC).fill(-1); cityAt = new Int16Array(NC).fill(-1);
  const lists = Array.from({ length: NP }, () => []);
  for (let gy = 0; gy < GH; gy++) for (let gx = 0; gx < GW; gx++) {
    const c = gy * GW + gx;
    const px = Math.min(MW - 1, gx * CELL + (CELL >> 1)), py = Math.min(MH - 1, gy * CELL + (CELL >> 1)), i = py * MW + px;
    const id = IDS[i], f = FLAGS[i];
    if (id < 2) continue;
    const p = id - 2; cellProv[c] = p; lists[p].push(c);
    // local terrain (forest/hill/marsh patches inside provinces), mountain slopes and rivers
    let t = terrainAt(px, py); if (t === 'mountains') t = 'hills';
    let mv = TERRAIN[t].move, df = TERRAIN[t].def;
    if (f & 4) { mv = TERRAIN.mountains.move; df = TERRAIN.mountains.def; }
    let riv = false;
    for (let yy = gy * CELL; yy < Math.min(MH, gy * CELL + CELL) && !riv; yy++) for (let xx = gx * CELL; xx < Math.min(MW, gx * CELL + CELL); xx++) if (FLAGS[yy * MW + xx] & 1) { riv = true; break; }
    if (riv) { mv = Math.min(mv, 0.5); df = Math.min(df, 0.9); cellRiver[c] = 1; }
    if (f & 8) mv = 0;
    cellMove[c] = mv; cellDef[c] = df;
  }
  provCells = lists.map(l => Int32Array.from(l));
  CITIES.forEach((ct, ci) => {
    const gx = Math.floor(ct.x / CELL), gy = Math.floor(ct.y / CELL);
    // make sure the city stands on passable ground
    let best = gy * GW + gx;
    if (cellMove[best] <= 0) { let bd = 1e9; for (let dy = -4; dy <= 4; dy++) for (let dx = -4; dx <= 4; dx++) { const c = (gy + dy) * GW + gx + dx; if (cellMove[c] > 0 && cellProv[c] === ct.p && dx * dx + dy * dy < bd) { bd = dx * dx + dy * dy; best = c; } } }
    ct.cell = best; ct.x = (best % GW) * CELL + CELL / 2; ct.y = Math.floor(best / GW) * CELL + CELL / 2;
    cityAt[best] = ci;
    for (let dy = -2; dy <= 2; dy++) for (let dx = -2; dx <= 2; dx++) { const c = best + dy * GW + dx; if (c >= 0 && c < NC && dx * dx + dy * dy <= 4) cityZone[c] = ci; }
  });
}
const cellOf = (x, y) => clamp(Math.floor(y / CELL), 0, GH - 1) * GW + clamp(Math.floor(x / CELL), 0, GW - 1);

