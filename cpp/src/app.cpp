// The game window: start-up, the main loop, map input, the title screen and actions shared by every screen.
#include "app.h"
#include "ui.h"
#include "mapfield.h"
#include "script.h"
#include "rlImGui.h"
#include "imgui_internal.h"
#include <algorithm>
#include <cstdio>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <cstdlib>

using namespace D;
using namespace UI;

AppState A;
bool modalOpen() { return A.modal != MODAL_NONE; }
int meOrViewer() { return G && G->player >= 0 ? G->player : VIEW.viewer; }

// ---------------- settings ----------------
extern bool g_musOn; extern double g_musVol; extern std::vector<bool> g_musEnabled;
static float g_uiScaleSetting = 0;   // 0 = automatic
void saveSettings() {
  ScriptNode r;
  r.add("music", g_musOn ? "yes" : "no");
  r.add("volume", fmtNum(g_musVol));
  ScriptNode& en = r.addBlock("tracks");
  for (bool b : g_musEnabled) en.push(b ? "1" : "0");
  r.add("newspapers", A.newsMode == NEWS_ALL ? "all" : A.newsMode == NEWS_MINE ? "mine" : "off");
  r.add("fullscreen", A.fullscreen ? "yes" : "no");
  r.add("chronicle", A.logCollapsed ? "folded" : "open");
  if (g_uiScaleSetting > 0) r.add("ui_scale", fmtNum(g_uiScaleSetting));
  std::ofstream f(userPath("settings.txt")); f << "# Alterica settings\n" << writeScript(r);
}
static void loadSettings() {
  if (!FileExists(userPath("settings.txt").c_str())) return;
  ScriptNode r = loadScript(userPath("settings.txt"));
  g_musOn = r.str("music", "yes") != "no";
  g_musVol = clampv(r.num("volume", 0.45), 0.0, 1.0);
  if (auto* t = r.find("tracks")) { auto w = t->words(); for (size_t i = 0; i < w.size() && i < g_musEnabled.size(); i++) g_musEnabled[i] = w[i] != "0"; }
  std::string n = r.str("newspapers", "all"); A.newsMode = n == "off" ? NEWS_OFF : n == "mine" ? NEWS_MINE : NEWS_ALL;
  A.fullscreen = r.str("fullscreen", "no") == "yes";
  A.logCollapsed = r.str("chronicle", "open") == "folded";
  g_uiScaleSetting = (float)r.num("ui_scale", 0);
}

// ---------------- shared actions ----------------
void toast(const std::string& text, const std::string& type) {
  A.toasts.push_back({text, type, A.now});
  while (A.toasts.size() > 5) A.toasts.pop_front();
}
static uint32_t freshSeed() { return (uint32_t)std::chrono::steady_clock::now().time_since_epoch().count() | 1u; }
static void provBox(int k, double* box, double pad) {
  box[0] = box[1] = 1e9; box[2] = box[3] = -1e9;
  for (int p = 0; p < NP; p++) if ((G ? G->owner[p] : provs[p].owner) == k) {
    box[0] = std::min(box[0], (double)provs[p].bbox[0]); box[1] = std::min(box[1], (double)provs[p].bbox[1]);
    box[2] = std::max(box[2], (double)provs[p].bbox[2]); box[3] = std::max(box[3], (double)provs[p].bbox[3]);
  }
  box[0] -= pad; box[1] -= pad; box[2] += pad; box[3] += pad;
}
static void afterGameLoaded() {
  A.inMenu = false; VIEW.menu = false; A.paused = true; VIEW.hi = -1; VIEW.sel = -1; VIEW.selDots.clear(); VIEW.viewer = -1;
  A.nw = NwState(); for (size_t t = 0; t < popTypes.size(); t++) A.nw.types.insert((int)t);
  A.popups.clear(); A.newsQueue.clear(); A.warOpen = -1; A.modal = MODAL_NONE;
  buildHash(); computeSupply();
  R::markAll(); markAllDirty();
}
void startGame(int player) {
  newGame(player, freshSeed());
  afterGameLoaded();
  aiDaily();
  if (player >= 0) { double box[4]; provBox(player, box, 150); R::fitView(A.W, A.H, box); A.leftKind = LEFT_COUNTRY; A.leftK = player; }
  else { R::fitView(A.W, A.H); A.leftKind = LEFT_NONE; }
  A.rightTab = player >= 0 ? RIGHT_MILITARY : RIGHT_DIPLOMACY;
  toast(player >= 0 ? "You lead " + cname(player) + ". The game is paused - press Space or \xE2\x96\xB6 to begin." : "Observer mode. Press Space or \xE2\x96\xB6 to begin.");
}
void showMainMenu() {
  A.inMenu = true; A.menuScreen = 0; VIEW.menu = true; G.reset(); VIEW.hi = -1; VIEW.sel = -1; VIEW.selDots.clear(); VIEW.viewer = -1;
  A.modal = MODAL_NONE; A.popups.clear(); A.newsQueue.clear(); A.leftKind = LEFT_NONE; A.rightTab = RIGHT_NONE; A.nw.tab = NW_NONE; A.warOpen = -1;
  initGrid(); R::markAll(); R::fitView(A.W, A.H);
}
void loadFromString(const std::string& s) {
  try {
    deserialize(s);
    afterGameLoaded();
    A.leftKind = G->player >= 0 ? LEFT_COUNTRY : LEFT_NONE; A.leftK = G->player;
    A.rightTab = G->player >= 0 ? RIGHT_MILITARY : RIGHT_DIPLOMACY;
    R::fitView(A.W, A.H);
    toast("Game loaded - paused.");
  } catch (const std::exception& e) {
    toast(std::string("Load failed: ") + e.what(), "bad");
    if (!G) showMainMenu();
  }
}
void gotoProv(int p) {
  VIEW.z = std::max(VIEW.z, 1.2 * S); VIEW.x = provs[p].cx - A.W / 2.0 / VIEW.z; VIEW.y = provs[p].cy - A.H / 2.0 / VIEW.z; R::clampView(A.W, A.H);
  VIEW.sel = p; A.leftKind = LEFT_PROV; A.leftP = p;
}
void gotoCity(int ci) {
  VIEW.z = std::max(VIEW.z, 1.2 * S); VIEW.x = cities[ci].x - A.W / 2.0 / VIEW.z; VIEW.y = cities[ci].y - A.H / 2.0 / VIEW.z; R::clampView(A.W, A.H);
}
void openCountry(int k) { if (!G) return; A.leftKind = LEFT_COUNTRY; A.leftK = k; }
void setMode(int m) { VIEW.mode = m; R::markAll(); }
void closeModal() {
  if (A.modal == MODAL_NEWS && A.newsMapOk) { UnloadTexture(A.newsMap); A.newsMapOk = false; }
  A.modal = MODAL_NONE;
  if (!A.popups.empty() && G && G->player >= 0) nextPopup();
}
void nextPopup() {
  if (A.popups.empty()) { A.modal = MODAL_NONE; return; }
  A.popup = A.popups.front(); A.popups.pop_front();
  const Popup& p = A.popup;
  if (p.type == "cta" && !warById(p.war)) return nextPopup();
  if (p.type == "peace" && !warBetween(p.from, G->player)) return nextPopup();
  A.modal = MODAL_POPUP;
}
void setNewsMode(int m) { A.newsMode = m; if (m == NEWS_OFF) A.newsQueue.clear(); saveSettings(); }

