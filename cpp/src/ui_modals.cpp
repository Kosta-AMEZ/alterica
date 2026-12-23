// Dialogs: proposals from other nations, the peace table, war and disband confirmations, the game menu,
// saving and loading, help, and the newspapers.
#include "ui.h"
#include "render_int.h"
#include "script.h"
#include "imgui_internal.h"
#include <algorithm>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>

using namespace D;
using namespace UI;

static int lastModal = MODAL_NONE;
static bool beginModal(const char* id, float w, bool paper = false) {
  bool fresh = lastModal != A.modal;
  // a dimmed sheet over everything else, so only the dialog takes clicks
  if (fresh) ImGui::SetNextWindowFocus();
  ImGui::SetNextWindowPos({0, 0}); ImGui::SetNextWindowSize({(float)A.W, (float)A.H});
  ImGui::PushStyleColor(ImGuiCol_WindowBg, v4(rgbU(20, 10, 5, paper ? 140 : 90)));
  ImGui::Begin("##dim", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove);
  ImGui::End();
  ImGui::PopStyleColor();
  if (fresh) ImGui::SetNextWindowFocus();
  ImGui::SetNextWindowSizeConstraints({w, 0}, {w, A.H * 0.86f});
  if (paper) {
    ImGui::SetNextWindowPos({A.W / 2.f, A.H / 2.f}, ImGuiCond_Always, {0.5f, 0.5f});
    ImGui::PushStyleColor(ImGuiCol_WindowBg, v4(rgbU(0xef, 0xe5, 0xcb)));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {30 * S, 22 * S});
    ImGui::Begin(id, nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings);
    ImGui::PopStyleVar(); ImGui::PopStyleColor();
    ImGuiWindow* win = ImGui::GetCurrentWindow(); ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 a = win->Pos, b{a.x + win->Size.x, a.y + win->Size.y};
    dl->AddRectFilledMultiColor(a, b, rgbU(255, 255, 255, 60), rgbU(255, 255, 255, 10), rgbU(120, 90, 40, 40), rgbU(255, 255, 255, 15));
    dl->AddRect(a, b, rgbU(0x8a, 0x73, 0x48));
  } else {
    beginPanel(id, {A.W / 2.f, A.H / 2.f}, {0, 0}, ImGuiWindowFlags_AlwaysAutoResize, {0.5f, 0.5f});
  }
  lastModal = A.modal;
  return true;
}
static void endModal() { ImGui::End(); }
static void mh(const char* s, int chipK = -1) {
  if (chipK >= 0) { chip(ccol(chipK), 15 * S); ImGui::SameLine(0, 6 * S); }
  ImGui::PushFont(fBold, 20.0f); text(BUR, "%s", s); ImGui::PopFont();
  ImVec2 p = ImGui::GetCursorScreenPos(); float w = ImGui::GetContentRegionAvail().x;
  ImGui::GetWindowDrawList()->AddLine(p, {p.x + w, p.y}, RULE, 1);
  ImGui::Dummy({w, 6 * S});
}
static void para(const std::string& s, ImU32 c = INK) { ImGui::PushFont(nullptr, 15.0f); textWrapped(c, "%s", s.c_str()); ImGui::PopFont(); ImGui::Dummy({1, 3 * S}); }
// buttons lined up on the right; returns the index pressed or -1
static int buttonsRight(const std::vector<std::pair<std::string, int>>& bs) {
  ImGui::Dummy({1, 4 * S});
  ImGui::PushFont(nullptr, 14.5f);
  float total = 0;
  for (auto& b : bs) total += ImGui::CalcTextSize(b.first.c_str()).x + 24 * S + 6 * S;
  ImGui::PopFont();
  ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.f, ImGui::GetContentRegionAvail().x - total));
  int r = -1;
  for (size_t i = 0; i < bs.size(); i++) { if (i) ImGui::SameLine(0, 6 * S); if (button(bs[i].first.c_str(), bs[i].second)) r = (int)i; }
  return r;
}
static std::string names(const std::vector<int>& ks) { std::string s; for (size_t i = 0; i < ks.size(); i++) s += (i ? ", " : "") + cname(ks[i]); return s; }
static std::string provNames(const std::vector<int>& ps) { std::string s; for (size_t i = 0; i < ps.size(); i++) s += (i ? ", " : "") + provs[ps[i]].name; return s; }

