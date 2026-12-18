// ======================= NATIONS LEDGER =======================
function nationStats(k) {
  let pop = 0, acc = 0, mil = 0, econ = 0, ind = 0;
  for (let p = 0; p < NP; p++) if (G.owner[p] === k) for (const x of G.pops[p]) { pop += x.n; mil += x.mil * x.n; if (x.c === k) acc += x.n; }
  const R = NATREC[k]; if (R) for (const g in R.sup) econ += R.sup[g] * G.market.price[g];
  for (const st of STATES) if (G.owner[st.p] === k) for (const f of G.fac[st.p]) ind += f.lvl;
  const armies = dotCount(k), str = dotStrength(k);
  const score = econ / 4 + ind * 6 + str * 3;
  return { k, pop, acc: acc / Math.max(1, pop), mil: mil / Math.max(1, pop), econ, ind, armies, str, provs: provsOf(k).length, states: STATES.filter(st => G.owner[st.p] === k).length, gold: G.c[k].gold, score };
}
NW.nsort = 'score'; NW.ndesc = true;
function nwNations(k) {
  const all = CKEYS.filter(x => G.c[x].alive).map(nationStats);
  const ranked = all.slice().sort((a, b) => b.score - a.score); ranked.forEach((s, i) => s.rank = i + 1);
  const key = NW.nsort;
  all.sort((a, b) => { const va = key === 'name' ? cname(a.k) : a[key], vb = key === 'name' ? cname(b.k) : b[key]; return (va < vb ? -1 : va > vb ? 1 : 0) * (NW.ndesc ? -1 : 1); });
  const me = G.player || VIEW.viewer;
  const th = (id, l, tip) => `<th data-act="nw-nsort" data-arg="${id}" title="${tip || ''}" class="${NW.nsort === id ? 'on' : ''}">${l}${NW.nsort === id ? (NW.ndesc ? ' ▾' : ' ▴') : ''}</th>`;
  const maxE = Math.max(...all.map(s => s.econ), 1), maxP = Math.max(...all.map(s => s.pop), 1);
  const tier = r => r <= 3 ? '<span class="tag gold">Great power</span>' : r <= 6 ? '<span class="tag">Secondary power</span>' : '';
  const dead = CKEYS.filter(x => !G.c[x].alive);
  return `<p class="muted small nw-note">The realms of the world, ranked by a score made of their economy, industry and armies. Click a nation to open it.</p>
    <div class="pop-table" data-keep="nations"><table class="pops nations"><tr>${th('rank', '#', 'Overall rank')}${th('name', 'Nation')}${th('score', 'Score', 'Economy ÷ 4 + industry × 6 + army strength × 3')}${th('pop', 'Population')}${th('econ', 'Economy', 'Value of everything the nation produces in a month')}${th('ind', 'Industry', 'Factory levels')}${th('armies', 'Armies')}${th('provs', 'Provinces')}${th('gold', 'Treasury')}${th('mil', 'Unrest')}<th>${me ? 'Relations' : 'Status'}</th></tr>
    ${all.map(s => {
      const r = me && s.k !== me ? Math.round(rel(s.k, me)) : null;
      const st = me && s.k !== me ? (atWar(me, s.k) ? '<span class="tag red">War</span>' : isAlly(me, s.k) ? '<span class="tag blue">Ally</span>' : hasNap(me, s.k) ? '<span class="tag teal">NAP</span>' : truceUntil(me, s.k) ? '<span class="tag yellow">Truce</span>' : '') : s.k === me ? '<small class="muted">you</small>' : (enemiesOf(s.k).length ? '<span class="tag red">At war</span>' : '');
      return `<tr class="click ${s.k === me ? 'me' : ''}" data-act="country" data-arg="${s.k}"><td><b>${s.rank}</b></td><td>${chip(s.k)}<b>${esc(cname(s.k))}</b> ${tier(s.rank)}</td><td><b>${Math.round(s.score)}</b></td>
        <td>${fmtPop(s.pop)} <span class="meter"><i style="width:${s.pop / maxP * 100}%"></i></span></td><td>${s.econ.toFixed(0)}💰 <span class="meter blue"><i style="width:${s.econ / maxE * 100}%"></i></span></td>
        <td>${s.ind}</td><td>${s.armies}</td><td>${s.provs} <small class="muted">${s.states} states</small></td><td>${fmt(s.gold)}</td><td class="${milClass(s.mil)}">${s.mil.toFixed(1)}</td><td>${r != null ? `<span class="${r >= 0 ? 'pos' : 'neg'}">${r > 0 ? '+' : ''}${r}</span> ` : ''}${st}</td></tr>`;
    }).join('')}</table></div>
    ${dead.length ? `<p class="muted small">Fallen realms: ${dead.map(x => esc(cname(x))).join(', ')}.</p>` : ''}`;
}

'use strict';