// ---------------- hooks from the simulation ----------------
static void installHooks() {
  onLog = [](const LogEntry& e) {
    if (A.inMenu || !G) return;
    int me = G->player;
    bool mine = me >= 0 && std::find(e.keys.begin(), e.keys.end(), me) != e.keys.end();
    if (e.type == "cap") { if (mine) toast(e.text, "war"); return; }
    if ((e.type == "war" || e.type == "peace") && (e.text.find("declared war") != std::string::npos || e.text.find("ceased") != std::string::npos || e.type == "peace" || mine)) toast(e.text, e.type);
  };
  onPopup = [](const Popup& p) {
    if (!G || G->player < 0) return;
    A.popups.push_back(p);
    if (!modalOpen()) nextPopup();
  };
  onChange = [](const std::string& kind, Dot* d) {
    if (kind == "diplo") { R::markFronts(); if (VIEW.mode == MODE_DIPLOMATIC) R::markAll(); }
    if (kind == "dot" && d) VIEW.selDots.erase(d->id);
  };
  onNews = [](const News& n) {
    if (A.inMenu || !G) return;
    int me = meOrViewer();
    std::string head = newsHeadline(n);
    if (!head.empty()) {
      G->newsArch.push_back({n, head, me >= 0 ? newsInvolves(n, me) : false});
      if (G->newsArch.size() > 60) G->newsArch.erase(G->newsArch.begin());
    }
    if (A.newsMode == NEWS_OFF) return;
    if (A.newsMode == NEWS_MINE && me >= 0 && !newsInvolves(n, me)) return;
    if (n.kind == NEWS_CAPITAL && A.newsQueue.size() > 2) return;
    if (A.newsQueue.size() > 6) return;
    A.newsQueue.push_back(n);
  };
}

// ---------------- orders ----------------
static std::vector<Pt> formationTargets(int n, double cx, double cy) {
  std::vector<Pt> pts; double sp = def.dotR * 2.3;
  for (int ring = 0; (int)pts.size() < n * 3 && ring < 30; ring++)
    for (int q = -ring; q <= ring; q++) for (int r = -ring; r <= ring; r++) {
      if (std::max({std::abs(q), std::abs(r), std::abs(q + r)}) != ring) continue;
      pts.push_back({cx + sp * (q + r / 2.0), cy + sp * r * 0.866});
    }
  return pts;
}
static void orderSelected(std::vector<Pt> pts) {
  std::vector<Dot*> sel;
  for (auto& d : G->dots) if (VIEW.selDots.count(d->id) && d->oi == G->player) sel.push_back(d.get());
  if (sel.empty()) return;
  std::vector<Pt> avail; for (auto& p : pts) if (canEnterCell(G->player, cellOf(p.x, p.y))) avail.push_back(p);
  const std::vector<Pt>& use = avail.size() >= sel.size() ? avail : pts;
  int ok = 0;
  for (auto& p : use) {
    if (sel.empty()) break;
    size_t bi = 0; double bq = 1e18;
    for (size_t i = 0; i < sel.size(); i++) { double q = (sel[i]->x - p.x) * (sel[i]->x - p.x) + (sel[i]->y - p.y) * (sel[i]->y - p.y); if (q < bq) { bq = q; bi = i; } }
    Dot* d = sel[bi]; sel.erase(sel.begin() + bi);
    if (orderDot(d, p.x, p.y)) ok++;
  }
  if (!ok) toast("Can't go there - armies may only enter friendly land or land of nations we are at war with.", "bad");
}

