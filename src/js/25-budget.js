// ======================= BUDGET =======================
function nwBudget(k) {
  const c = G.c[k], b = c.budget || {}, t = c.tax, mine = k === G.player;
  const slider = (key, label, tip, max, val, min) => `<div class="slider" data-tip="${esc(tip)}"><span>${label}</span><input type="range" min="${min || 0}" max="${max}" step="1" value="${Math.round((t[key] == null ? 1 : t[key]) * 100)}" data-chg="tax" data-arg="${key}" ${mine ? '' : 'disabled'}><b>${Math.round((t[key] == null ? 1 : t[key]) * 100)}%</b><em class="${val >= 0 ? 'pos' : 'neg'}">${sgn(val)}</em></div>`;
  const inc = [['taxPoor', 'Poor tax'], ['taxMiddle', 'Middle tax'], ['tariffs', 'Tariffs'], ['factories', 'Factories'], ['crown', 'Crown lands']];
  const exp = [['army', 'Army upkeep'], ['supplies', 'Army supplies'], ['soldiers', "Soldiers' pay"], ['church', 'Church & schools'], ['diplomacy', 'Diplomacy']];
  let poorN = 0, midN = 0, mil = 0, n = 0;
  for (let p = 0; p < NP; p++) if (G.owner[p] === k) for (const x of G.pops[p]) { if (POPT[x.t].strata === 'poor') poorN += x.n; else midN += x.n; mil += x.mil * x.n; n += x.n; }
  const taxUnrest = Math.max(0, t.poor - 0.25) * 0.8, tarUnrest = Math.max(0, t.tariff - 0.2) * 0.4;
  return `<div class="nw-sum">
    <div><small>Treasury</small><b>${fmt(c.gold)}💰</b></div>
    <div><small>Income</small><b class="pos">${c.inc.toFixed(1)}</b><small>per month</small></div>
    <div><small>Expenses</small><b class="neg">${c.upk.toFixed(1)}</b><small>per month</small></div>
    <div><small>Balance</small><b class="${c.inc - c.upk >= 0 ? 'pos' : 'neg'}">${sgn(c.inc - c.upk)}</b><small>per month</small></div>
    <div><small>Unrest</small><b class="${milClass(n ? mil / n : 0)}">${(n ? mil / n : 0).toFixed(1)}</b><small>average / 10</small></div></div>
    <div class="bud-grid">
      <div class="bud-col"><div class="sh">Income</div>
        ${pie(inc.map(([key, l]) => [Math.max(0, b[key] || 0), BUDGET_COL[key], l]), 'Where the money comes from')}
        ${slider('poor', `Poor tax <small class="muted">${fmtPop(poorN)}</small>`, 'Tax on farmers, labourers and soldiers. Above 25% it angers them.', 60, b.taxPoor || 0)}
        ${slider('middle', `Middle tax <small class="muted">${fmtPop(midN)}</small>`, 'Tax on craftsmen and clergy. Above 25% it angers them.', 60, b.taxMiddle || 0)}
        ${slider('tariff', 'Tariffs', 'Duty on goods your people buy. Everything becomes dearer, and above 20% people grow restless.', 50, b.tariffs || 0)}
        <table class="budget">${inc.map(([key, l]) => `<tr><td><i class="sw" style="background:${rgb(BUDGET_COL[key])}"></i>${l}</td><td class="${(b[key] || 0) >= 0 ? 'pos' : 'neg'}">${(b[key] || 0).toFixed(1)}</td></tr>`).join('')}<tr class="tot"><td>Total</td><td>${c.inc.toFixed(1)}</td></tr></table></div>
      <div class="bud-col"><div class="sh">Expenses</div>
        ${pie(exp.map(([key, l]) => [b[key] || 0, BUDGET_COL[key], l]), 'Where the money goes')}
        ${slider('church', 'Church &amp; schools', 'Pays the clergy. Well-funded clergy calm unrest and speed up assimilation of foreign cultures.', 100, -(b.church || 0))}
        ${slider('army', 'Army upkeep', 'How much of the army\'s upkeep and supplies you pay. Cutting it saves gold, but underfunded armies fight worse and heal more slowly.', 100, -((b.army || 0) + (b.supplies || 0)), 25)}
        <div class="row small muted">Armies fight at <b class="${armySpend(k) >= 1 ? 'pos' : 'warn'}">${pct(armyEff(k))}</b> strength and heal at ${pct(armySpend(k))} speed.</div>
        <div class="row small muted">Army: ${dotCount(k)} armies at about ${armyCost(k).toFixed(1)}💰 each — upkeep plus ${ARMY_SUPPLY.arms} arms and ${ARMY_SUPPLY.clothes} clothes bought at market.</div>
        <table class="budget">${exp.map(([key, l]) => `<tr><td><i class="sw" style="background:${rgb(BUDGET_COL[key])}"></i>${l}</td><td class="neg">${(b[key] || 0).toFixed(1)}</td></tr>`).join('')}${(b.factories || 0) < 0 ? `<tr><td>Factory losses</td><td class="neg">${(-b.factories).toFixed(1)}</td></tr>` : ''}<tr class="tot"><td>Total</td><td>${c.upk.toFixed(1)}</td></tr></table></div>
      <div class="bud-col"><div class="sh">Treasury over time</div>${spark(c.goldHist, 300, 150, '#6b1c25', { zero: true, grid: true })}
        <div class="sh">Effects</div>
        <div class="effects"><p>Unrest from taxes: <b class="${taxUnrest > 0 ? 'neg' : 'pos'}">${sgn(taxUnrest, 2)}</b> a month</p>
        <p>Unrest from tariffs: <b class="${tarUnrest > 0 ? 'neg' : 'pos'}">${sgn(tarUnrest, 2)}</b> a month</p>
        <p>Clergy calming: <b class="pos">−${(0.18 * t.church).toFixed(2)}</b> a month <span class="muted">(more where clergy are plentiful)</span></p></div>
        <p class="muted small">Figures are from last month. If the treasury runs dry, unpaid armies desert.</p></div>
    </div>`;
}

