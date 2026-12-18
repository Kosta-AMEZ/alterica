// ======================= POPULATION & ECONOMY (Victoria-style) =======================
const GOODS = {
  grain:   { name: 'Grain',   base: 2.0,  raw: true, col: [214, 190, 90] },
  cattle:  { name: 'Cattle',  base: 3.0,  raw: true, col: [176, 112, 72] },
  wood:    { name: 'Wood',    base: 2.0,  raw: true, col: [86, 128, 60] },
  cotton:  { name: 'Cotton',  base: 3.0,  raw: true, col: [236, 234, 222] },
  iron:    { name: 'Iron',    base: 3.5,  raw: true, col: [132, 136, 156] },
  coal:    { name: 'Coal',    base: 2.5,  raw: true, col: [58, 58, 64] },
  lumber:  { name: 'Lumber',  base: 4.0,  col: [168, 128, 76] },
  clothes: { name: 'Clothes', base: 7.0,  col: [124, 92, 184] },
  steel:   { name: 'Steel',   base: 8.0,  col: [92, 112, 142] },
  arms:    { name: 'Arms',    base: 12.0, col: [152, 42, 42] },
};
const GK = Object.keys(GOODS);
const FACTORIES = {
  lumber_mill:  { name: 'Lumber mill',  out: 'lumber',  outN: 10, inp: { wood: 10 }, cost: 250 },
  textile_mill: { name: 'Textile mill', out: 'clothes', outN: 10, inp: { cotton: 10 }, cost: 350 },
  steel_mill:   { name: 'Steel mill',   out: 'steel',   outN: 8,  inp: { iron: 6, coal: 6 }, cost: 450 },
  arms_factory: { name: 'Arms factory', out: 'arms',    outN: 8,  inp: { steel: 6, lumber: 2 }, cost: 500 },
};
const FK = Object.keys(FACTORIES);
let NATREC = {}; const PRODRGO = new Float32Array(NP);
function natRec(k, kind, g, q) { const r = NATREC[k] || (NATREC[k] = { sup: {}, dem: {}, buy: {} }); r[kind][g] = (r[kind][g] || 0) + q; }
const FAC_WORKERS = 10000, BUILD_DAYS = 90, FAC_WAGE = 0.25;
const POPT = {
  farmer:    { name: 'Farmers',   strata: 'poor',   col: [150, 182, 80] },
  labourer:  { name: 'Labourers', strata: 'poor',   col: [160, 120, 78] },
  craftsman: { name: 'Craftsmen', strata: 'middle', col: [90, 140, 205] },
  soldier:   { name: 'Soldiers',  strata: 'poor',   col: [176, 60, 50] },
  clergy:    { name: 'Clergy',    strata: 'middle', col: [226, 212, 150] },
};
const PTK = Object.keys(POPT);
const CULTURE = { DRI: 'Drinian', TOR: 'Torrean', GHA: 'Ghalgian', PIR: 'Pironian', KAV: 'Kavarian', TAN: 'Tarnovian', TAG: 'Targovian', BOR: 'Borian', OSE: 'Oserian', OTO: 'Otorumi' };
// what 10,000 people want each month, by tier
const NEEDS = { life: { grain: 0.6, cattle: 0.15 }, everyday: { clothes: 0.1, lumber: 0.1 }, luxury: { clothes: 0.1, cattle: 0.1, lumber: 0.05 } };
const RGO_PER = 7000;
const SOLDIER_SHARE = 0.025, SOLDIER_BASE = 6000; // every realm can call on a small standing levy
const EXT_D = 0.6, EXT_S = 0.3;              // workers per unit of raw goods per month
const TAX_EFF = 0.8;
const ARMY_SUPPLY = { arms: 0.15, clothes: 0.05 };
const ARMY_BASE_UPKEEP = 0.8;
const SOLDIER_PAY = 2.0, CLERGY_PAY = 4.0; // per 10,000 per month
const FARM_GOODS = { grain: 1, cattle: 1, cotton: 1 };

