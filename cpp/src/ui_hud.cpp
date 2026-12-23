// The in-game interface around the map: top bar, side panels, army bar, log, toasts and the map tooltip.
#include "ui.h"
#include "mapfield.h"
#include "imgui_internal.h"
#include <algorithm>
#include <cstdio>

using namespace D;
using namespace UI;

static std::string fmt1(double v) { char b[32]; snprintf(b, sizeof b, "%.1f", v); return b; }
static std::string withCommas(long long v) {
  std::string s = std::to_string(std::llabs(v)), o;
  for (size_t i = 0; i < s.size(); i++) { if (i && (s.size() - i) % 3 == 0) o += ','; o += s[i]; }
  return (v < 0 ? "-" : "") + o;
}
static bool isCityOf(int p) { for (auto& c : cities) if (c.p == p) return true; return false; }
static int cityIn(int p) { for (size_t i = 0; i < cities.size(); i++) if (cities[i].p == p) return (int)i; return -1; }

// ---------------- top bar ----------------
static void resBox(const std::function<void()>& body, const std::string& tipText) {
  ImVec2 p = ImGui::GetCursorScreenPos();
  ImGui::BeginGroup();
  ImGui::Dummy({4 * S, 1}); ImGui::SameLine(0, 0);
  body();
  ImGui::SameLine(0, 0); ImGui::Dummy({4 * S, 1});
  ImGui::EndGroup();
  ImVec2 q = ImGui::GetItemRectMax();
  ImDrawList* dl = ImGui::GetWindowDrawList();
  dl->ChannelsSetCurrent(0);
  dl->AddRectFilledMultiColor({p.x, p.y - 3 * S}, {q.x, q.y + 3 * S}, rgbU(0x2c, 0x0a, 0x10), rgbU(0x2c, 0x0a, 0x10), rgbU(0x3d, 0x0f, 0x17), rgbU(0x3d, 0x0f, 0x17));
  dl->AddRect({p.x, p.y - 3 * S}, {q.x, q.y + 3 * S}, rgbU(0x9c, 0x7a, 0x35), 2 * S);
  dl->ChannelsSetCurrent(1);
  tipWrapped(tipText);
}
static const char* NW_NAMES[] = {"", "Production", "Budget", "Trade", "Population", "Nations"};
static const char* NW_TIPS[] = {"", "Production: your states, their factories and building new ones", "Budget: taxes, tariffs, spending and the treasury",
                                "Trade: the world market, prices and who makes and buys each good", "Population: every group of people in your states and provinces",
                                "Nations: how the realms of the world compare"};