static void clickMap(double x, double y, bool shift) {
  if (!G || A.inMenu) return;
  if (G->player >= 0) {
    Vector2 m = R::toWorld(x, y);
    double zc = VIEW.z / S, rr = std::max(def.dotR * 1.7, 7.5 / zc), bd = rr * rr; Dot* best = nullptr;
    for (auto& d : G->dots) if (d->oi == G->player) { double q = (d->x - m.x) * (d->x - m.x) + (d->y - m.y) * (d->y - m.y); if (q <= bd) { bd = q; best = d.get(); } }
    if (best) {
      if (!shift) VIEW.selDots.clear();
      if (shift && VIEW.selDots.count(best->id)) VIEW.selDots.erase(best->id); else VIEW.selDots.insert(best->id);
      return;
    }
  }
  int p = R::provAtScreen(x, y);
  if (!shift) VIEW.selDots.clear();
  if (p >= 0) { VIEW.sel = p; A.leftKind = LEFT_PROV; A.leftP = p; }
  else if (p == -1) { VIEW.sel = -1; A.leftKind = LEFT_WILD; }
  else { VIEW.sel = -1; A.leftKind = LEFT_NONE; }
}

struct MouseDown { bool on = false; float x, y; double vx, vy; bool moved = false, box = false; int btn = 0; };
static MouseDown down;
static void mapInput(bool uiMouse, bool uiKeys, float dt) {
  ImGuiIO& io = ImGui::GetIO();
  Vector2 m = GetMousePosition();
  bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT), ctrl = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
  // press
  for (int b : {MOUSE_BUTTON_LEFT, MOUSE_BUTTON_RIGHT, MOUSE_BUTTON_MIDDLE}) {
    if (IsMouseButtonPressed(b) && !uiMouse && !down.on) {
      down = MouseDown{true, m.x, m.y, VIEW.x, VIEW.y, false, shift && b == MOUSE_BUTTON_LEFT && G && G->player >= 0 && !A.inMenu, b};
    }
  }
  if (down.on) {
    float dx = m.x - down.x, dy = m.y - down.y;
    if (std::abs(dx) + std::abs(dy) > 5 * S) down.moved = true;
    if (down.moved) {
      if (down.btn == MOUSE_BUTTON_RIGHT) {
        if (G && G->player >= 0 && !VIEW.selDots.empty()) { Vector2 a = R::toWorld(down.x, down.y), b = R::toWorld(m.x, m.y); R::dragLine = {true, a.x, a.y, b.x, b.y}; }
      } else if (down.box) { A.boxSel = true; A.boxA = {std::min(m.x, down.x), std::min(m.y, down.y)}; A.boxB = {std::max(m.x, down.x), std::max(m.y, down.y)}; }
      else if (!A.inMenu || VIEW.hi >= 0 || true) { if (!A.inMenu) { VIEW.x = down.vx - dx / VIEW.z; VIEW.y = down.vy - dy / VIEW.z; R::clampView(A.W, A.H); } }
    }
    if (IsMouseButtonReleased(down.btn)) {
      MouseDown d = down; down.on = false;
      if (d.btn == MOUSE_BUTTON_RIGHT) {
        if (!G || A.inMenu) { R::dragLine.on = false; }
        else if (G->player < 0 || VIEW.selDots.empty()) {
          R::dragLine.on = false;
          if (!d.moved) { int p = R::provAtScreen(m.x, m.y); if (p >= 0) { VIEW.sel = p; openCountry(G->owner[p]); } }
        } else if (d.moved && R::dragLine.on) {
          auto L = R::dragLine; R::dragLine.on = false;
          int n = 0; for (auto& dd : G->dots) if (VIEW.selDots.count(dd->id) && dd->oi == G->player) n++;
          std::vector<Pt> pts; for (int i = 0; i < n; i++) { double t = n == 1 ? 0.5 : i / (double)(n - 1); pts.push_back({L.x0 + (L.x1 - L.x0) * t, L.y0 + (L.y1 - L.y0) * t}); }
          orderSelected(pts);
        } else {
          Vector2 w = R::toWorld(m.x, m.y);
          int n = 0; for (auto& dd : G->dots) if (VIEW.selDots.count(dd->id) && dd->oi == G->player) n++;
          orderSelected(formationTargets(n, w.x, w.y));
        }
      } else if (d.box && d.moved) {
        A.boxSel = false;
        Vector2 a = R::toWorld(A.boxA.x, A.boxA.y), b = R::toWorld(A.boxB.x, A.boxB.y);
        if (!ctrl) VIEW.selDots.clear();
        for (auto& dd : G->dots) if (dd->oi == G->player && dd->x >= a.x && dd->x <= b.x && dd->y >= a.y && dd->y <= b.y) VIEW.selDots.insert(dd->id);
      } else if (!d.moved && d.btn == MOUSE_BUTTON_LEFT && !uiMouse) clickMap(m.x, m.y, shift);
      A.boxSel = false;
    }
  }
  // hover and wheel
  if (G && !A.inMenu && !uiMouse) VIEW.hover = R::provAtScreen(m.x, m.y); else VIEW.hover = -1;
  float wh = GetMouseWheelMove();
  if (wh != 0 && !uiMouse && (!A.inMenu)) R::zoomAt(m.x, m.y, std::exp(wh * 0.15), A.W, A.H);
  // keys
  if (io.WantTextInput) return;
  if (IsKeyPressed(KEY_ESCAPE)) {
    if (modalOpen() && A.modal != MODAL_POPUP && A.modal != MODAL_NEWS) closeModal();
    else if (A.inMenu) { if (A.menuScreen == 1) { A.menuScreen = 0; VIEW.hi = -1; R::fitView(A.W, A.H); } }
    else if (A.warOpen >= 0 && !modalOpen()) A.warOpen = -1;
    else if (A.nw.tab != NW_NONE && !modalOpen()) A.nw.tab = NW_NONE;
    else if (!VIEW.selDots.empty()) VIEW.selDots.clear();
    else if (!modalOpen()) A.modal = MODAL_MENU;
  }
  if (uiKeys || A.inMenu) return;
  if (IsKeyPressed(KEY_SPACE) && !modalOpen()) A.paused = !A.paused;
  for (int s = 1; s <= 5; s++) if (IsKeyPressed(KEY_ONE + s - 1) && G) { G->speed = s; }
  if (IsKeyPressed(KEY_A) && ctrl && G && G->player >= 0) { VIEW.selDots.clear(); for (auto& d : G->dots) if (d->oi == G->player) VIEW.selDots.insert(d->id); }
  if (!modalOpen() && !ctrl) {
    double s = 14 * S / VIEW.z * dt * 60; bool mv = false;
    if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP)) { VIEW.y -= s; mv = true; }
    if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN)) { VIEW.y += s; mv = true; }
    if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT)) { VIEW.x -= s; mv = true; }
    if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) { VIEW.x += s; mv = true; }
    if (mv) R::clampView(A.W, A.H);
  }
  (void)io;
}

