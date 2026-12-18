// ======================= side panels =======================
function provEconHTML(p) {
  const ow = G.owner[p], list = G.pops[p], tot = provPop(p), st = STATES[PSTATE[p]];
  const byT = {}, byC = {};
  for (const x of list) { byT[x.t] = (byT[x.t] || 0) + x.n; byC[x.c] = (byC[x.c] || 0) + x.n; }
  const [l, e] = provNeeds(p), mil = provMil(p);
  const wt = workerType(p);
  let h = `<table class="kv"><tr><td>State</td><td><a class="clink" data-act="nw-pop-state" data-arg="${st.id}">${esc(st.name)}</a>${G.owner[st.p] !== ow ? ` <small class="muted">(city held by ${esc(cname(G.owner[st.p]))})</small>` : ''}</td></tr></table>
    <div class="sh">Population <small class="muted">${fmtPop(tot)}</small> <a class="clink small" data-act="nw-pop-prov" data-arg="${p}">details ›</a></div>
    <div class="barlab">Occupations</div>${barRow(PTK.map(t => [byT[t] || 0, POPT[t].col, POPT[t].name]))}
    <div class="barlab">Cultures</div>${barRow(Object.keys(byC).sort((a, b) => byC[b] - byC[a]).map(c => [byC[c], ccol(c), CULTURE[c] + (c === ow ? '' : ' (foreign)')]))}
    <table class="kv">
      <tr><td>Produces</td><td>${gIcon(RGO[p])}${GOODS[RGO[p]].name} · ${PRODRGO[p].toFixed(1)}/month <small class="muted">(${POPT[wt].name.toLowerCase()})</small></td></tr>
      <tr><td>Needs met</td><td>life <b class="${needCls(l)}">${pct(l)}</b> · everyday <b class="${needCls(e)}">${pct(e)}</b></td></tr>
      <tr><td>Unrest</td><td><b class="${milClass(mil)}">${mil.toFixed(1)}</b> / 10${mil >= 5 ? ' <small class="neg">— revolt brewing</small>' : ''}</td></tr>
      ${(() => { const M = G.migr || []; const o = M.filter(m => m[0] === p).reduce((a, m) => a + m[2], 0), i = M.filter(m => m[1] === p).reduce((a, m) => a + m[2], 0); return o || i ? `<tr><td>Migration</td><td>${o ? `<span class="neg">−${fmtPop(o)} left</span> ` : ''}${i ? `<span class="pos">+${fmtPop(i)} arrived</span>` : ''}<br><small class="muted">${VIEW.mode === 'population' ? 'arrows on the map' : 'see the Population map'}</small></td></tr>` : ''; })()}
    </table>`;
  if (isCityProv(p)) {
    const fac = G.fac[p];
    h += `<div class="sh">Industry of ${esc(st.name)}</div>` + (fac.length ? fac.map(f => `<div class="qrow"><span>${gIcon(FACTORIES[f.type].out)}${FACTORIES[f.type].name} ${f.lvl > 1 ? '×' + f.lvl : ''}</span><small class="muted">staff ${pct(f.staffed || 0)}</small><small class="${(f.profit || 0) >= 0 ? 'pos' : 'neg'}">${sgn(f.profit || 0)}</small></div>`).join('') : '<p class="muted small">No factories.</p>');
    for (const b of G.c[ow].builds.filter(b => b.p === p)) h += `<div class="qrow"><span>Building ${FACTORIES[b.type].name.toLowerCase()}</span><span class="bar"><i style="width:${(1 - b.days / b.total) * 100}%"></i></span><small>${Math.max(0, b.days)}d</small></div>`;
    if (G.player && ow === G.player) h += `<div class="btnrow"><button class="btn" data-act="build-here" data-arg="${p}">Build a factory here…</button></div>`;
  } else h += `<p class="muted small">Factories can only be built in cities — this province's people work in the factories of ${esc(STATES[PSTATE[p]].name)}.</p>`;
  return h;
}
function countryEconRows(k) {
  let n = 0, mil = 0, acc = 0;
  for (let p = 0; p < NP; p++) if (G.owner[p] === k) for (const x of G.pops[p]) { n += x.n; mil += x.mil * x.n; if (x.c === k) acc += x.n; }
  mil = n ? mil / n : 0;
  return `<tr><td>Population</td><td>${fmtPop(n)} · ${pct(acc / Math.max(1, n))} ${esc(CULTURE[k])}</td></tr>
    <tr><td>States</td><td>${STATES.filter(st => G.owner[st.p] === k).length}</td></tr>
    <tr><td>Unrest</td><td><b class="${milClass(mil)}">${mil.toFixed(1)}</b> / 10</td></tr>`;
}
// ---- actions for this window (called from act()) ----
function nwAct(a, arg) {
  const pl = G.player;
  switch (a) {
    case 'nw': openNW(arg); return true;
    case 'nw-close': NW.tab = null; renderNW(); refreshUI(true); return true;
    case 'nw-build': NW.buildState = NW.buildState === +arg ? -1 : +arg; renderNW(true); return true;
    case 'build-here': openNW('production', { buildState: CITYSTATE[+arg] }); return true;
    case 'build': { const [p, t] = arg.split(':'); if (pl && buildFactory(pl, +p, t)) toast(`Construction of a ${FACTORIES[t].name.toLowerCase()} has begun in ${PROV[+p].name}.`); else toast(canBuild(pl, +p, t) || 'Cannot build here.', 'bad'); NW.buildState = -1; renderNW(true); refreshUI(true); return true; }
    case 'fac-expand': { const [p, t] = arg.split(':'); if (pl && buildFactory(pl, +p, t)) toast(`Expanding the ${FACTORIES[t].name.toLowerCase()} in ${PROV[+p].name}.`); renderNW(true); refreshUI(true); return true; }
    case 'fac-close': { const [p, t] = arg.split(':'); if (pl && closeFactory(pl, +p, t)) toast(`A level of the ${FACTORIES[t].name.toLowerCase()} in ${PROV[+p].name} has been shut down.`, 'bad'); renderNW(true); refreshUI(true); return true; }
    case 'nw-nsort': if (NW.nsort === arg) NW.ndesc = !NW.ndesc; else { NW.nsort = arg; NW.ndesc = !['name', 'rank', 'mil'].includes(arg); } renderNW(true); return true;
    case 'nw-good': NW.good = arg; renderNW(true); return true;
    case 'nw-scope': NW.scope = arg === 'nation' ? { kind: 'nation' } : arg[0] === 's' ? { kind: 'state', s: +arg.slice(1) } : { kind: 'prov', p: +arg.slice(1) }; if (NW.scope.kind === 'state') NW.open[NW.scope.s] = 1; if (NW.scope.kind === 'prov') NW.open[PSTATE[NW.scope.p]] = 1; renderNW(true); return true;
    case 'nw-open': if (NW.open[arg]) delete NW.open[arg]; else NW.open[arg] = 1; renderNW(true); return true;
    case 'nw-sort': if (NW.sort === arg) NW.desc = !NW.desc; else { NW.sort = arg; NW.desc = !['t', 'c', 'loc'].includes(arg); } renderNW(true); return true;
    case 'nw-type': if (NW.types.has(arg)) { if (NW.types.size > 1) NW.types.delete(arg); else PTK.forEach(t => NW.types.add(t)); } else NW.types.add(arg); renderNW(true); return true;
    case 'nw-pop-state': NW.scope = { kind: 'state', s: +arg }; NW.open[+arg] = 1; openNW('population', {}); return true;
    case 'nw-pop-prov': NW.scope = { kind: 'prov', p: +arg }; NW.open[PSTATE[+arg]] = 1; openNW('population', {}); return true;
  }
  return false;
}

