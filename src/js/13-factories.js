// ======================= FACTORIES =======================
function canBuild(k, p, type) {
  if (!isCityProv(p)) return 'Factories can only be built in cities';
  if (G.owner[p] !== k) return 'Not our city';
  if (CITYCTRL[STATES[CITYSTATE[p]].city] !== OWNI[p] || provOccupiedOne(p) > 0.3) return 'The city is occupied';
  if (G.c[k].gold < FACTORIES[type].cost) return 'Not enough gold';
  return null;
}
function closeFactory(k, p, type) {
  if (G.owner[p] !== k) return false;
  const i = G.fac[p].findIndex(f => f.type === type); if (i < 0) return false;
  const f = G.fac[p][i]; if (--f.lvl <= 0) G.fac[p].splice(i, 1);
  return true;
}
function provOccupiedOne(p) { const cells = provCells[p]; let o = 0; for (let i = 0; i < cells.length; i++) if (CTRL[cells[i]] - 1 !== OWNI[p]) o++; return cells.length ? o / cells.length : 0; }
function buildFactory(k, p, type) {
  if (canBuild(k, p, type)) return false;
  G.c[k].gold -= FACTORIES[type].cost;
  G.c[k].builds.push({ p, type, days: BUILD_DAYS, total: BUILD_DAYS });
  return true;
}