// ---- static: each province's raw good ----
function hashP(p, s) { let h = Math.imul(p + 1, 2654435761) ^ Math.imul(s + 7, 40503); h ^= h >>> 15; h = Math.imul(h, 2246822519); h ^= h >>> 13; return (h >>> 0) / 4294967296; }
const RGO = PROV.map((P, p) => {
  const r = hashP(p, 3), t = P.terrain;
  if (t === 'farmland') return r < 0.7 ? 'grain' : 'cotton';
  if (t === 'plains') return r < 0.45 ? 'grain' : r < 0.75 ? 'cattle' : 'cotton';
  if (t === 'forest') return r < 0.8 ? 'wood' : 'cattle';
  if (t === 'hills') return r < 0.5 ? 'cattle' : r < 0.62 ? 'grain' : r < 0.82 ? 'iron' : 'coal';
  if (t === 'mountains') return r < 0.3 ? 'cattle' : r < 0.65 ? 'iron' : 'coal';
  return r < 0.5 ? 'cattle' : 'grain';
});
// ---- static: states. Every city heads a state made of the provinces around it ----
const STATES = [], PSTATE = new Int16Array(NP).fill(-1), CITYSTATE = new Int16Array(NP).fill(-1);
(function buildStates() {
  CITIES.forEach((ct, i) => { STATES.push({ id: i, city: i, p: ct.p, name: ct.name, country: PROV[ct.p].country, provs: [] }); });
  // grow every state outward through its own country's provinces (Dijkstra on province centres)
  const dist = new Float64Array(NP).fill(Infinity), heap = [];
  STATES.forEach(st => { dist[st.p] = 0; PSTATE[st.p] = st.id; heap.push([0, st.p]); });
  while (heap.length) {
    let bi = 0; for (let i = 1; i < heap.length; i++) if (heap[i][0] < heap[bi][0]) bi = i;
    const [d, p] = heap[bi]; heap[bi] = heap[heap.length - 1]; heap.pop();
    if (d > dist[p]) continue;
    for (const e of NEI[p]) {
      const q = e.to; if (PROV[q].country !== PROV[p].country) continue;
      const nd = d + Math.hypot(PROV[q].cx - PROV[p].cx, PROV[q].cy - PROV[p].cy) * (e.river ? 1.15 : 1);
      if (nd < dist[q]) { dist[q] = nd; PSTATE[q] = PSTATE[p]; heap.push([nd, q]); }
    }
  }
  for (let p = 0; p < NP; p++) if (PSTATE[p] < 0) { // islands: nearest city of the same country, else any
    let b = -1, bd = Infinity;
    for (const st of STATES) { const q = Math.hypot(PROV[st.p].cx - PROV[p].cx, PROV[st.p].cy - PROV[p].cy) * (st.country === PROV[p].country ? 1 : 4); if (q < bd) { bd = q; b = st.id; } }
    PSTATE[p] = b;
  }
  for (let p = 0; p < NP; p++) STATES[PSTATE[p]].provs.push(p);
  STATES.forEach(st => { CITYSTATE[st.p] = st.id; });
})();
const isCityProv = p => CITYSTATE[p] >= 0;
const stateOwner = s => G.owner[STATES[s].p];
function statesOf(k) { const r = []; for (const st of STATES) if (st.provs.some(p => G.owner[p] === k)) r.push(st.id); return r; }
// the provinces of a state that belong to whoever holds its city (the part that works its factories)
function stateCore(s) { const o = stateOwner(s); return STATES[s].provs.filter(p => G.owner[p] === o); }
function stateJobs(s, g) { g = g || G; let n = 0; for (const f of g.fac[STATES[s].p]) n += f.lvl * FAC_WORKERS; return n; }
function statePop(s, k) { let n = 0; for (const p of STATES[s].provs) if (!k || G.owner[p] === k) n += provPop(p); return n; }
const workerType = p => FARM_GOODS[RGO[p]] ? 'farmer' : 'labourer';
const fmtPop = n => n >= 1e6 ? (n / 1e6).toFixed(2) + 'M' : n >= 1e3 ? Math.round(n / 1e3) + 'k' : String(Math.round(n));

