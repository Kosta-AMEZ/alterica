// ======================= HELPERS =======================
function provsOf(k) { const r = []; for (let i = 0; i < NP; i++) if (G.owner[i] === k) r.push(i); return r; }
function dotsOf(k) { return G.dots.filter(d => d.o === k); }
function dotCount(k) { let n = 0; for (const d of G.dots) if (d.o === k) n++; return n; }
function dotStrength(k) { let s = 0; for (const d of G.dots) if (d.o === k) s += d.hp / 100; return s; }
function isAlly(a, b) { return !!G.ally[pk(a, b)]; }
function hasNap(a, b) { return !!G.nap[pk(a, b)]; }
function truceUntil(a, b) { const t = G.truce[pk(a, b)]; return t && t > G.hour ? t : 0; }
function atWar(a, b) { if (a === 'REB' || b === 'REB') return a !== b && !!G.rebActive; return a !== b && WARSET.has(pk(a, b)); }
function sameSide(a, b) { return a === b || isAlly(a, b) || SIDESET.has(pk(a, b)); }
function friendly(a, b) { return sameSide(a, b) && !atWar(a, b); }
function alliesOf(k) { return CKEYS.filter(x => x !== k && G.c[x].alive && isAlly(k, x)); }
function enemiesOf(k) { return CKEYS.filter(x => G.c[x].alive && atWar(k, x)); }
function warsOf(k) { return G.wars.filter(w => w.att.includes(k) || w.def.includes(k)); }
function sideOf(w, k) { return w.att.includes(k) ? 'att' : w.def.includes(k) ? 'def' : null; }
function warBetween(a, b) { return G.wars.find(w => (w.att.includes(a) && w.def.includes(b)) || (w.def.includes(a) && w.att.includes(b))); }
function rel(a, b) { return G.rel[a][b] || 0; }
function addRel(a, b, v) { G.rel[a][b] = clamp((G.rel[a][b] || 0) + v, -200, 200); }
function citiesOf(k, controlled) { const r = []; CITIES.forEach((ct, i) => { if (controlled ? CITYCTRL[i] === CIDX[k] : G.owner[ct.p] === k) r.push(i); }); return r; }
function rebuildDiplo() {
  WARSET = new Set(); SIDESET = new Set();
  for (const w of G.wars) {
    for (const a of w.att) for (const b of w.def) WARSET.add(pk(a, b));
    for (const s of [w.att, w.def]) for (const a of s) for (const b of s) if (a !== b) SIDESET.add(pk(a, b));
  }
  for (let i = 0; i < NA; i++) for (let j = 0; j < NA; j++) {
    WARM[i * NA + j] = atWar(ALL[i], ALL[j]) ? 1 : 0;
    FRM[i * NA + j] = friendly(ALL[i], ALL[j]) ? 1 : 0;
  }
}
function countryNeighbours() {
  const r = {}; for (const k of CKEYS) r[k] = new Set();
  for (let i = 0; i < NP; i++) for (const e of NEI[i]) { const a = G.owner[i], b = G.owner[e.to]; if (a !== b) { r[a].add(b); r[b].add(a); } }
  return r;
}
function dateOf(h) { return new Date(START_DATE + h * 3600e3); }
function dateStr(h, short) { const d = dateOf(h); return short ? `${d.getUTCDate()} ${MONTHS[d.getUTCMonth()].slice(0, 3)} ${d.getUTCFullYear()}` : `${d.getUTCDate()} ${MONTHS[d.getUTCMonth()]} ${d.getUTCFullYear()}`; }
function log(text, type, keys) {
  const e = { h: G.hour, text, type: type || 'info', keys: keys || [] };
  G.log.push(e); if (G.log.length > 200) G.log.shift();
  if (onLog) onLog(e);
}
function markDirty(p) { dirty.add(p); }
function markAllDirty() { for (let i = 0; i < NP; i++) dirty.add(i); }
const canEnterCell = (oi, c) => { if (cellMove[c] <= 0) return false; const x = CTRL[c] - 1; return x >= 0 && (FRM[oi * NA + x] === 1 || WARM[oi * NA + x] === 1); };

