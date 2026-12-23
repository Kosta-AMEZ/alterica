// ======================= BOTTOM-RIGHT DOCK: map modes, newspapers, music =======================
const MODE_ICONS = {
  political: '<path d="M4 2v16M4 3h10l-2 3.5 2 3.5H4" fill="currentColor" fill-opacity=".35" stroke="currentColor" stroke-width="1.6" stroke-linejoin="round"/>',
  terrain: '<path d="M1 16l5.5-9 3 4.5 2.5-3.5 5 8z" fill="currentColor" fill-opacity=".35" stroke="currentColor" stroke-width="1.5" stroke-linejoin="round"/><circle cx="14" cy="4.5" r="1.8" fill="currentColor"/>',
  diplomatic: '<circle cx="6.5" cy="9" r="4.5" fill="none" stroke="currentColor" stroke-width="1.6"/><circle cx="11.5" cy="9" r="4.5" fill="currentColor" fill-opacity=".35" stroke="currentColor" stroke-width="1.6"/>',
  state: '<path d="M2 3h14v12H2z" fill="none" stroke="currentColor" stroke-width="1.6"/><path d="M2 9h7l2-6M9 9l2 6" fill="none" stroke="currentColor" stroke-width="1.3" stroke-dasharray="2 1.5"/><rect x="11.5" y="9.5" width="3" height="3" fill="currentColor"/>',
  population: '<circle cx="9" cy="5" r="2.6" fill="currentColor"/><path d="M4.5 16c0-4 2-6 4.5-6s4.5 2 4.5 6z" fill="currentColor"/><circle cx="3.5" cy="7.5" r="1.8" fill="currentColor" opacity=".6"/><circle cx="14.5" cy="7.5" r="1.8" fill="currentColor" opacity=".6"/>',
  culture: '<path d="M3 3h12v7c0 3.5-2.7 6-6 6s-6-2.5-6-6z" fill="currentColor" fill-opacity=".3" stroke="currentColor" stroke-width="1.5"/><circle cx="6.5" cy="7.5" r="1" fill="currentColor"/><circle cx="11.5" cy="7.5" r="1" fill="currentColor"/><path d="M6 11.5c1.6 1.6 4.4 1.6 6 0" fill="none" stroke="currentColor" stroke-width="1.3"/>',
  unrest: '<path d="M9 1.5c1 3 4.5 4.5 4.5 9a4.5 4.5 0 0 1-9 0c0-2 1-3.2 2-4 .2 1.5 1 2.4 1.8 2.6C8 7 8 4 9 1.5z" fill="currentColor" fill-opacity=".45" stroke="currentColor" stroke-width="1.4" stroke-linejoin="round"/>',
  resources: '<path d="M9 17V6" stroke="currentColor" stroke-width="1.5"/><path d="M9 6c-2-1-3-3-3-5 2 .5 3 2 3 5zm0 0c2-1 3-3 3-5-2 .5-3 2-3 5zM9 10c-2.4-.6-3.6-2.4-3.8-4.4 2.2.4 3.6 2 3.8 4.4zm0 0c2.4-.6 3.6-2.4 3.8-4.4-2.2.4-3.6 2-3.8 4.4zM9 14c-2.4-.6-3.6-2.4-3.8-4.4 2.2.4 3.6 2 3.8 4.4zm0 0c2.4-.6 3.6-2.4 3.8-4.4-2.2.4-3.6 2-3.8 4.4z" fill="currentColor"/>',
};
const NEWS_ICON = '<path d="M2 3h11v12H4a2 2 0 0 1-2-2z" fill="currentColor" fill-opacity=".25" stroke="currentColor" stroke-width="1.4"/><path d="M13 6h3v7.5a1.5 1.5 0 0 1-3 0z" fill="none" stroke="currentColor" stroke-width="1.4"/><path d="M4.5 6h6M4.5 8.5h6M4.5 11h4" stroke="currentColor" stroke-width="1.2"/>';
const RECORD_SVG = `<svg viewBox="0 0 40 40" class="vinyl"><circle cx="20" cy="20" r="19" fill="#141210" stroke="#3a3328" stroke-width="1"/>
  ${[16, 13.5, 11, 8.5].map(r => `<circle cx="20" cy="20" r="${r}" fill="none" stroke="#2c2822" stroke-width=".8"/>`).join('')}
  <path d="M8 12a14 14 0 0 1 8-5" stroke="rgba(255,255,255,.18)" stroke-width="1.6" fill="none" stroke-linecap="round"/>
  <circle cx="20" cy="20" r="6" fill="#9c2f22"/><circle cx="20" cy="20" r="4.6" fill="none" stroke="#d9b45a" stroke-width=".5"/><circle cx="20" cy="20" r="1.2" fill="#0c0a08"/></svg>`;

