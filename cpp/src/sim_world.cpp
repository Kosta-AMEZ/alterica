// The world simulation: control grid, game set-up, armies (movement, combat, supply), time, recruiting, rebels.
#include "game.h"
#include "mapfield.h"
#include <algorithm>
#include <ctime>

using namespace D;

std::unique_ptr<GameState> G;
int GW = 0, GH = 0, NC = 0;
std::vector<int16_t> cellProv, cityZone, cityAt;
std::vector<float> cellMove, cellDef;
std::vector<uint8_t> cellRiver;
std::vector<std::vector<int>> provCells;
std::vector<int8_t> OWNI;
std::vector<uint8_t> CTRL;
std::vector<int> ctrlDirty; bool ctrlAllDirty = true;
std::vector<uint8_t> WARM, FRM;
std::vector<int> CITYCTRL, OCC, OWNCELLS;
uint32_t ctrlVer = 0; static bool occFull = true;
void ctrlBulkChanged() { ctrlVer++; occFull = true; }
std::vector<std::vector<uint8_t>> SUP; std::vector<bool> hasSup;
std::vector<NatRec> NATREC; std::vector<double> PRODRGO;
std::set<int> dirtyProvs;
std::vector<std::unique_ptr<Dot>> graveyard;
std::function<void(const LogEntry&)> onLog;
std::function<void(const Popup&)> onPopup;
std::function<void(const std::string&, Dot*)> onChange;
std::function<void(const News&)> onNews;

// ======================= RANDOM =======================
uint32_t rngSeed = 12345;
void srand32(uint32_t s) { rngSeed = s ? s : 1; }
double rnd() { rngSeed ^= rngSeed << 13; rngSeed ^= rngSeed >> 17; rngSeed ^= rngSeed << 5; return rngSeed / 4294967296.0; }

// ======================= CONTROL GRID =======================
void initGrid() {
  GW = (MW + CELL - 1) / CELL; GH = (MH + CELL - 1) / CELL; NC = GW * GH;
  cellProv.assign(NC, -1); cellMove.assign(NC, 0); cellDef.assign(NC, 1); cellRiver.assign(NC, 0); cityZone.assign(NC, -1); cityAt.assign(NC, -1);
  provCells.assign(NP, {});
  for (int gy = 0; gy < GH; gy++) for (int gx = 0; gx < GW; gx++) {
    int c = gy * GW + gx;
    int px = std::min(MW - 1, gx * CELL + (CELL >> 1)), py = std::min(MH - 1, gy * CELL + (CELL >> 1)), i = py * MW + px;
    int id = IDS[i], f = FLAGS[i];
    if (id < 2) continue;
    int p = id - 2; cellProv[c] = (int16_t)p; provCells[p].push_back(c);
    // local terrain (forest/hill/marsh patches inside provinces), mountain slopes and rivers
    int t = MF::terrainAt(px, py); if (t == TR_MOUNTAINS) t = TR_HILLS;
    double mv = terrains[t].move, df = terrains[t].def;
    if (f & 4) { mv = terrains[TR_MOUNTAINS].move; df = terrains[TR_MOUNTAINS].def; }
    bool riv = false;
    for (int yy = gy * CELL; yy < std::min(MH, gy * CELL + CELL) && !riv; yy++)
      for (int xx = gx * CELL; xx < std::min(MW, gx * CELL + CELL); xx++) if (FLAGS[yy * MW + xx] & 1) { riv = true; break; }
    if (riv) { mv = std::min(mv, 0.5); df = std::min(df, 0.9); cellRiver[c] = 1; }
    if (f & 8) mv = 0;
    cellMove[c] = (float)mv; cellDef[c] = (float)df;
  }
  for (int ci = 0; ci < (int)cities.size(); ci++) {
    CityDef& ct = cities[ci];
    int gx = (int)std::floor(ct.x / CELL), gy = (int)std::floor(ct.y / CELL);
    int best = gy * GW + gx;
    if (cellMove[best] <= 0) {  // make sure the city stands on passable ground
      int bd = 1000000000;
      for (int dy = -4; dy <= 4; dy++) for (int dx = -4; dx <= 4; dx++) {
        int c = (gy + dy) * GW + gx + dx; if (c < 0 || c >= NC) continue;
        if (cellMove[c] > 0 && cellProv[c] == ct.p && dx * dx + dy * dy < bd) { bd = dx * dx + dy * dy; best = c; }
      }
    }
    ct.cell = best; ct.x = (best % GW) * CELL + CELL / 2.0; ct.y = (best / GW) * CELL + CELL / 2.0;
    cityAt[best] = (int16_t)ci;
    for (int dy = -2; dy <= 2; dy++) for (int dx = -2; dx <= 2; dx++) {
      int c = best + dy * GW + dx; if (c >= 0 && c < NC && dx * dx + dy * dy <= 4) cityZone[c] = (int16_t)ci;
    }
  }
  OWNI.assign(NP, 0); CTRL.assign(NC, 0); WARM.assign(NA * NA, 0); FRM.assign(NA * NA, 0);
  CITYCTRL.assign(cities.size(), -1); OCC.assign(NA * NA, 0); OWNCELLS.assign(NA, 0);
  SUP.assign(NCT, {}); hasSup.assign(NCT, false); NATREC.assign(NCT, NatRec{}); PRODRGO.assign(NP, 0);
}

// ======================= STATE =======================
static std::vector<int> TIDY;
static void clearHash();
void news(News n) { n.h = G->hour; if (onNews) onNews(n); }