static void topBar() {
  float h = 48 * S;
  ImGui::SetNextWindowPos({0, 0}); ImGui::SetNextWindowSize({(float)A.W, h});
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {10 * S, 0});
  ImGui::Begin("##top", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);
  ImGui::PopStyleVar();
  ImDrawList* dl = ImGui::GetWindowDrawList();
  dl->ChannelsSplit(2); dl->ChannelsSetCurrent(0);
  dl->AddRectFilledMultiColor({0, 0}, {(float)A.W, h}, rgbU(0x6b, 0x1c, 0x25), rgbU(0x6b, 0x1c, 0x25), rgbU(0x45, 0x0f, 0x17), rgbU(0x45, 0x0f, 0x17));
  dl->AddLine({0, h - 3 * S}, {(float)A.W, h - 3 * S}, GILT, 1.5f * S);
  dl->AddLine({0, h - 1}, {(float)A.W, h - 1}, rgbU(0x2a, 0x08, 0x0d), 2 * S);
  dl->ChannelsSetCurrent(1);
  float cy = (h - ImGui::GetTextLineHeight()) / 2 - 1 * S;
  ImGui::SetCursorPos({10 * S, cy});
  int pl = G->player;
  ImU32 cream = rgbU(0xf2, 0xe2, 0xbd), posc = rgbU(0xb8, 0xea, 0x9c), negc = rgbU(0xff, 0xa3, 0x91), mut = rgbU(0xc9, 0xb0, 0x88);
  if (pl >= 0) {
    const CState& c = G->c[pl];
    chip(ccol(pl), 18 * S); ImGui::SameLine();
    ImGui::PushFont(fBold, 19.0f);
    ImVec2 np = ImGui::GetCursorScreenPos();
    if (ImGui::InvisibleButton("##me", ImGui::CalcTextSize(cname(pl).c_str()))) openCountry(pl);
    dl->AddText({np.x + 1, np.y + 1}, rgbU(0, 0, 0, 200), cname(pl).c_str()); dl->AddText(np, GILT2, cname(pl).c_str());
    ImGui::PopFont();
    tip("%s - click to open your nation's overview", cname(pl).c_str());
    ImGui::SameLine(0, 14 * S);
    double bal = c.inc - c.upk;
    char tt[512];
    snprintf(tt, sizeof tt, "Treasury: %s gold. Monthly balance %.1f (income %.1f - upkeep %.1f). Gold pays for new armies and their upkeep.", fmtK(c.gold).c_str(), bal, c.inc, c.upk);
    resBox([&] { icon(IC_GOLD); ImGui::SameLine(0, 3 * S); text(cream, "%s", fmtK(c.gold).c_str()); ImGui::SameLine(0, 4 * S); ImGui::PushFont(nullptr, 12.0f); text(bal >= 0 ? posc : negc, "%s", sgn(bal).c_str()); ImGui::PopFont(); }, tt);
    ImGui::SameLine(0, 10 * S);
    resBox([&] { icon(IC_PEOPLE); ImGui::SameLine(0, 3 * S); text(cream, "%s", fmtPop(nationPop(pl)).c_str()); },
           "Population: " + fmtPop(nationPop(pl)) + " people. Open the Population and Budget ledgers for taxes, factories and the world market.");
    ImGui::SameLine(0, 10 * S);
    snprintf(tt, sizeof tt, "Manpower: %s soldiers at home ready to form armies. Your soldier population grows by about %s a month, up to %d%% of your own people counting the men already under arms. Each army needs %s men, and healing wounded armies also uses men. Men killed in battle are lost from the population.",
             fmtK(c.mp).c_str(), fmtK(std::max(0.0, c.mpInc)).c_str(), (int)jsRound(def.soldierShare * 100), fmtK(def.dotMen).c_str());
    resBox([&] { icon(IC_MEN); ImGui::SameLine(0, 3 * S); text(cream, "%s", fmtK(c.mp).c_str()); ImGui::SameLine(0, 4 * S); ImGui::PushFont(nullptr, 12.0f); text(c.mpInc >= 0 ? posc : negc, "%s%s", c.mpInc >= 0 ? "+" : "", fmtK(c.mpInc).c_str()); ImGui::PopFont(); }, tt);
    ImGui::SameLine(0, 10 * S);
    snprintf(tt, sizeof tt, "Armies: %d in the field%s. Each costs about %.1f gold per month.", dotCount(pl), c.queue.empty() ? "" : (", " + std::to_string(c.queue.size()) + " in training").c_str(), armyCost(pl));
    resBox([&] { icon(IC_ARMY); ImGui::SameLine(0, 3 * S); text(cream, "%d", dotCount(pl)); if (!c.queue.empty()) { ImGui::SameLine(0, 3 * S); ImGui::PushFont(nullptr, 12.0f); text(mut, "(+%d)", (int)c.queue.size()); ImGui::PopFont(); } }, tt);
    ImGui::SameLine(0, 10 * S);
    int held = (int)citiesOf(pl, true).size(), all = (int)citiesOf(pl, false).size();
    resBox([&] { icon(IC_CITY); ImGui::SameLine(0, 3 * S); text(cream, "%d", held); },
           "Cities held: " + std::to_string(held) + " of " + std::to_string(all) + ". Cities are the only places you can raise armies, and supply your armies in war.");
    auto en = enemiesOf(pl);
    if (!en.empty()) {
      ImGui::SameLine(0, 10 * S);
      std::string names; for (size_t i = 0; i < en.size(); i++) names += (i ? ", " : "") + cname(en[i]);
      resBox([&] { icon(IC_WAR); ImGui::SameLine(0, 3 * S); text(negc, "War"); }, "At war with " + names);
    }
  } else {
    chip({136, 136, 136}, 18 * S); ImGui::SameLine();
    ImGui::PushFont(fBold, 19.0f); text(GILT2, "Observer"); ImGui::PopFont();
    tip("Observer mode: every nation is run by the AI. Click a nation to view it or take control.");
    if (VIEW.viewer >= 0) { ImGui::SameLine(0, 12 * S); text(cream, "Viewing"); ImGui::SameLine(); chip(ccol(VIEW.viewer)); ImGui::SameLine(0, 0); text(cream, "%s", cname(VIEW.viewer).c_str()); }
  }
  // middle: pause, speed and date
  {
    // keep clear of the ledger buttons on the right
    float rightW = 0;
    ImGui::PushFont(fBold, 14.0f);
    for (int t = NW_PRODUCTION; t <= NW_NATIONS; t++) rightW += ImGui::CalcTextSize(NW_NAMES[t]).x + 28 * S;
    rightW += 12 * S + (pl >= 0 ? ImGui::CalcTextSize("Military").x + 28 * S : 0) + ImGui::CalcTextSize("Diplomacy").x + 68 * S;
    ImGui::PopFont();
    ImGui::PushFont(nullptr, 17.0f);
    float dateW = ImGui::CalcTextSize((dateStr(G->hour) + " \xC2\xB7 PAUSED").c_str()).x;
    ImGui::PopFont();
    float midW = 34 * S + 8 * S + 5 * 15 * S + 12 * S + dateW;
    float rightStart = A.W - rightW - 10 * S;
    float mid = A.W * 0.5f - 150 * S;
    float leftEnd = ImGui::GetItemRectMax().x + 20 * S;
    if (mid + midW > rightStart - 16 * S) mid = rightStart - 16 * S - midW;
    if (mid < leftEnd) mid = leftEnd;
    bool roomForPaused = mid + midW <= rightStart - 8 * S;
    ImGui::SetCursorScreenPos({mid, (h - 26 * S) / 2});
    ImGui::PushFont(fBold, 15.0f);
    if (button(A.paused ? "\xE2\x96\xB6" : "\xE2\x9D\x9A\xE2\x9D\x9A", B_TOP_ON, true, nullptr, 34 * S)) A.paused = !A.paused;
    ImGui::PopFont();
    tip("%s the game (Space)", A.paused ? "Resume" : "Pause");
    for (int s = 1; s <= 5; s++) {
      ImGui::SameLine(0, s == 1 ? 8 * S : 3 * S);
      ImVec2 p = ImGui::GetCursorScreenPos(); p.y = (h - 16 * S) / 2;
      ImGui::SetCursorScreenPos(p);
      ImGui::PushID(s);
      if (ImGui::InvisibleButton("spd", {12 * S, 16 * S})) { G->speed = s; A.paused = false; }
      bool hv = ImGui::IsItemHovered();
      ImGui::PopID();
      bool on = G->speed >= s;
      if (on) dl->AddRectFilledMultiColor(p, {p.x + 12 * S, p.y + 16 * S}, rgbU(0xf0, 0xd7, 0x8f), rgbU(0xf0, 0xd7, 0x8f), rgbU(0xc9, 0xa2, 0x4a), rgbU(0xc9, 0xa2, 0x4a));
      else dl->AddRectFilled(p, {p.x + 12 * S, p.y + 16 * S}, rgbU(0x2c, 0x0a, 0x10));
      dl->AddRect(p, {p.x + 12 * S, p.y + 16 * S}, hv ? GILT2 : rgbU(0x9c, 0x7a, 0x35), 1.5f * S);
      tip("Game speed %d of 5 (key %d) - about %.1f days per second", s, s, def.speeds[s] * HSTEP / 24.0);
    }
    ImGui::SameLine(0, 12 * S);
    ImGui::SetCursorPosY((h - 22 * S) / 2);
    ImGui::PushFont(nullptr, 17.0f);
    std::string ds = dateStr(G->hour) + (A.paused && roomForPaused ? " \xC2\xB7 PAUSED" : "");
    ImVec2 dp = ImGui::GetCursorScreenPos();
    dl->AddText({dp.x + 1, dp.y + 1}, rgbU(0, 0, 0, 200), ds.c_str());
    dl->AddText(dp, A.paused ? rgbU(0xff, 0xd2, 0x7a) : CREAM, ds.c_str());
    ImGui::Dummy(ImGui::CalcTextSize(ds.c_str()));
    ImGui::PopFont();
  }
  // right: ledgers, panels and menu
  {
    float bw = 0;
    std::vector<std::pair<std::string, int>> btns;
    ImGui::PushFont(fBold, 14.0f);
    for (int t = NW_PRODUCTION; t <= NW_NATIONS; t++) bw += ImGui::CalcTextSize(NW_NAMES[t]).x + 24 * S + 4 * S;
    bw += 12 * S;
    if (pl >= 0) bw += ImGui::CalcTextSize("Military").x + 28 * S;
    bw += ImGui::CalcTextSize("Diplomacy").x + 28 * S + 40 * S;
    ImGui::PopFont();
    ImGui::SetCursorScreenPos({A.W - bw - 10 * S, (h - 26 * S) / 2});
    for (int t = NW_PRODUCTION; t <= NW_NATIONS; t++) {
      if (t > NW_PRODUCTION) ImGui::SameLine(0, 4 * S);
      if (button(NW_NAMES[t], A.nw.tab == t ? B_TOP_ON : B_TOP)) openNW(t);
      tip("%s", NW_TIPS[t]);
    }
    ImGui::SameLine(0, 12 * S);
    if (pl >= 0) {
      if (button("Military", A.rightTab == RIGHT_MILITARY ? B_TOP_ON : B_TOP)) A.rightTab = A.rightTab == RIGHT_MILITARY ? RIGHT_NONE : RIGHT_MILITARY;
      tip("Military: raise armies at your cities, see training and select your armies");
      ImGui::SameLine(0, 4 * S);
    }
    if (button("Diplomacy", A.rightTab == RIGHT_DIPLOMACY ? B_TOP_ON : B_TOP)) A.rightTab = A.rightTab == RIGHT_DIPLOMACY ? RIGHT_NONE : RIGHT_DIPLOMACY;
    tip("Diplomacy: every nation, their opinion of you, alliances, pacts and truces");
    ImGui::SameLine(0, 4 * S);
    // the menu button: three drawn bars (the fonts have no "≡" glyph)
    bool openMenu = button("##menu", B_TOP, true, nullptr, 32 * S);
    {
      ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
      float cx = (a.x + b.x) / 2, cy = (a.y + b.y) / 2, hw = 7 * S, th = std::max(1.5f, 1.8f * S);
      ImU32 c = ImGui::IsItemHovered() ? rgbU(0x8a, 0x1e, 0x2a) : BUR2;   // same ink as the other top buttons' labels
      for (int i = -1; i <= 1; i++) dl->AddRectFilled({cx - hw, cy + i * 5 * S - th / 2}, {cx + hw, cy + i * 5 * S + th / 2}, c, th / 2);
    }
    if (openMenu) A.modal = MODAL_MENU;
    tip("Menu: save, load, help, quit (Esc)");
  }
  dl->ChannelsMerge();
  ImGui::End();
}

