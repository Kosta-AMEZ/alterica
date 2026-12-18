// ======================= WAR ICONS & WAR LEDGER =======================
const WARUI = { open: null, others: false, key: '' };

function warIconSVG(c1, c2, size) {
  const A = rgb(c1), B = rgb(c2), id = 'wi' + c1.join('_') + '_' + c2.join('_') + '_' + size; // stable id so the icon is not rebuilt every refresh
  return `<svg viewBox="0 0 72 64" width="${size}" height="${size * 64 / 72}" class="waricon-svg">
  <defs><linearGradient id="${id}s" x1="0" x2="0" y1="0" y2="1"><stop offset="0" stop-color="#f4f0e6"/><stop offset="1" stop-color="#9aa0a8"/></linearGradient>
  <clipPath id="${id}c"><circle cx="36" cy="27" r="12.5"/></clipPath></defs>
  <!-- crossed sabres -->
  <g stroke-linecap="round">
    <path d="M14 58 C26 50 38 47 58 44" stroke="#2a1a0c" stroke-width="3.6" fill="none"/><path d="M14 58 C26 50 38 47 58 44" stroke="url(#${id}s)" stroke-width="2.2" fill="none"/>
    <path d="M58 58 C46 50 34 47 14 44" stroke="#2a1a0c" stroke-width="3.6" fill="none"/><path d="M58 58 C46 50 34 47 14 44" stroke="url(#${id}s)" stroke-width="2.2" fill="none"/>
    <path d="M18 52 l-4 6 M54 52 l4 6" stroke="#c9a24a" stroke-width="3"/><path d="M15.5 50.5 l5 4 M56.5 50.5 l-5 4" stroke="#8a6a24" stroke-width="2.2"/>
  </g>
  <!-- flagpoles in a V -->
  <path d="M36 52 L9 9" stroke="#3a2412" stroke-width="2.6" stroke-linecap="round"/><path d="M36 52 L63 9" stroke="#3a2412" stroke-width="2.6" stroke-linecap="round"/>
  <circle cx="9" cy="9" r="2.2" fill="#c9a24a" stroke="#5a3a12" stroke-width=".8"/><circle cx="63" cy="9" r="2.2" fill="#c9a24a" stroke="#5a3a12" stroke-width=".8"/>
  <!-- flags -->
  <path d="M10.5 11.5 C6 8 2 14 -2 12 L2 26 C6 28 10 22 16.5 21.5 Z" transform="translate(1 1)" fill="${A}" stroke="#1d120a" stroke-width="1.2" stroke-linejoin="round"/>
  <path d="M10.5 11.5 C6 8 2 14 -2 12" transform="translate(1 1)" stroke="rgba(255,255,255,.35)" stroke-width="1" fill="none"/>
  <path d="M61.5 11.5 C66 8 70 14 74 12 L70 26 C66 28 62 22 55.5 21.5 Z" transform="translate(-1 1)" fill="${B}" stroke="#1d120a" stroke-width="1.2" stroke-linejoin="round"/>
  <path d="M61.5 11.5 C66 8 70 14 74 12" transform="translate(-1 1)" stroke="rgba(255,255,255,.35)" stroke-width="1" fill="none"/>
  <!-- split medallion -->
  <circle cx="36" cy="27" r="14.5" fill="#c9a24a" stroke="#4a2e0c" stroke-width="1.2"/>
  <g clip-path="url(#${id}c)"><rect x="20" y="10" width="16" height="34" fill="${A}"/><rect x="36" y="10" width="16" height="34" fill="${B}"/>
    <ellipse cx="31" cy="21" rx="8" ry="4" fill="rgba(255,255,255,.22)"/></g>
  <circle cx="36" cy="27" r="12.5" fill="none" stroke="#2a1a0c" stroke-width="1"/><path d="M36 14.5 V39.5" stroke="#2a1a0c" stroke-width="1.4"/>
</svg>`;
}
const myWars = () => G.player ? G.wars.filter(w => sideOf(w, G.player)) : [];
const otherWars = () => G.player ? G.wars.filter(w => !sideOf(w, G.player)) : G.wars.slice();
// perspective: the player's side first, else the attacker
function warView(w) {
  const me = G.player && sideOf(w, G.player);
  const usSide = me || 'att', us = usSide === 'att' ? w.att : w.def, them = usSide === 'att' ? w.def : w.att;
  const usL = usSide === 'att' ? w.la : w.ld, themL = usSide === 'att' ? w.ld : w.la;
  return { us, them, usL, themL, usSide, score: warScore(usL, themL), trend: wsTrend(usL, themL) };
}

