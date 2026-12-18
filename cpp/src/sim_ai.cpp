// The computer players: army movement, recruiting, diplomacy, war and peace.
#include "game.h"
#include <algorithm>

using namespace D;

static bool has(const std::vector<int>& v, int x) { return std::find(v.begin(), v.end(), x) != v.end(); }
static std::vector<int> aiCountries() { std::vector<int> r; for (int k = 0; k < NCT; k++) if (G->c[k].alive && k != G->player) r.push_back(k); return r; }

static std::vector<int> BPAIRS;
static uint32_t bpVer = 0xffffffff;
static void scanBorders() {
  if (bpVer == ctrlVer) return;
  bpVer = ctrlVer;
  BPAIRS.clear();
  for (int y = 0; y < GH; y++) for (int x = 0; x < GW; x++) {
    int c = y * GW + x; if (cellMove[c] <= 0) continue;
    int a = CTRL[c];
    if (x + 1 < GW) { int n = c + 1; if (cellMove[n] > 0 && CTRL[n] != a) { BPAIRS.push_back(c); BPAIRS.push_back(n); } }
    if (y + 1 < GH) { int n = c + GW; if (cellMove[n] > 0 && CTRL[n] != a) { BPAIRS.push_back(c); BPAIRS.push_back(n); } }
  }
}
static void aiArmy(int k);
void aiDaily() {
  scanBorders();
  int day = (int)(G->hour / 24);
  for (int k : aiCountries()) {
    int oi = k;
    // weekly offensive decision
    if (day % 7 == oi % 7) {
      const PersDef& P = pers[G->c[k].pers];
      auto en = enemiesOf(k);
      if (en.empty()) G->c[k].off = false;
      else {
        double our = dotStrength(k), their = 0;
        for (int e : en) their += dotStrength(e);
        for (int a = 0; a < NCT; a++) if (a != k && G->c[a].alive && sameSide(a, k)) {
          bool shared = false; for (int x : enemiesOf(a)) if (has(en, x)) { shared = true; break; }
          if (shared) our += dotStrength(a) * 0.6;
        }
        double ratio = our / std::max(0.5, their);
        G->c[k].off = ratio >= P.off * (G->c[k].off ? 0.85 : 1);
      }
    }
    if (day % 3 == oi % 3) aiArmy(k);
  }
}
static void aiArmy(int k) {
  int oi = k;
  std::vector<Dot*> mine; for (auto& d : G->dots) if (d->oi == oi) mine.push_back(d.get());
  if (mine.empty()) return;
  bool atw = !enemiesOf(k).empty() || rebelsAgainst(k) > 0;
  auto own = citiesOf(k, true);
  auto nearestCity = [&](Dot* d) { int b = -1; double bd = 1e9; for (int ci : own) { double q = hypot2(cities[ci].x - d->x, cities[ci].y - d->y); if (q < bd) { bd = q; b = ci; } } return b; };
  // cycling: badly hurt armies go home to heal
  for (Dot* d : mine) {
    if (!d->heal && d->hp < 30 && !own.empty()) {
      d->heal = true; int ci = nearestCity(d);
      if (ci >= 0) { double ox = rnd() * 8 - 4, oy = rnd() * 8 - 4; orderDot(d, cities[ci].x + ox, cities[ci].y + oy, 40000); }
    } else if (d->heal && d->hp > 85) d->heal = false;
  }
  std::vector<Dot*> active; for (Dot* d : mine) if (!d->heal) active.push_back(d);
  if (active.empty()) return;
  // frontier points
  std::vector<int> pm, po;
  auto hostile = [&](int x) { return atw ? WARM[oi * NA + x] == 1 : (x != oi && !FRM[oi * NA + x]); };
  for (size_t i = 0; i + 1 < BPAIRS.size(); i += 2) {
    int a = BPAIRS[i], b = BPAIRS[i + 1], ca = CTRL[a] - 1, cb = CTRL[b] - 1;
    if (ca < 0 || cb < 0) continue;
    int m = -1, o = -1;
    if (FRM[oi * NA + ca] && hostile(cb)) { m = a; o = b; } else if (FRM[oi * NA + cb] && hostile(ca)) { m = b; o = a; }
    if (m < 0) continue;
    if (!atw && CTRL[m] - 1 != oi) continue;
    pm.push_back(m); po.push_back(o);
  }
  auto cxy = [](int c) { return Pt{(c % GW) * CELL + CELL / 2.0, (c / GW) * CELL + CELL / 2.0}; };
  if (pm.empty()) {
    // nothing to guard: spread over own cities
    if (own.empty()) return;
    for (size_t i = 0; i < active.size(); i++) {
      Dot* d = active[i]; const CityDef& ct = cities[own[i % own.size()]];
      double tx = ct.x + (rnd() - 0.5) * 10, ty = ct.y + (rnd() - 0.5) * 10;
      if (d->path.empty() && hypot2(d->x - tx, d->y - ty) > 12) orderDot(d, tx, ty, 25000);
    }
    return;
  }
  // fall back from losing fights
  for (Dot* d : active) {
    if (!d->eng || d->hp > 60 || !d->nearD) continue;
    double us = 0, them = 0;
    nearDots(d->x, d->y, 18, [&](Dot* e) { if (e->oi == oi) us += e->hp / 100; else if (WARM[oi * NA + e->oi]) them += e->hp / 100; });
    if (them > us * 1.4) {
      Dot* e = d->nearD; double L = hypot2(d->x - e->x, d->y - e->y); if (!L) L = 1;
      orderDot(d, d->x + (d->x - e->x) / L * 12, d->y + (d->y - e->y) / L * 12, 8000); d->hold = G->hour;
    }
  }
  // farthest point sampling (part of the army spreads out, the rest reinforces threatened spots)
  int M = (int)pm.size();
  int N = std::min(std::max(1, (int)std::ceil(active.size() * 0.6)), M);
  std::vector<double> dmin(M, 1e18), px(M), py(M);
  for (int i = 0; i < M; i++) { Pt q = cxy(pm[i]); px[i] = q.x; py[i] = q.y; }
  int cap = G->c[k].capital; int first = 0; double bd = 1e18;
  for (int i = 0; i < M; i++) { double q = (px[i] - provs[cap].cx) * (px[i] - provs[cap].cx) + (py[i] - provs[cap].cy) * (py[i] - provs[cap].cy); if (q < bd) { bd = q; first = i; } }
  std::vector<int> picks{first};
  for (int n = 1; n < N; n++) {
    int l = picks.back(), bi = -1; double bv = -1;
    for (int i = 0; i < M; i++) { double q = (px[i] - px[l]) * (px[i] - px[l]) + (py[i] - py[l]) * (py[i] - py[l]); if (q < dmin[i]) dmin[i] = q; if (dmin[i] > bv) { bv = dmin[i]; bi = i; } }
    picks.push_back(bi);
  }
  // extra dots double up on the points nearest the enemy armies / cities
  std::vector<int> slots = picks;
  std::vector<double> threat;
  for (int s : picks) {
    double t = 0.15;
    nearDots(px[s], py[s], 45, [&](Dot* e) { if (atw ? WARM[oi * NA + e->oi] : (e->oi != oi && !FRM[oi * NA + e->oi])) t += e->hp / 100; });
    threat.push_back(t);
  }
  double tsum = 0; for (double t : threat) tsum += t;
  int extra = (int)active.size() - (int)slots.size();
  if (extra > 0) {
    std::vector<double> want; std::vector<int> got; int gsum = 0;
    for (double t : threat) { want.push_back(t / tsum * extra); got.push_back((int)std::floor(want.back())); gsum += got.back(); }
    int left = extra - gsum;
    std::vector<std::pair<double, int>> fr; for (size_t i = 0; i < want.size(); i++) fr.push_back({want[i] - got[i], (int)i});
    std::stable_sort(fr.begin(), fr.end(), [](auto& a, auto& b) { return a.first > b.first; });
    for (auto& [f, i] : fr) if (left > 0) { got[i]++; left--; }
    for (size_t i = 0; i < got.size(); i++) for (int j = 0; j < got[i]; j++) slots.push_back(picks[i]);
  }
  // greedy assignment: each slot gets the nearest free dot
  std::vector<Dot*> fr = active; std::vector<std::pair<Dot*, int>> assign;
  for (int s : slots) {
    if (fr.empty()) break;
    int bi = -1; double bq = 1e18;
    for (int i = 0; i < (int)fr.size(); i++) { double q = (fr[i]->x - px[s]) * (fr[i]->x - px[s]) + (fr[i]->y - py[s]) * (fr[i]->y - py[s]); if (q < bq) { bq = q; bi = i; } }
    assign.push_back({fr[bi], s}); fr.erase(fr.begin() + bi);
  }
  bool off = atw && G->c[k].off;
  for (auto& [d, s] : assign) {
    if (G->hour - d->hold < 48) continue;
    Pt o = cxy(po[s]); double ox = o.x, oy = o.y;
    double ux = px[s] - ox, uy = py[s] - oy; double L = hypot2(ux, uy); if (!L) L = 1; ux /= L; uy /= L;
    double rx = (rnd() - 0.5) * 5, ry = (rnd() - 0.5) * 5;
    double tx = px[s] + ux * 3 + rx, ty = py[s] + uy * 3 + ry;
    if (off) {
      double us = 0, them = 0;
      nearDots(px[s], py[s], 28, [&](Dot* e) { if (e->oi == oi) us += e->hp / 100; });
      nearDots(ox, oy, 36, [&](Dot* e) { if (WARM[oi * NA + e->oi]) them += e->hp / 100; });
      if (them == 0 || us >= them * 1.25) {
        // push into enemy land, leaning toward the nearest enemy city
        double bx = -ux, by = -uy, bc = 1e9;
        for (int i = 0; i < (int)cities.size(); i++) {
          int x = CITYCTRL[i]; if (x < 0 || !WARM[oi * NA + x]) continue;
          double q = hypot2(cities[i].x - ox, cities[i].y - oy);
          if (q < bc && q < 110) { bc = q; bx = (cities[i].x - ox) / q; by = (cities[i].y - oy) / q; }
        }
        double step = std::min(22.0, bc < 1e9 ? bc : 22.0);
        tx = ox + bx * step; ty = oy + by * step;
      }
    }
    if (!d->path.empty() && hypot2(d->tx - tx, d->ty - ty) < 12) continue;
    if (d->path.empty() && hypot2(d->x - tx, d->y - ty) < 7) continue;
    if (G->hour - d->fail < 24 * 6 && hypot2(d->ftx - tx, d->fty - ty) < 16) continue;
    if (!orderDot(d, tx, ty, 25000)) { d->fail = G->hour; d->ftx = tx; d->fty = ty; }
  }
}