// ---------------- left panel: a province, a nation or the wilds ----------------
static void provEcon(int p) {
  int ow = G->owner[p]; const StateDef& st = states[PSTATE[p]];
  double tot = provPop(p);
  std::map<int, double> byT, byC;
  for (auto& x : G->pops[p]) { byT[x.t] += x.n; byC[x.c] += x.n; }
  auto [l, e] = provNeeds(p); double mil = provMil(p);
  kv("State");
  ImGui::PushID("st");
  if (ImGui::Selectable(st.name.c_str(), false, 0, ImGui::CalcTextSize(st.name.c_str()))) { A.nw.scopeKind = 1; A.nw.scopeS = st.id; A.nw.open.insert(st.id); openNW(NW_POPULATION, false); }
  ImGui::PopID();
  if (G->owner[st.p] != ow) small(MUTED, "(city held by %s)", cname(G->owner[st.p]).c_str());
  char hd[128]; snprintf(hd, sizeof hd, "Population  %s", fmtPop(tot).c_str()); sh(hd);
  small(MUTED, "Occupations");
  { std::vector<std::pair<double, ImU32>> parts; std::vector<std::string> labels;
    for (size_t t = 0; t < popTypes.size(); t++) { parts.push_back({byT[(int)t], col(popTypes[t].col)}); labels.push_back(popTypes[t].name); }
    stackBar(parts, labels); }
  small(MUTED, "Cultures");
  { std::vector<std::pair<double, int>> cs; for (auto& kv : byC) cs.push_back({kv.second, kv.first});
    std::sort(cs.begin(), cs.end(), [](auto& a, auto& b) { return a.first > b.first; });
    std::vector<std::pair<double, ImU32>> parts; std::vector<std::string> labels;
    for (auto& c : cs) { parts.push_back({c.first, col(ccol(c.second))}); labels.push_back(countries[c.second].culture + (c.second == ow ? "" : " (foreign)")); }
    stackBar(parts, labels); }
  ImGui::Dummy({1, 2 * S});
  int g = RGO[p], wt = workerType(p);
  kv("Produces"); chip(goods[g].col); ImGui::SameLine(0, 0); text(INK, "%s \xC2\xB7 %.1f/month", goods[g].name.c_str(), PRODRGO[p]);
  ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 88 * S); small(MUTED, "(%s)", popTypes[wt].name.c_str());
  kv("Needs met"); text(INK, "life"); same(); text(needCol(l), "%s", pct(l).c_str()); same(); text(INK, "\xC2\xB7 everyday"); same(); text(needCol(e), "%s", pct(e).c_str());
  kv("Unrest"); text(milCol(mil), "%.1f", mil); same(); text(INK, "/ 10"); if (mil >= 5) { same(); text(NEG, "- revolt brewing"); }
  double out = 0, in = 0; for (auto& m : G->migr) { if (m.a == p) out += m.n; if (m.b == p) in += m.n; }
  if (out > 0 || in > 0) {
    kv("Migration"); ImGui::BeginGroup();
    if (out > 0) text(NEG, "-%s left", fmtPop(out).c_str());
    if (in > 0) text(POS, "+%s arrived", fmtPop(in).c_str());
    small(MUTED, VIEW.mode == MODE_POPULATION ? "arrows on the map" : "see the Population map");
    ImGui::EndGroup();
  }
  if (isCityProv(p)) {
    sh(("Industry of " + st.name).c_str());
    if (G->fac[p].empty()) small(MUTED, "No factories.");
    for (auto& f : G->fac[p]) {
      const FactoryDef& F = factories[f.type];
      chip(goods[F.out].col); ImGui::SameLine(0, 0); text(INK, "%s%s", F.name.c_str(), f.lvl > 1 ? (" \xC3\x97" + std::to_string(f.lvl)).c_str() : "");
      same(8 * S); small(MUTED, "staff %s", pct(f.staffed).c_str()); ImGui::SameLine(); text(f.profit >= 0 ? POS : NEG, "%s", sgn(f.profit).c_str());
    }
    for (auto& b : G->c[ow].builds) if (b.p == p) {
      text(INK, "Building %s", factories[b.type].name.c_str()); same(); meter(1 - b.days / b.total, BUR); same(); small(MUTED, "%dd", (int)std::max(0.0, b.days));
    }
    if (G->player >= 0 && ow == G->player) {
      if (button("Build a factory here\xE2\x80\xA6")) { A.nw.buildState = CITYSTATE[p]; openNW(NW_PRODUCTION, false); }
    }
  } else small(MUTED, "Factories can only be built in cities - this province's people work in the factories of %s.", st.name.c_str());
}
static void countryPanel(int k) {
  const CState& c = G->c[k]; int pl = G->player;
  ImVec2 p0 = ImGui::GetCursorScreenPos();
  if (!c.alive) { chip(ccol(k)); ImGui::SameLine(); ph(cname(k).c_str()); small(MUTED, "This nation no longer exists."); return; }
  chip(ccol(k), 16 * S); ImGui::SameLine(0, 4 * S);
  ph((cname(k) + (k == pl ? "  (you)" : "")).c_str());
  (void)p0;
  auto ps = provsOf(k); auto allies = alliesOf(k); auto en = enemiesOf(k);
  double n = 0, mil = 0, acc = 0;
  for (int p = 0; p < NP; p++) if (G->owner[p] == k) for (auto& x : G->pops[p]) { n += x.n; mil += x.mil * x.n; if (x.c == k) acc += x.n; }
  mil = n ? mil / n : 0;
  int nst = 0; for (auto& st : states) if (G->owner[st.p] == k) nst++;
  kv("Personality"); if (k == pl) { ImGui::PushFont(fItalic, 0.0f); text(INK, "Player"); ImGui::PopFont(); } else { text(INK, "%s", pers[c.pers].key.c_str()); }
  kv("Provinces"); text(INK, "%d", (int)ps.size());
  kv("Population"); text(INK, "%s \xC2\xB7 %s %s", fmtPop(n).c_str(), pct(acc / std::max(1.0, n)).c_str(), countries[k].culture.c_str());
  kv("States"); text(INK, "%d", nst);
  kv("Unrest"); text(milCol(mil), "%.1f", mil); same(); text(INK, "/ 10");
  kv("Capital"); text(INK, "%s", provs[c.capital].name.c_str());
  kv("Armies"); text(INK, "%d \xC2\xB7 strength %d", dotCount(k), jsRound(dotStrength(k)));
  kv("Cities"); text(INK, "%d held of %d", (int)citiesOf(k, true).size(), (int)citiesOf(k, false).size());
  kv("Treasury"); text(INK, "%s", fmtK(c.gold).c_str()); same(); icon(IC_GOLD); same(); text(INK, "\xC2\xB7 %s", fmtK(c.mp).c_str()); same(); icon(IC_MEN);
  auto list = [&](const char* label, const std::vector<int>& ks) {
    kv(label); ImGui::BeginGroup(); for (int x : ks) nationLink(x); ImGui::EndGroup();
  };
  if (!allies.empty()) list("Allies", allies);
  if (!en.empty()) list("At war with", en);
  if (pl >= 0 && k != pl) {
    int theirs = jsRound(rel(k, pl)), ours = jsRound(rel(pl, k));
    sh("Relations");
    text(INK, "Their opinion of us:"); same(); text(theirs >= 0 ? POS : NEG, "%+d", theirs); same(); text(INK, "\xC2\xB7 ours: %+d", ours);
    bool any = false;
    if (atWar(pl, k)) { tag("At war", rgbU(0x8e, 0x1f, 0x17)); any = true; }
    else if (isAlly(pl, k)) { tag("Allied", rgbU(0x2f, 0x52, 0x87)); any = true; }
    if (hasNap(pl, k)) { if (any) same(); tag("Non-aggression pact", rgbU(0x2b, 0x68, 0x70)); any = true; }
    if (truceUntil(pl, k) > 0) { if (any) same(); tag(("Truce until " + dateStr(truceUntil(pl, k), true)).c_str(), rgbU(0x8a, 0x6c, 0x14)); }
    ImGui::Dummy({1, 3 * S});
    float w = ImGui::GetContentRegionAvail().x;
    auto& imp = G->c[pl].improve; bool impr = std::find(imp.begin(), imp.end(), k) != imp.end();
    if (button(impr ? "Stop improving relations" : "Improve relations", B_LEATHER, true, impr ? nullptr : "1 gold a month", w)) {
      if (impr) imp.erase(std::find(imp.begin(), imp.end(), k));
      else if (imp.size() < 3) imp.push_back(k);
      else toast("You can improve relations with at most 3 nations at once.", "bad");
    }
    if (isAlly(pl, k)) { if (button("Break alliance", B_LEATHER, true, nullptr, w)) breakAlliance(pl, k); }
    else if (button("Propose alliance", B_LEATHER, !atWar(pl, k), nullptr, w)) {
      if (aiAcceptAlliance(k, pl)) { makeAlliance(pl, k); toast(cname(k) + " accepted our alliance!", "good"); }
      else toast(cname(k) + " declined the alliance (opinion too low or other commitments).", "bad");
    }
    if (hasNap(pl, k)) { if (button("Cancel non-aggression pact", B_LEATHER, true, nullptr, w)) cancelNap(pl, k); }
    else if (button("Propose non-aggression pact", B_LEATHER, !atWar(pl, k) && !isAlly(pl, k), nullptr, w)) {
      if (aiAcceptNap(k, pl)) { makeNap(pl, k); toast(cname(k) + " signed a non-aggression pact.", "good"); }
      else toast(cname(k) + " declined the pact.", "bad");
    }
    if (atWar(pl, k)) { if (button("Negotiate peace\xE2\x80\xA6", B_GOLD, true, nullptr, w)) { computeWarScores(); openPeace(k); } }
    else {
      std::string why = canDeclareWar(pl, k);
      if (button("Declare war", B_RED, why.empty(), nullptr, w)) { A.warTarget = k; A.modal = MODAL_WAR; }
      if (!why.empty()) { tipWrapped(why); small(MUTED, "%s", why.c_str()); }
    }
  }
  if (pl < 0) {
    float w = ImGui::GetContentRegionAvail().x;
    ImGui::Dummy({1, 3 * S});
    if (button(VIEW.viewer == k ? "Stop viewing" : ("View diplomacy as " + cname(k)).c_str(), B_LEATHER, true, nullptr, w)) { VIEW.viewer = VIEW.viewer == k ? -1 : k; R::markAll(); }
    if (button(("Play as " + cname(k)).c_str(), B_GOLD, true, nullptr, w)) {
      G->player = k; VIEW.viewer = -1; A.rightTab = RIGHT_MILITARY; A.leftKind = LEFT_COUNTRY; A.leftK = k; A.paused = true; R::markAll();
      toast("You now lead " + cname(k) + ".");
    }
  }
}
static void leftPanel() {
  if (A.leftKind == LEFT_NONE) return;
  float w = 290 * S;
  ImGui::SetNextWindowSizeConstraints({w, 0}, {w, std::max(200.f * S, A.H - 290 * S)});
  beginPanel("##left", {10 * S, 58 * S}, {0, 0}, ImGuiWindowFlags_AlwaysAutoResize);
  ImGui::PushFont(nullptr, 13.5f);
  if (closeButton("##xl")) { A.leftKind = LEFT_NONE; VIEW.sel = -1; }
  if (A.leftKind == LEFT_WILD) { ph("Wilderness"); textWrapped(MUTED, "Untamed land beyond the realms. It cannot be colonized for now."); }
  else if (A.leftKind == LEFT_PROV && A.leftP >= 0) {
    int p = A.leftP, ow = G->owner[p];
    std::string title = (G->c[ow].capital == p ? "\xE2\x98\x85 " : "") + provs[p].name;
    ph(title.c_str());
    kv("Owner"); nationLink(ow);
    std::vector<int> cnt(NA, 0); for (int c : provCells[p]) { int x = CTRL[c] - 1; if (x >= 0) cnt[x]++; }
    for (int x = 0; x < NA; x++) if (x != OWNI[p] && cnt[x]) { kv("Occupied"); text(INK, "%d%% by", jsRound(cnt[x] * 100.0 / provCells[p].size())); same(); nationLink(x); }
    kv("Terrain"); text(INK, "%s", terrains[provs[p].terrain].name.c_str());
    int ci = cityIn(p);
    if (ci >= 0) {
      kv("City"); text(INK, "%s%s", cities[ci].name.c_str(), cities[ci].cap ? " (capital)" : "");
      if (CITYCTRL[ci] != OWNI[p] && CITYCTRL[ci] >= 0) { ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 88 * S); text(NEG, "held by %s", cname(CITYCTRL[ci]).c_str()); }
    }
    provEcon(p);
    ImGui::Dummy({1, 2 * S});
    small(MUTED, "Provinces only matter at the peace table - in war, land belongs to whoever's armies have walked over it.");
    if (G->player >= 0 && ci >= 0 && CITYCTRL[ci] == G->player) {
      char sub[96]; snprintf(sub, sizeof sub, "%d gold \xC2\xB7 %s men \xC2\xB7 %d days", (int)def.dotCost, fmtK(def.dotMen).c_str(), (int)def.dotDays);
      if (button("Raise army here", B_LEATHER, canRecruit(G->player), sub)) {
        if (recruit(G->player, ci)) toast("Army raising at " + cities[ci].name + ".");
        else toast(G->c[G->player].mp < def.dotMen ? "Not enough manpower." : "Not enough gold.", "bad");
      }
    }
    if (button(("View " + cname(ow) + " \xE2\x80\xBA").c_str(), B_GHOST)) openCountry(ow);
  } else if (A.leftKind == LEFT_COUNTRY && A.leftK >= 0) countryPanel(A.leftK);
  ImGui::PopFont();
  endPanel();
}