// ---------------- title screen and choosing a nation ----------------
static const char* ROMAN[] = {"I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X", "XI", "XII"};
static void shield(ImDrawList* dl, ImVec2 p, float w, RGB c) {
  float h = w * 1.18f, s = w / 40;
  auto P = [&](float x, float y) { return ImVec2{p.x + x * s, p.y + y * s * 1.0f}; };
  std::vector<ImVec2> pts;
  pts.push_back(P(3, 3)); pts.push_back(P(37, 3)); pts.push_back(P(37, 21));
  for (int i = 1; i <= 8; i++) { float t = i / 8.f; pts.push_back(P(37 - 17 * t, 21 + 24 * std::sin(t * 3.14159265f / 2))); }
  for (int i = 1; i <= 8; i++) { float t = i / 8.f; pts.push_back(P(20 - 17 * t, 45 - 24 * (1 - std::cos(t * 3.14159265f / 2)))); }
  dl->AddConcavePolyFilled(pts.data(), (int)pts.size(), col(c));
  dl->AddPolyline(pts.data(), (int)pts.size(), GILT, 2.4f * s, ImDrawFlags_Closed);
  ImVec2 st{p.x + 20 * s, p.y + 17 * s}; ImVec2 sp[10];
  for (int j = 0; j < 10; j++) { float a = -3.14159265f / 2 + j * 3.14159265f / 5, q = (j % 2) ? 3.2f * s : 7.5f * s; sp[j] = {st.x + cosf(a) * q, st.y + sinf(a) * q}; }
  dl->AddConcavePolyFilled(sp, 10, rgbU(255, 244, 214, 140));
  (void)h;
}
static void menuButton(const char* label, bool enabled, const char* note, int style, std::function<void()> fn) {
  ImGui::PushFont(fBold, 19.0f);
  if (button(label, style, enabled, note, 340 * S)) fn();
  ImGui::PopFont();
}
void drawMainMenu() {
  ImDrawList* bg = ImGui::GetBackgroundDrawList();
  if (A.menuScreen == 0) {
    bg->AddRectFilledMultiColor({0, 0}, {(float)A.W, (float)A.H}, rgbU(20, 8, 4, 40), rgbU(20, 8, 4, 40), rgbU(20, 8, 4, 140), rgbU(20, 8, 4, 140));
    ImGui::SetNextWindowPos({A.W / 2.f, A.H / 2.f}, ImGuiCond_Always, {0.5f, 0.5f});
    ImGui::Begin("##title", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings);
    ImGui::PushFont(fCinzel, 60.0f);
    const char* t = "ALTERICA"; ImVec2 ts = ImGui::CalcTextSize(t);
    ImVec2 p = ImGui::GetCursorScreenPos(); float cx = p.x + 170 * S - ts.x / 2;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddText({cx, p.y + 3 * S}, BUR3, t);
    dl->AddText({cx, p.y}, GILT2, t);
    ImGui::Dummy({340 * S, ts.y});
    ImGui::PopFont();
    ImGui::PushFont(fItalic, 16.0f);
    const char* sub = "A grand strategy of the world \xC2\xB7 1880"; ImVec2 ss = ImGui::CalcTextSize(sub);
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 170 * S - ss.x / 2);
    text(rgbU(0xea, 0xd9, 0xb4), "%s", sub);
    ImGui::PopFont();
    ImGui::Dummy({1, 18 * S});
    bool hasSaves = false;
    for (int i = 0; i < 5; i++) if (FileExists(userPath("saves/slot" + std::to_string(i + 1) + ".txt").c_str())) hasSaves = true;
    menuButton("Single Player", true, nullptr, B_LEATHER, [] { A.menuScreen = 1; });
    ImGui::Dummy({1, 4 * S});
    menuButton("Observer Mode", true, nullptr, B_LEATHER, [] { startGame(-1); });
    ImGui::Dummy({1, 4 * S});
    menuButton("Multiplayer", false, "coming soon", B_LEATHER, [] {});
    ImGui::Dummy({1, 4 * S});
    menuButton("Load Game", hasSaves, nullptr, B_LEATHER, [] { A.modal = MODAL_LOAD; });
    ImGui::Dummy({1, 4 * S});
    menuButton("Quit", true, nullptr, B_LEATHER, [] { A.quit = true; });
    ImGui::Dummy({1, 14 * S});
    ImGui::PushFont(nullptr, 13.0f);
    const char* foot = "Pause: Space \xC2\xB7 Speed: 1-5 \xC2\xB7 Pan: drag / WASD \xC2\xB7 Zoom: mouse wheel \xC2\xB7 F11: full screen";
    ImVec2 fs = ImGui::CalcTextSize(foot);
    ImVec2 fp = ImGui::GetCursorScreenPos();
    bg->AddText({fp.x + 170 * S - fs.x / 2 + 1, fp.y + 1}, rgbU(0, 0, 0, 160), foot);
    bg->AddText({fp.x + 170 * S - fs.x / 2, fp.y}, rgbU(0xea, 0xd9, 0xb4), foot);
    ImGui::Dummy({340 * S, fs.y});
    ImGui::PopFont();
    ImGui::End();
    return;
  }
  // ---- choose a realm ----
  int pk = A.pickKey;
  struct St { int k, n; double dev; int div, cities; };
  std::vector<St> stats;
  for (int k = 0; k < NCT; k++) {
    St s{k, 0, 0, startArmies(k), 0};
    for (int p = 0; p < NP; p++) if (provs[p].owner == k) { s.n++; s.dev += BASEPOP[p]; }
    for (auto& c : cities) if (provs[c.p].owner == k) s.cities++;
    stats.push_back(s);
  }
  std::vector<int> byDev(NCT); for (int i = 0; i < NCT; i++) byDev[i] = i;
  std::stable_sort(byDev.begin(), byDev.end(), [&](int a, int b) { return stats[a].dev > stats[b].dev; });
  auto rankOf = [&](int k) { return (int)(std::find(byDev.begin(), byDev.end(), k) - byDev.begin()) + 1; };
  if (VIEW.hi != pk) {
    VIEW.hi = pk;
    double box[4]; provBox(pk, box, 25);
    double free = std::max(300.0 * S, A.W - 820.0 * S), z = std::min({free / (box[2] - box[0]), (A.H - 80.0 * S) / (box[3] - box[1]), 4.0 * S});
    VIEW.z = z; VIEW.x = (box[0] + box[2]) / 2 - (820 * S + free / 2) / z; VIEW.y = (box[1] + box[3]) / 2 - A.H / 2.0 / z;
    R::clampView(A.W, A.H);
  }
  float top = 40 * S, listH = std::min(A.H - 80 * S, 640 * S);
  beginPanel("##nlist", {20 * S, top}, {280 * S, listH});
  ImGui::PushFont(fBold, 20.0f);
  { const char* h = "Choose your Realm"; float w = ImGui::CalcTextSize(h).x; ImGui::SetCursorPosX((280 * S - w) / 2); text(BUR, "%s", h); }
  ImGui::PopFont();
  { const char* o = "\xE2\x9D\xA7 \xE2\x9C\xA6 \xE2\x98\x99"; float w = ImGui::CalcTextSize(o).x; ImGui::SetCursorPosX((280 * S - w) / 2); text(GILT, "%s", o); }
  ImGui::BeginChild("##nl", {0, -40 * S});
  for (auto& s : stats) {
    ImGui::PushID(s.k);
    ImVec2 p = ImGui::GetCursorScreenPos(); float h = 40 * S;
    if (selectable("##c", s.k == pk, h)) { A.pickKey = s.k; }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (s.k == pk) dl->AddRect(p, {p.x + ImGui::GetContentRegionAvail().x, p.y + h}, GILT, 3 * S);
    shield(dl, {p.x + 6 * S, p.y + 5 * S}, 25 * S, ccol(s.k));
    ImGui::SetCursorScreenPos({p.x + 40 * S, p.y + 3 * S});
    ImGui::PushFont(fBold, 15.0f); text(INK, "%s", cname(s.k).c_str()); ImGui::PopFont();
    ImGui::SetCursorScreenPos({p.x + 40 * S, p.y + 21 * S});
    ImGui::PushFont(nullptr, 12.0f); text(MUTED, "%s people \xC2\xB7 %d provinces", fmtPop(s.dev).c_str(), s.n); ImGui::PopFont();
    int r = rankOf(s.k);
    ImGui::PushFont(fBold, 14.0f); ImVec2 rs = ImGui::CalcTextSize(ROMAN[r - 1]);
    dl->AddText({p.x + ImGui::GetContentRegionAvail().x - rs.x - 8 * S, p.y + (h - rs.y) / 2}, r <= 3 ? GILT : MUTED, ROMAN[r - 1]);
    ImGui::PopFont();
    ImGui::SetCursorScreenPos({p.x, p.y + h + 2 * S});
    ImGui::PopID();
  }
  ImGui::Dummy({0, 0});
  ImGui::EndChild();
  if (button("\xE2\x80\xB9 Back", B_LEATHER)) { A.menuScreen = 0; VIEW.hi = -1; R::fitView(A.W, A.H); }
  endPanel();

  const St& sel = stats[pk]; int rank = rankOf(pk);
  beginPanel("##ninfo", {316 * S, top}, {380 * S, 0}, ImGuiWindowFlags_AlwaysAutoResize);
  {
    ImVec2 p = ImGui::GetCursorScreenPos(); ImDrawList* dl = ImGui::GetWindowDrawList();
    shield(dl, p, 60 * S, ccol(pk));
    ImGui::SetCursorScreenPos({p.x + 72 * S, p.y + 4 * S});
    ImGui::BeginGroup();
    ImGui::PushFont(fBold, 24.0f); text(BUR, "%s", cname(pk).c_str()); ImGui::PopFont();
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 270 * S);
    ImGui::PushFont(fItalic, 13.5f);
    text(MUTED, "%s of the world \xC2\xB7 capital %s", rank <= 3 ? "A Great Power" : rank <= 6 ? "A Secondary Power" : "A Minor Realm", provs[countries[pk].capital].name.c_str());
    ImGui::PopFont(); ImGui::PopTextWrapPos();
    ImGui::EndGroup();
    ImGui::SetCursorScreenPos({p.x, p.y + 76 * S});
  }
  // the facts in a grid of little boxes
  struct Cell { int icon; std::string v, l; };
  std::vector<Cell> cells = {{IC_PEOPLE, fmtPop(sel.dev), "Population"}, {-1, std::to_string(sel.n), "Provinces"}, {IC_CITY, std::to_string(sel.cities), "Cities & states"},
                             {IC_ARMY, std::to_string(sel.div), "Armies"}, {IC_STAR, std::string(ROMAN[rank - 1]) + " of " + std::to_string(NCT), "Power rank"}, {-1, cname(pk), "Culture"}};
  float cw = (ImGui::GetContentRegionAvail().x - 8 * S) / 2;
  for (size_t i = 0; i < cells.size(); i++) {
    if (i % 2) ImGui::SameLine(0, 8 * S);
    ImVec2 p = ImGui::GetCursorScreenPos(); ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, {p.x + cw, p.y + 52 * S}, rgbU(255, 252, 240, 110), 2 * S); dl->AddRect(p, {p.x + cw, p.y + 52 * S}, RULE, 2 * S);
    ImGui::SetCursorScreenPos({p.x + 8 * S, p.y + 5 * S});
    ImGui::BeginGroup();
    if (cells[i].icon >= 0) { icon(cells[i].icon); ImGui::SameLine(); }
    ImGui::PushFont(fBold, 19.0f); text(INK, "%s", cells[i].v.c_str()); ImGui::PopFont();
    ImGui::PushFont(nullptr, 12.0f); text(MUTED, "%s", cells[i].l.c_str()); ImGui::PopFont();
    ImGui::EndGroup();
    ImGui::SetCursorScreenPos({p.x, p.y}); ImGui::Dummy({cw, 52 * S});
  }
  sh("Neighbours");
  std::set<int> nbs;
  for (int p = 0; p < NP; p++) if (provs[p].owner == pk) for (auto& e : NEI[p]) { int o = provs[e.to].owner; if (o != pk) nbs.insert(o); }
  if (nbs.empty()) text(MUTED, "None - an island realm");
  { float x0 = ImGui::GetCursorPosX(), maxX = x0 + ImGui::GetContentRegionAvail().x; bool first = true;
    for (int k : nbs) {
      float w = ImGui::CalcTextSize(cname(k).c_str()).x + 20 * S;
      if (!first) { ImGui::SameLine(0, 10 * S); if (ImGui::GetCursorPosX() + w > maxX) ImGui::NewLine(); }
      first = false;
      ImGui::PushID(k);
      ImGui::BeginGroup(); chip(ccol(k)); ImGui::SameLine(0, 0);
      if (ImGui::Selectable(cname(k).c_str(), false, 0, ImGui::CalcTextSize(cname(k).c_str()))) A.pickKey = k;
      ImGui::EndGroup(); ImGui::PopID();
    }
  }
  sh("Character of its court");
  const PersDef& ps = pers[countries[pk].pers];
  ImGui::PushTextWrapPos(0);
  ImGui::PushFont(fBold, 0.0f); text(INK, "%s", ps.key.c_str()); ImGui::PopFont();
  textWrapped(INK2, "%s", ps.desc.c_str());
  small(MUTED, "(used when the AI plays it)");
  ImGui::PopTextWrapPos();
  ImGui::Dummy({1, 4 * S});
  ImGui::PushFont(fItalic, 13.5f); textWrapped(MUTED, "Nation histories, ideas and unique traits will be added later."); ImGui::PopFont();
  ImGui::Dummy({1, 6 * S});
  ImGui::PushFont(fBold, 18.0f);
  if (button(("Play as " + cname(pk)).c_str(), B_GOLD, true, nullptr, ImGui::GetContentRegionAvail().x)) startGame(pk);
  ImGui::PopFont();
  endPanel();
}

