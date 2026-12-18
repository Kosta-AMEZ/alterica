// ======================= SIMULATION =======================
const HB = 16, HBW = Math.ceil(MW / HB), HBH = Math.ceil(MH / HB);
const HASH = Array.from({ length: HBW * HBH }, () => []);
const _usedB = [];
function buildHash() {
  for (const i of _usedB) HASH[i].length = 0; _usedB.length = 0;
  for (const d of G.dots) { const i = clamp(Math.floor(d.y / HB), 0, HBH - 1) * HBW + clamp(Math.floor(d.x / HB), 0, HBW - 1); if (!HASH[i].length) _usedB.push(i); HASH[i].push(d); }
}
function near(x, y, r, fn) {
  const x0 = Math.max(0, Math.floor((x - r) / HB)), x1 = Math.min(HBW - 1, Math.floor((x + r) / HB));
  const y0 = Math.max(0, Math.floor((y - r) / HB)), y1 = Math.min(HBH - 1, Math.floor((y + r) / HB));
  for (let by = y0; by <= y1; by++) for (let bx = x0; bx <= x1; bx++) for (const d of HASH[by * HBW + bx]) fn(d);
}
function combat() {
  const C2 = DOT.contact * DOT.contact;
  for (const d of G.dots) { d.eng = false; d.near = null; d.din = 0; let bd = C2;
    near(d.x, d.y, DOT.contact, e => { if (e.oi === d.oi || !WARM[d.oi * NA + e.oi]) return; const q = (e.x - d.x) ** 2 + (e.y - d.y) ** 2; if (q <= bd) { bd = q; d.near = e; } });
    if (d.near) d.eng = true;
  }
  for (const d of G.dots) {
    const e = d.near; if (!e) continue;
    let m = DOT.dmg * (0.5 + 0.5 * d.hp / 100) * armyEff(d.o);
    const dc = cellOf(d.x, d.y), ec = cellOf(e.x, e.y);
    if (cellRiver[dc]) m *= 0.75;
    let df = cellDef[ec];
    const ex = CTRL[ec] - 1; if (ex >= 0 && FRM[e.oi * NA + ex]) df *= 1.25;
    const cz = cityZone[ec]; if (cz >= 0 && CITYCTRL[cz] >= 0 && FRM[e.oi * NA + CITYCTRL[cz]]) df *= 1.3;
    e.din += m / df; e.lastHit = d.o;
  }
  for (const d of G.dots.slice()) {
    if (!d.din) continue;
    const dmg = Math.min(Math.max(0, d.hp), d.din * (0.85 + rnd() * 0.3));
    d.hp -= dmg;
    recordLoss(d, d.lastHit, dmg * DOT.men / 100);
    if (d.hp <= 0) killDot(d, d.lastHit);
  }
}
// ---- battles & casualties: fighting in one province is one battle until a week passes without fighting there ----
const BATTLE_GAP = 7 * 24;
function recordLoss(d, by, men) {
  if (!by || d.o === 'REB' || by === 'REB') return;
  const w = warBetween(by, d.o); if (!w) return;
  (w.cas = w.cas || {})[d.o] = (w.cas[d.o] || 0) + men;
  const p = cellProv[cellOf(d.x, d.y)]; if (p < 0) return;
  const bs = w.battles || (w.battles = []);
  let b = null; for (let i = bs.length - 1; i >= 0 && i >= bs.length - 30; i--) if (bs[i].p === p && !bs[i].end) { b = bs[i]; break; }
  if (!b) { b = { p, start: G.hour, last: G.hour, loss: {}, killed: {}, side: {} }; bs.push(b); if (bs.length > 60) bs.shift(); }
  b.last = G.hour;
  b.loss[d.o] = (b.loss[d.o] || 0) + men;
  const sa = sideOf(w, d.o), sb = sideOf(w, by);
  b.side[d.o] = sa; b.side[by] = sb;
}
function battleKill(d, by) {
  const w = by && warBetween(by, d.o); if (!w) return;
  (w.killed = w.killed || {})[d.o] = (w.killed[d.o] || 0) + 1;
  const p = cellProv[cellOf(d.x, d.y)];
  const b = (w.battles || []).slice().reverse().find(x => x.p === p && !x.end);
  if (b) b.killed[d.o] = (b.killed[d.o] || 0) + 1;
}
function battlesDaily() {
  for (const w of G.wars) {
    for (const b of w.battles || []) {
      if (b.end || G.hour - b.last < BATTLE_GAP) continue;
      b.end = b.last;
      let la = 0, ld = 0; for (const k in b.loss) { if (b.side[k] === 'att') la += b.loss[k]; else ld += b.loss[k]; }
      // the side that bled less won; if even, whoever holds the province's ground
      let win = la < ld * 0.9 ? 'att' : ld < la * 0.9 ? 'def' : null;
      if (!win) { const h = provHeldBy(b.p, w.la); win = h >= 0.5 ? 'att' : 'def'; }
      b.win = win;
    }
    // war score history, once a week
    if ((G.hour / 24) % 7 === 0) { const h = w.hist || (w.hist = []); h.push(warScore(w.la, w.ld)); if (h.length > 160) h.shift(); }
  }
}
function killDot(d, by) {
  const i = G.dots.indexOf(d); if (i >= 0) G.dots.splice(i, 1);
  if (by) { battleKill(d, by); const kk = by + '>' + d.o; G.kills[kk] = (G.kills[kk] || 0) + 1; }
  if (onChange) onChange('dot', d);
}
function moveDots() {
  const R2 = (DOT.R * 1.8) ** 2;
  for (const d of G.dots) {
    if (!d.path.length) continue;
    const [wx, wy] = d.path[0];
    const dx = wx - d.x, dy = wy - d.y, dist = Math.hypot(dx, dy);
    const c0 = cellOf(d.x, d.y);
    let sp = DOT.speed * Math.max(0.25, cellMove[c0] || 0.25);
    if (d.eng) { const e = d.near; sp *= (dx * (e.x - d.x) + dy * (e.y - d.y)) > 0 ? 0.06 : 0.75; }
    let nx, ny;
    if (dist <= sp) { nx = wx; ny = wy; } else { nx = d.x + dx / dist * sp; ny = d.y + dy / dist * sp; }
    if (!canEnterCell(d.oi, cellOf(nx, ny))) {
      // blocked (border changed or a corner was clipped): recalculate the route a few times before giving up
      if ((d.rp || 0) < 3) { const rp = (d.rp || 0) + 1; if (!orderDot(d, d.tx, d.ty, 60000)) d.path = []; d.rp = rp; } else d.path = [];
      continue;
    }
    // don't walk through enemies
    let blocked = false;
    near(nx, ny, 8, e => { if (!blocked && e.oi !== d.oi && WARM[d.oi * NA + e.oi] && (e.x - nx) ** 2 + (e.y - ny) ** 2 < R2 && (e.x - nx) ** 2 + (e.y - ny) ** 2 < (e.x - d.x) ** 2 + (e.y - d.y) ** 2) blocked = true; });
    if (blocked) continue;
    d.x = nx; d.y = ny;
    if (dist <= sp) { d.path.shift(); if (!d.path.length) d.rp = 0; }
    // stuck detection: no real progress for two days while not fighting -> new route
    if (G.hour - (d.st || 0) >= 48) {
      if (Math.hypot(d.x - (d.sx || 0), d.y - (d.sy || 0)) < 2 && !d.eng && d.path.length) { const rp = d.rp || 0; if (rp < 3) { orderDot(d, d.tx, d.ty, 60000); d.rp = rp + 1; } else d.path = []; }
      d.sx = d.x; d.sy = d.y; d.st = G.hour;
    }
  }
  // separation between friendly dots
  const SEP = DOT.R * 2.1;
  for (const d of G.dots) {
    near(d.x, d.y, SEP, e => {
      if (e === d || e.oi !== d.oi) return;
      const dx = d.x - e.x, dy = d.y - e.y, q = Math.hypot(dx, dy);
      if (q >= SEP) return;
      const push = (SEP - q) * 0.25, ux = q > 0.01 ? dx / q : rnd() - 0.5, uy = q > 0.01 ? dy / q : rnd() - 0.5;
      const nx = d.x + ux * push, ny = d.y + uy * push;
      if (canEnterCell(d.oi, cellOf(nx, ny))) { d.x = nx; d.y = ny; }
    });
  }
}
function paint() {
  for (const d of G.dots) {
    if (d.eng) continue;
    const gx = Math.floor(d.x / CELL), gy = Math.floor(d.y / CELL);
    for (let dy = -1; dy <= 1; dy++) for (let dx = -1; dx <= 1; dx++) {
      if (dx * dx + dy * dy > 1) continue;
      const x = gx + dx, y = gy + dy; if (x < 0 || y < 0 || x >= GW || y >= GH) continue;
      const c = y * GW + x, p = cellProv[c]; if (p < 0) continue;
      const cur = CTRL[c] - 1; if (cur === d.oi) continue;
      if (!WARM[d.oi * NA + cur]) continue;
      const own = OWNI[p];
      if (cityAt[c] >= 0) { let held = false; const ct = CITIES[cityAt[c]]; near(ct.x, ct.y, 12, e => { if (WARM[d.oi * NA + e.oi]) held = true; }); if (held) continue; }
      setCtrl(c, (own !== d.oi && FRM[d.oi * NA + own]) ? own : d.oi);
    }
  }
}
function healAttr() {
  for (const d of G.dots.slice()) {
    if (d.eng || d.oi === RI) continue;
    const c = cellOf(d.x, d.y), x = CTRL[c] - 1;
    const sup = SUP[d.oi] ? SUP[d.oi][c] : 1;
    if (!sup) { d.hp -= DOT.attr; if (d.hp <= 0) { killDot(d, null); if (d.o === G.player) log('A cut-off army has starved and dissolved.', 'bad'); } }
    else if (x >= 0 && FRM[d.oi * NA + x] && d.hp < 100) {
      const c = G.c[d.o], amt = Math.min(100 - d.hp, DOT.heal * (d.path.length ? 0.4 : 1) * armySpend(d.o)), men = amt * DOT.men / 100;
      if (c.mp >= men) { d.hp += amt; useMen(d.o, men); }
    }
  }
}

