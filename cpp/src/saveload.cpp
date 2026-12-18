// Saving and loading: the whole game state written as a readable script file.
#include "game.h"
#include "script.h"
#include <stdexcept>

using namespace D;

static const int SAVE_VERSION = 1;
static std::string ck(int k) { return k >= 0 && k < NCT ? countries[k].key : k == RI ? "REB" : "none"; }
static int kc(const std::string& s) { if (s == "REB") return RI; if (s == "none") return -1; int i = countryIndex(s); if (i < 0) throw std::runtime_error("unknown nation " + s); return i; }
static int goodOf(const std::string& s) { int i = goodIndex(s); if (i < 0) throw std::runtime_error("unknown good " + s); return i; }
static int popTypeOf(const std::string& s) { for (int i = 0; i < (int)popTypes.size(); i++) if (popTypes[i].key == s) return i; throw std::runtime_error("unknown pop type " + s); }
static int factoryOf(const std::string& s) { for (int i = 0; i < (int)factories.size(); i++) if (factories[i].key == s) return i; throw std::runtime_error("unknown factory " + s); }
static void addKeys(ScriptNode& n, const std::string& k, const std::vector<int>& v) { auto& b = n.addBlock(k); for (int x : v) b.push(ck(x)); }
static std::vector<int> readKeys(const ScriptNode* n) { std::vector<int> r; if (n) for (auto& w : n->words()) r.push_back(kc(w)); return r; }
static std::vector<int> readInts(const ScriptNode* n) { std::vector<int> r; if (n) for (double v : n->numbers()) r.push_back((int)v); return r; }
static std::vector<double> perCountry(const ScriptNode* n, int size) {
  std::vector<double> r(size, 0); if (n) for (auto& it : n->items) { int k = kc(it.key); if (k >= 0 && k < size) r[k] = it.asNum(); } return r;
}
static void writePerCountry(ScriptNode& n, const std::string& k, const std::vector<double>& v) {
  auto& b = n.addBlock(k); for (int i = 0; i < (int)v.size(); i++) if (v[i]) b.add(ck(i), v[i]);
}
static double r2(double v) { return std::round(v * 100) / 100; }
static double r4(double v) { return std::round(v * 10000) / 10000; }

static void writeNews(ScriptNode& b, const News& n) {
  b.add("kind", n.kind); b.add("h", n.h);
  if (n.war >= 0) b.add("war", n.war);
  if (n.a >= 0) b.add("a", ck(n.a)); if (n.b >= 0) b.add("b", ck(n.b)); if (n.k >= 0) b.add("k", ck(n.k));
  if (n.by >= 0) b.add("by", ck(n.by)); if (n.of >= 0) b.add("of", ck(n.of));
  if (n.p >= 0) b.add("p", n.p); if (n.n) b.add("n", n.n); if (n.months) b.add("months", n.months);
  if (!n.city.empty()) b.add("city", n.city); if (!n.warName.empty()) b.add("war_name", n.warName);
  if (!n.xGets.empty()) { std::vector<double> v(n.xGets.begin(), n.xGets.end()); b.addNums("x_gets", v); }
  if (!n.rGets.empty()) { std::vector<double> v(n.rGets.begin(), n.rGets.end()); b.addNums("r_gets", v); }
  if (!n.ps.empty()) { std::vector<double> v(n.ps.begin(), n.ps.end()); b.addNums("ps", v); }
}
static News readNews(const ScriptNode& b) {
  News n; n.kind = b.integer("kind"); n.h = b.num("h"); n.war = b.integer("war", -1);
  auto key = [&](const char* k) { return b.has(k) ? kc(b.str(k)) : -1; };
  n.a = key("a"); n.b = key("b"); n.k = key("k"); n.by = key("by"); n.of = key("of");
  n.p = b.integer("p", -1); n.n = b.integer("n"); n.months = b.integer("months"); n.city = b.str("city"); n.warName = b.str("war_name");
  n.xGets = readInts(b.find("x_gets")); n.rGets = readInts(b.find("r_gets")); n.ps = readInts(b.find("ps"));
  return n;
}