void newGame(int player, uint32_t seed) {
  srand32(seed ? seed : (uint32_t)(std::time(nullptr) & 0xffffff));
  graveyard.clear(); clearHash(); TIDY.clear(); ctrlDirty.clear(); dirtyProvs.clear();
  for (auto& ct : cities) ct.lastLog = -1e9;
  G = std::make_unique<GameState>();
  GameState& g = *G;
  g.player = player;
  g.owner.resize(NP); for (int p = 0; p < NP; p++) g.owner[p] = provs[p].owner;
  g.c.assign(NCT, CState{});
  for (int k = 0; k < NCT; k++) { g.c[k].capital = countries[k].capital; g.c[k].pers = countries[k].pers; }
  g.rel.assign(NCT * NCT, 0); g.ally.assign(NCT * NCT, 0); g.nap.assign(NCT * NCT, 0); g.truce.assign(NCT * NCT, 0);
  g.kills.assign(NA * NA, 0); g.wsc.assign(NA * NA, WSParts{});
  syncOwners();
  for (int c = 0; c < NC; c++) CTRL[c] = cellProv[c] >= 0 ? OWNI[cellProv[c]] + 1 : 0;
  ctrlBulkChanged(); ctrlAllDirty = true; refreshCities();
  auto nb = countryNeighbours();
  // relations, in the order of the nations' keys
  std::vector<int> order(NCT); for (int i = 0; i < NCT; i++) order[i] = i;
  std::sort(order.begin(), order.end(), [](int a, int b) { return countries[a].key < countries[b].key; });
  for (int a : order) for (int b : order) if (countries[a].key < countries[b].key) {
    double v = nb[a].count(b) ? jsRoundD(rnd() * 50 - 25) : jsRoundD(rnd() * 30);
    g.rel[a * NCT + b] = v + jsRoundD(rnd() * 10 - 5); g.rel[b * NCT + a] = v + jsRoundD(rnd() * 10 - 5);
  }
  for (int k = 0; k < NCT; k++) {
    CState& c = g.c[k]; double bp = 0; for (int p = 0; p < NP; p++) if (provs[p].owner == k) bp += RAWPOP[p];
    c.gold = jsRoundD(150 + bp / 3300);
    int n = startArmies(k);
    auto cs = citiesOf(k, false);
    if (cs.empty()) continue;
    for (int j = 0; j < n; j++) { const CityDef& ct = cities[cs[j % cs.size()]]; spawnDot(k, ct.x, ct.y, 100); }
  }
  rebuildDiplo(); recountOcc();
  initEconomy(g); econMonthly(true);
  for (int k = 0; k < NCT; k++) { CState& c = g.c[k]; c.mp = c.mpMax = soldierCount(k); c.mpInc = 0; }
  logMsg(std::string("The year is ") + std::to_string(def.startYear) + ". " + (player >= 0 ? "You lead " + cname(player) + "." : "Observer mode: the realms act on their own."), "info");
}
static int startArmiesFor(double pop) { return std::max(5, jsRound(pop / 44000) + 2); }
int startArmies(int k) { double s = 0; for (int p = 0; p < NP; p++) if (provs[p].owner == k) s += RAWPOP[p]; return startArmiesFor(s); }
void syncOwners() { for (int p = 0; p < NP; p++) OWNI[p] = (int8_t)G->owner[p]; ctrlBulkChanged(); }
void refreshCities() { for (size_t i = 0; i < cities.size(); i++) CITYCTRL[i] = CTRL[cities[i].cell] - 1; }
Dot* spawnDot(int oi, double x, double y, double hp) {
  double bx = x, by = y;  // find a passable spot near (x, y)
  for (int r = 0; r < 30; r++) {
    double a = rnd() * PI * 2, tx = x + std::cos(a) * (r * 0.5 + 1), ty = y + std::sin(a) * (r * 0.5 + 1);
    int c = cellOf(tx, ty);
    if (cellMove[c] > 0 && cellProv[c] >= 0) { bx = tx; by = ty; break; }
  }
  auto d = std::make_unique<Dot>();
  d->id = G->nextId++; d->oi = oi; d->x = bx; d->y = by; d->hp = hp; d->tx = bx; d->ty = by;
  Dot* raw = d.get();
  G->dots.push_back(std::move(d));
  return raw;
}
void removeDot(Dot* d) {
  auto& v = G->dots;
  for (size_t i = 0; i < v.size(); i++) if (v[i].get() == d) { d->dead = true; graveyard.push_back(std::move(v[i])); v.erase(v.begin() + i); return; }
}

// ======================= HELPERS =======================
static inline int pk(int a, int b) { return a * NCT + b; }
std::vector<int> provsOf(int k) { std::vector<int> r; for (int i = 0; i < NP; i++) if (G->owner[i] == k) r.push_back(i); return r; }
int dotCount(int k) { int n = 0; for (auto& d : G->dots) if (d->oi == k) n++; return n; }
double dotStrength(int k) { double s = 0; for (auto& d : G->dots) if (d->oi == k) s += d->hp / 100; return s; }
bool isAlly(int a, int b) { return a < NCT && b < NCT && a >= 0 && b >= 0 && G->ally[pk(a, b)]; }
bool hasNap(int a, int b) { return a < NCT && b < NCT && a >= 0 && b >= 0 && G->nap[pk(a, b)]; }
double truceUntil(int a, int b) { if (a >= NCT || b >= NCT || a < 0 || b < 0) return 0; double t = G->truce[pk(a, b)]; return t > G->hour ? t : 0; }
static std::set<long> WARSET, SIDESET;
static inline long pkey(int a, int b) { return a < b ? (long)a * 64 + b : (long)b * 64 + a; }
bool atWar(int a, int b) {
  if (a == RI || b == RI) return a != b && G->rebActive;
  return a != b && WARSET.count(pkey(a, b));
}
bool sameSide(int a, int b) { return a == b || isAlly(a, b) || SIDESET.count(pkey(a, b)); }
// Armies may enter only their own land, the land of nations fighting beside them in a current war,
// and enemy land. An alliance alone (at peace) or a neutral nation gives no right of passage.
bool friendly(int a, int b) { return a == b || (SIDESET.count(pkey(a, b)) && !atWar(a, b)); }
std::vector<int> alliesOf(int k) { std::vector<int> r; for (int x = 0; x < NCT; x++) if (x != k && G->c[x].alive && isAlly(k, x)) r.push_back(x); return r; }
std::vector<int> enemiesOf(int k) { std::vector<int> r; for (int x = 0; x < NCT; x++) if (G->c[x].alive && atWar(k, x)) r.push_back(x); return r; }
static bool has(const std::vector<int>& v, int x) { return std::find(v.begin(), v.end(), x) != v.end(); }
std::vector<War*> warsOf(int k) { std::vector<War*> r; for (auto& w : G->wars) if (has(w->att, k) || has(w->def, k)) r.push_back(w.get()); return r; }
int sideOf(const War& w, int k) { return has(w.att, k) ? SIDE_ATT : has(w.def, k) ? SIDE_DEF : SIDE_NONE; }
War* warBetween(int a, int b) {
  for (auto& w : G->wars) if ((has(w->att, a) && has(w->def, b)) || (has(w->def, a) && has(w->att, b))) return w.get();
  return nullptr;
}
War* warById(int id) { for (auto& w : G->wars) if (w->id == id) return w.get(); return nullptr; }
double rel(int a, int b) { return G->rel[pk(a, b)]; }
void addRel(int a, int b, double v) { G->rel[pk(a, b)] = clampv(G->rel[pk(a, b)] + v, -200.0, 200.0); }
void setRel(int a, int b, double v) { G->rel[pk(a, b)] = v; }
std::vector<int> citiesOf(int k, bool controlled) {
  std::vector<int> r;
  for (int i = 0; i < (int)cities.size(); i++) if (controlled ? CITYCTRL[i] == k : G->owner[cities[i].p] == k) r.push_back(i);
  return r;
}
static uint32_t diploVer = 0;
void rebuildDiplo() {
  diploVer++;
  WARSET.clear(); SIDESET.clear();
  for (auto& w : G->wars) {
    for (int a : w->att) for (int b : w->def) WARSET.insert(pkey(a, b));
    for (auto* s : {&w->att, &w->def}) for (int a : *s) for (int b : *s) if (a != b) SIDESET.insert(pkey(a, b));
  }
  for (int i = 0; i < NA; i++) for (int j = 0; j < NA; j++) {
    WARM[i * NA + j] = atWar(i, j) ? 1 : 0;
    FRM[i * NA + j] = friendly(i, j) ? 1 : 0;
  }
}
std::vector<std::set<int>> countryNeighbours() {
  std::vector<std::set<int>> r(NCT);
  for (int i = 0; i < NP; i++) for (const Edge& e : NEI[i]) { int a = G->owner[i], b = G->owner[e.to]; if (a != b) { r[a].insert(b); r[b].insert(a); } }
  return r;
}
const char* MONTHS[12] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};
static long daysFromCivil(int y, int m, int d) {
  y -= m <= 2; long era = (y >= 0 ? y : y - 399) / 400; long yoe = y - era * 400;
  long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1; long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}
