// The interface: shared state of the screens and windows, and the parchment-and-leather widgets they are built from.
#pragma once
#include "render.h"
#include "imgui.h"
#include <deque>
#include <string>

// ---------------- what is on screen ----------------
enum LeftKind { LEFT_NONE, LEFT_PROV, LEFT_COUNTRY, LEFT_WILD };
enum RightTab { RIGHT_NONE, RIGHT_MILITARY, RIGHT_DIPLOMACY };
enum NwTab { NW_NONE, NW_PRODUCTION, NW_BUDGET, NW_TRADE, NW_POPULATION, NW_NATIONS };
enum ModalKind {
  MODAL_NONE, MODAL_POPUP, MODAL_PEACE, MODAL_WAR, MODAL_DISBAND, MODAL_MENU, MODAL_HELP, MODAL_SAVE, MODAL_LOAD, MODAL_NEWS, MODAL_QUIT
};
enum NewsMode { NEWS_ALL, NEWS_MINE, NEWS_OFF };

struct PeaceSel { int o = -1; std::set<int> xGets, rGets; };
struct Toast { std::string text, type; double t0; };
struct NwState {
  int tab = NW_NONE, k = -1, buildState = -1, good = 0;
  int scopeKind = 0, scopeS = -1, scopeP = -1;   // 0 nation, 1 state, 2 province
  std::set<int> open;                             // states unfolded in the population tree
  std::string sort = "n"; bool desc = true;
  std::set<int> types;                            // pop types shown
  std::string nsort = "score"; bool ndesc = true;
  int loreK = -1;                                 // nation shown in the encyclopaedia under the Nations ledger
};

struct AppState {
  bool inMenu = true, paused = true, quit = false;
  int menuScreen = 0;            // 0 title, 1 nation select
  int pickKey = 0;
  int leftKind = LEFT_NONE, leftP = -1, leftK = -1;
  int rightTab = RIGHT_NONE;
  int modal = MODAL_NONE;
  Popup popup;                   // the one being shown
  std::deque<Popup> popups;
  std::deque<News> newsQueue;
  News newsShown; Texture2D newsMap{}; bool newsMapOk = false;
  PeaceSel peace;
  int warTarget = -1;
  int newsMode = NEWS_ALL;
  bool newsPanel = false, musicPanel = false; int newsFilter = 1;   // 0 all, 1 mine
  bool logCollapsed = false;     // the chronicle in the bottom-left corner folded down to a tab
  int warOpen = -1; bool warOthers = false;
  NwState nw;
  std::deque<Toast> toasts;
  bool boxSel = false; ImVec2 boxA, boxB;
  double now = 0;
  int W = 0, H = 0;
  bool fullscreen = false;
};
extern AppState A;
bool modalOpen();
int nwNation();
int meOrViewer();

// actions shared between screens
void toast(const std::string& text, const std::string& type = "");
void startGame(int player);
void showMainMenu();
void loadFromString(const std::string& s);
void gotoProv(int p);
void gotoCity(int ci);
void openCountry(int k);
void setMode(int m);
void openNW(int tab, bool toggle = true);
void openPeace(int o);
void closeModal();
void nextPopup();
void showNews(const News& n);
void setNewsMode(int m);
void saveSettings();
// screens
void drawMainMenu();
void drawHud();                  // top bar, panels, log, toasts, dock, war icons
void drawModals();
void drawNationWindow();
void drawWarIcons();
void drawWarPanel();
void drawDock();
void drawMapTooltip();
void musicInit(); void musicUpdate(); void musicShutdown();
const char* musicSelfTest(int step);   // one gramophone action per step, nullptr when done
std::string newsHeadline(const News& n);
bool newsInvolves(const News& n, int k);