// ---------------- proposals and news from the world ----------------
static void popupModal() {
  const Popup& p = A.popup; int k = p.from, pl = G->player;
  beginModal("##popup", 480 * S);
  if (p.type == "alliance") {
    mh("Alliance proposal", k);
    para(cname(k) + " proposes a defensive alliance with us. Allies are called to arms when either is attacked.");
    int r = buttonsRight({{"Decline", B_LEATHER}, {"Accept", B_GOLD}});
    if (r == 1) makeAlliance(k, pl);
    if (r >= 0) nextPopup();
  } else if (p.type == "nap") {
    mh("Non-aggression pact", k);
    para(cname(k) + " proposes a non-aggression pact. Neither of us could declare war on the other while it lasts.");
    int r = buttonsRight({{"Decline", B_LEATHER}, {"Accept", B_GOLD}});
    if (r == 1) makeNap(k, pl);
    if (r >= 0) nextPopup();
  } else if (p.type == "cta") {
    War* w = warById(p.war);
    if (!w) { nextPopup(); endModal(); return; }
    int enemy = p.side == SIDE_DEF ? w->la : w->ld;
    mh("Call to arms", k);
    para("Our ally " + cname(k) + " calls on us to join the " + w->name + " against " + cname(enemy) + ".");
    small(MUTED, "%s", p.side == SIDE_DEF ? "Refusing will end our alliance." : "This is an offensive war; refusing has no penalty.");
    int r = buttonsRight({{"Refuse", B_LEATHER}, {"Join the war", B_RED}});
    if (r == 1) joinWar(w, pl, p.side);
    if (r == 0 && p.side == SIDE_DEF) breakAlliance(pl, k);
    if (r >= 0) nextPopup();
  } else if (p.type == "peace") {
    mh(("Peace offer from " + cname(k)).c_str(), k);
    if (!p.xGets.empty()) para("They demand: " + provNames(p.xGets));
    if (!p.rGets.empty()) para("They offer to cede: " + provNames(p.rGets));
    if (p.xGets.empty() && p.rGets.empty()) para("They offer a white peace - all occupied land is returned.");
    small(MUTED, "War score (ours vs them): %d. A peace brings a 5-year truce.", warScore(pl, k));
    int r = buttonsRight({{"Refuse", B_LEATHER}, {"Accept peace", B_GOLD}});
    if (r == 1 && warBetween(k, pl)) concludePeace(k, pl, p.xGets, p.rGets);
    if (r >= 0) nextPopup();
  } else if (p.type == "gameover") {
    mh("Our nation has fallen");
    para(cname(pl) + " has been wiped from the map.");
    int r = buttonsRight({{"Keep watching (observer)", B_LEATHER}, {"Main menu", B_GOLD}});
    if (r == 0) { G->player = -1; A.popups.clear(); A.modal = MODAL_NONE; VIEW.selDots.clear(); A.rightTab = RIGHT_DIPLOMACY; }
    if (r == 1) { A.modal = MODAL_NONE; showMainMenu(); }
  } else {
    mh(p.title.c_str());
    para(p.text);
    if (buttonsRight({{"OK", B_GOLD}}) == 0) nextPopup();
  }
  endModal();
}

// ---------------- the peace table ----------------
void openPeace(int o) {
  int pl = G->player;
  A.peace = PeaceSel(); A.peace.o = o;
  std::vector<int> held; for (int p : provsOf(o)) if (provHeldBy(p, pl) >= 0.5) held.push_back(p);
  for (int p : validTransfers(pl, held)) A.peace.xGets.insert(p);
  A.modal = MODAL_PEACE;
}
static void peaceModal() {
  int pl = G->player, o = A.peace.o;
  if (!warBetween(pl, o)) { A.modal = MODAL_NONE; return; }
  auto& ps = A.peace;
  { auto v = validTransfers(pl, std::vector<int>(ps.xGets.begin(), ps.xGets.end())); ps.xGets = std::set<int>(v.begin(), v.end()); }
  { auto v = validTransfers(o, std::vector<int>(ps.rGets.begin(), ps.rGets.end())); ps.rGets = std::set<int>(v.begin(), v.end()); }
  std::vector<int> xg(ps.xGets.begin(), ps.xGets.end()), rg(ps.rGets.begin(), ps.rGets.end());
  PeaceAcc acc = peaceAcceptance(o, pl, xg, rg);
  int ws = warScore(pl, o);
  double cost = 0; for (int p : xg) cost += provCost(o, p, pl);
  beginModal("##peace", 620 * S);
  mh(("Peace with " + cname(o)).c_str(), o);
  text(INK, "War score:"); same(); text(ws >= 0 ? POS : NEG, "%+d", ws); same(); text(INK, "\xC2\xB7 demands cost"); same(); ImGui::PushFont(fBold, 0.0f); text(INK, "%d", jsRound(cost)); ImGui::PopFont();
  same(12 * S);
  if (button("Select land we hold", B_MINI)) {
    std::vector<int> all(ps.xGets.begin(), ps.xGets.end()); for (int p : provsOf(o)) if (provHeldBy(p, pl) >= 0.5) all.push_back(p);
    auto v = validTransfers(pl, all); ps.xGets = std::set<int>(v.begin(), v.end());
  }
  same(3 * S);
  if (button("Clear", B_MINI)) { ps.xGets.clear(); ps.rGets.clear(); }
  std::vector<std::pair<int, double>> dem, ced;
  for (int p : provsOf(o)) dem.push_back({p, provHeldBy(p, pl)});
  std::stable_sort(dem.begin(), dem.end(), [](auto& a, auto& b) { return a.second != b.second ? a.second > b.second : provPop(a.first) > provPop(b.first); });
  for (int p : provsOf(pl)) { double f = provHeldBy(p, o); if (f > 0) ced.push_back({p, f}); }
  std::stable_sort(ced.begin(), ced.end(), [](auto& a, auto& b) { return a.second > b.second; });
  float colW = (ImGui::GetContentRegionAvail().x - 10 * S) / 2, colH = std::min(300 * S, A.H * 0.4f);
  ImGui::BeginChild("##pa", {colW, colH}, ImGuiChildFlags_Borders);
  sh("Demand provinces"); small(MUTED, "cost \xC2\xB7 share we hold");
  for (auto& [p, f] : dem) {
    bool on = ps.xGets.count(p) > 0, ok = on || reachableBy(pl, p, &ps.xGets);
    ImGui::PushID(p);
    ImGui::BeginDisabled(!ok);
    char lab[160]; snprintf(lab, sizeof lab, "%s", provs[p].name.c_str());
    if (ImGui::Checkbox(lab, &on)) { if (on) ps.xGets.insert(p); else ps.xGets.erase(p); }
    ImGui::EndDisabled();
    if (!ok) tip("We neither border this province nor can reach it by sea. Take a neighbouring province first.");
    same(); small(MUTED, "%d \xC2\xB7 %d%%", jsRound(provCost(o, p, pl)), jsRound(f * 100));
    ImGui::PopID();
  }
  ImGui::EndChild();
  ImGui::SameLine(0, 10 * S);
  ImGui::BeginChild("##pb", {colW, colH}, ImGuiChildFlags_Borders);
  sh("Cede provinces"); small(MUTED, "share they hold");
  if (ced.empty()) small(MUTED, "They hold none of our land.");
  for (auto& [p, f] : ced) {
    bool on = ps.rGets.count(p) > 0, ok = on || reachableBy(o, p, &ps.rGets);
    ImGui::PushID(p + 100000);
    ImGui::BeginDisabled(!ok);
    if (ImGui::Checkbox(provs[p].name.c_str(), &on)) { if (on) ps.rGets.insert(p); else ps.rGets.erase(p); }
    ImGui::EndDisabled();
    same(); small(MUTED, "%d%%", jsRound(f * 100));
    ImGui::PopID();
  }
  ImGui::EndChild();
  ImGui::Dummy({1, 4 * S});
  ImGui::PushFont(fBold, 15.0f);
  text(acc.ok ? POS : NEG, "%s", acc.ok ? "\xE2\x9C\x94 They are likely to accept." : "\xE2\x9C\x98 They will refuse these terms.");
  ImGui::PopFont(); same(); small(MUTED, "(value %d, they require %d)", acc.net, acc.need);
  small(MUTED, "You can demand a province if you border it, border another province you're taking in this treaty, or both of you have a coastline (reach by sea). Each costs war score by its share of the loser's population - cheaper if you hold most of it.");
  int r = buttonsRight({{"Cancel", B_LEATHER}, {"White peace", B_LEATHER}, {"Send offer", B_GOLD}});
  if (r == 0) A.modal = MODAL_NONE;
  if (r == 1 || r == 2) {
    std::vector<int> X = r == 1 ? std::vector<int>{} : xg, Rr = r == 1 ? std::vector<int>{} : rg;
    PeaceAcc a2 = peaceAcceptance(o, pl, X, Rr);
    A.modal = MODAL_NONE;
    if (a2.ok) { concludePeace(pl, o, X, Rr); toast(cname(o) + " accepted the peace.", "peace"); }
    else toast(cname(o) + " refused our terms.", "bad");
  }
  endModal();
}

