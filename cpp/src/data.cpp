// Loads the static world from data/: rules, nations, provinces, cities, map geometry and the province image.
#include "core.h"
#include "script.h"
#include "raylib.h"
#include <algorithm>
#include <cstdio>
#include <limits>
#include <stdexcept>

std::string g_baseDir = "";
std::string dataPath(const std::string& rel) { return g_baseDir + "data/" + rel; }
std::string userPath(const std::string& rel) { return g_baseDir + rel; }

namespace D {
Defines def;
int MW = 0, MH = 0, NPIX = 0, NP = 0, NCT = 0, RI = 0, NA = 0;
double focus[4];
std::vector<TerrainDef> terrains;
std::vector<GoodDef> goods;
std::vector<FactoryDef> factories;
std::vector<PopTypeDef> popTypes;
std::vector<PersDef> pers;
std::vector<CountryDef> countries;
std::vector<ProvinceDef> provs;
std::vector<CityDef> cities;
std::vector<std::vector<Edge>> NEI;
std::vector<std::array<int, 3>> adjRaw;
std::vector<BorderRec> borders;
std::vector<std::vector<float>> rivers;
std::vector<StateDef> states;
std::vector<int> PSTATE, CITYSTATE, RGO;
std::vector<double> RAWPOP, BASEPOP;
std::vector<std::pair<int, double>> needs[3];
std::vector<std::pair<int, double>> armySupply;
std::vector<bool> farmGood;
int G_GRAIN, G_ARMS, G_CLOTHES;
int T_FARMER, T_LABOURER, T_CRAFTSMAN, T_SOLDIER, T_CLERGY;
int TR_PLAINS, TR_FARMLAND, TR_FOREST, TR_HILLS, TR_MOUNTAINS, TR_MARSH;
std::vector<uint16_t> IDS;
std::vector<uint8_t> FLAGS;

int countryIndex(const std::string& key) { for (int i = 0; i < (int)countries.size(); i++) if (countries[i].key == key) return i; return -1; }
int goodIndex(const std::string& key) { for (int i = 0; i < (int)goods.size(); i++) if (goods[i].key == key) return i; return -1; }
static int terrainIndex(const std::string& key) { for (int i = 0; i < (int)terrains.size(); i++) if (terrains[i].key == key) return i; return -1; }
static int popTypeIndex(const std::string& key) { for (int i = 0; i < (int)popTypes.size(); i++) if (popTypes[i].key == key) return i; return -1; }
static int persIndex(const std::string& key) { for (int i = 0; i < (int)pers.size(); i++) if (pers[i].key == key) return i; return -1; }

static RGB readCol(const ScriptNode& n, const std::string& k) {
  auto v = n.nums(k); RGB c; if (v.size() >= 3) { c.r = (float)v[0]; c.g = (float)v[1]; c.b = (float)v[2]; } return c;
}
static int need(int v, const std::string& what) { if (v < 0) throw std::runtime_error("unknown " + what); return v; }
static std::vector<std::pair<int, double>> goodList(const ScriptNode* n) {
  std::vector<std::pair<int, double>> r;
  if (n) for (const auto& it : n->items) r.push_back({need(goodIndex(it.key), "good " + it.key), it.asNum()});
  return r;
}

// soften the nations' colours to muted, painterly atlas tones
static RGB softenColor(RGB c0) {
  double r = c0.r / 255, g = c0.g / 255, b = c0.b / 255;
  double mx = std::max({r, g, b}), mn = std::min({r, g, b}), h = 0, sat = 0, l = (mx + mn) / 2;
  if (mx != mn) {
    double d = mx - mn; sat = l > 0.5 ? d / (2 - mx - mn) : d / (mx + mn);
    h = mx == r ? (g - b) / d + (g < b ? 6 : 0) : mx == g ? (b - r) / d + 2 : (r - g) / d + 4; h /= 6;
  }
  sat = std::min(0.52, sat * 0.72); l = 0.2 + l * 0.6;
  double q = l < 0.5 ? l * (1 + sat) : l + sat - l * sat, p = 2 * l - q;
  auto f = [&](double t) { t = std::fmod(t + 1, 1.0); return t < 1.0 / 6 ? p + (q - p) * 6 * t : t < 0.5 ? q : t < 2.0 / 3 ? p + (q - p) * (2.0 / 3 - t) * 6 : p; };
  double out[3] = {f(h + 1.0 / 3) * 255, f(h) * 255, f(h - 1.0 / 3) * 255};
  double paper[3] = {214, 204, 180};
  RGB res;
  res.r = (float)jsRound(out[0] * 0.92 + paper[0] * 0.08);
  res.g = (float)jsRound(out[1] * 0.92 + paper[1] * 0.08);
  res.b = (float)jsRound(out[2] * 0.92 + paper[2] * 0.08);
  return res;
}

static void buildStates() {
  states.clear(); PSTATE.assign(NP, -1); CITYSTATE.assign(NP, -1);
  for (int i = 0; i < (int)cities.size(); i++) states.push_back(StateDef{i, i, cities[i].p, cities[i].name, provs[cities[i].p].owner, {}});
  // grow every state outward through its own country's provinces (Dijkstra on province centres)
  std::vector<double> dist(NP, std::numeric_limits<double>::infinity());
  std::vector<std::pair<double, int>> heap;
  for (auto& st : states) { dist[st.p] = 0; PSTATE[st.p] = st.id; heap.push_back({0, st.p}); }
  while (!heap.empty()) {
    size_t bi = 0; for (size_t i = 1; i < heap.size(); i++) if (heap[i].first < heap[bi].first) bi = i;
    auto [d, p] = heap[bi]; heap[bi] = heap.back(); heap.pop_back();
    if (d > dist[p]) continue;
    for (const Edge& e : NEI[p]) {
      int q = e.to; if (provs[q].owner != provs[p].owner) continue;
      double nd = d + hypot2(provs[q].cx - provs[p].cx, provs[q].cy - provs[p].cy) * (e.river ? 1.15 : 1);
      if (nd < dist[q]) { dist[q] = nd; PSTATE[q] = PSTATE[p]; heap.push_back({nd, q}); }
    }
  }
  for (int p = 0; p < NP; p++) if (PSTATE[p] < 0) {  // islands: nearest city of the same country, else any
    int b = -1; double bd = std::numeric_limits<double>::infinity();
    for (auto& st : states) {
      double q = hypot2(provs[st.p].cx - provs[p].cx, provs[st.p].cy - provs[p].cy) * (st.country == provs[p].owner ? 1 : 4);
      if (q < bd) { bd = q; b = st.id; }
    }
    PSTATE[p] = b;
  }
  for (int p = 0; p < NP; p++) states[PSTATE[p]].provs.push_back(p);
  for (auto& st : states) CITYSTATE[st.p] = st.id;
}

bool loadAll(const std::string& dataDir, std::string& err) {
  try {
    (void)dataDir;
    // ---- defines ----
    {
      ScriptNode d = loadScript(dataPath("common/defines.txt"));
      if (auto* s = d.find("start_date")) { def.startYear = s->integer("year", 1880); def.startMonth = s->integer("month", 1); def.startDay = s->integer("day", 1); }
      auto sp = d.nums("speeds"); for (size_t i = 0; i < sp.size() && i < 5; i++) def.speeds[i + 1] = sp[i];
      if (auto* a = d.find("army")) {
        def.dotCost = a->num("cost", 30); def.dotMen = a->num("men", 1000); def.dotDays = a->num("days", 14); def.dotUpkeep = a->num("upkeep", 1.8);
        def.dotSpeed = a->num("speed", 0.37); def.dotR = a->num("radius", 1.4); def.dotContact = a->num("contact", 4.2); def.dotDmg = a->num("damage", 0.45);
        def.dotHeal = a->num("heal", 0.3); def.dotAttr = a->num("attrition", 0.25); def.armyBaseUpkeep = a->num("base_upkeep", 0.8);
      }
      if (auto* e = d.find("economy")) {
        def.facWorkers = e->num("factory_workers", 10000); def.buildDays = e->num("build_days", 90); def.facWage = e->num("factory_wage", 0.25);
        def.rgoPer = e->num("rgo_workers", 7000); def.soldierShare = e->num("soldier_share", 0.025); def.soldierBase = e->num("soldier_base", 6000);
        def.extD = e->num("world_demand", 0.6); def.extS = e->num("world_supply", 0.3); def.taxEff = e->num("tax_efficiency", 0.8);
        def.soldierPay = e->num("soldier_pay", 2); def.clergyPay = e->num("clergy_pay", 4);
      }
      if (auto* w = d.find("war_score")) {
        def.wsCapital = w->num("capital", 12); def.wsCity = w->num("city", 4); def.wsBattle = w->num("battle", 1.5); def.wsKill = w->num("kill", 0.5); def.wsBattleCap = w->num("battle_cap", 20);
      }
    }
    // ---- goods & needs ----
    {
      ScriptNode d = loadScript(dataPath("common/goods.txt"));
      goods.clear();
      for (auto* g : d.all("good")) goods.push_back(GoodDef{g->str("key"), g->str("name"), g->num("base", 1), g->flag("raw"), readCol(*g, "color")});
      if (auto* n = d.find("needs")) { needs[0] = goodList(n->find("life")); needs[1] = goodList(n->find("everyday")); needs[2] = goodList(n->find("luxury")); }
      armySupply = goodList(d.find("army_supplies"));
      farmGood.assign(goods.size(), false);
      if (auto* f = d.find("farm_goods")) for (auto& w : f->words()) farmGood[need(goodIndex(w), "good " + w)] = true;
      G_GRAIN = need(goodIndex("grain"), "good grain"); G_ARMS = need(goodIndex("arms"), "good arms"); G_CLOTHES = need(goodIndex("clothes"), "good clothes");
    }
    // ---- terrain ----
    {
      ScriptNode d = loadScript(dataPath("common/terrain.txt"));
      terrains.clear();
      for (auto* t : d.all("terrain")) {
        TerrainDef td; td.key = t->str("key"); td.name = t->str("name"); td.move = t->num("move", 1); td.def = t->num("defence", 1);
        td.col = readCol(*t, "color"); td.h = t->num("height", 0.25); td.amp = t->num("relief", 0.05);
        auto tn = t->nums("tint"); if (tn.size() >= 4) { td.hasTint = true; td.tint = RGB{(float)tn[0], (float)tn[1], (float)tn[2]}; td.tintK = tn[3]; }
        td.rgo = goodList(t->find("resources"));
        terrains.push_back(td);
      }
      TR_PLAINS = need(terrainIndex("plains"), "terrain plains"); TR_FARMLAND = need(terrainIndex("farmland"), "terrain farmland");
      TR_FOREST = need(terrainIndex("forest"), "terrain forest"); TR_HILLS = need(terrainIndex("hills"), "terrain hills");
      TR_MOUNTAINS = need(terrainIndex("mountains"), "terrain mountains"); TR_MARSH = need(terrainIndex("marsh"), "terrain marsh");
    }
    // ---- factories, pop types, personalities ----
    {
      ScriptNode d = loadScript(dataPath("common/factories.txt"));
      factories.clear();
      for (auto* f : d.all("factory")) {
        FactoryDef fd; fd.key = f->str("key"); fd.name = f->str("name"); fd.out = need(goodIndex(f->str("output")), "good " + f->str("output"));
        fd.outN = f->num("amount", 10); fd.cost = f->num("cost", 300); fd.inp = goodList(f->find("inputs"));
        fd.startPer = f->num("start_per_people", 1e12); fd.startMin = f->integer("start_min", 0);
        factories.push_back(fd);
      }
    }
    {
      ScriptNode d = loadScript(dataPath("common/pop_types.txt"));
      popTypes.clear();
      for (auto* t : d.all("pop_type")) popTypes.push_back(PopTypeDef{t->str("key"), t->str("name"), t->str("strata") == "middle", readCol(*t, "color")});
      T_FARMER = need(popTypeIndex("farmer"), "pop type farmer"); T_LABOURER = need(popTypeIndex("labourer"), "pop type labourer");
      T_CRAFTSMAN = need(popTypeIndex("craftsman"), "pop type craftsman"); T_SOLDIER = need(popTypeIndex("soldier"), "pop type soldier");
      T_CLERGY = need(popTypeIndex("clergy"), "pop type clergy");
    }
    {
      ScriptNode d = loadScript(dataPath("common/personalities.txt"));
      pers.clear();
      for (auto* p : d.all("personality"))
        pers.push_back(PersDef{p->str("key"), p->str("desc"), p->num("aggression"), p->num("war_ratio", 2), p->num("alliances"), p->num("peace"), p->num("army", 0.6), p->num("offensive", 1)});
    }
    // ---- countries ----
    {
      ScriptNode d = loadScript(dataPath("common/countries.txt"));
      countries.clear();
      for (auto* c : d.all("country")) {
        CountryDef cd; cd.key = c->str("key"); cd.name = c->str("name"); cd.culture = c->str("culture", cd.name); cd.paper = c->str("newspaper", "The " + cd.name + " Gazette");
        cd.rawColor = readCol(*c, "color"); cd.color = softenColor(cd.rawColor); cd.capital = c->integer("capital");
        cd.pers = std::max(0, persIndex(c->str("personality"))); cd.sparse = c->num("sparse", 1);
        countries.push_back(cd);
      }
      if (auto* h = d.find("hand_drawn_cultures")) for (auto& w : h->words()) { int i = countryIndex(w); if (i >= 0) countries[i].handDrawn = true; }
      if (auto* n = d.find("no_minority")) for (auto& it : n->items) { int a = countryIndex(it.key), b = countryIndex(it.value); if (a >= 0) countries[a].noMinority = b; }
      NCT = (int)countries.size(); RI = NCT; NA = NCT + 1;
    }
    // ---- map ----
    {
      ScriptNode m = loadScript(dataPath("map/map.txt"));
      MW = m.integer("width"); MH = m.integer("height"); NPIX = MW * MH;
      auto f = m.nums("focus"); for (int i = 0; i < 4 && i < (int)f.size(); i++) focus[i] = f[i];
      ScriptNode pv = loadScript(dataPath("map/provinces.txt"));
      provs.clear();
      for (auto* p : pv.all("province")) {
        ProvinceDef pd; pd.name = p->str("name"); pd.owner = need(countryIndex(p->str("owner")), "nation " + p->str("owner"));
        pd.terrain = need(terrainIndex(p->str("terrain")), "terrain " + p->str("terrain")); pd.dev = p->num("dev");
        pd.coastal = p->flag("coastal"); auto c = p->nums("center"); if (c.size() >= 2) { pd.cx = c[0]; pd.cy = c[1]; }
        auto b = p->nums("bbox"); for (int i = 0; i < 4 && i < (int)b.size(); i++) pd.bbox[i] = (int)b[i];
        pd.area = p->num("area");
        if (auto* cu = p->find("cultures")) for (auto& it : cu->items) pd.cultures.push_back({need(countryIndex(it.key), "culture " + it.key), it.asNum()});
        provs.push_back(pd);
      }
      NP = (int)provs.size();
      ScriptNode ct = loadScript(dataPath("map/cities.txt"));
      cities.clear();
      for (auto* c : ct.all("city")) { CityDef cd; cd.name = c->str("name"); cd.p = c->integer("province"); cd.x = c->num("x"); cd.y = c->num("y"); cd.cap = c->flag("capital"); cities.push_back(cd); }
      ScriptNode geo = loadScript(dataPath("map/geometry.txt"));
      NEI.assign(NP, {}); adjRaw.clear(); borders.clear(); rivers.clear();
      for (const auto& it : geo.items) {
        if (it.key == "adjacency") {
          auto v = it.numbers(); int a = (int)v[0], b = (int)v[1]; bool r = v[2] != 0, s = v[3] != 0;
          NEI[a].push_back(Edge{b, r, s}); NEI[b].push_back(Edge{a, r, s}); adjRaw.push_back({a, b, r ? 1 : 0});
        } else if (it.key == "border") {
          BorderRec br; br.a = it.integer("a"); br.b = it.integer("b");
          if (auto* L = it.find("lines")) for (const auto& ln : L->items) { auto v = ln.numbers(); br.lines.push_back(std::vector<float>(v.begin(), v.end())); }
          borders.push_back(std::move(br));
        } else if (it.key == "river") {
          auto v = it.numbers(); rivers.push_back(std::vector<float>(v.begin(), v.end()));
        }
      }
      // the province image
      Image img = LoadImage(dataPath("map/provinces.png").c_str());
      if (!img.data || img.width != MW || img.height != MH) throw std::runtime_error("map/provinces.png is missing or the wrong size");
      ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8);
      const uint8_t* px = (const uint8_t*)img.data;
      IDS.resize(NPIX); FLAGS.resize(NPIX);
      for (int i = 0; i < NPIX; i++) { IDS[i] = (uint16_t)(px[i * 3] | (px[i * 3 + 1] << 8)); FLAGS[i] = px[i * 3 + 2]; }
      UnloadImage(img);
    }
    // ---- derived: raw goods, starting population, states ----
    RGO.assign(NP, 0);
    for (int p = 0; p < NP; p++) {
      double r = hashP(p, 3), acc = 0; const auto& lst = terrains[provs[p].terrain].rgo;
      int pick = lst.empty() ? G_GRAIN : lst.back().first;
      for (auto& [g, w] : lst) { acc += w; if (r < acc) { pick = g; break; } }
      RGO[p] = pick;
    }
    RAWPOP.assign(NP, 0); BASEPOP.assign(NP, 0);
    std::vector<bool> cityP(NP, false); for (auto& c : cities) cityP[c.p] = true;
    for (int p = 0; p < NP; p++) {
      RAWPOP[p] = jsRoundD(provs[p].dev * 4000 * (0.8 + 0.4 * hashP(p, 9)) + 3000);
      double sp = countries[provs[p].owner].sparse;
      BASEPOP[p] = jsRoundD(RAWPOP[p] * (!cityP[p] && sp != 1 ? sp : 1));
    }
    buildStates();
    return true;
  } catch (const std::exception& e) {
    err = e.what();
    return false;
  }
}
}  // namespace D