static void aiRecruit(int k) {
  CState& c = G->c[k]; const PersDef& P = pers[c.pers];
  bool atwar = !enemiesOf(k).empty() || rebelsAgainst(k) > 0; double UC = armyCost(k);
  double share = std::min(0.95, P.army + (atwar ? 0.15 : 0));
  double reserve = atwar ? 5 : 25;
  double income = std::max(c.inc, 3.0);
  double up = 0; for (auto& d : G->dots) if (d->oi == k) up += UC;
  if (c.gold < 0) {
    std::vector<Dot*> mine; for (auto& d : G->dots) if (d->oi == k && !d->eng) mine.push_back(d.get());
    std::stable_sort(mine.begin(), mine.end(), [](Dot* a, Dot* b) { return a->hp < b->hp; });
    c.queue.clear();
    size_t i = 0;
    while (i < mine.size() && up > income * 0.85) { Dot* d = mine[i++]; up -= UC; useMen(k, -jsRoundD(d->hp * 10)); removeDot(d); if (onChange) onChange("dot", d); }
    return;
  }
  up += c.queue.size() * UC;
  auto own = citiesOf(k, true); if (own.empty()) return;
  for (int guard = 0; guard < 8; guard++) {
    if ((double)c.queue.size() >= (atwar ? 6 : 3) + std::floor(std::max(0.0, c.gold) / 200)) break;
    if (up + UC > income * share + std::max(0.0, c.gold - 120) / 60) break;
    if (c.gold < def.dotCost + reserve || c.mp < def.dotMen * (atwar ? 1 : 1.5)) break;
    recruit(k, own[(int)std::floor(rnd() * own.size())]); up += UC;
  }
}

