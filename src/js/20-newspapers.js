// ======================= NEWSPAPERS =======================
// newspaper settings: 'all' papers, only those about 'mine' (your own nation), or 'off'
let newsMode = 'all', newsOn = true;
try { const v = localStorage.getItem('tencrowns_news'); newsMode = v === 'off' ? 'off' : v === 'mine' ? 'mine' : 'all'; newsOn = newsMode !== 'off'; } catch (e) { }
const newsQueue = [];
const PAPERS = { DRI: 'The Drinian Herald', TOR: 'The Torrean Courier', GHA: 'The Ghalgian Gazette', PIR: 'The Pironian Messenger', KAV: 'The Kadarevo Chronicle', TAN: 'The Sarin Morning Post', TAG: 'The Targovian Times', BOR: 'The Borian Clarion', OSE: 'The Oserian Observer', OTO: 'The Cankadar Daily' };
const PRICES = ['One Penny', 'Two Pence', 'Price: One Groat', 'Half a Kreuzer', 'Three Farthings'];

function newsInvolves(n, k) {
  if (!k) return true;
  const w = n.war != null && G.wars.find(x => x.id === n.war);
  return [n.a, n.b, n.k, n.by, n.of].includes(k) || (w && (w.att.includes(k) || w.def.includes(k)));
}
onNews = n => {
  if (inMenu || !G) return;
  // every edition is kept in the archive, whatever is shown
  const me = G.player || VIEW.viewer;
  try { const c = newsContent(Object.assign({}, n)); if (c.head) { (G.newsArch = G.newsArch || []).push({ n: JSON.parse(JSON.stringify(n)), head: c.head, mine: me ? newsInvolves(n, me) : false }); if (G.newsArch.length > 60) G.newsArch.shift(); } } catch (e) { }
  if (newsMode === 'off') return;
  if (newsMode === 'mine' && me && !newsInvolves(n, me)) return;
  if (n.kind === 'capital' && newsQueue.length > 2) return;
  if (newsQueue.length > 6) return;
  newsQueue.push(n);
};
function setNewsMode(m) { newsMode = m; newsOn = m !== 'off'; try { localStorage.setItem('tencrowns_news', m); } catch (e) { } if (m === 'off') newsQueue.length = 0; if (typeof renderDock === 'function') renderDock(); }
function setNews(on) { setNewsMode(on ? 'all' : 'off'); }
function newsTick() {
  if (!newsQueue.length || modalOpen || popupQueue.length || inMenu) return;
  showNews(newsQueue.shift());
}
function pickT(arr, seed) { return arr[Math.abs(seed) % arr.length]; }
function capName(k) { return PROV[G.c[k].capital].name; }
function joinList(a) { return a.length <= 1 ? a.join('') : a.slice(0, -1).join(', ') + ' and ' + a[a.length - 1]; }

