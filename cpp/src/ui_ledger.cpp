// The nation ledgers: production, budget, trade, population and the ranking of nations.
#include "ui.h"
#include "script.h"
#include "imgui_internal.h"
#include <algorithm>
#include <cstdio>

using namespace D;
using namespace UI;

int nwNation() {
  if (G->player >= 0) return G->player;
  if (VIEW.viewer >= 0) return VIEW.viewer;
  if (A.nw.k >= 0 && G->c[A.nw.k].alive) return A.nw.k;
  for (int k = 0; k < NCT; k++) if (G->c[k].alive) return k;
  return 0;
}
void openNW(int tab, bool toggle) {
  if (A.nw.types.empty()) for (size_t t = 0; t < popTypes.size(); t++) A.nw.types.insert((int)t);
  if (toggle && A.nw.tab == tab) A.nw.tab = NW_NONE; else A.nw.tab = tab;
}

static const RGB BUDGET_COL[] = {{150, 182, 80}, {90, 140, 205}, {200, 160, 70}, {170, 110, 190}, {220, 200, 140},
                                 {176, 60, 50}, {210, 120, 70}, {150, 90, 80}, {226, 212, 150}, {100, 160, 170}};
struct Band { const char* name; double lo, hi; RGB c; };
static const Band BANDS[] = {{"Calm", 0, 2, {96, 170, 80}}, {"Restless", 2, 4, {200, 180, 70}}, {"Angry", 4, 6, {220, 120, 50}}, {"Militant", 6, 11, {190, 40, 35}}};

// a framed box of numbers along the top of a ledger
static void sumBoxes(const std::vector<std::tuple<std::string, std::string, ImU32, std::string>>& items) {
  float W = ImGui::GetContentRegionAvail().x, gap = 8 * S, w = (W - gap * (items.size() - 1)) / items.size(), h = 62 * S;
  ImDrawList* dl = ImGui::GetWindowDrawList();
  for (size_t i = 0; i < items.size(); i++) {
    if (i) ImGui::SameLine(0, gap);
    ImVec2 p = ImGui::GetCursorScreenPos();
    dl->AddRectFilledMultiColor(p, {p.x + w, p.y + h}, rgbU(255, 252, 240, 140), rgbU(255, 252, 240, 140), rgbU(240, 228, 200, 90), rgbU(240, 228, 200, 90));
    dl->AddRect(p, {p.x + w, p.y + h}, RULE);
    auto& [top, big, bc, bottom] = items[i];
    ImGui::BeginGroup();
    ImGui::SetCursorScreenPos({p.x + 10 * S, p.y + 5 * S});
    ImGui::PushFont(nullptr, 12.0f); text(MUTED, "%s", top.c_str()); ImGui::PopFont();
    ImGui::SetCursorScreenPos({p.x + 10 * S, p.y + 20 * S});
    ImGui::PushFont(fBold, 20.0f); text(bc, "%s", big.c_str()); ImGui::PopFont();
    if (!bottom.empty()) { ImGui::SetCursorScreenPos({p.x + 10 * S, p.y + 44 * S}); ImGui::PushFont(nullptr, 11.5f); text(MUTED, "%s", bottom.c_str()); ImGui::PopFont(); }
    ImGui::EndGroup();
    ImGui::SetCursorScreenPos(p); ImGui::Dummy({w, h});
  }
}
static void boxBg(ImVec2 a, ImVec2 b, bool sel = false) {
  ImDrawList* dl = ImGui::GetWindowDrawList();
  dl->AddRectFilledMultiColor(a, b, rgbU(255, 252, 240, 140), rgbU(255, 252, 240, 140), rgbU(240, 228, 200, 90), rgbU(240, 228, 200, 90));
  dl->AddRect(a, b, sel ? BUR : RULE, 2 * S, sel ? 2 * S : 1, 0);
}

