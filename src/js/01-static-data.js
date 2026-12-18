// ======================= STATIC DATA =======================
const S = 1;                       // render scale (world px per map px)
const MW = MAPDATA.W, MH = MAPDATA.H, NPIX = MW * MH;
const PROV = MAPDATA.provinces, NP = PROV.length;
const CDEF = MAPDATA.countries, CKEYS = CDEF.map(c => c.key), NCT = CKEYS.length;
// soften the nations' colours to muted, painterly atlas tones
function softenColor(c) {
  let [r, g, b] = c.map(v => v / 255); const mx = Math.max(r, g, b), mn = Math.min(r, g, b); let h = 0, sat = 0, l = (mx + mn) / 2;
  if (mx !== mn) { const d = mx - mn; sat = l > 0.5 ? d / (2 - mx - mn) : d / (mx + mn); h = mx === r ? (g - b) / d + (g < b ? 6 : 0) : mx === g ? (b - r) / d + 2 : (r - g) / d + 4; h /= 6; }
  sat = Math.min(0.52, sat * 0.72); l = 0.2 + l * 0.6;
  const q = l < 0.5 ? l * (1 + sat) : l + sat - l * sat, p = 2 * l - q;
  const f = t => { t = (t + 1) % 1; return t < 1 / 6 ? p + (q - p) * 6 * t : t < 1 / 2 ? q : t < 2 / 3 ? p + (q - p) * (2 / 3 - t) * 6 : p; };
  const out = [f(h + 1 / 3), f(h), f(h - 1 / 3)].map(v => v * 255);
  return out.map((v, i) => Math.round(v * 0.92 + [214, 204, 180][i] * 0.08));
}
CDEF.forEach(c => { c.color = softenColor(c.color); });
const CBY = {}, CIDX = {}; CDEF.forEach((c, i) => { CBY[c.key] = c; CIDX[c.key] = i; });
// rebels: a pseudo-nation that only exists on the battlefield
const RI = NCT, NA = NCT + 1, ALL = CKEYS.concat(['REB']);
CBY.REB = { key: 'REB', name: 'Rebels', color: [70, 70, 74] }; CIDX.REB = RI;
const CITIES = MAPDATA.cities;
// starting population of every province (the old development figures, turned into people)
const SPARSE = { TOR: 0.5, GHA: 0.5, KAV: 0.5, PIR: 0.5 };   // thinly settled small realms (cities keep their people)
const RAWPOP = new Float64Array(NP), BASEPOP = new Float64Array(NP);
(function () {
  const cityP = new Set(MAPDATA.cities.map(c => c.p));
  for (let p = 0; p < NP; p++) {
    let h = Math.imul(p + 1, 2654435761) ^ Math.imul(16, 40503); h ^= h >>> 15; h = Math.imul(h, 2246822519); h ^= h >>> 13;
    RAWPOP[p] = Math.round(PROV[p].dev * 4000 * (0.8 + 0.4 * ((h >>> 0) / 4294967296)) + 3000);
    BASEPOP[p] = Math.round(RAWPOP[p] * (!cityP.has(p) && SPARSE[PROV[p].country] ? SPARSE[PROV[p].country] : 1));
    delete PROV[p].dev;
  }
})();
const NEI = Array.from({ length: NP }, () => []);
for (const [a, b, r, s] of MAPDATA.adj) { NEI[a].push({ to: b, river: !!r, strait: !!s }); NEI[b].push({ to: a, river: !!r, strait: !!s }); }
const POUT = Array.from({ length: NP }, () => []);
for (const [a, b, lines] of MAPDATA.borders) { if (a >= 2) POUT[a - 2].push(...lines); if (b >= 2) POUT[b - 2].push(...lines); }

const TERRAIN = {
  plains:    { name: 'Plains',    move: 1.0,  def: 1.0,  col: [146, 166, 96],  h: 0.25, amp: 0.05 },
  farmland:  { name: 'Farmland',  move: 1.0,  def: 1.0,  col: [172, 174, 104], h: 0.2,  amp: 0.04 },
  forest:    { name: 'Forest',    move: 0.75, def: 1.2,  col: [76, 112, 60],   h: 0.32, amp: 0.08 },
  hills:     { name: 'Hills',     move: 0.7,  def: 1.25, col: [150, 140, 98],  h: 0.45, amp: 0.14 },
  mountains: { name: 'Mountains', move: 0.4,  def: 1.5,  col: [138, 128, 116], h: 0.55, amp: 0.2 },
  marsh:     { name: 'Marsh',     move: 0.6,  def: 1.15, col: [104, 128, 96],  h: 0.1,  amp: 0.03 },
};
const DOT = { cost: 30, men: 1000, days: 14, upkeep: 1.8, speed: 0.37, R: 1.4, contact: 4.2, dmg: 0.45, heal: 0.3, attr: 0.25 };
const PERS = {
  Aggressive:   { aggr: 0.9,  ratio: 1.15, ally: 0.3, peace: -5, army: 0.85, off: 0.8,  desc: 'Seeks war whenever it has the upper hand.' },
  Expansionist: { aggr: 0.7,  ratio: 1.3,  ally: 0.5, peace: 0,  army: 0.75, off: 0.9,  desc: 'Steadily grows its borders through conquest.' },
  Opportunist:  { aggr: 0.5,  ratio: 1.6,  ally: 0.5, peace: 5,  army: 0.65, off: 1.0,  desc: 'Strikes at weakened neighbours.' },
  Diplomatic:   { aggr: 0.2,  ratio: 2.2,  ally: 0.9, peace: 10, army: 0.55, off: 1.2,  desc: 'Prefers alliances and treaties to war.' },
  Defensive:    { aggr: 0.1,  ratio: 2.8,  ally: 0.7, peace: 10, army: 0.6,  off: 1.4,  desc: 'Builds strong defences and avoids wars.' },
  Isolationist: { aggr: 0.05, ratio: 3.5,  ally: 0.1, peace: 5,  army: 0.6,  off: 1.5,  desc: 'Keeps to itself and trusts no one.' },
};
const DEFAULT_PERS = { DRI: 'Expansionist', TOR: 'Opportunist', GHA: 'Defensive', PIR: 'Diplomatic', KAV: 'Defensive', TAN: 'Aggressive', TAG: 'Opportunist', BOR: 'Aggressive', OSE: 'Isolationist', OTO: 'Expansionist' };
const START_DATE = Date.UTC(1880, 0, 1);
const HOURS_PER_SEC = [0, 4, 10, 24, 60, 160]; // simulation steps per second
const HSTEP = 2; // hours that pass in one simulation step (time runs twice as fast; armies move the same per step)
const H_DAY = 24, H_YEAR = 24 * 365;
const MONTHS = ['January', 'February', 'March', 'April', 'May', 'June', 'July', 'August', 'September', 'October', 'November', 'December'];

function cname(k) { return CBY[k] ? CBY[k].name : k; }
function ccol(k) { return CBY[k] ? CBY[k].color : [128, 128, 128]; }
function rgb(c, a) { return a == null ? `rgb(${c[0]},${c[1]},${c[2]})` : `rgba(${c[0]},${c[1]},${c[2]},${a})`; }
const pk = (a, b) => a < b ? a + '|' + b : b + '|' + a;
const clamp = (v, a, b) => v < a ? a : v > b ? b : v;
let _seed = 12345;
function srand(s) { _seed = s >>> 0 || 1; }
function rnd() { _seed ^= _seed << 13; _seed >>>= 0; _seed ^= _seed >>> 17; _seed ^= _seed << 5; _seed >>>= 0; return _seed / 4294967296; }