// ---- initial state ----
function initEconomy(g) {
  g.pops = []; g.fac = []; g.market = { price: {}, supply: {}, demand: {}, prev: {} };
  for (const k of GK) { g.market.price[k] = GOODS[k].base; g.market.prev[k] = GOODS[k].base; g.market.supply[k] = 0; g.market.demand[k] = 0; }
  for (const k of CKEYS) Object.assign(g.c[k], { tax: { poor: 0.25, middle: 0.25, tariff: 0.1, church: 0.5, army: 1 }, budget: {}, mpDraw: 0, builds: [] });
  for (let p = 0; p < NP; p++) {
    const own = g.owner[p], total = BASEPOP[p];
    // a share of a neighbouring culture in border provinces
    let groups;
    if (CULTMIX[p]) { // hand-drawn culture map
      const mix = CULTMIX[p].filter(([c]) => c !== own), rest = 1 - mix.reduce((a, x) => a + x[1], 0);
      groups = (rest > 0.01 ? [[own, rest]] : []).concat(mix);
    } else if (CULT_DRAWN.has(own)) groups = [[own, 1]];
    else {
      let minority = null;
      for (const e of NEI[p]) { const o = g.owner[e.to]; if (o !== own && !(own === 'TAG' && o === 'TAN')) { minority = o; break; } } // no Tarnovians in Targovia
      groups = minority && hashP(p, 11) < 0.6 ? [[own, 0.88], [minority, 0.12]] : [[own, 1]];
    }
    const list = [];
    for (const [cult, share] of groups) {
      const n = total * share, acc = cult === own;
      const sol = n * (acc ? SOLDIER_SHARE * 0.4 : 0.006), cle = n * 0.015, cra = n * 0.005;
      const wk = n - sol - cle - cra;
      list.push(newPop(workerType(p), cult, wk), newPop('soldier', cult, sol), newPop('clergy', cult, cle), newPop('craftsman', cult, cra));
    }
    g.pops.push(list.filter(x => x.n > 0));
    g.fac.push([]);
  }
  // starting industry, placed in the cities of each nation (capital and biggest states first)
  for (const k of CKEYS) {
    const all = []; for (let p = 0; p < NP; p++) if (g.owner[p] === k) all.push(p);
    const pop = all.reduce((s, p) => s + provPop(p, g), 0);
    const sp = s => STATES[s].provs.reduce((a, p) => a + provPop(p, g), 0);
    const provs = STATES.filter(st => g.owner[st.p] === k).sort((a, b) => (b.p === g.c[k].capital) - (a.p === g.c[k].capital) || sp(b.id) - sp(a.id)).map(st => st.p);
    const want = { textile_mill: Math.max(1, Math.round(pop / 700000)), lumber_mill: Math.round(pop / 600000), steel_mill: Math.round(pop / 900000), arms_factory: Math.round(pop / 1000000) };
    let i = 0;
    for (const f of FK) for (let n = 0; n < want[f]; n++) {
      const p = provs[i++ % Math.min(provs.length, 6)];
      const ex = g.fac[p].find(x => x.type === f);
      if (ex) ex.lvl++; else g.fac[p].push({ type: f, lvl: 1, stock: {}, profit: 0, staffed: 1 });
    }
    // staff the starting factories from the whole state
    for (const cp of provs) {
      const st = STATES[CITYSTATE[cp]], jobs = stateJobs(st.id, g); if (!jobs) continue;
      const core = st.provs.filter(p => g.owner[p] === k), tot = core.reduce((a, p) => a + provPop(p, g), 0) || 1;
      for (const p of core) { const want = jobs * provPop(p, g) / tot, cr = addPopTo(p, 'craftsman', k, 0, g), wk = g.pops[p].find(x => x.t === workerType(p) && x.c === k); const mv = Math.min(want - cr.n, wk ? wk.n * 0.5 : 0); if (mv > 0) { cr.n += mv; wk.n -= mv; } }
    }
  }
  for (const list of g.pops) for (const x of list) x.cash = x.n / 10000 * 3;
  // factories open the game with a month of materials in their stores
  for (const fl of g.fac) for (const f of fl) for (const gd in FACTORIES[f.type].inp) f.stock[gd] = FACTORIES[f.type].inp[gd] * f.lvl;
}
function newPop(t, c, n) { return { t, c, n: Math.round(n), cash: 0, mil: 0, L: 1, E: 0.6, X: 0.2 }; }
function addPopTo(p, t, c, n, g) { g = g || G; let x = g.pops[p].find(y => y.t === t && y.c === c); if (!x) { x = newPop(t, c, 0); g.pops[p].push(x); } x.n += n; return x; }
function provPop(p, g) { g = g || G; let s = 0; for (const x of g.pops[p]) s += x.n; return s; }
function facJobs(p, g) { const s = PSTATE[p]; return (g || G).owner[p] === (g || G).owner[STATES[s].p] ? stateJobs(s, g) : 0; } // jobs open to this province's people
// a province's share of its state's factory jobs, in proportion to its people
function jobsIn(p) { const j = facJobs(p); if (!j) return 0; let core = 0; for (const q of STATES[PSTATE[p]].provs) if (G.owner[q] === G.owner[p]) core += provPop(q); return j * provPop(p) / Math.max(1, core); }
function nationPop(k) { let s = 0; for (let p = 0; p < NP; p++) if (G.owner[p] === k) s += provPop(p); return s; }
function armySpend(k) { const c = G.c[k]; return c && c.tax && c.tax.army != null ? c.tax.army : 1; }
function armyCost(k) { const M = G.market.price; return (ARMY_BASE_UPKEEP + ARMY_SUPPLY.arms * M.arms + ARMY_SUPPLY.clothes * M.clothes) * (k ? armySpend(k) : 1); }
// how well armies fight and recover, given what the treasury spends on them
function armyEff(k) { return k === 'REB' ? 0.8 : 0.55 + 0.45 * armySpend(k); }
function provOccupied() {
  const occ = new Float32Array(NP), tot = new Int32Array(NP);
  for (let c = 0; c < NC; c++) { const p = cellProv[c]; if (p < 0) continue; tot[p]++; if (CTRL[c] - 1 !== OWNI[p]) occ[p]++; }
  for (let p = 0; p < NP; p++) occ[p] = tot[p] ? occ[p] / tot[p] : 0;
  return occ;
}
function rebelsAgainst(k) { if (!G.rebActive) return 0; let n = 0; for (const d of G.dots) if (d.oi === RI && (d.vs === k || G.owner[cellProv[cellOf(d.x, d.y)]] === k)) n++; return n; }
function provMil(p) { let s = 0, n = 0; for (const x of G.pops[p]) { s += x.mil * x.n; n += x.n; } return n ? s / n : 0; }
function provNeeds(p) { let l = 0, e = 0, n = 0; for (const x of G.pops[p]) { l += x.L * x.n; e += x.E * x.n; n += x.n; } return n ? [l / n, e / n] : [1, 1]; }
function majorityCulture(p) { const m = {}; for (const x of G.pops[p]) m[x.c] = (m[x.c] || 0) + x.n; let b = null, bv = -1; for (const c in m) if (m[c] > bv) { bv = m[c]; b = c; } return b; }

// ---- manpower: soldier pops ----
function useMen(k, n) { const c = G.c[k]; c.mp -= n; c.mpDraw = (c.mpDraw || 0) + n; }
function soldierCount(k) { let s = 0; for (let p = 0; p < NP; p++) if (G.owner[p] === k) for (const x of G.pops[p]) if (x.t === 'soldier') s += x.n; return s; }
function applyMenDraw(k) {
  const c = G.c[k]; let draw = c.mpDraw || 0; c.mpDraw = 0;
  if (draw < 0) { addPopTo(c.capital, 'soldier', k, -draw); return; }
  const sol = [];
  for (let p = 0; p < NP; p++) if (G.owner[p] === k) for (const x of G.pops[p]) if (x.t === 'soldier' && x.n > 0) sol.push(x);
  sol.sort((a, b) => (b.c === k) - (a.c === k) || b.n - a.n);
  for (const x of sol) { if (draw <= 0) break; const t = Math.min(x.n, draw); x.n -= t; draw -= t; }
}