// ---------------- production ----------------
static void production(int k) {
  CState& c = G->c[k]; bool mine = k == G->player;
  std::vector<int> sts; for (auto& st : states) if (G->owner[st.p] == k) sts.push_back(st.id);
  std::stable_sort(sts.begin(), sts.end(), [&](int a, int b) {
    bool ca = states[a].p == c.capital, cb = states[b].p == c.capital; if (ca != cb) return ca > cb; return statePop(a, k) > statePop(b, k); });
  int nf = 0, lv = 0; double profit = 0, jobs = 0, crafts = 0;
  for (int s : sts) { for (auto& f : G->fac[states[s].p]) { nf++; lv += f.lvl; profit += f.profit; } jobs += stateJobs(s); for (int p : stateCore(s)) for (auto& x : G->pops[p]) if (x.t == T_CRAFTSMAN) crafts += x.n; }
  sumBoxes({{"Factories", std::to_string(nf), INK, std::to_string(lv) + " levels"},
            {"Craftsmen employed", fmtPop(std::min(crafts, jobs)), INK, "of " + fmtPop(jobs) + " jobs"},
            {"Factory profit", sgn(profit), profit >= 0 ? POS : NEG, "per month"},
            {"Under construction", std::to_string(c.builds.size()), INK, "projects"},
            {"Treasury", fmtK(c.gold), INK, sgn(c.inc - c.upk) + "/month"}});
  small(MUTED, "Factories stand in cities. Each city heads a state, and the craftsmen of the whole state work its factories. Raw goods come from the land in every province.");
  ImGui::BeginChild("##prod", {0, 0});
  for (int s : sts) {
    const StateDef& st = states[s]; ImGui::PushID(s);
    auto core = stateCore(s); double pop = 0, cr = 0; for (int p : core) { pop += provPop(p); for (auto& x : G->pops[p]) if (x.t == T_CRAFTSMAN) cr += x.n; }
    double sj = stateJobs(s);
    std::map<int, double> rgo; for (int p : core) rgo[RGO[p]] += PRODRGO[p];
    bool occupied = CITYCTRL[st.city] != k;
    ImVec2 p0 = ImGui::GetCursorScreenPos(); float W = ImGui::GetContentRegionAvail().x;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->ChannelsSplit(2); dl->ChannelsSetCurrent(1);
    ImGui::SetCursorScreenPos({p0.x + 8 * S, p0.y + 6 * S});
    // state facts on the left
    ImGui::BeginGroup();
    ImGui::PushFont(fBold, 15.0f);
    std::string nm = (st.p == c.capital ? "\xE2\x98\x85 " : "") + st.name;
    if (ImGui::Selectable(nm.c_str(), false, 0, {200 * S, 0})) gotoProv(st.p);
    ImGui::PopFont();
    if (occupied) small(NEG, "(occupied)");
    small(MUTED, "%d province%s \xC2\xB7 %s people", (int)core.size(), core.size() > 1 ? "s" : "", fmtPop(pop).c_str());
    bool first = true;
    for (auto& [g, v] : rgo) { if (!first) ImGui::SameLine(0, 6 * S); first = false; chip(goods[g].col); ImGui::SameLine(0, 0); ImGui::PushFont(nullptr, 12.5f); text(INK, "%.0f", v); ImGui::PopFont(); tip("%s: %.1f a month", goods[g].name.c_str(), v); }
    ImGui::PushFont(nullptr, 12.5f); text(MUTED, "Craftsmen %s / %s", fmtPop(cr).c_str(), fmtPop(sj).c_str()); ImGui::PopFont(); same(); meter(sj ? cr / sj : 0, rgbU(0x6f, 0x9a, 0x52), 50 * S);
    ImGui::EndGroup();
    // factories on the right
    float fx = p0.x + 230 * S, fw = 170 * S, fh = 92 * S;
    ImGui::SetCursorScreenPos({fx, p0.y + 6 * S});
    int col = 0, perRow = std::max(1, (int)((W - 240 * S) / (fw + 8 * S)));
    auto nextBox = [&]() { if (col && col % perRow == 0) ImGui::SetCursorScreenPos({fx, ImGui::GetItemRectMax().y + 8 * S}); else if (col) ImGui::SameLine(0, 8 * S); col++; };
    for (auto& f : G->fac[st.p]) {
      const FactoryDef& F = factories[f.type];
      nextBox(); ImVec2 b = ImGui::GetCursorScreenPos();
      dl->ChannelsSetCurrent(0); boxBg(b, {b.x + fw, b.y + fh}); dl->ChannelsSetCurrent(1);
      ImGui::SetCursorScreenPos({b.x + 6 * S, b.y + 4 * S});
      ImGui::BeginGroup(); ImGui::PushID(f.type);
      chip(goods[F.out].col); ImGui::SameLine(0, 0); ImGui::PushFont(fBold, 13.5f); text(INK, "%s", F.name.c_str()); ImGui::PopFont(); same(); tag(std::to_string(f.lvl).c_str(), BUR);
      ImGui::PushFont(nullptr, 12.0f);
      text(INK, "Staff"); same(); meter(f.staffed, rgbU(0x6f, 0x9a, 0x52), 50 * S); same(); text(INK, "%s", pct(f.staffed).c_str());
      text(INK, "Output"); same(); meter(f.run, rgbU(0x5f, 0x88, 0xb2), 50 * S); same(); text(INK, "%.1f", f.made);
      text(INK, "Profit"); same(); text(f.profit >= 0 ? POS : NEG, "%s", sgn(f.profit).c_str());
      ImGui::PopFont();
      if (mine) {
        std::string why = canBuild(k, st.p, f.type);
        if (button("Expand", B_MINI, why.empty())) { if (buildFactory(k, st.p, f.type)) toast("Expanding the " + F.name + " in " + provs[st.p].name + "."); }
        if (!why.empty()) tipWrapped(why); else tip("Add a level for %d gold", (int)F.cost);
        same(3 * S);
        if (button("Close", B_MINI)) { if (closeFactory(k, st.p, f.type)) toast("A level of the " + F.name + " in " + provs[st.p].name + " has been shut down.", "bad"); }
        tip("Shut one level down");
      }
      ImGui::PopID(); ImGui::EndGroup();
      ImGui::SetCursorScreenPos(b); ImGui::Dummy({fw, fh});
    }
    for (auto& bd : c.builds) if (bd.p == st.p) {
      nextBox(); ImVec2 b = ImGui::GetCursorScreenPos();
      dl->ChannelsSetCurrent(0); boxBg(b, {b.x + fw, b.y + fh}); dl->ChannelsSetCurrent(1);
      ImGui::SetCursorScreenPos({b.x + 6 * S, b.y + 4 * S});
      ImGui::BeginGroup();
      chip(goods[factories[bd.type].out].col); ImGui::SameLine(0, 0); ImGui::PushFont(fBold, 13.5f); text(INK, "%s", factories[bd.type].name.c_str()); ImGui::PopFont();
      small(MUTED, "Under construction"); meter(1 - bd.days / bd.total, BUR, 90 * S); same(); small(INK, "%d days", (int)std::max(0.0, bd.days));
      ImGui::EndGroup();
      ImGui::SetCursorScreenPos(b); ImGui::Dummy({fw, fh});
    }
    if (mine) {
      nextBox(); ImVec2 b = ImGui::GetCursorScreenPos();
      if (ImGui::InvisibleButton("##add", {fw, fh})) A.nw.buildState = A.nw.buildState == s ? -1 : s;
      bool hv = ImGui::IsItemHovered();
      dl->ChannelsSetCurrent(0);
      for (float x = b.x; x < b.x + fw; x += 8 * S) { dl->AddLine({x, b.y}, {std::min(x + 4 * S, b.x + fw), b.y}, hv ? BUR : RULE2); dl->AddLine({x, b.y + fh}, {std::min(x + 4 * S, b.x + fw), b.y + fh}, hv ? BUR : RULE2); }
      for (float y = b.y; y < b.y + fh; y += 8 * S) { dl->AddLine({b.x, y}, {b.x, std::min(y + 4 * S, b.y + fh)}, hv ? BUR : RULE2); dl->AddLine({b.x + fw, y}, {b.x + fw, std::min(y + 4 * S, b.y + fh)}, hv ? BUR : RULE2); }
      dl->ChannelsSetCurrent(1);
      ImGui::PushFont(fBold, 14.0f);
      const char* t = "+ Build factory"; ImVec2 ts = ImGui::CalcTextSize(t);
      dl->AddText({b.x + (fw - ts.x) / 2, b.y + (fh - ts.y) / 2}, hv ? BUR : MUTED, t);
      ImGui::PopFont();
    }
    float bottom = std::max(ImGui::GetItemRectMax().y, p0.y + 90 * S) + 6 * S;
    if (mine && A.nw.buildState == s) {
      ImGui::SetCursorScreenPos({p0.x + 8 * S, bottom});
      ImGui::BeginGroup();
      for (size_t f = 0; f < factories.size(); f++) {
        const FactoryDef& F = factories[f]; std::string why = canBuild(k, st.p, (int)f); double est = facEstimate((int)f);
        bool has = false; for (auto& x : G->fac[st.p]) if (x.type == (int)f) has = true;
        std::string inp; for (auto& [g, n] : F.inp) inp += (inp.empty() ? "" : " + ") + fmtF(n, n == (int)n ? 0 : 1) + " " + goods[g].name;
        char sub[256]; snprintf(sub, sizeof sub, "%s -> %s %s \xC2\xB7 est. %s/month per level \xC2\xB7 %d gold \xC2\xB7 %d days", inp.c_str(), fmtF(F.outN, F.outN == (int)F.outN ? 0 : 1).c_str(), goods[F.out].name.c_str(), sgn(est).c_str(), (int)F.cost, (int)def.buildDays);
        ImGui::PushID((int)f + 300);
        if (button(((has ? "Expand " : "") + F.name).c_str(), B_LEATHER, why.empty(), sub, 420 * S)) {
          if (buildFactory(k, st.p, (int)f)) toast("Construction of a " + F.name + " has begun in " + provs[st.p].name + ".");
          else toast(why.empty() ? "Cannot build here." : why, "bad");
          A.nw.buildState = -1;
        }
        if (!why.empty()) tipWrapped(why);
        ImGui::PopID();
        if (f % 2 == 0 && f + 1 < factories.size()) ImGui::SameLine(0, 8 * S);
      }
      small(MUTED, "Each level needs %s craftsmen, drawn from the workers of %s.", fmtPop(def.facWorkers).c_str(), st.name.c_str());
      ImGui::EndGroup();
      bottom = ImGui::GetItemRectMax().y + 6 * S;
    }
    dl->ChannelsSetCurrent(0);
    boxBg(p0, {p0.x + W, bottom}, A.nw.buildState == s);
    dl->ChannelsMerge();
    ImGui::SetCursorScreenPos({p0.x, bottom + 8 * S}); ImGui::Dummy({1, 0});
    ImGui::PopID();
  }
  std::vector<int> loose; for (int s : statesOf(k)) if (G->owner[states[s].p] != k) loose.push_back(s);
  if (!loose.empty()) {
    sh("Lands without their city");
    std::string ln; for (size_t i = 0; i < loose.size(); i++) ln += (i ? ", " : "") + states[loose[i]].name;
    small(MUTED, "We hold provinces of these states but not the city that heads them, so we cannot build industry there: %s.", ln.c_str());
  }
  ImGui::EndChild();
}