// ---- tidy occupation: fill the ragged holes and slivers armies leave behind as they paint ----
const TIDY = [];
function tidyOccupation() {
  if (!TIDY.length) return;
  const seen = new Uint8Array(NC), list = [];
  for (const c of TIDY) { const x = c % GW, y = (c / GW) | 0; for (let dy = -2; dy <= 2; dy++) for (let dx = -2; dx <= 2; dx++) { const xx = x + dx, yy = y + dy; if (xx < 0 || yy < 0 || xx >= GW || yy >= GH) continue; const k = yy * GW + xx; if (!seen[k]) { seen[k] = 1; list.push(k); } } }
  TIDY.length = 0;
  const cnt = new Int32Array(NA), changes = [];
  for (const c of list) {
    const p = cellProv[c]; if (p < 0) continue;
    const x = CTRL[c] - 1, own = OWNI[p];
    if (x !== own && x !== RI && x >= 0 && !WARM[x * NA + own]) { changes.push(c, own); continue; } // stale occupation from a war that is over
    if (cityAt[c] >= 0) continue; // a city is held by whoever took it
    const cx = c % GW, cy = (c / GW) | 0; let land = 0; cnt.fill(0);
    for (let dy = -1; dy <= 1; dy++) for (let dx = -1; dx <= 1; dx++) {
      if (!dx && !dy) continue; const xx = cx + dx, yy = cy + dy; if (xx < 0 || yy < 0 || xx >= GW || yy >= GH) continue;
      const k = yy * GW + xx; if (cellProv[k] < 0) continue; const v = CTRL[k] - 1; if (v < 0) continue; cnt[v]++; land++;
    }
    let m = -1, mc = 0; for (let v = 0; v < NA; v++) if (cnt[v] > mc) { mc = cnt[v]; m = v; }
    if (m >= 0 && m !== x && land >= 3 && mc >= land - 1 && (m === own || m === RI || WARM[m * NA + own])) changes.push(c, m);
  }
  for (let i = 0; i < changes.length; i += 2) setCtrl(changes[i], changes[i + 1]);
  TIDY.length = 0;
}
function setCtrl(c, ni) {
  const old = CTRL[c] - 1; if (old === ni) return;
  CTRL[c] = ni + 1; ctrlDirty.push(c); TIDY.push(c); CTRL_VER++;
  const pp = cellProv[c]; if (pp >= 0) { const o = OWNI[pp]; if (old !== o && old >= 0) OCC[old * NA + o]--; if (ni !== o && ni >= 0) OCC[ni * NA + o]++; }
  const ci = cityAt[c];
  if (ci >= 0) {
    CITYCTRL[ci] = ni;
    const ct = CITIES[ci], ow = G.owner[ct.p];
    if (ni !== CIDX[ow] && ct.p === G.c[ow].capital) {
      const w = warBetween(ALL[ni], ow);
      if (w) { w.capNews = w.capNews || []; if (!w.capNews.includes(ci)) { w.capNews.push(ci); news({ kind: 'capital', city: ct.name, by: ALL[ni], of: ow }); } }
    }
    if (!ct.lastLog || G.hour - ct.lastLog > 72) {
      ct.lastLog = G.hour;
      if (ni === RI) log(`Rebels have seized ${ct.name} in ${cname(ow)}!`, 'cap', [ow]);
      else if (ni !== CIDX[ow]) log(`${cname(CKEYS[ni])} has captured ${ct.cap ? 'the capital ' : ''}${ct.name}${ct.cap ? ' of ' + cname(ow) : ''}!`, 'cap', [CKEYS[ni], ow]);
      else log(`${cname(ow)} has retaken ${ct.name}.`, 'cap', [ow, ALL[old]]);
    }
  }
}

