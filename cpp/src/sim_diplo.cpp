// Diplomacy: war and peace, alliances and pacts, war score, eliminations.
#include "game.h"
#include <algorithm>

using namespace D;

static bool has(const std::vector<int>& v, int x) { return std::find(v.begin(), v.end(), x) != v.end(); }
static inline int pk(int a, int b) { return a * NCT + b; }
void popup(const Popup& p) { if (onPopup) onPopup(p); }

std::string canDeclareWar(int a, int b) {
  if (a == b || !G->c[a].alive || !G->c[b].alive) return "Invalid target";
  if (atWar(a, b)) return "Already at war";
  if (isAlly(a, b)) return "You are allied (break the alliance first)";
  if (hasNap(a, b)) return "Non-aggression pact in force (cancel it first)";
  if (truceUntil(a, b)) return "Truce until " + dateStr(truceUntil(a, b), true);
  if (sameSide(a, b)) return "Fighting on the same side in a war";
  return "";
}
bool declareWar(int a, int b) {
  if (!canDeclareWar(a, b).empty()) return false;
  auto w = std::make_shared<War>();
  w->id = G->nextId++; w->la = a; w->ld = b; w->att = {a}; w->def = {b}; w->start = G->hour;
  w->name = cname(a) + "\xE2\x80\x93" + cname(b) + " War";
  w->cas.assign(NCT, 0); w->killed.assign(NCT, 0);
  G->wars.push_back(w);
  addRel(b, a, -80);
  for (int k = 0; k < NCT; k++) if (k != a && k != b) addRel(k, a, -8);
  rebuildDiplo();
  logMsg(cname(a) + " has declared war on " + cname(b) + "!", "war", {a, b});
  News n; n.kind = NEWS_WAR; n.war = w->id; n.a = a; n.b = b; news(n);
  for (int x : alliesOf(b)) {
    if (x == a || has(w->att, x) || has(w->def, x)) continue;
    if (isAlly(x, a)) { logMsg(cname(x) + " is allied to both sides and stays neutral.", "info", {x}); continue; }
    if (x == G->player) { Popup p; p.type = "cta"; p.from = b; p.war = w->id; p.side = SIDE_DEF; popup(p); continue; }
    if (rel(x, b) > -30 && !hasNap(x, a)) joinWar(w.get(), x, SIDE_DEF);
    else { breakAlliance(x, b, true); logMsg(cname(x) + " refused to honour its alliance with " + cname(b) + ".", "info", {x, b}); }
  }
  for (int y : alliesOf(a)) {
    if (y == b || has(w->att, y) || has(w->def, y) || isAlly(y, b) || hasNap(y, b) || truceUntil(y, b)) continue;
    if (y == G->player) { Popup p; p.type = "cta"; p.from = a; p.war = w->id; p.side = SIDE_ATT; popup(p); continue; }
    if (pers[G->c[y].pers].aggr > 0.4 || rel(y, b) < 0) joinWar(w.get(), y, SIDE_ATT);
  }
  if (b == G->player) { Popup p; p.type = "info"; p.title = "War!"; p.text = cname(a) + " has declared war on us!"; popup(p); }
  computeSupply();
  if (onChange) onChange("diplo", nullptr);
  return true;
}
void joinWar(War* w, int x, int side) {
  if (!warById(w->id) || has(w->att, x) || has(w->def, x)) return;
  (side == SIDE_ATT ? w->att : w->def).push_back(x); rebuildDiplo(); computeSupply();
  logMsg(cname(x) + " joins the " + w->name + " on the side of " + cname(side == SIDE_ATT ? w->la : w->ld) + ".", "war", {x});
  if (onChange) onChange("diplo", nullptr);
}
void breakAlliance(int a, int b, bool silent) {
  G->ally[pk(a, b)] = G->ally[pk(b, a)] = 0; addRel(b, a, -30);
  if (!silent) logMsg(cname(a) + " broke its alliance with " + cname(b) + ".", "info", {a, b});
  rebuildDiplo(); if (onChange) onChange("diplo", nullptr);
}
void makeAlliance(int a, int b) {
  G->ally[pk(a, b)] = G->ally[pk(b, a)] = 1; addRel(a, b, 10); addRel(b, a, 10);
  logMsg(cname(a) + " and " + cname(b) + " have formed an alliance.", "good", {a, b});
  rebuildDiplo(); if (onChange) onChange("diplo", nullptr);
}
void makeNap(int a, int b) {
  G->nap[pk(a, b)] = G->nap[pk(b, a)] = 1; addRel(a, b, 5); addRel(b, a, 5);
  logMsg(cname(a) + " and " + cname(b) + " signed a non-aggression pact.", "info", {a, b});
  if (onChange) onChange("diplo", nullptr);
}
void cancelNap(int a, int b) {
  G->nap[pk(a, b)] = G->nap[pk(b, a)] = 0; addRel(b, a, -25);
  logMsg(cname(a) + " cancelled its non-aggression pact with " + cname(b) + ".", "info", {a, b});
  if (onChange) onChange("diplo", nullptr);
}
bool aiAcceptAlliance(int x, int from) {
  if (atWar(x, from) || alliesOf(x).size() >= 3) return false;
  for (int a : alliesOf(x)) if (atWar(a, from)) return false;
  return rel(x, from) >= 40 - pers[G->c[x].pers].ally * 20;
}
bool aiAcceptNap(int x, int from) {
  if (atWar(x, from)) return false;
  return rel(x, from) >= -10 && (pers[G->c[x].pers].aggr < 0.8 || dotStrength(from) > dotStrength(x) * 1.3);
}