static void warModal() {
  int pl = G->player, k = A.warTarget;
  beginModal("##war", 480 * S);
  mh(("Declare war on " + cname(k) + "?").c_str(), k);
  std::vector<int> theirs; for (int x : alliesOf(k)) if (x != pl && !isAlly(x, pl)) theirs.push_back(x);
  para(theirs.empty() ? "They have no allies to call." : "Their allies " + names(theirs) + " will likely join the war.");
  if (!alliesOf(pl).empty()) para("Our allies (" + names(alliesOf(pl)) + ") will be called to arms.");
  small(MUTED, "Other nations will think less of us. Their armies: %d \xC2\xB7 ours: %d", dotCount(k), dotCount(pl));
  int r = buttonsRight({{"Cancel", B_LEATHER}, {"Declare war", B_RED}});
  if (r == 0) A.modal = MODAL_NONE;
  if (r == 1) { A.modal = MODAL_NONE; declareWar(pl, k); }
  endModal();
}
static void disbandModal() {
  int n = (int)VIEW.selDots.size();
  beginModal("##disband", 420 * S);
  mh(("Disband " + std::to_string(n) + (n > 1 ? " armies?" : " army?")).c_str());
  para("They will be gone for good, saving their upkeep.");
  int r = buttonsRight({{"Cancel", B_LEATHER}, {"Disband", B_RED}});
  if (r == 0) A.modal = MODAL_NONE;
  if (r == 1) {
    std::vector<Dot*> kill; for (auto& d : G->dots) if (VIEW.selDots.count(d->id) && d->oi == G->player) kill.push_back(d.get());
    for (Dot* d : kill) removeDot(d);
    VIEW.selDots.clear(); A.modal = MODAL_NONE;
  }
  endModal();
}