function newsContent(n) {
  const s = n.h + (n.a || n.k || n.by || '').length * 7;
  const nm = k => cname(k);
  let head = '', sub = '', body = [], focus = [];
  if (n.kind === 'war') {
    const w = G.wars.find(w => w.id === n.war);
    const att = w ? w.att : [n.a], def = w ? w.def : [n.b];
    const A = nm(n.a), B = nm(n.b);
    head = pickT([`War! ${A} marches on ${B}`, `${A} declares war upon ${B}`, `Guns speak: ${A} and ${B} at war`, `The drums of war: ${A} strikes ${B}`], s);
    const aAll = att.filter(k => k !== n.a).map(nm), dAll = def.filter(k => k !== n.b).map(nm);
    sub = dAll.length ? `${joinList(dAll)} rall${dAll.length > 1 ? 'y' : 'ies'} to the defence of ${B}` : pickT([`${B} stands alone`, `No ally answers ${B}'s call`], s);
    if (aAll.length) sub += ` · ${joinList(aAll)} join${aAll.length > 1 ? '' : 's'} ${A}`;
    const da = att.reduce((t, k) => t + dotCount(k), 0), db = def.reduce((t, k) => t + dotCount(k), 0);
    body.push(`In a proclamation read before the assembled court at ${capName(n.a)}, the crown of ${A} has declared war upon ${B}. Couriers report columns already moving toward the frontier.`);
    body.push(`By our correspondents' reckoning ${A} and its allies muster some ${da} armies against the ${db} that ${B}'s side can put in the field.${da > db * 1.4 ? ` Military men in the capital's coffee houses give ${B} little hope.` : db > da * 1.4 ? ` Many wonder at the boldness, or the folly, of ${A}'s ministers.` : ' The contest is thought to be an even one.'}`);
    body.push(pickT([`Bread prices in ${capName(n.b)} rose sharply at the news, and the reserve regiments have been called to the colours.`, `Crowds gathered outside the ministry in ${capName(n.b)} late into the night awaiting further despatches.`, `Merchants along the border are said to be loading their wagons and making for the interior.`], s + 3));
    focus = att.concat(def);
  } else if (n.kind === 'peace') {
    const A = nm(n.a), B = nm(n.b);
    head = pickT([`Peace at last between ${A} and ${B}`, `${A} and ${B} sign treaty`, `The guns fall silent`], s);
    const gA = n.xGets.map(p => PROV[p].name), gB = n.rGets.map(p => PROV[p].name);
    sub = gA.length ? `${B} cedes ${gA.length > 4 ? gA.length + ' provinces' : joinList(gA)} to ${A}` : gB.length ? `${A} cedes ${gB.length > 4 ? gB.length + ' provinces' : joinList(gB)} to ${B}` : 'A white peace: the old borders are restored';
    body.push(`After ${n.months} month${n.months === 1 ? '' : 's'} of fighting, plenipotentiaries of ${A} and ${B} have set their seals to a treaty ending the ${n.war}.`);
    if (gA.length) body.push(`Under its terms ${B} surrenders ${gA.length > 6 ? gA.length + ' provinces, among them ' + joinList(gA.slice(0, 4)) : joinList(gA)}. The mood in ${capName(n.b)} is described as sombre.`);
    if (gB.length) body.push(`${A} in turn gives up ${gB.length > 6 ? gB.length + ' provinces' : joinList(gB)}.`);
    if (!gA.length && !gB.length) body.push(`Neither side gains an acre for its trouble, and the soldiers of both nations are marching home.`);
    body.push(`A truce of five years is to be observed. ${pickT(['Church bells were rung across both realms.', 'Veterans are expected home before the harvest.', 'Few believe the quiet will last.'], s + 1)}`);
    focus = [n.a, n.b];
  } else if (n.kind === 'capital') {
    const A = nm(n.by), B = nm(n.of);
    head = pickT([`${n.city} falls!`, `${A}'s troops enter ${n.city}`, `The capital is taken`], s);
    sub = `${B}'s capital in the hands of ${A}`;
    body.push(`Despatches confirm that soldiers of ${A} have entered ${n.city}, the seat of ${B}'s government, after hard fighting in its outskirts.`);
    body.push(pickT([`The royal household is understood to have fled before the enemy arrived.`, `The ministers of ${B} are said to be reconvening in the provinces.`, `Looting was reported in the lower town.`], s + 2));
    body.push(`Whether ${B} can fight on without its capital is now the question on every lip.`);
    focus = [n.by, n.of];
  } else if (n.kind === 'revolt') {
    const K = nm(n.k), P = PROV[n.p].name, more = (n.ps || [n.p]).length - 1;
    head = more ? pickT([`Revolt spreads across ${K}!`, `${K} in flames`, `Uprisings in ${more + 1} provinces`], s) : pickT([`Revolt in ${P}!`, `${P} rises against ${K}`, `Barricades in ${P}`], s);
    sub = `${n.n} rebel band${n.n > 1 ? 's take' : ' takes'} the field against the government of ${K}${more ? ` in ${joinList((n.ps || []).slice(0, 4).map(q => PROV[q].name))}` : ''}`;
    body.push(`Hunger, taxes and long-nursed grievances have boiled over in ${P}, where armed crowds have driven out the officials of ${K} and proclaimed their own committees.`);
    body.push(pickT([`The rebels are said to be marching on the nearest garrison town.`, `Troops loyal to the crown have been ordered to restore order at any cost.`, `Pamphlets demanding lower taxes and cheaper bread are circulating in ${capName(n.k)}.`], s + 3));
    focus = [n.k];
  } else if (n.kind === 'concede') {
    const K = nm(n.k);
    head = pickT([`${K} bows to the rebels`, `Government of ${K} gives way`, `Victory for the barricades`], s);
    sub = `Taxes slashed as rebels hold ${capName(n.k)}`;
    body.push(`With rebel bands in control of ${capName(n.k)}, the ministers of ${K} have accepted the insurgents' demands: lower taxes and an amnesty.`);
    body.push(`The treasury, it is whispered, has been all but emptied to pay the rebel leaders to lay down their arms.`);
    focus = [n.k];
  } else if (n.kind === 'fall') {
    const K = nm(n.k);
    head = pickT([`${K} is no more`, `The end of ${K}`, `${K} wiped from the map`], s);
    sub = n.by ? `Its last lands pass to ${nm(n.by)}` : 'Its last lands are divided among the victors';
    body.push(`With the signing of the final treaty, the realm of ${K} has ceased to exist as an independent nation.`);
    body.push(`Its flag has been lowered for the last time. Historians will long argue over what might have saved it.`);
    focus = [n.k].concat(n.by ? [n.by] : []);
  }
  return { head, sub, body, focus };
}

