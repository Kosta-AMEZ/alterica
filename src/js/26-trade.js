// ======================= TRADE =======================
function nwTrade(k) {
  const M = G.market, g = NW.good, P = M.price, R = NATREC[k] || { sup: {}, dem: {} };
  let h = `<div class="tr-grid"><div class="tr-goods" data-keep="goods">`;
  for (const x of GK) {
    const ch = (P[x] / GOODS[x].base - 1);
    h += `<div class="gcard ${x === g ? 'sel' : ''}" data-act="nw-good" data-arg="${x}">${gIcon(x)}<b>${GOODS[x].name}</b><span>${P[x].toFixed(2)} ${trend(x)}</span><small class="${ch >= 0 ? 'pos' : 'neg'}">${sgn(ch * 100, 0)}% vs normal</small>
      <small class="muted">we ${(R.sup[x] || 0) > (R.dem[x] || 0) ? 'sell' : 'buy'} ${Math.abs((R.sup[x] || 0) - (R.dem[x] || 0)).toFixed(0)}</small></div>`;
  }
  h += `</div><div class="tr-detail">`;
  const prod = CKEYS.filter(x => G.c[x].alive).map(x => [x, (NATREC[x] || { sup: {} }).sup[g] || 0]).filter(x => x[1] > 0).sort((a, b) => b[1] - a[1]);
  const cons = CKEYS.filter(x => G.c[x].alive).map(x => [x, (NATREC[x] || { dem: {} }).dem[g] || 0]).filter(x => x[1] > 0).sort((a, b) => b[1] - a[1]);
  const users = FK.filter(f => FACTORIES[f].inp[g]).map(f => FACTORIES[f].name), makers = FK.filter(f => FACTORIES[f].out === g).map(f => FACTORIES[f].name);
  const needs = Object.keys(NEEDS).filter(t => NEEDS[t][g]);
  h += `<div class="tr-title">${gIcon(g)}${GOODS[g].name} <span>${P[g].toFixed(2)}💰</span> <small class="muted">normal price ${GOODS[g].base.toFixed(2)}</small></div>
    <div class="tr-chart">${spark(M.hist && M.hist[g], Math.max(480, Math.min(1260, window.innerWidth - 16) - 330 - 14 - 52), Math.max(220, Math.min(320, window.innerHeight * 0.34)), rgb(GOODS[g].col.map(v => v * 0.55)), { base: GOODS[g].base, dp: 2, grid: true })}</div>
    <div class="small muted">Price of ${GOODS[g].name.toLowerCase()} over the last ${(M.hist && M.hist[g] || []).length} months · dashed line: normal price</div>
    <div class="tr-stats">
      <div><small>Made in the world</small><b>${(M.supply[g] || 0).toFixed(1)}</b></div>
      <div><small>Wanted</small><b>${(M.demand[g] || 0).toFixed(1)}</b></div>
      <div><small>Sold abroad</small><b>${((M.exports || {})[g] || 0).toFixed(1)}</b></div>
      <div><small>Bought abroad</small><b>${((M.imports || {})[g] || 0).toFixed(1)}</b></div>
      <div><small>${esc(cname(k))} makes</small><b>${(R.sup[g] || 0).toFixed(1)}</b></div>
      <div><small>${esc(cname(k))} wants</small><b>${(R.dem[g] || 0).toFixed(1)}</b></div></div>
    <div class="tr-two"><div><div class="sh">Top producers</div>${prod.length ? prod.slice(0, 6).map(([x, v]) => `<div class="qrow">${cn(x)}<span class="meter"><i style="width:${v / prod[0][1] * 100}%"></i></span><small>${v.toFixed(1)}</small></div>`).join('') : '<p class="muted small">Nobody makes it.</p>'}</div>
      <div><div class="sh">Top buyers</div>${cons.length ? cons.slice(0, 6).map(([x, v]) => `<div class="qrow">${cn(x)}<span class="meter"><i style="width:${v / cons[0][1] * 100}%"></i></span><small>${v.toFixed(1)}</small></div>`).join('') : '<p class="muted small">Nobody buys it.</p>'}</div></div>
    <div class="small muted">${GOODS[g].raw ? 'A raw good, produced by the land.' : `Made by ${makers.join(', ').toLowerCase()}.`}${users.length ? ` Used by ${users.join(', ').toLowerCase()}.` : ''}${needs.length ? ` People need it for their ${needs.join(' and ')} needs.` : ''}${ARMY_SUPPLY[g] ? ' Armies use it as supplies.' : ''}</div>`;
  return h + `</div></div>`;
}

