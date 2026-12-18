// ======================= SAVE / LOAD =======================
function encodeCtrl() { let s = '', prev = -1, run = 0; for (let c = 0; c < NC; c++) { const v = CTRL[c]; if (v === prev) run++; else { if (run) s += prev.toString(36) + '.' + run.toString(36) + ','; prev = v; run = 1; } } s += prev.toString(36) + '.' + run.toString(36); return s; }
function decodeCtrl(s) { let c = 0; for (const part of s.split(',')) { const [v, r] = part.split('.'); const vv = parseInt(v, 36), rr = parseInt(r, 36); CTRL.fill(vv, c, c + rr); c += rr; } ctrlBulkChanged(); }
function serialize() {
  const r2 = v => Math.round(v * 100) / 100;
  const o = Object.assign({}, G, { ctrl: encodeCtrl(), pops: G.pops.map(l => l.map(x => ({ t: x.t, c: x.c, n: x.n, cash: r2(x.cash), mil: r2(x.mil), L: r2(x.L), E: r2(x.E), X: r2(x.X), dn: x.dn || 0 }))), dots: G.dots.map(d => ({ id: d.id, o: d.o, x: +d.x.toFixed(2), y: +d.y.toFixed(2), hp: +d.hp.toFixed(2), path: d.path, tx: d.tx, ty: d.ty, heal: d.heal })) }); return JSON.stringify(o); }
function deserialize(s) {
  const g = JSON.parse(s);
  if (!g || g.v !== 5 || !Array.isArray(g.owner) || g.owner.length !== NP) throw new Error('This save is from an older version of the game');
  decodeCtrl(g.ctrl); delete g.ctrl;
  for (const d of g.dots) d.oi = CIDX[d.o];
  for (const k of CKEYS) if (g.c[k].mp == null) g.c[k].mp = 0;
  g.hour -= g.hour % HSTEP;
  G = g; syncOwners(); refreshCities(); rebuildDiplo(); computeSupply(); recountOcc(); econMonthly(true); computeWarScores(); markAllDirty(); ctrlAllDirty = true;
}

// culture mix drawn by hand on the map: province -> [[culture, share], ...] (the rest is the owner's own people)
const CULTMIX = {"3":[["TAN",0.646]],"7":[["TAN",0.747]],"11":[["PIR",0.821]],"13":[["TOR",0.873]],"14":[["TOR",0.718]],"20":[["TAN",0.4]],"22":[["PIR",0.115]],"23":[["TOR",0.263]],"25":[["TAN",0.274]],"27":[["DRI",0.118]],"31":[["DRI",0.51]],"32":[["GHA",0.125]],"33":[["PIR",0.115]],"35":[["OTO",0.341]],"37":[["OTO",0.4]],"38":[["TOR",0.97]],"39":[["TOR",0.423],["OTO",0.261]],"40":[["OTO",0.237]],"41":[["PIR",0.334]],"43":[["DRI",0.224]],"49":[["DRI",0.14]],"55":[["KAV",0.429]],"76":[["DRI",0.225],["KAV",0.225]],"161":[["TAN",0.738]],"166":[["TAN",0.291]],"167":[["TAN",0.823]],"168":[["TAN",0.311]],"171":[["GHA",0.363]],"173":[["TAN",0.628]],"175":[["GHA",0.313]],"178":[["GHA",0.115]],"180":[["GHA",0.127]],"181":[["TAN",0.44]],"183":[["KAV",0.417]],"185":[["GHA",0.686]],"186":[["PIR",0.441],["GHA",0.33]],"188":[["GHA",0.299]],"190":[["KAV",0.424]],"191":[["TAN",0.174]],"192":[["TAN",0.194]],"194":[["TAN",0.362]],"196":[["KAV",0.45]],"197":[["GHA",0.351]],"200":[["KAV",0.137]],"203":[["TAN",0.825]],"207":[["TAN",0.408]],"211":[["GHA",0.863]],"212":[["KAV",0.425],["PIR",0.114]],"213":[["TAN",0.314]],"220":[["TAN",0.772]],"222":[["TAN",0.199]],"223":[["TAN",0.222]],"229":[["PIR",0.97]]};
const CULT_DRAWN = new Set(['DRI','TOR','GHA','PIR','KAV','TAN','OTO']);

'use strict';