std::string serialize() {
  const GameState& g = *G;
  ScriptNode root;
  root.add("version", SAVE_VERSION);
  root.add("hour", g.hour); root.add("speed", g.speed); root.add("player", ck(g.player)); root.add("next_id", g.nextId);
  root.add("seed", (double)rngSeed); root.add("rebels_active", g.rebActive ? "yes" : "no");
  { auto& o = root.addBlock("owners"); for (int p = 0; p < NP; p++) o.push(ck(g.owner[p])); }
  for (int k = 0; k < NCT; k++) {
    const CState& c = g.c[k];
    auto& b = root.addBlock("nation");
    b.add("key", ck(k)); b.add("alive", c.alive ? "yes" : "no"); b.add("gold", r2(c.gold)); b.add("manpower", r2(c.mp));
    b.add("manpower_max", r2(c.mpMax)); b.add("manpower_change", r2(c.mpInc)); b.add("manpower_prev", r2(c.mpPrev)); b.add("manpower_draw", r2(c.mpDraw));
    b.add("capital", c.capital); b.add("personality", pers[c.pers].key); b.add("income", r2(c.inc)); b.add("upkeep", r2(c.upk));
    b.add("offensive", c.off ? "yes" : "no"); b.add("last_peace", c.lastPeace); b.add("last_peace_with", ck(c.lastPeaceWith));
    b.add("last_ask", c.lastAsk); b.add("last_nap", c.lastNap);
    auto& t = b.addBlock("tax"); t.add("poor", r4(c.tax.poor)); t.add("middle", r4(c.tax.middle)); t.add("tariff", r4(c.tax.tariff)); t.add("church", r4(c.tax.church)); t.add("army", r4(c.tax.army));
    addKeys(b, "improve", c.improve);
    for (auto& q : c.queue) { auto& qb = b.addBlock("training"); qb.add("city", q.city); qb.add("days", q.days); qb.add("total", q.total); }
    for (auto& bl : c.builds) { auto& bb = b.addBlock("building"); bb.add("province", bl.p); bb.add("type", factories[bl.type].key); bb.add("days", bl.days); bb.add("total", bl.total); }
    b.addNums("gold_history", c.goldHist);
    auto& rl = b.addBlock("opinion"); for (int o = 0; o < NCT; o++) if (o != k) rl.add(ck(o), r2(g.rel[k * NCT + o]));
  }
  { auto& b = root.addBlock("alliances"); for (int a = 0; a < NCT; a++) for (int x = a + 1; x < NCT; x++) if (g.ally[a * NCT + x]) { auto& e = b.addBlock(""); e.push(ck(a)); e.push(ck(x)); } }
  { auto& b = root.addBlock("pacts"); for (int a = 0; a < NCT; a++) for (int x = a + 1; x < NCT; x++) if (g.nap[a * NCT + x]) { auto& e = b.addBlock(""); e.push(ck(a)); e.push(ck(x)); } }
  { auto& b = root.addBlock("truces"); for (int a = 0; a < NCT; a++) for (int x = a + 1; x < NCT; x++) if (g.truce[a * NCT + x] > g.hour) { auto& e = b.addBlock(""); e.push(ck(a)); e.push(ck(x)); e.push(g.truce[a * NCT + x]); } }
  for (auto& w : g.wars) {
    auto& b = root.addBlock("war");
    b.add("id", w->id); b.add("name", w->name); b.add("attacker", ck(w->la)); b.add("defender", ck(w->ld)); b.add("start", w->start);
    addKeys(b, "attackers", w->att); addKeys(b, "defenders", w->def);
    { std::vector<double> v(w->capNews.begin(), w->capNews.end()); b.addNums("capitals_reported", v); }
    writePerCountry(b, "casualties", w->cas); writePerCountry(b, "armies_lost", w->killed);
    b.addNums("score_history", w->hist);
    for (auto& bt : w->battles) {
      auto& bb = b.addBlock("battle");
      bb.add("province", bt.p); bb.add("start", bt.start); bb.add("last", bt.last); bb.add("end", bt.end); bb.add("winner", bt.win);
      writePerCountry(bb, "losses", bt.loss); writePerCountry(bb, "armies_lost", bt.killed);
      std::vector<double> sd(bt.side.begin(), bt.side.end()); writePerCountry(bb, "sides", sd);
    }
  }
  for (auto& d : g.dots) {
    auto& b = root.addBlock("army");
    b.add("id", d->id); b.add("owner", ck(d->oi)); b.add("x", r2(d->x)); b.add("y", r2(d->y)); b.add("strength", r2(d->hp));
    b.add("target_x", r2(d->tx)); b.add("target_y", r2(d->ty)); if (d->heal) b.add("healing", "yes"); if (d->vs >= 0) b.add("against", ck(d->vs));
    if (!d->path.empty()) { std::vector<double> v; for (auto& p : d->path) { v.push_back(r2(p.x)); v.push_back(r2(p.y)); } b.addNums("path", v); }
  }
  { auto& b = root.addBlock("armies_destroyed"); for (int a = 0; a < NA; a++) for (int x = 0; x < NA; x++) if (g.kills[a * NA + x]) { auto& e = b.addBlock(""); e.push(ck(a)); e.push(ck(x)); e.push(g.kills[a * NA + x]); } }
  { auto& b = root.addBlock("peace_offers"); for (auto& [key, h] : g.peaceCD) { auto& e = b.addBlock(""); e.push(ck(std::get<0>(key))); e.push(ck(std::get<1>(key))); e.push(std::get<2>(key)); e.push(h); } }
  {
    auto& m = root.addBlock("market");
    for (int i = 0; i < (int)goods.size(); i++) {
      auto& b = m.addBlock(goods[i].key);
      b.add("price", r4(g.market.price[i])); b.add("previous", r4(g.market.prev[i])); b.add("volume", r4(g.market.vol[i]));
      b.add("supply", r4(g.market.supply[i])); b.add("demand", r4(g.market.demand[i])); b.add("exports", r4(g.market.exports[i])); b.add("imports", r4(g.market.imports[i]));
      b.addNums("history", g.market.hist[i]);
    }
  }
  for (int p = 0; p < NP; p++) {
    auto& b = root.addBlock("province");
    b.add("id", p);
    for (auto& x : g.pops[p]) {
      auto& pb = b.addBlock("pop");
      pb.add("type", popTypes[x.t].key); pb.add("culture", ck(x.c)); pb.add("size", x.n); pb.add("cash", r2(x.cash)); pb.add("militancy", r2(x.mil));
      pb.add("life", r2(x.L)); pb.add("everyday", r2(x.E)); pb.add("luxury", r2(x.X)); if (x.dn) pb.add("change", x.dn);
    }
    for (auto& f : g.fac[p]) {
      auto& fb = b.addBlock("factory");
      fb.add("type", factories[f.type].key); fb.add("level", f.lvl); fb.add("profit", r2(f.profit)); fb.add("staffed", r4(f.staffed)); fb.add("run", r4(f.run)); fb.add("made", r2(f.made));
      auto& sb = fb.addBlock("stock"); for (int i = 0; i < (int)goods.size(); i++) if (f.stock[i]) sb.add(goods[i].key, r4(f.stock[i]));
    }
  }
  {  // who holds each cell of the map, run-length encoded: value count value count ...
    auto& b = root.addBlock("control"); int prev = -1, run = 0;
    for (int c = 0; c < NC; c++) { int v = CTRL[c]; if (v == prev) run++; else { if (run) { b.push(prev); b.push(run); } prev = v; run = 1; } }
    b.push(prev); b.push(run);
  }
  for (auto& e : g.log) { auto& b = root.addBlock("log"); b.add("h", e.h); b.add("text", e.text); b.add("type", e.type); addKeys(b, "keys", e.keys); }
  for (auto& a : g.newsArch) { auto& b = root.addBlock("news"); b.add("head", a.head); b.add("mine", a.mine ? "yes" : "no"); writeNews(b.addBlock("edition"), a.n); }
  return writeScript(root);
}

