// ======================= AI =======================
function aiCountries() { return CKEYS.filter(k => G.c[k].alive && k !== G.player); }

let BPAIRS = new Int32Array(0), BPN = 0;
let BP_VER = -1;
function scanBorders() {
  if (BP_VER === CTRL_VER) return;
  BP_VER = CTRL_VER;
  const out = [];
  for (let y = 0; y < GH; y++) for (let x = 0; x < GW; x++) {
    const c = y * GW + x; if (cellMove[c] <= 0) continue;
    const a = CTRL[c];
    if (x + 1 < GW) { const n = c + 1; if (cellMove[n] > 0 && CTRL[n] !== a) out.push(c, n); }
    if (y + 1 < GH) { const n = c + GW; if (cellMove[n] > 0 && CTRL[n] !== a) out.push(c, n); }
  }
  BPAIRS = Int32Array.from(out); BPN = out.length / 2;
}
function aiDaily() {
  scanBorders();
  const day = G.hour / 24;
  for (const k of aiCountries()) {
    const oi = CIDX[k];
    // weekly offensive decision
    if (day % 7 === oi % 7) {
      const P = PERS[G.c[k].pers];
      const en = enemiesOf(k);
      if (!en.length) G.c[k].off = false;
      else {
        let our = dotStrength(k), their = 0;
        for (const e of en) their += dotStrength(e);
        for (const a of CKEYS) if (a !== k && G.c[a].alive && sameSide(a, k) && enemiesOf(a).some(x => en.includes(x))) our += dotStrength(a) * 0.6;
        const ratio = our / Math.max(0.5, their);
        G.c[k].off = ratio >= P.off * (G.c[k].off ? 0.85 : 1);
      }
    }
    if (day % 3 === oi % 3) aiArmy(k);
  }
}
function aiArmy(k) {
  const oi = CIDX[k], mine = G.dots.filter(d => d.oi === oi);
  if (!mine.length) return;
  const atw = enemiesOf(k).length > 0 || rebelsAgainst(k) > 0;
  const own = citiesOf(k, true);
  const nearestCity = d => { let b = -1, bd = 1e9; for (const ci of own) { const q = Math.hypot(CITIES[ci].x - d.x, CITIES[ci].y - d.y); if (q < bd) { bd = q; b = ci; } } return b; };
  // cycling: badly hurt armies go home to heal
  for (const d of mine) {
    if (!d.heal && d.hp < 30 && own.length) { d.heal = true; const ci = nearestCity(d); if (ci >= 0) orderDot(d, CITIES[ci].x + rnd() * 8 - 4, CITIES[ci].y + rnd() * 8 - 4, 40000); }
    else if (d.heal && d.hp > 85) d.heal = false;
  }
  const active = mine.filter(d => !d.heal);
  if (!active.length) return;
  // frontier points
  const pm = [], po = [];
  for (let i = 0; i < BPN; i++) {
    const a = BPAIRS[2 * i], b = BPAIRS[2 * i + 1], ca = CTRL[a] - 1, cb = CTRL[b] - 1;
    let m = -1, o = -1;
    const hostile = x => atw ? WARM[oi * NA + x] === 1 : (x !== oi && !FRM[oi * NA + x]);
    if (FRM[oi * NA + ca] && hostile(cb)) { m = a; o = b; } else if (FRM[oi * NA + cb] && hostile(ca)) { m = b; o = a; }
    if (m < 0) continue;
    if (!atw && CTRL[m] - 1 !== oi) continue;
    pm.push(m); po.push(o);
  }
  const cxy = c => [(c % GW) * CELL + CELL / 2, Math.floor(c / GW) * CELL + CELL / 2];
  if (!pm.length) {
    // nothing to guard: spread over own cities
    if (!own.length) return;
    active.forEach((d, i) => { const ct = CITIES[own[i % own.length]]; const tx = ct.x + (rnd() - 0.5) * 10, ty = ct.y + (rnd() - 0.5) * 10; if (!d.path.length && Math.hypot(d.x - tx, d.y - ty) > 12) orderDot(d, tx, ty, 25000); });
    return;
  }
  // fall back from losing fights
  for (const d of active) {
    if (!d.eng || d.hp > 60) continue;
    let us = 0, them = 0;
    near(d.x, d.y, 18, e => { if (e.oi === oi) us += e.hp / 100; else if (WARM[oi * NA + e.oi]) them += e.hp / 100; });
    if (them > us * 1.4) { const e = d.near; const L = Math.hypot(d.x - e.x, d.y - e.y) || 1; orderDot(d, d.x + (d.x - e.x) / L * 12, d.y + (d.y - e.y) / L * 12, 8000); d.hold = G.hour; }
  }
  // farthest point sampling (part of the army spreads out, the rest reinforces threatened spots)
  const N = Math.min(Math.max(1, Math.ceil(active.length * 0.6)), pm.length);
  const M = pm.length, dmin = new Float32Array(M).fill(1e18);
  const px = new Float32Array(M), py = new Float32Array(M);
  for (let i = 0; i < M; i++) { const [x, y] = cxy(pm[i]); px[i] = x; py[i] = y; }
  const cap = G.c[k].capital; let first = 0, bd = 1e18;
  for (let i = 0; i < M; i++) { const q = (px[i] - PROV[cap].cx) ** 2 + (py[i] - PROV[cap].cy) ** 2; if (q < bd) { bd = q; first = i; } }
  const picks = [first];
  for (let n = 1; n < N; n++) {
    const l = picks[picks.length - 1]; let bi = -1, bv = -1;
    for (let i = 0; i < M; i++) { const q = (px[i] - px[l]) ** 2 + (py[i] - py[l]) ** 2; if (q < dmin[i]) dmin[i] = q; if (dmin[i] > bv) { bv = dmin[i]; bi = i; } }
    picks.push(bi);
  }
  // extra dots double up on the points nearest the enemy armies / cities
  const slots = picks.slice();
  const threat = picks.map(s => { let t = 0.15; near(px[s], py[s], 45, e => { if (atw ? WARM[oi * NA + e.oi] : (e.oi !== oi && !FRM[oi * NA + e.oi])) t += e.hp / 100; }); return t; });
  const tsum = threat.reduce((a, b) => a + b, 0), extra = active.length - slots.length;
  if (extra > 0) {
    const want = threat.map(t => t / tsum * extra), got = want.map(Math.floor);
    let left = extra - got.reduce((a, b) => a + b, 0);
    want.map((w, i) => [w - got[i], i]).sort((a, b) => b[0] - a[0]).forEach(([_, i]) => { if (left > 0) { got[i]++; left--; } });
    got.forEach((n, i) => { for (let j = 0; j < n; j++) slots.push(picks[i]); });
  }
  // greedy assignment: each slot gets the nearest free dot
  const free = active.slice(), assign = [];
  for (const s of slots) {
    let bi = -1, bq = 1e18;
    for (let i = 0; i < free.length; i++) { const q = (free[i].x - px[s]) ** 2 + (free[i].y - py[s]) ** 2; if (q < bq) { bq = q; bi = i; } }
    assign.push([free[bi], s]); free.splice(bi, 1);
  }
  const off = atw && G.c[k].off;
  for (const [d, s] of assign) {
    if (d.hold && G.hour - d.hold < 48) continue;
    const [ox, oy] = cxy(po[s]);
    let ux = px[s] - ox, uy = py[s] - oy; const L = Math.hypot(ux, uy) || 1; ux /= L; uy /= L;
    let tx = px[s] + ux * 3 + (rnd() - 0.5) * 5, ty = py[s] + uy * 3 + (rnd() - 0.5) * 5;
    if (off) {
      let us = 0, them = 0;
      near(px[s], py[s], 28, e => { if (e.oi === oi) us += e.hp / 100; });
      near(ox, oy, 36, e => { if (WARM[oi * NA + e.oi]) them += e.hp / 100; });
      if (them === 0 || us >= them * 1.25) {
        // push into enemy land, leaning toward the nearest enemy city
        let bx = -ux, by = -uy, bc = 1e9;
        CITIES.forEach((ct, i) => { const x = CITYCTRL[i]; if (x < 0 || !WARM[oi * NA + x]) return; const q = Math.hypot(ct.x - ox, ct.y - oy); if (q < bc && q < 110) { bc = q; bx = (ct.x - ox) / q; by = (ct.y - oy) / q; } });
        const step = Math.min(22, bc < 1e9 ? bc : 22);
        tx = ox + bx * step; ty = oy + by * step;
      }
    }
    if (d.path.length && Math.hypot(d.tx - tx, d.ty - ty) < 12) continue;
    if (!d.path.length && Math.hypot(d.x - tx, d.y - ty) < 7) continue;
    if (d.fail && G.hour - d.fail < 24 * 6 && Math.hypot(d.ftx - tx, d.fty - ty) < 16) continue;
    if (!orderDot(d, tx, ty, 25000)) { d.fail = G.hour; d.ftx = tx; d.fty = ty; }
  }
}

