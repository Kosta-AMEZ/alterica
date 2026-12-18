// Static game data (loaded once from data/) and small helpers shared by every part of the game.
#pragma once
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>
#include <array>
#include <utility>

#ifndef PI
constexpr double PI = 3.14159265358979323846;
#endif

template <class T> inline T clampv(T v, T a, T b) { return v < a ? a : v > b ? b : v; }
inline double hypot2(double x, double y) { return std::sqrt(x * x + y * y); }
inline int jsRound(double v) { return (int)std::floor(v + 0.5); }   // Math.round
inline double jsRoundD(double v) { return std::floor(v + 0.5); }

struct RGB { float r = 0, g = 0, b = 0; };

// ---------- definitions read from data/common ----------
struct TerrainDef {
  std::string key, name;
  double move = 1, def = 1, h = 0.25, amp = 0.05;
  RGB col;
  bool hasTint = false; RGB tint; double tintK = 0;
  std::vector<std::pair<int, double>> rgo;   // good, chance
};
struct GoodDef { std::string key, name; double base = 1; bool raw = false; RGB col; };
struct FactoryDef {
  std::string key, name; int out = 0; double outN = 0; double cost = 0;
  std::vector<std::pair<int, double>> inp;
  double startPer = 1e9; int startMin = 0;
};
struct PopTypeDef { std::string key, name; bool middle = false; RGB col; };
struct PersDef { std::string key, desc; double aggr, ratio, ally, peace, army, off; };
struct CountryDef {
  std::string key, name, culture, paper; RGB color; RGB rawColor;
  int capital = 0; int pers = 0; double sparse = 1;
  bool handDrawn = false; int noMinority = -1;
};
struct ProvinceDef {
  std::string name; int owner = 0; int terrain = 0; double dev = 0; bool coastal = false;
  double cx = 0, cy = 0; int bbox[4] = {0, 0, 0, 0}; double area = 0;
  std::vector<std::pair<int, double>> cultures;  // hand-drawn culture mix
};
struct CityDef { std::string name; int p = 0; double x = 0, y = 0; bool cap = false; int cell = 0; double lastLog = -1e9; };
struct Edge { int to; bool river, strait; };
struct BorderRec { int a, b; std::vector<std::vector<float>> lines; };
struct StateDef { int id, city, p; std::string name; int country; std::vector<int> provs; };

struct Defines {
  int startYear = 1880, startMonth = 1, startDay = 1;
  double speeds[6] = {0, 4, 10, 24, 60, 160};
  // army
  double dotCost = 30, dotMen = 1000, dotDays = 14, dotUpkeep = 1.8, dotSpeed = 0.37, dotR = 1.4, dotContact = 4.2,
         dotDmg = 0.45, dotHeal = 0.3, dotAttr = 0.25, armyBaseUpkeep = 0.8;
  // economy
  double facWorkers = 10000, buildDays = 90, facWage = 0.25, rgoPer = 7000, soldierShare = 0.025, soldierBase = 6000,
         extD = 0.6, extS = 0.3, taxEff = 0.8, soldierPay = 2.0, clergyPay = 4.0;
  // war score
  double wsCapital = 12, wsCity = 4, wsBattle = 1.5, wsKill = 0.5, wsBattleCap = 20;
};

// ---------- the static world ----------
namespace D {
extern Defines def;
extern int MW, MH, NPIX, NP, NCT, RI, NA;   // map size, provinces, countries, rebel index, countries + rebels
extern double focus[4];
extern std::vector<TerrainDef> terrains;
extern std::vector<GoodDef> goods;
extern std::vector<FactoryDef> factories;
extern std::vector<PopTypeDef> popTypes;
extern std::vector<PersDef> pers;
extern std::vector<CountryDef> countries;       // NCT entries; rebels are index RI
extern std::vector<ProvinceDef> provs;
extern std::vector<CityDef> cities;
extern std::vector<std::vector<Edge>> NEI;
extern std::vector<std::array<int, 3>> adjRaw;  // a, b, river (for borders between provinces)
extern std::vector<BorderRec> borders;
extern std::vector<std::vector<float>> rivers;  // x y w triples
extern std::vector<StateDef> states;
extern std::vector<int> PSTATE, CITYSTATE;      // province -> state; city province -> state (else -1)
extern std::vector<int> RGO;                    // province -> raw good
extern std::vector<double> RAWPOP, BASEPOP;
extern std::vector<std::pair<int, double>> needs[3];  // life, everyday, luxury
extern std::vector<std::pair<int, double>> armySupply;
extern std::vector<bool> farmGood;
// ids of goods / pop types / terrains the rules refer to by name
extern int G_GRAIN, G_ARMS, G_CLOTHES;
extern int T_FARMER, T_LABOURER, T_CRAFTSMAN, T_SOLDIER, T_CLERGY;
extern int TR_PLAINS, TR_FARMLAND, TR_FOREST, TR_HILLS, TR_MOUNTAINS, TR_MARSH;
extern std::vector<uint16_t> IDS;  // per map pixel: 0 sea, 1 wilderness, 2.. province id + 2
extern std::vector<uint8_t> FLAGS; // 1 river, 2 lake, 4 mountain slope, 8 impassable peak, high nibble: mountain amount

int countryIndex(const std::string& key);   // -1 if unknown
int goodIndex(const std::string& key);
bool loadAll(const std::string& dataDir, std::string& err);
}  // namespace D

inline const std::string& cname(int k) { static std::string reb = "Rebels"; return k >= 0 && k < D::NCT ? D::countries[k].name : reb; }
inline RGB ccol(int k) { if (k >= 0 && k < D::NCT) return D::countries[k].color; return RGB{70, 70, 74}; }
double hashP(int p, double s);
std::string fmtPop(double n);
std::string fmtK(double n);       // fmt() in the JS: 12k, 1.5k, 950
std::string fmtF(double v, int dp);
std::string sgn(double v, int dp = 1);
std::string pct(double v);

// file paths are relative to the folder the exe lives in
std::string dataPath(const std::string& rel);
std::string userPath(const std::string& rel);   // saves and settings
extern std::string g_baseDir;
