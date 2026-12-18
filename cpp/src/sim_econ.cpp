// Population and economy (Victoria-style): pops, the world market, factories, taxes, migration.
#include "game.h"
#include <algorithm>

using namespace D;

// ---------- small helpers ----------
int workerType(int p) { return farmGood[RGO[p]] ? T_FARMER : T_LABOURER; }
double provPopG(const GameState& g, int p) { double s = 0; for (auto& x : g.pops[p]) s += x.n; return s; }
double provPop(int p) { return provPopG(*G, p); }
double nationPop(int k) { double s = 0; for (int p = 0; p < NP; p++) if (G->owner[p] == k) s += provPop(p); return s; }
static double stateJobsG(const GameState& g, int s) { double n = 0; for (auto& f : g.fac[states[s].p]) n += f.lvl * def.facWorkers; return n; }
double stateJobs(int s) { return stateJobsG(*G, s); }
double statePop(int s, int k) { double n = 0; for (int p : states[s].provs) if (k < 0 || G->owner[p] == k) n += provPop(p); return n; }
static int stateOwner(int s) { return G->owner[states[s].p]; }
std::vector<int> statesOf(int k) {
  std::vector<int> r;
  for (auto& st : states) for (int p : st.provs) if (G->owner[p] == k) { r.push_back(st.id); break; }
  return r;
}
// the provinces of a state that belong to whoever holds its city (the part that works its factories)
std::vector<int> stateCore(int s) { int o = stateOwner(s); std::vector<int> r; for (int p : states[s].provs) if (G->owner[p] == o) r.push_back(p); return r; }
static double facJobs(int p) { int s = PSTATE[p]; return G->owner[p] == G->owner[states[s].p] ? stateJobs(s) : 0; }  // jobs open to this province's people
// a province's share of its state's factory jobs, in proportion to its people
double jobsIn(int p) {
  double j = facJobs(p); if (!j) return 0; double core = 0;
  for (int q : states[PSTATE[p]].provs) if (G->owner[q] == G->owner[p]) core += provPop(q);
  return j * provPop(p) / std::max(1.0, core);
}
double armySpend(int k) { if (k < 0 || k >= NCT) return 1; return G->c[k].tax.army; }
double armyCost(int k) {
  const auto& P = G->market.price; double s = 0;
  for (auto& [g, q] : armySupply) s += q * P[g];
  return (def.armyBaseUpkeep + s) * (k >= 0 ? armySpend(k) : 1);
}
// how well armies fight and recover, given what the treasury spends on them
double armyEff(int k) { return k == RI ? 0.8 : 0.55 + 0.45 * armySpend(k); }
std::vector<double> provOccupied() {
  std::vector<double> occ(NP, 0); std::vector<int> tot(NP, 0);
  for (int c = 0; c < NC; c++) { int p = cellProv[c]; if (p < 0) continue; tot[p]++; if (CTRL[c] - 1 != OWNI[p]) occ[p]++; }
  for (int p = 0; p < NP; p++) occ[p] = tot[p] ? occ[p] / tot[p] : 0;
  return occ;
}
int rebelsAgainst(int k) {
  if (!G->rebActive) return 0; int n = 0;
  for (auto& d : G->dots) if (d->oi == RI) { int p = cellProv[cellOf(d->x, d->y)]; if (d->vs == k || (p >= 0 && G->owner[p] == k)) n++; }
  return n;
}
double provMil(int p) { double s = 0, n = 0; for (auto& x : G->pops[p]) { s += x.mil * x.n; n += x.n; } return n ? s / n : 0; }
std::pair<double, double> provNeeds(int p) {
  double l = 0, e = 0, n = 0; for (auto& x : G->pops[p]) { l += x.L * x.n; e += x.E * x.n; n += x.n; }
  return n ? std::make_pair(l / n, e / n) : std::make_pair(1.0, 1.0);
}
int majorityCulture(int p) {
  std::vector<double> m(NCT, 0); for (auto& x : G->pops[p]) m[x.c] += x.n;
  int b = -1; double bv = -1;
  // keep the order pops appear in (like the JS object), so ties go to the first culture seen
  for (auto& x : G->pops[p]) if (m[x.c] > bv) { bv = m[x.c]; b = x.c; }
  return b;
}
static Pop newPop(int t, int c, double n) { Pop x; x.t = t; x.c = c; x.n = jsRoundD(n); return x; }
Pop& addPopTo(GameState& g, int p, int t, int c, double n) {
  for (auto& y : g.pops[p]) if (y.t == t && y.c == c) { y.n += n; return y; }
  g.pops[p].push_back(newPop(t, c, 0));
  g.pops[p].back().n += n;
  return g.pops[p].back();
}
static int popIdx(int p, int t, int c, bool create) {
  auto& v = G->pops[p];
  for (int i = 0; i < (int)v.size(); i++) if (v[i].t == t && v[i].c == c) return i;
  if (!create) return -1;
  v.push_back(newPop(t, c, 0)); return (int)v.size() - 1;
}

