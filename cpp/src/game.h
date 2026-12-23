// The running game: its state (G) and the simulation's functions.
#pragma once
#include "core.h"
#include <functional>
#include <map>
#include <memory>
#include <deque>
#include <set>
#include <tuple>

constexpr int HSTEP = 2;          // hours in one simulation step
constexpr int H_DAY = 24, H_YEAR = 24 * 365;
enum Side { SIDE_NONE = 0, SIDE_ATT = 1, SIDE_DEF = 2 };

struct Pt { double x, y; };
struct Dot {
  int id = 0, oi = 0;              // owner index (RI for rebels)
  double x = 0, y = 0, hp = 100;
  std::vector<Pt> path;
  double tx = 0, ty = 0;
  bool heal = false, eng = false, dead = false;
  int rp = 0;
  double sx = 0, sy = 0, st = 0;   // stuck detection
  Dot* nearD = nullptr; double din = 0; int lastHit = -1;
  int vs = -1;                     // rebels: the nation they rose against
  double hold = -1e9, fail = -1e9, ftx = 0, fty = 0;
  double px = 0, py = 0; bool hasPrev = false;  // last step's position, for smooth drawing
};
struct Battle {
  int p = 0; double start = 0, last = 0, end = -1;
  std::vector<double> loss, killed; std::vector<int> side; int win = SIDE_NONE;
};
struct War {
  int id = 0, la = 0, ld = 0; std::vector<int> att, def; double start = 0; std::string name;
  std::vector<int> capNews;
  std::vector<double> cas, killed;  // per country
  std::vector<Battle> battles;
  std::vector<double> hist;
};
struct Pop {
  int t = 0, c = 0; double n = 0, cash = 0, mil = 0, L = 1, E = 0.6, X = 0.2, dn = 0;
  double want[3] = {0, 0, 0}, got[3] = {0, 0, 0}; bool hasWant = false; double n0 = 0;
};
struct Factory {
  int type = 0, lvl = 1; std::vector<double> stock; double profit = 0, staffed = 1, run = 1, made = 0, revenue = 0, spent = 0, sellr = -1;
};
struct QueueItem { int city; double days, total; };
struct Build { int p, type; double days, total; };
struct Tax { double poor = 0.25, middle = 0.25, tariff = 0.1, church = 0.5, army = 1; };
struct Budget { double taxPoor = 0, taxMiddle = 0, tariffs = 0, factories = 0, crown = 0, army = 0, supplies = 0, soldiers = 0, church = 0, diplomacy = 0, construction = 0; };
struct CState {
  bool alive = true; double gold = 0, mp = 0, mpMax = 0, mpInc = 0, mpPrev = 0, mpDraw = 0;
  int capital = 0; std::vector<QueueItem> queue; int pers = 0; std::vector<int> improve;
  double inc = 0, upk = 0; bool off = false; Tax tax; Budget budget; std::vector<Build> builds;
  double lastPeace = 0; int lastPeaceWith = -1; double lastAsk = -1e18, lastNap = -1e18;
  std::vector<double> goldHist;
};
struct Market {
  std::vector<double> price, prev, supply, demand, vol, exports, imports;
  std::vector<std::vector<double>> hist;
};
struct WSParts { bool valid = false; double occ = 0, cities = 0, battles = 0, total = 0; int nc = 0, cap = 0, won = 0, kills = 0; };
struct LogEntry { double h; std::string text, type; std::vector<int> keys; };
enum NewsKind { NEWS_WAR, NEWS_PEACE, NEWS_CAPITAL, NEWS_REVOLT, NEWS_CONCEDE, NEWS_FALL };
struct News {
  int kind = NEWS_WAR; double h = 0; int war = -1, a = -1, b = -1, k = -1, by = -1, of = -1, p = -1, n = 0, months = 0;
  std::string city, warName; std::vector<int> xGets, rGets, ps;
};
struct NewsArch { News n; std::string head; bool mine = false; };
struct Migration { int a, b; double n; };
struct NatRec { std::vector<double> sup, dem; };