// ---------------- right panel: military or diplomacy ----------------
static void rightPanel() {
  int pl = G->player;
  if (A.rightTab == RIGHT_NONE || (A.rightTab == RIGHT_MILITARY && pl < 0)) return;
  float w = 340 * S;
  ImGui::SetNextWindowSizeConstraints({w, 0}, {w, std::max(200.f * S, A.H - 150 * S)});
  beginPanel("##right", {A.W - 10 * S, 58 * S}, {0, 0}, ImGuiWindowFlags_AlwaysAutoResize, {1, 0});
  ImGui::PushFont(nullptr, 14.0f);
  if (closeButton("##xr")) A.rightTab = RIGHT_NONE;
  if (A.rightTab == RIGHT_MILITARY) {
    CState& c = G->c[pl];
    ph("Army");
    small(MUTED, "Income %.1f \xC2\xB7 upkeep %.1f per month", c.inc, c.upk);
    small(MUTED, "Each army costs %d gold and %s soldiers, trains for %d days and costs about %.1f gold a month. Healing wounded armies also uses soldiers.", (int)def.dotCost, fmtK(def.dotMen).c_str(), (int)def.dotDays, armyCost(pl));
    text(INK, "Soldiers at home:"); same(); ImGui::PushFont(fBold, 0.0f); text(INK, "%s", fmtK(c.mp).c_str()); ImGui::PopFont(); same(); small(c.mpInc >= 0 ? POS : NEG, "(%s%s last month)", c.mpInc >= 0 ? "+" : "", fmtK(c.mpInc).c_str());
    sh("Raise armies at a city");
    auto own = citiesOf(pl, true);
    if (own.empty()) textWrapped(MUTED, "We hold no cities - we cannot raise armies!");
    for (int ci : own) {
      ImGui::PushID(ci);
      int q = 0; for (auto& it : c.queue) if (it.city == ci) q++;
      float x0 = ImGui::GetCursorPosX(), avail = ImGui::GetContentRegionAvail().x;
      text(INK, "%s%s", cities[ci].p == c.capital ? "\xE2\x98\x85 " : "", cities[ci].name.c_str());
      if (q) { same(); small(MUTED, "(%d training)", q); }
      ImGui::SameLine(x0 + avail - 112 * S);
      if (button("+1", B_MINI, canRecruit(pl))) { if (recruit(pl, ci)) toast("Army raising at " + cities[ci].name + "."); else toast(c.mp < def.dotMen ? "Not enough manpower." : "Not enough gold.", "bad"); }
      ImGui::SameLine(0, 3 * S);
      if (button("+5", B_MINI, c.gold >= def.dotCost * 5 && c.mp >= def.dotMen * 5)) { int n = 0; for (int i = 0; i < 5; i++) if (recruit(pl, ci)) n++; toast(std::to_string(n) + " armies raising at " + cities[ci].name + "."); }
      ImGui::SameLine(0, 3 * S);
      if (button("View", B_MINI)) gotoCity(ci);
      ImGui::PopID();
    }
    if (!c.queue.empty()) {
      sh("Training");
      for (size_t i = 0; i < c.queue.size(); i++) {
        auto& it = c.queue[i]; ImGui::PushID((int)i + 5000);
        float x0 = ImGui::GetCursorPosX(), avail = ImGui::GetContentRegionAvail().x;
        text(INK, "%s", cities[it.city].name.c_str());
        ImGui::SameLine(x0 + avail * 0.45f); meter(1 - it.days / it.total, BUR, avail * 0.3f);
        ImGui::SameLine(); small(MUTED, "%dd", (int)it.days);
        ImGui::SameLine(x0 + avail - 22 * S);
        if (button("\xC3\x97", B_MINI)) { cancelRecruit(pl, (int)i); ImGui::PopID(); break; }
        ImGui::PopID();
      }
    }
    int n = 0, idle = 0, hurt = 0;
    for (auto& d : G->dots) if (d->oi == pl) { n++; if (d->path.empty()) idle++; if (d->hp < 50) hurt++; }
    sh("Armies");
    text(INK, "%d armies \xC2\xB7 %d idle \xC2\xB7 %d badly hurt", n, idle, hurt);
    auto selWhere = [&](auto pred) { VIEW.selDots.clear(); for (auto& d : G->dots) if (d->oi == pl && pred(*d)) VIEW.selDots.insert(d->id); };
    if (button("Select all", B_MINI)) selWhere([](const Dot&) { return true; });
    same(3 * S); if (button("Select idle", B_MINI)) selWhere([](const Dot& d) { return d.path.empty(); });
    same(3 * S); if (button("Select hurt", B_MINI)) selWhere([](const Dot& d) { return d.hp < 50; });
    small(MUTED, "Click an army, or Shift-drag a box, to select. Right-click to move; right-drag to spread armies along a line. Armies paint the land they cross, heal inside your territory and starve if cut off from your cities.");
  } else {
    ph("Diplomacy");
    int me = meOrViewer();
    std::vector<int> list; for (int k = 0; k < NCT; k++) if (k != pl) list.push_back(k);
    std::stable_sort(list.begin(), list.end(), [](int a, int b) { return nationPop(a) > nationPop(b); });
    if (ImGui::BeginTable("##dip", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH)) {
      ImGui::TableSetupColumn("Nation", ImGuiTableColumnFlags_WidthStretch);
      ImGui::TableSetupColumn(me >= 0 ? "Opinion" : "Army", ImGuiTableColumnFlags_WidthFixed, 62 * S);
      ImGui::TableSetupColumn("Status", ImGuiTableColumnFlags_WidthFixed, 110 * S);
      ImGui::PushStyleColor(ImGuiCol_Text, v4(BUR));
      ImGui::TableHeadersRow();
      ImGui::PopStyleColor();
      for (int k : list) {
        ImGui::TableNextRow(); ImGui::TableNextColumn();
        ImGui::PushID(k);
        const CState& c = G->c[k];
        if (!c.alive) { chip(ccol(k)); ImGui::SameLine(0, 0); text(MUTED, "%s", cname(k).c_str()); ImGui::TableNextColumn(); text(MUTED, "-"); ImGui::TableNextColumn(); text(MUTED, "Gone"); ImGui::PopID(); continue; }
        ImVec2 rp = ImGui::GetCursorScreenPos();
        if (ImGui::Selectable("##row", false, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap, {0, ImGui::GetTextLineHeight()})) openCountry(k);
        ImGui::SetCursorScreenPos(rp);
        chip(ccol(k)); ImGui::SameLine(0, 0); text(INK, "%s", cname(k).c_str());
        ImGui::TableNextColumn();
        if (me >= 0 && k != me) { int op = jsRound(rel(k, me)); text(op >= 0 ? POS : NEG, "%+d", op); }
        else text(INK, "%d", dotCount(k));
        ImGui::TableNextColumn();
        bool first = true;
        auto tg = [&](const char* s, ImU32 c) { if (!first) same(2 * S); first = false; tag(s, c); };
        if (me >= 0 && k != me) {
          if (atWar(me, k)) tg("War", rgbU(0x8e, 0x1f, 0x17));
          if (isAlly(me, k)) tg("Ally", rgbU(0x2f, 0x52, 0x87));
          if (hasNap(me, k)) tg("NAP", rgbU(0x2b, 0x68, 0x70));
          if (truceUntil(me, k) > 0) tg("Truce", rgbU(0x8a, 0x6c, 0x14));
          if (pl >= 0) { auto& im = G->c[pl].improve; if (std::find(im.begin(), im.end(), k) != im.end()) tg("\xE2\x96\xB2", rgbU(0x3a, 0x6a, 0x2a)); }
        } else if (!enemiesOf(k).empty()) tg("At war", rgbU(0x8e, 0x1f, 0x17));
        ImGui::PopID();
      }
      ImGui::EndTable();
    }
    small(MUTED, "Click a nation for diplomatic actions.");
  }
  ImGui::PopFont();
  endPanel();
}