function aiMonthly() {
  const nb = countryNeighbours();
  for (const k of aiCountries()) {
    if (!G.c[k].alive) continue;
    aiEconomy(k);
    aiRecruit(k);
    aiDiplomacy(k, nb);
    aiWar(k, nb);
    aiPeace(k);
  }
}

function aiRecruit(k) {
  const c = G.c[k], P = PERS[c.pers];
  const atwar = enemiesOf(k).length > 0 || rebelsAgainst(k) > 0, UC = armyCost(k);
  const share = Math.min(0.95, P.army + (atwar ? 0.15 : 0));
  const reserve = atwar ? 5 : 25;
  const income = Math.max(c.inc, 3);
  let up = 0; for (const d of G.dots) if (d.o === k) up += UC;
  if (c.gold < 0) {
    const mine = G.dots.filter(d => d.o === k && !d.eng).sort((a, b) => a.hp - b.hp);
    c.queue = [];
    while (mine.length && up > income * 0.85) { const d = mine.shift(); up -= UC; G.dots.splice(G.dots.indexOf(d), 1); useMen(k, -Math.round(d.hp * 10)); }
    return;
  }
  up += c.queue.length * UC;
  const own = citiesOf(k, true); if (!own.length) return;
  for (let guard = 0; guard < 8; guard++) {
    if (c.queue.length >= (atwar ? 6 : 3) + Math.floor(Math.max(0, c.gold) / 200)) break;
    if (up + UC > income * share + Math.max(0, c.gold - 120) / 60) break;
    if (c.gold < DOT.cost + reserve || c.mp < DOT.men * (atwar ? 1 : 1.5)) break;
    recruit(k, own[Math.floor(rnd() * own.length)]); up += UC;
  }
}

