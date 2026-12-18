// ======================= MONTHLY SIMULATION =======================
function econMonthly(dry) {
  const M = G.market, P = M.price;
  const occ = provOccupied();
  const supply = {}, demand = {};
  for (const g of GK) { supply[g] = 0; demand[g] = 0; }
  const sellers = [], buyers = [];
  NATREC = {};
  const B = {}; // per-country budget
  for (const k of CKEYS) B[k] = { taxPoor: 0, taxMiddle: 0, tariffs: 0, factories: 0, crown: G.c[k].alive ? 5 : 0, army: 0, supplies: 0, soldiers: 0, church: 0, diplomacy: G.c[k].improve.length, construction: 0 };
  // 1. production
  for (let p = 0; p < NP; p++) {
    const k = G.owner[p], free = 1 - 0.6 * occ[p];
    const wt = workerType(p); let workers = 0;
    for (const x of G.pops[p]) if (x.t === wt) workers += x.n;
    const q = workers / RGO_PER * free * (PROV[p].terrain === 'farmland' && RGO[p] === 'grain' ? 1.2 : 1);
    if (q > 0) { supply[RGO[p]] += q; sellers.push({ kind: 'rgo', p, g: RGO[p], q }); natRec(k, 'sup', RGO[p], q); }
    PRODRGO[p] = q;
  }
  for (const st of STATES) {
    const p = st.p; if (!G.fac[p].length) continue;
    const k = G.owner[p], free = 1 - 0.6 * occ[p];
    let cr = 0; for (const q of st.provs) if (G.owner[q] === k) for (const x of G.pops[q]) if (x.t === 'craftsman') cr += x.n;
    let crLeft = cr;
    for (const f of G.fac[p]) {
      const F = FACTORIES[f.type], need = f.lvl * FAC_WORKERS;
      f.staffed = Math.min(1, crLeft / need); crLeft = Math.max(0, crLeft - need);
      if (f.run == null) f.run = 1;
      const cap = f.lvl * f.staffed * free * f.run;
      let ratio = 1; for (const g in F.inp) ratio = Math.min(ratio, (f.stock[g] || 0) / Math.max(1e-6, F.inp[g] * cap));
      const made = cap * Math.min(1, ratio);
      for (const g in F.inp) f.stock[g] = Math.max(0, (f.stock[g] || 0) - F.inp[g] * made);
      f.made = made * F.outN;
      if (f.made > 0) { supply[F.out] += f.made; sellers.push({ kind: 'fac', p, s: st.id, f, g: F.out, q: f.made }); natRec(k, 'sup', F.out, f.made); }
      // order inputs for next month
      for (const g in F.inp) { const want = Math.max(0, F.inp[g] * f.lvl * f.staffed * f.run - (f.stock[g] || 0)); if (want > 0) { demand[g] += want; buyers.push({ kind: 'fac', p, f, g, q: want }); natRec(k, 'dem', g, want); } }
    }
  }
  // 2. state demand (army supplies)
  for (const k of CKEYS) {
    if (!G.c[k].alive) continue; const n = dotCount(k);
    for (const g in ARMY_SUPPLY) { const q = n * ARMY_SUPPLY[g] * armySpend(k); if (q > 0) { demand[g] += q; buyers.push({ kind: 'state', k, g, q }); natRec(k, 'dem', g, q); } }
  }
  // 3. pop demand: spend savings on life, then everyday, then luxury needs
  for (let p = 0; p < NP; p++) {
    const k = G.owner[p], tariff = G.c[k].tax.tariff;
    for (const x of G.pops[p]) {
      x.want = { life: 0, everyday: 0, luxury: 0 }; x.got = { life: 0, everyday: 0, luxury: 0 }; x.orders = [];
      let cash = Math.max(0, x.cash);
      for (const tier of ['life', 'everyday', 'luxury']) {
        let cost = 0; for (const g in NEEDS[tier]) cost += NEEDS[tier][g] * x.n / 10000 * P[g] * (1 + tariff);
        x.want[tier] = cost;
        if (cost <= 0) continue;
        const f = Math.min(1, cash / cost); if (f <= 0) continue;
        for (const g in NEEDS[tier]) { const q = NEEDS[tier][g] * x.n / 10000 * f; demand[g] += q; buyers.push({ kind: 'pop', p, x, tier, g, q, tariff }); natRec(k, 'dem', g, q); }
        cash -= cost * f;
      }
    }
  }
  // 4. clear the world market
  // the wider world beyond the world buys our surplus when it is cheap and sells to us when it is dear
  const fill = {}, sell = {}, extD = {}, extS = {};
  if (!M.vol) M.vol = {};
  for (const g of GK) {
    const v = Math.max(supply[g], demand[g], 1);
    M.vol[g] = M.vol[g] ? M.vol[g] * 0.9 + v * 0.1 : v;
    const x = GOODS[g].base / P[g];
    extD[g] = EXT_D * M.vol[g] * x * x; extS[g] = EXT_S * M.vol[g] / (x * x);
    const D = demand[g] + extD[g], S = supply[g] + extS[g];
    fill[g] = D > S ? S / D : 1; sell[g] = S > D ? D / S : 1;
  }
  for (const b of buyers) {
    const q = b.q * fill[b.g], cost = q * P[b.g];
    if (b.kind === 'pop') { const t = cost * b.tariff; b.x.cash -= cost + t; b.x.got[b.tier] += cost * (1 + b.tariff); B[G.owner[b.p]].tariffs += t; }
    else if (b.kind === 'fac') { b.f.stock[b.g] = (b.f.stock[b.g] || 0) + q; b.f.spent = (b.f.spent || 0) + cost; B[G.owner[b.p]].factories -= cost; }
    else if (b.kind === 'state') B[b.k].supplies += cost;
  }
  for (const s of sellers) {
    const rev = s.q * sell[s.g] * P[s.g], k = G.owner[s.p], tx = G.c[k].tax;
    if (s.kind === 'rgo') {
      const wt = workerType(s.p), ws = G.pops[s.p].filter(x => x.t === wt), tot = ws.reduce((a, x) => a + x.n, 0) || 1;
      for (const x of ws) { const inc = rev * x.n / tot, rate = tx.poor * TAX_EFF * (x.c === k ? 1 : 0.6); x.cash += inc * (1 - rate); B[k].taxPoor += inc * rate; }
    } else {
      // state-run factory: a quarter of the takings are craftsmen's wages, the rest goes to the treasury
      s.f.revenue = rev; s.f.sellr = sell[s.g];
      const cr = []; for (const q of STATES[s.s].provs) if (G.owner[q] === k) for (const x of G.pops[q]) if (x.t === 'craftsman') cr.push(x);
      const wages = rev * FAC_WAGE, tot = cr.reduce((a, x) => a + x.n, 0) || 1;
      for (const x of cr) { const inc = wages * x.n / tot, rate = tx.middle * TAX_EFF * (x.c === k ? 1 : 0.6); x.cash += inc * (1 - rate); B[k].taxMiddle += inc * rate; }
      B[k].factories += rev - wages;
    }
  }
  for (let p = 0; p < NP; p++) for (const f of G.fac[p]) {
    f.profit = (f.revenue || 0) * (1 - FAC_WAGE) - (f.spent || 0); f.revenue = 0; f.spent = 0;
    // managers cut production when goods go unsold or the books are red, and expand when they sell out
    if (!dry) { if (f.profit < 0 || (f.sellr != null && f.sellr < 0.85)) f.run = Math.max(0.1, (f.run || 1) - 0.2); else f.run = Math.min(1, (f.run || 1) + 0.15); }
    f.sellr = null;
  }
  // 5. state pays soldiers and clergy
  for (let p = 0; p < NP; p++) {
    const k = G.owner[p], ch = G.c[k].tax.church;
    for (const x of G.pops[p]) {
      if (x.t === 'soldier') { const pay = x.n / 10000 * SOLDIER_PAY; x.cash += pay; B[k].soldiers += pay; }
      else if (x.t === 'clergy') { const pay = x.n / 10000 * CLERGY_PAY * ch; x.cash += pay; B[k].church += pay; }
    }
  }
  for (const k of CKEYS) B[k].army = dotCount(k) * ARMY_BASE_UPKEEP * armySpend(k);
  for (const k of CKEYS) {
    const c = G.c[k]; c.budget = B[k];
    const b = B[k];
    c.inc = b.taxPoor + b.taxMiddle + b.tariffs + Math.max(0, b.factories) + b.crown;
    c.upk = b.army + b.supplies + b.soldiers + b.church + b.diplomacy + Math.max(0, -b.factories);
  }
  M.supply = supply; M.demand = demand;
  M.exports = {}; M.imports = {};
  for (const g of GK) { M.exports[g] = Math.max(0, supply[g] * sell[g] - demand[g] * fill[g]); M.imports[g] = Math.max(0, demand[g] * fill[g] - supply[g] * sell[g]); }
  if (dry) { for (let p = 0; p < NP; p++) for (const x of G.pops[p]) { needsSat(x); } return; }
  // 6. prices move with supply and demand
  for (const g of GK) {
    M.prev[g] = P[g];
    const s = supply[g] + extS[g], d = demand[g] + extD[g], r = (d - s) / Math.max(s, d, 0.5);
    P[g] = clamp(P[g] * (1 + 0.12 * r), GOODS[g].base * 0.25, GOODS[g].base * 4);
    const h = (M.hist = M.hist || {})[g] || (M.hist[g] = []); h.push(Math.round(P[g] * 100) / 100); if (h.length > 48) h.shift();
  }
  // 7. pops: needs, growth, unrest, jobs, assimilation
  const natL = {}, natN = {}, solF = {}, accP = {};
  // soldier pops plus men already under arms make up a fixed share of the accepted population
  for (const k of CKEYS) { let acc = 0; for (let p = 0; p < NP; p++) for (const x of G.pops[p]) if (x.c === k && G.owner[p] === k) acc += x.n; let field = 0; for (const d of G.dots) if (d.o === k) field += d.hp * 10; for (const q of G.c[k].queue) field += DOT.men; accP[k] = Math.max(1, acc); solF[k] = Math.max(0, 1 - field / Math.max(1, acc * SOLDIER_SHARE + SOLDIER_BASE)); }
  for (let p = 0; p < NP; p++) {
    const k = G.owner[p], c = G.c[k], tx = c.tax;
    const tot = provPop(p) || 1;
    let clergyAcc = 0; for (const x of G.pops[p]) if (x.t === 'clergy') clergyAcc += x.n;
    const churchEff = tx.church * Math.min(1.5, clergyAcc / tot / 0.015);
    let accN = 0; for (const x of G.pops[p]) if (x.c === k) accN += x.n;
    for (const x of G.pops[p].slice()) {
      needsSat(x); x.n0 = x.n;
      const g = x.L >= 0.9 ? 0.0009 + 0.0006 * x.E + 0.0003 * x.X : 0.0009 * x.L - 0.003 * (1 - x.L);
      x.n = Math.max(0, x.n * (1 + g));
      const rate = POPT[x.t].strata === 'poor' ? tx.poor : tx.middle;
      x.mil += 0.45 * (1 - x.L) + 0.12 * (1 - x.E) - 0.1 * x.E - 0.05 * x.X + Math.max(0, rate - 0.25) * 0.8 + Math.max(0, tx.tariff - 0.2) * 0.4
        + (x.c !== k ? 0.22 : 0) + (occ[p] > 0.3 ? 0.15 : 0) - 0.18 * churchEff - 0.03;
      x.mil = clamp(x.mil, 0, 10);
      natL[k] = (natL[k] || 0) + x.L * x.n; natN[k] = (natN[k] || 0) + x.n;
      // assimilation of foreign pops
      if (x.c !== k && x.n > 0) {
        const a = x.n * 0.002 * (1 + 2 * churchEff) * (accN / tot > 0.5 ? 1.5 : 0.7);
        x.n -= a; addPopTo(p, x.t, k, a);
      }
    }
    // jobs: craftsmen follow factory jobs, soldiers and clergy toward their targets
    const wt = workerType(p), jobs = jobsIn(p);
    for (const cult of [...new Set(G.pops[p].map(x => x.c))]) {
      const wk = G.pops[p].find(x => x.t === wt && x.c === cult); if (!wk) continue;
      const cn = G.pops[p].filter(x => x.c === cult).reduce((a, x) => a + x.n, 0);
      const share = cn / tot;
      const cr = addPopTo(p, 'craftsman', cult, 0);
      const crTarget = jobs * share;
      if (cr.n < crTarget) { const m = Math.min(crTarget - cr.n, wk.n * 0.03); cr.n += m; wk.n -= m; }
      else if (cr.n > crTarget * 1.05 + 200) { const m = (cr.n - crTarget) * 0.05; cr.n -= m; wk.n += m; }
      const so = addPopTo(p, 'soldier', cult, 0), soT = (cult === k ? cn * SOLDIER_SHARE + SOLDIER_BASE * cn / accP[k] : cn * 0.008) * solF[k];
      if (so.n < soT) { const m = Math.min(soT - so.n, wk.n * 0.005); so.n += m; wk.n -= m; }
      const cl = addPopTo(p, 'clergy', cult, 0), clT = cn * 0.015;
      if (cl.n < clT) { const m = Math.min(clT - cl.n, wk.n * 0.002); cl.n += m; wk.n -= m; }
    }
    G.pops[p] = G.pops[p].filter(x => x.n >= 1);
    for (const x of G.pops[p]) { x.n = Math.round(x.n); x.dn = x.n0 != null ? x.n - x.n0 : 0; delete x.n0; }
  }
  // 8. migration: the hungry and the angry move, keeping their culture
  const natAvg = {}; for (const k in natL) natAvg[k] = natL[k] / Math.max(1, natN[k]);
  const best = {}, flows = {};
  for (let p = 0; p < NP; p++) {
    if (occ[p] > 0.3) continue;
    const k = G.owner[p], [l, e] = provNeeds(p), vac = Math.max(0, jobsIn(p) - G.pops[p].filter(x => x.t === 'craftsman').reduce((a, x) => a + x.n, 0));
    const sc = l + e * 0.5 + vac / 50000;
    if (!best[k] || sc > best[k].sc) best[k] = { p, sc };
  }
  for (let p = 0; p < NP; p++) {
    const k = G.owner[p];
    for (const x of G.pops[p]) {
      if (x.n < 500 || x.t === 'soldier' || !(x.L < 0.9 || x.E < 0.55 || x.mil > 4)) continue;
      const mv = Math.round(x.n * (x.L < 0.7 || x.mil > 5 ? 0.01 : 0.003));
      if (best[k] && best[k].p !== p) { const [l0, e0] = provNeeds(p); if (best[k].sc < l0 + e0 * 0.5 + 0.05 && x.L >= 0.7) continue; }
      let dest = best[k] && best[k].p !== p ? best[k].p : -1;
      if (hashP(p + G.hour, x.n) < 0.3) {
        let bk = null, bv = natAvg[k] || 0;
        for (const e of NEI[p]) { const o = G.owner[e.to]; if (o !== k && !atWar(o, k) && natAvg[o] > bv + 0.05 && best[o]) { bv = natAvg[o]; bk = o; } }
        if (bk) dest = best[bk].p;
      }
      if (dest < 0) continue;
      x.n -= mv; addPopTo(dest, x.t, x.c, mv);
      flows[p + '>' + dest] = (flows[p + '>' + dest] || 0) + mv;
    }
  }
  G.migr = Object.keys(flows).map(key => { const [a, b] = key.split('>').map(Number); return [a, b, flows[key]]; });
  // 9. manpower, rebels, construction, treasury
  for (const k of CKEYS) { if (!G.c[k].alive) continue; applyMenDraw(k); }
  spawnRebels(occ);
  for (const k of CKEYS) {
    const c = G.c[k]; if (!c.alive) continue;
    c.mpPrev = c.mp; c.mp = soldierCount(k); c.mpMax = c.mp; c.mpInc = Math.round(c.mp - (c.mpPrev || c.mp));
    for (const b of c.builds) b.days -= 30;
    for (const b of c.builds.filter(b => b.days <= 0)) {
      if (G.owner[b.p] !== k) continue;
      const ex = G.fac[b.p].find(f => f.type === b.type);
      if (ex) ex.lvl++; else G.fac[b.p].push({ type: b.type, lvl: 1, stock: {}, profit: 0, staffed: 0 });
      if (k === G.player) log(`A ${FACTORIES[b.type].name.toLowerCase()} in ${PROV[b.p].name} has opened.`, 'good');
    }
    c.builds = c.builds.filter(b => b.days > 0);
    c.gold += c.inc - c.upk;
    const gh = c.goldHist || (c.goldHist = []); gh.push(Math.round(c.gold)); if (gh.length > 48) gh.shift();
  }
  revertRebelLand();
  if (onChange) onChange('econ');
}
function needsSat(x) {
  if (!x.want) return;
  x.L = x.want.life > 0 ? clamp(x.got.life / x.want.life, 0, 1) : 1;
  x.E = x.want.everyday > 0 ? clamp(x.got.everyday / x.want.everyday, 0, 1) : 1;
  x.X = x.want.luxury > 0 ? clamp(x.got.luxury / x.want.luxury, 0, 1) : 1;
  delete x.orders;
}

