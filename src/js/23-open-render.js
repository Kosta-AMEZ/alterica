// ======================= open / render =======================
function openNW(tab, opts) {
  if (NW.tab === tab && !opts) NW.tab = null; else NW.tab = tab;
  if (opts) Object.assign(NW, opts);
  NW.key = ''; renderNW(); refreshUI(true);
}
function renderNW(force) {
  const el = $('#nw');
  if (!G || !NW.tab || inMenu) { el.classList.add('hidden'); NW.key = ''; return; }
  el.classList.remove('hidden');
  const k = nwNation();
  const mon = Math.floor(G.hour / 720), day = Math.floor(G.hour / 24);
  const key = [NW.tab, k, NW.tab === 'production' || NW.tab === 'budget' ? day : mon, NW.buildState, NW.good, JSON.stringify(NW.scope), Object.keys(NW.open).join(','), NW.sort, NW.desc, NW.nsort, NW.ndesc, [...NW.types].join(','), G.c[k].gold > 0 ? Math.floor(G.c[k].gold / 50) : -1].join('|');
  if (!force && key === NW.key) return;
  NW.key = key;
  const scrolls = {}; el.querySelectorAll('[data-keep]').forEach(s => { scrolls[s.dataset.keep] = s.scrollTop; });
  let body = '';
  if (NW.tab === 'production') body = nwProduction(k);
  else if (NW.tab === 'budget') body = nwBudget(k);
  else if (NW.tab === 'trade') body = nwTrade(k);
  else if (NW.tab === 'population') body = nwPopulation(k);
  else if (NW.tab === 'nations') body = nwNations(k);
  const pick = !G.player ? `<select data-chg="nw-nation" class="nwsel">${CKEYS.filter(x => G.c[x].alive).map(x => `<option value="${x}" ${x === k ? 'selected' : ''}>${esc(cname(x))}</option>`).join('')}</select>` : '';
  el.innerHTML = `<div class="nw-head"><span class="nflag" style="background:${rgb(ccol(k))}"></span><b>${esc(cname(k))}</b>${pick}
    <div class="nw-tabs">${NW_TABS.map(([t, i, n]) => `<button class="nwt ${NW.tab === t ? 'on' : ''}" data-act="nw" data-arg="${t}"><span>${i}</span>${n}</button>`).join('')}</div>
    <button class="xbtn" data-act="nw-close">×</button></div><div class="nw-body">${body}</div>`;
  el.querySelectorAll('[data-keep]').forEach(s => { if (scrolls[s.dataset.keep]) s.scrollTop = scrolls[s.dataset.keep]; });
}