// ---------------- budget ----------------
static void taxSlider(const char* id, const char* label, const std::string& note, const char* tipText, double& v, int mn, int mx, double money, bool mine) {
  ImGui::PushID(id);
  float x0 = ImGui::GetCursorPosX(), W = ImGui::GetContentRegionAvail().x;
  text(INK, "%s", label); if (!note.empty()) { same(); small(MUTED, "%s", note.c_str()); }
  ImGui::SameLine(x0 + W * 0.42f);
  int pc = jsRound(v * 100);
  ImGui::SetNextItemWidth(W * 0.33f);
  ImGui::BeginDisabled(!mine);
  if (ImGui::SliderInt("##s", &pc, mn, mx, "%d%%")) v = pc / 100.0;
  ImGui::EndDisabled();
  tip("%s", tipText);
  ImGui::SameLine(x0 + W - 54 * S); text(money >= 0 ? POS : NEG, "%s", sgn(money).c_str());
  ImGui::PopID();
}
static void budget(int k) {
  CState& c = G->c[k]; const Budget& b = c.budget; Tax& t = c.tax; bool mine = k == G->player;
  double poorN = 0, midN = 0, mil = 0, n = 0;
  for (int p = 0; p < NP; p++) if (G->owner[p] == k) for (auto& x : G->pops[p]) { if (popTypes[x.t].middle) midN += x.n; else poorN += x.n; mil += x.mil * x.n; n += x.n; }
  double avgMil = n ? mil / n : 0;
  double taxUnrest = std::max(0.0, t.poor - 0.25) * 0.8, tarUnrest = std::max(0.0, t.tariff - 0.2) * 0.4;
  sumBoxes({{"Treasury", fmtK(c.gold), INK, ""}, {"Income", fmtF(c.inc, 1), POS, "per month"}, {"Expenses", fmtF(c.upk, 1), NEG, "per month"},
            {"Balance", sgn(c.inc - c.upk), c.inc - c.upk >= 0 ? POS : NEG, "per month"}, {"Unrest", fmtF(avgMil, 1), milCol(avgMil), "average / 10"}});
  ImGui::Dummy({1, 4 * S});
  const char* incN[] = {"Poor tax", "Middle tax", "Tariffs", "Factories", "Crown lands"};
  double incV[] = {b.taxPoor, b.taxMiddle, b.tariffs, b.factories, b.crown};
  const char* expN[] = {"Army upkeep", "Army supplies", "Soldiers' pay", "Church & schools", "Diplomacy"};
  double expV[] = {b.army, b.supplies, b.soldiers, b.church, b.diplomacy};
  float W = ImGui::GetContentRegionAvail().x, cw = (W - 16 * S) / 3;
  auto column = [&](const char* id, auto body) {
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::BeginChild(id, {cw, 0}, ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding);
    body();
    ImGui::EndChild();
    boxBg(p, {p.x + cw, ImGui::GetItemRectMax().y});
  };
  column("##inc", [&] {
    sh("Income");
    std::vector<std::pair<double, ImU32>> parts; std::vector<std::string> labels;
    for (int i = 0; i < 5; i++) { parts.push_back({std::max(0.0, incV[i]), col(BUDGET_COL[i])}); labels.push_back(incN[i]); }
    pie("Where the money comes from", parts, labels);
    ImGui::Dummy({1, 4 * S});
    taxSlider("poor", "Poor tax", fmtPop(poorN), "Tax on farmers, labourers and soldiers. Above 25% it angers them.", t.poor, 0, 60, b.taxPoor, mine);
    taxSlider("mid", "Middle tax", fmtPop(midN), "Tax on craftsmen and clergy. Above 25% it angers them.", t.middle, 0, 60, b.taxMiddle, mine);
    taxSlider("tar", "Tariffs", "", "Duty on goods your people buy. Everything becomes dearer, and above 20% people grow restless.", t.tariff, 0, 50, b.tariffs, mine);
    ImGui::Dummy({1, 4 * S});
    for (int i = 0; i < 5; i++) { chip(BUDGET_COL[i]); ImGui::SameLine(0, 0); text(INK, "%s", incN[i]); ImGui::SameLine(cw - 70 * S); text(incV[i] >= 0 ? POS : NEG, "%.1f", incV[i]); }
    ImGui::Separator(); text(INK, "Total"); ImGui::SameLine(cw - 70 * S); ImGui::PushFont(fBold, 0.0f); text(INK, "%.1f", c.inc); ImGui::PopFont();
  });
  ImGui::SameLine(0, 8 * S);
  column("##exp", [&] {
    sh("Expenses");
    std::vector<std::pair<double, ImU32>> parts; std::vector<std::string> labels;
    for (int i = 0; i < 5; i++) { parts.push_back({std::max(0.0, expV[i]), col(BUDGET_COL[5 + i])}); labels.push_back(expN[i]); }
    pie("Where the money goes", parts, labels);
    ImGui::Dummy({1, 4 * S});
    taxSlider("ch", "Church & schools", "", "Pays the clergy. Well-funded clergy calm unrest and speed up assimilation of foreign cultures.", t.church, 0, 100, -b.church, mine);
    taxSlider("ar", "Army upkeep", "", "How much of the army's upkeep and supplies you pay. Cutting it saves gold, but underfunded armies fight worse and heal more slowly.", t.army, 25, 100, -(b.army + b.supplies), mine);
    small(MUTED, "Armies fight at %s strength and heal at %s speed.", pct(armyEff(k)).c_str(), pct(armySpend(k)).c_str());
    std::string sup; for (auto& [g, nn] : armySupply) sup += (sup.empty() ? "" : " and ") + fmtF(nn, nn == (int)nn ? 0 : 1) + " " + goods[g].name;
    small(MUTED, "Army: %d armies at about %.1f gold each - upkeep plus %s bought at market.", dotCount(k), armyCost(k), sup.c_str());
    ImGui::Dummy({1, 4 * S});
    for (int i = 0; i < 5; i++) { chip(BUDGET_COL[5 + i]); ImGui::SameLine(0, 0); text(INK, "%s", expN[i]); ImGui::SameLine(cw - 70 * S); text(NEG, "%.1f", expV[i]); }
    if (b.factories < 0) { text(INK, "Factory losses"); ImGui::SameLine(cw - 70 * S); text(NEG, "%.1f", -b.factories); }
    ImGui::Separator(); text(INK, "Total"); ImGui::SameLine(cw - 70 * S); ImGui::PushFont(fBold, 0.0f); text(INK, "%.1f", c.upk); ImGui::PopFont();
  });
  ImGui::SameLine(0, 8 * S);
  column("##tre", [&] {
    sh("Treasury over time");
    spark(c.goldHist, cw - 28 * S, 150 * S, rgbU(0x6b, 0x1c, 0x25), true, true);
    sh("Effects");
    text(INK, "Unrest from taxes:"); same(); text(taxUnrest > 0 ? NEG : POS, "%s", sgn(taxUnrest, 2).c_str()); same(); text(INK, "a month");
    text(INK, "Unrest from tariffs:"); same(); text(tarUnrest > 0 ? NEG : POS, "%s", sgn(tarUnrest, 2).c_str()); same(); text(INK, "a month");
    text(INK, "Clergy calming:"); same(); text(POS, "-%.2f", 0.18 * t.church); same(); text(INK, "a month");
    small(MUTED, "(more where clergy are plentiful)");
    ImGui::Dummy({1, 4 * S});
    small(MUTED, "Figures are from last month. If the treasury runs dry, unpaid armies desert.");
  });
}