// ---------------- game menu, help, saving ----------------
static void menuModal() {
  beginModal("##menu", 360 * S);
  mh("Menu");
  float w = ImGui::GetContentRegionAvail().x;
  if (button("Resume", B_LEATHER, true, nullptr, w)) A.modal = MODAL_NONE;
  if (button("Save game", B_LEATHER, G != nullptr, nullptr, w)) A.modal = MODAL_SAVE;
  if (button("Load game", B_LEATHER, true, nullptr, w)) A.modal = MODAL_LOAD;
  if (button("How to play", B_LEATHER, true, nullptr, w)) A.modal = MODAL_HELP;
  if (button(A.fullscreen ? "Leave full screen (F11)" : "Full screen (F11)", B_LEATHER, true, nullptr, w)) { A.fullscreen = !A.fullscreen; ToggleBorderlessWindowed(); saveSettings(); }
  if (button("Quit to main menu", B_RED, true, nullptr, w)) { A.modal = MODAL_NONE; showMainMenu(); }
  if (button("Quit to desktop", B_RED, true, nullptr, w)) A.quit = true;
  endModal();
}
static void helpModal() {
  beginModal("##help", 640 * S);
  mh("How to play");
  ImGui::BeginChild("##helpc", {0, std::min(520 * S, A.H * 0.65f)});
  auto P = [](const char* head, const std::string& body) {
    ImGui::PushFont(fBold, 15.0f); text(BUR, "%s", head); ImGui::PopFont();
    ImGui::PushFont(nullptr, 14.5f); textWrapped(INK, "%s", body.c_str()); ImGui::PopFont(); ImGui::Dummy({1, 4 * S});
  };
  P("Time", "Space pauses; keys 1-5 set speed. Popups pause the game. F11 switches full screen.");
  P("Map", "Drag to pan (or WASD / arrow keys), mouse wheel to zoom. Pick a map mode with the icons in the bottom-right corner: Political, Terrain, Diplomatic, States, Population, Culture, Unrest or Resources. Hover over a province to see details for the current map mode. The record beside them opens the music menu, and the newspaper icon sets the newspapers.");
  P("Armies", "Each dot is an army. Click one to select it, Shift-click to add, Shift-drag a box to select many (Ctrl+A selects all). Right-click to move; right-drag to spread the selected armies along a line. Armies may only enter their own land, enemy land in a war, and the land of nations fighting beside them; neutral nations and allies at peace stay closed to them.");
  P("Territory", "In war, armies paint the enemy land they walk over. Land cut off from its owner's cities collapses to the surrounding enemy.");
  P("Combat", "Armies fight when they touch. The pie shows health. Several armies ganging up on one win fast. Forests, hills and mountains help the defender; attacking out of a river is weak; armies near their own cities defend better.");
  P("Supply", "Armies heal slowly inside friendly territory (fastest while standing still). Armies cut off from all your cities slowly starve. Pull hurt armies back and swap in fresh ones.");
  P("Mountains", "Dark rocky cores are impassable; the slopes around them are slow and good for defence. Wilderness and sea cannot be crossed.");
  P("Population", "Every province holds people of five kinds: farmers and labourers work the land and mines, craftsmen staff factories, soldiers fill your armies and clergy keep the peace. Each group has a culture: your own people are fully loyal, foreign peoples pay less tax and are quicker to anger, but slowly assimilate (faster with well-funded clergy).");
  P("Economy", "Each province produces one raw good, sold on a shared world market where prices follow supply and demand. Every city heads a state of the provinces around it (thicker borders on the map). Factories can only be built in cities, and the craftsmen of the whole state work them; they turn raw goods into lumber, clothes, steel and arms. Peace deals still trade single provinces. People spend their wages on life needs (food), everyday needs (clothes, lumber) and luxuries. Your gold comes from taxes, tariffs and factory profits; armies cost upkeep plus arms and clothes at market prices. The Production, Budget, Trade and Population buttons in the top bar open the nation ledgers.");
  P("Unrest", "Hungry, over-taxed, occupied or foreign people grow militant. When enough of a province is militant, rebel armies (grey) rise and march on your cities. If they take your capital you are forced to give in. Unhappy people also migrate, at home or abroad, keeping their culture.");
  P("Manpower", "Your soldier population is your manpower: every army takes 1,000 of them, healing uses more, and men killed in battle are gone for good. Soldiers are drawn from your own people up to " + std::to_string(jsRound(def.soldierShare * 100)) + "% of them, counting the men already in the field.");
  P("Diplomacy & peace", "Alliances, non-aggression pacts and wars work as before. At the peace table you may demand any enemy province; each costs war score. War score builds up day by day: occupied land and held cities add points every day (capitals most), liberated cities take back the points their capture earned, and destroyed armies add points at once.");
  P("Modding", "Everything the game knows about the world lives in the data folder next to the game: nations, terrain, goods, factories and the rules in data/common, the map in data/map. They are plain text files you can edit.");
  ImGui::EndChild();
  if (buttonsRight({{"Back", B_GOLD}}) == 0) A.modal = A.inMenu ? MODAL_NONE : MODAL_MENU;
  endModal();
}