// ---------------- the bar for the selected armies ----------------
static void divBar() {
  int pl = G->player; if (pl < 0 || VIEW.selDots.empty()) return;
  std::vector<Dot*> sel; for (auto& d : G->dots) if (VIEW.selDots.count(d->id)) sel.push_back(d.get());
  if (sel.empty()) return;
  double hp = 0; int eng = 0; for (Dot* d : sel) { hp += d->hp; if (d->eng) eng++; }
  long long men = jsRound(hp * def.dotMen / 100); hp /= sel.size();
  beginPanel("##div", {A.W / 2.f, A.H - 12 * S}, {0, 0}, ImGuiWindowFlags_AlwaysAutoResize, {0.5f, 1});
  ImGui::PushFont(fBold, 15.0f); text(INK, "%d arm%s selected", (int)sel.size(), sel.size() > 1 ? "ies" : "y"); ImGui::PopFont();
  same(14 * S); text(INK, "Men"); same(); meter(hp / 100, rgbU(0x5f, 0xd3, 0x5f), 90 * S); same();
  text(INK, "%s / %s", withCommas(men).c_str(), withCommas((long long)(sel.size() * def.dotMen)).c_str());
  if (eng) { same(10 * S); text(NEG, "%d in battle", eng); }
  same(14 * S); ImGui::PushFont(nullptr, 13.0f); text(MUTED, "Right-click: move \xC2\xB7 right-drag: form a line"); ImGui::PopFont();
  if (button("Halt")) for (Dot* d : sel) d->path.clear();
  same(); if (button("Deselect")) VIEW.selDots.clear();
  same(); if (button("Disband", B_RED)) A.modal = MODAL_DISBAND;
  endPanel();
}