struct GameState {
  double hour = 0; int speed = 2; int player = -1; int nextId = 1;
  std::vector<int> owner;
  std::vector<CState> c;
  std::vector<double> rel;          // NCT*NCT: rel[a*NCT+b] = a's opinion of b
  std::vector<uint8_t> ally, nap;   // symmetric NCT*NCT
  std::vector<double> truce;        // symmetric NCT*NCT: hour the truce ends
  std::vector<std::shared_ptr<War>> wars;
  std::vector<std::unique_ptr<Dot>> dots;
  std::deque<LogEntry> log;
  std::vector<double> kills;        // NA*NA: kills[by*NA+victim]
  std::map<std::tuple<int, int, int>, double> peaceCD;
  bool rebActive = false;
  std::vector<std::vector<Pop>> pops;
  std::vector<std::vector<Factory>> fac;
  Market market;
  std::vector<WSParts> wsc;         // NA*NA: a's score against b
  std::vector<Migration> migr;
  std::vector<NewsArch> newsArch;
};
extern std::unique_ptr<GameState> G;

// ---------- the control grid: every 4x4 block of map pixels is a cell held by someone ----------
constexpr int CELL = 4;
extern int GW, GH, NC;
extern std::vector<int16_t> cellProv, cityZone, cityAt;
extern std::vector<float> cellMove, cellDef;
extern std::vector<uint8_t> cellRiver;
extern std::vector<std::vector<int>> provCells;
extern std::vector<int8_t> OWNI;         // province -> owner index
extern std::vector<uint8_t> CTRL;        // cell -> controller index + 1 (0 = not land)
extern std::vector<int> ctrlDirty; extern bool ctrlAllDirty;
extern std::vector<uint8_t> WARM, FRM;   // NA*NA at war / friendly
extern std::vector<int> CITYCTRL;
// counts changes to cell control or province ownership, so daily scans can be skipped when nothing moved
extern uint32_t ctrlVer; void ctrlBulkChanged();        // city -> controller index (-1 none)
extern std::vector<int> OCC, OWNCELLS;
extern std::vector<std::vector<uint8_t>> SUP; extern std::vector<bool> hasSup;
extern std::vector<NatRec> NATREC; extern std::vector<double> PRODRGO;
extern std::set<int> dirtyProvs;
extern std::vector<std::unique_ptr<Dot>> graveyard;

// ---------- events the interface listens to ----------
struct Popup { std::string type; int from = -1; int war = -1; int side = 0; std::vector<int> xGets, rGets; std::string title, text; };
extern std::function<void(const LogEntry&)> onLog;
extern std::function<void(const Popup&)> onPopup;
extern std::function<void(const std::string&, Dot*)> onChange;
extern std::function<void(const News&)> onNews;