function aiDiplomacy(k, nb) {
  const c = G.c[k], P = PERS[c.pers];
  const myStr = dotStrength(k);
  // pick relationship targets: neighbours of our strongest threat, or strong neighbours we fear
  const threats = [...nb[k]].filter(x => G.c[x].alive && !isAlly(k, x)).sort((a, b) => dotStrength(b) - dotStrength(a));
  const scores = [];
  for (const x of CKEYS) {
    if (x === k || !G.c[x].alive || atWar(k, x)) continue;
    let s = rel(k, x) * 0.5 + rel(x, k) * 0.3;
    if (threats.length && threats[0] !== x && nb[x].has(threats[0])) s += 25; // common threat
    if (nb[k].has(x) && P.aggr > 0.5) s -= 15;
    if (isAlly(k, x)) s += 30;
    scores.push([s, x]);
  }
  scores.sort((a, b) => b[0] - a[0]);
  c.improve = scores.slice(0, P.ally > 0.4 ? 2 : 1).filter(([s, x]) => rel(x, k) < 100 && s > -40).map(([s, x]) => x);
  // alliances
  if (alliesOf(k).length < 2 && rnd() < P.ally * 0.35) {
    for (const [s, x] of scores) {
      if (isAlly(k, x) || s < 20 || rel(x, k) < 25) continue;
      if (x === G.player) { if (!G.c[k].lastAsk || G.hour - G.c[k].lastAsk > H_YEAR) { G.c[k].lastAsk = G.hour; popup({ type: 'alliance', from: k }); } break; }
      if (G.c[x].alive && aiAcceptAlliance(x, k)) { makeAlliance(k, x); break; }
    }
  }
  // break alliances with disliked countries
  for (const a of alliesOf(k)) if (rel(k, a) < -20 && !sameSideWar(k, a)) breakAlliance(k, a);
  // NAPs with feared neighbours
  if (P.aggr < 0.6 && rnd() < 0.3) {
    for (const x of threats) {
      if (hasNap(k, x) || atWar(k, x) || dotStrength(x) < myStr * 1.3) continue;
      if (x === G.player) { if (!G.c[k].lastNap || G.hour - G.c[k].lastNap > H_YEAR) { G.c[k].lastNap = G.hour; popup({ type: 'nap', from: k }); } break; }
      if (aiAcceptNap(x, k)) { makeNap(k, x); break; }
    }
  }
}
function sameSideWar(a, b) { return G.wars.some(w => (w.att.includes(a) && w.att.includes(b)) || (w.def.includes(a) && w.def.includes(b))); }

