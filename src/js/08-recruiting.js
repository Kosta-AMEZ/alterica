// ======================= RECRUITING =======================
function canRecruit(k) { return G.c[k].gold >= DOT.cost && G.c[k].mp >= DOT.men && citiesOf(k, true).length > 0; }
function recruit(k, ci) {
  const c = G.c[k];
  if (c.gold < DOT.cost || c.mp < DOT.men) return false;
  if (ci == null || CITYCTRL[ci] !== CIDX[k]) { const own = citiesOf(k, true); if (!own.length) return false; ci = own.includes(CITIES.findIndex(x => x.p === c.capital)) ? CITIES.findIndex(x => x.p === c.capital) : own[0]; }
  c.gold -= DOT.cost; useMen(k, DOT.men);
  c.queue.push({ city: ci, days: DOT.days, total: DOT.days });
  return true;
}
function cancelRecruit(k, idx) { const c = G.c[k]; if (!c.queue[idx]) return; c.gold += DOT.cost * 0.75; useMen(k, -DOT.men); c.queue.splice(idx, 1); }

