// ======================= UI =======================
const $ = s => document.querySelector(s);
const esc = s => String(s).replace(/[&<>"]/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' })[c]);
let CV, CTX, CW = 0, CH = 0, DPR = 1;
let paused = true, inMenu = true, modalOpen = false, mouseHeld = false;
const popupQueue = [];
let leftCtx = null;      // {type:'prov', p} | {type:'country', k} | {type:'wild'}
let rightTab = null;     // 'military' | 'diplomacy' | 'wars' | null
let lastUI = 0, lastHTML = {};
let menuDrift = 0;

const MODE_TIPS = { state: 'States map: every city heads a state of the provinces around it, each shown in its own shade', political: 'Political map: who owns each province', terrain: 'Terrain map: plains, forests, hills, mountains and rivers', diplomatic: 'Diplomatic map: allies, enemies, pacts and truces relative to you', population: 'Population map: how many people live in each province, shaded against the most populous province in the world (darker = more people). Click a province to see arrows for last month\'s migration', culture: 'Culture map: the largest culture in each province', unrest: 'Unrest map: average militancy of the people (green = calm, red = close to revolt)', resources: 'Resources map: the raw good each province produces' };
function joinNames(ks) { return ks.map(cname).join(', '); }
function chip(k) { return `<span class="chip" style="background:${rgb(ccol(k))}"></span>`; }
function cn(k) { return `<a class="clink" data-act="country" data-arg="${k}">${chip(k)}${esc(cname(k))}</a>`; }
function fmt(n) { n = Math.round(n); return Math.abs(n) >= 10000 ? (n / 1000).toFixed(0) + 'k' : Math.abs(n) >= 1000 ? (n / 1000).toFixed(1) + 'k' : String(n); }
function setHTML(el, html) { if (lastHTML[el.id] === html) return; lastHTML[el.id] = html; el.innerHTML = html; }

// ---------- boot ----------
async function boot() {
  CV = $('#map'); CTX = CV.getContext('2d');
  resize(); window.addEventListener('resize', resize);
  await initMapGraphics();
  initGrid(); initOverlay();
  renderAll();
  fitView(CW, CH);
  $('#loading').classList.add('hidden');
  showMainMenu();
  bindInput();
  requestAnimationFrame(loop);
}
function resize() {
  DPR = Math.min(window.devicePixelRatio || 1, 2);
  CW = window.innerWidth; CH = window.innerHeight;
  CV.width = CW * DPR; CV.height = CH * DPR; CV.style.width = CW + 'px'; CV.style.height = CH + 'px';
  if (typeof inMenu !== 'undefined' && inMenu && MAPCV && !VIEW.hi) fitView(CW, CH, null, false);
}

// ---------- main loop ----------
let lastT = 0, acc = 0; var INTERP = 1;
function loop(t) {
  const dt = Math.min(0.1, (t - lastT) / 1000 || 0); lastT = t;
  if (G && !inMenu && !paused && !modalOpen) {
    acc += dt * HOURS_PER_SEC[G.speed];
    let n = 0;
    while (acc >= 1 && n < 400) { for (const d of G.dots) { d.px = d.x; d.py = d.y; } stepHour(); acc -= 1; n++; }
    if (n >= 400) acc = 0;
    INTERP = acc;
  }
  if (inMenu && !VIEW.hi) { menuDrift += dt; fitView(CW, CH, null, false); VIEW.x += Math.sin(menuDrift * 0.15) * 30; clampView(CW, CH); }
  if (G && !inMenu) newsTick();
  flushDirty();
  CTX.save(); CTX.scale(DPR, DPR);
  drawFrame(CTX, CW, CH, t);
  CTX.restore();
  if (G && !inMenu && t - lastUI > 300 && !mouseHeld) { lastUI = t; refreshUI(); }
  requestAnimationFrame(loop);
}

// ---------- menus ----------
function showMainMenu() {
  inMenu = true; G = null; VIEW.hi = null; VIEW.sel = null; VIEW.selDots.clear(); VIEW.viewer = null;
  renderAll(); fitView(CW, CH, null, false);
  $('#hud').classList.add('hidden'); $('#menu').classList.remove('hidden');
  let hasSaves = true; try { hasSaves = [0, 1, 2].some(i => localStorage.getItem('tencrowns_save_' + i)); } catch (e) { hasSaves = true; }
  $('#menu').innerHTML = `
    <div class="menu-box">
      <div class="title">ALTERICA</div>
      <div class="subtitle">A grand strategy of the world · 1880</div>
      <button class="mbtn" data-act="m-single">Single Player</button>
      <button class="mbtn" data-act="m-observer">Observer Mode</button>
      <button class="mbtn disabled" disabled title="Coming soon">Multiplayer <small>coming soon</small></button>
      <button class="mbtn ${hasSaves ? '' : 'disabled'}" data-act="m-load" ${hasSaves ? '' : 'disabled'}>Load Game</button>
      <div class="menu-foot">Pause: Space · Speed: 1–5 · Pan: drag / WASD · Zoom: mouse wheel</div>
    </div>`;
}
let pickKey = null;
function showNationSelect() {
  if (!pickKey) pickKey = 'DRI';
  const tmpOwner = PROV.map(p => p.country);
  const stats = CKEYS.map(k => {
    const ps = []; for (let p = 0; p < NP; p++) if (PROV[p].country === k) ps.push(p);
    return { k, n: ps.length, dev: ps.reduce((a, p) => a + BASEPOP[p], 0), div: startArmies(k), cities: CITIES.filter(c => PROV[c.p].country === k).length };
  });
  const byDev = stats.slice().sort((a, b) => b.dev - a.dev).map(s => s.k);
  const sel = stats.find(s => s.k === pickKey);
  const ps = PERS[DEFAULT_PERS[pickKey]];
  const roman = n => ['I', 'II', 'III', 'IV', 'V', 'VI', 'VII', 'VIII', 'IX', 'X'][n - 1] || n;
  const shield = (k, sz) => `<svg class="shield" width="${sz}" height="${Math.round(sz * 1.18)}" viewBox="0 0 40 47"><path d="M3 3h34v18c0 13-8 20-17 24C11 41 3 34 3 21z" fill="${rgb(ccol(k))}" stroke="#c9a24a" stroke-width="2.4"/><path d="M3 3h34v18c0 13-8 20-17 24C11 41 3 34 3 21z" fill="none" stroke="#2a080d" stroke-width="1" transform="translate(0 0)"/><path d="M8 7h24v13c0 9-5 14-12 17-7-3-12-8-12-17z" fill="rgba(255,255,255,.12)"/><path d="M20 10l2.4 5 5.6.8-4 3.9 1 5.5-5-2.7-5 2.7 1-5.5-4-3.9 5.6-.8z" fill="rgba(255,244,214,.55)"/></svg>`;
  const nbs = new Set(); for (let p = 0; p < NP; p++) if (PROV[p].country === pickKey) for (const e of NEI[p]) { const o = PROV[e.to].country; if (o !== pickKey) nbs.add(o); }
  const cap = PROV[CBY[pickKey].capital].name;
  const rank = byDev.indexOf(pickKey) + 1;
  $('#menu').innerHTML = `
    <div class="nation-screen">
      <div class="nation-list">
        <div class="ns-head">Choose your Realm</div><div class="ns-orn">❧ ✦ ☙</div>
        ${stats.map(s => { const r = byDev.indexOf(s.k) + 1; return `<div class="ncard ${s.k === pickKey ? 'on' : ''}" data-act="pick" data-arg="${s.k}">
            ${shield(s.k, 26)}
            <div class="nc-main"><div class="nname">${esc(cname(s.k))}</div><div class="nsub">${fmtPop(s.dev)} people · ${s.n} provinces</div></div>
            <span class="nrank ${r <= 3 ? 'gp' : ''}" title="Power rank">${roman(r)}</span></div>`; }).join('')}
        <button class="mbtn small" data-act="m-back">‹ Back</button>
      </div>
      <div class="nation-info">
        <div class="ni-banner" style="--nc:${rgb(ccol(pickKey))}">${shield(pickKey, 64)}<div><div class="ni-name">${esc(cname(pickKey))}</div>
          <div class="ni-sub">${rank <= 3 ? 'A Great Power' : rank <= 6 ? 'A Secondary Power' : 'A Minor Realm'} of the world · capital ${esc(cap)}</div></div></div>
        <div class="ni-grid">
          <div><i>👪</i><b>${fmtPop(sel.dev)}</b><span>Population</span></div>
          <div><i>⚑</i><b>${sel.n}</b><span>Provinces</span></div>
          <div><i>▣</i><b>${sel.cities}</b><span>Cities &amp; states</span></div>
          <div><i>⚔</i><b>${sel.div}</b><span>Armies</span></div>
          <div><i>♛</i><b>${roman(rank)} <small>of 10</small></b><span>Power rank</span></div>
          <div><i>✎</i><b>${esc(CULTURE[pickKey])}</b><span>Culture</span></div>
        </div>
        <div class="ni-sec"><div class="ni-h">Neighbours</div><div class="ni-nb">${[...nbs].map(k => `<span class="ni-chip" data-act="pick" data-arg="${k}">${chip(k)}${esc(cname(k))}</span>`).join('') || '<span class="muted">None — an island realm</span>'}</div></div>
        <div class="ni-sec"><div class="ni-h">Character of its court</div><div class="ni-pers"><b>${DEFAULT_PERS[pickKey]}</b> — ${ps.desc} <small class="muted">(used when the AI plays it)</small></div></div>
        <div class="ni-desc">Nation histories, ideas and unique traits will be added later.</div>
        <button class="mbtn gold" data-act="m-start">Play as ${esc(cname(pickKey))}</button>
      </div>
    </div>`;
  if (VIEW.hi !== pickKey) {
    VIEW.hi = pickKey; renderAll();
    const ps2 = PROV.filter(p => p.country === pickKey);
    const box = [Math.min(...ps2.map(p => p.bbox[0])), Math.min(...ps2.map(p => p.bbox[1])), Math.max(...ps2.map(p => p.bbox[2])), Math.max(...ps2.map(p => p.bbox[3]))];
    const pad = 25; box[0] -= pad; box[1] -= pad; box[2] += pad; box[3] += pad;
    // the two panels cover the left ~800px: fit the nation into the space to their right
    const free = Math.max(300, CW - 820), z = Math.min(free / ((box[2] - box[0]) * S), (CH - 80) / ((box[3] - box[1]) * S), 4);
    VIEW.z = z; VIEW.x = (box[0] + box[2]) / 2 * S - (820 + free / 2) / z; VIEW.y = (box[1] + box[3]) / 2 * S - CH / 2 / z;
    clampView(CW, CH);
  }
}
function startGame(player) {
  newGame(player);
  inMenu = false; paused = true; VIEW.hi = null; VIEW.sel = null; VIEW.selDots.clear(); VIEW.viewer = null; NW.tab = null; NW.scope = { kind: 'nation' }; NW.open = {}; NW.k = null;
  $('#menu').classList.add('hidden'); $('#hud').classList.remove('hidden');
  $('#log-list').innerHTML = ''; G.log.forEach(addLogLine);
  lastHTML = {};
  buildHash(); computeSupply(); aiDaily();
  renderAll(); ctrlAllDirty = true;
  if (player) { const b = PROV.filter((p, i) => G.owner[i] === player); const box = [Math.min(...b.map(p => p.bbox[0])) - 150, Math.min(...b.map(p => p.bbox[1])) - 150, Math.max(...b.map(p => p.bbox[2])) + 150, Math.max(...b.map(p => p.bbox[3])) + 150]; fitView(CW, CH, box); leftCtx = { type: 'country', k: player }; }
  else { fitView(CW, CH); leftCtx = null; }
  rightTab = player ? 'military' : 'diplomacy';
  refreshUI(true);
  toast(player ? `You lead ${cname(player)}. The game is paused — press Space or ▶ to begin.` : 'Observer mode. Press Space or ▶ to begin.');
}

// ---------- refresh ----------
function refreshUI(force) {
  if (!G) return;
  if (force) lastHTML = {};
  const pl = G.player;
  // top bar
  let tb = '';
  if (pl) {
    const c = G.c[pl];
    tb = `<span class="nflag" style="background:${rgb(ccol(pl))}" data-tip="Your nation's flag"></span><b class="tb-name" data-act="country" data-arg="${pl}" data-tip="${esc(cname(pl))} — click to open your nation's overview">${esc(cname(pl))}</b>
      <span class="res" data-tip="Treasury: ${fmt(c.gold)} gold. Monthly balance ${(c.inc - c.upk).toFixed(1)} (income ${c.inc.toFixed(1)} − upkeep ${c.upk.toFixed(1)}). Gold pays for new armies and their upkeep.">💰 ${fmt(c.gold)} <small class="${c.inc - c.upk >= 0 ? 'pos' : 'neg'}">${c.inc - c.upk >= 0 ? '+' : ''}${(c.inc - c.upk).toFixed(1)}</small></span>
      <span class="res" data-tip="Population: ${fmtPop(nationPop(pl))} people. Open the Economy tab for taxes, factories and the world market.">👪 ${fmtPop(nationPop(pl))}</span>
      <span class="res" data-tip="Manpower: ${fmt(c.mp)} soldiers at home ready to form armies. Your soldier population grows by about ${fmt(Math.max(0, c.mpInc))} a month, up to ${Math.round(SOLDIER_SHARE * 100)}% of your own people counting the men already under arms. Each army needs ${fmt(DOT.men)} men, and healing wounded armies also uses men. Men killed in battle are lost from the population.">👥 ${fmt(c.mp)} <small class="${c.mpInc >= 0 ? 'pos' : 'neg'}">${c.mpInc >= 0 ? '+' : ''}${fmt(c.mpInc)}</small></span>
      <span class="res" data-tip="Armies: ${dotCount(pl)} in the field${c.queue.length ? `, ${c.queue.length} in training` : ''}. Each costs about ${armyCost(pl).toFixed(1)} gold per month.">⬤ ${dotCount(pl)}${c.queue.length ? ` <small>(+${c.queue.length})</small>` : ''}</span>
      <span class="res" data-tip="Cities held: ${citiesOf(pl, true).length} of ${citiesOf(pl, false).length}. Cities are the only places you can raise armies, and supply your armies in war.">▣ ${citiesOf(pl, true).length}</span>
      ${enemiesOf(pl).length ? `<span class="res war" data-tip="At war with ${esc(joinNames(enemiesOf(pl)))}">🔥 War</span>` : ''}`;
  } else tb = `<span class="nflag" style="background:#888"></span><b class="tb-name" data-tip="Observer mode: every nation is run by the AI. Click a nation to view it or take control.">Observer</b>${VIEW.viewer ? `<span class="res">Viewing ${cn(VIEW.viewer)}</span>` : ''}`;
  setHTML($('#tb-left'), tb);
  setHTML($('#tb-mid'), `<button class="tbtn ${paused ? 'on' : ''}" data-act="pause" data-tip="${paused ? 'Resume the game' : 'Pause the game'} (Space)">${paused ? '▶' : '❚❚'}</button>
    ${[1, 2, 3, 4, 5].map(s => `<button class="spd ${G.speed >= s ? 'on' : ''}" data-act="speed" data-arg="${s}" data-tip="Game speed ${s} of 5 (key ${s}) — about ${Math.round(HOURS_PER_SEC[s] * HSTEP / 24 * 10) / 10} days per second"></button>`).join('')}
    <span class="date ${paused ? 'paused' : ''}" data-tip="Current date">${dateStr(G.hour)}${paused ? ' · PAUSED' : ''}</span>`);
  setHTML($('#tb-right'), `
    <div class="modes">${NW_TABS.map(([t, i, n]) => `<button class="tbtn ${NW.tab === t ? 'on' : ''}" data-act="nw" data-arg="${t}" data-tip="${esc({ production: 'Production: your states, their factories and building new ones', nations: 'Nations: how the realms of the world compare', budget: 'Budget: taxes, tariffs, spending and the treasury', trade: 'Trade: the world market, prices and who makes and buys each good', population: 'Population: every group of people in your states and provinces' }[t])}">${i} ${n}</button>`).join('')}</div>
    ${pl ? `<button class="tbtn ${rightTab === 'military' ? 'on' : ''}" data-act="tab" data-arg="military" data-tip="Military: raise armies at your cities, see training and select your armies">Military</button>` : ''}
    <button class="tbtn ${rightTab === 'diplomacy' ? 'on' : ''}" data-act="tab" data-arg="diplomacy" data-tip="Diplomacy: every nation, their opinion of you, alliances, pacts and truces">Diplomacy</button>
    <button class="tbtn" data-act="menu" data-tip="Menu: save, load, newspapers, help, quit (Esc)">☰</button>`);
  renderLeft(); renderRight(); renderDivBar(); renderNW(); renderDock(); renderWarIcons(); renderWarPanel();
  if (window.recheckTip) window.recheckTip();
}

function renderLeft() {
  const el = $('#leftpanel');
  if (!leftCtx) { el.classList.add('hidden'); return; }
  el.classList.remove('hidden');
  let h = `<button class="xbtn" data-act="close-left">×</button>`;
  if (leftCtx.type === 'wild') {
    h += `<div class="ph">Wilderness</div><p class="muted">Untamed land beyond the realms. It cannot be colonized for now.</p>`;
  } else if (leftCtx.type === 'prov') {
    const p = leftCtx.p, P = PROV[p], ow = G.owner[p], T = TERRAIN[P.terrain];
    const cells = provCells[p], cnt = new Int32Array(NA); for (let i = 0; i < cells.length; i++) { const x = CTRL[cells[i]] - 1; if (x >= 0) cnt[x]++; }
    const occ = []; for (let x = 0; x < NA; x++) if (x !== OWNI[p] && cnt[x]) occ.push([ALL[x], Math.round(cnt[x] / cells.length * 100)]);
    const city = CITIES.findIndex(c => c.p === p);
    h += `<div class="ph">${G.c[ow].capital === p ? '★ ' : ''}${esc(P.name)}</div>
      <table class="kv">
        <tr><td>Owner</td><td>${cn(ow)}</td></tr>
        ${occ.map(([k, pct]) => `<tr><td>Occupied</td><td>${pct}% by ${cn(k)}</td></tr>`).join('')}
        <tr><td>Terrain</td><td>${T.name}</td></tr>
        ${city >= 0 ? `<tr><td>City</td><td>${esc(CITIES[city].name)} ${CITIES[city].cap ? '(capital)' : ''}${CITYCTRL[city] !== OWNI[p] ? ` · <span class="neg">held by ${esc(cname(ALL[CITYCTRL[city]]))}</span>` : ''}</td></tr>` : ''}
      </table>${provEconHTML(p)}
      <p class="muted small">Provinces only matter at the peace table — in war, land belongs to whoever's armies have walked over it.</p>`;
    if (G.player && city >= 0 && CITYCTRL[city] === CIDX[G.player]) {
      h += `<div class="btnrow"><button class="btn" data-act="recruit" data-arg="${city}" ${canRecruit(G.player) ? '' : 'disabled'}>Raise army here<small>${DOT.cost}💰 · ${fmt(DOT.men)}👥 · ${DOT.days} days</small></button></div>`;
    }
    h += `<div class="btnrow"><button class="btn ghost" data-act="country" data-arg="${ow}">View ${esc(cname(ow))} ›</button></div>`;
  } else if (leftCtx.type === 'country') {
    h += countryPanel(leftCtx.k);
  }
  setHTML(el, h);
}

function countryPanel(k) {
  const c = G.c[k], pl = G.player;
  if (!c.alive) return `<div class="ph">${chip(k)} ${esc(cname(k))}</div><p class="muted">This nation no longer exists.</p>`;
  const provs = provsOf(k);
  const allies = alliesOf(k), en = enemiesOf(k);
  let h = `<div class="ph"><span class="nflag" style="background:${rgb(ccol(k))}"></span>${esc(cname(k))}${k === pl ? ' <small class="muted">(you)</small>' : ''}</div>
    <table class="kv">
      <tr><td>Personality</td><td>${k === pl ? '<i>Player</i>' : esc(c.pers) + ' <small class="muted">(placeholder)</small>'}</td></tr>
      <tr><td>Provinces</td><td>${provs.length}</td></tr>
      ${countryEconRows(k)}
      <tr><td>Capital</td><td>${esc(PROV[c.capital].name)}</td></tr>
      <tr><td>Armies</td><td>${dotCount(k)} · strength ${Math.round(dotStrength(k))}</td></tr>
      <tr><td>Cities</td><td>${citiesOf(k, true).length} held of ${citiesOf(k, false).length}</td></tr>
      <tr><td>Treasury</td><td>${fmt(c.gold)} 💰 · ${fmt(c.mp)} 👥</td></tr>
      ${allies.length ? `<tr><td>Allies</td><td>${allies.map(cn).join(' ')}</td></tr>` : ''}
      ${en.length ? `<tr><td>At war with</td><td>${en.map(cn).join(' ')}</td></tr>` : ''}
    </table>`;
  if (pl && k !== pl) {
    const theirs = Math.round(rel(k, pl)), ours = Math.round(rel(pl, k));
    const status = atWar(pl, k) ? '<span class="tag red">At war</span>' : isAlly(pl, k) ? '<span class="tag blue">Allied</span>' : '';
    const nap = hasNap(pl, k) ? '<span class="tag teal">Non-aggression pact</span>' : '';
    const tr = truceUntil(pl, k) ? `<span class="tag yellow">Truce until ${dateStr(truceUntil(pl, k), true)}</span>` : '';
    const impr = G.c[pl].improve.includes(k);
    const cdw = canDeclareWar(pl, k);
    h += `<div class="sh">Relations</div>
      <div class="row">Their opinion of us: <b class="${theirs >= 0 ? 'pos' : 'neg'}">${theirs > 0 ? '+' : ''}${theirs}</b> · ours: ${ours > 0 ? '+' : ''}${ours}</div>
      <div class="row">${status} ${nap} ${tr}</div>
      <div class="btncol">
        <button class="btn" data-act="improve" data-arg="${k}">${impr ? 'Stop improving relations' : 'Improve relations <small>1💰/month</small>'}</button>
        ${isAlly(pl, k) ? `<button class="btn" data-act="break-ally" data-arg="${k}">Break alliance</button>` : `<button class="btn" data-act="ally" data-arg="${k}" ${atWar(pl, k) ? 'disabled' : ''}>Propose alliance</button>`}
        ${hasNap(pl, k) ? `<button class="btn" data-act="cancel-nap" data-arg="${k}">Cancel non-aggression pact</button>` : `<button class="btn" data-act="nap" data-arg="${k}" ${atWar(pl, k) || isAlly(pl, k) ? 'disabled' : ''}>Propose non-aggression pact</button>`}
        ${atWar(pl, k) ? `<button class="btn gold" data-act="peace" data-arg="${k}">Negotiate peace…</button>` : `<button class="btn red" data-act="war" data-arg="${k}" ${cdw ? `disabled title="${esc(cdw)}"` : ''}>Declare war</button>`}
        ${cdw && !atWar(pl, k) ? `<small class="muted">${esc(cdw)}</small>` : ''}
      </div>`;
  }
  if (!pl) {
    h += `<div class="btncol"><button class="btn" data-act="view-as" data-arg="${k}">${VIEW.viewer === k ? 'Stop viewing' : 'View diplomacy as ' + esc(cname(k))}</button>
      <button class="btn gold" data-act="take-control" data-arg="${k}">Play as ${esc(cname(k))}</button></div>`;
  }
  return h;
}

function renderRight() {
  const el = $('#rightpanel');
  if (!rightTab) { el.classList.add('hidden'); return; }
  el.classList.remove('hidden');
  let h = `<button class="xbtn" data-act="close-right">×</button>`;
  const pl = G.player;
  if (rightTab === 'military' && pl) {
    const c = G.c[pl];
    const own = citiesOf(pl, true);
    h += `<div class="ph">Army</div>
      <div class="row muted">Income ${c.inc.toFixed(1)} · upkeep ${c.upk.toFixed(1)} per month</div>
      <div class="row muted small">Each army costs ${DOT.cost}💰 and ${fmt(DOT.men)} soldiers, trains for ${DOT.days} days and costs about ${armyCost(pl).toFixed(1)}💰/month. Healing wounded armies also uses soldiers.</div>
      <div class="row">Soldiers at home: <b>${fmt(c.mp)}</b> <small class="${c.mpInc >= 0 ? 'pos' : 'neg'}">(${c.mpInc >= 0 ? '+' : ''}${fmt(c.mpInc)} last month)</small></div>
      <div class="sh">Raise armies at a city</div>
      ${own.length ? own.map(ci => { const q = c.queue.filter(it => it.city === ci).length; return `<div class="qrow"><span>${CITIES[ci].p === c.capital ? '★ ' : ''}${esc(CITIES[ci].name)}${q ? ` <small class="muted">(${q} training)</small>` : ''}</span>
        <button class="mini" data-act="recruit" data-arg="${ci}" ${canRecruit(pl) ? '' : 'disabled'}>+1</button><button class="mini" data-act="recruit5" data-arg="${ci}" ${c.gold >= DOT.cost * 5 && c.mp >= DOT.men * 5 ? '' : 'disabled'}>+5</button><button class="mini" data-act="goto-city" data-arg="${ci}">View</button></div>`; }).join('') : '<p class="muted">We hold no cities — we cannot raise armies!</p>'}`;
    if (c.queue.length) {
      h += `<div class="sh">Training</div>` + c.queue.map((it, i) => `<div class="qrow"><span>${esc(CITIES[it.city].name)}</span>
        <span class="bar"><i style="width:${(1 - it.days / it.total) * 100}%"></i></span><small>${it.days}d</small><button class="mini" data-act="cancel-q" data-arg="${i}">×</button></div>`).join('');
    }
    const mine = dotsOf(pl);
    const idle = mine.filter(d => !d.path.length).length, hurt = mine.filter(d => d.hp < 50).length;
    h += `<div class="sh">Armies</div><div class="row">${mine.length} armies · ${idle} idle · ${hurt} badly hurt</div>
      <div class="btnrow"><button class="mini" data-act="sel-all">Select all</button><button class="mini" data-act="sel-idle">Select idle</button><button class="mini" data-act="sel-hurt">Select hurt</button></div>
      <p class="muted small">Click an army, or Shift-drag a box, to select. Right-click to move; right-drag to spread armies along a line. Armies paint the land they cross, heal inside your territory and starve if cut off from your cities.</p>`;
  } else if (rightTab === 'diplomacy') {
    h += `<div class="ph">Diplomacy</div>`;
    const me = pl || VIEW.viewer;
    const list = CKEYS.filter(k => k !== pl).sort((a, b) => nationPop(b) - nationPop(a));
    h += `<table class="dtab"><tr><th></th><th>Nation</th><th>${me ? 'Opinion' : 'Army'}</th><th>Status</th></tr>` + list.map(k => {
      const c = G.c[k];
      if (!c.alive) return `<tr class="dead"><td>${chip(k)}</td><td>${esc(cname(k))}</td><td>—</td><td>Gone</td></tr>`;
      let st = '';
      if (me && k !== me) {
        if (atWar(me, k)) st += '<span class="tag red">War</span>';
        if (isAlly(me, k)) st += '<span class="tag blue">Ally</span>';
        if (hasNap(me, k)) st += '<span class="tag teal">NAP</span>';
        if (truceUntil(me, k)) st += '<span class="tag yellow">Truce</span>';
        if (pl && G.c[pl].improve.includes(k)) st += '<span class="tag green">↑</span>';
      } else if (enemiesOf(k).length) st = '<span class="tag red">At war</span>';
      const op = me && k !== me ? Math.round(rel(k, me)) : null;
      return `<tr data-act="country" data-arg="${k}" class="click"><td>${chip(k)}</td><td>${esc(cname(k))}</td><td>${op == null ? dotCount(k) : `<span class="${op >= 0 ? 'pos' : 'neg'}">${op > 0 ? '+' : ''}${op}</span>`}</td><td>${st}</td></tr>`;
    }).join('') + `</table><p class="muted small">Click a nation for diplomatic actions.</p>`;
  } else if (rightTab === 'wars') {
    h += `<div class="ph">Wars</div>`;
    if (!G.wars.length) h += `<p class="muted">The realms are at peace.</p>`;
    for (const w of G.wars) {
      const months = Math.floor((G.hour - w.start) / 720);
      h += `<div class="warcard"><div class="wname">${esc(w.name)} <small class="muted">${months} months</small></div>
        <div class="wsides"><div>${w.att.map(cn).join('<br>')}</div><div class="vs">vs</div><div>${w.def.map(cn).join('<br>')}</div></div>`;
      if (pl && (w.att.includes(pl) || w.def.includes(pl))) {
        const opp = w.att.includes(pl) ? w.def : w.att;
        h += opp.map(o => { const ws = warScore(pl, o); return `<div class="row">vs ${cn(o)}: war score <b class="${ws >= 0 ? 'pos' : 'neg'}">${ws > 0 ? '+' : ''}${ws}</b> <small class="${wsTrend(pl, o) >= 0 ? 'pos' : 'neg'}" title="Change per day from land and cities held">${wsTrend(pl, o) >= 0 ? '▲' : '▼'}${Math.abs(wsTrend(pl, o)).toFixed(2)}/day</small> <button class="mini" data-act="peace" data-arg="${o}">Peace…</button></div>`; }).join('');
      } else {
        h += `<div class="row muted small">Score: ${esc(cname(w.la))} ${warScore(w.la, w.ld) > 0 ? '+' : ''}${warScore(w.la, w.ld)}</div>`;
      }
      h += `</div>`;
    }
  }
  setHTML(el, h);
}

function renderDivBar() {
  const el = $('#divbar');
  const sel = G.dots.filter(d => VIEW.selDots.has(d.id));
  if (!G.player || !sel.length) { el.classList.add('hidden'); return; }
  el.classList.remove('hidden');
  let hp = 0, eng = 0; sel.forEach(d => { hp += d.hp; if (d.eng) eng++; }); const men = Math.round(hp * DOT.men / 100); hp /= sel.length;
  setHTML(el, `<div class="db-main"><b>${sel.length} arm${sel.length > 1 ? 'ies' : 'y'} selected</b>
      <span>Men <span class="bar sm"><i style="width:${hp}%;background:#5fd35f"></i></span> ${men.toLocaleString('en-US')} / ${(sel.length * DOT.men).toLocaleString('en-US')}</span>
      ${eng ? `<span class="neg">${eng} in battle</span>` : ''}
      <span class="muted small">Right-click: move · right-drag: form a line</span></div>
    <div class="db-acts">
      <button class="btn" data-act="stop">Halt</button>
      <button class="btn" data-act="send-home">Retreat to nearest city</button>
      <button class="btn" data-act="deselect">Deselect</button>
      <button class="btn red" data-act="disband">Disband</button>
    </div>`);
}

// ---------- log & toasts ----------
function addLogLine(e) {
  const box = $('#log-list'); if (!box) return;
  const div = document.createElement('div'); div.className = 'logline lg-' + e.type;
  div.innerHTML = `<small>${dateStr(e.h, true)}</small> ${esc(e.text)}`;
  box.prepend(div);
  while (box.children.length > 60) box.lastChild.remove();
}
onLog = e => {
  addLogLine(e);
  if (inMenu) return;
  const me = G.player;
  if (e.type === 'cap') { if (me && e.keys.includes(me)) toast(e.text, 'war'); return; }
  if ((e.type === 'war' || e.type === 'peace') && (e.text.includes('declared war') || e.text.includes('ceased') || e.type === 'peace' || (me && e.keys.includes(me)))) toast(e.text, e.type);
};
function toast(text, type) {
  const t = document.createElement('div'); t.className = 'toast ' + (type || ''); t.textContent = text;
  $('#toasts').appendChild(t);
  setTimeout(() => t.classList.add('out'), 4500); setTimeout(() => t.remove(), 5200);
  while ($('#toasts').children.length > 5) $('#toasts').firstChild.remove();
}
onChange = (kind, d) => { if (kind === 'diplo') frontDirty = true; if (kind === 'diplo' && VIEW.mode === 'diplomatic') { markAllDirty(); ctrlAllDirty = true; } if (kind === 'dot' && d) VIEW.selDots.delete(d.id); if (kind === 'econ') { if (ECON_MODES.includes(VIEW.mode)) markAllDirty(); NW.key = ''; refreshUI(); } };

// ---------- popups ----------
onPopup = p => {
  if (!G || (!G.player && p.type !== 'info')) return;
  if (!G.player) return;
  popupQueue.push(p); if (!modalOpen) nextPopup();
};
function nextPopup() {
  const p = popupQueue.shift(); if (!p) { modalOpen = false; $('#modal').classList.add('hidden'); return; }
  const k = p.from;
  if (p.type === 'alliance') openModal(`<div class="mh">${chip(k)} Alliance proposal</div><p>${esc(cname(k))} proposes a defensive alliance with us. Allies are called to arms when either is attacked.</p>
     <div class="btnrow end"><button class="btn" data-act="pp-no">Decline</button><button class="btn gold" data-act="pp-ally" data-arg="${k}">Accept</button></div>`);
  else if (p.type === 'nap') openModal(`<div class="mh">${chip(k)} Non-aggression pact</div><p>${esc(cname(k))} proposes a non-aggression pact. Neither of us could declare war on the other while it lasts.</p>
     <div class="btnrow end"><button class="btn" data-act="pp-no">Decline</button><button class="btn gold" data-act="pp-nap" data-arg="${k}">Accept</button></div>`);
  else if (p.type === 'cta') {
    const w = G.wars.find(w => w.id === p.war); if (!w) return nextPopup();
    const enemy = p.side === 'def' ? w.la : w.ld;
    openModal(`<div class="mh">${chip(k)} Call to arms</div><p>Our ally ${esc(cname(k))} calls on us to join the <b>${esc(w.name)}</b> against ${esc(cname(enemy))}.</p>
     <p class="muted small">${p.side === 'def' ? 'Refusing will end our alliance.' : 'This is an offensive war; refusing has no penalty.'}</p>
     <div class="btnrow end"><button class="btn" data-act="pp-cta-no" data-arg="${p.war}|${p.side}|${k}">Refuse</button><button class="btn red" data-act="pp-cta-yes" data-arg="${p.war}|${p.side}">Join the war</button></div>`);
  } else if (p.type === 'peace') {
    if (!warBetween(k, G.player)) return nextPopup();
    window._pp = p;
    const lines = [];
    if (p.xGets.length) lines.push(`<p>They demand: <b>${p.xGets.map(q => esc(PROV[q].name)).join(', ')}</b></p>`);
    if (p.rGets.length) lines.push(`<p>They offer to cede: <b>${p.rGets.map(q => esc(PROV[q].name)).join(', ')}</b></p>`);
    if (!lines.length) lines.push('<p>They offer a <b>white peace</b> — all occupied land is returned.</p>');
    openModal(`<div class="mh">${chip(k)} Peace offer from ${esc(cname(k))}</div>${lines.join('')}
      <p class="muted small">War score (ours vs them): ${warScore(G.player, k)}. A peace brings a 5-year truce.</p>
      <div class="btnrow end"><button class="btn" data-act="pp-no">Refuse</button><button class="btn gold" data-act="pp-peace">Accept peace</button></div>`);
  } else if (p.type === 'info') openModal(`<div class="mh">${esc(p.title)}</div><p>${esc(p.text)}</p><div class="btnrow end"><button class="btn gold" data-act="pp-no">OK</button></div>`);
  else if (p.type === 'gameover') openModal(`<div class="mh">Our nation has fallen</div><p>${esc(cname(G.player))} has been wiped from the map.</p>
     <div class="btnrow end"><button class="btn" data-act="go-observe">Keep watching (observer)</button><button class="btn gold" data-act="mainmenu">Main menu</button></div>`);
}
function openModal(html, cls) { modalOpen = true; $('#modal').classList.remove('hidden'); $('#modal-box').className = cls || ''; $('#modal-box').innerHTML = html; }
function closeModal() { modalOpen = false; $('#modal').classList.add('hidden'); if (popupQueue.length && G && G.player) nextPopup(); }

// ---------- peace dialog ----------
let peaceSel = null;
function openPeace(o) {
  const pl = G.player;
  peaceSel = { o, xGets: new Set(), rGets: new Set() };
  peaceSel.xGets = new Set(validTransfers(pl, provsOf(o).filter(p => provHeldBy(p, pl) >= 0.5)));
  drawPeace();
}
function drawPeace() {
  const pl = G.player, o = peaceSel.o;
  const dem = provsOf(o).map(p => [p, provHeldBy(p, pl)]).sort((a, b) => b[1] - a[1] || provPop(b[0]) - provPop(a[0]));
  const ced = provsOf(pl).map(p => [p, provHeldBy(p, o)]).filter(x => x[1] > 0).sort((a, b) => b[1] - a[1]);
  // drop picks that are no longer reachable (e.g. the province linking them to our border was unticked)
  peaceSel.xGets = new Set(validTransfers(pl, [...peaceSel.xGets])); peaceSel.rGets = new Set(validTransfers(o, [...peaceSel.rGets]));
  const xg = [...peaceSel.xGets], rg = [...peaceSel.rGets];
  const acc = peaceAcceptance(o, pl, xg, rg);
  const ws = warScore(pl, o);
  const cost = xg.reduce((s, p) => s + provCost(o, p, pl), 0);
  const scrollTop = $('#pcols') ? [$('#pcol-a').scrollTop, $('#pcol-b').scrollTop] : [0, 0];
  openModal(`<div class="mh">Peace with ${chip(o)} ${esc(cname(o))}</div>
    <div class="row">War score: <b class="${ws >= 0 ? 'pos' : 'neg'}">${ws > 0 ? '+' : ''}${ws}</b> · demands cost <b>${Math.round(cost)}</b>
      <button class="mini" data-act="pd-held">Select land we hold</button><button class="mini" data-act="pd-none">Clear</button></div>
    <div class="pcols" id="pcols">
      <div id="pcol-a"><div class="sh">Demand provinces <small class="muted">(cost · we hold)</small></div>${dem.map(([p, f]) => { const ok = peaceSel.xGets.has(p) || reachableBy(pl, p, peaceSel.xGets); return `<label class="pl ${ok ? '' : 'dis'}" ${ok ? '' : 'data-tip="We neither border this province nor can reach it by sea. Take a neighbouring province first."'}><input type="checkbox" data-chg="pd" value="${p}" ${peaceSel.xGets.has(p) ? 'checked' : ''} ${ok ? '' : 'disabled'}> ${esc(PROV[p].name)} <small class="muted">${Math.round(provCost(o, p, pl))} · ${Math.round(f * 100)}%</small></label>`; }).join('')}</div>
      <div id="pcol-b"><div class="sh">Cede provinces <small class="muted">(they hold)</small></div>${ced.length ? ced.map(([p, f]) => { const ok = peaceSel.rGets.has(p) || reachableBy(o, p, peaceSel.rGets); return `<label class="pl ${ok ? '' : 'dis'}"><input type="checkbox" data-chg="pc" value="${p}" ${peaceSel.rGets.has(p) ? 'checked' : ''} ${ok ? '' : 'disabled'}> ${esc(PROV[p].name)} <small class="muted">${Math.round(f * 100)}%</small></label>`; }).join('') : '<p class="muted small">They hold none of our land.</p>'}</div>
    </div>
    <div class="verdict ${acc.ok ? 'pos' : 'neg'}">${acc.ok ? '✔ They are likely to accept.' : '✘ They will refuse these terms.'} <small class="muted">(value ${acc.net}, they require ${acc.need})</small></div>
    <p class="muted small">You can demand a province if you border it, border another province you're taking in this treaty, or both of you have a coastline (reach by sea). Each costs war score by its share of the loser's population — cheaper if you hold most of it.</p>
    <div class="btnrow end"><button class="btn" data-act="peace-cancel">Cancel</button><button class="btn" data-act="peace-white">White peace</button><button class="btn gold" data-act="peace-send">Send offer</button></div>`);
  $('#pcol-a').scrollTop = scrollTop[0]; $('#pcol-b').scrollTop = scrollTop[1];
}
function sendPeace(white) {
  const pl = G.player, o = peaceSel.o;
  const xg = white ? [] : [...peaceSel.xGets], rg = white ? [] : [...peaceSel.rGets];
  const acc = peaceAcceptance(o, pl, xg, rg);
  closeModal();
  if (acc.ok) { concludePeace(pl, o, xg, rg); toast(`${cname(o)} accepted the peace.`, 'peace'); }
  else toast(`${cname(o)} refused our terms.`, 'bad');
  peaceSel = null; refreshUI(true);
}

// ---------- save / load ----------
function saveSlots() { return [0, 1, 2].map(i => { try { const m = JSON.parse(localStorage.getItem('tencrowns_meta_' + i) || 'null'); return m; } catch (e) { return null; } }); }
function openSaveLoad(mode) {
  const slots = saveSlots();
  openModal(`<div class="mh">${mode === 'save' ? 'Save game' : 'Load game'}</div>
    ${slots.map((m, i) => `<div class="slot"><div><b>Slot ${i + 1}</b><br><small class="muted">${m ? `${esc(m.who)} · ${esc(m.date)} · saved ${esc(m.when)}` : 'Empty'}</small></div>
      ${mode === 'save' ? `<button class="btn gold" data-act="do-save" data-arg="${i}">Save</button>` : `<button class="btn gold" data-act="do-load" data-arg="${i}" ${m ? '' : 'disabled'}>Load</button>`}</div>`).join('')}
    <div class="btnrow">${mode === 'save' ? `<button class="btn" data-act="export">Export save code…</button>` : `<button class="btn" data-act="import">Import…</button>`}
    <span style="flex:1"></span><button class="btn" data-act="${inMenu ? 'close-modal' : 'open-menu'}">Back</button></div>`);
}
function doSave(i) {
  try {
    localStorage.setItem('tencrowns_save_' + i, serialize());
    localStorage.setItem('tencrowns_meta_' + i, JSON.stringify({ who: G.player ? cname(G.player) : 'Observer', date: dateStr(G.hour, true), when: new Date().toLocaleString() }));
    closeModal(); toast('Game saved to slot ' + (i + 1) + '.');
  } catch (e) { toast('Could not save in this browser: ' + e.message, 'bad'); }
}
function loadFromString(s) {
  try {
    deserialize(s);
    inMenu = false; paused = true; VIEW.sel = null; VIEW.selDots.clear(); VIEW.hi = null; VIEW.viewer = null;
    $('#menu').classList.add('hidden'); $('#hud').classList.remove('hidden');
    $('#log-list').innerHTML = ''; G.log.forEach(addLogLine);
    renderAll(); buildHash();
    leftCtx = G.player ? { type: 'country', k: G.player } : null; rightTab = G.player ? 'military' : 'diplomacy';
    closeModal(); fitView(CW, CH); refreshUI(true); toast('Game loaded — paused.');
  } catch (e) { toast('Load failed: ' + e.message, 'bad'); }
}
function doLoad(i) { let s = null; try { s = localStorage.getItem('tencrowns_save_' + i); } catch (e) { } if (s) loadFromString(s); }
function doExport() {
  openModal(`<div class="mh">Export save code</div><p class="small muted">Copy this text and keep it somewhere safe. Use “Import” on the Load screen to restore it.</p>
    <textarea id="savecode" readonly style="width:100%;height:160px;background:#16130f;color:var(--text);border:1px solid var(--line);font:11px monospace">${esc(serialize())}</textarea>
    <div class="btnrow end"><button class="btn" data-act="open-menu">Back</button><button class="btn gold" data-act="copy-save">Copy</button></div>`);
}
function doImport() {
  openModal(`<div class="mh">Import save</div><p class="small muted">Paste a save code, or choose a saved .json file.</p>
    <textarea id="savecode" style="width:100%;height:140px;background:#16130f;color:var(--text);border:1px solid var(--line);font:11px monospace"></textarea>
    <div class="btnrow"><input type="file" id="savefile" accept=".json,application/json,text/plain"><span style="flex:1"></span>
    <button class="btn" data-act="${inMenu ? 'close-modal' : 'open-menu'}">Back</button><button class="btn gold" data-act="import-go">Load</button></div>`);
  $('#savefile').onchange = e => { const f = e.target.files[0]; if (!f) return; const r = new FileReader(); r.onload = () => loadFromString(r.result); r.readAsText(f); };
}
function openGameMenu() {
  openModal(`<div class="mh">Menu</div><div class="btncol">
    <button class="btn" data-act="close-modal">Resume</button>
    <button class="btn" data-act="save">Save game</button>
    <button class="btn" data-act="load">Load game</button>
    <button class="btn" data-act="help">How to play</button>
    <button class="btn red" data-act="mainmenu">Quit to main menu</button></div>`);
}
function openHelp() {
  openModal(`<div class="mh">How to play</div><div class="help">
    <p><b>Time</b> — Space pauses; keys 1–5 set speed. Popups pause the game.</p>
    <p><b>Map</b> — Drag to pan (or WASD / arrow keys), mouse wheel to zoom. Pick a map mode with the icons in the bottom-right corner: Political, Terrain, Diplomatic, States, Population, Culture, Unrest or Resources. Hover over a province to see details for the current map mode. The record beside them opens the music menu, and the newspaper icon turns newspapers on or off.</p>
    <p><b>Armies</b> — Each dot is an army. Click one to select it, Shift-click to add, Shift-drag a box to select many (Ctrl+A selects all). Right-click to move; right-drag to spread the selected armies along a line.</p>
    <p><b>Territory</b> — In war, armies paint the enemy land they walk over. Land cut off from its owner's cities collapses to the surrounding enemy.</p>
    <p><b>Combat</b> — Armies fight when they touch. The pie shows health. Several armies ganging up on one win fast. Forests, hills and mountains help the defender; attacking out of a river is weak; armies near their own cities defend better.</p>
    <p><b>Supply</b> — Armies heal slowly inside friendly territory (fastest while standing still). Armies cut off from all your cities slowly starve. Pull hurt armies back and swap in fresh ones.</p>
    <p><b>Mountains</b> — Dark rocky cores are impassable; the slopes around them are slow and good for defence. Wilderness and sea cannot be crossed.</p>
    <p><b>Population</b> — Every province holds people of five kinds: farmers and labourers work the land and mines, craftsmen staff factories, soldiers fill your armies and clergy keep the peace. Each group has a culture: your own people are fully loyal, foreign peoples pay less tax and are quicker to anger, but slowly assimilate (faster with well-funded clergy).</p>
    <p><b>Economy</b> — Each province produces one raw good, sold on a shared world market where prices follow supply and demand. Every city heads a <i>state</i> of the provinces around it (thicker borders on the map). Factories can only be built in cities, and the craftsmen of the whole state work them; they turn raw goods into lumber, clothes, steel and arms. Peace deals still trade single provinces. People spend their wages on life needs (food), everyday needs (clothes, lumber) and luxuries. Your gold comes from taxes, tariffs and factory profits; armies cost upkeep plus arms and clothes at market prices. The Production, Budget, Trade and Population buttons in the top bar open the nation ledgers.</p>
    <p><b>Unrest</b> — Hungry, over-taxed, occupied or foreign people grow militant. When enough of a province is militant, rebel armies (grey) rise and march on your cities. If they take your capital you are forced to give in. Unhappy people also migrate, at home or abroad, keeping their culture.</p>
    <p><b>Manpower</b> — Your soldier population is your manpower: every army takes 1,000 of them, healing uses more, and men killed in battle are gone for good. Soldiers are drawn from your own people up to ${Math.round(SOLDIER_SHARE * 100)}% of them, counting the men already in the field.</p>
    <p><b>Diplomacy &amp; peace</b> — Alliances, non-aggression pacts and wars work as before. At the peace table you may demand <i>any</i> enemy province; each costs war score. War score builds up day by day: occupied land and held cities add points every day (capitals most), liberated cities take back the points their capture earned, and destroyed armies add points at once.</p></div>
    <div class="btnrow end"><button class="btn gold" data-act="${inMenu ? 'close-modal' : 'open-menu'}">Back</button></div>`);
}

// ---------- actions ----------
function setPaused(v) { paused = v; refreshUI(); }
function act(a, arg, el, ev) {
  const pl = G && G.player;
  if (dockAct(a, arg) || (G && warAct(a, arg))) return;
  if (G && !inMenu && nwAct(a, arg)) return;
  switch (a) {
    case 'm-single': pickKey = pickKey || 'DRI'; showNationSelect(); break;
    case 'm-observer': startGame(null); break;
    case 'm-load': openSaveLoad('load'); break;
    case 'm-back': VIEW.hi = null; showMainMenu(); break;
    case 'pick': pickKey = arg; showNationSelect(); break;
    case 'm-start': startGame(pickKey); break;
    case 'pause': setPaused(!paused); break;
    case 'speed': G.speed = +arg; if (paused) paused = false; refreshUI(); break;
    case 'mode': VIEW.mode = arg; renderAll(); ctrlAllDirty = true; refreshUI(); break;
    case 'goto-prov': { const P = PROV[+arg]; VIEW.z = Math.max(VIEW.z, 1.2); VIEW.x = P.cx * S - CW / 2 / VIEW.z; VIEW.y = P.cy * S - CH / 2 / VIEW.z; clampView(CW, CH); VIEW.sel = +arg; leftCtx = { type: 'prov', p: +arg }; refreshUI(); break; }
    case 'tab': rightTab = rightTab === arg ? null : arg; refreshUI(true); break;
    case 'close-left': leftCtx = null; VIEW.sel = null; refreshUI(); break;
    case 'close-right': rightTab = null; refreshUI(); break;
    case 'country': if (G) { leftCtx = { type: 'country', k: arg }; refreshUI(true); } break;
    case 'menu': openGameMenu(); break;
    case 'open-menu': openGameMenu(); break;
    case 'close-modal': closeModal(); break;
    case 'news-close': closeModal(); break;
    case 'toggle-news': setNews(!newsOn); toast(newsOn ? 'Newspapers on.' : 'Newspapers off.'); renderDock(); break;
    case 'save': openSaveLoad('save'); break;
    case 'load': openSaveLoad('load'); break;
    case 'do-save': doSave(+arg); break;
    case 'do-load': doLoad(+arg); break;
    case 'export': doExport(); break;
    case 'import': doImport(); break;
    case 'import-go': { const v = $('#savecode').value.trim(); if (v) loadFromString(v); break; }
    case 'copy-save': { const t = $('#savecode'); t.select(); try { navigator.clipboard.writeText(t.value).then(() => toast('Save code copied.'), () => toast('Select the text and copy it manually.', 'bad')); } catch (e) { toast('Select the text and copy it manually.', 'bad'); } break; }
    case 'help': openHelp(); break;
    case 'mainmenu': popupQueue.length = 0; newsQueue.length = 0; closeModal(); showMainMenu(); break;
    case 'go-observe': G.player = null; popupQueue.length = 0; closeModal(); VIEW.selDots.clear(); rightTab = 'diplomacy'; refreshUI(true); break;
    case 'recruit': if (recruit(pl, +arg)) toast(`Army raising at ${CITIES[+arg].name}.`); else toast(G.c[pl].mp < DOT.men ? 'Not enough manpower.' : 'Not enough gold.', 'bad'); refreshUI(true); break;
    case 'recruit5': { let n = 0; for (let i = 0; i < 5; i++) if (recruit(pl, +arg)) n++; toast(`${n} armies raising at ${CITIES[+arg].name}.`); refreshUI(true); break; }
    case 'goto-city': { const ct = CITIES[+arg]; VIEW.z = Math.max(VIEW.z, 1.2); VIEW.x = ct.x * S - CW / 2 / VIEW.z; VIEW.y = ct.y * S - CH / 2 / VIEW.z; clampView(CW, CH); break; }
    case 'cancel-q': cancelRecruit(pl, +arg); refreshUI(true); break;
    case 'sel-all': VIEW.selDots = new Set(G.dots.filter(d => d.o === pl).map(d => d.id)); refreshUI(true); break;
    case 'sel-idle': VIEW.selDots = new Set(G.dots.filter(d => d.o === pl && !d.path.length).map(d => d.id)); refreshUI(true); break;
    case 'sel-hurt': VIEW.selDots = new Set(G.dots.filter(d => d.o === pl && d.hp < 50).map(d => d.id)); refreshUI(true); break;
    case 'stop': for (const d of G.dots) if (VIEW.selDots.has(d.id)) { d.path = []; } refreshUI(true); break;
    case 'send-home': {
      const own = citiesOf(pl, true);
      for (const d of G.dots) if (VIEW.selDots.has(d.id) && own.length) { let b = own[0], bd = 1e9; for (const ci of own) { const q = Math.hypot(CITIES[ci].x - d.x, CITIES[ci].y - d.y); if (q < bd) { bd = q; b = ci; } } orderDot(d, CITIES[b].x + (Math.random() - 0.5) * 10, CITIES[b].y + (Math.random() - 0.5) * 10); }
      refreshUI(true); break;
    }
    case 'deselect': VIEW.selDots.clear(); refreshUI(true); break;
    case 'disband': {
      const n = VIEW.selDots.size;
      openModal(`<div class="mh">Disband ${n} arm${n > 1 ? 'ies' : 'y'}?</div><p>They will be gone for good, saving their upkeep.</p><div class="btnrow end"><button class="btn" data-act="close-modal">Cancel</button><button class="btn red" data-act="disband-yes">Disband</button></div>`);
      break;
    }
    case 'disband-yes': G.dots = G.dots.filter(d => !(VIEW.selDots.has(d.id) && d.o === pl)); VIEW.selDots.clear(); closeModal(); refreshUI(true); break;
    case 'improve': { const c = G.c[pl]; if (c.improve.includes(arg)) c.improve = c.improve.filter(x => x !== arg); else if (c.improve.length < 3) c.improve.push(arg); else toast('You can improve relations with at most 3 nations at once.', 'bad'); refreshUI(true); break; }
    case 'ally': if (aiAcceptAlliance(arg, pl)) { makeAlliance(pl, arg); toast(`${cname(arg)} accepted our alliance!`, 'good'); } else toast(`${cname(arg)} declined the alliance (opinion too low or other commitments).`, 'bad'); refreshUI(true); break;
    case 'break-ally': breakAlliance(pl, arg); refreshUI(true); break;
    case 'nap': if (aiAcceptNap(arg, pl)) { makeNap(pl, arg); toast(`${cname(arg)} signed a non-aggression pact.`, 'good'); } else toast(`${cname(arg)} declined the pact.`, 'bad'); refreshUI(true); break;
    case 'cancel-nap': cancelNap(pl, arg); refreshUI(true); break;
    case 'war': {
      const allies = alliesOf(arg).filter(x => x !== pl && !isAlly(x, pl));
      openModal(`<div class="mh">Declare war on ${chip(arg)} ${esc(cname(arg))}?</div>
        <p>${allies.length ? `Their allies ${allies.map(k => esc(cname(k))).join(', ')} will likely join the war.` : 'They have no allies to call.'}</p>
        <p>${alliesOf(pl).length ? `Our allies (${alliesOf(pl).map(k => esc(cname(k))).join(', ')}) will be called to arms.` : ''}</p>
        <p class="muted small">Other nations will think less of us. Their armies: ${dotCount(arg)} · ours: ${dotCount(pl)}</p>
        <div class="btnrow end"><button class="btn" data-act="close-modal">Cancel</button><button class="btn red" data-act="war-yes" data-arg="${arg}">Declare war</button></div>`);
      break;
    }
    case 'war-yes': closeModal(); declareWar(pl, arg); refreshUI(true); break;
    case 'pd-held': peaceSel.xGets = new Set(validTransfers(pl, [...peaceSel.xGets, ...provsOf(peaceSel.o).filter(p => provHeldBy(p, pl) >= 0.5)])); drawPeace(); break;
    case 'pd-none': peaceSel.xGets.clear(); peaceSel.rGets.clear(); drawPeace(); break;
    case 'peace': computeWarScores(); openPeace(arg); break;
    case 'peace-cancel': closeModal(); peaceSel = null; break;
    case 'peace-white': sendPeace(true); break;
    case 'peace-send': sendPeace(false); break;
    case 'pp-no': nextPopup(); break;
    case 'pp-ally': makeAlliance(arg, pl); nextPopup(); break;
    case 'pp-nap': makeNap(arg, pl); nextPopup(); break;
    case 'pp-cta-yes': { const [wid, side] = arg.split('|'); const w = G.wars.find(w => w.id === +wid); if (w) joinWar(w, pl, side); nextPopup(); break; }
    case 'pp-cta-no': { const [wid, side, k] = arg.split('|'); if (side === 'def') breakAlliance(pl, k); nextPopup(); break; }
    case 'pp-peace': { const p = window._pp; if (p && warBetween(p.from, pl)) concludePeace(p.from, pl, p.xGets, p.rGets); nextPopup(); break; }
    case 'view-as': VIEW.viewer = VIEW.viewer === arg ? null : arg; if (VIEW.mode === 'diplomatic') renderAll(); refreshUI(true); break;
    case 'take-control': {
      G.player = arg; VIEW.viewer = null;
      rightTab = 'military'; leftCtx = { type: 'country', k: arg }; paused = true; renderAll(); refreshUI(true); toast(`You now lead ${cname(arg)}.`); break;
    }
  }
}
function onChangeAction(kind, el) {
  if (dockChange(kind, el)) return;
  if (kind === 'mode') { act('mode', el.value); el.blur(); }
  else if (kind === 'tax' && G.player) { G.c[G.player].tax[el.dataset.arg] = +el.value / 100; renderNW(true); refreshUI(true); }
  else if (kind === 'nw-nation') { NW.k = el.value; if (!G.player) VIEW.viewer = null; renderNW(true); }
  else if (kind === 'pd' || kind === 'pc') {
    const s = kind === 'pd' ? peaceSel.xGets : peaceSel.rGets, p = +el.value;
    if (el.checked) s.add(p); else s.delete(p);
    drawPeace();
  }
}

// ---------- input ----------
function formationTargets(n, cx, cy) {
  // hexagonal packing around a point, nearest first
  const pts = [], sp = DOT.R * 2.3;
  for (let ring = 0; pts.length < n * 3 && ring < 30; ring++) for (let q = -ring; q <= ring; q++) for (let r = -ring; r <= ring; r++) {
    if (Math.max(Math.abs(q), Math.abs(r), Math.abs(q + r)) !== ring) continue;
    pts.push([cx + sp * (q + r / 2), cy + sp * r * 0.866]);
  }
  return pts;
}
function orderSelected(targets) {
  const sel = G.dots.filter(d => VIEW.selDots.has(d.id) && d.o === G.player);
  if (!sel.length) return;
  const pts = targets(sel.length);
  // keep only enterable points
  const oi = CIDX[G.player];
  let ok = 0;
  const avail = pts.filter(([x, y]) => canEnterCell(oi, cellOf(x, y)));
  const use = avail.length >= sel.length ? avail : pts;
  const left = sel.slice();
  for (const [x, y] of use) {
    if (!left.length) break;
    let bi = 0, bq = 1e18; for (let i = 0; i < left.length; i++) { const q = (left[i].x - x) ** 2 + (left[i].y - y) ** 2; if (q < bq) { bq = q; bi = i; } }
    const d = left.splice(bi, 1)[0]; if (orderDot(d, x, y)) ok++;
  }
  if (!ok) toast("Can't go there — armies may only enter friendly land or land of nations we are at war with.", 'bad');
  refreshUI(true);
}
function bindInput() {
  document.addEventListener('click', e => {
    const el = e.target.closest('[data-act]'); if (!el || el.disabled) return;
    act(el.dataset.act, el.dataset.arg, el, e);
  });
  document.addEventListener('change', e => { const el = e.target.closest('[data-chg]'); if (el) onChangeAction(el.dataset.chg, el); });
  document.addEventListener('mousedown', () => mouseHeld = true, true);
  document.addEventListener('mouseup', () => setTimeout(() => mouseHeld = false, 0), true);

  // tooltips for UI elements with data-tip
  let tipX = 0, tipY = 0;
  const showTip = (el) => {
    const tt = $('#tooltip');
    if (!el) { if (tt.dataset.ui) { tt.classList.add('hidden'); delete tt.dataset.ui; } return; }
    tt.dataset.ui = '1'; tt.classList.remove('hidden'); tt.classList.add('uitip'); tt.textContent = el.dataset.tip;
    const r = el.getBoundingClientRect(), w = tt.offsetWidth, h = tt.offsetHeight;
    tt.style.left = clamp(r.left + r.width / 2 - w / 2, 6, CW - w - 6) + 'px'; tt.style.top = (r.bottom + 8 + h > window.innerHeight - 4 ? r.top - h - 8 : r.bottom + 8) + 'px';
  };
  document.addEventListener('mousemove', e => {
    tipX = e.clientX; tipY = e.clientY;
    if (e.target === CV) { if ($('#tooltip').dataset.ui) { $('#tooltip').classList.add('hidden'); $('#tooltip').classList.remove('uitip'); delete $('#tooltip').dataset.ui; } return; }
    // the pointer left the map: drop any province tooltip
    const tt0 = $('#tooltip'); if (!tt0.dataset.ui && !tt0.classList.contains('hidden')) { tt0.classList.add('hidden'); VIEW.hover = -1; }
    const el = e.target.closest && e.target.closest('[data-tip]'); showTip(el);
  });
  window.recheckTip = () => { if (!$('#tooltip').dataset.ui) return; const el = document.elementFromPoint(tipX, tipY); showTip(el && el.closest('[data-tip]')); };

  let down = null;
  CV.addEventListener('mousedown', e => {
    down = { x: e.clientX, y: e.clientY, vx: VIEW.x, vy: VIEW.y, moved: false, box: e.shiftKey && e.button === 0 && G && G.player && !inMenu, btn: e.button };
  });
  window.addEventListener('mousemove', e => {
    if (down) {
      const dx = e.clientX - down.x, dy = e.clientY - down.y;
      if (Math.abs(dx) + Math.abs(dy) > 5) down.moved = true;
      if (down.moved) {
        if (down.btn === 2) { if (G && G.player && VIEW.selDots.size) { const a = mapAtScreen(down.x, down.y), b = mapAtScreen(e.clientX, e.clientY); DRAG_LINE = [a[0], a[1], b[0], b[1]]; } }
        else if (down.box) { const b = $('#boxsel'); b.classList.remove('hidden'); b.style.left = Math.min(e.clientX, down.x) + 'px'; b.style.top = Math.min(e.clientY, down.y) + 'px'; b.style.width = Math.abs(dx) + 'px'; b.style.height = Math.abs(dy) + 'px'; }
        else { VIEW.x = down.vx - dx / VIEW.z; VIEW.y = down.vy - dy / VIEW.z; clampView(CW, CH); }
      }
    } else if (e.target === CV && G && !inMenu) {
      const p = provAtScreen(e.clientX, e.clientY);
      VIEW.hover = p;
      const tt = $('#tooltip');
      if (p >= 0) {
        const [mx, my] = mapAtScreen(e.clientX, e.clientY); const c = cellOf(mx, my), x = CTRL[c] - 1;
        const f = FLAGS[Math.floor(my) * MW + Math.floor(mx)];
        const lt = terrainAt(mx, my); const ter = (f & 8) ? 'Impassable mountains' : (f & 4) ? 'Mountain slopes' : (f & 1) ? 'River' : TERRAIN[lt === 'mountains' ? 'hills' : lt].name;
        const dh = dotUnderMouse(mx, my);
        tt.classList.remove('hidden', 'uitip'); tt.innerHTML = dh ? `${chip(dh.o)}<b>${esc(cname(dh.o))} army</b><div class="tt-d"><div class="tt-r"><span>Men</span><span><b>${Math.round(dh.hp * DOT.men / 100).toLocaleString('en-US')}</b> / ${DOT.men.toLocaleString('en-US')}</span></div>${dh.eng ? '<div class="tt-r"><span></span><span class="neg">In battle</span></div>' : ''}<div class="tt-r"><span>Here</span><span>${ter}</span></div></div>` : provTipHTML(p, ter, x); tt.style.left = (e.clientX + 16) + 'px'; tt.style.top = (e.clientY + 14) + 'px';
      }
      else if (p === -1) { tt.classList.remove('hidden'); tt.innerHTML = '<b>Wilderness</b> <small>impassable</small>'; tt.style.left = (e.clientX + 16) + 'px'; tt.style.top = (e.clientY + 14) + 'px'; }
      else tt.classList.add('hidden');
    }
  });
  window.addEventListener('mouseup', e => {
    if (!down) return;
    const d = down; down = null;
    if (d.btn === 2) {
      if (!G || inMenu) { DRAG_LINE = null; return; }
      if (!G.player || !VIEW.selDots.size) {
        DRAG_LINE = null;
        if (!d.moved && e.target === CV) { const p = provAtScreen(e.clientX, e.clientY); if (p >= 0) { VIEW.sel = p; leftCtx = { type: 'country', k: G.owner[p] }; refreshUI(true); } }
        return;
      }
      if (d.moved && DRAG_LINE) {
        const [x0, y0, x1, y1] = DRAG_LINE; DRAG_LINE = null;
        orderSelected(n => { const pts = []; for (let i = 0; i < n; i++) { const t = n === 1 ? 0.5 : i / (n - 1); pts.push([x0 + (x1 - x0) * t, y0 + (y1 - y0) * t]); } return pts; });
      } else { const [mx, my] = mapAtScreen(e.clientX, e.clientY); orderSelected(n => formationTargets(n, mx, my)); }
      return;
    }
    if (d.box && d.moved) {
      $('#boxsel').classList.add('hidden');
      const a = mapAtScreen(Math.min(e.clientX, d.x), Math.min(e.clientY, d.y)), b = mapAtScreen(Math.max(e.clientX, d.x), Math.max(e.clientY, d.y));
      if (!e.ctrlKey) VIEW.selDots.clear();
      for (const dd of G.dots) if (dd.o === G.player && dd.x >= a[0] && dd.x <= b[0] && dd.y >= a[1] && dd.y <= b[1]) VIEW.selDots.add(dd.id);
      refreshUI(true); return;
    }
    if (!d.moved && d.btn === 0 && e.target === CV) clickMap(e.clientX, e.clientY, e.shiftKey);
  });
  CV.addEventListener('contextmenu', e => e.preventDefault());
  CV.addEventListener('wheel', e => { e.preventDefault(); zoomAt(e.clientX, e.clientY, Math.exp(-e.deltaY * 0.0015), CW, CH); }, { passive: false });
  const keys = new Set();
  window.addEventListener('keydown', e => {
    if (e.target.tagName === 'INPUT' || e.target.tagName === 'SELECT' || e.target.tagName === 'TEXTAREA') return;
    if (inMenu) return;
    if (e.code === 'Space') { e.preventDefault(); if (!modalOpen) setPaused(!paused); }
    else if (/^Digit[1-5]$/.test(e.code)) { G.speed = +e.code.slice(5); refreshUI(); }
    else if (e.code === 'KeyA' && (e.ctrlKey || e.metaKey) && G.player) { e.preventDefault(); act('sel-all'); return; }
    else if (e.code === 'Escape') { if (WARUI.open != null && !modalOpen) { WARUI.open = null; renderWarPanel(); renderWarIcons(); } else if (NW.tab && !modalOpen) { NW.tab = null; renderNW(); refreshUI(true); } else if (modalOpen && !popupQueue.length && !$('#modal-box').querySelector('[data-act^="pp-"]')) closeModal(); else if (VIEW.selDots.size) { VIEW.selDots.clear(); refreshUI(true); } else if (!modalOpen) openGameMenu(); }
    if (!e.ctrlKey && !e.metaKey) keys.add(e.code);
  });
  window.addEventListener('keyup', e => keys.delete(e.code));
  window.addEventListener('blur', () => keys.clear());
  setInterval(() => {
    if (inMenu || modalOpen) return;
    const s = 14 / VIEW.z;
    if (keys.has('KeyW') || keys.has('ArrowUp')) VIEW.y -= s;
    if (keys.has('KeyS') || keys.has('ArrowDown')) VIEW.y += s;
    if (keys.has('KeyA') || keys.has('ArrowLeft')) VIEW.x -= s;
    if (keys.has('KeyD') || keys.has('ArrowRight')) VIEW.x += s;
    if (keys.size) clampView(CW, CH);
  }, 16);
}
function clickMap(x, y, shift) {
  if (!G || inMenu) return;
  if (G.player) {
    const [mx, my] = mapAtScreen(x, y);
    const rr = Math.max(DOT.R * 1.7, 7.5 / (VIEW.z * S));
    let best = null, bd = rr * rr;
    for (const d of G.dots) if (d.o === G.player) { const q = (d.x - mx) ** 2 + (d.y - my) ** 2; if (q <= bd) { bd = q; best = d; } }
    if (best) {
      if (!shift) VIEW.selDots.clear();
      if (shift && VIEW.selDots.has(best.id)) VIEW.selDots.delete(best.id); else VIEW.selDots.add(best.id);
      refreshUI(true); return;
    }
  }
  const p = provAtScreen(x, y);
  if (!shift) VIEW.selDots.clear();
  if (p >= 0) { VIEW.sel = p; leftCtx = { type: 'prov', p }; }
  else if (p === -1) { VIEW.sel = null; leftCtx = { type: 'wild' }; }
  else { VIEW.sel = null; leftCtx = null; }
  refreshUI(true);
}

window.addEventListener('load', boot);

'use strict';