// ---------- music ----------
const TRACKS = [
  { id: 'sicilienne', title: 'Sicilienne, Op. 78', composer: 'Gabriel Fauré', note: 'arranged for piano' },
  { id: 'apres-un-reve', title: 'Après un rêve, Op. 7 No. 1', composer: 'Gabriel Fauré', note: 'arranged for piano' },
  { id: 'romance-sans-paroles-3', title: 'Romance sans paroles No. 3, Op. 17', composer: 'Gabriel Fauré' },
  { id: 'le-pas-espagnol', title: 'Dolly Suite No. 6, “Le Pas espagnol”', composer: 'Gabriel Fauré' },
  { id: 'flight-of-the-bumblebee', title: 'Flight of the Bumblebee', composer: 'Nikolai Rimsky-Korsakov' },
  { id: 'twilight-way', title: 'Twilight Way, Op. 85 No. 1', composer: 'Antonín Dvořák', note: 'Poetic Tone Pictures' },
  { id: 'toying', title: 'Toying, Op. 85 No. 2', composer: 'Antonín Dvořák', note: 'Poetic Tone Pictures' },
  { id: 'in-the-old-castle', title: 'In the Old Castle, Op. 85 No. 3', composer: 'Antonín Dvořák', note: 'Poetic Tone Pictures' },
  { id: 'reverie', title: 'Rêverie, Op. 85 No. 6', composer: 'Antonín Dvořák', note: 'Poetic Tone Pictures' },
  { id: 'bacchanalia', title: 'Bacchanalia, Op. 85 No. 10', composer: 'Antonín Dvořák', note: 'Poetic Tone Pictures' },
];
const MUS = { on: true, vol: 0.45, enabled: Object.fromEntries(TRACKS.map(t => [t.id, true])), cur: -1, playing: false, open: false, started: false, audio: null, history: [] };
try { const s = JSON.parse(localStorage.getItem('tencrowns_music') || 'null'); if (s) { MUS.on = s.on !== false; if (s.vol != null) MUS.vol = s.vol; if (s.enabled) Object.assign(MUS.enabled, s.enabled); } } catch (e) { }
function musSave() { try { localStorage.setItem('tencrowns_music', JSON.stringify({ on: MUS.on, vol: MUS.vol, enabled: MUS.enabled })); } catch (e) { } }
function musAudio() {
  if (!MUS.audio) {
    MUS.audio = new Audio(); MUS.audio.preload = 'auto'; MUS.audio.volume = MUS.vol;
    MUS.audio.addEventListener('ended', () => musNext());
    MUS.audio.addEventListener('play', () => { MUS.playing = true; renderDock(); });
    MUS.audio.addEventListener('pause', () => { MUS.playing = false; renderDock(); });
    MUS.audio.addEventListener('error', () => { MUS.playing = false; setTimeout(() => { if (MUS.on) musNext(); }, 1500); });
  }
  return MUS.audio;
}
function musPlay(i) {
  if (i < 0 || i >= TRACKS.length) return;
  const a = musAudio(); MUS.cur = i; MUS.history.push(i); if (MUS.history.length > 20) MUS.history.shift();
  a.src = 'music/' + TRACKS[i].id + '.mp3'; a.volume = MUS.vol;
  const p = a.play(); if (p && p.catch) p.catch(() => { MUS.playing = false; renderDock(); });
  renderDock();
}
function musNext() {
  const ok = TRACKS.map((t, i) => i).filter(i => MUS.enabled[TRACKS[i].id]);
  if (!MUS.on || !ok.length) { if (MUS.audio) MUS.audio.pause(); MUS.cur = -1; renderDock(); return; }
  const pool = ok.length > 1 ? ok.filter(i => i !== MUS.cur) : ok;
  musPlay(pool[Math.floor(Math.random() * pool.length)]);
}
function musPrev() { if (MUS.history.length > 1) { MUS.history.pop(); const i = MUS.history.pop(); musPlay(i); } else if (MUS.cur >= 0) musPlay(MUS.cur); }
function musToggle() {
  MUS.on = !MUS.on; musSave();
  if (!MUS.on) { if (MUS.audio) MUS.audio.pause(); }
  else if (MUS.cur >= 0 && MUS.audio && MUS.audio.src) MUS.audio.play().catch(() => { }); else musNext();
  renderDock();
}
function musPauseResume() {
  if (!MUS.on) { musToggle(); return; }
  const a = musAudio();
  if (MUS.cur < 0) musNext(); else if (a.paused) a.play().catch(() => { }); else a.pause();
}
// browsers only allow sound after the player has clicked something
document.addEventListener('pointerdown', () => { if (!MUS.started) { MUS.started = true; if (MUS.on && MUS.cur < 0) musNext(); } }, true);