CivilDate dateOf(double h) {
  long z = daysFromCivil(def.startYear, def.startMonth, def.startDay) + (long)std::floor(h / 24);
  long wd = ((z % 7) + 7 + 4) % 7;
  z += 719468; long era = (z >= 0 ? z : z - 146096) / 146097; long doe = z - era * 146097;
  long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365; long y = yoe + era * 400;
  long doy = doe - (365 * yoe + yoe / 4 - yoe / 100); long mp = (5 * doy + 2) / 153;
  int d = (int)(doy - (153 * mp + 2) / 5 + 1); int m = (int)(mp < 10 ? mp + 3 : mp - 9);
  return CivilDate{(int)(y + (m <= 2)), m, d, (int)wd};
}
std::string dateStr(double h, bool shortForm) {
  CivilDate d = dateOf(h);
  std::string mon = MONTHS[d.m - 1];
  if (shortForm) mon = mon.substr(0, 3);
  return std::to_string(d.d) + " " + mon + " " + std::to_string(d.y);
}
void logMsg(const std::string& text, const std::string& type, std::vector<int> keys) {
  LogEntry e{G->hour, text, type, std::move(keys)};
  G->log.push_back(e); if (G->log.size() > 200) G->log.pop_front();
  if (onLog) onLog(e);
}
void markDirty(int p) { dirtyProvs.insert(p); }
void markAllDirty() { for (int i = 0; i < NP; i++) dirtyProvs.insert(i); }

// ---- tidy occupation: fill the ragged holes and slivers armies leave behind as they paint ----
void tidyOccupation() {
  if (TIDY.empty()) return;
  std::vector<uint8_t> seen(NC, 0); std::vector<int> list;
  for (int c : TIDY) {
    int x = c % GW, y = c / GW;
    for (int dy = -2; dy <= 2; dy++) for (int dx = -2; dx <= 2; dx++) {
      int xx = x + dx, yy = y + dy; if (xx < 0 || yy < 0 || xx >= GW || yy >= GH) continue;
      int k = yy * GW + xx; if (!seen[k]) { seen[k] = 1; list.push_back(k); }
    }
  }
  TIDY.clear();
  std::vector<int> cnt(NA), changes;
  for (int c : list) {
    int p = cellProv[c]; if (p < 0) continue;
    int x = CTRL[c] - 1, own = OWNI[p];
    if (x != own && x != RI && x >= 0 && !WARM[x * NA + own]) { changes.push_back(c); changes.push_back(own); continue; }  // stale occupation
    if (cityAt[c] >= 0) continue;  // a city is held by whoever took it
    int cx = c % GW, cy = c / GW, land = 0; std::fill(cnt.begin(), cnt.end(), 0);
    for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
      if (!dx && !dy) continue; int xx = cx + dx, yy = cy + dy; if (xx < 0 || yy < 0 || xx >= GW || yy >= GH) continue;
      int k = yy * GW + xx; if (cellProv[k] < 0) continue; int v = CTRL[k] - 1; if (v < 0) continue; cnt[v]++; land++;
    }
    int m = -1, mc = 0; for (int v = 0; v < NA; v++) if (cnt[v] > mc) { mc = cnt[v]; m = v; }
    if (m >= 0 && m != x && land >= 3 && mc >= land - 1 && (m == own || m == RI || WARM[m * NA + own])) { changes.push_back(c); changes.push_back(m); }
  }
  for (size_t i = 0; i < changes.size(); i += 2) setCtrl(changes[i], changes[i + 1]);
  TIDY.clear();
}
void setCtrl(int c, int ni) {
  int old = CTRL[c] - 1; if (old == ni) return;
  CTRL[c] = (uint8_t)(ni + 1); ctrlDirty.push_back(c); TIDY.push_back(c); ctrlVer++;
  { int pp = cellProv[c]; if (pp >= 0) { int o = OWNI[pp]; if (old != o && old >= 0) OCC[old * NA + o]--; if (ni != o && ni >= 0) OCC[ni * NA + o]++; } }
  int ci = cityAt[c];
  if (ci >= 0) {
    CITYCTRL[ci] = ni;
    CityDef& ct = cities[ci]; int ow = G->owner[ct.p];
    if (ni != ow && ct.p == G->c[ow].capital) {
      War* w = warBetween(ni, ow);
      if (w && !has(w->capNews, ci)) {
        w->capNews.push_back(ci);
        News n; n.kind = NEWS_CAPITAL; n.city = ct.name; n.by = ni; n.of = ow; news(n);
      }
    }
    if (G->hour - ct.lastLog > 72) {
      ct.lastLog = G->hour;
      if (ni == RI) logMsg("Rebels have seized " + ct.name + " in " + cname(ow) + "!", "cap", {ow});
      else if (ni != ow) logMsg(cname(ni) + " has captured " + (ct.cap ? "the capital " : "") + ct.name + (ct.cap ? " of " + cname(ow) : "") + "!", "cap", {ni, ow});
      else logMsg(cname(ow) + " has retaken " + ct.name + ".", "cap", {ow, old});
    }
  }
}

