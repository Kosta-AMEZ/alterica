// ======================= map-mode hover details =======================
function provTipHTML(p, ter, held) {
  const ow = G.owner[p], st = STATES[PSTATE[p]], m = VIEW.mode, viewer = G.player || VIEW.viewer;
  let h = `${chip(ow)}<b>${esc(PROV[p].name)}</b> <small>${esc(cname(ow))}${held >= 0 && held !== OWNI[p] ? ' · <span class="neg">held by ' + esc(cname(ALL[held])) + '</span>' : ''}</small>`;
  const row = (l, v) => `<div class="tt-r"><span>${l}</span><span>${v}</span></div>`;
  let d = '';
  const pop = provPop(p);
  if (m === 'political') d = row('State', esc(st.name)) + (isCityProv(p) ? row('City', esc(CITIES[st.city].name) + (st.p === G.c[ow].capital ? ' ★' : '')) : '') + row('Population', fmtPop(pop)) + row('Province terrain', TERRAIN[PROV[p].terrain].name) + row('Here', ter);
  else if (m === 'terrain') { const T = TERRAIN[PROV[p].terrain]; d = row('Province terrain', T.name) + row('Here', ter) + row('Movement', pct(T.move)) + row('Defence', '×' + T.def.toFixed(2)); }
  else if (m === 'diplomatic') {
    if (viewer && viewer !== ow) d = row('Status', atWar(viewer, ow) ? '<span class="neg">At war</span>' : isAlly(viewer, ow) ? 'Allied' : hasNap(viewer, ow) ? 'Non-aggression pact' : truceUntil(viewer, ow) ? 'Truce' : 'At peace') + row('Their opinion', sgn(rel(ow, viewer), 0));
    else d = row('Allies', alliesOf(ow).map(cname).join(', ') || 'none') + row('At war with', enemiesOf(ow).map(cname).join(', ') || 'nobody');
  }
  else if (m === 'state') {
    const so = G.owner[st.p], core = stateCore(st.id);
    d = row('State', `<b>${esc(st.name)}</b>`) + row('Held by', esc(cname(so)) + (so !== ow ? ' <small class="muted">(this province: ' + esc(cname(ow)) + ')</small>' : '')) + row('Provinces', core.length + (st.provs.length !== core.length ? ' of ' + st.provs.length : '')) + row('People', fmtPop(statePop(st.id, so)))
      + row('Industry', G.fac[st.p].length ? G.fac[st.p].map(f => gIcon(FACTORIES[f.type].out) + FACTORIES[f.type].name + (f.lvl > 1 ? ' ×' + f.lvl : '')).join(', ') : 'none');
  }
  else if (m === 'population') {
    const byT = {}; let dn = 0; for (const x of G.pops[p]) { byT[x.t] = (byT[x.t] || 0) + x.n; dn += x.dn || 0; }
    d = row('Population', `<b>${fmtPop(pop)}</b> <small class="${dn >= 0 ? 'pos' : 'neg'}">${dn >= 0 ? '+' : ''}${fmtPop(dn)}/month</small>`) + row('Density', (pop / Math.max(1, PROV[p].area)).toFixed(1) + ' per sq. mile')
      + PTK.filter(t => byT[t]).map(t => row(tIcon(t) + POPT[t].name, fmtPop(byT[t]))).join('');
  }
  else if (m === 'culture') {
    const byC = {}; for (const x of G.pops[p]) byC[x.c] = (byC[x.c] || 0) + x.n;
    d = Object.keys(byC).sort((a, b) => byC[b] - byC[a]).slice(0, 4).map(c => row(chip(c) + esc(CULTURE[c]) + (c === ow ? '' : ' <small class="warn">foreign</small>'), pct(byC[c] / Math.max(1, pop)))).join('');
  }
  else if (m === 'unrest') {
    const mil = provMil(p), [l, e] = provNeeds(p);
    d = row('Militancy', `<b class="${milClass(mil)}">${mil.toFixed(1)}</b> / 10`) + row('Life needs', `<b class="${needCls(l)}">${pct(l)}</b>`) + row('Everyday needs', `<b class="${needCls(e)}">${pct(e)}</b>`) + (mil >= 5 ? row('', '<span class="neg">Revolt brewing!</span>') : '');
  }
  else if (m === 'resources') {
    const g = RGO[p];
    d = row('Produces', gIcon(g) + GOODS[g].name) + row('Output', PRODRGO[p].toFixed(1) + ' a month') + row('Price', G.market.price[g].toFixed(2) + ' ' + trend(g)) + row('Worth', (PRODRGO[p] * G.market.price[g]).toFixed(1) + '💰 a month');
  }
  return h + (d ? `<div class="tt-d">${d}</div>` : '');
}