// ---------------- log and toasts ----------------
// a small chevron pointing up (folded: click to open) or down (open: click to fold)
static void chevron(ImDrawList* dl, ImVec2 c, float r, bool up, ImU32 col) {
  float d = up ? -1 : 1;
  dl->AddLine({c.x - r, c.y - d * r * 0.5f}, {c.x, c.y + d * r * 0.5f}, col, 2 * S);
  dl->AddLine({c.x, c.y + d * r * 0.5f}, {c.x + r, c.y - d * r * 0.5f}, col, 2 * S);
}
static void logBox() {
  if (G->log.empty()) return;
  if (A.logCollapsed) {
    // folded: just a tab with the title and the newest line's date
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {8 * S, 5 * S});
    beginPanel("##logtab", {10 * S, A.H - 12 * S}, {0, 0}, ImGuiWindowFlags_AlwaysAutoResize, {0, 1});
    ImGui::PopStyleVar();
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::PushFont(fBold, 14.0f);
    ImVec2 ts = ImGui::CalcTextSize("Chronicle");
    float bw = ts.x + 30 * S, bh = std::max(ts.y, 18 * S);
    bool clicked = ImGui::InvisibleButton("##logopen", {bw, bh});
    bool hv = ImGui::IsItemHovered();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImU32 c = hv ? rgbU(0x8a, 0x1e, 0x2a) : BUR2;
    chevron(dl, {p.x + 8 * S, p.y + bh / 2}, 5 * S, true, c);
    dl->AddText({p.x + 22 * S, p.y + (bh - ts.y) / 2}, c, "Chronicle");
    ImGui::PopFont();
    if (hv) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    tip("Show the chronicle of events");
    if (clicked) { A.logCollapsed = false; saveSettings(); }
    endPanel();
    return;
  }
  float w = 340 * S, h = 190 * S;
  beginPanel("##log", {10 * S, A.H - 12 * S}, {w, h}, 0, {0, 1});
  {
    // header: title on the left, fold button on the right
    ImVec2 p = ImGui::GetCursorScreenPos(); float aw = ImGui::GetContentRegionAvail().x;
    ImGui::PushFont(fBold, 14.0f); text(BUR, "Chronicle"); ImGui::PopFont();
    float s = 20 * S;
    ImVec2 back = ImGui::GetCursorScreenPos();
    ImGui::SetCursorScreenPos({p.x + aw - s, p.y - 1 * S});
    bool clicked = ImGui::InvisibleButton("##logfold", {s, s});
    bool hv = ImGui::IsItemHovered();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (hv) { dl->AddRectFilled({p.x + aw - s, p.y - 1 * S}, {p.x + aw, p.y - 1 * S + s}, rgbU(107, 28, 37, 25), 2 * S); ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); }
    chevron(dl, {p.x + aw - s / 2, p.y - 1 * S + s / 2}, 5 * S, false, hv ? rgbU(0x8a, 0x1e, 0x2a) : BUR2);
    tip("Fold the chronicle away");
    if (clicked) { A.logCollapsed = true; saveSettings(); }
    ImGui::SetCursorScreenPos(back);
  }
  ImGui::PushFont(nullptr, 13.0f);
  ImGui::BeginChild("##logc", {0, 0});
  int n = 0;
  for (auto it = G->log.rbegin(); it != G->log.rend() && n < 60; ++it, ++n) {
    const LogEntry& e = *it;
    ImU32 c = e.type == "war" ? rgbU(0x8e, 0x1a, 0x12) : e.type == "cap" ? rgbU(0x8a, 0x3a, 0x12) : e.type == "peace" ? rgbU(0x23, 0x55, 0x8a)
            : e.type == "good" ? rgbU(0x2f, 0x6b, 0x24) : e.type == "bad" ? rgbU(0x8a, 0x5a, 0x0a) : INK2;
    ImGui::PushFont(nullptr, 11.5f); text(MUTED, "%s", dateStr(e.h, true).c_str()); ImGui::PopFont();
    ImGui::SameLine(); textWrapped(c, "%s", e.text.c_str());
  }
  ImGui::EndChild();
  ImGui::PopFont();
  endPanel();
}
static void toasts() {
  float y = 56 * S;
  int i = 0;
  for (auto& t : A.toasts) {
    double age = A.now - t.t0; float a = age > 4.5 ? (float)std::max(0.0, 1 - (age - 4.5) / 0.7) : 1;
    ImGui::SetNextWindowBgAlpha(a);
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, a);
    char id[32]; snprintf(id, sizeof id, "##toast%d", i++);
    ImGui::SetNextWindowSizeConstraints({0, 0}, {std::min(620 * S, A.W - 40 * S), 400 * S});
    beginPanel(id, {A.W / 2.f, y}, {0, 0}, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoFocusOnAppearing, {0.5f, 0});
    ImU32 c = t.type == "war" ? rgbU(0x7d, 0x16, 0x10) : t.type == "peace" ? rgbU(0x23, 0x55, 0x8a) : t.type == "bad" ? rgbU(0x7a, 0x4b, 0x06) : t.type == "good" ? POS : INK;
    ImGui::PushFont(nullptr, 15.0f);
    ImGui::PushTextWrapPos(std::min(580 * S, A.W - 80 * S));
    text(c, "%s", t.text.c_str());
    ImGui::PopTextWrapPos();
    ImGui::PopFont();
    y += ImGui::GetWindowHeight() + 6 * S;
    endPanel();
    ImGui::PopStyleVar();
  }
}

