// ======================= STATE =======================
let G = null;
let WARSET = new Set(), SIDESET = new Set();
let WARM = new Uint8Array(NA * NA), FRM = new Uint8Array(NA * NA);
let SUP = {};             // country idx -> Uint8Array supplied cells (only for countries at war)
let OCC = new Int32Array(NA * NA), OWNCELLS = new Int32Array(NA);
// CTRL_VER counts changes to cell control or province ownership, so daily scans can be skipped
// when nothing moved. setCtrl keeps OCC up to date itself; other bulk writers set OCC_FULL.
let CTRL_VER = 0, OCC_FULL = true;
function ctrlBulkChanged() { CTRL_VER++; OCC_FULL = true; }
let CITYCTRL = new Int8Array(CITIES.length);
let onLog = null, onPopup = null, onChange = null, onNews = null;
function news(n) { n.h = G.hour; if (onNews) onNews(n); }
const dirty = new Set();

function newGame(player, seed) {
  srand(seed || (Date.now() & 0xffffff));
  const g = {
    v: 5, hour: 0, speed: 2, player: player || null, nextId: 1,
    owner: PROV.map(p => p.country),
    c: {}, rel: {}, ally: {}, nap: {}, truce: {}, wars: [], dots: [], log: [], kills: {}, peaceCD: {},
  };
  for (const k of CKEYS) { g.c[k] = { alive: true, gold: 0, mp: 0, mpMax: 0, mpInc: 0, capital: CBY[k].capital, queue: [], pers: DEFAULT_PERS[k], improve: [], inc: 0, upk: 0, off: false }; g.rel[k] = {}; }
  G = g;
  syncOwners();
  for (let c = 0; c < NC; c++) CTRL[c] = cellProv[c] >= 0 ? OWNI[cellProv[c]] + 1 : 0;
  ctrlBulkChanged();
  ctrlAllDirty = true; refreshCities();
  const nb = countryNeighbours();
  for (const a of CKEYS) for (const b of CKEYS) if (a < b) {
    const v = nb[a].has(b) ? Math.round(rnd() * 50 - 25) : Math.round(rnd() * 30);
    g.rel[a][b] = v + Math.round(rnd() * 10 - 5); g.rel[b][a] = v + Math.round(rnd() * 10 - 5);
  }
  for (const k of CKEYS) {
    const c = g.c[k]; let bp = 0; for (let p = 0; p < NP; p++) if (PROV[p].country === k) bp += RAWPOP[p];
    c.gold = Math.round(150 + bp / 3300);
    const n = startArmies(k);
    const cities = citiesOf(k, false);
    for (let j = 0; j < n; j++) { const ct = CITIES[cities[j % cities.length]]; spawnDot(k, ct.x, ct.y, 100); }
  }
  rebuildDiplo(); recountOcc();
  initEconomy(g); econMonthly(true);
  for (const k of CKEYS) { const c = G.c[k]; c.mp = c.mpMax = soldierCount(k); c.mpInc = 0; }
  log(`The year is 1880. ${player ? 'You lead ' + cname(player) + '.' : 'Observer mode: the realms act on their own.'}`, 'info');
  return g;
}
function startArmies(k) { let s = 0; for (let p = 0; p < NP; p++) if (PROV[p].country === k) s += RAWPOP[p]; return startArmiesFor(s); }
function startArmiesFor(pop) { return Math.max(5, Math.round(pop / 44000) + 2); }
function syncOwners() { for (let p = 0; p < NP; p++) OWNI[p] = CIDX[G.owner[p]]; ctrlBulkChanged(); }
function refreshCities() { CITIES.forEach((ct, i) => { CITYCTRL[i] = CTRL[ct.cell] - 1; }); }
function spawnDot(k, x, y, hp) {
  // find passable spot near (x,y)
  let bx = x, by = y;
  for (let r = 0; r < 30; r++) {
    const a = rnd() * Math.PI * 2, tx = x + Math.cos(a) * (r * 0.5 + 1), ty = y + Math.sin(a) * (r * 0.5 + 1);
    const c = cellOf(tx, ty);
    if (cellMove[c] > 0 && cellProv[c] >= 0) { bx = tx; by = ty; break; }
  }
  const d = { id: G.nextId++, o: k, oi: CIDX[k], x: bx, y: by, hp: hp == null ? 100 : hp, path: [], tx: bx, ty: by, heal: false };
  G.dots.push(d); return d;
}