function showNews(n) {
  const c = newsContent(n);
  if (!c.head) return;
  const paperKey = G.player && G.c[G.player].alive ? G.player : null;
  const paper = paperKey ? PAPERS[paperKey] : 'The World Gazette';
  const d = dateOf(n.h);
  const dateLine = `${['Sunday', 'Monday', 'Tuesday', 'Wednesday', 'Thursday', 'Friday', 'Saturday'][d.getUTCDay()]}, ${dateStr(n.h)}`;
  openModal(`<div class="np">
    <div class="np-top"><span>Vol. ${d.getUTCFullYear() - 1879} · No. ${Math.floor(n.h / 24) + 1}</span><span>${pickT(PRICES, n.h)}</span></div>
    <div class="np-mast">${esc(paper)}</div>
    <div class="np-date">${esc(dateLine)}</div>
    <h1 class="np-head">${esc(c.head)}</h1>
    <div class="np-sub">${esc(c.sub)}</div>
    <div class="np-cols"><p>${esc(c.body[0])}</p><canvas id="np-map" width="280" height="190"></canvas>${c.body.slice(1).map(p => `<p>${esc(p)}</p>`).join('')}</div>
    <div class="np-foot"><label>Newspapers: <select id="np-toggle"><option value="all" ${newsMode === 'all' ? 'selected' : ''}>All editions</option><option value="mine" ${newsMode === 'mine' ? 'selected' : ''}>Only about my nation</option><option value="off" ${newsMode === 'off' ? 'selected' : ''}>Off</option></select></label><button class="btn" data-act="news-close">Continue</button></div>
  </div>`, 'paper');
  $('#np-toggle').onchange = e => setNewsMode(e.target.value);
  // sepia engraving of the region involved
  try {
    const cv = $('#np-map'), cx = cv.getContext('2d');
    let x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
    for (let p = 0; p < NP; p++) if (c.focus.includes(G.owner[p])) { const b = PROV[p].bbox; x0 = Math.min(x0, b[0]); y0 = Math.min(y0, b[1]); x1 = Math.max(x1, b[2]); y1 = Math.max(y1, b[3]); }
    if (x0 < 1e9) {
      const pad = 20; x0 -= pad; y0 -= pad; x1 += pad; y1 += pad;
      let w = x1 - x0, h = y1 - y0; const ar = cv.width / cv.height;
      if (w / h > ar) { const nh = w / ar; y0 -= (nh - h) / 2; h = nh; } else { const nw = h * ar; x0 -= (nw - w) / 2; w = nw; }
      cx.filter = 'grayscale(1) sepia(0.85) contrast(1.25) brightness(0.95)';
      cx.drawImage(MAPCV, x0 * S, y0 * S, w * S, h * S, 0, 0, cv.width, cv.height);
      cx.filter = 'none';
      cx.drawImage(OVL, x0 / CELL, y0 / CELL, w / CELL, h / CELL, 0, 0, cv.width, cv.height);
      cx.globalCompositeOperation = 'color'; cx.fillStyle = '#7a5a2a'; cx.fillRect(0, 0, cv.width, cv.height); cx.globalCompositeOperation = 'source-over';
      cx.font = 'bold 12px Georgia, serif'; cx.textAlign = 'center'; cx.fillStyle = '#20160a';
      for (const k of new Set(c.focus)) { if (!G.c[k].alive) continue; const p = G.c[k].capital; const px = (PROV[p].cx - x0) / w * cv.width, py = (PROV[p].cy - y0) / h * cv.height; cx.fillText('★ ' + cname(k).toUpperCase(), px, py); }
    }
  } catch (e) { }
}

'use strict';