// ---- manpower: soldier pops ----
void useMen(int k, double n) { CState& c = G->c[k]; c.mp -= n; c.mpDraw += n; }
double soldierCount(int k) { double s = 0; for (int p = 0; p < NP; p++) if (G->owner[p] == k) for (auto& x : G->pops[p]) if (x.t == T_SOLDIER) s += x.n; return s; }
static void applyMenDraw(int k) {
  CState& c = G->c[k]; double draw = c.mpDraw; c.mpDraw = 0;
  if (draw < 0) { addPopTo(*G, c.capital, T_SOLDIER, k, -draw); return; }
  std::vector<Pop*> sol;
  for (int p = 0; p < NP; p++) if (G->owner[p] == k) for (auto& x : G->pops[p]) if (x.t == T_SOLDIER && x.n > 0) sol.push_back(&x);
  std::stable_sort(sol.begin(), sol.end(), [&](Pop* a, Pop* b) { int ia = a->c == k, ib = b->c == k; if (ia != ib) return ia > ib; return a->n > b->n; });
  for (Pop* x : sol) { if (draw <= 0) break; double t = std::min(x->n, draw); x->n -= t; draw -= t; }
}

// ---- initial state ----
void initEconomy(GameState& g) {
  int NG = (int)goods.size();
  g.pops.assign(NP, {}); g.fac.assign(NP, {});
  Market& M = g.market;
  M.price.resize(NG); M.prev.resize(NG); M.supply.assign(NG, 0); M.demand.assign(NG, 0); M.vol.assign(NG, 0); M.exports.assign(NG, 0); M.imports.assign(NG, 0); M.hist.assign(NG, {});
  for (int i = 0; i < NG; i++) { M.price[i] = goods[i].base; M.prev[i] = goods[i].base; }
  for (int k = 0; k < NCT; k++) { g.c[k].tax = Tax{}; g.c[k].budget = Budget{}; g.c[k].mpDraw = 0; g.c[k].builds.clear(); }
  for (int p = 0; p < NP; p++) {
    int own = g.owner[p]; double total = BASEPOP[p];
    std::vector<std::pair<int, double>> groups;
    if (!provs[p].cultures.empty()) {  // hand-drawn culture map
      double rest = 1; std::vector<std::pair<int, double>> mix;
      for (auto& cm : provs[p].cultures) if (cm.first != own) { mix.push_back(cm); rest -= cm.second; }
      if (rest > 0.01) groups.push_back({own, rest});
      for (auto& m : mix) groups.push_back(m);
    } else if (countries[own].handDrawn) groups.push_back({own, 1});
    else {  // a share of a neighbouring culture in border provinces
      int minority = -1;
      for (const Edge& e : NEI[p]) { int o = g.owner[e.to]; if (o != own && countries[own].noMinority != o) { minority = o; break; } }
      if (minority >= 0 && hashP(p, 11) < 0.6) { groups.push_back({own, 0.88}); groups.push_back({minority, 0.12}); }
      else groups.push_back({own, 1});
    }
    std::vector<Pop> list;
    for (auto& [cult, share] : groups) {
      double n = total * share; bool acc = cult == own;
      double sol = n * (acc ? def.soldierShare * 0.4 : 0.006), cle = n * 0.015, cra = n * 0.005;
      double wk = n - sol - cle - cra;
      list.push_back(newPop(workerType(p), cult, wk)); list.push_back(newPop(T_SOLDIER, cult, sol));
      list.push_back(newPop(T_CLERGY, cult, cle)); list.push_back(newPop(T_CRAFTSMAN, cult, cra));
    }
    for (auto& x : list) if (x.n > 0) g.pops[p].push_back(x);
  }
  // starting industry, placed in the cities of each nation (capital and biggest states first)
  for (int k = 0; k < NCT; k++) {
    double pop = 0; for (int p = 0; p < NP; p++) if (g.owner[p] == k) pop += provPopG(g, p);
    auto sp = [&](int s) { double a = 0; for (int p : states[s].provs) a += provPopG(g, p); return a; };
    std::vector<int> sts; for (auto& st : states) if (g.owner[st.p] == k) sts.push_back(st.id);
    int cap = g.c[k].capital;
    std::stable_sort(sts.begin(), sts.end(), [&](int a, int b) {
      int ca = states[a].p == cap, cb = states[b].p == cap; if (ca != cb) return ca > cb; return sp(a) > sp(b);
    });
    std::vector<int> pv; for (int s : sts) pv.push_back(states[s].p);
    if (pv.empty()) continue;
    int i = 0, lim = std::min((int)pv.size(), 6);
    for (int f = 0; f < (int)factories.size(); f++) {
      int want = std::max(factories[f].startMin, jsRound(pop / factories[f].startPer));
      for (int n = 0; n < want; n++) {
        int p = pv[i++ % lim];
        Factory* ex = nullptr; for (auto& x : g.fac[p]) if (x.type == f) ex = &x;
        if (ex) ex->lvl++;
        else { Factory nf; nf.type = f; nf.lvl = 1; nf.stock.assign(goods.size(), 0); nf.profit = 0; nf.staffed = 1; g.fac[p].push_back(nf); }
      }
    }
    // staff the starting factories from the whole state
    for (int cp : pv) {
      const StateDef& st = states[CITYSTATE[cp]]; double jobs = stateJobsG(g, st.id); if (!jobs) continue;
      std::vector<int> core; double tot = 0;
      for (int p : st.provs) if (g.owner[p] == k) { core.push_back(p); tot += provPopG(g, p); }
      if (!tot) tot = 1;
      for (int p : core) {
        double want = jobs * provPopG(g, p) / tot;
        Pop& cr = addPopTo(g, p, T_CRAFTSMAN, k, 0);
        Pop* wk = nullptr; for (auto& x : g.pops[p]) if (x.t == workerType(p) && x.c == k) { wk = &x; break; }
        double mv = std::min(want - cr.n, wk ? wk->n * 0.5 : 0.0);
        if (mv > 0) { cr.n += mv; wk->n -= mv; }
      }
    }
  }
  for (auto& list : g.pops) for (auto& x : list) x.cash = x.n / 10000 * 3;
  // factories open the game with a month of materials in their stores
  for (auto& fl : g.fac) for (auto& f : fl) for (auto& [gd, q] : factories[f.type].inp) f.stock[gd] = q * f.lvl;
}