// ---------------- trade ----------------
static void trade(int k) {
  const Market& M = G->market; int g = A.nw.good;
  const NatRec* R = k < (int)NATREC.size() ? &NATREC[k] : nullptr;
  auto sup = [&](int kk, int gg) { return kk < (int)NATREC.size() && gg < (int)NATREC[kk].sup.size() ? NATREC[kk].sup[gg] : 0.0; };
  auto dem = [&](int kk, int gg) { return kk < (int)NATREC.size() && gg < (int)NATREC[kk].dem.size() ? NATREC[kk].dem[gg] : 0.0; };
  (void)R;
  float listW = 330 * S;
  ImGui::BeginChild("##goods", {listW, 0});
  for (size_t x = 0; x < goods.size(); x++) {
    ImGui::PushID((int)x);
    ImVec2 p = ImGui::GetCursorScreenPos(); float w = ImGui::GetContentRegionAvail().x, h = 44 * S;
    if (ImGui::InvisibleButton("##g", {w, h})) A.nw.good = (int)x;
    boxBg(p, {p.x + w, p.y + h}, (int)x == g);
    if (ImGui::IsItemHovered()) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    double pr = M.price[x], ch = pr / goods[x].base - 1, d = pr - M.prev[x], net = sup(k, (int)x) - dem(k, (int)x);
    ImGui::SetCursorScreenPos({p.x + 8 * S, p.y + 4 * S});
    chip(goods[x].col); ImGui::SameLine(0, 0); ImGui::PushFont(fBold, 14.0f); text(INK, "%s", goods[x].name.c_str()); ImGui::PopFont();
    ImGui::SameLine(w * 0.55f); text(INK, "%.2f", pr); same(); if (std::abs(d) < 0.01) text(MUTED, "-"); else text(d > 0 ? POS : NEG, d > 0 ? "\xE2\x96\xB2" : "\xE2\x96\xBC");
    ImGui::SetCursorScreenPos({p.x + 8 * S, p.y + 24 * S});
    ImGui::PushFont(nullptr, 12.0f); text(ch >= 0 ? POS : NEG, "%s%% vs normal", sgn(ch * 100, 0).c_str()); ImGui::SameLine(w * 0.55f); text(MUTED, "we %s %.0f", net > 0 ? "sell" : "buy", std::abs(net)); ImGui::PopFont();
    ImGui::SetCursorScreenPos({p.x, p.y + h + 5 * S});
    ImGui::PopID();
  }
  ImGui::Dummy({0, 0});
  ImGui::EndChild();
  ImGui::SameLine(0, 14 * S);
  ImGui::BeginChild("##detail", {0, 0});
  ImGui::PushFont(fBold, 22.0f); chip(goods[g].col, 16 * S); ImGui::SameLine(0, 0); text(BUR, "%s", goods[g].name.c_str()); same(10 * S); text(INK, "%.2f", M.price[g]); ImGui::PopFont();
  same(); icon(IC_GOLD); same(10 * S); small(MUTED, "normal price %.2f", goods[g].base);
  float cw = ImGui::GetContentRegionAvail().x;
  RGB gc = goods[g].col; gc.r *= 0.55f; gc.g *= 0.55f; gc.b *= 0.55f;
  spark(g < (int)M.hist.size() ? M.hist[g] : std::vector<double>{}, cw, std::clamp(A.H * 0.34f, 220 * S, 320 * S), col(gc), true, false, goods[g].base, 2);
  small(MUTED, "Price of %s over the last %d months \xC2\xB7 dashed line: normal price", goods[g].name.c_str(), g < (int)M.hist.size() ? (int)M.hist[g].size() : 0);
  ImGui::Dummy({1, 4 * S});
  double me = sup(k, g), mw = dem(k, g);
  sumBoxes({{"Made in the world", fmtF(M.supply[g], 1), INK, ""}, {"Wanted", fmtF(M.demand[g], 1), INK, ""}, {"Sold abroad", fmtF(M.exports[g], 1), INK, ""},
            {"Bought abroad", fmtF(M.imports[g], 1), INK, ""}, {cname(k) + " makes", fmtF(me, 1), INK, ""}, {cname(k) + " wants", fmtF(mw, 1), INK, ""}});
  std::vector<std::pair<int, double>> prod, cons;
  for (int x = 0; x < NCT; x++) if (G->c[x].alive) { if (sup(x, g) > 0) prod.push_back({x, sup(x, g)}); if (dem(x, g) > 0) cons.push_back({x, dem(x, g)}); }
  std::sort(prod.begin(), prod.end(), [](auto& a, auto& b) { return a.second > b.second; });
  std::sort(cons.begin(), cons.end(), [](auto& a, auto& b) { return a.second > b.second; });
  float half = (cw - 14 * S) / 2;
  auto topList = [&](const char* id, const char* head, const std::vector<std::pair<int, double>>& L, const char* none) {
    ImGui::BeginChild(id, {half, 0}, ImGuiChildFlags_AutoResizeY);
    sh(head);
    if (L.empty()) small(MUTED, "%s", none);
    for (size_t i = 0; i < L.size() && i < 6; i++) {
      ImGui::PushID((int)i); float x0 = ImGui::GetCursorPosX();
      nationLink(L[i].first);
      ImGui::SameLine(x0 + half * 0.5f); meter(L[i].second / L[0].second, rgbU(0x6f, 0x9a, 0x52), half * 0.3f); same(); small(INK, "%.1f", L[i].second);
      ImGui::PopID();
    }
    ImGui::EndChild();
  };
  topList("##tp", "Top producers", prod, "Nobody makes it.");
  ImGui::SameLine(0, 14 * S);
  topList("##tb", "Top buyers", cons, "Nobody buys it.");
  std::string line;
  if (goods[g].raw) line = "A raw good, produced by the land.";
  else { std::string mk; for (auto& F : factories) if (F.out == g) mk += (mk.empty() ? "" : ", ") + F.name; line = "Made by " + mk + "."; }
  std::string us; for (auto& F : factories) for (auto& [ig, n] : F.inp) if (ig == g) us += (us.empty() ? "" : ", ") + F.name;
  if (!us.empty()) line += " Used by " + us + ".";
  const char* NN[] = {"life", "everyday", "luxury"}; std::string nd;
  for (int t = 0; t < 3; t++) for (auto& [ng, a] : needs[t]) if (ng == g) nd += (nd.empty() ? "" : " and ") + std::string(NN[t]);
  if (!nd.empty()) line += " People need it for their " + nd + " needs.";
  for (auto& [ag, a] : armySupply) if (ag == g) line += " Armies use it as supplies.";
  small(MUTED, "%s", line.c_str());
  ImGui::EndChild();
}