// ---------- dock rendering ----------
function renderDock() {
  const el = document.getElementById('dock'); if (!el) return;
  const show = G && !inMenu;
  el.classList.toggle('hidden', !show);
  if (!show) { const mp = document.getElementById('musicpanel'); if (mp) mp.classList.add('hidden'); return; }
  const modes = MODE_LIST.map(([m, n]) => `<button class="dk ${VIEW.mode === m ? 'on' : ''}" data-act="mode" data-arg="${m}" data-tip="${esc(n + ' map — ' + MODE_TIPS[m].replace(/^[^:]*:\s*/, ''))}"><svg viewBox="0 0 18 18">${MODE_ICONS[m]}</svg></button>`).join('');
  const html = `<div class="dk-modes">${modes}</div><div class="dk-sep"></div>
    <button class="dk ${newsMode === 'off' ? 'off' : 'on'} ${NEWSP.open ? 'open' : ''}" data-act="news-menu" data-tip="Newspapers: ${newsMode === 'all' ? 'all editions' : newsMode === 'mine' ? 'only about your nation' : 'off'} — click for settings and past editions"><svg viewBox="0 0 18 18">${NEWS_ICON}</svg>${newsMode === 'off' ? '<i class="dk-x"></i>' : newsMode === 'mine' ? '<i class="dk-mine"></i>' : ''}</button>
    <button class="dk rec ${MUS.playing ? 'spin' : ''} ${MUS.on ? '' : 'off'} ${MUS.open ? 'open' : ''}" data-act="music" data-tip="Music${MUS.on ? (MUS.cur >= 0 ? ': ' + TRACKS[MUS.cur].title : '') : ' (off)'}">${RECORD_SVG}</button>`;
  if (el._h !== html) { el._h = html; el.innerHTML = html; }
  renderMusicPanel(); renderNewsPanel();
}
function renderMusicPanel() {
  const el = document.getElementById('musicpanel'); if (!el) return;
  el.classList.toggle('hidden', !MUS.open || !G || inMenu);
  if (!MUS.open) return;
  const cur = MUS.cur >= 0 ? TRACKS[MUS.cur] : null;
  const html = `<button class="xbtn" data-act="music">×</button>
    <div class="mp-h">${RECORD_SVG}<div><b>The Gramophone</b><small>Music of the age</small></div></div>
    <label class="mp-sw"><input type="checkbox" data-chg="mus-on" ${MUS.on ? 'checked' : ''}><span></span>Music ${MUS.on ? 'on' : 'off'}</label>
    <div class="mp-now ${MUS.on ? '' : 'dim'}"><small>${MUS.playing ? 'Now playing' : cur ? 'Paused' : 'Nothing playing'}</small><b>${cur ? esc(cur.title) : '—'}</b><span>${cur ? esc(cur.composer) : ''}</span></div>
    <div class="mp-ctl"><button class="mini" data-act="mus-prev" title="Previous">⏮</button><button class="mini" data-act="mus-pp" title="Play / pause">${MUS.playing ? '❚❚' : '▶'}</button><button class="mini" data-act="mus-next" title="Next">⏭</button>
      <input type="range" min="0" max="100" value="${Math.round(MUS.vol * 100)}" data-chg="mus-vol" title="Volume"></div>
    <div class="mp-list">${TRACKS.map((t, i) => `<div class="mp-tr ${i === MUS.cur ? 'cur' : ''}"><input type="checkbox" data-chg="mus-track" data-arg="${t.id}" ${MUS.enabled[t.id] ? 'checked' : ''} title="Include in the playlist"><span data-act="mus-play" data-arg="${i}"><b>${esc(t.title)}</b><small>${esc(t.composer)}${t.note ? ' · ' + t.note : ''}</small></span>${i === MUS.cur && MUS.playing ? '<em>♪</em>' : ''}</div>`).join('')}</div>
    <div class="mp-credit">Recordings by Gregor Quendel — <a href="https://www.classicals.de" target="_blank" rel="noopener">www.classicals.de</a> · <a href="https://creativecommons.org/licenses/by-nc/4.0/" target="_blank" rel="noopener">CC BY-NC 4.0</a></div>`;
  if (el._h !== html) { el._h = html; el.innerHTML = html; }
}
const NEWSP = { open: false, filter: 'mine' };
function renderNewsPanel() {
  const el = document.getElementById('newspanel'); if (!el) return;
  el.classList.toggle('hidden', !NEWSP.open || !G || inMenu);
  if (!NEWSP.open || !G) return;
  const me = G.player || VIEW.viewer, arch = (G.newsArch || []).map((e, i) => [e, i]).reverse().filter(([e]) => NEWSP.filter === 'all' || !me || e.mine);
  const opt = (m, l, d) => `<label class="np-opt ${newsMode === m ? 'on' : ''}"><input type="radio" name="npm" value="${m}" data-chg="news-mode" ${newsMode === m ? 'checked' : ''}><span><b>${l}</b><small>${d}</small></span></label>`;
  const html = `<button class="xbtn" data-act="news-menu">×</button>
    <div class="mp-h"><svg viewBox="0 0 18 18" class="np-ico">${NEWS_ICON}</svg><div><b>The Press</b><small>Newspapers of the realms</small></div></div>
    ${opt('all', 'All newspapers', 'Every war, peace, fallen capital and revolt across the world')}
    ${opt('mine', 'Only my nation', me ? 'Editions about ' + esc(cname(me)) + ' and its wars' : 'Pick a nation to use this')}
    ${opt('off', 'No newspapers', 'Editions are still kept in the archive below')}
    <div class="sh">Past editions</div>
    <div class="np-tabs"><button class="mini ${NEWSP.filter === 'mine' ? 'on' : ''}" data-act="news-filter" data-arg="mine">About ${me ? esc(cname(me)) : 'us'}</button><button class="mini ${NEWSP.filter === 'all' ? 'on' : ''}" data-act="news-filter" data-arg="all">All</button></div>
    <div class="np-arch">${arch.length ? arch.slice(0, 40).map(([e, i]) => `<div class="np-ar" data-act="news-open" data-arg="${i}"><small>${dateStr(e.n.h, true)}</small><b>${esc(e.head)}</b></div>`).join('') : '<p class="muted small">No editions yet.</p>'}</div>`;
  if (el._h !== html) { el._h = html; el.innerHTML = html; }
}
function dockAct(a, arg) {
  switch (a) {
    case 'news-menu': NEWSP.open = !NEWSP.open; if (NEWSP.open) MUS.open = false; renderDock(); return true;
    case 'news-filter': NEWSP.filter = arg; renderDock(); return true;
    case 'news-open': { const e = (G.newsArch || [])[+arg]; if (e) { NEWSP.open = false; renderDock(); showNews(Object.assign({}, e.n)); } return true; }
    case 'music': MUS.open = !MUS.open; if (MUS.open) NEWSP.open = false; renderDock(); return true;
    case 'mus-pp': musPauseResume(); return true;
    case 'mus-next': if (!MUS.on) { MUS.on = true; musSave(); } musNext(); return true;
    case 'mus-prev': if (!MUS.on) { MUS.on = true; musSave(); } musPrev(); return true;
    case 'mus-play': if (!MUS.on) { MUS.on = true; musSave(); } MUS.enabled[TRACKS[+arg].id] = true; musSave(); musPlay(+arg); return true;
  }
  return false;
}
function dockChange(kind, el) {
  if (kind === 'news-mode') { setNewsMode(el.value); renderDock(); return true; }
  if (kind === 'mus-on') { if (el.checked !== MUS.on) musToggle(); return true; }
  if (kind === 'mus-vol') { MUS.vol = +el.value / 100; if (MUS.audio) MUS.audio.volume = MUS.vol; musSave(); return true; }
  if (kind === 'mus-track') {
    MUS.enabled[el.dataset.arg] = el.checked; musSave();
    if (!el.checked && MUS.cur >= 0 && TRACKS[MUS.cur].id === el.dataset.arg && MUS.playing) musNext();
    renderMusicPanel(); return true;
  }
  return false;
}

