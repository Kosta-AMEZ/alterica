// ======================= DIPLOMACY =======================
function canDeclareWar(a, b) {
  if (a === b || !G.c[a].alive || !G.c[b].alive) return 'Invalid target';
  if (atWar(a, b)) return 'Already at war';
  if (isAlly(a, b)) return 'You are allied (break the alliance first)';
  if (hasNap(a, b)) return 'Non-aggression pact in force (cancel it first)';
  if (truceUntil(a, b)) return 'Truce until ' + dateStr(truceUntil(a, b), true);
  if (sameSide(a, b)) return 'Fighting on the same side in a war';
  return null;
}
function declareWar(a, b) {
  if (canDeclareWar(a, b)) return false;
  const w = { id: G.nextId++, la: a, ld: b, att: [a], def: [b], start: G.hour, name: `${cname(a)}–${cname(b)} War` };
  G.wars.push(w);
  addRel(b, a, -80);
  for (const k of CKEYS) if (k !== a && k !== b) addRel(k, a, -8);
  rebuildDiplo();
  log(`${cname(a)} has declared war on ${cname(b)}!`, 'war', [a, b]);
  news({ kind: 'war', war: w.id, a, b });
  for (const x of alliesOf(b)) {
    if (x === a || w.att.includes(x) || w.def.includes(x)) continue;
    if (isAlly(x, a)) { log(`${cname(x)} is allied to both sides and stays neutral.`, 'info', [x]); continue; }
    if (x === G.player) { popup({ type: 'cta', from: b, war: w.id, side: 'def' }); continue; }
    if (rel(x, b) > -30 && !hasNap(x, a)) joinWar(w, x, 'def');
    else { breakAlliance(x, b, true); log(`${cname(x)} refused to honour its alliance with ${cname(b)}.`, 'info', [x, b]); }
  }
  for (const y of alliesOf(a)) {
    if (y === b || w.att.includes(y) || w.def.includes(y) || isAlly(y, b) || hasNap(y, b) || truceUntil(y, b)) continue;
    if (y === G.player) { popup({ type: 'cta', from: a, war: w.id, side: 'att' }); continue; }
    if (PERS[G.c[y].pers].aggr > 0.4 || rel(y, b) < 0) joinWar(w, y, 'att');
  }
  if (b === G.player) popup({ type: 'info', title: 'War!', text: `${cname(a)} has declared war on us!` });
  computeSupply();
  if (onChange) onChange('diplo');
  return true;
}
function joinWar(w, x, side) {
  if (!G.wars.includes(w) || w.att.includes(x) || w.def.includes(x)) return;
  w[side].push(x); rebuildDiplo(); computeSupply();
  log(`${cname(x)} joins the ${w.name} on the side of ${cname(side === 'att' ? w.la : w.ld)}.`, 'war', [x]);
  if (onChange) onChange('diplo');
}
function breakAlliance(a, b, silent) { delete G.ally[pk(a, b)]; addRel(b, a, -30); if (!silent) log(`${cname(a)} broke its alliance with ${cname(b)}.`, 'info', [a, b]); rebuildDiplo(); if (onChange) onChange('diplo'); }
function makeAlliance(a, b) { G.ally[pk(a, b)] = true; addRel(a, b, 10); addRel(b, a, 10); log(`${cname(a)} and ${cname(b)} have formed an alliance.`, 'good', [a, b]); rebuildDiplo(); if (onChange) onChange('diplo'); }
function makeNap(a, b) { G.nap[pk(a, b)] = true; addRel(a, b, 5); addRel(b, a, 5); log(`${cname(a)} and ${cname(b)} signed a non-aggression pact.`, 'info', [a, b]); if (onChange) onChange('diplo'); }
function cancelNap(a, b) { delete G.nap[pk(a, b)]; addRel(b, a, -25); log(`${cname(a)} cancelled its non-aggression pact with ${cname(b)}.`, 'info', [a, b]); if (onChange) onChange('diplo'); }
function aiAcceptAlliance(x, from) {
  if (atWar(x, from) || alliesOf(x).length >= 3) return false;
  for (const a of alliesOf(x)) if (atWar(a, from)) return false;
  return rel(x, from) >= 40 - PERS[G.c[x].pers].ally * 20;
}
function aiAcceptNap(x, from) { if (atWar(x, from)) return false; return rel(x, from) >= -10 && (PERS[G.c[x].pers].aggr < 0.8 || dotStrength(from) > dotStrength(x) * 1.3); }