function aiWar(k, nb) {
  const c = G.c[k], P = PERS[c.pers];
  if (G.hour < H_YEAR) return; // grace period
  const wars = warsOf(k).length;
  if (wars > (P.aggr > 0.8 ? 1 : 0)) return;
  if (c.lastPeace && G.hour - c.lastPeace < H_YEAR * 1.5) return;
  if (rnd() > P.aggr * 0.18) return;
  const calm = Math.max(0.7, 1 - (G.hour - (c.lastPeace || 0)) / H_YEAR * 0.04);
  const my = dotStrength(k);
  let best = null, bestR = 0;
  for (const x of nb[k]) {
    if (!G.c[x].alive || canDeclareWar(k, x)) continue;
    if (rel(k, x) > 40) continue;
    let mine = my, theirs = dotStrength(x);
    for (const a of alliesOf(x)) if (a !== k && !isAlly(a, k)) theirs += dotStrength(a) * 0.8;
    for (const a of alliesOf(k)) if (a !== x && !isAlly(a, x)) mine += dotStrength(a) * 0.4;
    theirs += enemiesOf(x).length ? -theirs * 0.3 : 0; // they're busy elsewhere
    const r = mine / Math.max(1, theirs) - rel(k, x) / 200;
    if (r > bestR) { bestR = r; best = x; }
  }
  if (best && bestR >= P.ratio * calm) declareWar(k, best);
}

function aiPeace(k) {
  for (const w of warsOf(k)) {
    const my = sideOf(w, k), other = my === 'att' ? w.def : w.att;
    const months = (G.hour - w.start) / 720;
    if (months < 3) continue;
    const opps = other.slice().sort((a, b) => (b === w.la || b === w.ld) - (a === w.la || a === w.ld));
    for (const o of opps) {
      const key = k + '>' + o + w.id;
      if (G.peaceCD[key] && G.hour - G.peaceCD[key] < 720 * 3) continue;
      const ws = warScore(k, o);
      let xGets = [], rGets = [], kind = null;
      if (ws >= 20 || (ws >= 8 && months > 18)) {
        const cand = provsOf(o).map(p => [p, provHeldBy(p, k)]).filter(x => x[1] > 0.3).sort((a, b) => b[1] - a[1] || provPop(b[0]) - provPop(a[0]));
        const all = provsOf(o).length;
        const cap = dotCount(o) === 0 && cand.length === all ? 102 : Math.min(ws + 2, 60);
        let cost = 0; const taken = new Set(); let ch = true;
        while (ch) { ch = false; for (const [p] of cand) { if (taken.has(p) || !reachableBy(k, p, taken)) continue; const pc = provCost(o, p, k); if (cost + pc <= cap) { taken.add(p); xGets.push(p); cost += pc; ch = true; } } }
        kind = xGets.length ? 'demand' : (months > 24 ? 'white' : null);
      } else if (ws <= -30 || (ws < -10 && months > 24)) {
        const lost = provsOf(k).map(p => [p, provHeldBy(p, o)]).filter(x => x[1] > 0.3).sort((a, b) => b[1] - a[1]);
        let cost = 0; const taken = new Set(); let ch = true;
        while (ch) { ch = false; for (const [p] of lost) { if (taken.has(p) || !reachableBy(o, p, taken)) continue; const pc = provCost(k, p, o); if (cost + pc <= -ws) { taken.add(p); rGets.push(p); cost += pc; ch = true; } } }
        if (provsOf(k).length === rGets.length) rGets.pop();
        kind = rGets.length ? 'cede' : (months > 30 ? 'white' : null);
      } else if (months > 30 && Math.abs(ws) < 12) kind = 'white';
      if (!kind) continue;
      G.peaceCD[key] = G.hour;
      if (o === G.player) { popup({ type: 'peace', from: k, war: w.id, xGets, rGets }); return; }
      const acc = peaceAcceptance(o, k, xGets, rGets);
      if (acc.ok) { concludePeace(k, o, xGets, rGets); return; }
    }
  }
}

'use strict';