// ---- map-mode colours ----
const PASTELS = [[183, 205, 170], [214, 196, 160], [170, 192, 208], [212, 180, 176], [196, 186, 214], [222, 214, 168], [168, 206, 196], [206, 190, 200], [190, 178, 152], [176, 196, 182], [218, 200, 186], [184, 184, 200]];
const STATE_COL = (function () {
  const nb = STATES.map(() => new Set());
  for (let p = 0; p < NP; p++) for (const e of NEI[p]) { const a = PSTATE[p], b = PSTATE[e.to]; if (a !== b) { nb[a].add(b); nb[b].add(a); } }
  const col = new Int16Array(STATES.length).fill(-1);
  const order = STATES.map(s => s.id).sort((a, b) => nb[b].size - nb[a].size);
  for (const s of order) {
    const used = new Set([...nb[s]].map(x => col[x]));
    const start = Math.floor(hashP(s, 33) * PASTELS.length);
    for (let i = 0; i < PASTELS.length; i++) { const c = (start + i) % PASTELS.length; if (!used.has(c)) { col[s] = c; break; } }
    if (col[s] < 0) col[s] = start;
  }
  return Array.from(col, c => PASTELS[c]);
})();
let _popMax = 0, _popMaxH = -1;
function econModeColor(mode, p) {
  if (mode === 'population') {
    // shaded against the most populous province in the whole world
    if (_popMaxH !== G.hour) { _popMaxH = G.hour; _popMax = 1; for (let q = 0; q < NP; q++) _popMax = Math.max(_popMax, provPop(q)); }
    const mx = _popMax;
    const t = Math.pow(clamp(provPop(p) / mx, 0, 1), 0.75);
    return [245 - 40 * t, 236 - 170 * t, 190 - 160 * t];
  }
  if (mode === 'culture') { const c = majorityCulture(p); return c ? ccol(c) : [128, 128, 128]; }
  if (mode === 'unrest') { const t = clamp(provMil(p) / 7, 0, 1); return t < 0.5 ? [90 + 300 * t, 175, 80] : [240, 175 - 250 * (t - 0.5), 80 - 60 * (t - 0.5)]; }
  if (mode === 'resources') return GOODS[RGO[p]].col;
  if (mode === 'state') return STATE_COL[PSTATE[p]];
  return null;
}

'use strict';
