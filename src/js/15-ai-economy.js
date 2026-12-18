// ======================= AI ECONOMY =======================
function aiEconomy(k) {
  const c = G.c[k], P = PERS[c.pers];
  // taxes: raise when poor, lower when the people are angry
  let mil = 0, n = 0; for (let p = 0; p < NP; p++) if (G.owner[p] === k) for (const x of G.pops[p]) { mil += x.mil * x.n; n += x.n; }
  mil = n ? mil / n : 0;
  const t = c.tax;
  const target = clamp(0.24 + (c.gold < 50 ? 0.1 : 0) - (c.gold > 600 ? 0.06 : 0) - (c.gold > 1200 ? 0.06 : 0) - (mil > 4 ? 0.08 : 0) - (mil > 2 ? 0.04 : 0) + (enemiesOf(k).length ? 0.05 : 0), 0.08, 0.45);
  t.poor += clamp(target - t.poor, -0.03, 0.03); t.middle += clamp(target - t.middle, -0.03, 0.03);
  t.tariff = clamp(0.1 + P.aggr * 0.05, 0, 0.3); t.church = mil > 3 ? 0.8 : 0.5;
  t.army = c.gold < 0 ? 0.5 : c.gold < 40 && !enemiesOf(k).length ? 0.7 : 1;
  // build a factory when rich and at peace
  if (c.gold > 300 + 150 * c.builds.length && c.builds.length < 3) {
    const Pr = G.market.price;
    let bestF = null, bv = -1e9;
    for (const f of FK) { const F = FACTORIES[f]; let inp = 0; for (const g in F.inp) inp += F.inp[g] * Pr[g]; const v = (F.outN * Pr[F.out] * (1 - FAC_WAGE) * Math.min(1, (G.market.demand[F.out] + 1) / (G.market.supply[F.out] + 1)) - inp) / F.cost; if (v > bv) { bv = v; bestF = f; } }
    let bp = -1, bpv = -1;
    for (const st of STATES) if (G.owner[st.p] === k) { const v = statePop(st.id, k) - stateJobs(st.id) * 3; if (v > bpv) { bpv = v; bp = st.p; } }
    if (bestF && bp >= 0 && bv > (c.gold > 900 ? -0.05 : 0)) buildFactory(k, bp, bestF);
  }
}

'use strict';
