// ======================= POPULATION =======================
function scopeProvs(k) {
  const s = NW.scope;
  if (s.kind === 'prov') return [s.p];
  if (s.kind === 'state') return STATES[s.s].provs.filter(p => G.owner[p] === k);
  const r = []; for (let p = 0; p < NP; p++) if (G.owner[p] === k) r.push(p); return r;
}
function nwPopulation(k) {
  if (NW.scope.kind === 'prov' && G.owner[NW.scope.p] !== k) NW.scope = { kind: 'nation' };
  if (NW.scope.kind === 'state' && !STATES[NW.scope.s].provs.some(p => G.owner[p] === k)) NW.scope = { kind: 'nation' };
  const provs = scopeProvs(k), sc = NW.scope;
  // tree
  const sts = statesOf(k).sort((a, b) => statePop(b, k) - statePop(a, k));
  let tree = `<div class="tree-n ${sc.kind === 'nation' ? 'sel' : ''}" data-act="nw-scope" data-arg="nation">${chip(k)}${esc(cname(k))}<small>${fmtPop(nationPop(k))}</small></div>`;
  for (const s of sts) {
    const op = NW.open[s], mp = STATES[s].provs.filter(p => G.owner[p] === k);
    tree += `<div class="tree-s ${sc.kind === 'state' && sc.s === s ? 'sel' : ''}"><span class="tw" data-act="nw-open" data-arg="${s}">${op ? '▾' : '▸'}</span><span data-act="nw-scope" data-arg="s${s}">${G.owner[STATES[s].p] === k ? '' : '<small class="muted">(part) </small>'}${esc(STATES[s].name)}</span><small>${fmtPop(statePop(s, k))}</small></div>`;
    if (op) for (const p of mp.sort((a, b) => provPop(b) - provPop(a))) tree += `<div class="tree-p ${sc.kind === 'prov' && sc.p === p ? 'sel' : ''}" data-act="nw-scope" data-arg="p${p}">${isCityProv(p) ? '▣ ' : ''}${esc(PROV[p].name)}<small>${fmtPop(provPop(p))}</small></div>`;
  }
  // aggregate
  const byT = {}, byC = {}, band = [0, 0, 0, 0];
  let tot = 0, dn = 0, mil = 0, L = 0, E = 0, X = 0, cash = 0;
  for (const p of provs) for (const x of G.pops[p]) {
    tot += x.n; dn += x.dn || 0; mil += x.mil * x.n; L += x.L * x.n; E += x.E * x.n; X += x.X * x.n; cash += x.cash;
    byT[x.t] = (byT[x.t] || 0) + x.n; byC[x.c] = (byC[x.c] || 0) + x.n;
    band[UNREST_BANDS.findIndex(b => x.mil >= b[1] && x.mil < b[2])] += x.n;
  }
  const T = Math.max(1, tot);
  const title = sc.kind === 'nation' ? cname(k) : sc.kind === 'state' ? STATES[sc.s].name + ' (state)' : PROV[sc.p].name;
  // rows: a province's own pops, or groups by province/type/culture
  const rows = [];
  for (const p of provs) for (const x of G.pops[p]) if (NW.types.has(x.t) && x.n > 0) rows.push({ p, x });
  const key = { n: r => r.x.n, t: r => PTK.indexOf(r.x.t), c: r => CULTURE[r.x.c], loc: r => PROV[r.p].name, mil: r => r.x.mil, L: r => r.x.L, E: r => r.x.E, X: r => r.x.X, cash: r => r.x.cash / Math.max(1, r.x.n), dn: r => r.x.dn || 0 }[NW.sort] || (r => r.x.n);
  rows.sort((a, b) => { const va = key(a), vb = key(b); return (va < vb ? -1 : va > vb ? 1 : 0) * (NW.desc ? -1 : 1); });
  const LIM = 400;
  const th = (id, l, tip) => `<th data-act="nw-sort" data-arg="${id}" title="${tip || ''}" class="${NW.sort === id ? 'on' : ''}">${l}${NW.sort === id ? (NW.desc ? ' ▾' : ' ▴') : ''}</th>`;
  let h = `<div class="pop-grid"><div class="pop-tree" data-keep="tree">${tree}</div><div class="pop-main">
    <div class="pop-head"><div><div class="pop-title">${esc(title)}</div>
      <div class="small">${fmtPop(tot)} people <span class="${dn >= 0 ? 'pos' : 'neg'}">${dn >= 0 ? '+' : ''}${fmtPop(dn)}</span> last month · unrest <b class="${milClass(mil / T)}">${(mil / T).toFixed(1)}</b></div>
      <div class="small">Needs met: life <b class="${needCls(L / T)}">${pct(L / T)}</b> · everyday <b class="${needCls(E / T)}">${pct(E / T)}</b> · luxury <b class="${needCls(X / T)}">${pct(X / T)}</b></div>
      ${sc.kind !== 'nation' ? `<div class="small"><a class="clink" data-act="goto-prov" data-arg="${sc.kind === 'prov' ? sc.p : STATES[sc.s].p}">Show on map ›</a></div>` : ''}</div>
      ${pie(PTK.map(t => [byT[t] || 0, POPT[t].col, POPT[t].name]), 'Occupation')}
      ${pie(Object.keys(byC).map(c => [byC[c], ccol(c), CULTURE[c] + (c === k ? '' : ' *')]), 'Culture')}
      ${pie(UNREST_BANDS.map((b, i) => [band[i], b[3], b[0]]), 'Militancy')}</div>
    <div class="pop-filter">${PTK.map(t => `<button class="ptf ${NW.types.has(t) ? 'on' : ''}" data-act="nw-type" data-arg="${t}">${tIcon(t)}${POPT[t].name} <small>${fmtPop(byT[t] || 0)}</small></button>`).join('')}</div>
    <div class="pop-table" data-keep="pops"><table class="pops"><tr>${th('n', 'Size')}${th('t', 'Type')}${th('c', 'Culture')}${th('loc', 'Province')}${th('mil', 'Mil.', 'Militancy 0–10: above 6 they may revolt')}${th('L', 'Life', 'Share of life needs (food) met')}${th('E', 'Everyday', 'Share of everyday needs (clothes, lumber) met')}${th('X', 'Luxury', 'Share of luxury needs met')}${th('cash', 'Savings', 'Savings per 10,000 people')}${th('dn', 'Change', 'Change in size last month')}</tr>
      ${rows.slice(0, LIM).map(({ p, x }) => `<tr><td>${fmtPop(x.n)}</td><td>${tIcon(x.t)}${POPT[x.t].name}</td><td>${chip(x.c)}${esc(CULTURE[x.c])}${x.c === k ? '' : ' <small class="warn">foreign</small>'}</td><td class="click" data-act="nw-scope" data-arg="p${p}">${esc(PROV[p].name)}</td>
        <td class="${milClass(x.mil)}">${x.mil.toFixed(1)}</td><td>${meter(x.L, needCls(x.L))}</td><td>${meter(x.E, needCls(x.E))}</td><td>${meter(x.X, needCls(x.X))}</td><td>${(x.cash / Math.max(1, x.n) * 10000).toFixed(1)}</td><td class="${(x.dn || 0) >= 0 ? 'pos' : 'neg'}">${(x.dn || 0) >= 0 ? '+' : ''}${fmtPop(x.dn || 0)}</td></tr>`).join('')}
    </table>${rows.length > LIM ? `<p class="muted small">Showing the first ${LIM} of ${rows.length} groups — pick a state on the left to narrow it down.</p>` : ''}</div></div></div>`;
  return h;
}