// ======================= PATHFINDING =======================
// A* on the control grid itself, so narrow mountain passes are found exactly
static std::vector<float> _g, _heapF; static std::vector<int> _from, _heapN; static std::vector<uint32_t> _stamp, _closed;
static uint32_t _gen = 1;
static const int DXS[8] = {1, -1, 0, 0, 1, 1, -1, -1}, DYS[8] = {0, 0, 1, -1, 1, -1, 1, -1};
bool lineClear(int oi, double x0, double y0, double x1, double y1) {
  // exact grid traversal: every cell the segment touches must be enterable
  int gx = (int)std::floor(x0 / CELL), gy = (int)std::floor(y0 / CELL);
  int ex = (int)std::floor(x1 / CELL), ey = (int)std::floor(y1 / CELL);
  double dx = x1 - x0, dy = y1 - y0;
  int sx = dx > 0 ? 1 : -1, sy = dy > 0 ? 1 : -1;
  const double INF = 1e300;
  double tdx = dx != 0 ? std::fabs(CELL / dx) : INF, tdy = dy != 0 ? std::fabs(CELL / dy) : INF;
  double tmx = dx != 0 ? ((sx > 0 ? (gx + 1) * CELL - x0 : x0 - gx * CELL) / std::fabs(dx)) : INF;
  double tmy = dy != 0 ? ((sy > 0 ? (gy + 1) * CELL - y0 : y0 - gy * CELL) / std::fabs(dy)) : INF;
  for (int guard = 0; guard < 4000; guard++) {
    if (gx < 0 || gy < 0 || gx >= GW || gy >= GH) return false;
    if (guard > 0 && !canEnterCell(oi, gy * GW + gx)) return false;
    if (gx == ex && gy == ey) return true;
    if (std::fabs(tmx - tmy) < 1e-9) {  // passing exactly through a corner: both side cells must be open
      int c1 = gy * GW + gx + sx, c2 = (gy + sy) * GW + gx;
      if (c1 < 0 || c1 >= NC || c2 < 0 || c2 >= NC || !canEnterCell(oi, c1) || !canEnterCell(oi, c2)) return false;
      gx += sx; gy += sy; tmx += tdx; tmy += tdy;
    } else if (tmx < tmy) { gx += sx; tmx += tdx; } else { gy += sy; tmy += tdy; }
    if (tmx > 1 + 1e-9 && tmy > 1 + 1e-9 && !(gx == ex && gy == ey)) {
      if (gx < 0 || gy < 0 || gx >= GW || gy >= GH) return false;
      return canEnterCell(oi, gy * GW + gx);
    }
  }
  return true;
}
int nearestEnterable(int oi, double x, double y, int rmax) {
  int gx = (int)std::floor(x / CELL), gy = (int)std::floor(y / CELL);
  for (int r = 0; r <= rmax; r++) {
    int best = -1, bd = 1000000000;
    for (int dy = -r; dy <= r; dy++) for (int dx = -r; dx <= r; dx++) {
      if (std::max(std::abs(dx), std::abs(dy)) != r) continue;
      int X = gx + dx, Y = gy + dy; if (X < 0 || Y < 0 || X >= GW || Y >= GH) continue;
      int c = Y * GW + X; if (canEnterCell(oi, c) && dx * dx + dy * dy < bd) { bd = dx * dx + dy * dy; best = c; }
    }
    if (best >= 0) return best;
  }
  return -1;
}
// Regions a nation's armies can move within (4-connected enterable cells), worked out when first needed
// and kept until control of the map or the diplomacy changes. Lets impossible orders fail at once.
static std::vector<std::vector<int>> regLabel; static std::vector<std::pair<uint32_t, uint32_t>> regVer;
static bool sameRegion(int oi, int s, int t) {
  if ((int)regLabel.size() != NA) { regLabel.assign(NA, {}); regVer.assign(NA, {0xffffffff, 0xffffffff}); }
  auto& L = regLabel[oi];
  if (regVer[oi] != std::make_pair(ctrlVer, diploVer) || (int)L.size() != NC) {
    regVer[oi] = {ctrlVer, diploVer};
    L.assign(NC, -1);
    static std::vector<int> q; q.resize(NC);
    int lab = 0;
    for (int c0 = 0; c0 < NC; c0++) {
      if (L[c0] >= 0 || !canEnterCell(oi, c0)) continue;
      int qh = 0, qt = 0; q[qt++] = c0; L[c0] = lab;
      while (qh < qt) {
        int c = q[qh++], x = c % GW;
        int nb[4] = {x > 0 ? c - 1 : -1, x < GW - 1 ? c + 1 : -1, c >= GW ? c - GW : -1, c + GW < NC ? c + GW : -1};
        for (int n : nb) if (n >= 0 && L[n] < 0 && canEnterCell(oi, n)) { L[n] = lab; q[qt++] = n; }
      }
      lab++;
    }
  }
  return L[s] >= 0 && L[s] == L[t];
}
bool findPath(int oi, double x0, double y0, double x1, double y1, int maxIter, std::vector<Pt>& out) {
  out.clear();
  if (!canEnterCell(oi, cellOf(x1, y1))) return false;
  if (lineClear(oi, x0, y0, x1, y1)) { out.push_back({x1, y1}); return true; }
  int s = cellOf(x0, y0);
  if (!canEnterCell(oi, s)) { s = nearestEnterable(oi, x0, y0, 3); if (s < 0) return false; }
  int t = cellOf(x1, y1);
  if (!sameRegion(oi, s, t)) return false;  // no way through: don't search the whole map
  if ((int)_g.size() != NC) { _g.assign(NC, 0); _from.assign(NC, 0); _stamp.assign(NC, 0); _closed.assign(NC, 0); _heapN.assign(NC * 2, 0); _heapF.assign(NC * 2, 0); }
  _gen++; if (_gen > 4000000000u) { _gen = 1; std::fill(_stamp.begin(), _stamp.end(), 0); std::fill(_closed.begin(), _closed.end(), 0); }
  int tx = t % GW, ty = t / GW, HEAPMAX = NC * 2, hn = 0;
  auto push = [&](int n, float f) {
    if (hn >= HEAPMAX) return; int i = hn++;
    while (i > 0) { int p = (i - 1) >> 1; if (_heapF[p] <= f) break; _heapN[i] = _heapN[p]; _heapF[i] = _heapF[p]; i = p; }
    _heapN[i] = n; _heapF[i] = f;
  };
  auto pop = [&]() {
    int r = _heapN[0]; int ln = _heapN[--hn]; float lf = _heapF[hn]; int i = 0;
    for (;;) { int c = 2 * i + 1; if (c >= hn) break; if (c + 1 < hn && _heapF[c + 1] < _heapF[c]) c++; if (_heapF[c] >= lf) break; _heapN[i] = _heapN[c]; _heapF[i] = _heapF[c]; i = c; }
    _heapN[i] = ln; _heapF[i] = lf; return r;
  };
  _g[s] = 0; _stamp[s] = _gen; _from[s] = -1; push(s, 0);
  bool found = false; int iter = 0, lim = maxIter > 0 ? maxIter : 150000;
  while (hn > 0 && iter++ < lim) {
    int u = pop();
    if (_closed[u] == _gen) continue; _closed[u] = _gen;
    if (u == t) { found = true; break; }
    int ux = u % GW, uy = u / GW; float gu = _g[u];
    for (int k = 0; k < 8; k++) {
      int vx = ux + DXS[k], vy = uy + DYS[k]; if (vx < 0 || vy < 0 || vx >= GW || vy >= GH) continue;
      int v = vy * GW + vx; if (_closed[v] == _gen || !canEnterCell(oi, v)) continue;
      if (k >= 4 && (!canEnterCell(oi, uy * GW + vx) || !canEnterCell(oi, vy * GW + ux))) continue;
      float ng = gu + (k >= 4 ? 1.414f : 1.0f) / cellMove[v];
      if (_stamp[v] != _gen || ng < _g[v]) {
        _stamp[v] = _gen; _g[v] = ng; _from[v] = u;
        int ddx = std::abs(vx - tx), ddy = std::abs(vy - ty);
        push(v, ng + (std::max(ddx, ddy) + 0.414f * std::min(ddx, ddy)) * 1.25f);
      }
    }
  }
  if (!found) return false;
  std::vector<int> nodes; for (int x = t; x != -1; x = _from[x]) nodes.push_back(x);
  std::reverse(nodes.begin(), nodes.end());
  std::vector<Pt> pts; pts.reserve(nodes.size());
  for (int n : nodes) pts.push_back({(n % GW) * CELL + CELL / 2.0, (n / GW) * CELL + CELL / 2.0});
  pts.back() = {x1, y1};
  // string pulling (greedy forward)
  double ax = x0, ay = y0; size_t i = 0;
  while (i < pts.size()) {
    size_t j = i;
    while (j + 1 < pts.size() && lineClear(oi, ax, ay, pts[j + 1].x, pts[j + 1].y)) j++;
    out.push_back(pts[j]); ax = pts[j].x; ay = pts[j].y; i = j + 1;
  }
  return true;
}
bool orderDot(Dot* d, double x, double y, int maxIter) {
  std::vector<Pt> path;
  bool ok = findPath(d->oi, d->x, d->y, x, y, maxIter, path);
  if (!ok && !canEnterCell(d->oi, cellOf(x, y))) {
    int c = nearestEnterable(d->oi, x, y, 6);
    if (c >= 0) { x = (c % GW) * CELL + CELL / 2.0; y = (c / GW) * CELL + CELL / 2.0; ok = findPath(d->oi, d->x, d->y, x, y, maxIter, path); }
  }
  if (!ok) return false;
  d->path = std::move(path); d->tx = x; d->ty = y; d->rp = 0; d->sx = d->x; d->sy = d->y; d->st = G->hour;
  return true;
}

