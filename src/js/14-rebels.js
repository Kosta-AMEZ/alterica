// ======================= REBELS =======================
function spawnRebels(occ) {
  const by = {};
  for (let p = 0; p < NP; p++) {
    if (occ[p] > 0.5) continue;
    let mil = 0, tot = 0; for (const x of G.pops[p]) { tot += x.n; if (x.mil > 6) mil += x.n; }
    if (mil < 20000 || mil / Math.max(1, tot) < 0.25 || hashP(p, G.hour) > 0.25) continue;
    const k = G.owner[p], n = Math.min(4, Math.max(1, Math.round(mil / 20000)));
    let left = n * 1000;
    for (const x of G.pops[p]) if (x.mil > 6) { const t = Math.min(x.n, left); x.n -= t; left -= t; x.mil = 4; }
    if (!G.rebActive) { G.rebActive = true; rebuildDiplo(); }
    for (let i = 0; i < n; i++) { const d = spawnDot('REB', PROV[p].cx, PROV[p].cy, 100); d.vs = k; }
    log(`Revolt in ${PROV[p].name}! ${n} rebel arm${n > 1 ? 'ies rise' : 'y rises'} against ${cname(k)}.`, 'war', [k]);
    (by[k] = by[k] || { ps: [], n: 0 }).ps.push(p); by[k].n += n;
  }
  for (const k in by) if (by[k].n >= 3 || k === G.player) news({ kind: 'revolt', p: by[k].ps[0], ps: by[k].ps, k, n: by[k].n });
}
function revertRebelLand() {
  ctrlBulkChanged();
  const has = new Uint8Array(NP);
  for (const d of G.dots) if (d.oi === RI) { const p = cellProv[cellOf(d.x, d.y)]; if (p >= 0) { has[p] = 1; for (const e of NEI[p]) has[e.to] = 1; } }
  for (let c = 0; c < NC; c++) { if (CTRL[c] - 1 !== RI) continue; const p = cellProv[c]; if (p >= 0 && !has[p]) { CTRL[c] = OWNI[p] + 1; ctrlDirty.push(c); } }
  refreshCities();
}
function rebelsDaily() {
  const day = G.hour / 24;
  if (day % 2) return;
  for (const d of G.dots) {
    if (d.oi !== RI || d.path.length) continue;
    // march on the nearest city of the nation they rose against
    let best = -1, bd = 1e9;
    CITIES.forEach((ct, i) => { if (CITYCTRL[i] === RI) return; if (d.vs && G.owner[ct.p] !== d.vs) return; const q = Math.hypot(ct.x - d.x, ct.y - d.y); if (q < bd) { bd = q; best = i; } });
    if (best >= 0) orderDot(d, CITIES[best].x + (rnd() - 0.5) * 6, CITIES[best].y + (rnd() - 0.5) * 6, 30000);
  }
}

// rebels holding a capital force the government to give in
function rebelConcessions() {
  if (!G.rebActive) return;
  for (const k of CKEYS) {
    const c = G.c[k]; if (!c.alive) continue;
    const ci = CITIES.findIndex(ct => ct.p === c.capital);
    if (ci < 0 || CITYCTRL[ci] !== RI) continue;
    for (let p = 0; p < NP; p++) if (G.owner[p] === k) for (const x of G.pops[p]) x.mil = Math.max(0, x.mil - 4);
    c.tax.poor = Math.min(c.tax.poor, 0.15); c.tax.middle = Math.min(c.tax.middle, 0.15); c.tax.tariff = Math.min(c.tax.tariff, 0.05);
    c.gold = Math.max(0, c.gold * 0.5);
    for (const d of G.dots.slice()) if (d.oi === RI && d.vs === k) { const i = G.dots.indexOf(d); G.dots.splice(i, 1); addPopTo(c.capital, 'soldier', k, d.hp * 10); }
    revertRebelLand(); recountOcc();
    log(`${cname(k)} has given in to the rebels: taxes are cut and the treasury is emptied to buy peace.`, 'war', [k]);
    news({ kind: 'concede', k });
  }
}