// ---- war score: what you hold right now, worked out once a day ----
// occupation: each enemy province counts by its share of the enemy's people (holding all of it = 100);
// cities held add a bonus on top; won battles and destroyed armies add a little more.
static bool heldBy(int x, int a, int b) { if (x < 0) return false; return (x == a || sameSide(x, a)) && atWar(x, b); }
static WSParts calcParts(int a, int b, const std::vector<std::vector<int>>& held) {
  WSParts r; r.valid = true;
  double tot = std::max(1.0, nationPop(b));
  for (int p = 0; p < NP; p++) {
    if (G->owner[p] != b) continue;
    const auto& H = held[p]; if (H.empty()) continue;
    int n = 0, all = provCells[p].empty() ? 1 : (int)provCells[p].size();
    for (int x = 0; x < NA; x++) if (H[x] && heldBy(x, a, b)) n += H[x];
    r.occ += provPop(p) / tot * ((double)n / all) * 100;
  }
  for (int i = 0; i < (int)cities.size(); i++) {
    const CityDef& ct = cities[i]; if (G->owner[ct.p] != b || !heldBy(CITYCTRL[i], a, b)) continue;
    bool isCap = ct.p == G->c[b].capital; r.cities += isCap ? def.wsCapital : def.wsCity; r.nc++; if (isCap) r.cap++;
  }
  for (auto& w : G->wars) {
    int sa = sideOf(*w, a), sb = sideOf(*w, b); if (!sa || !sb || sa == sb) continue;
    for (auto& bt : w->battles) if (bt.end >= 0 && bt.win == sa) r.won++;
    for (int k : sa == SIDE_ATT ? w->def : w->att) r.kills += (int)w->killed[k];
  }
  r.battles = std::min(def.wsBattleCap, r.won * def.wsBattle + r.kills * def.wsKill);
  r.total = r.occ + r.cities + r.battles;
  return r;
}
void computeWarScores() {
  std::vector<std::pair<int, int>> pairs;
  for (auto& w : G->wars) for (int a : w->att) for (int b : w->def) { pairs.push_back({a, b}); pairs.push_back({b, a}); }
  G->wsc.assign(NA * NA, WSParts{});
  if (pairs.empty()) return;
  std::vector<std::vector<int>> held(NP);
  for (int c = 0; c < NC; c++) {
    int p = cellProv[c]; if (p < 0) continue; int x = CTRL[c] - 1; if (x < 0 || x == OWNI[p]) continue;
    if (held[p].empty()) held[p].assign(NA, 0);
    held[p][x]++;
  }
  for (auto [a, b] : pairs) if (G->c[a].alive && G->c[b].alive) G->wsc[a * NA + b] = calcParts(a, b, held);
}
const WSParts& wsParts(int a, int b) { static WSParts none; if (a < 0 || b < 0 || G->wsc.empty()) return none; return G->wsc[a * NA + b]; }
int warScore(int a, int b) {
  const WSParts& x = wsParts(a, b); const WSParts& y = wsParts(b, a);
  return jsRound(clampv((x.valid ? x.total : 0) - (y.valid ? y.total : 0), -100.0, 100.0));
}
double provHeldBy(int p, int a) {  // fraction of province p held by a's side
  const auto& cells = provCells[p]; if (cells.empty()) return 0; int n = 0;
  for (int c : cells) { int x = CTRL[c] - 1; if (x >= 0 && x != OWNI[p]) { if (x == a || sameSide(x, a)) n++; } }
  return (double)n / cells.size();
}
// A province can only change hands if the gaining nation borders it (or borders another province
// it gains in the same treaty), or if both have a coastline so it can be reached by sea.
static bool hasCoast(int k, const std::set<int>* extra) {
  for (int p = 0; p < NP; p++) if (provs[p].coastal && (G->owner[p] == k || (extra && extra->count(p)))) return true;
  return false;
}
bool reachableBy(int k, int p, const std::set<int>* extra) {
  if (provs[p].coastal && hasCoast(k, extra)) return true;
  for (const Edge& e : NEI[p]) if (G->owner[e.to] == k || (extra && extra->count(e.to))) return true;
  return false;
}
std::vector<int> validTransfers(int k, const std::vector<int>& list) {
  std::set<int> ok; bool changed = true;
  while (changed) { changed = false; for (int p : list) if (!ok.count(p) && reachableBy(k, p, &ok)) { ok.insert(p); changed = true; } }
  std::vector<int> r; for (int p : list) if (ok.count(p)) r.push_back(p);
  return r;
}
double provCost(int loser, int p, int gainer) {
  double c = std::max(1.0, provPop(p) / std::max(1.0, nationPop(loser)) * 100);
  if (gainer >= 0 && provHeldBy(p, gainer) >= 0.5) c *= 0.6;
  return c;
}
PeaceAcc peaceAcceptance(int r, int x, const std::vector<int>& xGets, const std::vector<int>& rGets) {
  double loss = 0, gain = 0;
  for (int p : xGets) loss += provCost(r, p, x);
  for (int p : rGets) gain += provCost(x, p, r);
  gain *= 0.8;
  War* w = warBetween(r, x);
  double months = w ? (G->hour - w->start) / 720 : 0;
  double bonus = pers[G->c[r].pers].peace + (months > 24 ? 10 : 0) + (dotCount(r) == 0 ? 30 : 0);
  int sr = warScore(r, x);
  double need = sr > 0 ? sr * 0.5 : sr;
  double net = gain - loss;
  return PeaceAcc{net >= need - bonus / 2, jsRound(net), jsRound(need - bonus / 2), sr};
}
static void endWar(War* w) {
  auto& v = G->wars;
  v.erase(std::remove_if(v.begin(), v.end(), [&](const std::shared_ptr<War>& x) { return x.get() == w; }), v.end());
  rebuildDiplo();
}
static void removeFromWar(War* w, int k) {
  w->att.erase(std::remove(w->att.begin(), w->att.end(), k), w->att.end());
  w->def.erase(std::remove(w->def.begin(), w->def.end(), k), w->def.end());
  if (w->att.empty() || w->def.empty()) { endWar(w); return; }
  if (w->la == k) w->la = w->att[0];
  if (w->ld == k) w->ld = w->def[0];
  rebuildDiplo();
}
static void transferProv(int p, int to) { G->owner[p] = to; OWNI[p] = (int8_t)to; ctrlBulkChanged(); markDirty(p); for (const Edge& e : NEI[p]) markDirty(e.to); }
static std::string provList(const std::vector<int>& ps) {
  if (ps.size() > 6) return std::to_string(ps.size()) + " provinces";
  std::string s; for (size_t i = 0; i < ps.size(); i++) { if (i) s += ", "; s += provs[ps[i]].name; } return s;
}
void concludePeace(int a, int b, std::vector<int> xGets, std::vector<int> rGets) {
  War* w = warBetween(a, b); if (!w) return;
  std::shared_ptr<War> keep; for (auto& x : G->wars) if (x.get() == w) keep = x;  // keep it alive while we read it
  xGets = validTransfers(a, xGets); rGets = validTransfers(b, rGets);
  for (int p : xGets) if (G->owner[p] == b) transferProv(p, a);
  for (int p : rGets) if (G->owner[p] == a) transferProv(p, b);
  bool la = w->la == a || w->ld == a, lb = w->la == b || w->ld == b;
  if (la && lb) endWar(w); else removeFromWar(w, lb ? a : b);
  G->truce[pk(a, b)] = G->truce[pk(b, a)] = G->hour + H_YEAR * 5; G->c[a].lastPeace = G->hour; G->c[b].lastPeace = G->hour;
  std::vector<std::string> what;
  if (!xGets.empty()) what.push_back(cname(a) + " gains " + provList(xGets));
  if (!rGets.empty()) what.push_back(cname(b) + " gains " + provList(rGets));
  std::string joined; for (size_t i = 0; i < what.size(); i++) { if (i) joined += "; "; joined += what[i]; }
  logMsg("Peace between " + cname(a) + " and " + cname(b) + (what.empty() ? " (white peace)" : ": " + joined) + ".", "peace", {a, b});
  News n; n.kind = NEWS_PEACE; n.a = a; n.b = b; n.xGets = xGets; n.rGets = rGets; n.months = jsRound((G->hour - w->start) / 720); n.warName = w->name; news(n);
  G->c[a].lastPeaceWith = b; G->c[b].lastPeaceWith = a;
  afterPeace();
}
// armies left standing in land they may no longer enter (after a peace, or when a war partner
// leaves the war) go back to their nearest own city; routes that end in such land are dropped
void sendHomeStranded() {
  std::vector<Dot*> all; for (auto& d : G->dots) all.push_back(d.get());
  for (Dot* d : all) {
    if (canEnterCell(d->oi, cellOf(d->x, d->y))) {
      if (!d->path.empty()) { Pt e = d->path.back(); if (!canEnterCell(d->oi, cellOf(e.x, e.y))) d->path.clear(); }
      continue;
    }
    auto own = citiesOf(d->oi, true);
    if (own.empty()) { removeDot(d); if (onChange) onChange("dot", d); continue; }
    std::sort(own.begin(), own.end(), [&](int i, int j) { return hypot2(cities[i].x - d->x, cities[i].y - d->y) < hypot2(cities[j].x - d->x, cities[j].y - d->y); });
    d->x = cities[own[0]].x + rnd() * 4 - 2; d->y = cities[own[0]].y + rnd() * 4 - 2; d->path.clear();
  }
}
void afterPeace() {
  rebuildDiplo(); ctrlBulkChanged();
  for (int c = 0; c < NC; c++) {
    int p = cellProv[c]; if (p < 0) continue;
    int o = OWNI[p], x = CTRL[c] - 1;
    if (x != o && (x < 0 || !WARM[x * NA + o])) { CTRL[c] = (uint8_t)(o + 1); ctrlDirty.push_back(c); }
  }
  refreshCities();
  sendHomeStranded();
  computeSupply(); recountOcc();
  checkEliminations();
  if (onChange) onChange("diplo", nullptr);
}
void checkEliminations() {
  for (int k = 0; k < NCT; k++) {
    CState& c = G->c[k]; if (!c.alive) continue;
    auto own = provsOf(k);
    if (own.empty()) {
      c.alive = false; c.queue.clear(); c.improve.clear();
      std::vector<Dot*> mine; for (auto& d : G->dots) if (d->oi == k) mine.push_back(d.get());
      for (Dot* d : mine) { removeDot(d); if (onChange) onChange("dot", d); }
      auto ws = G->wars;
      for (auto& w : ws) if (has(w->att, k) || has(w->def, k)) removeFromWar(w.get(), k);
      for (int o = 0; o < NCT; o++) { G->ally[pk(k, o)] = G->ally[pk(o, k)] = 0; G->nap[pk(k, o)] = G->nap[pk(o, k)] = 0; }
      for (int o = 0; o < NCT; o++) { auto& im = G->c[o].improve; im.erase(std::remove(im.begin(), im.end(), k), im.end()); }
      rebuildDiplo(); sendHomeStranded();
      logMsg(cname(k) + " has ceased to exist.", "war", {k});
      News n; n.kind = NEWS_FALL; n.k = k; n.by = c.lastPeaceWith; news(n);
      if (k == G->player) { Popup p; p.type = "gameover"; popup(p); }
      continue;
    }
    if (G->owner[c.capital] != k) {
      std::sort(own.begin(), own.end(), [](int x, int y) {
        int cx = isCityProv(x), cy = isCityProv(y);
        if (cx != cy) return cx > cy;
        return provPop(x) > provPop(y);
      });
      c.capital = own[0]; markDirty(c.capital);
    }
  }
}