static std::string slotPath(int i, const char* ext) { return userPath("saves/slot" + std::to_string(i + 1) + ext); }
static std::string slotMeta(int i) {
  std::ifstream f(slotPath(i, ".meta")); if (!f) return "";
  std::string s; std::getline(f, s); return s;
}
static void doSave(int i) {
  try {
    std::filesystem::create_directories(userPath("saves"));
    { std::ofstream f(slotPath(i, ".txt"), std::ios::binary); if (!f) throw std::runtime_error("cannot write the saves folder"); f << serialize(); }
    std::time_t t = std::time(nullptr); char when[64]; std::strftime(when, sizeof when, "%Y-%m-%d %H:%M", std::localtime(&t));
    std::ofstream m(slotPath(i, ".meta")); m << (G->player >= 0 ? cname(G->player) : "Observer") << " \xC2\xB7 " << dateStr(G->hour, true) << " \xC2\xB7 saved " << when << "\n";
    A.modal = MODAL_NONE; toast("Game saved to slot " + std::to_string(i + 1) + ".");
  } catch (const std::exception& e) { toast(std::string("Could not save: ") + e.what(), "bad"); }
}
static void doLoad(int i) {
  std::ifstream f(slotPath(i, ".txt"), std::ios::binary); if (!f) { toast("That slot is empty.", "bad"); return; }
  std::stringstream ss; ss << f.rdbuf();
  A.modal = MODAL_NONE;
  loadFromString(ss.str());
}
static void saveLoadModal(bool save) {
  beginModal("##saveload", 520 * S);
  mh(save ? "Save game" : "Load game");
  for (int i = 0; i < 5; i++) {
    ImGui::PushID(i);
    std::string meta = slotMeta(i);
    ImVec2 p = ImGui::GetCursorScreenPos(); float w = ImGui::GetContentRegionAvail().x, h = 44 * S;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, {p.x + w, p.y + h}, rgbU(255, 250, 235, 90)); dl->AddRect(p, {p.x + w, p.y + h}, RULE);
    ImGui::SetCursorScreenPos({p.x + 8 * S, p.y + 4 * S});
    ImGui::BeginGroup();
    ImGui::PushFont(fBold, 0.0f); text(INK, "Slot %d", i + 1); ImGui::PopFont();
    small(MUTED, "%s", meta.empty() ? "Empty" : meta.c_str());
    ImGui::EndGroup();
    ImGui::SetCursorScreenPos({p.x + w - 80 * S, p.y + 9 * S});
    if (save) { if (button("Save", B_GOLD, true, nullptr, 70 * S)) doSave(i); }
    else if (button("Load", B_GOLD, !meta.empty() || FileExists(slotPath(i, ".txt").c_str()), nullptr, 70 * S)) doLoad(i);
    ImGui::SetCursorScreenPos({p.x, p.y + h + 5 * S});
    ImGui::PopID();
  }
  ImGui::Dummy({1, 2 * S});
  if (save) { if (button("Copy save to clipboard", B_LEATHER)) { SetClipboardText(serialize().c_str()); toast("Save copied - paste it anywhere to keep it."); } }
  else if (button("Load from clipboard", B_LEATHER)) {
    const char* c = GetClipboardText();
    if (c && std::string(c).find("rebels_active") != std::string::npos) { A.modal = MODAL_NONE; loadFromString(c); }
    else toast("The clipboard does not hold an Alterica save.", "bad");
  }
  small(MUTED, "Saves are kept in the saves folder next to the game.");
  if (buttonsRight({{"Back", B_LEATHER}}) == 0) A.modal = A.inMenu ? MODAL_NONE : MODAL_MENU;
  endModal();
}