// ======================= SIMULATION =======================
static const int HB = 16; static int HBW = 0, HBH = 0;
static std::vector<std::vector<Dot*>> HASH; static std::vector<int> _usedB;
static void clearHash() { for (int i : _usedB) HASH[i].clear(); _usedB.clear(); }
void buildHash() {
  if (HASH.empty()) { HBW = (MW + HB - 1) / HB; HBH = (MH + HB - 1) / HB; HASH.assign(HBW * HBH, {}); }
  clearHash();
  for (auto& dp : G->dots) {
    Dot* d = dp.get();
    int i = clampv((int)std::floor(d->y / HB), 0, HBH - 1) * HBW + clampv((int)std::floor(d->x / HB), 0, HBW - 1);
    if (HASH[i].empty()) _usedB.push_back(i);
    HASH[i].push_back(d);
  }
}
void nearDots(double x, double y, double r, const std::function<void(Dot*)>& fn) {
  int x0 = std::max(0, (int)std::floor((x - r) / HB)), x1 = std::min(HBW - 1, (int)std::floor((x + r) / HB));
  int y0 = std::max(0, (int)std::floor((y - r) / HB)), y1 = std::min(HBH - 1, (int)std::floor((y + r) / HB));
  for (int by = y0; by <= y1; by++) for (int bx = x0; bx <= x1; bx++) for (Dot* d : HASH[by * HBW + bx]) fn(d);
}
// the same, without std::function overhead, for the hot loops
template <class F> static inline void nearT(double x, double y, double r, F&& fn) {
  int x0 = std::max(0, (int)std::floor((x - r) / HB)), x1 = std::min(HBW - 1, (int)std::floor((x + r) / HB));
  int y0 = std::max(0, (int)std::floor((y - r) / HB)), y1 = std::min(HBH - 1, (int)std::floor((y + r) / HB));
  for (int by = y0; by <= y1; by++) for (int bx = x0; bx <= x1; bx++) for (Dot* d : HASH[by * HBW + bx]) fn(d);
}
static const double BATTLE_GAP = 7 * 24;
static void recordLoss(Dot* d, int by, double men) {
  if (by < 0 || d->oi == RI || by == RI) return;
  War* w = warBetween(by, d->oi); if (!w) return;
  w->cas[d->oi] += men;
  int p = cellProv[cellOf(d->x, d->y)]; if (p < 0) return;
  auto& bs = w->battles;
  Battle* b = nullptr;
  for (int i = (int)bs.size() - 1; i >= 0 && i >= (int)bs.size() - 30; i--) if (bs[i].p == p && bs[i].end < 0) { b = &bs[i]; break; }
  if (!b) {
    Battle nb; nb.p = p; nb.start = G->hour; nb.last = G->hour; nb.loss.assign(NCT, 0); nb.killed.assign(NCT, 0); nb.side.assign(NCT, 0);
    bs.push_back(nb); if (bs.size() > 60) bs.erase(bs.begin());
    b = &bs.back();
  }
  b->last = G->hour;
  b->loss[d->oi] += men;
  b->side[d->oi] = sideOf(*w, d->oi); b->side[by] = sideOf(*w, by);
}
static void battleKill(Dot* d, int by) {
  War* w = by >= 0 ? warBetween(by, d->oi) : nullptr; if (!w) return;
  w->killed[d->oi] += 1;
  int p = cellProv[cellOf(d->x, d->y)];
  for (int i = (int)w->battles.size() - 1; i >= 0; i--) if (w->battles[i].p == p && w->battles[i].end < 0) { w->battles[i].killed[d->oi] += 1; break; }
}
static void killDot(Dot* d, int by) {
  if (by >= 0) { battleKill(d, by); G->kills[by * NA + d->oi] += 1; }
  removeDot(d);
  if (onChange) onChange("dot", d);
}
static void combat() {
  double C2 = def.dotContact * def.dotContact;
  for (auto& dp : G->dots) {
    Dot* d = dp.get(); d->eng = false; d->nearD = nullptr; d->din = 0; double bd = C2;
    nearT(d->x, d->y, def.dotContact, [&](Dot* e) {
      if (e->oi == d->oi || !WARM[d->oi * NA + e->oi]) return;
      double q = (e->x - d->x) * (e->x - d->x) + (e->y - d->y) * (e->y - d->y);
      if (q <= bd) { bd = q; d->nearD = e; }
    });
    if (d->nearD) d->eng = true;
  }
  for (auto& dp : G->dots) {
    Dot* d = dp.get(); Dot* e = d->nearD; if (!e) continue;
    double m = def.dotDmg * (0.5 + 0.5 * d->hp / 100) * armyEff(d->oi);
    int dc = cellOf(d->x, d->y), ec = cellOf(e->x, e->y);
    if (cellRiver[dc]) m *= 0.75;
    double df = cellDef[ec];
    int ex = CTRL[ec] - 1; if (ex >= 0 && FRM[e->oi * NA + ex]) df *= 1.25;
    int cz = cityZone[ec]; if (cz >= 0 && CITYCTRL[cz] >= 0 && FRM[e->oi * NA + CITYCTRL[cz]]) df *= 1.3;
    e->din += m / df; e->lastHit = d->oi;
  }
  std::vector<Dot*> all; for (auto& dp : G->dots) all.push_back(dp.get());
  for (Dot* d : all) {
    if (!d->din) continue;
    double dmg = std::min(std::max(0.0, d->hp), d->din * (0.85 + rnd() * 0.3));
    d->hp -= dmg;
    recordLoss(d, d->lastHit, dmg * def.dotMen / 100);
    if (d->hp <= 0) killDot(d, d->lastHit);
  }
}
static double provHeldFrac(int p, int a);
void battlesDaily() {
  for (auto& w : G->wars) {
    for (auto& b : w->battles) {
      if (b.end >= 0 || G->hour - b.last < BATTLE_GAP) continue;
      b.end = b.last;
      double la = 0, ld = 0; for (int k = 0; k < NCT; k++) { if (b.side[k] == SIDE_ATT) la += b.loss[k]; else ld += b.loss[k]; }
      // the side that bled less won; if even, whoever holds the province's ground
      int win = la < ld * 0.9 ? SIDE_ATT : ld < la * 0.9 ? SIDE_DEF : SIDE_NONE;
      if (!win) { double h = provHeldBy(b.p, w->la); win = h >= 0.5 ? SIDE_ATT : SIDE_DEF; }
      b.win = win;
    }
    // war score history, once a week
    if (std::fmod(G->hour / 24, 7) == 0) { w->hist.push_back(warScore(w->la, w->ld)); if (w->hist.size() > 160) w->hist.erase(w->hist.begin()); }
  }
}
static void moveDots() {
  double R2 = (def.dotR * 1.8) * (def.dotR * 1.8);
  std::vector<Dot*> all; for (auto& dp : G->dots) all.push_back(dp.get());
  for (Dot* d : all) {
    if (d->path.empty()) continue;
    double wx = d->path[0].x, wy = d->path[0].y;
    double dx = wx - d->x, dy = wy - d->y, dist = hypot2(dx, dy);
    int c0 = cellOf(d->x, d->y);
    double sp = def.dotSpeed * std::max(0.25, cellMove[c0] ? (double)cellMove[c0] : 0.25);
    if (d->eng && d->nearD) { Dot* e = d->nearD; sp *= (dx * (e->x - d->x) + dy * (e->y - d->y)) > 0 ? 0.06 : 0.75; }
    double nx, ny;
    if (dist <= sp) { nx = wx; ny = wy; } else { nx = d->x + dx / dist * sp; ny = d->y + dy / dist * sp; }
    if (!canEnterCell(d->oi, cellOf(nx, ny))) {
      // blocked (border changed or a corner was clipped): recalculate the route a few times before giving up
      if (d->rp < 3) { int rp = d->rp + 1; if (!orderDot(d, d->tx, d->ty, 60000)) d->path.clear(); d->rp = rp; } else d->path.clear();
      continue;
    }
    // don't walk through enemies
    bool blocked = false;
    nearT(nx, ny, 8, [&](Dot* e) {
      if (blocked || e->oi == d->oi || !WARM[d->oi * NA + e->oi]) return;
      double q = (e->x - nx) * (e->x - nx) + (e->y - ny) * (e->y - ny);
      if (q < R2 && q < (e->x - d->x) * (e->x - d->x) + (e->y - d->y) * (e->y - d->y)) blocked = true;
    });
    if (blocked) continue;
    d->x = nx; d->y = ny;
    if (dist <= sp) { d->path.erase(d->path.begin()); if (d->path.empty()) d->rp = 0; }
    // stuck detection: no real progress for two days while not fighting -> new route
    if (G->hour - d->st >= 48) {
      if (hypot2(d->x - d->sx, d->y - d->sy) < 2 && !d->eng && !d->path.empty()) {
        int rp = d->rp; if (rp < 3) { orderDot(d, d->tx, d->ty, 60000); d->rp = rp + 1; } else d->path.clear();
      }
      d->sx = d->x; d->sy = d->y; d->st = G->hour;
    }
  }
  // separation between friendly dots
  double SEP = def.dotR * 2.1;
  for (Dot* d : all) {
    nearT(d->x, d->y, SEP, [&](Dot* e) {
      if (e == d || e->oi != d->oi) return;
      double dx = d->x - e->x, dy = d->y - e->y, q = hypot2(dx, dy);
      if (q >= SEP) return;
      double push = (SEP - q) * 0.25;
      double ux = q > 0.01 ? dx / q : rnd() - 0.5, uy = q > 0.01 ? dy / q : rnd() - 0.5;
      double nx = d->x + ux * push, ny = d->y + uy * push;
      if (canEnterCell(d->oi, cellOf(nx, ny))) { d->x = nx; d->y = ny; }
    });
  }
}
static void paint() {
  for (auto& dp : G->dots) {
    Dot* d = dp.get();
    if (d->eng) continue;
    int gx = (int)std::floor(d->x / CELL), gy = (int)std::floor(d->y / CELL);
    for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
      if (dx * dx + dy * dy > 1) continue;
      int x = gx + dx, y = gy + dy; if (x < 0 || y < 0 || x >= GW || y >= GH) continue;
      int c = y * GW + x, p = cellProv[c]; if (p < 0) continue;
      int cur = CTRL[c] - 1; if (cur == d->oi) continue;
      if (cur < 0 || !WARM[d->oi * NA + cur]) continue;
      int own = OWNI[p];
      if (cityAt[c] >= 0) {
        bool held = false; const CityDef& ct = cities[cityAt[c]];
        nearT(ct.x, ct.y, 12, [&](Dot* e) { if (WARM[d->oi * NA + e->oi]) held = true; });
        if (held) continue;
      }
      setCtrl(c, (own != d->oi && FRM[d->oi * NA + own]) ? own : d->oi);
    }
  }
}
static void healAttr() {
  std::vector<Dot*> all; for (auto& dp : G->dots) all.push_back(dp.get());
  for (Dot* d : all) {
    if (d->eng || d->oi == RI) continue;
    int c = cellOf(d->x, d->y), x = CTRL[c] - 1;
    int sup = hasSup[d->oi] ? SUP[d->oi][c] : 1;
    if (!sup) {
      d->hp -= def.dotAttr;
      if (d->hp <= 0) { int o = d->oi; killDot(d, -1); if (o == G->player) logMsg("A cut-off army has starved and dissolved.", "bad"); }
    } else if (x >= 0 && FRM[d->oi * NA + x] && d->hp < 100) {
      CState& cs = G->c[d->oi];
      double amt = std::min(100 - d->hp, def.dotHeal * (d->path.empty() ? 1 : 0.4) * armySpend(d->oi)), men = amt * def.dotMen / 100;
      if (cs.mp >= men) { d->hp += amt; useMen(d->oi, men); }
    }
  }
}