static uint32_t toU32(double v) { double t = std::trunc(v); long long i = (long long)std::fmod(t, 4294967296.0); return (uint32_t)i; }
double hashP(int p, double s) {
  uint32_t h = (toU32(p + 1) * 2654435761u) ^ (toU32(s + 7) * 40503u);
  h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
  return h / 4294967296.0;
}
std::string fmtF(double v, int dp) { char b[64]; std::snprintf(b, sizeof b, "%.*f", dp, v); if (std::string(b) == "-0" || std::string(b) == "-0.0" || std::string(b) == "-0.00") return std::string(b + 1); return b; }
std::string fmtPop(double n) {
  if (n >= 1e6) return fmtF(n / 1e6, 2) + "M";
  if (n >= 1e3) return std::to_string(jsRound(n / 1e3)) + "k";
  return std::to_string(jsRound(n));
}
std::string fmtK(double n0) {
  double n = jsRoundD(n0);
  if (std::fabs(n) >= 10000) return fmtF(n / 1000, 0) + "k";
  if (std::fabs(n) >= 1000) return fmtF(n / 1000, 1) + "k";
  return std::to_string((long long)n);
}
std::string sgn(double v, int dp) { return (v >= 0 ? "+" : "") + fmtF(v, dp); }
std::string pct(double v) { return std::to_string(jsRound(v * 100)) + "%"; }