// ---------------- population ----------------
struct PopRow { int p; const Pop* x; };
static void population(int k) {
  NwState& nw = A.nw;
  if (nw.scopeKind == 2 && (nw.scopeP < 0 || G->owner[nw.scopeP] != k)) nw.scopeKind = 0;
  if (nw.scopeKind == 1) { bool any = false; for (int p : states[nw.scopeS].provs) if (G->owner[p] == k) any = true; if (!any) nw.scopeKind = 0; }
  std::vector<int> ps;
  if (nw.scopeKind == 2) ps = {nw.scopeP};
  else if (nw.scopeKind == 1) { for (int p : states[nw.scopeS].provs) if (G->owner[p] == k) ps.push_back(p); }
  else for (int p = 0; p < NP; p++) if (G->owner[p] == k) ps.push_back(p);
  // the tree of states and provinces
  float treeW = 250 * S;
  ImVec2 tp = ImGui::GetCursorScreenPos();
  ImGui::BeginChild("##tree", {treeW, 0}, ImGuiChildFlags_AlwaysUseWindowPadding);
  ImGui::PushFont(nullptr, 13.5f);
  auto rowSel = [&](const char* id, bool sel) { return selectable(id, sel, ImGui::GetTextLineHeight() + 2 * S); };
  float tw = ImGui::GetContentRegionAvail().x;
  if (rowSel("##nat", nw.scopeKind == 0)) nw.scopeKind = 0;
  chip(ccol(k)); ImGui::SameLine(0, 0); ImGui::PushFont(fBold, 0.0f); text(INK, "%s", cname(k).c_str()); ImGui::PopFont(); ImGui::SameLine(tw - 50 * S); small(MUTED, "%s", fmtPop(nationPop(k)).c_str());
  auto sts = statesOf(k); std::stable_sort(sts.begin(), sts.end(), [&](int a, int b) { return statePop(a, k) > statePop(b, k); });
  for (int s : sts) {
    ImGui::PushID(s);
    bool op = nw.open.count(s) > 0;
    // the arrow folds and unfolds the state; clicking the rest of the row selects it (and unfolds it,
    // or folds it again when it was already the selected state)
    ImVec2 rp = ImGui::GetCursorScreenPos(); float rh = ImGui::GetTextLineHeight() + 2 * S, aw = 18 * S;
    bool selNow = nw.scopeKind == 1 && nw.scopeS == s;
    if (rowSel("##s", selNow)) {
      bool onArrow = ImGui::GetIO().MousePos.x < rp.x + aw;
      if (onArrow || selNow) { if (op) nw.open.erase(s); else nw.open.insert(s); }
      else nw.open.insert(s);
      if (!onArrow) { nw.scopeKind = 1; nw.scopeS = s; }
    }
    {
      ImDrawList* dl = ImGui::GetWindowDrawList();
      bool hvA = ImGui::IsItemHovered() && ImGui::GetIO().MousePos.x < rp.x + aw;
      ImU32 c = hvA ? rgbU(0x8a, 0x1e, 0x2a) : BUR;
      if (hvA) dl->AddRectFilled(rp, {rp.x + aw - 2 * S, rp.y + rh}, rgbU(107, 28, 37, 30), 2 * S);
      float cx = rp.x + aw / 2 - 1 * S, cy = rp.y + rh / 2, r = 4 * S;
      if (op) dl->AddTriangleFilled({cx - r, cy - r * 0.5f}, {cx + r, cy - r * 0.5f}, {cx, cy + r * 0.7f}, c);
      else dl->AddTriangleFilled({cx - r * 0.5f, cy - r}, {cx - r * 0.5f, cy + r}, {cx + r * 0.7f, cy}, c);
      tip(op ? "Click the arrow to fold this state" : "Click the arrow to show this state's provinces");
    }
    ImGui::SetCursorScreenPos({rp.x + aw, rp.y + 1 * S});
    if (G->owner[states[s].p] != k) { small(MUTED, "(part)"); ImGui::SameLine(0, 3 * S); }
    text(INK, "%s", states[s].name.c_str()); ImGui::SameLine(tw - 50 * S); small(MUTED, "%s", fmtPop(statePop(s, k)).c_str());
    if (op) {
      std::vector<int> mp; for (int p : states[s].provs) if (G->owner[p] == k) mp.push_back(p);
      std::stable_sort(mp.begin(), mp.end(), [](int a, int b) { return provPop(a) > provPop(b); });
      for (int p : mp) {
        ImGui::PushID(p + 1000);
        if (rowSel("##p", nw.scopeKind == 2 && nw.scopeP == p)) { nw.scopeKind = 2; nw.scopeP = p; }
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 22 * S);
        text(INK2, "%s%s", isCityProv(p) ? "\xE2\x96\xA3 " : "", provs[p].name.c_str()); ImGui::SameLine(tw - 50 * S); small(MUTED, "%s", fmtPop(provPop(p)).c_str());
        ImGui::PopID();
      }
    }
    ImGui::PopID();
  }
  ImGui::PopFont();
  ImGui::EndChild();
  boxBg(tp, {tp.x + treeW, ImGui::GetItemRectMax().y});
  ImGui::SameLine(0, 12 * S);
  ImGui::BeginChild("##popmain", {0, 0});
  // totals
  std::map<int, double> byT, byC; double band[4] = {0, 0, 0, 0}, tot = 0, dn = 0, mil = 0, L = 0, E = 0, X = 0;
  for (int p : ps) for (auto& x : G->pops[p]) {
    tot += x.n; dn += x.dn; mil += x.mil * x.n; L += x.L * x.n; E += x.E * x.n; X += x.X * x.n; byT[x.t] += x.n; byC[x.c] += x.n;
    for (int b = 0; b < 4; b++) if (x.mil >= BANDS[b].lo && x.mil < BANDS[b].hi) { band[b] += x.n; break; }
  }
  double T = std::max(1.0, tot);
  std::string title = nw.scopeKind == 0 ? cname(k) : nw.scopeKind == 1 ? states[nw.scopeS].name + " (state)" : provs[nw.scopeP].name;
  ImGui::BeginGroup();
  ImGui::PushFont(fBold, 20.0f); text(BUR, "%s", title.c_str()); ImGui::PopFont();
  text(INK, "%s people", fmtPop(tot).c_str()); same(); text(dn >= 0 ? POS : NEG, "%s%s", dn >= 0 ? "+" : "", fmtPop(dn).c_str()); same(); text(INK, "last month \xC2\xB7 unrest"); same(); text(milCol(mil / T), "%.1f", mil / T);
  text(INK, "Needs met: life"); same(); text(needCol(L / T), "%s", pct(L / T).c_str()); same(); text(INK, "\xC2\xB7 everyday"); same(); text(needCol(E / T), "%s", pct(E / T).c_str());
  same(); text(INK, "\xC2\xB7 luxury"); same(); text(needCol(X / T), "%s", pct(X / T).c_str());
  if (nw.scopeKind != 0) { if (ImGui::SmallButton("Show on map \xE2\x80\xBA")) gotoProv(nw.scopeKind == 2 ? nw.scopeP : states[nw.scopeS].p); }
  ImGui::EndGroup();
  ImGui::SameLine(0, 20 * S);
  { std::vector<std::pair<double, ImU32>> parts; std::vector<std::string> labels;
    for (size_t t = 0; t < popTypes.size(); t++) { parts.push_back({byT[(int)t], col(popTypes[t].col)}); labels.push_back(popTypes[t].name); }
    pie("Occupation", parts, labels, 30 * S); }
  ImGui::SameLine(0, 14 * S);
  { std::vector<std::pair<double, ImU32>> parts; std::vector<std::string> labels;
    for (auto& [c, v] : byC) { parts.push_back({v, col(ccol(c))}); labels.push_back(countries[c].culture + (c == k ? "" : " *")); }
    pie("Culture", parts, labels, 30 * S); }
  ImGui::SameLine(0, 14 * S);
  { std::vector<std::pair<double, ImU32>> parts; std::vector<std::string> labels;
    for (int b = 0; b < 4; b++) { parts.push_back({band[b], col(BANDS[b].c)}); labels.push_back(BANDS[b].name); }
    pie("Militancy", parts, labels, 30 * S); }
  // filters by type
  for (size_t t = 0; t < popTypes.size(); t++) {
    if (t) ImGui::SameLine(0, 4 * S);
    bool on = nw.types.count((int)t) > 0;
    std::string lab = popTypes[t].name + " " + fmtPop(byT[(int)t]);
    if (button(lab.c_str(), on ? B_MINI_ON : B_MINI)) {
      if (on) { if (nw.types.size() > 1) nw.types.erase((int)t); else for (size_t u = 0; u < popTypes.size(); u++) nw.types.insert((int)u); }
      else nw.types.insert((int)t);
    }
  }
  // the groups
  std::vector<PopRow> rows;
  for (int p : ps) for (auto& x : G->pops[p]) if (nw.types.count(x.t) && x.n > 0) rows.push_back({p, &x});
  const std::string& so = nw.sort;
  auto keyOf = [&](const PopRow& r) -> double {
    if (so == "t") return r.x->t; if (so == "mil") return r.x->mil; if (so == "L") return r.x->L; if (so == "E") return r.x->E; if (so == "X") return r.x->X;
    if (so == "cash") return r.x->cash / std::max(1.0, r.x->n); if (so == "dn") return r.x->dn; return r.x->n;
  };
  if (so == "c") std::stable_sort(rows.begin(), rows.end(), [&](auto& a, auto& b) { int c = countries[a.x->c].culture.compare(countries[b.x->c].culture); return nw.desc ? c > 0 : c < 0; });
  else if (so == "loc") std::stable_sort(rows.begin(), rows.end(), [&](auto& a, auto& b) { int c = provs[a.p].name.compare(provs[b.p].name); return nw.desc ? c > 0 : c < 0; });
  else std::stable_sort(rows.begin(), rows.end(), [&](auto& a, auto& b) { return nw.desc ? keyOf(a) > keyOf(b) : keyOf(a) < keyOf(b); });
  struct ColDef { const char* id; const char* name; const char* tip; };
  const ColDef cols[] = {{"n", "Size", ""}, {"t", "Type", ""}, {"c", "Culture", ""}, {"loc", "Province", ""}, {"mil", "Mil.", "Militancy 0-10: above 6 they may revolt"},
                         {"L", "Life", "Share of life needs (food) met"}, {"E", "Everyday", "Share of everyday needs (clothes, lumber) met"}, {"X", "Luxury", "Share of luxury needs met"},
                         {"cash", "Savings", "Savings per 10,000 people"}, {"dn", "Change", "Change in size last month"}};
  ImGui::Dummy({1, 4 * S});
  if (ImGui::BeginTable("##pops", 10, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingStretchProp)) {
    ImGui::TableSetupScrollFreeze(0, 1);
    for (auto& c : cols) ImGui::TableSetupColumn(c.name);
    ImGui::TableNextRow(ImGuiTableRowFlags_Headers);
    for (int i = 0; i < 10; i++) {
      ImGui::TableSetColumnIndex(i);
      std::string lab = std::string(cols[i].name) + (so == cols[i].id ? (nw.desc ? " \xE2\x96\xBE" : " \xE2\x96\xB4") : "");
      ImGui::PushID(i);
      ImGui::PushStyleColor(ImGuiCol_Text, v4(BUR));
      if (ImGui::Selectable(lab.c_str(), so == cols[i].id)) { if (so == cols[i].id) nw.desc = !nw.desc; else { nw.sort = cols[i].id; std::string s = cols[i].id; nw.desc = !(s == "t" || s == "c" || s == "loc"); } }
      ImGui::PopStyleColor();
      if (cols[i].tip[0]) tip("%s", cols[i].tip);
      ImGui::PopID();
    }
    ImGuiListClipper clip; clip.Begin((int)rows.size());
    while (clip.Step()) for (int i = clip.DisplayStart; i < clip.DisplayEnd; i++) {
      const Pop& x = *rows[i].x; int p = rows[i].p;
      ImGui::TableNextRow(); ImGui::PushID(i);
      ImGui::TableNextColumn(); text(INK, "%s", fmtPop(x.n).c_str());
      ImGui::TableNextColumn(); chip(popTypes[x.t].col); ImGui::SameLine(0, 0); text(INK, "%s", popTypes[x.t].name.c_str());
      ImGui::TableNextColumn(); chip(ccol(x.c)); ImGui::SameLine(0, 0); text(INK, "%s", countries[x.c].culture.c_str()); if (x.c != k) { same(); small(WARN, "foreign"); }
      ImGui::TableNextColumn(); if (ImGui::Selectable(provs[p].name.c_str())) { nw.scopeKind = 2; nw.scopeP = p; nw.open.insert(PSTATE[p]); }
      ImGui::TableNextColumn(); text(milCol(x.mil), "%.1f", x.mil);
      ImGui::TableNextColumn(); meter(x.L, needCol(x.L), 50 * S);
      ImGui::TableNextColumn(); meter(x.E, needCol(x.E), 50 * S);
      ImGui::TableNextColumn(); meter(x.X, needCol(x.X), 50 * S);
      ImGui::TableNextColumn(); text(INK, "%.1f", x.cash / std::max(1.0, x.n) * 10000);
      ImGui::TableNextColumn(); text(x.dn >= 0 ? POS : NEG, "%s%s", x.dn >= 0 ? "+" : "", fmtPop(x.dn).c_str());
      ImGui::PopID();
    }
    ImGui::EndTable();
  }
  ImGui::EndChild();
}