// ---------------- look ----------------
namespace UI {
extern float S;                  // interface scale
extern ImFont *fSerif, *fBold, *fItalic, *fCinzel;
// colours of the parchment theme
constexpr ImU32 rgbU(int r, int g, int b, int a = 255) { return (ImU32)((a << 24) | (b << 16) | (g << 8) | r); }
constexpr ImU32 INK = rgbU(0x1b, 0x11, 0x08), INK2 = rgbU(0x38, 0x26, 0x0f), MUTED = rgbU(0x5a, 0x46, 0x30), PAPER = rgbU(0xdc, 0xcd, 0xaa),
                PAPER2 = rgbU(0xd2, 0xc1, 0x9c), PAPER3 = rgbU(0xc7, 0xb4, 0x8b), RULE = rgbU(0xb4, 0x9c, 0x70), RULE2 = rgbU(0x8f, 0x76, 0x50),
                BUR = rgbU(0x6b, 0x1c, 0x25), BUR2 = rgbU(0x4b, 0x11, 0x19), BUR3 = rgbU(0x2e, 0x09, 0x0f), GILT = rgbU(0xc9, 0xa2, 0x4a),
                GILT2 = rgbU(0xe8, 0xcf, 0x8a), POS = rgbU(0x2f, 0x6b, 0x24), NEG = rgbU(0xa1, 0x24, 0x19), WARN = rgbU(0x94, 0x60, 0x0d),
                CREAM = rgbU(0xf5, 0xe7, 0xc4);
inline ImU32 col(RGB c, int a = 255) { return rgbU((int)clampv(c.r, 0.f, 255.f), (int)clampv(c.g, 0.f, 255.f), (int)clampv(c.b, 0.f, 255.f), a); }
inline ImVec4 v4(ImU32 c) { return ImGui::ColorConvertU32ToFloat4(c); }

void loadFonts();                // called by rlImGui while it sets up
void setupStyle();

// windows: a parchment panel with a gilt edge
bool beginPanel(const char* id, ImVec2 pos, ImVec2 size, ImGuiWindowFlags extra = 0, ImVec2 pivot = {0, 0});
void endPanel();
void panelFrame(ImDrawList* dl, ImVec2 a, ImVec2 b, bool big = false);
bool closeButton(const char* id);  // × in the top right corner of the current window

// text
void text(ImU32 c, const char* fmt, ...);
void textWrapped(ImU32 c, const char* fmt, ...);
void small(ImU32 c, const char* fmt, ...);        // smaller, wraps
void ph(const char* s);                           // panel heading
void sh(const char* s);                           // section heading with a ruled underline
void kv(const char* key, float keyW = 0);         // label column of a key/value row: call before the value
void same(float sp = -1);

// marks and widgets
void chip(RGB c, float size = 0);
bool nationLink(int k, bool bold = false);         // chip + name, click opens the nation
void tag(const char* s, ImU32 bg, ImU32 fg = CREAM);
void meter(double v, ImU32 fill, float w = 0, float h = 0);
void stackBar(const std::vector<std::pair<double, ImU32>>& parts, const std::vector<std::string>& labels, float w = 0, float h = 0);
enum Icon { IC_GOLD, IC_PEOPLE, IC_MEN, IC_ARMY, IC_CITY, IC_WAR, IC_STAR };
void icon(int which, float size = 0);
void tip(const char* fmt, ...);                    // tooltip on the last item
void tipWrapped(const std::string& s);
enum Btn { B_LEATHER, B_GOLD, B_RED, B_GHOST, B_MINI, B_MINI_ON, B_TOP, B_TOP_ON };
bool button(const char* label, int style = B_LEATHER, bool enabled = true, const char* sub = nullptr, float w = 0);
bool selectable(const char* id, bool sel, float h);  // an invisible row button; draws a highlight
void pie(const char* title, const std::vector<std::pair<double, ImU32>>& parts, const std::vector<std::string>& labels, float r = 0);
void spark(const std::vector<double>& vals, float w, float h, ImU32 c, bool grid, bool zero, double base = NAN, int dp = -1, const char* unit = "mo");
ImU32 milCol(double m);
ImU32 needCol(double v);
}  // namespace UI
