// ======================= NATION WINDOW (Victoria-style ledgers) =======================
const ECON_MODES = ['state', 'population', 'culture', 'unrest', 'resources'];
const MODE_LIST = [['political', 'Political'], ['terrain', 'Terrain'], ['diplomatic', 'Diplomatic'], ['state', 'States'], ['population', 'Population'], ['culture', 'Culture'], ['unrest', 'Unrest'], ['resources', 'Resources']];
const NW_TABS = [['production', '⚒', 'Production'], ['budget', '⚖', 'Budget'], ['trade', '⛟', 'Trade'], ['population', '👪', 'Population'], ['nations', '⚑', 'Nations']];
const NW = { tab: null, k: null, buildState: -1, good: 'grain', scope: { kind: 'nation' }, open: {}, sort: 'n', desc: true, types: new Set(PTK), key: '' };
const UNREST_BANDS = [['Calm', 0, 2, [96, 170, 80]], ['Restless', 2, 4, [200, 180, 70]], ['Angry', 4, 6, [220, 120, 50]], ['Militant', 6, 11, [190, 40, 35]]];
const BUDGET_COL = { taxPoor: [150, 182, 80], taxMiddle: [90, 140, 205], tariffs: [200, 160, 70], factories: [170, 110, 190], crown: [220, 200, 140], army: [176, 60, 50], supplies: [210, 120, 70], soldiers: [150, 90, 80], church: [226, 212, 150], diplomacy: [100, 160, 170] };

