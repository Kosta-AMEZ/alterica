// ======================= PRODUCTION =======================
function facEstimate(type) {
  const F = FACTORIES[type], P = G.market.price, M = G.market;
  let inp = 0; for (const g in F.inp) inp += F.inp[g] * P[g];
  const sellr = Math.min(1, ((M.demand[F.out] || 0) + 1) / ((M.supply[F.out] || 0) + 1) + 0.3);
  return F.outN * P[F.out] * (1 - FAC_WAGE) * sellr - inp;
}
function nwProduction(k) {
  const c = G.c[k], mine = k === G.player;
  const sts = STATES.filter(st => G.owner[st.p] === k).sort((a, b) => (b.p === c.capital) - (a.p === c.capital) || statePop(b.id, k) - statePop(a.id, k));
  let nf = 0, lv = 0, profit = 0, jobs = 0, crafts = 0;
  for (const st of sts) { for (const f of G.fac[st.p]) { nf++; lv += f.lvl; profit += f.profit || 0; } jobs += stateJobs(st.id); for (const p of stateCore(st.id)) for (const x of G.pops[p]) if (x.t === 'craftsman') crafts += x.n; }
  const loose = statesOf(k).filter(s => G.owner[STATES[s].p] !== k);
  let h = `<div class="nw-sum">
    <div><small>Factories</small><b>${nf}</b><small>${lv} levels</small></div>
    <div><small>Craftsmen employed</small><b>${fmtPop(Math.min(crafts, jobs))}</b><small>of ${fmtPop(jobs)} jobs</small></div>
    <div><small>Factory profit</small><b class="${profit >= 0 ? 'pos' : 'neg'}">${sgn(profit)}</b><small>per month</small></div>
    <div><small>Under construction</small><b>${c.builds.length}</b><small>projects</small></div>
    <div><small>Treasury</small><b>${fmt(c.gold)}💰</b><small>${sgn(c.inc - c.upk)}/month</small></div></div>
    <p class="muted small nw-note">Factories stand in cities. Each city heads a state, and the craftsmen of the whole state work its factories. Raw goods come from the land in every province.</p>
    <div class="nw-scroll" data-keep="prod">`;
  for (const st of sts) {
    const core = stateCore(st.id), pop = core.reduce((a, p) => a + provPop(p), 0);
    let cr = 0; for (const p of core) for (const x of G.pops[p]) if (x.t === 'craftsman') cr += x.n;
    const sj = stateJobs(st.id), rgo = {};
    for (const p of core) rgo[RGO[p]] = (rgo[RGO[p]] || 0) + PRODRGO[p];
    const occupied = CITYCTRL[st.city] !== CIDX[k];
    const builds = c.builds.filter(b => b.p === st.p);
    h += `<div class="st-row ${NW.buildState === st.id ? 'sel' : ''}">
      <div class="st-info"><div class="st-name" data-act="goto-prov" data-arg="${st.p}">${st.p === c.capital ? '★ ' : ''}${esc(st.name)}${occupied ? ' <small class="neg">(occupied)</small>' : ''}</div>
        <div class="small muted">${core.length} province${core.length > 1 ? 's' : ''} · ${fmtPop(pop)} people</div>
        <div class="small">${Object.keys(rgo).map(g => `<span class="rgo" title="${GOODS[g].name}: ${rgo[g].toFixed(1)} a month">${gIcon(g)}${rgo[g].toFixed(0)}</span>`).join('')}</div>
        <div class="small muted">Craftsmen ${fmtPop(cr)} / ${fmtPop(sj)} ${meter(sj ? cr / sj : 0)}</div></div>
      <div class="st-facs">`;
    for (const f of G.fac[st.p]) {
      const F = FACTORIES[f.type];
      h += `<div class="fac"><div class="fac-h">${gIcon(F.out)}<b>${F.name}</b><span class="lvl">${f.lvl}</span></div>
        <div class="small">Staff ${meter(f.staffed || 0)} ${pct(f.staffed || 0)}</div>
        <div class="small">Output ${meter(f.run == null ? 1 : f.run, 'blue')} ${(f.made || 0).toFixed(1)} ${GOODS[F.out].name.toLowerCase()}</div>
        <div class="small">Profit <b class="${(f.profit || 0) >= 0 ? 'pos' : 'neg'}">${sgn(f.profit || 0)}</b></div>
        ${mine ? `<div class="fac-b"><button class="mini" data-act="fac-expand" data-arg="${st.p}:${f.type}" ${canBuild(k, st.p, f.type) ? `disabled title="${esc(canBuild(k, st.p, f.type))}"` : ''} title="Add a level for ${F.cost}💰">Expand</button><button class="mini" data-act="fac-close" data-arg="${st.p}:${f.type}" title="Shut one level down">Close</button></div>` : ''}</div>`;
    }
    for (const b of builds) h += `<div class="fac build"><div class="fac-h">${gIcon(FACTORIES[b.type].out)}<b>${FACTORIES[b.type].name}</b></div><div class="small muted">Under construction</div><div class="small">${meter(1 - b.days / b.total)} ${Math.max(0, b.days)} days</div></div>`;
    if (mine) h += `<div class="fac add" data-act="nw-build" data-arg="${st.id}"><span>+</span>Build factory</div>`;
    h += `</div></div>`;
    if (mine && NW.buildState === st.id) {
      h += `<div class="buildbox">${FK.map(f => { const F = FACTORIES[f], why = canBuild(k, st.p, f), est = facEstimate(f), has = G.fac[st.p].find(x => x.type === f); return `<button class="btn" data-act="build" data-arg="${st.p}:${f}" ${why ? `disabled title="${esc(why)}"` : ''}>
        <span>${gIcon(F.out)}<b>${has ? 'Expand ' : ''}${F.name}</b> <small>${F.cost}💰 · ${BUILD_DAYS} days</small></span>
        <small>${Object.keys(F.inp).map(g => F.inp[g] + ' ' + GOODS[g].name.toLowerCase()).join(' + ')} → ${F.outN} ${GOODS[F.out].name.toLowerCase()} · est. <b class="${est >= 0 ? 'pos' : 'neg'}">${sgn(est)}</b>/month per level</small></button>`; }).join('')}
        <small class="muted">Each level needs ${fmtPop(FAC_WORKERS)} craftsmen, drawn from the workers of ${esc(st.name)}.</small></div>`;
    }
  }
  if (loose.length) h += `<div class="sh">Lands without their city</div><p class="muted small">We hold provinces of these states but not the city that heads them, so we cannot build industry there: ${loose.map(s => esc(STATES[s].name)).join(', ')}.</p>`;
  return h + `</div>`;
}