// ---------------- newspapers ----------------
static const char* PRICES[] = {"One Penny", "Two Pence", "Price: One Groat", "Half a Kreuzer", "Three Farthings"};
static std::string pickT(const std::vector<std::string>& v, long long seed) { return v[(size_t)(std::llabs(seed) % (long long)v.size())]; }
static std::string capName(int k) { return provs[G->c[k].capital].name; }
static std::string joinList(const std::vector<std::string>& a) {
  if (a.size() <= 1) return a.empty() ? "" : a[0];
  std::string s; for (size_t i = 0; i + 1 < a.size(); i++) s += (i ? ", " : "") + a[i];
  return s + " and " + a.back();
}
bool newsInvolves(const News& n, int k) {
  if (k < 0) return true;
  if (n.a == k || n.b == k || n.k == k || n.by == k || n.of == k) return true;
  if (n.war >= 0) if (War* w = warById(n.war)) return sideOf(*w, k) != SIDE_NONE;
  return false;
}
struct NewsText { std::string head, sub; std::vector<std::string> body; std::vector<int> focus; };
static NewsText newsContent(const News& n) {
  NewsText t;
  int key = n.a >= 0 ? n.a : n.k >= 0 ? n.k : n.by >= 0 ? n.by : -1;
  long long s = (long long)n.h + (key >= 0 ? (long long)countries[key].key.size() * 7 : 0);
  auto nm = [](int k) { return cname(k); };
  if (n.kind == NEWS_WAR) {
    War* w = warById(n.war);
    std::vector<int> att = w ? w->att : std::vector<int>{n.a}, def_ = w ? w->def : std::vector<int>{n.b};
    std::string Aa = nm(n.a), B = nm(n.b);
    t.head = pickT({"War! " + Aa + " marches on " + B, Aa + " declares war upon " + B, "Guns speak: " + Aa + " and " + B + " at war", "The drums of war: " + Aa + " strikes " + B}, s);
    std::vector<std::string> aAll, dAll; for (int k : att) if (k != n.a) aAll.push_back(nm(k)); for (int k : def_) if (k != n.b) dAll.push_back(nm(k));
    t.sub = !dAll.empty() ? joinList(dAll) + (dAll.size() > 1 ? " rally" : " rallies") + " to the defence of " + B : pickT({B + " stands alone", "No ally answers " + B + "'s call"}, s);
    if (!aAll.empty()) t.sub += " \xC2\xB7 " + joinList(aAll) + (aAll.size() > 1 ? " join " : " joins ") + Aa;
    int da = 0, db = 0; for (int k : att) da += dotCount(k); for (int k : def_) db += dotCount(k);
    t.body.push_back("In a proclamation read before the assembled court at " + capName(n.a) + ", the crown of " + Aa + " has declared war upon " + B + ". Couriers report columns already moving toward the frontier.");
    t.body.push_back("By our correspondents' reckoning " + Aa + " and its allies muster some " + std::to_string(da) + " armies against the " + std::to_string(db) + " that " + B + "'s side can put in the field." +
                     (da > db * 1.4 ? " Military men in the capital's coffee houses give " + B + " little hope." : db > da * 1.4 ? " Many wonder at the boldness, or the folly, of " + Aa + "'s ministers." : std::string(" The contest is thought to be an even one.")));
    t.body.push_back(pickT({"Bread prices in " + capName(n.b) + " rose sharply at the news, and the reserve regiments have been called to the colours.", "Crowds gathered outside the ministry in " + capName(n.b) + " late into the night awaiting further despatches.", "Merchants along the border are said to be loading their wagons and making for the interior."}, s + 3));
    t.focus = att; t.focus.insert(t.focus.end(), def_.begin(), def_.end());
  } else if (n.kind == NEWS_PEACE) {
    std::string Aa = nm(n.a), B = nm(n.b);
    t.head = pickT({"Peace at last between " + Aa + " and " + B, Aa + " and " + B + " sign treaty", "The guns fall silent"}, s);
    std::vector<std::string> gA, gB; for (int p : n.xGets) gA.push_back(provs[p].name); for (int p : n.rGets) gB.push_back(provs[p].name);
    t.sub = !gA.empty() ? B + " cedes " + (gA.size() > 4 ? std::to_string(gA.size()) + " provinces" : joinList(gA)) + " to " + Aa
          : !gB.empty() ? Aa + " cedes " + (gB.size() > 4 ? std::to_string(gB.size()) + " provinces" : joinList(gB)) + " to " + B : "A white peace: the old borders are restored";
    t.body.push_back("After " + std::to_string(n.months) + " month" + (n.months == 1 ? "" : "s") + " of fighting, plenipotentiaries of " + Aa + " and " + B + " have set their seals to a treaty ending the " + n.warName + ".");
    if (!gA.empty()) t.body.push_back("Under its terms " + B + " surrenders " + (gA.size() > 6 ? std::to_string(gA.size()) + " provinces, among them " + joinList(std::vector<std::string>(gA.begin(), gA.begin() + 4)) : joinList(gA)) + ". The mood in " + capName(n.b) + " is described as sombre.");
    if (!gB.empty()) t.body.push_back(Aa + " in turn gives up " + (gB.size() > 6 ? std::to_string(gB.size()) + " provinces" : joinList(gB)) + ".");
    if (gA.empty() && gB.empty()) t.body.push_back("Neither side gains an acre for its trouble, and the soldiers of both nations are marching home.");
    t.body.push_back("A truce of five years is to be observed. " + pickT({"Church bells were rung across both realms.", "Veterans are expected home before the harvest.", "Few believe the quiet will last."}, s + 1));
    t.focus = {n.a, n.b};
  } else if (n.kind == NEWS_CAPITAL) {
    std::string Aa = nm(n.by), B = nm(n.of);
    t.head = pickT({n.city + " falls!", Aa + "'s troops enter " + n.city, "The capital is taken"}, s);
    t.sub = B + "'s capital in the hands of " + Aa;
    t.body.push_back("Despatches confirm that soldiers of " + Aa + " have entered " + n.city + ", the seat of " + B + "'s government, after hard fighting in its outskirts.");
    t.body.push_back(pickT({"The royal household is understood to have fled before the enemy arrived.", "The ministers of " + B + " are said to be reconvening in the provinces.", "Looting was reported in the lower town."}, s + 2));
    t.body.push_back("Whether " + B + " can fight on without its capital is now the question on every lip.");
    t.focus = {n.by, n.of};
  } else if (n.kind == NEWS_REVOLT) {
    std::string K = nm(n.k), P = provs[n.p].name; int more = (int)std::max<size_t>(1, n.ps.size()) - 1;
    t.head = more ? pickT({"Revolt spreads across " + K + "!", K + " in flames", "Uprisings in " + std::to_string(more + 1) + " provinces"}, s) : pickT({"Revolt in " + P + "!", P + " rises against " + K, "Barricades in " + P}, s);
    std::vector<std::string> pn; for (size_t i = 0; i < n.ps.size() && i < 4; i++) pn.push_back(provs[n.ps[i]].name);
    t.sub = std::to_string(n.n) + " rebel band" + (n.n > 1 ? "s take" : " takes") + " the field against the government of " + K + (more ? " in " + joinList(pn) : "");
    t.body.push_back("Hunger, taxes and long-nursed grievances have boiled over in " + P + ", where armed crowds have driven out the officials of " + K + " and proclaimed their own committees.");
    t.body.push_back(pickT({"The rebels are said to be marching on the nearest garrison town.", "Troops loyal to the crown have been ordered to restore order at any cost.", "Pamphlets demanding lower taxes and cheaper bread are circulating in " + capName(n.k) + "."}, s + 3));
    t.focus = {n.k};
  } else if (n.kind == NEWS_CONCEDE) {
    std::string K = nm(n.k);
    t.head = pickT({K + " bows to the rebels", "Government of " + K + " gives way", "Victory for the barricades"}, s);
    t.sub = "Taxes slashed as rebels hold " + capName(n.k);
    t.body.push_back("With rebel bands in control of " + capName(n.k) + ", the ministers of " + K + " have accepted the insurgents' demands: lower taxes and an amnesty.");
    t.body.push_back("The treasury, it is whispered, has been all but emptied to pay the rebel leaders to lay down their arms.");
    t.focus = {n.k};
  } else if (n.kind == NEWS_FALL) {
    std::string K = nm(n.k);
    t.head = pickT({K + " is no more", "The end of " + K, K + " wiped from the map"}, s);
    t.sub = n.by >= 0 ? "Its last lands pass to " + nm(n.by) : "Its last lands are divided among the victors";
    t.body.push_back("With the signing of the final treaty, the realm of " + K + " has ceased to exist as an independent nation.");
    t.body.push_back("Its flag has been lowered for the last time. Historians will long argue over what might have saved it.");
    t.focus = {n.k}; if (n.by >= 0) t.focus.push_back(n.by);
  }
  return t;
}
std::string newsHeadline(const News& n) { return newsContent(n).head; }
static double g_newsBox[4];
static std::string upper(std::string s) { for (auto& c : s) c = (char)toupper((unsigned char)c); return s; }