function renderWarIcons() {
  const el = document.getElementById('waricons'); if (!el) return;
  if (!G || inMenu) { el.classList.add('hidden'); return; }
  const mine = myWars(), others = otherWars();
  if (!mine.length && !others.length) { el.classList.add('hidden'); el._h = ''; return; }
  el.classList.remove('hidden');
  const html = mine.map(w => { const v = warView(w); return `<div class="wi ${WARUI.open === w.id ? 'on' : ''}" data-act="war-open" data-arg="${w.id}" data-tip="${esc(w.name)} — war score ${v.score > 0 ? '+' : ''}${v.score}. Click for the war ledger">${warIconSVG(ccol(v.usL), ccol(v.themL), 76)}<span class="wi-score ${v.score >= 0 ? 'pos' : 'neg'}">${v.score > 0 ? '+' : ''}${v.score}</span></div>`; }).join('')
    + (others.length ? `<div class="wi-others"><button class="wi-ob" data-act="war-others">${WARUI.others ? '▾' : '▸'} ${others.length} other war${others.length > 1 ? 's' : ''}</button>${WARUI.others ? `<div class="wi-list">${others.map(w => `<div class="wi-li" data-act="war-open" data-arg="${w.id}">${chip(w.la)}${chip(w.ld)}<span>${esc(w.name)}</span><b class="${warScore(w.la, w.ld) >= 0 ? 'pos' : 'neg'}">${warScore(w.la, w.ld) > 0 ? '+' : ''}${warScore(w.la, w.ld)}</b></div>`).join('')}</div>` : ''}</div>` : '');
  if (el._h !== html) { el._h = html; el.innerHTML = html; }
  const dock = document.getElementById('dock'); el.style.right = ((dock && dock.offsetWidth) || 380) + 22 + 'px';
}