// ---------------- start-up and the main loop ----------------
static void loadingScreen(const char* what, float f) {
  BeginDrawing();
  ClearBackground(Color{0x2a, 0x10, 0x14, 255});
  int W = GetScreenWidth(), H = GetScreenHeight();
  const char* t = "ALTERICA"; int ts = 64;
  DrawText(t, W / 2 - MeasureText(t, ts) / 2, H / 2 - 80, ts, Color{0xe8, 0xcf, 0x8a, 255});
  DrawText(what, W / 2 - MeasureText(what, 20) / 2, H / 2 + 10, 20, Color{0xea, 0xd9, 0xb4, 255});
  DrawRectangle(W / 2 - 200, H / 2 + 50, 400, 8, Color{0x4b, 0x11, 0x19, 255});
  DrawRectangle(W / 2 - 200, H / 2 + 50, (int)(400 * f), 8, Color{0xc9, 0xa2, 0x4a, 255});
  EndDrawing();
}

static void toggleFullscreen() {
  A.fullscreen = !A.fullscreen;
  ToggleBorderlessWindowed();
  saveSettings();
}

// ALTERICA_SHOTS=1 walks through the main screens and saves screenshots (used to check the interface)
static void autoShots() {
  static bool on = std::getenv("ALTERICA_SHOTS") != nullptr;
  if (!on) return;
  static int f = 0; f++;
  // ALTERICA_SHOTS=start only starts a game as the first nation (for testing by hand)
  static bool startOnly = std::string(std::getenv("ALTERICA_SHOTS")) == "start";
  if (startOnly) { if (f == 30) { startGame(0); A.paused = true; } return; }
  // ALTERICA_SHOTS=selftest opens the menu and works every music control, writing each step to
  // selftest.txt first, so a crash on another machine shows the step it happened on
  static bool selfTest = std::string(std::getenv("ALTERICA_SHOTS")) == "selftest";
  if (selfTest) {
    static FILE* log = std::fopen(userPath("selftest.txt").c_str(), "w");
    auto note = [&](const char* what) { if (log) { std::fprintf(log, "frame %d: %s\n", f, what); std::fflush(log); } };
    static int step = 0;
    if (f == 30) { note("start a game"); startGame(0); A.paused = true; }
    else if (f == 40) { note("open the menu"); A.modal = MODAL_MENU; }
    else if (f == 50) { note("menu shown"); TakeScreenshot("selftest_menu.png"); }
    else if (f == 52) { note("close the menu"); A.modal = MODAL_NONE; }
    else if (f >= 60 && f % 4 == 0) {
      const char* what = musicSelfTest(step++);
      if (what) { note(what); if (step == 2) TakeScreenshot("selftest_music.png"); }
      else { note("done"); if (log) std::fclose(log); log = nullptr; A.quit = true; }
    }
    return;
  }
  auto shot = [](const char* n) { TakeScreenshot(n); };
  switch (f) {
    case 30: shot("01_title.png"); A.menuScreen = 1; break;
    case 40: {
      shot("02_select.png"); startGame(0); A.paused = false; G->speed = 4;
      const char* y = std::getenv("ALTERICA_SHOTS_YEARS");
      int steps = y ? (int)(std::atof(y) * 365 * 24 / HSTEP) : 0;
      for (int i = 0; i < steps; i++) { stepHour(); A.popups.clear(); if (A.modal == MODAL_POPUP || A.modal == MODAL_NEWS) A.modal = MODAL_NONE; }
      break;
    }
    case 400: shot("03_game.png"); A.paused = true; break;
    case 402: A.modal = MODAL_NONE; A.popups.clear(); if (!A.newsQueue.empty()) showNews(A.newsQueue.back()); else if (!G->newsArch.empty()) showNews(G->newsArch.back().n); break;
    case 404: shot("03b_news.png"); A.modal = MODAL_NONE; A.newsQueue.clear(); break;
    case 406: shot("04_game_clean.png"); openNW(NW_PRODUCTION, false); break;
    case 412: shot("05_production.png"); openNW(NW_BUDGET, false); break;
    case 418: shot("06_budget.png"); openNW(NW_TRADE, false); break;
    case 424: shot("07_trade.png"); openNW(NW_POPULATION, false); break;
    case 430: shot("08_population.png"); openNW(NW_NATIONS, false); break;
    case 436: shot("09_nations.png"); A.nw.tab = NW_NONE; A.rightTab = RIGHT_MILITARY; break;
    case 442: shot("10_military.png"); A.rightTab = RIGHT_DIPLOMACY; break;
    case 448: shot("11_diplomacy.png"); A.rightTab = RIGHT_NONE; R::zoomAt(A.W / 2.0, A.H / 2.0, 3.5, A.W, A.H); break;
    case 456: shot("12_zoom.png"); R::zoomAt(A.W / 2.0, A.H / 2.0, 1 / 3.5, A.W, A.H); setMode(MODE_TERRAIN); break;
    case 464: shot("13_terrain.png"); setMode(MODE_POPULATION); break;
    case 472: shot("14_population_map.png"); setMode(MODE_CULTURE); break;
    case 480: shot("15_culture.png"); setMode(MODE_POLITICAL); A.modal = MODAL_MENU; break;
    case 486: shot("16_menu.png"); A.modal = MODAL_HELP; break;
    case 492: shot("17_help.png"); A.modal = MODAL_SAVE; break;
    case 498: shot("18_save.png"); A.modal = MODAL_NONE; if (!G->wars.empty()) A.warOpen = G->wars.front()->id; break;
    case 504: {
      shot("19_war.png"); A.warOpen = -1; A.leftKind = LEFT_NONE;
      // look at the biggest stretch of occupied land
      int best = -1, bn = 0;
      for (int p = 0; p < NP; p++) { int n = 0; for (int c = 0; c < NC; c++) if (cellProv[c] == p && CTRL[c] - 1 != OWNI[p]) n++; if (n > bn) { bn = n; best = p; } }
      if (best >= 0) { VIEW.z = 2.2 * S; VIEW.x = provs[best].cx - A.W / 2 / VIEW.z; VIEW.y = provs[best].cy - A.H / 2 / VIEW.z; }
      break;
    }
    case 512: { shot("20_front.png"); double cx = VIEW.x + A.W / 2 / VIEW.z, cy = VIEW.y + A.H / 2 / VIEW.z; VIEW.z *= 0.45; VIEW.x = cx - A.W / 2 / VIEW.z; VIEW.y = cy - A.H / 2 / VIEW.z; R::clampView(A.W, A.H); break; }
    case 520: shot("21_front_wide.png"); R::fitView(A.W, A.H); break;
    case 528: shot("22_overview.png"); A.newsPanel = true; break;
    case 536: {
      shot("23_news_panel.png"); A.newsPanel = false;
      Dot* first = nullptr;
      for (auto& d : G->dots) if (d->oi == G->player && VIEW.selDots.size() < 5) { VIEW.selDots.insert(d->id); if (!first) first = d.get(); }
      if (first) { VIEW.z = 1.45 * S; VIEW.x = first->x - A.W / 2 / VIEW.z; VIEW.y = first->y - A.H / 2 / VIEW.z; R::clampView(A.W, A.H); }
      break;
    }
    case 544: shot("24_selected.png"); VIEW.selDots.clear(); A.logCollapsed = true; A.musicPanel = true; break;
    case 552: shot("25_folded_music.png"); A.quit = true; break;
  }
}