// supply & encirclement
void computeSupply() {
  static std::vector<int> q;
  if ((int)q.size() != NC) q.assign(NC, 0);
  for (int oi = 0; oi < NCT; oi++) {
    hasSup[oi] = false;
    bool war = false; for (int j = 0; j < NA; j++) if (WARM[oi * NA + j]) { war = true; break; }
    if (!war || !G->c[oi].alive) continue;
    auto& sup = SUP[oi]; if ((int)sup.size() != NC) sup.assign(NC, 0); else std::fill(sup.begin(), sup.end(), 0);
    int qh = 0, qt = 0;
    for (auto& ct : cities) { int x = CTRL[ct.cell] - 1; if (x >= 0 && FRM[oi * NA + x] && !sup[ct.cell]) { sup[ct.cell] = 1; q[qt++] = ct.cell; } }
    while (qh < qt) {
      int c = q[qh++], x = c % GW;
      int nb[4] = {x > 0 ? c - 1 : -1, x < GW - 1 ? c + 1 : -1, c - GW, c + GW};
      for (int n : nb) {
        if (n < 0 || n >= NC || sup[n] || cellProv[n] < 0) continue;
        int k = CTRL[n] - 1; if (k < 0 || !FRM[oi * NA + k]) continue;
        sup[n] = 1; q[qt++] = n;
      }
    }
    hasSup[oi] = true;
  }
}
static std::vector<uint32_t> _pkMark, _pkSeen; static std::vector<int> _pkQ; static uint32_t _pkGen = 0;
static void collapsePockets() {
  if ((int)_pkMark.size() != NC) { _pkMark.assign(NC, 0); _pkSeen.assign(NC, 0); _pkQ.assign(NC, 0); }
  uint32_t gen = ++_pkGen;
  for (auto& d : G->dots) _pkMark[cellOf(d->x, d->y)] = gen;
  std::vector<int> border(NA);
  for (int oi = 0; oi < NCT; oi++) {
    if (!hasSup[oi]) continue;
    auto& sup = SUP[oi]; int own = oi + 1; uint32_t tag = gen * 16 + oi;
    for (int s = 0; s < NC; s++) {
      if (CTRL[s] != own || sup[s] || _pkSeen[s] == tag) continue;
      int qh = 0, qt = 0; _pkQ[qt++] = s; _pkSeen[s] = tag; bool hasDot = false; std::fill(border.begin(), border.end(), 0);
      while (qh < qt) {
        int c = _pkQ[qh++], x = c % GW;
        if (_pkMark[c] == gen && !hasDot) {
          double cx = (c % GW) * CELL + CELL / 2.0, cy = (c / GW) * CELL + CELL / 2.0;
          nearT(cx, cy, CELL, [&](Dot* d) { if (cellOf(d->x, d->y) == c && (d->oi == oi || FRM[oi * NA + d->oi])) hasDot = true; });
        }
        for (int k = 0; k < 4; k++) {
          int n = k == 0 ? (x > 0 ? c - 1 : -1) : k == 1 ? (x < GW - 1 ? c + 1 : -1) : k == 2 ? c - GW : c + GW;
          if (n < 0 || n >= NC || cellProv[n] < 0) continue;
          int kk = CTRL[n] - 1;
          if (kk == oi) { if (_pkSeen[n] != tag && !sup[n]) { _pkSeen[n] = tag; _pkQ[qt++] = n; } }
          else if (kk >= 0 && WARM[oi * NA + kk]) border[kk]++;
        }
      }
      if (hasDot || qt > 700) continue;
      int best = -1, bn = 0; for (int k = 0; k < NA; k++) if (border[k] > bn) { bn = border[k]; best = k; }
      if (best < 0) continue;
      for (int i = 0; i < qt; i++) { int cc = _pkQ[i], ow = OWNI[cellProv[cc]]; setCtrl(cc, (ow != best && FRM[best * NA + ow]) ? ow : best); }
    }
  }
}
void recountOcc() {
  if (!occFull) return;
  occFull = false;
  std::fill(OCC.begin(), OCC.end(), 0); std::fill(OWNCELLS.begin(), OWNCELLS.end(), 0);
  for (int c = 0; c < NC; c++) { int p = cellProv[c]; if (p < 0) continue; int o = OWNI[p], x = CTRL[c] - 1; OWNCELLS[o]++; if (x != o && x >= 0) OCC[x * NA + o]++; }
}