void showNews(const News& n) {
  NewsText c = newsContent(n);
  if (c.head.empty()) return;
  A.newsShown = n;
  if (A.newsMapOk) { UnloadTexture(A.newsMap); A.newsMapOk = false; }
  // a sepia engraving of the region involved
  double x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
  for (int p = 0; p < NP; p++) if (std::find(c.focus.begin(), c.focus.end(), G->owner[p]) != c.focus.end()) {
    x0 = std::min(x0, (double)provs[p].bbox[0]); y0 = std::min(y0, (double)provs[p].bbox[1]); x1 = std::max(x1, (double)provs[p].bbox[2]); y1 = std::max(y1, (double)provs[p].bbox[3]);
  }
  if (x0 < 1e9) {
    double pad = 20; x0 -= pad; y0 -= pad; x1 += pad; y1 += pad;
    double w = x1 - x0, h = y1 - y0, ar = 280.0 / 190;
    if (w / h > ar) { double nh = w / ar; y0 -= (nh - h) / 2; h = nh; } else { double nw = h * ar; x0 -= (nw - w) / 2; w = nw; }
    int OW = 560, OH = 380;
    Image im = GenImageColor(OW, OH, BLANK); unsigned char* px = (unsigned char*)im.data;
    const std::vector<uint8_t>& M = R::MAPPX;
    for (int y = 0; y < OH; y++) for (int x = 0; x < OW; x++) {
      int mx = clampv((int)(x0 + (x + 0.5) * w / OW), 0, MW - 1), my = clampv((int)(y0 + (y + 0.5) * h / OH), 0, MH - 1);
      const uint8_t* s0 = &M[((size_t)my * MW + mx) * 4];
      double r = s0[0], g = s0[1], b = s0[2];
      int cl = cellOf(mx, my), cx = CTRL[cl] - 1, pv = cellProv[cl];
      if (pv >= 0 && cx >= 0 && cx != OWNI[pv]) { RGB oc = ccol(cx); double a = 105 / 255.0; r = r * (1 - a) + oc.r * a; g = g * (1 - a) + oc.g * a; b = b * (1 - a) + oc.b * a; }
      double l = (r * 0.3 + g * 0.59 + b * 0.11) / 255;
      l = clampv((l - 0.5) * 1.25 + 0.5, 0.0, 1.0) * 0.95;
      unsigned char* o = &px[((size_t)y * OW + x) * 4];
      o[0] = (unsigned char)(30 + l * 205); o[1] = (unsigned char)(22 + l * 190); o[2] = (unsigned char)(10 + l * 150); o[3] = 255;
    }
    A.newsMap = LoadTextureFromImage(im); UnloadImage(im);
    GenTextureMipmaps(&A.newsMap); SetTextureFilter(A.newsMap, TEXTURE_FILTER_TRILINEAR);
    A.newsMapOk = true;
    g_newsBox[0] = x0; g_newsBox[1] = y0; g_newsBox[2] = w; g_newsBox[3] = h;
  }
  A.modal = MODAL_NEWS;
}