static bool sameSideWar(int a, int b) {
  for (auto& w : G->wars) if ((has(w->att, a) && has(w->att, b)) || (has(w->def, a) && has(w->def, b))) return true;
  return false;
}
static void aiDiplomacy(int k, const std::vector<std::set<int>>& nb) {
  CState& c = G->c[k]; const PersDef& P = pers[c.pers];
  double myStr = dotStrength(k);
  // pick relationship targets: neighbours of our strongest threat, or strong neighbours we fear
  std::vector<int> threats; for (int x : nb[k]) if (G->c[x].alive && !isAlly(k, x)) threats.push_back(x);
  std::stable_sort(threats.begin(), threats.end(), [](int a, int b) { return dotStrength(b) < dotStrength(a); });
  std::vector<std::pair<double, int>> scores;
  for (int x = 0; x < NCT; x++) {
    if (x == k || !G->c[x].alive || atWar(k, x)) continue;
    double s = rel(k, x) * 0.5 + rel(x, k) * 0.3;
    if (!threats.empty() && threats[0] != x && nb[x].count(threats[0])) s += 25;  // common threat
    if (nb[k].count(x) && P.aggr > 0.5) s -= 15;
    if (isAlly(k, x)) s += 30;
    scores.push_back({s, x});
  }
  std::stable_sort(scores.begin(), scores.end(), [](auto& a, auto& b) { return a.first > b.first; });
  c.improve.clear();
  for (size_t i = 0; i < scores.size() && i < (P.ally > 0.4 ? 2u : 1u); i++) if (rel(scores[i].second, k) < 100 && scores[i].first > -40) c.improve.push_back(scores[i].second);
  // alliances
  if (alliesOf(k).size() < 2 && rnd() < P.ally * 0.35) {
    for (auto& [s, x] : scores) {
      if (isAlly(k, x) || s < 20 || rel(x, k) < 25) continue;
      if (x == G->player) { if (G->hour - c.lastAsk > H_YEAR) { c.lastAsk = G->hour; Popup p; p.type = "alliance"; p.from = k; popup(p); } break; }
      if (G->c[x].alive && aiAcceptAlliance(x, k)) { makeAlliance(k, x); break; }
    }
  }
  // break alliances with disliked countries
  for (int a : alliesOf(k)) if (rel(k, a) < -20 && !sameSideWar(k, a)) breakAlliance(k, a);
  // NAPs with feared neighbours
  if (P.aggr < 0.6 && rnd() < 0.3) {
    for (int x : threats) {
      if (hasNap(k, x) || atWar(k, x) || dotStrength(x) < myStr * 1.3) continue;
      if (x == G->player) { if (G->hour - c.lastNap > H_YEAR) { c.lastNap = G->hour; Popup p; p.type = "nap"; p.from = k; popup(p); } break; }
      if (aiAcceptNap(x, k)) { makeNap(k, x); break; }
    }
  }
}
static void aiWar(int k, const std::vector<std::set<int>>& nb) {
  CState& c = G->c[k]; const PersDef& P = pers[c.pers];
  if (G->hour < H_YEAR) return;  // grace period
  int wars = (int)warsOf(k).size();
  if (wars > (P.aggr > 0.8 ? 1 : 0)) return;
  if (c.lastPeace > 0 && G->hour - c.lastPeace < H_YEAR * 1.5) return;
  if (rnd() > P.aggr * 0.18) return;
  double calm = std::max(0.7, 1 - (G->hour - c.lastPeace) / H_YEAR * 0.04);
  double my = dotStrength(k);
  int best = -1; double bestR = 0;
  for (int x : nb[k]) {
    if (!G->c[x].alive || !canDeclareWar(k, x).empty()) continue;
    if (rel(k, x) > 40) continue;
    double mineS = my, theirs = dotStrength(x);
    for (int a : alliesOf(x)) if (a != k && !isAlly(a, k)) theirs += dotStrength(a) * 0.8;
    for (int a : alliesOf(k)) if (a != x && !isAlly(a, x)) mineS += dotStrength(a) * 0.4;
    theirs += !enemiesOf(x).empty() ? -theirs * 0.3 : 0;  // they're busy elsewhere
    double r = mineS / std::max(1.0, theirs) - rel(k, x) / 200;
    if (r > bestR) { bestR = r; best = x; }
  }
  if (best >= 0 && bestR >= P.ratio * calm) declareWar(k, best);
}
static void aiPeace(int k) {
  for (War* w : warsOf(k)) {
    int my = sideOf(*w, k); std::vector<int> other = my == SIDE_ATT ? w->def : w->att;
    double months = (G->hour - w->start) / 720;
    if (months < 3) continue;
    std::stable_sort(other.begin(), other.end(), [&](int a, int b) { int la = a == w->la || a == w->ld, lb = b == w->la || b == w->ld; return lb < la; });
    for (int o : other) {
      auto key = std::make_tuple(k, o, w->id);
      auto it = G->peaceCD.find(key);
      if (it != G->peaceCD.end() && G->hour - it->second < 720 * 3) continue;
      int ws = warScore(k, o);
      std::vector<int> xGets, rGets; std::string kind;
      if (ws >= 20 || (ws >= 8 && months > 18)) {
        std::vector<std::pair<int, double>> cand;
        for (int p : provsOf(o)) { double h = provHeldBy(p, k); if (h > 0.3) cand.push_back({p, h}); }
        std::stable_sort(cand.begin(), cand.end(), [](auto& a, auto& b) { if (a.second != b.second) return a.second > b.second; return provPop(a.first) > provPop(b.first); });
        size_t all = provsOf(o).size();
        double capV = dotCount(o) == 0 && cand.size() == all ? 102 : std::min(ws + 2.0, 60.0);
        double cost = 0; std::set<int> taken; bool ch = true;
        while (ch) { ch = false; for (auto& [p, h] : cand) { if (taken.count(p) || !reachableBy(k, p, &taken)) continue; double pc = provCost(o, p, k); if (cost + pc <= capV) { taken.insert(p); xGets.push_back(p); cost += pc; ch = true; } } }
        kind = !xGets.empty() ? "demand" : (months > 24 ? "white" : "");
      } else if (ws <= -30 || (ws < -10 && months > 24)) {
        std::vector<std::pair<int, double>> lost;
        for (int p : provsOf(k)) { double h = provHeldBy(p, o); if (h > 0.3) lost.push_back({p, h}); }
        std::stable_sort(lost.begin(), lost.end(), [](auto& a, auto& b) { return a.second > b.second; });
        double cost = 0; std::set<int> taken; bool ch = true;
        while (ch) { ch = false; for (auto& [p, h] : lost) { if (taken.count(p) || !reachableBy(o, p, &taken)) continue; double pc = provCost(k, p, o); if (cost + pc <= -ws) { taken.insert(p); rGets.push_back(p); cost += pc; ch = true; } } }
        if (provsOf(k).size() == rGets.size() && !rGets.empty()) rGets.pop_back();
        kind = !rGets.empty() ? "cede" : (months > 30 ? "white" : "");
      } else if (months > 30 && std::abs(ws) < 12) kind = "white";
      if (kind.empty()) continue;
      G->peaceCD[key] = G->hour;
      if (o == G->player) { Popup p; p.type = "peace"; p.from = k; p.war = w->id; p.xGets = xGets; p.rGets = rGets; popup(p); return; }
      PeaceAcc acc = peaceAcceptance(o, k, xGets, rGets);
      if (acc.ok) { concludePeace(k, o, xGets, rGets); return; }
    }
  }
}
void aiMonthly() {
  auto nb = countryNeighbours();
  for (int k : aiCountries()) {
    if (!G->c[k].alive) continue;
    aiEconomy(k);
    aiRecruit(k);
    aiDiplomacy(k, nb);
    aiWar(k, nb);
    aiPeace(k);
  }
}