// ======================= TICK =======================
void stepHour() {
  graveyard.clear();
  G->hour += HSTEP;
  buildHash();
  combat();
  moveDots();
  paint();
  healAttr();
  if (std::fmod(G->hour, 24) == 0) {
    daily();
    if (dateOf(G->hour).d == 1) monthly();
  }
}
void daily() {
  computeSupply();
  buildHash();
  collapsePockets();
  recountOcc();
  for (int k = 0; k < NCT; k++) {
    CState& c = G->c[k]; if (!c.alive) continue;
    for (auto& it : c.queue) it.days--;
    std::vector<QueueItem> done, keep;
    for (auto& it : c.queue) (it.days <= 0 ? done : keep).push_back(it);
    c.queue = keep;
    for (auto& it : done) {
      int ci = it.city;
      if (CITYCTRL[ci] != k) { auto alt = citiesOf(k, true); ci = alt.empty() ? -1 : alt[0]; }
      if (ci < 0) { c.gold += def.dotCost; useMen(k, -def.dotMen); continue; }
      spawnDot(k, cities[ci].x, cities[ci].y, 100);
      if (k == G->player) logMsg("A new army has mustered at " + cities[ci].name + ".", "good");
    }
  }
  tidyOccupation();
  computeWarScores();
  battlesDaily();
  bool anyReb = false; for (auto& d : G->dots) if (d->oi == RI) { anyReb = true; break; }
  if (G->rebActive && !anyReb) { G->rebActive = false; revertRebelLand(); rebuildDiplo(); recountOcc(); }
  if (G->rebActive) rebelsDaily();
  aiDaily();
}
void monthly() {
  econMonthly(false);
  rebelConcessions();
  for (int k = 0; k < NCT; k++) {
    CState& c = G->c[k]; if (!c.alive) continue;
    if (c.gold < 0) {
      for (auto& d : G->dots) if (d->oi == k) d->hp = std::max(5.0, d->hp - 6);
      if (k == G->player) logMsg("The treasury is empty! Unpaid armies are deserting.", "bad");
    }
    for (int t : c.improve) { addRel(t, k, 4); if (rel(t, k) > 120) setRel(t, k, 120); }
  }
  for (int a = 0; a < NCT; a++) for (int b = 0; b < NCT; b++) if (a != b) {
    double r = rel(a, b);
    if (isAlly(a, b)) { if (r < 80) addRel(a, b, 1); }
    else if (atWar(a, b)) { if (r > -100) addRel(a, b, -2); }
    else if (r > 30) addRel(a, b, -0.5); else if (r < -30) addRel(a, b, 1);
  }
  checkEliminations();
  aiMonthly();
}