static void needsSat(Pop& x) {
  if (!x.hasWant) return;
  x.L = x.want[0] > 0 ? clampv(x.got[0] / x.want[0], 0.0, 1.0) : 1;
  x.E = x.want[1] > 0 ? clampv(x.got[1] / x.want[1], 0.0, 1.0) : 1;
  x.X = x.want[2] > 0 ? clampv(x.got[2] / x.want[2], 0.0, 1.0) : 1;
}

// ======================= MONTHLY SIMULATION =======================
namespace {
struct Seller { bool rgo; int p, s; Factory* f; int g; double q; };
struct Buyer { int kind; int p; Pop* x; int tier; Factory* f; int k; int g; double q; double tariff; };  // kind 0 pop, 1 factory, 2 state
}
void econMonthly(bool dry) {
  Market& M = G->market; auto& P = M.price; int NG = (int)goods.size();
  auto occ = provOccupied();
  std::vector<double> supply(NG, 0), demand(NG, 0);
  std::vector<Seller> sellers; std::vector<Buyer> buyers;
  NATREC.assign(NCT, NatRec{std::vector<double>(NG, 0), std::vector<double>(NG, 0)});
  auto natRec = [&](int k, bool sup, int g, double q) { (sup ? NATREC[k].sup : NATREC[k].dem)[g] += q; };
  std::vector<Budget> B(NCT);
  for (int k = 0; k < NCT; k++) { B[k].crown = G->c[k].alive ? 5 : 0; B[k].diplomacy = (double)G->c[k].improve.size(); }
  // 1. production
  for (int p = 0; p < NP; p++) {
    int k = G->owner[p]; double fr = 1 - 0.6 * occ[p];
    int wt = workerType(p); double workers = 0;
    for (auto& x : G->pops[p]) if (x.t == wt) workers += x.n;
    double q = workers / def.rgoPer * fr * (provs[p].terrain == TR_FARMLAND && RGO[p] == G_GRAIN ? 1.2 : 1);
    if (q > 0) { supply[RGO[p]] += q; sellers.push_back(Seller{true, p, -1, nullptr, RGO[p], q}); natRec(k, true, RGO[p], q); }
    PRODRGO[p] = q;
  }
  for (auto& st : states) {
    int p = st.p; if (G->fac[p].empty()) continue;
    int k = G->owner[p]; double fr = 1 - 0.6 * occ[p];
    double cr = 0; for (int q : st.provs) if (G->owner[q] == k) for (auto& x : G->pops[q]) if (x.t == T_CRAFTSMAN) cr += x.n;
    double crLeft = cr;
    for (auto& f : G->fac[p]) {
      const FactoryDef& F = factories[f.type]; double need = f.lvl * def.facWorkers;
      f.staffed = std::min(1.0, crLeft / need); crLeft = std::max(0.0, crLeft - need);
      double cap = f.lvl * f.staffed * fr * f.run;
      double ratio = 1; for (auto& [g, q] : F.inp) ratio = std::min(ratio, f.stock[g] / std::max(1e-6, q * cap));
      double made = cap * std::min(1.0, ratio);
      for (auto& [g, q] : F.inp) f.stock[g] = std::max(0.0, f.stock[g] - q * made);
      f.made = made * F.outN;
      if (f.made > 0) { supply[F.out] += f.made; sellers.push_back(Seller{false, p, st.id, &f, F.out, f.made}); natRec(k, true, F.out, f.made); }
      // order inputs for next month
      for (auto& [g, q] : F.inp) {
        double want = std::max(0.0, q * f.lvl * f.staffed * f.run - f.stock[g]);
        if (want > 0) { demand[g] += want; buyers.push_back(Buyer{1, p, nullptr, 0, &f, k, g, want, 0}); natRec(k, false, g, want); }
      }
    }
  }
  // 2. state demand (army supplies)
  for (int k = 0; k < NCT; k++) {
    if (!G->c[k].alive) continue; int n = dotCount(k);
    for (auto& [g, s] : armySupply) { double q = n * s * armySpend(k); if (q > 0) { demand[g] += q; buyers.push_back(Buyer{2, -1, nullptr, 0, nullptr, k, g, q, 0}); natRec(k, false, g, q); } }
  }
  // 3. pop demand: spend savings on life, then everyday, then luxury needs
  for (int p = 0; p < NP; p++) {
    int k = G->owner[p]; double tariff = G->c[k].tax.tariff;
    for (auto& x : G->pops[p]) {
      x.hasWant = true; for (int t = 0; t < 3; t++) { x.want[t] = 0; x.got[t] = 0; }
      double cash = std::max(0.0, x.cash);
      for (int tier = 0; tier < 3; tier++) {
        double cost = 0; for (auto& [g, q] : needs[tier]) cost += q * x.n / 10000 * P[g] * (1 + tariff);
        x.want[tier] = cost;
        if (cost <= 0) continue;
        double f = std::min(1.0, cash / cost); if (f <= 0) continue;
        for (auto& [g, q0] : needs[tier]) { double q = q0 * x.n / 10000 * f; demand[g] += q; buyers.push_back(Buyer{0, p, &x, tier, nullptr, k, g, q, tariff}); natRec(k, false, g, q); }
        cash -= cost * f;
      }
    }
  }
  // 4. clear the world market: the wider world buys our surplus when it is cheap and sells to us when it is dear
  std::vector<double> fill(NG), sell(NG), extD(NG), extS(NG);
  for (int g = 0; g < NG; g++) {
    double v = std::max({supply[g], demand[g], 1.0});
    M.vol[g] = M.vol[g] ? M.vol[g] * 0.9 + v * 0.1 : v;
    double x = goods[g].base / P[g];
    extD[g] = def.extD * M.vol[g] * x * x; extS[g] = def.extS * M.vol[g] / (x * x);
    double Dm = demand[g] + extD[g], S = supply[g] + extS[g];
    fill[g] = Dm > S ? S / Dm : 1; sell[g] = S > Dm ? Dm / S : 1;
  }
  for (auto& b : buyers) {
    double q = b.q * fill[b.g], cost = q * P[b.g];
    if (b.kind == 0) { double t = cost * b.tariff; b.x->cash -= cost + t; b.x->got[b.tier] += cost * (1 + b.tariff); B[G->owner[b.p]].tariffs += t; }
    else if (b.kind == 1) { b.f->stock[b.g] += q; b.f->spent += cost; B[G->owner[b.p]].factories -= cost; }
    else B[b.k].supplies += cost;
  }
  for (auto& s : sellers) {
    double rev = s.q * sell[s.g] * P[s.g]; int k = G->owner[s.p]; const Tax& tx = G->c[k].tax;
    if (s.rgo) {
      int wt = workerType(s.p); double tot = 0;
      for (auto& x : G->pops[s.p]) if (x.t == wt) tot += x.n;
      if (!tot) tot = 1;
      for (auto& x : G->pops[s.p]) if (x.t == wt) {
        double inc = rev * x.n / tot, rate = tx.poor * def.taxEff * (x.c == k ? 1 : 0.6);
        x.cash += inc * (1 - rate); B[k].taxPoor += inc * rate;
      }
    } else {
      // state-run factory: a quarter of the takings are craftsmen's wages, the rest goes to the treasury
      s.f->revenue = rev; s.f->sellr = sell[s.g];
      double wages = rev * def.facWage, tot = 0;
      for (int q : states[s.s].provs) if (G->owner[q] == k) for (auto& x : G->pops[q]) if (x.t == T_CRAFTSMAN) tot += x.n;
      if (!tot) tot = 1;
      for (int q : states[s.s].provs) if (G->owner[q] == k) for (auto& x : G->pops[q]) if (x.t == T_CRAFTSMAN) {
        double inc = wages * x.n / tot, rate = tx.middle * def.taxEff * (x.c == k ? 1 : 0.6);
        x.cash += inc * (1 - rate); B[k].taxMiddle += inc * rate;
      }
      B[k].factories += rev - wages;
    }
  }
  for (int p = 0; p < NP; p++) for (auto& f : G->fac[p]) {
    f.profit = f.revenue * (1 - def.facWage) - f.spent; f.revenue = 0; f.spent = 0;
    // managers cut production when goods go unsold or the books are red, and expand when they sell out
    if (!dry) { if (f.profit < 0 || (f.sellr >= 0 && f.sellr < 0.85)) f.run = std::max(0.1, f.run - 0.2); else f.run = std::min(1.0, f.run + 0.15); }
    f.sellr = -1;
  }
  // 5. state pays soldiers and clergy
  for (int p = 0; p < NP; p++) {
    int k = G->owner[p]; double ch = G->c[k].tax.church;
    for (auto& x : G->pops[p]) {
      if (x.t == T_SOLDIER) { double pay = x.n / 10000 * def.soldierPay; x.cash += pay; B[k].soldiers += pay; }
      else if (x.t == T_CLERGY) { double pay = x.n / 10000 * def.clergyPay * ch; x.cash += pay; B[k].church += pay; }
    }
  }
  for (int k = 0; k < NCT; k++) B[k].army = dotCount(k) * def.armyBaseUpkeep * armySpend(k);
  for (int k = 0; k < NCT; k++) {
    CState& c = G->c[k]; c.budget = B[k]; const Budget& b = B[k];
    c.inc = b.taxPoor + b.taxMiddle + b.tariffs + std::max(0.0, b.factories) + b.crown;
    c.upk = b.army + b.supplies + b.soldiers + b.church + b.diplomacy + std::max(0.0, -b.factories);
  }
  M.supply = supply; M.demand = demand;
  for (int g = 0; g < NG; g++) {
    M.exports[g] = std::max(0.0, supply[g] * sell[g] - demand[g] * fill[g]);
    M.imports[g] = std::max(0.0, demand[g] * fill[g] - supply[g] * sell[g]);
  }
  if (dry) { for (int p = 0; p < NP; p++) for (auto& x : G->pops[p]) needsSat(x); return; }
  // 6. prices move with supply and demand
  for (int g = 0; g < NG; g++) {
    M.prev[g] = P[g];
    double s = supply[g] + extS[g], d = demand[g] + extD[g], r = (d - s) / std::max({s, d, 0.5});
    P[g] = clampv(P[g] * (1 + 0.12 * r), goods[g].base * 0.25, goods[g].base * 4);
    auto& h = M.hist[g]; h.push_back(jsRoundD(P[g] * 100) / 100); if (h.size() > 48) h.erase(h.begin());
  }
  // 7. pops: needs, growth, unrest, jobs, assimilation
  std::vector<double> natL(NCT, 0), natN(NCT, 0), solF(NCT, 0), accP(NCT, 1);
  // soldier pops plus men already under arms make up a fixed share of the accepted population
  for (int k = 0; k < NCT; k++) {
    double acc = 0; for (int p = 0; p < NP; p++) if (G->owner[p] == k) for (auto& x : G->pops[p]) if (x.c == k) acc += x.n;
    double field = 0; for (auto& d : G->dots) if (d->oi == k) field += d->hp * 10;
    field += G->c[k].queue.size() * def.dotMen;
    accP[k] = std::max(1.0, acc); solF[k] = std::max(0.0, 1 - field / std::max(1.0, acc * def.soldierShare + def.soldierBase));
  }
  for (int p = 0; p < NP; p++) {
    int k = G->owner[p]; const Tax& tx = G->c[k].tax;
    double tot = provPop(p); if (!tot) tot = 1;
    double clergyAcc = 0; for (auto& x : G->pops[p]) if (x.t == T_CLERGY) clergyAcc += x.n;
    double churchEff = tx.church * std::min(1.5, clergyAcc / tot / 0.015);
    double accN = 0; for (auto& x : G->pops[p]) if (x.c == k) accN += x.n;
    int n0 = (int)G->pops[p].size();
    for (int i = 0; i < n0; i++) {
      Pop& x = G->pops[p][i];
      needsSat(x); x.n0 = x.n;
      double g = x.L >= 0.9 ? 0.0009 + 0.0006 * x.E + 0.0003 * x.X : 0.0009 * x.L - 0.003 * (1 - x.L);
      x.n = std::max(0.0, x.n * (1 + g));
      double rate = popTypes[x.t].middle ? tx.middle : tx.poor;
      x.mil += 0.45 * (1 - x.L) + 0.12 * (1 - x.E) - 0.1 * x.E - 0.05 * x.X + std::max(0.0, rate - 0.25) * 0.8 + std::max(0.0, tx.tariff - 0.2) * 0.4
             + (x.c != k ? 0.22 : 0) + (occ[p] > 0.3 ? 0.15 : 0) - 0.18 * churchEff - 0.03;
      x.mil = clampv(x.mil, 0.0, 10.0);
      natL[k] += x.L * x.n; natN[k] += x.n;
      // assimilation of foreign pops
      if (x.c != k && x.n > 0) {
        double a = x.n * 0.002 * (1 + 2 * churchEff) * (accN / tot > 0.5 ? 1.5 : 0.7);
        x.n -= a; int t = x.t;
        addPopTo(*G, p, t, k, a);   // may move the list: x is not used after this
      }
    }
    // jobs: craftsmen follow factory jobs, soldiers and clergy toward their targets
    int wt = workerType(p); double jobs = jobsIn(p);
    std::vector<int> cults; for (auto& x : G->pops[p]) if (std::find(cults.begin(), cults.end(), x.c) == cults.end()) cults.push_back(x.c);
    for (int cult : cults) {
      if (popIdx(p, wt, cult, false) < 0) continue;
      double cn = 0; for (auto& x : G->pops[p]) if (x.c == cult) cn += x.n;
      double share = cn / tot;
      int ci = popIdx(p, T_CRAFTSMAN, cult, true);
      int wi = popIdx(p, wt, cult, false);
      auto& v = G->pops[p];
      double crTarget = jobs * share;
      if (v[ci].n < crTarget) { double m = std::min(crTarget - v[ci].n, v[wi].n * 0.03); v[ci].n += m; v[wi].n -= m; }
      else if (v[ci].n > crTarget * 1.05 + 200) { double m = (v[ci].n - crTarget) * 0.05; v[ci].n -= m; v[wi].n += m; }
      int si = popIdx(p, T_SOLDIER, cult, true); wi = popIdx(p, wt, cult, false);
      double soT = (cult == k ? cn * def.soldierShare + def.soldierBase * cn / accP[k] : cn * 0.008) * solF[k];
      { auto& w = G->pops[p]; if (w[si].n < soT) { double m = std::min(soT - w[si].n, w[wi].n * 0.005); w[si].n += m; w[wi].n -= m; } }
      int li = popIdx(p, T_CLERGY, cult, true); wi = popIdx(p, wt, cult, false);
      double clT = cn * 0.015;
      { auto& w = G->pops[p]; if (w[li].n < clT) { double m = std::min(clT - w[li].n, w[wi].n * 0.002); w[li].n += m; w[wi].n -= m; } }
    }
    auto& v = G->pops[p];
    v.erase(std::remove_if(v.begin(), v.end(), [](const Pop& x) { return x.n < 1; }), v.end());
    for (auto& x : v) { x.n = jsRoundD(x.n); x.dn = x.n0 != 0 || x.hasWant ? x.n - x.n0 : 0; x.n0 = x.n; }
  }
  // 8. migration: the hungry and the angry move, keeping their culture
  std::vector<double> natAvg(NCT, 0); for (int k = 0; k < NCT; k++) natAvg[k] = natN[k] > 0 ? natL[k] / std::max(1.0, natN[k]) : 0;
  std::vector<int> bestP(NCT, -1); std::vector<double> bestSc(NCT, -1e18);
  for (int p = 0; p < NP; p++) {
    if (occ[p] > 0.3) continue;
    int k = G->owner[p]; auto [l, e] = provNeeds(p);
    double cr = 0; for (auto& x : G->pops[p]) if (x.t == T_CRAFTSMAN) cr += x.n;
    double vac = std::max(0.0, jobsIn(p) - cr);
    double sc = l + e * 0.5 + vac / 50000;
    if (bestP[k] < 0 || sc > bestSc[k]) { bestP[k] = p; bestSc[k] = sc; }
  }
  std::map<std::pair<int, int>, double> flows;
  for (int p = 0; p < NP; p++) {
    int k = G->owner[p]; int n0 = (int)G->pops[p].size();
    for (int i = 0; i < n0; i++) {
      Pop& x = G->pops[p][i];
      if (x.n < 500 || x.t == T_SOLDIER || !(x.L < 0.9 || x.E < 0.55 || x.mil > 4)) continue;
      double mv = jsRoundD(x.n * (x.L < 0.7 || x.mil > 5 ? 0.01 : 0.003));
      if (bestP[k] >= 0 && bestP[k] != p) { auto [l0, e0] = provNeeds(p); if (bestSc[k] < l0 + e0 * 0.5 + 0.05 && x.L >= 0.7) continue; }
      int dest = bestP[k] >= 0 && bestP[k] != p ? bestP[k] : -1;
      if (hashP(p + (int)G->hour, x.n) < 0.3) {
        int bk = -1; double bv = natAvg[k];
        for (const Edge& e : NEI[p]) { int o = G->owner[e.to]; if (o != k && !atWar(o, k) && natAvg[o] > bv + 0.05 && bestP[o] >= 0) { bv = natAvg[o]; bk = o; } }
        if (bk >= 0) dest = bestP[bk];
      }
      if (dest < 0) continue;
      x.n -= mv; int t = x.t, c = x.c;
      addPopTo(*G, dest, t, c, mv);
      flows[{p, dest}] += mv;
    }
  }
  G->migr.clear(); for (auto& [key, n] : flows) G->migr.push_back(Migration{key.first, key.second, n});
  // 9. manpower, rebels, construction, treasury
  for (int k = 0; k < NCT; k++) { if (!G->c[k].alive) continue; applyMenDraw(k); }
  spawnRebels(occ);
  for (int k = 0; k < NCT; k++) {
    CState& c = G->c[k]; if (!c.alive) continue;
    c.mpPrev = c.mp; c.mp = soldierCount(k); c.mpMax = c.mp; c.mpInc = jsRoundD(c.mp - (c.mpPrev ? c.mpPrev : c.mp));
    for (auto& b : c.builds) b.days -= 30;
    for (auto& b : c.builds) {
      if (b.days > 0 || G->owner[b.p] != k) continue;
      Factory* ex = nullptr; for (auto& f : G->fac[b.p]) if (f.type == b.type) ex = &f;
      if (ex) ex->lvl++;
      else { Factory nf; nf.type = b.type; nf.lvl = 1; nf.stock.assign(goods.size(), 0); nf.staffed = 0; G->fac[b.p].push_back(nf); }
      if (k == G->player) {
        std::string nm = factories[b.type].name; for (auto& ch : nm) ch = (char)std::tolower((unsigned char)ch);
        logMsg("A " + nm + " in " + provs[b.p].name + " has opened.", "good");
      }
    }
    c.builds.erase(std::remove_if(c.builds.begin(), c.builds.end(), [](const Build& b) { return b.days <= 0; }), c.builds.end());
    c.gold += c.inc - c.upk;
    c.goldHist.push_back(jsRoundD(c.gold)); if (c.goldHist.size() > 48) c.goldHist.erase(c.goldHist.begin());
  }
  revertRebelLand();
  if (onChange) onChange("econ", nullptr);
}

