// ======================= TICK =======================
function stepHour() {
  G.hour += HSTEP;
  buildHash();
  combat();
  moveDots();
  paint();
  healAttr();
  if (G.hour % 24 === 0) {
    daily();
    if (dateOf(G.hour).getUTCDate() === 1) monthly();
  }
}
function daily() {
  computeSupply();
  buildHash();
  collapsePockets();
  recountOcc();
  for (const k of CKEYS) {
    const c = G.c[k]; if (!c.alive) continue;
    for (const it of c.queue) it.days--;
    const done = c.queue.filter(it => it.days <= 0); c.queue = c.queue.filter(it => it.days > 0);
    for (const it of done) {
      let ci = it.city;
      if (CITYCTRL[ci] !== CIDX[k]) { const alt = citiesOf(k, true); ci = alt.length ? alt[0] : -1; }
      if (ci < 0) { c.gold += DOT.cost; useMen(k, -DOT.men); continue; }
      spawnDot(k, CITIES[ci].x, CITIES[ci].y, 100);
      if (k === G.player) log(`A new army has mustered at ${CITIES[ci].name}.`, 'good');
    }
  }
  tidyOccupation();
  wsDaily();
  battlesDaily();
  if (G.rebActive && !G.dots.some(d => d.oi === RI)) { G.rebActive = false; revertRebelLand(); rebuildDiplo(); recountOcc(); }
  if (G.rebActive) rebelsDaily();
  if (typeof aiDaily === 'function') aiDaily();
}
function monthly() {
  econMonthly();
  rebelConcessions();
  for (const k of CKEYS) {
    const c = G.c[k]; if (!c.alive) continue;
    if (c.gold < 0) {
      for (const d of G.dots) if (d.o === k) d.hp = Math.max(5, d.hp - 6);
      if (k === G.player) log('The treasury is empty! Unpaid armies are deserting.', 'bad');
    }
    for (const t of c.improve) { addRel(t, k, 4); if (rel(t, k) > 120) G.rel[t][k] = 120; }
  }
  for (const a of CKEYS) for (const b of CKEYS) if (a !== b) {
    const r = rel(a, b);
    if (isAlly(a, b)) { if (r < 80) addRel(a, b, 1); }
    else if (atWar(a, b)) { if (r > -100) addRel(a, b, -2); }
    else if (r > 30) addRel(a, b, -0.5); else if (r < -30) addRel(a, b, 1);
  }
  checkEliminations();
  if (typeof aiMonthly === 'function') aiMonthly();
}