// ======================= RECRUITING =======================
bool canRecruit(int k) { return G->c[k].gold >= def.dotCost && G->c[k].mp >= def.dotMen && !citiesOf(k, true).empty(); }
bool recruit(int k, int ci) {
  CState& c = G->c[k];
  if (c.gold < def.dotCost || c.mp < def.dotMen) return false;
  if (ci < 0 || CITYCTRL[ci] != k) {
    auto own = citiesOf(k, true); if (own.empty()) return false;
    int capCity = -1; for (int i = 0; i < (int)cities.size(); i++) if (cities[i].p == c.capital) { capCity = i; break; }
    ci = has(own, capCity) ? capCity : own[0];
  }
  c.gold -= def.dotCost; useMen(k, def.dotMen);
  c.queue.push_back(QueueItem{ci, def.dotDays, def.dotDays});
  return true;
}
void cancelRecruit(int k, int idx) {
  CState& c = G->c[k]; if (idx < 0 || idx >= (int)c.queue.size()) return;
  c.gold += def.dotCost * 0.75; useMen(k, -def.dotMen); c.queue.erase(c.queue.begin() + idx);
}

// ======================= REBELS =======================
void spawnRebels(const std::vector<double>& occ) {
  std::map<int, std::pair<std::vector<int>, int>> by;
  for (int p = 0; p < NP; p++) {
    if (occ[p] > 0.5) continue;
    double mil = 0, tot = 0; for (auto& x : G->pops[p]) { tot += x.n; if (x.mil > 6) mil += x.n; }
    if (mil < 20000 || mil / std::max(1.0, tot) < 0.25 || hashP(p, G->hour) > 0.25) continue;
    int k = G->owner[p], n = std::min(4, std::max(1, jsRound(mil / 20000)));
    double left = n * 1000.0;
    for (auto& x : G->pops[p]) if (x.mil > 6) { double t = std::min(x.n, left); x.n -= t; left -= t; x.mil = 4; }
    if (!G->rebActive) { G->rebActive = true; rebuildDiplo(); }
    for (int i = 0; i < n; i++) { Dot* d = spawnDot(RI, provs[p].cx, provs[p].cy, 100); d->vs = k; }
    logMsg("Revolt in " + provs[p].name + "! " + std::to_string(n) + " rebel arm" + (n > 1 ? "ies rise" : "y rises") + " against " + cname(k) + ".", "war", {k});
    by[k].first.push_back(p); by[k].second += n;
  }
  for (auto& [k, v] : by) if (v.second >= 3 || k == G->player) {
    News n; n.kind = NEWS_REVOLT; n.p = v.first[0]; n.ps = v.first; n.k = k; n.n = v.second; news(n);
  }
}
void revertRebelLand() {
  ctrlBulkChanged();
  std::vector<uint8_t> hasR(NP, 0);
  for (auto& d : G->dots) if (d->oi == RI) { int p = cellProv[cellOf(d->x, d->y)]; if (p >= 0) { hasR[p] = 1; for (auto& e : NEI[p]) hasR[e.to] = 1; } }
  for (int c = 0; c < NC; c++) { if (CTRL[c] - 1 != RI) continue; int p = cellProv[c]; if (p >= 0 && !hasR[p]) { CTRL[c] = OWNI[p] + 1; ctrlDirty.push_back(c); } }
  refreshCities();
}
void rebelsDaily() {
  int day = (int)(G->hour / 24);
  if (day % 2) return;
  for (auto& dp : G->dots) {
    Dot* d = dp.get();
    if (d->oi != RI || !d->path.empty()) continue;
    // march on the nearest city of the nation they rose against
    int best = -1; double bd = 1e9;
    for (int i = 0; i < (int)cities.size(); i++) {
      if (CITYCTRL[i] == RI) continue; if (d->vs >= 0 && G->owner[cities[i].p] != d->vs) continue;
      double q = hypot2(cities[i].x - d->x, cities[i].y - d->y); if (q < bd) { bd = q; best = i; }
    }
    if (best >= 0) { double ox = (rnd() - 0.5) * 6, oy = (rnd() - 0.5) * 6; orderDot(d, cities[best].x + ox, cities[best].y + oy, 30000); }
  }
}
// rebels holding a capital force the government to give in
void rebelConcessions() {
  if (!G->rebActive) return;
  for (int k = 0; k < NCT; k++) {
    CState& c = G->c[k]; if (!c.alive) continue;
    int ci = -1; for (int i = 0; i < (int)cities.size(); i++) if (cities[i].p == c.capital) { ci = i; break; }
    if (ci < 0 || CITYCTRL[ci] != RI) continue;
    for (int p = 0; p < NP; p++) if (G->owner[p] == k) for (auto& x : G->pops[p]) x.mil = std::max(0.0, x.mil - 4);
    c.tax.poor = std::min(c.tax.poor, 0.15); c.tax.middle = std::min(c.tax.middle, 0.15); c.tax.tariff = std::min(c.tax.tariff, 0.05);
    c.gold = std::max(0.0, c.gold * 0.5);
    std::vector<Dot*> reb; for (auto& d : G->dots) if (d->oi == RI && d->vs == k) reb.push_back(d.get());
    for (Dot* d : reb) { addPopTo(*G, c.capital, T_SOLDIER, k, d->hp * 10); removeDot(d); }
    revertRebelLand(); recountOcc();
    logMsg(cname(k) + " has given in to the rebels: taxes are cut and the treasury is emptied to buy peace.", "war", {k});
    News n; n.kind = NEWS_CONCEDE; n.k = k; news(n);
  }
}
static double provHeldFrac(int p, int a) { return provHeldBy(p, a); }