// ======================= FACTORIES =======================
double provOccupiedOne(int p) {
  const auto& cells = provCells[p]; int o = 0;
  for (int c : cells) if (CTRL[c] - 1 != OWNI[p]) o++;
  return cells.empty() ? 0 : (double)o / cells.size();
}
std::string canBuild(int k, int p, int type) {
  if (!isCityProv(p)) return "Factories can only be built in cities";
  if (G->owner[p] != k) return "Not our city";
  if (CITYCTRL[states[CITYSTATE[p]].city] != OWNI[p] || provOccupiedOne(p) > 0.3) return "The city is occupied";
  if (G->c[k].gold < factories[type].cost) return "Not enough gold";
  return "";
}
bool closeFactory(int k, int p, int type) {
  if (G->owner[p] != k) return false;
  auto& v = G->fac[p];
  for (size_t i = 0; i < v.size(); i++) if (v[i].type == type) { if (--v[i].lvl <= 0) v.erase(v.begin() + i); return true; }
  return false;
}
bool buildFactory(int k, int p, int type) {
  if (!canBuild(k, p, type).empty()) return false;
  G->c[k].gold -= factories[type].cost;
  G->c[k].builds.push_back(Build{p, type, def.buildDays, def.buildDays});
  return true;
}
double facEstimate(int type) {
  const FactoryDef& F = factories[type]; const Market& M = G->market;
  double inp = 0; for (auto& [g, q] : F.inp) inp += q * M.price[g];
  double sellr = std::min(1.0, (M.demand[F.out] + 1) / (M.supply[F.out] + 1) + 0.3);
  return F.outN * M.price[F.out] * (1 - def.facWage) * sellr - inp;
}