// supply & encirclement
const _supPool = {}; let _supQ = null;
function computeSupply() {
  SUP = {};
  const q = _supQ || (_supQ = new Int32Array(NC));
  for (let oi = 0; oi < NCT; oi++) {
    let war = false; for (let j = 0; j < NA; j++) if (WARM[oi * NA + j]) { war = true; break; }
    if (!war || !G.c[CKEYS[oi]].alive) continue;
    const sup = (_supPool[oi] = _supPool[oi] || new Uint8Array(NC)); sup.fill(0); let qh = 0, qt = 0;
    CITIES.forEach((ct, i) => { const x = CTRL[ct.cell] - 1; if (x >= 0 && FRM[oi * NA + x]) { sup[ct.cell] = 1; q[qt++] = ct.cell; } });
    while (qh < qt) {
      const c = q[qh++], x = c % GW;
      const nb = [x > 0 ? c - 1 : -1, x < GW - 1 ? c + 1 : -1, c - GW, c + GW];
      for (const n of nb) {
        if (n < 0 || n >= NC || sup[n] || cellProv[n] < 0) continue;
        const k = CTRL[n] - 1; if (k < 0 || !FRM[oi * NA + k]) continue;
        sup[n] = 1; q[qt++] = n;
      }
    }
    SUP[oi] = sup;
  }
}
let _pkMark = null, _pkSeen = null, _pkQ = null, _pkGen = 0;
function collapsePockets() {
  if (!_pkMark) { _pkMark = new Uint32Array(NC); _pkSeen = new Uint32Array(NC); _pkQ = new Int32Array(NC); }
  const gen = ++_pkGen;
  for (const d of G.dots) _pkMark[cellOf(d.x, d.y)] = gen;
  const border = new Int32Array(NA);
  for (const key in SUP) {
    const oi = +key, sup = SUP[oi], own = oi + 1;
    for (let s = 0; s < NC; s++) {
      if (CTRL[s] !== own || sup[s] || _pkSeen[s] === gen * 16 + oi) continue;
      const tag = gen * 16 + oi;
      let qh = 0, qt = 0; _pkQ[qt++] = s; _pkSeen[s] = tag; let hasDot = false; border.fill(0);
      while (qh < qt) {
        const c = _pkQ[qh++], x = c % GW;
        if (_pkMark[c] === gen && !hasDot) { for (const d of HASH_AT(c)) if (d.oi === oi || FRM[oi * NA + d.oi]) hasDot = true; }
        for (let k = 0; k < 4; k++) {
          const n = k === 0 ? (x > 0 ? c - 1 : -1) : k === 1 ? (x < GW - 1 ? c + 1 : -1) : k === 2 ? c - GW : c + GW;
          if (n < 0 || n >= NC || cellProv[n] < 0) continue;
          const kk = CTRL[n] - 1;
          if (kk === oi) { if (_pkSeen[n] !== tag && !sup[n]) { _pkSeen[n] = tag; _pkQ[qt++] = n; } }
          else if (kk >= 0 && WARM[oi * NA + kk]) border[kk]++;
        }
      }
      if (hasDot || qt > 700) continue;
      let best = -1, bn = 0; for (let k = 0; k < NA; k++) if (border[k] > bn) { bn = border[k]; best = k; }
      if (best < 0) continue;
      for (let i = 0; i < qt; i++) { const cc = _pkQ[i], ow = OWNI[cellProv[cc]]; setCtrl(cc, (ow !== best && FRM[best * NA + ow]) ? ow : best); }
    }
  }
}
function HASH_AT(c) { const x = (c % GW) * CELL, y = Math.floor(c / GW) * CELL; const r = []; near(x + CELL / 2, y + CELL / 2, CELL, d => { if (cellOf(d.x, d.y) === c) r.push(d); }); return r; }

function recountOcc() {
  if (!OCC_FULL) return;
  OCC_FULL = false;
  OCC.fill(0); OWNCELLS.fill(0);
  for (let c = 0; c < NC; c++) { const p = cellProv[c]; if (p < 0) continue; const o = OWNI[p], x = CTRL[c] - 1; OWNCELLS[o]++; if (x !== o && x >= 0) OCC[x * NA + o]++; }
}