function gIcon(g) { const c = GOODS[g].col; return `<span class="gdot" style="background:${rgb(c)}"></span>`; }
function tIcon(t) { return `<span class="tdot" style="background:${rgb(POPT[t].col)}"></span>`; }
function pct(v) { return Math.round(v * 100) + '%'; }
function sgn(v, d) { return (v >= 0 ? '+' : '') + v.toFixed(d == null ? 1 : d); }
function trend(g) { const M = G.market, d = M.price[g] - M.prev[g]; return Math.abs(d) < 0.01 ? '<small class="muted">–</small>' : d > 0 ? '<small class="pos">▲</small>' : '<small class="neg">▼</small>'; }
function milClass(m) { return m >= 6 ? 'neg' : m >= 3 ? 'warn' : 'pos'; }
function needCls(v) { return v > 0.9 ? 'pos' : v > 0.5 ? 'warn' : 'neg'; }
function barRow(parts) {
  const tot = parts.reduce((s, x) => s + x[0], 0) || 1;
  return `<div class="pbar">${parts.filter(x => x[0] > 0).map(([v, c, l]) => `<i style="width:${v / tot * 100}%;background:${rgb(c)}" data-tip="${esc(l)}: ${fmtPop(v)} (${pct(v / tot)})"></i>`).join('')}</div>`;
}
function meter(v, cls) { return `<span class="meter ${cls || ''}"><i style="width:${clamp(v, 0, 1) * 100}%"></i></span>`; }
function pie(parts, title, unit) { // parts: [[value, colour, label]]
  const tot = parts.reduce((s, x) => s + Math.max(0, x[0]), 0);
  let a = 0; const stops = [];
  for (const [v, c] of parts) { if (v <= 0) continue; const b = a + v / tot * 360; stops.push(`${rgb(c)} ${a}deg ${b}deg`); a = b; }
  const bg = tot > 0 ? `conic-gradient(${stops.join(',')})` : '#2a251d';
  const list = parts.filter(x => x[0] > 0).sort((x, y) => y[0] - x[0]);
  return `<div class="pie-box"><div class="pie-t">${title}</div><div class="pie" style="background:${bg}"></div>
    <div class="pie-l">${list.slice(0, 6).map(([v, c, l]) => `<span><i style="background:${rgb(c)}"></i>${esc(l)} <b>${tot ? pct(v / tot) : ''}</b></span>`).join('')}${list.length > 6 ? `<span class="muted">+${list.length - 6} more</span>` : ''}</div></div>`;
}
function spark(vals, w, h, col, opts) { // SVG line chart in ink on paper
  opts = opts || {};
  if (!vals || vals.length < 2) return `<svg width="${w}" height="${h}" class="spark"><text x="${w / 2}" y="${h / 2 + 4}" text-anchor="middle" fill="#75604a" font-size="12" font-style="italic">No history yet — check back next month</text></svg>`;
  let lo = Math.min(...vals), hi = Math.max(...vals);
  if (opts.base != null) { lo = Math.min(lo, opts.base); hi = Math.max(hi, opts.base); }
  if (opts.zero) { lo = Math.min(lo, 0); }
  if (hi - lo < 1e-6) { hi += 1; lo -= 1; }
  const span = hi - lo; hi += span * 0.08; lo -= span * 0.08;
  const g = !!opts.grid, pl = g ? 46 : 4, pr = 8, pt = 8, pb = g ? 20 : 4;
  const X = i => pl + i / (vals.length - 1) * (w - pl - pr), Y = v => pt + (hi - v) / (hi - lo) * (h - pt - pb);
  const pts = vals.map((v, i) => X(i).toFixed(1) + ',' + Y(v).toFixed(1)).join(' ');
  let out = '';
  if (g) {
    for (let k = 0; k <= 4; k++) { const v = lo + (hi - lo) * k / 4, y = Y(v).toFixed(1); out += `<line x1="${pl}" x2="${w - pr}" y1="${y}" y2="${y}" stroke="#b49c70" stroke-width="1" opacity="${k ? .45 : .8}"/><text x="${pl - 6}" y="${+y + 4}" text-anchor="end" fill="#75604a" font-size="11">${v.toFixed(opts.dp != null ? opts.dp : (hi - lo < 8 ? 1 : 0))}</text>`; }
    const n = vals.length, step = Math.max(1, Math.ceil(n / Math.max(2, Math.floor((w - pl - pr) / 64)))); for (let i = 0; i < n; i++) { const back = n - 1 - i; if (back % step) continue; const x = X(i).toFixed(1); out += `<line x1="${x}" x2="${x}" y1="${pt}" y2="${h - pb}" stroke="#b49c70" stroke-width="1" opacity=".25"/><text x="${x}" y="${h - 5}" text-anchor="${back ? 'middle' : 'end'}" fill="#75604a" font-size="10.5">${back ? '−' + back + ' ' + (opts.unit || 'mo') : 'now'}</text>`; }
  }
  if (opts.base != null) out += `<line x1="${pl}" x2="${w - pr}" y1="${Y(opts.base)}" y2="${Y(opts.base)}" stroke="#6b1c25" stroke-dasharray="5 4" stroke-width="1" opacity=".55"/>`;
  if (opts.zero && lo < 0 && hi > 0) out += `<line x1="${pl}" x2="${w - pr}" y1="${Y(0)}" y2="${Y(0)}" stroke="#a12419" stroke-width="1" opacity=".6"/>`;
  const id = 'sg' + w + '_' + h + '_' + String(col).replace(/[^0-9a-z]/gi, '');
  const area = `${X(0).toFixed(1)},${(h - pb).toFixed(1)} ${pts} ${X(vals.length - 1).toFixed(1)},${(h - pb).toFixed(1)}`;
  const lab = !g && opts.labels ? `<text x="${w - 6}" y="14" text-anchor="end" fill="#75604a" font-size="10.5">${(hi).toFixed(opts.dp || 0)}</text><text x="${w - 6}" y="${h - 6}" text-anchor="end" fill="#75604a" font-size="10.5">${(lo).toFixed(opts.dp || 0)}</text>` : '';
  const last = vals[vals.length - 1];
  return `<svg width="${w}" height="${h}" class="spark"><defs><linearGradient id="${id}" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="${col}" stop-opacity=".28"/><stop offset="1" stop-color="${col}" stop-opacity="0"/></linearGradient></defs>${out}
    <polygon points="${area}" fill="url(#${id})"/><polyline points="${pts}" fill="none" stroke="${col}" stroke-width="2.2" stroke-linejoin="round"/><circle cx="${X(vals.length - 1)}" cy="${Y(last)}" r="3.5" fill="${col}" stroke="#f6eedb" stroke-width="1.5"/>${lab}</svg>`;
}
const nwNation = () => G.player || VIEW.viewer || NW.k || (G.c[CKEYS[0]].alive ? CKEYS[0] : CKEYS.find(k => G.c[k].alive));