// ======================= AI ECONOMY =======================
void aiEconomy(int k) {
  CState& c = G->c[k]; const PersDef& P = pers[c.pers];
  // taxes: raise when poor, lower when the people are angry
  double mil = 0, n = 0; for (int p = 0; p < NP; p++) if (G->owner[p] == k) for (auto& x : G->pops[p]) { mil += x.mil * x.n; n += x.n; }
  mil = n ? mil / n : 0;
  Tax& t = c.tax; bool war = !enemiesOf(k).empty();
  double target = clampv(0.24 + (c.gold < 50 ? 0.1 : 0) - (c.gold > 600 ? 0.06 : 0) - (c.gold > 1200 ? 0.06 : 0) - (mil > 4 ? 0.08 : 0) - (mil > 2 ? 0.04 : 0) + (war ? 0.05 : 0), 0.08, 0.45);
  t.poor += clampv(target - t.poor, -0.03, 0.03); t.middle += clampv(target - t.middle, -0.03, 0.03);
  t.tariff = clampv(0.1 + P.aggr * 0.05, 0.0, 0.3); t.church = mil > 3 ? 0.8 : 0.5;
  t.army = c.gold < 0 ? 0.5 : c.gold < 40 && !war ? 0.7 : 1;
  // build a factory when rich and at peace
  if (c.gold > 300 + 150 * c.builds.size() && c.builds.size() < 3) {
    const auto& Pr = G->market.price;
    int bestF = -1; double bv = -1e9;
    for (int f = 0; f < (int)factories.size(); f++) {
      const FactoryDef& F = factories[f]; double inp = 0; for (auto& [g, q] : F.inp) inp += q * Pr[g];
      double v = (F.outN * Pr[F.out] * (1 - def.facWage) * std::min(1.0, (G->market.demand[F.out] + 1) / (G->market.supply[F.out] + 1)) - inp) / F.cost;
      if (v > bv) { bv = v; bestF = f; }
    }
    int bp = -1; double bpv = -1;
    for (auto& st : states) if (G->owner[st.p] == k) { double v = statePop(st.id, k) - stateJobs(st.id) * 3; if (v > bpv) { bpv = v; bp = st.p; } }
    if (bestF >= 0 && bp >= 0 && bv > (c.gold > 900 ? -0.05 : 0)) buildFactory(k, bp, bestF);
  }
}