function renderWarPanel(force) {
  const el = document.getElementById('warpanel'); if (!el) return;
  const w = G && !inMenu && WARUI.open != null ? G.wars.find(x => x.id === WARUI.open) : null;
  if (!w) { if (WARUI.open != null && G && !G.wars.find(x => x.id === WARUI.open)) WARUI.open = null; el.classList.add('hidden'); WARUI.key = ''; return; }
  el.classList.remove('hidden');
  const key = [w.id, Math.floor(G.hour / 24), G.player].join('|');
  if (!force && key === WARUI.key) return;
  WARUI.key = key;
  const v = warView(w), pl = G.player, inWar = pl && sideOf(w, pl);
  const months = Math.floor((G.hour - w.start) / 720), days = Math.floor((G.hour - w.start) / 24);
  const cas = w.cas || {}, killed = w.killed || {};
  const sum = (ks, o) => ks.reduce((a, k) => a + (o[k] || 0), 0);
  const casUs = sum(v.us, cas), casThem = sum(v.them, cas);
  const C = G.wsc || {}, Z = { occ: 0, cities: 0, battles: 0, nc: 0, cap: 0, won: 0, kills: 0 };
  const tu = C[wsKey(v.usL, v.themL)] || Z, tt = C[wsKey(v.themL, v.usL)] || Z;
  const pct = clamp((v.score + 100) / 200, 0, 1) * 100;
  const sidecol = (ks, side) => ks.map(k => `<div class="wp-n">${cn(k)}<span class="muted">${dotCount(k)} armies</span><span class="neg">−${fmtPop(cas[k] || 0)}</span></div>`).join('');
  const bs = (w.battles || []).slice().reverse();
  const battleRow = b => {
    let lu = 0, lt = 0, ku = 0, kt = 0; for (const k in b.loss) { if (v.us.includes(k)) lu += b.loss[k]; else lt += b.loss[k]; } for (const k in b.killed) { if (v.us.includes(k)) ku += b.killed[k]; else kt += b.killed[k]; }
    const ongoing = !b.end, won = b.win && (b.win === v.usSide);
    const res = ongoing ? '<span class="wp-tag on">Ongoing</span>' : won ? `<span class="wp-tag win">${esc(cname(v.usL))} victory</span>` : `<span class="wp-tag loss">${esc(cname(v.themL))} victory</span>`;
    return `<tr class="click" data-act="goto-prov" data-arg="${b.p}"><td><b>Battle of ${esc(PROV[b.p].name)}</b><small>${dateStr(b.start, true)}${b.end ? ' – ' + dateStr(b.end, true) : ''}</small></td>
      <td class="neg">${fmtPop(lu)}${ku ? ` <small>(${ku} arm${ku > 1 ? 'ies' : 'y'})</small>` : ''}</td><td class="neg">${fmtPop(lt)}${kt ? ` <small>(${kt} arm${kt > 1 ? 'ies' : 'y'})</small>` : ''}</td><td>${res}</td></tr>`;
  };
  el.innerHTML = `<button class="xbtn" data-act="war-close">×</button>
    <div class="wp-banner" style="--c1:${rgb(ccol(v.usL))};--c2:${rgb(ccol(v.themL))}">${warIconSVG(ccol(v.usL), ccol(v.themL), 92)}
      <div><div class="wp-title">${esc(w.name)}</div><div class="wp-sub">Declared by ${esc(cname(w.la))} · ${dateStr(w.start)} · ${months ? months + ' month' + (months > 1 ? 's' : '') : days + ' days'} of war</div></div></div>
    <div class="wp-body">
      <div class="wp-sides"><div><div class="wp-h">${inWar ? 'Our side' : 'Attackers'}</div>${sidecol(v.us)}</div><div class="wp-vs">vs</div><div><div class="wp-h">${inWar ? 'The enemy' : 'Defenders'}</div>${sidecol(v.them)}</div></div>
      <div class="sh">War score</div>
      <div class="wp-score"><span>${esc(cname(v.themL))}</span><div class="wp-bar"><i class="neg" style="left:0;width:${Math.min(50, pct)}%"></i><i class="pos" style="left:50%;width:${Math.max(0, pct - 50)}%"></i>${pct < 50 ? `<i class="neg2" style="left:${pct}%;width:${50 - pct}%"></i>` : ''}<em style="left:${pct}%"></em><b>${v.score > 0 ? '+' : ''}${v.score}</b></div><span>${esc(cname(v.usL))}</span></div>
      <div class="wp-tick">
        <div><small>Their land we occupy</small><b>${Math.round(tu.occ)}%</b><small>of their people · +${tu.occ.toFixed(1)}</small></div>
        <div><small>Their cities we hold</small><b>${tu.nc}${tu.cap ? ' ★' : ''}</b><small>+${tu.cities.toFixed(1)}</small></div>
        <div><small>Our battle record</small><b>${tu.won} won</b><small>${tu.kills} armies destroyed · +${tu.battles.toFixed(1)}</small></div>
        <div><small>Our land they occupy</small><b>${Math.round(tt.occ)}%</b><small>−${tt.occ.toFixed(1)}</small></div>
        <div><small>Our cities they hold</small><b>${tt.nc}${tt.cap ? ' ★' : ''}</b><small>−${tt.cities.toFixed(1)}</small></div>
        <div><small>Their battle record</small><b>${tt.won} won</b><small>${tt.kills} armies destroyed · −${tt.battles.toFixed(1)}</small></div>
      </div>
      <p class="muted small wp-note">War score is what each side holds right now: occupied provinces count by their share of the enemy's people (all of it = 100), each city held adds ${WS.city} (a capital ${WS.capital}), and every battle won adds ${WS.battle} and every army destroyed ${WS.kill}, up to ${WS.battleCap}. Updated daily.</p>
      <div class="sh">Casualties</div>
      <div class="wp-cas"><div><small>${inWar ? 'We lost' : esc(cname(v.usL)) + "'s side lost"}</small><b class="neg">${fmtPop(casUs)} men</b><small>${sum(v.us, killed)} arm${sum(v.us, killed) === 1 ? 'y' : 'ies'} destroyed</small></div>
        <div><small>${inWar ? 'They lost' : esc(cname(v.themL)) + "'s side lost"}</small><b class="neg">${fmtPop(casThem)} men</b><small>${sum(v.them, killed)} arm${sum(v.them, killed) === 1 ? 'y' : 'ies'} destroyed</small></div>
        <div><small>Battles</small><b>${bs.length}</b><small>${bs.filter(b => b.end && b.win === v.usSide).length} won · ${bs.filter(b => b.end && b.win && b.win !== v.usSide).length} lost · ${bs.filter(b => !b.end).length} ongoing</small></div></div>
      <div class="sh">Battles</div>
      <div class="wp-battles">${bs.length ? `<table class="pops"><tr><th>Battle</th><th>${esc(cname(v.usL))} losses</th><th>${esc(cname(v.themL))} losses</th><th>Result</th></tr>${bs.map(battleRow).join('')}</table>` : '<p class="muted small">No battles yet. A battle is all the fighting in one province, until a week passes without combat there.</p>'}</div>
      ${inWar ? `<div class="btnrow end">${v.them.map(o => `<button class="btn gold" data-act="peace" data-arg="${o}">Negotiate peace with ${esc(cname(o))}…</button>`).join('')}</div>` : ''}
    </div>`;
}
function warAct(a, arg) {
  switch (a) {
    case 'war-open': WARUI.open = WARUI.open === +arg ? null : +arg; renderWarPanel(true); renderWarIcons(); return true;
    case 'war-close': WARUI.open = null; renderWarPanel(); renderWarIcons(); return true;
    case 'war-others': WARUI.others = !WARUI.others; renderWarIcons(); return true;
  }
  return false;
}

