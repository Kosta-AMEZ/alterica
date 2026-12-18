// Page-side profiler: run via smoke.js. Times simulation subsystems and frame drawing.
(function () {
  const names = ['buildHash','combat','moveDots','paint','healAttr','daily','monthly','computeSupply','collapsePockets','recountOcc','tidyOccupation','wsDaily','battlesDaily','rebelsDaily','aiDaily','econMonthly','aiMonthly','checkEliminations','flushDirty','drawFrame','refreshUI','newsTick'];
  const T = {}, N = {};
  for (const n of names) { const f = window[n]; if (typeof f !== 'function') continue; T[n] = 0; N[n] = 0;
    window[n] = function () { const t = performance.now(); try { return f.apply(this, arguments); } finally { T[n] += performance.now() - t; N[n]++; } }; }
  startGame(null);
  const t0 = performance.now(); const H = +(window.PROFILE_HOURS || 24 * 180);
  for (let i = 0; i < H / HSTEP; i++) { for (const d of G.dots) { d.px = d.x; d.py = d.y; } stepHour(); }
  const simMs = performance.now() - t0;
  for (const k in T) { T[k] = 0; N[k] = 0; }
  // draw cost at a few zoom levels
  const draws = {};
  for (const z of [0.3, 0.6, 1.2, 2.5]) {
    VIEW.z = z; clampView(CW, CH); const t = performance.now();
    for (let i = 0; i < 20; i++) { flushDirty(); CTX.save(); CTX.scale(DPR, DPR); drawFrame(CTX, CW, CH, i * 16); CTX.restore(); }
    draws['z' + z] = +((performance.now() - t) / 20).toFixed(1);
  }
  const t1 = performance.now(); for (let i = 0; i < 20; i++) refreshUI(true); const ui = (performance.now() - t1) / 20;
  return { date: dateStr(G.hour, true), dots: G.dots.length, wars: (G.wars || []).length, simMsPerGameDay: +(simMs / (H / 24)).toFixed(2), drawMsPerFrame: draws, refreshUIms: +ui.toFixed(1) };
})()