void deserialize(const std::string& s) {
  ScriptNode root = parseScript(s, "save");
  if (root.integer("version") != SAVE_VERSION) throw std::runtime_error("This save is from a different version of the game");
  auto gp = std::make_unique<GameState>();
  GameState& g = *gp;
  g.hour = root.num("hour"); g.hour -= std::fmod(g.hour, HSTEP);
  g.speed = clampv(root.integer("speed", 2), 1, 5); g.player = kc(root.str("player", "none")); g.nextId = root.integer("next_id", 1);
  g.rebActive = root.flag("rebels_active");
  auto own = root.find("owners"); if (!own) throw std::runtime_error("The save has no map");
  auto ow = own->words(); if ((int)ow.size() != NP) throw std::runtime_error("The save is for a different map");
  g.owner.resize(NP); for (int p = 0; p < NP; p++) g.owner[p] = kc(ow[p]);
  g.c.assign(NCT, CState{});
  g.rel.assign(NCT * NCT, 0); g.ally.assign(NCT * NCT, 0); g.nap.assign(NCT * NCT, 0); g.truce.assign(NCT * NCT, 0);
  g.kills.assign(NA * NA, 0); g.wsc.assign(NA * NA, WSParts{});
  for (auto* b : root.all("nation")) {
    int k = kc(b->str("key")); CState& c = g.c[k];
    c.alive = b->flag("alive", true); c.gold = b->num("gold"); c.mp = b->num("manpower"); c.mpMax = b->num("manpower_max"); c.mpInc = b->num("manpower_change");
    c.mpPrev = b->num("manpower_prev"); c.mpDraw = b->num("manpower_draw"); c.capital = b->integer("capital", countries[k].capital);
    c.pers = countries[k].pers; for (int i = 0; i < (int)pers.size(); i++) if (pers[i].key == b->str("personality")) c.pers = i;
    c.inc = b->num("income"); c.upk = b->num("upkeep"); c.off = b->flag("offensive"); c.lastPeace = b->num("last_peace");
    c.lastPeaceWith = kc(b->str("last_peace_with", "none")); c.lastAsk = b->num("last_ask", -1e18); c.lastNap = b->num("last_nap", -1e18);
    if (auto* t = b->find("tax")) { c.tax.poor = t->num("poor", 0.25); c.tax.middle = t->num("middle", 0.25); c.tax.tariff = t->num("tariff", 0.1); c.tax.church = t->num("church", 0.5); c.tax.army = t->num("army", 1); }
    c.improve = readKeys(b->find("improve"));
    for (auto* q : b->all("training")) c.queue.push_back(QueueItem{q->integer("city"), q->num("days"), q->num("total", def.dotDays)});
    for (auto* q : b->all("building")) c.builds.push_back(Build{q->integer("province"), factoryOf(q->str("type")), q->num("days"), q->num("total", def.buildDays)});
    c.goldHist = b->nums("gold_history");
    if (auto* r = b->find("opinion")) for (auto& it : r->items) { int o = kc(it.key); if (o >= 0 && o < NCT) g.rel[k * NCT + o] = it.asNum(); }
  }
  auto pairs = [&](const char* key, std::vector<uint8_t>& m) {
    if (auto* b = root.find(key)) for (auto& e : b->items) { auto w = e.words(); if (w.size() < 2) continue; int a = kc(w[0]), x = kc(w[1]); m[a * NCT + x] = m[x * NCT + a] = 1; }
  };
  pairs("alliances", g.ally); pairs("pacts", g.nap);
  if (auto* b = root.find("truces")) for (auto& e : b->items) { if (e.items.size() < 3) continue; int a = kc(e.items[0].value), x = kc(e.items[1].value); g.truce[a * NCT + x] = g.truce[x * NCT + a] = e.items[2].asNum(); }
  for (auto* b : root.all("war")) {
    auto w = std::make_shared<War>();
    w->id = b->integer("id"); w->name = b->str("name"); w->la = kc(b->str("attacker")); w->ld = kc(b->str("defender")); w->start = b->num("start");
    w->att = readKeys(b->find("attackers")); w->def = readKeys(b->find("defenders")); w->capNews = readInts(b->find("capitals_reported"));
    w->cas = perCountry(b->find("casualties"), NCT); w->killed = perCountry(b->find("armies_lost"), NCT); w->hist = b->nums("score_history");
    for (auto* bb : b->all("battle")) {
      Battle bt; bt.p = bb->integer("province"); bt.start = bb->num("start"); bt.last = bb->num("last"); bt.end = bb->num("end", -1); bt.win = bb->integer("winner");
      bt.loss = perCountry(bb->find("losses"), NCT); bt.killed = perCountry(bb->find("armies_lost"), NCT);
      auto sd = perCountry(bb->find("sides"), NCT); bt.side.assign(NCT, 0); for (int i = 0; i < NCT; i++) bt.side[i] = (int)sd[i];
      w->battles.push_back(bt);
    }
    g.wars.push_back(w);
  }
  for (auto* b : root.all("army")) {
    auto d = std::make_unique<Dot>();
    d->id = b->integer("id"); d->oi = kc(b->str("owner")); d->x = b->num("x"); d->y = b->num("y"); d->hp = b->num("strength", 100);
    d->tx = b->num("target_x", d->x); d->ty = b->num("target_y", d->y); d->heal = b->flag("healing"); d->vs = b->has("against") ? kc(b->str("against")) : -1;
    auto pv = b->nums("path"); for (size_t i = 0; i + 1 < pv.size(); i += 2) d->path.push_back({pv[i], pv[i + 1]});
    d->st = g.hour; d->sx = d->x; d->sy = d->y;
    g.dots.push_back(std::move(d));
  }
  if (auto* b = root.find("armies_destroyed")) for (auto& e : b->items) { if (e.items.size() < 3) continue; g.kills[kc(e.items[0].value) * NA + kc(e.items[1].value)] = e.items[2].asNum(); }
  if (auto* b = root.find("peace_offers")) for (auto& e : b->items) { if (e.items.size() < 4) continue; g.peaceCD[{kc(e.items[0].value), kc(e.items[1].value), (int)e.items[2].asNum()}] = e.items[3].asNum(); }
  int NG = (int)goods.size();
  Market& M = g.market;
  M.price.assign(NG, 0); M.prev.assign(NG, 0); M.vol.assign(NG, 0); M.supply.assign(NG, 0); M.demand.assign(NG, 0); M.exports.assign(NG, 0); M.imports.assign(NG, 0); M.hist.assign(NG, {});
  for (int i = 0; i < NG; i++) { M.price[i] = goods[i].base; M.prev[i] = goods[i].base; }
  if (auto* m = root.find("market")) for (auto& it : m->items) {
    int i = goodOf(it.key);
    M.price[i] = it.num("price", goods[i].base); M.prev[i] = it.num("previous", M.price[i]); M.vol[i] = it.num("volume");
    M.supply[i] = it.num("supply"); M.demand[i] = it.num("demand"); M.exports[i] = it.num("exports"); M.imports[i] = it.num("imports"); M.hist[i] = it.nums("history");
  }
  g.pops.assign(NP, {}); g.fac.assign(NP, {});
  for (auto* b : root.all("province")) {
    int p = b->integer("id"); if (p < 0 || p >= NP) continue;
    for (auto* x : b->all("pop")) {
      Pop pp; pp.t = popTypeOf(x->str("type")); pp.c = kc(x->str("culture")); pp.n = x->num("size"); pp.cash = x->num("cash"); pp.mil = x->num("militancy");
      pp.L = x->num("life", 1); pp.E = x->num("everyday", 0.6); pp.X = x->num("luxury", 0.2); pp.dn = x->num("change");
      g.pops[p].push_back(pp);
    }
    for (auto* f : b->all("factory")) {
      Factory ff; ff.type = factoryOf(f->str("type")); ff.lvl = f->integer("level", 1); ff.profit = f->num("profit"); ff.staffed = f->num("staffed", 1);
      ff.run = f->num("run", 1); ff.made = f->num("made"); ff.stock.assign(NG, 0);
      if (auto* sb = f->find("stock")) for (auto& it : sb->items) ff.stock[goodOf(it.key)] = it.asNum();
      g.fac[p].push_back(ff);
    }
  }
  auto ctrl = root.nums("control");
  std::vector<uint8_t> ctrlNew(NC, 0);
  { size_t c = 0; for (size_t i = 0; i + 1 < ctrl.size(); i += 2) { int v = (int)ctrl[i], r = (int)ctrl[i + 1]; for (int j = 0; j < r && c < (size_t)NC; j++) ctrlNew[c++] = (uint8_t)v; } if (c != (size_t)NC) throw std::runtime_error("The save's map control is damaged"); }
  for (auto* b : root.all("log")) g.log.push_back(LogEntry{b->num("h"), b->str("text"), b->str("type", "info"), readKeys(b->find("keys"))});
  for (auto* b : root.all("news")) { NewsArch a; a.head = b->str("head"); a.mine = b->flag("mine"); if (auto* e = b->find("edition")) a.n = readNews(*e); g.newsArch.push_back(a); }
  // all good: swap it in
  graveyard.clear();
  G = std::move(gp);
  CTRL = ctrlNew; ctrlBulkChanged();
  srand32((uint32_t)root.num("seed", 12345));
  syncOwners(); refreshCities(); rebuildDiplo(); computeSupply(); recountOcc(); econMonthly(true); computeWarScores(); markAllDirty(); ctrlAllDirty = true;
  buildHash();
}