// ---------------- the tooltip over the map ----------------
static void row(const char* l, const std::function<void()>& v) {
  ImGui::TableNextRow(); ImGui::TableNextColumn(); text(MUTED, "%s", l); ImGui::TableNextColumn(); v();
}
void drawMapTooltip() {
  Vector2 m = GetMousePosition();
  int p = R::provAtScreen(m.x, m.y);
  if (p < -1) return;
  ImGui::PushStyleColor(ImGuiCol_PopupBg, v4(rgbU(0xf3, 0xea, 0xd4, 245)));
  ImGui::PushStyleColor(ImGuiCol_Border, v4(BUR));
  ImGui::BeginTooltip();
  ImGui::PushFont(nullptr, 13.5f);
  if (p == -1) { ImGui::PushFont(fBold, 0.0f); text(INK, "Wilderness"); ImGui::PopFont(); same(); small(MUTED, "impassable"); }
  else {
    Vector2 w = R::toWorld(m.x, m.y);
    int c = cellOf(w.x, w.y), held = CTRL[c] - 1;
    int f = FLAGS[clampv((int)w.y, 0, MH - 1) * MW + clampv((int)w.x, 0, MW - 1)];
    int lt = MF::terrainAt(w.x, w.y); if (lt == TR_MOUNTAINS) lt = TR_HILLS;
    std::string ter = (f & 8) ? "Impassable mountains" : (f & 4) ? "Mountain slopes" : (f & 1) ? "River" : terrains[lt].name;
    Dot* dh = R::dotAt(w.x, w.y);
    if (dh) {
      chip(ccol(dh->oi)); ImGui::SameLine(0, 0); ImGui::PushFont(fBold, 0.0f); text(INK, "%s army", cname(dh->oi).c_str()); ImGui::PopFont();
      if (ImGui::BeginTable("##tt", 2)) {
        row("Men", [&] { text(INK, "%s / %s", withCommas(jsRound(dh->hp * def.dotMen / 100)).c_str(), withCommas((long long)def.dotMen).c_str()); });
        if (dh->eng) row("", [] { text(NEG, "In battle"); });
        row("Here", [&] { text(INK, "%s", ter.c_str()); });
        ImGui::EndTable();
      }
    } else {
      int ow = G->owner[p]; const StateDef& st = states[PSTATE[p]]; int md = VIEW.mode, viewer = meOrViewer();
      chip(ccol(ow)); ImGui::SameLine(0, 0); ImGui::PushFont(fBold, 0.0f); text(INK, "%s", provs[p].name.c_str()); ImGui::PopFont();
      same(6 * S); small(MUTED, "%s", cname(ow).c_str());
      if (held >= 0 && held != OWNI[p]) { same(); small(NEG, "\xC2\xB7 held by %s", cname(held).c_str()); }
      double pop = provPop(p);
      if (ImGui::BeginTable("##tt", 2)) {
        ImGui::TableSetupColumn("a", ImGuiTableColumnFlags_WidthFixed, 120 * S); ImGui::TableSetupColumn("b", ImGuiTableColumnFlags_WidthFixed, 170 * S);
        if (md == MODE_POLITICAL) {
          row("State", [&] { text(INK, "%s", st.name.c_str()); });
          if (isCityProv(p)) row("City", [&] { text(INK, "%s%s", cities[st.city].name.c_str(), st.p == G->c[ow].capital ? " \xE2\x98\x85" : ""); });
          row("Population", [&] { text(INK, "%s", fmtPop(pop).c_str()); });
          row("Province terrain", [&] { text(INK, "%s", terrains[provs[p].terrain].name.c_str()); });
          row("Here", [&] { text(INK, "%s", ter.c_str()); });
        } else if (md == MODE_TERRAIN) {
          const TerrainDef& T = terrains[provs[p].terrain];
          row("Province terrain", [&] { text(INK, "%s", T.name.c_str()); });
          row("Here", [&] { text(INK, "%s", ter.c_str()); });
          row("Movement", [&] { text(INK, "%s", pct(T.move).c_str()); });
          row("Defence", [&] { text(INK, "\xC3\x97%.2f", T.def); });
        } else if (md == MODE_DIPLOMATIC) {
          if (viewer >= 0 && viewer != ow) {
            row("Status", [&] { if (atWar(viewer, ow)) text(NEG, "At war"); else text(INK, "%s", isAlly(viewer, ow) ? "Allied" : hasNap(viewer, ow) ? "Non-aggression pact" : truceUntil(viewer, ow) > 0 ? "Truce" : "At peace"); });
            row("Their opinion", [&] { text(INK, "%s", sgn(rel(ow, viewer), 0).c_str()); });
          } else {
            auto names = [](const std::vector<int>& ks, const char* none) { std::string s; for (size_t i = 0; i < ks.size(); i++) s += (i ? ", " : "") + cname(ks[i]); return s.empty() ? std::string(none) : s; };
            row("Allies", [&] { text(INK, "%s", names(alliesOf(ow), "none").c_str()); });
            row("At war with", [&] { text(INK, "%s", names(enemiesOf(ow), "nobody").c_str()); });
          }
        } else if (md == MODE_STATE) {
          int so = G->owner[st.p]; auto core = stateCore(st.id);
          row("State", [&] { ImGui::PushFont(fBold, 0.0f); text(INK, "%s", st.name.c_str()); ImGui::PopFont(); });
          row("Held by", [&] { text(INK, "%s", cname(so).c_str()); if (so != ow) small(MUTED, "(this province: %s)", cname(ow).c_str()); });
          row("Provinces", [&] { if (st.provs.size() != core.size()) text(INK, "%d of %d", (int)core.size(), (int)st.provs.size()); else text(INK, "%d", (int)core.size()); });
          row("People", [&] { text(INK, "%s", fmtPop(statePop(st.id, so)).c_str()); });
          row("Industry", [&] {
            if (G->fac[st.p].empty()) text(INK, "none");
            for (auto& f : G->fac[st.p]) text(INK, "%s%s", factories[f.type].name.c_str(), f.lvl > 1 ? (" \xC3\x97" + std::to_string(f.lvl)).c_str() : "");
          });
        } else if (md == MODE_POPULATION) {
          std::map<int, double> byT; double dn = 0; for (auto& x : G->pops[p]) { byT[x.t] += x.n; dn += x.dn; }
          row("Population", [&] { ImGui::PushFont(fBold, 0.0f); text(INK, "%s", fmtPop(pop).c_str()); ImGui::PopFont(); same(); small(dn >= 0 ? POS : NEG, "%s%s/month", dn >= 0 ? "+" : "", fmtPop(dn).c_str()); });
          row("Density", [&] { text(INK, "%.1f per sq. mile", pop / std::max(1.0, provs[p].area)); });
          for (size_t t = 0; t < popTypes.size(); t++) if (byT[(int)t] > 0) row(popTypes[t].name.c_str(), [&] { text(INK, "%s", fmtPop(byT[(int)t]).c_str()); });
        } else if (md == MODE_CULTURE) {
          std::map<int, double> byC; for (auto& x : G->pops[p]) byC[x.c] += x.n;
          std::vector<std::pair<double, int>> cs; for (auto& kv : byC) cs.push_back({kv.second, kv.first});
          std::sort(cs.begin(), cs.end(), [](auto& a, auto& b) { return a.first > b.first; });
          for (size_t i = 0; i < cs.size() && i < 4; i++) {
            ImGui::TableNextRow(); ImGui::TableNextColumn(); chip(ccol(cs[i].second)); ImGui::SameLine(0, 0); text(INK, "%s", countries[cs[i].second].culture.c_str());
            if (cs[i].second != ow) { same(); ImGui::PushFont(nullptr, 12.0f); text(WARN, "foreign"); ImGui::PopFont(); }
            ImGui::TableNextColumn(); text(INK, "%s", pct(cs[i].first / std::max(1.0, pop)).c_str());
          }
        } else if (md == MODE_UNREST) {
          double mil = provMil(p); auto [l, e] = provNeeds(p);
          row("Militancy", [&] { text(milCol(mil), "%.1f", mil); same(); text(INK, "/ 10"); });
          row("Life needs", [&] { text(needCol(l), "%s", pct(l).c_str()); });
          row("Everyday needs", [&] { text(needCol(e), "%s", pct(e).c_str()); });
          if (mil >= 5) row("", [] { text(NEG, "Revolt brewing!"); });
        } else if (md == MODE_RESOURCES) {
          int g = RGO[p]; double pr = G->market.price[g], d = pr - G->market.prev[g];
          row("Produces", [&] { chip(goods[g].col); ImGui::SameLine(0, 0); text(INK, "%s", goods[g].name.c_str()); });
          row("Output", [&] { text(INK, "%.1f a month", PRODRGO[p]); });
          row("Price", [&] { text(INK, "%.2f", pr); same(); if (std::abs(d) < 0.01) text(MUTED, "-"); else text(d > 0 ? POS : NEG, d > 0 ? "\xE2\x96\xB2" : "\xE2\x96\xBC"); });
          row("Worth", [&] { text(INK, "%.1f", PRODRGO[p] * pr); same(); icon(IC_GOLD); same(); text(INK, "a month"); });
        }
        ImGui::EndTable();
      }
    }
  }
  ImGui::PopFont();
  ImGui::EndTooltip();
  ImGui::PopStyleColor(2);
}

void drawHud() {
  if (!G) return;
  topBar();
  leftPanel();
  rightPanel();
  divBar();
  logBox();
  drawNationWindow();
  drawWarIcons();
  drawWarPanel();
  drawDock();
  toasts();
}