// ---------------- ranking of nations ----------------
struct NStat { int k; double pop, acc, mil, econ; int ind, armies; double str; int provs, states; double gold, score; int rank; };
static NStat nationStats(int k) {
  NStat s{k, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
  for (int p = 0; p < NP; p++) if (G->owner[p] == k) for (auto& x : G->pops[p]) { s.pop += x.n; s.mil += x.mil * x.n; if (x.c == k) s.acc += x.n; }
  if (k < (int)NATREC.size()) for (size_t g = 0; g < NATREC[k].sup.size() && g < G->market.price.size(); g++) s.econ += NATREC[k].sup[g] * G->market.price[g];
  for (auto& st : states) if (G->owner[st.p] == k) { s.states++; for (auto& f : G->fac[st.p]) s.ind += f.lvl; }
  s.armies = dotCount(k); s.str = dotStrength(k); s.provs = (int)provsOf(k).size(); s.gold = G->c[k].gold;
  s.acc /= std::max(1.0, s.pop); s.mil /= std::max(1.0, s.pop);
  s.score = s.econ / 4 + s.ind * 6 + s.str * 3;
  return s;
}
// ---------------- the encyclopaedia: history and lore of each realm (data/common/lore.txt) ----------------
struct LoreSection { std::string title; std::vector<std::string> paras; };
struct LoreEntry { std::string title, motto; std::vector<std::pair<std::string, std::string>> facts; std::vector<LoreSection> sections; bool ok = false; };
static const std::vector<LoreEntry>& loreEntries() {
  static std::vector<LoreEntry> L; static bool loaded = false;
  if (loaded) return L;
  loaded = true; L.assign(NCT, {});
  try {
    ScriptNode r = loadScript(dataPath("common/lore.txt"));
    for (auto* n : r.all("lore")) {
      int k = countryIndex(n->str("country")); if (k < 0 || k >= NCT) continue;
      LoreEntry& e = L[k]; e.ok = true;
      e.title = n->str("title", cname(k)); e.motto = n->str("motto");
      for (auto* f : n->all("fact")) e.facts.push_back({f->str("name"), f->str("value")});
      for (auto* sct : n->all("section")) { LoreSection ls; ls.title = sct->str("title"); for (auto* t : sct->all("text")) ls.paras.push_back(t->value); e.sections.push_back(ls); }
    }
  } catch (...) {}
  return L;
}
static void encyclopaedia() {
  NwState& nw = A.nw;
  const auto& L = loreEntries();
  if (nw.loreK < 0 || nw.loreK >= NCT) nw.loreK = nwNation();
  int k = nw.loreK;
  ImGui::Dummy({1, 10 * S});
  ImGui::PushFont(fCinzel, 19.0f); text(BUR, "The Encyclopaedia of Alterica"); ImGui::PopFont();
  same(12 * S); ImGui::PushFont(fItalic, 13.0f); text(MUTED, "the histories of the realms"); ImGui::PopFont();
  { ImVec2 p = ImGui::GetCursorScreenPos(); float w = ImGui::GetContentRegionAvail().x;
    ImGui::GetWindowDrawList()->AddLine({p.x, p.y}, {p.x + w, p.y}, RULE2, 1.2f * S); ImGui::Dummy({1, 6 * S}); }
  float h = std::max(340 * S, ImGui::GetContentRegionAvail().y - 4 * S);
  // left: the index of realms
  ImGui::BeginChild("##loreidx", {200 * S, h}, ImGuiChildFlags_Borders);
  for (int x = 0; x < NCT; x++) {
    ImGui::PushID(x);
    ImVec2 p = ImGui::GetCursorScreenPos();
    if (selectable("##li", x == k, 30 * S)) nw.loreK = x;
    ImGui::SetCursorScreenPos({p.x + 6 * S, p.y + 6 * S});
    chip(ccol(x)); ImGui::SameLine(0, 4 * S);
    ImGui::PushFont(x == k ? fBold : nullptr, 14.5f); text(G->c[x].alive ? INK : MUTED, "%s", cname(x).c_str()); ImGui::PopFont();
    ImGui::SetCursorScreenPos({p.x, p.y + 32 * S});
    ImGui::PopID();
  }
  ImGui::Dummy({0, 0});
  ImGui::EndChild();
  ImGui::SameLine(0, 10 * S);
  // right: the article, with its fact box beside it
  ImGui::BeginChild("##lorebody", {0, h}, ImGuiChildFlags_Borders, ImGuiWindowFlags_NoScrollbar);
  const LoreEntry& e = L[k];
  float boxW = 250 * S, gap = 16 * S, artW = ImGui::GetContentRegionAvail().x - boxW - gap;
  ImGui::BeginChild("##article", {artW, 0});
  ImGui::PushFont(fBold, 22.0f); text(INK, "%s", (e.ok ? e.title : cname(k)).c_str()); ImGui::PopFont();
  if (e.ok && !e.motto.empty()) { ImGui::PushFont(fItalic, 14.0f); text(MUTED, "\xE2\x80\x9C%s\xE2\x80\x9D", e.motto.c_str()); ImGui::PopFont(); }
  if (!G->c[k].alive) { ImGui::PushFont(fItalic, 14.0f); text(NEG, "This realm has fallen and is no more."); ImGui::PopFont(); }
  if (!e.ok) small(MUTED, "No history has been written for this realm yet. Add one to data/common/lore.txt.");
  for (auto& sct : e.sections) {
    ImGui::Dummy({1, 4 * S});
    sh(sct.title.c_str());
    for (auto& para : sct.paras) { textWrapped(INK, "%s", para.c_str()); ImGui::Dummy({1, 3 * S}); }
  }
  ImGui::EndChild();
  ImGui::SameLine(0, gap);
  // the fact box, in the manner of an encyclopaedia's side panel
  ImGui::BeginChild("##facts", {boxW, 0}, ImGuiChildFlags_Borders);
  {
    ImDrawList* dl = ImGui::GetWindowDrawList(); ImGuiWindow* w = ImGui::GetCurrentWindow();
    dl->AddRectFilled(w->Pos, {w->Pos.x + w->Size.x, w->Pos.y + w->Size.y}, rgbU(255, 250, 235, 70));
    ImGui::PushFont(fBold, 15.0f);
    { float tw = ImGui::CalcTextSize(cname(k).c_str()).x; ImGui::SetCursorPosX(std::max(ImGui::GetCursorPosX(), (boxW - tw) / 2)); text(BUR, "%s", cname(k).c_str()); }
    ImGui::PopFont();
    // the flag: a banner in the nation's colour
    { ImVec2 p = ImGui::GetCursorScreenPos(); float fw = 120 * S, fh = 72 * S, x0 = p.x + (ImGui::GetContentRegionAvail().x - fw) / 2;
      RGB c = ccol(k);
      dl->AddRectFilled({x0, p.y}, {x0 + fw, p.y + fh}, col(c));
      dl->AddRectFilled({x0, p.y + fh * 0.4f}, {x0 + fw, p.y + fh * 0.6f}, rgbU(255, 255, 255, 50));
      dl->AddRect({x0, p.y}, {x0 + fw, p.y + fh}, INK2, 0, 1.2f * S, 0);
      ImGui::Dummy({1, fh + 6 * S}); }
    auto row = [&](const std::string& name, const std::string& val) {
      ImGui::PushFont(fBold, 12.5f); text(MUTED, "%s", name.c_str()); ImGui::PopFont();
      ImGui::PushFont(nullptr, 13.5f); textWrapped(INK, "%s", val.c_str()); ImGui::PopFont();
      ImGui::Dummy({1, 2 * S});
    };
    std::string capName = "-"; for (auto& ct : cities) if (ct.p == countries[k].capital) capName = ct.name;
    row("Capital", capName);
    for (auto& [n, v] : e.facts) row(n, v);
    row("Culture", countries[k].culture);
    if (G->c[k].alive) {
      row("Population", fmtPop(nationPop(k)));
      int me = meOrViewer();
      if (me >= 0 && me != k) { int r = jsRound(rel(k, me)); row("Relations with " + cname(me), (r >= 0 ? "+" : "") + std::to_string(r)); }
    }
    row("Newspaper", countries[k].paper);
    ImGui::Dummy({1, 2 * S});
    if (G->c[k].alive && button("Open this nation", B_MINI)) openCountry(k);
  }
  ImGui::EndChild();
  ImGui::EndChild();
}

static void nations(int) {
  NwState& nw = A.nw;
  std::vector<NStat> all; for (int k = 0; k < NCT; k++) if (G->c[k].alive) all.push_back(nationStats(k));
  { auto r = all; std::stable_sort(r.begin(), r.end(), [](auto& a, auto& b) { return a.score > b.score; }); for (size_t i = 0; i < r.size(); i++) for (auto& s : all) if (s.k == r[i].k) s.rank = (int)i + 1; }
  const std::string& key = nw.nsort;
  auto val = [&](const NStat& s) -> double {
    if (key == "rank") return s.rank; if (key == "pop") return s.pop; if (key == "econ") return s.econ; if (key == "ind") return s.ind; if (key == "armies") return s.armies;
    if (key == "provs") return s.provs; if (key == "gold") return s.gold; if (key == "mil") return s.mil; return s.score;
  };
  if (key == "name") std::stable_sort(all.begin(), all.end(), [&](auto& a, auto& b) { int c = cname(a.k).compare(cname(b.k)); return nw.ndesc ? c > 0 : c < 0; });
  else std::stable_sort(all.begin(), all.end(), [&](auto& a, auto& b) { return nw.ndesc ? val(a) > val(b) : val(a) < val(b); });
  int me = meOrViewer();
  double maxE = 1, maxP = 1; for (auto& s : all) { maxE = std::max(maxE, s.econ); maxP = std::max(maxP, s.pop); }
  small(MUTED, "The realms of the world, ranked by a score made of their economy, industry and armies. Click a nation to open it.");
  struct ColDef { const char* id; const char* name; const char* tip; };
  const ColDef cols[] = {{"rank", "#", "Overall rank"}, {"name", "Nation", ""}, {"score", "Score", "Economy / 4 + industry x 6 + army strength x 3"}, {"pop", "Population", ""},
                         {"econ", "Economy", "Value of everything the nation produces in a month"}, {"ind", "Industry", "Factory levels"}, {"armies", "Armies", ""},
                         {"provs", "Provinces", ""}, {"gold", "Treasury", ""}, {"mil", "Unrest", ""}, {"", me >= 0 ? "Relations" : "Status", ""}};
  if (ImGui::BeginTable("##nat", 11, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchProp)) {
    for (auto& c : cols) ImGui::TableSetupColumn(c.name, 0, c.id == std::string("name") ? 2.2f : 1.0f);
    ImGui::TableNextRow(ImGuiTableRowFlags_Headers);
    for (int i = 0; i < 11; i++) {
      ImGui::TableSetColumnIndex(i); ImGui::PushID(i);
      ImGui::PushStyleColor(ImGuiCol_Text, v4(BUR));
      if (cols[i].id[0]) {
        std::string lab = std::string(cols[i].name) + (key == cols[i].id ? (nw.ndesc ? " \xE2\x96\xBE" : " \xE2\x96\xB4") : "");
        if (ImGui::Selectable(lab.c_str(), key == cols[i].id)) { if (key == cols[i].id) nw.ndesc = !nw.ndesc; else { nw.nsort = cols[i].id; std::string s = cols[i].id; nw.ndesc = !(s == "name" || s == "rank" || s == "mil"); } }
        if (cols[i].tip[0]) tip("%s", cols[i].tip);
      } else text(BUR, "%s", cols[i].name);
      ImGui::PopStyleColor(); ImGui::PopID();
    }
    for (auto& s : all) {
      ImGui::TableNextRow(); ImGui::PushID(s.k);
      if (s.k == me) ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, rgbU(201, 162, 74, 60));
      ImGui::TableNextColumn();
      if (ImGui::Selectable("##r", false, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap)) openCountry(s.k);
      ImGui::SameLine(0, 0); ImGui::PushFont(fBold, 0.0f); text(INK, "%d", s.rank); ImGui::PopFont();
      ImGui::TableNextColumn(); chip(ccol(s.k)); ImGui::SameLine(0, 0); ImGui::PushFont(fBold, 0.0f); text(INK, "%s", cname(s.k).c_str()); ImGui::PopFont();
      if (s.rank <= 3) { same(); tag("Great power", rgbU(0xb8, 0x8d, 0x34), rgbU(0x2a, 0x14, 0x06)); } else if (s.rank <= 6) { same(); tag("Secondary power", rgbU(0x8f, 0x76, 0x50)); }
      ImGui::TableNextColumn(); ImGui::PushFont(fBold, 0.0f); text(INK, "%d", jsRound(s.score)); ImGui::PopFont();
      ImGui::TableNextColumn(); text(INK, "%s", fmtPop(s.pop).c_str()); same(); meter(s.pop / maxP, rgbU(0x6f, 0x9a, 0x52), 40 * S);
      ImGui::TableNextColumn(); text(INK, "%.0f", s.econ); same(); meter(s.econ / maxE, rgbU(0x5f, 0x88, 0xb2), 40 * S);
      ImGui::TableNextColumn(); text(INK, "%d", s.ind);
      ImGui::TableNextColumn(); text(INK, "%d", s.armies);
      ImGui::TableNextColumn(); text(INK, "%d", s.provs); same(); small(MUTED, "%d states", s.states);
      ImGui::TableNextColumn(); text(INK, "%s", fmtK(s.gold).c_str());
      ImGui::TableNextColumn(); text(milCol(s.mil), "%.1f", s.mil);
      ImGui::TableNextColumn();
      if (me >= 0 && s.k != me) {
        int r = jsRound(rel(s.k, me)); text(r >= 0 ? POS : NEG, "%+d", r);
        if (atWar(me, s.k)) { same(); tag("War", rgbU(0x8e, 0x1f, 0x17)); }
        else if (isAlly(me, s.k)) { same(); tag("Ally", rgbU(0x2f, 0x52, 0x87)); }
        else if (hasNap(me, s.k)) { same(); tag("NAP", rgbU(0x2b, 0x68, 0x70)); }
        else if (truceUntil(me, s.k) > 0) { same(); tag("Truce", rgbU(0x8a, 0x6c, 0x14)); }
      } else if (s.k == me) small(MUTED, "you");
      else if (!enemiesOf(s.k).empty()) tag("At war", rgbU(0x8e, 0x1f, 0x17));
      ImGui::PopID();
    }
    ImGui::EndTable();
  }
  std::string dead; for (int k = 0; k < NCT; k++) if (!G->c[k].alive) dead += (dead.empty() ? "" : ", ") + cname(k);
  if (!dead.empty()) small(MUTED, "Fallen realms: %s.", dead.c_str());
  encyclopaedia();
}