int runApp() {
  SetTraceLogLevel(LOG_WARNING);
  SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
  InitWindow(1600, 900, "Alterica");
  SetExitKey(KEY_NULL);
  SetWindowMinSize(1024, 640);
  if (FileExists(dataPath("icon.png").c_str())) { Image ic = LoadImage(dataPath("icon.png").c_str()); SetWindowIcon(ic); UnloadImage(ic); }
  int mon = GetCurrentMonitor();
  int mw = GetMonitorWidth(mon), mh = GetMonitorHeight(mon);
  if (mw > 0 && mh > 0) { SetWindowSize(std::min(1600, mw - 80), std::min(900, mh - 120)); SetWindowPosition((mw - GetScreenWidth()) / 2, (mh - GetScreenHeight()) / 2); }
  MaximizeWindow();
  loadingScreen("Reading the world", 0.02f);
  std::string err;
  if (!loadAll("", err)) {
    while (!WindowShouldClose()) { BeginDrawing(); ClearBackground(BLACK); DrawText("Alterica could not read its data folder:", 40, 40, 20, RAYWHITE); DrawText(err.c_str(), 40, 80, 20, RED); EndDrawing(); }
    CloseWindow(); return 1;
  }
  g_musEnabled.assign(16, true);
  loadSettings();
  loadingScreen("Shaping the land", 0.05f);
  MF::build(); initGrid();
  R::init(loadingScreen);
  // interface scale: follow the screen's DPI, and grow a little on big screens
  Vector2 dpi = GetWindowScaleDPI();
  S = g_uiScaleSetting > 0 ? g_uiScaleSetting : std::max(1.0f, dpi.y) * clampv(GetScreenHeight() / (float)(1000 * std::max(1.0f, dpi.y)), 0.9f, 1.4f);
  if (g_uiScaleSetting <= 0 && S < 1) S = 1;
  rlImGuiSetLoadFontsCallback(UI::loadFonts);
  rlImGuiSetup(false);
  ImGui::GetIO().IniFilename = nullptr;
  // a layout slip must never put a debug box in front of players; it still goes to the debug log
  ImGui::GetIO().ConfigErrorRecoveryEnableTooltip = false;
  UI::setupStyle();
  installHooks();
  musicInit();
  if (A.fullscreen) ToggleBorderlessWindowed();
  A.W = GetScreenWidth(); A.H = GetScreenHeight();
  showMainMenu();

  double acc = 0, interp = 1, menuDrift = 0; int lastMonth = -1;
  while (!A.quit) {
    if (WindowShouldClose()) A.quit = true;
    float dt = std::min(0.1f, GetFrameTime());
    A.now = GetTime();
    if (A.W != GetScreenWidth() || A.H != GetScreenHeight()) { A.W = GetScreenWidth(); A.H = GetScreenHeight(); R::clampView(A.W, A.H); if (A.inMenu && VIEW.hi < 0) R::fitView(A.W, A.H); }
    if (IsKeyPressed(KEY_F11) || ((IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT)) && IsKeyPressed(KEY_ENTER))) toggleFullscreen();
    // run the world
    bool running = G && !A.inMenu && !A.paused && !modalOpen();
    if (running) {
      acc += dt * def.speeds[G->speed];
      int n = 0;
      auto t0 = std::chrono::steady_clock::now();
      while (acc >= 1 && n < 400) {
        for (auto& d : G->dots) { d->px = d->x; d->py = d->y; d->hasPrev = true; }
        stepHour(); acc -= 1; n++;
        if (modalOpen()) { acc = 0; break; }
        // never let a slow machine freeze the window: drop the backlog after 50 ms
        if (std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() > 0.05) { acc = std::min(acc, 1.0); break; }
      }
      if (n >= 400) acc = 0;
      interp = acc;
      int mo = G ? (int)std::floor(G->hour / 720) : -1;
      if (mo != lastMonth) { lastMonth = mo; if (isEconMode(VIEW.mode)) markAllDirty(); }
    }
    if (A.inMenu && VIEW.hi < 0) { menuDrift += dt; R::fitView(A.W, A.H); VIEW.x += std::sin(menuDrift * 0.15) * 30; R::clampView(A.W, A.H); }
    if (G && !A.inMenu && !A.newsQueue.empty() && !modalOpen() && A.popups.empty()) { News n = A.newsQueue.front(); A.newsQueue.pop_front(); showNews(n); }
    while (!A.toasts.empty() && A.now - A.toasts.front().t0 > 5.2) A.toasts.pop_front();
    musicUpdate();

    BeginDrawing();
    R::drawFrame(A.W, A.H, A.now, running, interp, S);
    rlImGuiBegin();
    if (A.inMenu) drawMainMenu(); else drawHud();
    drawModals();
    ImGuiIO& io = ImGui::GetIO();
    bool uiMouse = io.WantCaptureMouse || ImGui::IsWindowHovered(ImGuiHoveredFlags_AnyWindow) || modalOpen();
    if (down.on) uiMouse = false;
    mapInput(uiMouse, modalOpen(), dt);
    if (A.boxSel) {
      ImDrawList* fg = ImGui::GetForegroundDrawList();
      fg->AddRectFilled(A.boxA, A.boxB, rgbU(150, 255, 150, 30)); fg->AddRect(A.boxA, A.boxB, rgbU(150, 255, 150, 220), 0, 1.5f, 0);
    }
    if (!uiMouse && G && !A.inMenu && !modalOpen()) drawMapTooltip();
    rlImGuiEnd();
    EndDrawing();
    autoShots();
  }
  musicShutdown();
  rlImGuiShutdown();
  R::shutdown();
  CloseWindow();
  return 0;
}