// ---------- functions ----------
void srand32(uint32_t s); double rnd(); extern uint32_t rngSeed;
void initGrid();
inline int cellOf(double x, double y) { return clampv((int)std::floor(y / CELL), 0, GH - 1) * GW + clampv((int)std::floor(x / CELL), 0, GW - 1); }
void newGame(int player, uint32_t seed);
int startArmies(int k);
void syncOwners(); void refreshCities(); Dot* spawnDot(int oi, double x, double y, double hp);
void removeDot(Dot* d);
// helpers
std::vector<int> provsOf(int k); int dotCount(int k); double dotStrength(int k);
bool isAlly(int a, int b); bool hasNap(int a, int b); double truceUntil(int a, int b);
bool atWar(int a, int b); bool sameSide(int a, int b); bool friendly(int a, int b);
std::vector<int> alliesOf(int k); std::vector<int> enemiesOf(int k);
std::vector<War*> warsOf(int k); int sideOf(const War& w, int k); War* warBetween(int a, int b); War* warById(int id);
double rel(int a, int b); void addRel(int a, int b, double v); void setRel(int a, int b, double v);
std::vector<int> citiesOf(int k, bool controlled);
void rebuildDiplo(); std::vector<std::set<int>> countryNeighbours();
struct CivilDate { int y, m, d, wd; };
CivilDate dateOf(double h); std::string dateStr(double h, bool shortForm = false);
extern const char* MONTHS[12];
void logMsg(const std::string& text, const std::string& type, std::vector<int> keys = {});
void news(News n);
void markDirty(int p); void markAllDirty();
inline bool canEnterCell(int oi, int c) {
  if (cellMove[c] <= 0) return false; int x = CTRL[c] - 1;
  return x >= 0 && (FRM[oi * D::NA + x] == 1 || WARM[oi * D::NA + x] == 1);
}
void tidyOccupation(); void setCtrl(int c, int ni);
void sendHomeStranded();   // armies in land they may no longer enter go back to their nearest city
// pathfinding
bool lineClear(int oi, double x0, double y0, double x1, double y1);
int nearestEnterable(int oi, double x, double y, int rmax);
bool findPath(int oi, double x0, double y0, double x1, double y1, int maxIter, std::vector<Pt>& out);
bool orderDot(Dot* d, double x, double y, int maxIter = 150000);
// simulation
void buildHash(); void nearDots(double x, double y, double r, const std::function<void(Dot*)>& fn);
void computeSupply(); void recountOcc(); void stepHour(); void daily(); void monthly();
void battlesDaily();
// recruiting
bool canRecruit(int k); bool recruit(int k, int ci); void cancelRecruit(int k, int idx);
// diplomacy
std::string canDeclareWar(int a, int b); bool declareWar(int a, int b); void joinWar(War* w, int x, int side);
void breakAlliance(int a, int b, bool silent = false); void makeAlliance(int a, int b); void makeNap(int a, int b); void cancelNap(int a, int b);
bool aiAcceptAlliance(int x, int from); bool aiAcceptNap(int x, int from);
void computeWarScores(); int warScore(int a, int b); const WSParts& wsParts(int a, int b);
double provHeldBy(int p, int a); bool reachableBy(int k, int p, const std::set<int>* extra);
std::vector<int> validTransfers(int k, const std::vector<int>& list); double provCost(int loser, int p, int gainer);
struct PeaceAcc { bool ok; int net, need, score; };
PeaceAcc peaceAcceptance(int r, int x, const std::vector<int>& xGets, const std::vector<int>& rGets);
void concludePeace(int a, int b, std::vector<int> xGets, std::vector<int> rGets);
void checkEliminations(); void afterPeace(); void popup(const Popup& p);
// economy
void initEconomy(GameState& g); void econMonthly(bool dry);
double provPop(int p); double provPopG(const GameState& g, int p); double nationPop(int k);
double statePop(int s, int k = -1); double stateJobs(int s); std::vector<int> stateCore(int s); std::vector<int> statesOf(int k);
inline bool isCityProv(int p) { return D::CITYSTATE[p] >= 0; }
int workerType(int p); double jobsIn(int p);
double armySpend(int k); double armyCost(int k); double armyEff(int k);
std::vector<double> provOccupied(); int rebelsAgainst(int k); double provMil(int p); std::pair<double, double> provNeeds(int p); int majorityCulture(int p);
void useMen(int k, double n); double soldierCount(int k);
Pop& addPopTo(GameState& g, int p, int t, int c, double n);
std::string canBuild(int k, int p, int type); bool buildFactory(int k, int p, int type); bool closeFactory(int k, int p, int type);
double provOccupiedOne(int p); double facEstimate(int type);
// rebels
void spawnRebels(const std::vector<double>& occ); void revertRebelLand(); void rebelsDaily(); void rebelConcessions();
// ai
void aiDaily(); void aiMonthly(); void aiEconomy(int k);
// saving
std::string serialize(); void deserialize(const std::string& s);