// ----- war score & peace -----
function sideHolds(a, b) { // cells of b's land held by a's side (at war with b)
  const bi = CIDX[b]; let s = 0;
  for (let x = 0; x < NCT; x++) { const kx = ALL[x]; if ((kx === a || sameSide(kx, a)) && WARM[x * NA + bi]) s += OCC[x * NA + bi]; }
  return s;
}
function citiesHeld(a, b) { let n = 0, cap = 0; CITIES.forEach((ct, i) => { if (G.owner[ct.p] !== b) return; const x = CITYCTRL[i]; if (x < 0) return; const kx = ALL[x]; if ((kx === a || sameSide(kx, a)) && atWar(kx, b)) { n++; if (ct.cap) cap++; } }); return [n, cap]; }
// ---- war score: what you hold right now, worked out once a day ----
// occupation: each enemy province counts by its share of the enemy's people (holding all of it = 100);
// cities held add a bonus on top; won battles and destroyed armies add a little more.
const WS = { capital: 12, city: 4, battle: 1.5, kill: 0.5, battleCap: 20 };
function wsKey(a, b) { return a + '>' + b; }
function wsAdd() { } // (old ticker hook, no longer used)
function heldBy(x, a, b) { if (x < 0) return false; const kx = ALL[x]; return (kx === a || sameSide(kx, a)) && atWar(kx, b); }
function wsParts(a, b, held) {
  // held[p] = Int32Array of cells per controller in province p
  let occ = 0; const tot = Math.max(1, nationPop(b));
  for (let p = 0; p < NP; p++) {
    if (G.owner[p] !== b) continue;
    const H = held[p]; if (!H) continue;
    let n = 0, all = provCells[p].length || 1;
    for (let x = 0; x < NA; x++) if (H[x] && heldBy(x, a, b)) n += H[x];
    occ += provPop(p) / tot * (n / all) * 100;
  }
  let cities = 0, nc = 0, cap = 0;
  CITIES.forEach((ct, i) => { if (G.owner[ct.p] !== b || !heldBy(CITYCTRL[i], a, b)) return; const isCap = ct.p === G.c[b].capital; cities += isCap ? WS.capital : WS.city; nc++; if (isCap) cap++; });
  let battles = 0, won = 0, kills = 0;
  for (const w of G.wars) {
    const sa = sideOf(w, a), sb = sideOf(w, b); if (!sa || !sb || sa === sb) continue;
    for (const bt of w.battles || []) if (bt.end && bt.win === sa) won++;
    for (const k of sa === 'att' ? w.def : w.att) kills += (w.killed || {})[k] || 0;
  }
  battles = Math.min(WS.battleCap, won * WS.battle + kills * WS.kill);
  return { occ, cities, battles, nc, cap, won, kills, total: occ + cities + battles };
}
function computeWarScores() {
  const pairs = [];
  for (const w of G.wars) for (const a of w.att) for (const b of w.def) pairs.push([a, b], [b, a]);
  const C = {};
  if (pairs.length) {
    const held = new Array(NP);
    for (let c = 0; c < NC; c++) { const p = cellProv[c]; if (p < 0) continue; const x = CTRL[c] - 1; if (x < 0 || x === OWNI[p]) continue; (held[p] || (held[p] = new Int32Array(NA)))[x]++; }
    for (const [a, b] of pairs) if (G.c[a].alive && G.c[b].alive) C[wsKey(a, b)] = wsParts(a, b, held);
  }
  G.wsc = C;
}
function wsDaily() { computeWarScores(); }
function wsTrend() { return 0; }
function warScore(a, b) {
  const C = G.wsc || {}, x = C[wsKey(a, b)], y = C[wsKey(b, a)];
  return Math.round(clamp((x ? x.total : 0) - (y ? y.total : 0), -100, 100));
}
function provHeldBy(p, a) { // fraction of province p held by a's side
  const cells = provCells[p]; if (!cells.length) return 0; let n = 0;
  for (let i = 0; i < cells.length; i++) { const x = CTRL[cells[i]] - 1; if (x >= 0 && x !== OWNI[p]) { const kx = ALL[x]; if (kx === a || sameSide(kx, a)) n++; } }
  return n / cells.length;
}
// A province can only change hands if the gaining nation borders it (or borders another province
// it gains in the same treaty), or if both have a coastline so it can be reached by sea.
function hasCoast(k, extra) { for (let p = 0; p < NP; p++) if (PROV[p].coastal && (G.owner[p] === k || (extra && extra.has(p)))) return true; return false; }
function reachableBy(k, p, extra) {
  if (PROV[p].coastal && hasCoast(k, extra)) return true;
  for (const e of NEI[p]) if (G.owner[e.to] === k || (extra && extra.has(e.to))) return true;
  return false;
}
function validTransfers(k, list) {
  const ok = new Set(); let changed = true;
  while (changed) { changed = false; for (const p of list) if (!ok.has(p) && reachableBy(k, p, ok)) { ok.add(p); changed = true; } }
  return list.filter(p => ok.has(p));
}
function provCost(loser, p, gainer) {
  let c = Math.max(1, provPop(p) / Math.max(1, nationPop(loser)) * 100);
  if (gainer && provHeldBy(p, gainer) >= 0.5) c *= 0.6;
  return c;
}
function peaceAcceptance(r, x, xGets, rGets) {
  const loss = xGets.reduce((s, p) => s + provCost(r, p, x), 0);
  const gain = rGets.reduce((s, p) => s + provCost(x, p, r), 0) * 0.8;
  const w = warBetween(r, x);
  const months = w ? (G.hour - w.start) / 720 : 0;
  const bonus = PERS[G.c[r].pers].peace + (months > 24 ? 10 : 0) + (dotCount(r) === 0 ? 30 : 0);
  const sr = warScore(r, x);
  const need = sr > 0 ? sr * 0.5 : sr;
  const net = gain - loss;
  return { ok: net >= need - bonus / 2, net: Math.round(net), need: Math.round(need - bonus / 2), score: sr };
}
function concludePeace(a, b, xGets, rGets) {
  const w = warBetween(a, b); if (!w) return;
  xGets = validTransfers(a, xGets); rGets = validTransfers(b, rGets);
  for (const p of xGets) if (G.owner[p] === b) transferProv(p, a);
  for (const p of rGets) if (G.owner[p] === a) transferProv(p, b);
  const la = w.la === a || w.ld === a, lb = w.la === b || w.ld === b;
  if (la && lb) endWar(w); else removeFromWar(w, lb ? a : b);
  G.truce[pk(a, b)] = G.hour + H_YEAR * 5; G.c[a].lastPeace = G.hour; G.c[b].lastPeace = G.hour;
  const what = [];
  if (xGets.length) what.push(`${cname(a)} gains ${xGets.length > 6 ? xGets.length + ' provinces' : xGets.map(p => PROV[p].name).join(', ')}`);
  if (rGets.length) what.push(`${cname(b)} gains ${rGets.length > 6 ? rGets.length + ' provinces' : rGets.map(p => PROV[p].name).join(', ')}`);
  log(`Peace between ${cname(a)} and ${cname(b)}${what.length ? ': ' + what.join('; ') : ' (white peace)'}.`, 'peace', [a, b]);
  news({ kind: 'peace', a, b, xGets: xGets.slice(), rGets: rGets.slice(), months: Math.round((G.hour - w.start) / 720), war: w.name });
  G.c[a].lastPeaceWith = b; G.c[b].lastPeaceWith = a;
  afterPeace();
}
function transferProv(p, to) { G.owner[p] = to; OWNI[p] = CIDX[to]; ctrlBulkChanged(); markDirty(p); for (const e of NEI[p]) markDirty(e.to); }
function endWar(w) { G.wars = G.wars.filter(x => x !== w); rebuildDiplo(); }
function removeFromWar(w, k) {
  w.att = w.att.filter(x => x !== k); w.def = w.def.filter(x => x !== k);
  if (!w.att.length || !w.def.length) { endWar(w); return; }
  if (w.la === k) w.la = w.att[0]; if (w.ld === k) w.ld = w.def[0];
  rebuildDiplo();
}
function afterPeace() {
  rebuildDiplo(); ctrlBulkChanged();
  for (let c = 0; c < NC; c++) {
    const p = cellProv[c]; if (p < 0) continue;
    const o = OWNI[p], x = CTRL[c] - 1;
    if (x !== o && !WARM[x * NA + o]) { CTRL[c] = o + 1; ctrlDirty.push(c); }
  }
  refreshCities();
  for (const d of G.dots.slice()) {
    if (canEnterCell(d.oi, cellOf(d.x, d.y))) { if (d.path.length) { const [x, y] = d.path[d.path.length - 1]; if (!canEnterCell(d.oi, cellOf(x, y))) d.path = []; } continue; }
    const own = citiesOf(d.o, true);
    if (!own.length) { killDot(d, null); continue; }
    own.sort((i, j) => Math.hypot(CITIES[i].x - d.x, CITIES[i].y - d.y) - Math.hypot(CITIES[j].x - d.x, CITIES[j].y - d.y));
    d.x = CITIES[own[0]].x + rnd() * 4 - 2; d.y = CITIES[own[0]].y + rnd() * 4 - 2; d.path = [];
  }
  computeSupply(); recountOcc();
  checkEliminations();
  if (onChange) onChange('diplo');
}
function checkEliminations() {
  for (const k of CKEYS) {
    const c = G.c[k]; if (!c.alive) continue;
    const own = provsOf(k);
    if (!own.length) {
      c.alive = false; c.queue = []; c.improve = [];
      G.dots = G.dots.filter(d => d.o !== k);
      for (const w of G.wars.slice()) if (w.att.includes(k) || w.def.includes(k)) removeFromWar(w, k);
      for (const key of Object.keys(G.ally)) if (key.split('|').includes(k)) delete G.ally[key];
      for (const key of Object.keys(G.nap)) if (key.split('|').includes(k)) delete G.nap[key];
      for (const o of CKEYS) G.c[o].improve = G.c[o].improve.filter(t => t !== k);
      rebuildDiplo();
      log(`${cname(k)} has ceased to exist.`, 'war', [k]);
      news({ kind: 'fall', k, by: c.lastPeaceWith || null });
      if (k === G.player) popup({ type: 'gameover' });
      continue;
    }
    if (G.owner[c.capital] !== k) { own.sort((x, y) => (isCityProv(y) - isCityProv(x)) || provPop(y) - provPop(x)); c.capital = own[0]; markDirty(c.capital); }
  }
}
function popup(p) { if (onPopup) onPopup(p); }