void drawNationWindow() {
  NwState& nw = A.nw;
  if (nw.tab == NW_NONE) return;
  int k = nwNation();
  float w = std::min(1260 * S, A.W - 16 * S), h = A.H - 128 * S;
  beginPanel("##nw", {A.W / 2.f, 54 * S}, {w, h}, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse, {0.5f, 0});
  ImGuiWindow* win = ImGui::GetCurrentWindow(); ImDrawList* dl = ImGui::GetWindowDrawList();
  // the leather head band with the tabs
  float hh = 50 * S; ImVec2 a{win->Pos.x + 5 * S, win->Pos.y + 5 * S}, b{win->Pos.x + win->Size.x - 5 * S, win->Pos.y + hh};
  dl->AddRectFilledMultiColor(a, b, rgbU(0x6b, 0x1c, 0x25), rgbU(0x6b, 0x1c, 0x25), rgbU(0x45, 0x0f, 0x17), rgbU(0x45, 0x0f, 0x17));
  dl->AddLine({a.x, b.y}, b, GILT, 1.5f * S);
  ImGui::SetCursorScreenPos({a.x + 12 * S, a.y + 12 * S});
  chip(ccol(k), 18 * S); ImGui::SameLine();
  ImGui::PushFont(fBold, 21.0f); { ImVec2 p = ImGui::GetCursorScreenPos(); dl->AddText({p.x + 1, p.y + 1}, rgbU(0, 0, 0, 200), cname(k).c_str()); dl->AddText(p, GILT2, cname(k).c_str()); ImGui::Dummy(ImGui::CalcTextSize(cname(k).c_str())); } ImGui::PopFont();
  if (G->player < 0) {
    ImGui::SameLine(0, 12 * S);
    ImGui::SetNextItemWidth(160 * S);
    if (ImGui::BeginCombo("##nwk", cname(k).c_str())) {
      for (int x = 0; x < NCT; x++) if (G->c[x].alive && ImGui::Selectable(cname(x).c_str(), x == k)) { nw.k = x; VIEW.viewer = -1; }
      ImGui::EndCombo();
    }
  }
  static const char* NAMES[] = {"", "Production", "Budget", "Trade", "Population", "Nations"};
  ImGui::SameLine(0, 24 * S);
  for (int t = NW_PRODUCTION; t <= NW_NATIONS; t++) {
    if (t > NW_PRODUCTION) ImGui::SameLine(0, 3 * S);
    // every tab is pinned to the bottom of the head band, so they all sit on one line
    ImGui::SetCursorScreenPos({ImGui::GetCursorScreenPos().x, b.y - 30 * S});
    ImGui::PushFont(t == nw.tab ? fBold : nullptr, 15.0f);
    ImVec2 ts = ImGui::CalcTextSize(NAMES[t]); ImVec2 p = ImGui::GetCursorScreenPos();
    float bw = ts.x + 26 * S, bh = 30 * S;
    ImGui::PushID(t);
    if (ImGui::InvisibleButton("##t", {bw, bh})) nw.tab = t;
    bool hv = ImGui::IsItemHovered(); ImGui::PopID();
    if (t == nw.tab) { dl->AddRectFilled({p.x, p.y + 2 * S}, {p.x + bw, p.y + bh + 2 * S}, PAPER, 3 * S, ImDrawFlags_RoundCornersTop); dl->AddRect({p.x, p.y + 2 * S}, {p.x + bw, p.y + bh + 6 * S}, GILT, 3 * S, 1.0f, ImDrawFlags_RoundCornersTop); }
    else { dl->AddRectFilledMultiColor(p, {p.x + bw, p.y + bh}, rgbU(0x5e, 0x18, 0x22), rgbU(0x5e, 0x18, 0x22), rgbU(0x3f, 0x0e, 0x17), rgbU(0x3f, 0x0e, 0x17)); dl->AddRect(p, {p.x + bw, p.y + bh}, rgbU(0x2a, 0x08, 0x0d)); }
    dl->AddText({p.x + 13 * S, p.y + (bh - ts.y) / 2 + (t == nw.tab ? 3 * S : 0)}, t == nw.tab ? BUR : hv ? rgbU(0xff, 0xf6, 0xdc) : rgbU(0xe6, 0xcf, 0x9c), NAMES[t]);
    if (hv) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    ImGui::PopFont();
  }
  // close
  { ImVec2 back = ImGui::GetCursorScreenPos(); float s = 24 * S; ImVec2 p{b.x - s - 10 * S, a.y + 12 * S};
    ImGui::SetCursorScreenPos(p);
    if (ImGui::InvisibleButton("##nwx", {s, s})) nw.tab = NW_NONE;
    ImU32 c = ImGui::IsItemHovered() ? rgbU(255, 255, 255) : GILT2; float m = 6 * S;
    dl->AddLine({p.x + m, p.y + m}, {p.x + s - m, p.y + s - m}, c, 2 * S); dl->AddLine({p.x + s - m, p.y + m}, {p.x + m, p.y + s - m}, c, 2 * S);
    ImGui::SetCursorScreenPos(back); }
  ImGui::SetCursorScreenPos({win->Pos.x + 16 * S, b.y + 12 * S});
  ImGui::BeginChild("##nwbody", {win->Size.x - 32 * S, win->Size.y - hh - 24 * S});
  ImGui::PushFont(nullptr, 14.0f);
  switch (nw.tab) {
    case NW_PRODUCTION: production(k); break;
    case NW_BUDGET: budget(k); break;
    case NW_TRADE: trade(k); break;
    case NW_POPULATION: population(k); break;
    case NW_NATIONS: nations(k); break;
  }
  ImGui::PopFont();
  ImGui::EndChild();
  endPanel();
}