static void newsModal() {
  const News& n = A.newsShown;
  NewsText c = newsContent(n);
  ImU32 ink = rgbU(0x1f, 0x17, 0x0c), rule = rgbU(0x2a, 0x1f, 0x10);
  beginModal("##news", 680 * S, true);
  int pk = G->player >= 0 && G->c[G->player].alive ? G->player : -1;
  std::string paper = pk >= 0 ? countries[pk].paper : "The World Gazette";
  CivilDate d = dateOf(n.h);
  static const char* WD[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
  float W = ImGui::GetContentRegionAvail().x;
  ImDrawList* dl = ImGui::GetWindowDrawList();
  auto centred = [&](ImFont* f, float size, ImU32 col, const std::string& s, float wrap = 0) {
    ImGui::PushFont(f, size);
    if (wrap > 0) {
      // centre each wrapped line
      std::vector<std::string> lines; std::string cur, word; std::istringstream is(s);
      while (is >> word) { std::string t = cur.empty() ? word : cur + " " + word; if (ImGui::CalcTextSize(t.c_str()).x > wrap && !cur.empty()) { lines.push_back(cur); cur = word; } else cur = t; }
      if (!cur.empty()) lines.push_back(cur);
      for (auto& l : lines) { float tw = ImGui::CalcTextSize(l.c_str()).x; ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (W - tw) / 2); text(col, "%s", l.c_str()); }
    } else { float tw = ImGui::CalcTextSize(s.c_str()).x; ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (W - tw) / 2); text(col, "%s", s.c_str()); }
    ImGui::PopFont();
  };
  auto hline = [&](float thick, bool dbl) {
    ImVec2 p = ImGui::GetCursorScreenPos();
    dl->AddLine(p, {p.x + W, p.y}, rule, thick);
    if (dbl) dl->AddLine({p.x, p.y + 3 * S}, {p.x + W, p.y + 3 * S}, rule, thick);
    ImGui::Dummy({W, (dbl ? 5 : 2) * S});
  };
  ImGui::PushFont(nullptr, 12.0f);
  char vol[64]; snprintf(vol, sizeof vol, "VOL. %d \xC2\xB7 NO. %d", d.y - 1879, (int)std::floor(n.h / 24) + 1);
  text(ink, "%s", vol); ImGui::SameLine(W - ImGui::CalcTextSize(upper(PRICES[(int)std::fmod(n.h, 5)]).c_str()).x + ImGui::GetStyle().WindowPadding.x - ImGui::GetStyle().WindowPadding.x);
  text(ink, "%s", upper(PRICES[(int)std::fmod(n.h, 5)]).c_str());
  ImGui::PopFont();
  hline(1, false);
  centred(fCinzel, 40.0f, ink, paper);
  hline(1, true);
  centred(fItalic, 13.0f, ink, std::string(WD[d.wd]) + ", " + dateStr(n.h));
  hline(1, true);
  ImGui::Dummy({1, 4 * S});
  centred(fBold, 29.0f, ink, upper(c.head), W);
  centred(fItalic, 16.0f, ink, c.sub, W);
  hline(1, false);
  ImGui::Dummy({1, 4 * S});
  // two columns: first paragraph and the map on the left, the rest on the right
  float colW = (W - 22 * S) / 2;
  ImVec2 top = ImGui::GetCursorScreenPos();
  ImGui::BeginGroup();
  ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + colW);
  ImGui::PushFont(nullptr, 14.5f);
  if (!c.body.empty()) {
    // a large first letter
    std::string b0 = c.body[0];
    ImGui::PushFont(fBold, 36.0f); text(ink, "%c", b0[0]); ImGui::PopFont();
    ImGui::SameLine(0, 3 * S); ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 6 * S);
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + colW - ImGui::GetItemRectSize().x - 3 * S);
    textWrapped(ink, "%s", b0.substr(1).c_str());
    ImGui::PopTextWrapPos();
  }
  ImGui::Dummy({1, 4 * S});
  if (A.newsMapOk) {
    float mh = colW * 190 / 280;
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::Image(ImTextureID(A.newsMap.id), {colW, mh});
    dl->AddRect(p, {p.x + colW, p.y + mh}, rule);
    ImGui::PushFont(fBold, 12.0f);
    std::set<int> fs(c.focus.begin(), c.focus.end());
    for (int k : fs) {
      if (!G->c[k].alive) continue; int cp = G->c[k].capital;
      float qx = p.x + (float)((provs[cp].cx - g_newsBox[0]) / g_newsBox[2] * colW), qy = p.y + (float)((provs[cp].cy - g_newsBox[1]) / g_newsBox[3] * mh);
      std::string lab = "\xE2\x98\x85 " + upper(cname(k)); ImVec2 ts = ImGui::CalcTextSize(lab.c_str());
      if (qx > p.x && qx < p.x + colW && qy > p.y && qy < p.y + mh) dl->AddText({qx - ts.x / 2, qy - ts.y / 2}, rgbU(0x20, 0x16, 0x0a), lab.c_str());
    }
    ImGui::PopFont();
  }
  ImGui::PopFont();
  ImGui::PopTextWrapPos();
  ImGui::EndGroup();
  float leftBottom = ImGui::GetItemRectMax().y;
  ImGui::SetCursorScreenPos({top.x + colW + 22 * S, top.y});
  ImGui::BeginGroup();
  ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + colW);
  ImGui::PushFont(nullptr, 14.5f);
  for (size_t i = 1; i < c.body.size(); i++) { textWrapped(ink, "%s", c.body[i].c_str()); ImGui::Dummy({1, 6 * S}); }
  ImGui::PopFont();
  ImGui::PopTextWrapPos();
  ImGui::EndGroup();
  float rightBottom = ImGui::GetItemRectMax().y;
  dl->AddLine({top.x + colW + 11 * S, top.y}, {top.x + colW + 11 * S, std::max(leftBottom, rightBottom)}, rgbU(0x9c, 0x87, 0x5e));
  ImGui::SetCursorScreenPos({top.x, std::max(leftBottom, rightBottom) + 8 * S});
  hline(1, false);
  ImGui::PushFont(nullptr, 13.0f);
  text(ink, "Newspapers:"); same();
  const char* opts[] = {"All editions", "Only about my nation", "Off"};
  ImGui::SetNextItemWidth(190 * S);
  int m = A.newsMode;
  ImGui::PushStyleColor(ImGuiCol_FrameBg, v4(rgbU(0xef, 0xe5, 0xcb))); ImGui::PushStyleColor(ImGuiCol_Border, v4(rule));
  if (ImGui::Combo("##nm", &m, opts, 3)) setNewsMode(m);
  ImGui::PopStyleColor(2);
  ImGui::PopFont();
  ImGui::SameLine(W - 90 * S + ImGui::GetStyle().WindowPadding.x);
  if (button("Continue", B_LEATHER, true, nullptr, 90 * S)) closeModal();
  endModal();
}

void drawModals() {
  if (A.modal == MODAL_NONE) { lastModal = MODAL_NONE; return; }
  if (!G && A.modal != MODAL_LOAD && A.modal != MODAL_HELP) { A.modal = MODAL_NONE; return; }
  switch (A.modal) {
    case MODAL_POPUP: popupModal(); break;
    case MODAL_PEACE: peaceModal(); break;
    case MODAL_WAR: warModal(); break;
    case MODAL_DISBAND: disbandModal(); break;
    case MODAL_MENU: menuModal(); break;
    case MODAL_HELP: helpModal(); break;
    case MODAL_SAVE: saveLoadModal(true); break;
    case MODAL_LOAD: saveLoadModal(false); break;
    case MODAL_NEWS: newsModal(); break;
    default: A.modal = MODAL_NONE;
  }
}
