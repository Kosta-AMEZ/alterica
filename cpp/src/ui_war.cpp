// War icons in the corner of the screen, and the war ledger they open.
#include "ui.h"
#include "imgui_internal.h"
#include <algorithm>
#include <cstdio>

using namespace D;
using namespace UI;

// crossed sabres, two flags on poles and a medallion split in the two nations' colours (drawn on a 72 x 64 grid)
static void warIcon(ImDrawList* dl, ImVec2 o, float size, RGB c1, RGB c2) {
  float s = size / 72;
  auto P = [&](float x, float y) { return ImVec2{o.x + x * s, o.y + y * s}; };
  ImU32 dark = rgbU(0x2a, 0x1a, 0x0c), steel = rgbU(0xd8, 0xdb, 0xe0);
  auto sabre = [&](ImVec2 a, ImVec2 m, ImVec2 b) { dl->AddBezierQuadratic(a, m, b, dark, 3.6f * s); dl->AddBezierQuadratic(a, m, b, steel, 2.2f * s); };
  sabre(P(14, 58), P(36, 46), P(58, 44)); sabre(P(58, 58), P(36, 46), P(14, 44));
  dl->AddLine(P(18, 52), P(14, 58), GILT, 3 * s); dl->AddLine(P(54, 52), P(58, 58), GILT, 3 * s);
  dl->AddLine(P(36, 52), P(9, 9), rgbU(0x3a, 0x24, 0x12), 2.6f * s); dl->AddLine(P(36, 52), P(63, 9), rgbU(0x3a, 0x24, 0x12), 2.6f * s);
  dl->AddCircleFilled(P(9, 9), 2.2f * s, GILT); dl->AddCircleFilled(P(63, 9), 2.2f * s, GILT);
  ImVec2 f1[] = {P(11.5f, 12.5f), P(0, 13), P(3, 27), P(17.5f, 22.5f)}; ImVec2 f2[] = {P(60.5f, 12.5f), P(72, 13), P(69, 27), P(54.5f, 22.5f)};
  dl->AddConvexPolyFilled(f1, 4, col(c1)); dl->AddPolyline(f1, 4, rgbU(0x1d, 0x12, 0x0a), 1.2f * s, ImDrawFlags_Closed);
  dl->AddConvexPolyFilled(f2, 4, col(c2)); dl->AddPolyline(f2, 4, rgbU(0x1d, 0x12, 0x0a), 1.2f * s, ImDrawFlags_Closed);
  ImVec2 c = P(36, 27);
  dl->AddCircleFilled(c, 14.5f * s, GILT); dl->AddCircle(c, 14.5f * s, rgbU(0x4a, 0x2e, 0x0c), 0, 1.2f * s);
  dl->PathArcTo(c, 12.5f * s, 3.14159265f / 2, 3.14159265f * 1.5f, 20); dl->PathFillConvex(col(c1));
  dl->PathArcTo(c, 12.5f * s, -3.14159265f / 2, 3.14159265f / 2, 20); dl->PathFillConvex(col(c2));
  dl->AddCircle(c, 12.5f * s, dark, 0, 1 * s); dl->AddLine(P(36, 14.5f), P(36, 39.5f), dark, 1.4f * s);
}

struct WarView { std::vector<int> us, them; int usL, themL, usSide, score; };
static WarView warView(const War& w) {
  int me = G->player >= 0 ? sideOf(w, G->player) : SIDE_NONE;
  int usSide = me != SIDE_NONE ? me : SIDE_ATT;
  WarView v;
  v.us = usSide == SIDE_ATT ? w.att : w.def; v.them = usSide == SIDE_ATT ? w.def : w.att;
  v.usL = usSide == SIDE_ATT ? w.la : w.ld; v.themL = usSide == SIDE_ATT ? w.ld : w.la;
  v.usSide = usSide; v.score = warScore(v.usL, v.themL);
  return v;
}

void drawWarIcons() {
  std::vector<War*> mine, others;
  for (auto& w : G->wars) { if (G->player >= 0 && sideOf(*w, G->player) != SIDE_NONE) mine.push_back(w.get()); else others.push_back(w.get()); }
  if (mine.empty() && others.empty()) return;
  float right = A.W - 420 * S;
  ImGui::SetNextWindowPos({right, A.H - 10 * S}, ImGuiCond_Always, {1, 1});
  ImGui::Begin("##waricons", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing);
  ImDrawList* dl = ImGui::GetWindowDrawList();
  if (!others.empty()) {
    ImGui::BeginGroup();
    if (A.warOthers) {
      ImVec2 p0 = ImGui::GetCursorScreenPos();
      ImGui::BeginGroup();
      for (War* w : others) {
        ImGui::PushID(w->id);
        int sc = warScore(w->la, w->ld);
        if (selectable("##wo", A.warOpen == w->id, ImGui::GetTextLineHeight() + 4 * S)) A.warOpen = A.warOpen == w->id ? -1 : w->id;
        chip(ccol(w->la)); ImGui::SameLine(0, 0); chip(ccol(w->ld)); ImGui::SameLine(0, 2 * S);
        text(INK, "%s", w->name.c_str()); same(8 * S); text(sc >= 0 ? POS : NEG, "%+d", sc);
        ImGui::PopID();
      }
      ImGui::EndGroup();
      ImVec2 q = ImGui::GetItemRectMax();
      dl->ChannelsSplit(2); dl->ChannelsSetCurrent(0);
      panelFrame(dl, {p0.x - 6 * S, p0.y - 4 * S}, {q.x + 6 * S, q.y + 4 * S});
      dl->ChannelsMerge();
      ImGui::Dummy({1, 6 * S});
    }
    char lab[64]; snprintf(lab, sizeof lab, "%s %d other war%s", A.warOthers ? "\xE2\x96\xBE" : "\xE2\x96\xB8", (int)others.size(), others.size() > 1 ? "s" : "");
    if (button(lab, B_MINI)) A.warOthers = !A.warOthers;
    ImGui::EndGroup();
    if (!mine.empty()) ImGui::SameLine(0, 10 * S);
  }
  for (size_t i = 0; i < mine.size(); i++) {
    War* w = mine[i]; WarView v = warView(*w);
    if (i) ImGui::SameLine(0, 6 * S);
    ImGui::PushID(w->id);
    float sz = 70 * S; ImVec2 p = ImGui::GetCursorScreenPos();
    if (ImGui::InvisibleButton("##wi", {sz, sz * 64 / 72 + 14 * S})) A.warOpen = A.warOpen == w->id ? -1 : w->id;
    bool hv = ImGui::IsItemHovered();
    if (A.warOpen == w->id || hv) dl->AddCircleFilled({p.x + sz / 2, p.y + sz * 0.42f}, sz * 0.5f, rgbU(232, 207, 138, A.warOpen == w->id ? 90 : 50));
    warIcon(dl, p, sz, ccol(v.usL), ccol(v.themL));
    char sc[16]; snprintf(sc, sizeof sc, "%+d", v.score);
    ImGui::PushFont(fBold, 14.0f); ImVec2 ts = ImGui::CalcTextSize(sc);
    ImVec2 bp{p.x + (sz - ts.x) / 2 - 5 * S, p.y + sz * 64 / 72 - 4 * S};
    dl->AddRectFilled(bp, {bp.x + ts.x + 10 * S, bp.y + ts.y + 2 * S}, PAPER, 3 * S); dl->AddRect(bp, {bp.x + ts.x + 10 * S, bp.y + ts.y + 2 * S}, BUR, 3 * S);
    dl->AddText({bp.x + 5 * S, bp.y + 1 * S}, v.score >= 0 ? POS : NEG, sc);
    ImGui::PopFont();
    if (hv) { ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); ImGui::SetTooltip("%s - war score %+d. Click for the war ledger", w->name.c_str(), v.score); }
    ImGui::PopID();
  }
  ImGui::End();
}

void drawWarPanel() {
  if (A.warOpen < 0) return;
  War* w = warById(A.warOpen);
  if (!w) { A.warOpen = -1; return; }
  WarView v = warView(*w); int pl = G->player; bool inWar = pl >= 0 && sideOf(*w, pl) != SIDE_NONE;
  int months = (int)std::floor((G->hour - w->start) / 720), days = (int)std::floor((G->hour - w->start) / 24);
  auto sum = [&](const std::vector<int>& ks, const std::vector<double>& o) { double s = 0; for (int k : ks) if (k < (int)o.size()) s += o[k]; return s; };
  double casUs = sum(v.us, w->cas), casThem = sum(v.them, w->cas);
  const WSParts& tu = wsParts(v.usL, v.themL); const WSParts& tt = wsParts(v.themL, v.usL);
  float width = std::min(760 * S, A.W - 40 * S);
  ImGui::SetNextWindowSizeConstraints({width, 0}, {width, A.H - 150 * S});
  beginPanel("##warpanel", {A.W / 2.f, 56 * S}, {0, 0}, ImGuiWindowFlags_AlwaysAutoResize, {0.5f, 0});
  if (closeButton("##wx")) A.warOpen = -1;
  ImDrawList* dl = ImGui::GetWindowDrawList();
  { ImVec2 p = ImGui::GetCursorScreenPos(); warIcon(dl, p, 86 * S, ccol(v.usL), ccol(v.themL)); ImGui::Dummy({86 * S, 78 * S}); }
  ImGui::SameLine(0, 12 * S);
  ImGui::BeginGroup();
  ImGui::Dummy({1, 10 * S});
  ImGui::PushFont(fBold, 23.0f); text(BUR, "%s", w->name.c_str()); ImGui::PopFont();
  ImGui::PushFont(fItalic, 13.5f);
  text(MUTED, "Declared by %s \xC2\xB7 %s \xC2\xB7 %s of war", cname(w->la).c_str(), dateStr(w->start).c_str(),
       months ? (std::to_string(months) + " month" + (months > 1 ? "s" : "")).c_str() : (std::to_string(days) + " days").c_str());
  ImGui::PopFont();
  ImGui::EndGroup();
  ImGui::BeginChild("##warbody", {0, 0}, ImGuiChildFlags_AutoResizeY, 0);
  // the two sides
  float W = ImGui::GetContentRegionAvail().x, half = (W - 40 * S) / 2;
  auto side = [&](const char* id, const char* head, const std::vector<int>& ks) {
    ImGui::BeginChild(id, {half, 0}, ImGuiChildFlags_AutoResizeY);
    ImGui::PushFont(fBold, 14.0f); text(BUR, "%s", head); ImGui::PopFont();
    for (int k : ks) {
      ImGui::PushID(k); float x0 = ImGui::GetCursorPosX();
      nationLink(k);
      ImGui::SameLine(x0 + half * 0.5f); small(MUTED, "%d armies", dotCount(k));
      ImGui::SameLine(x0 + half * 0.78f); text(NEG, "-%s", fmtPop(k < (int)w->cas.size() ? w->cas[k] : 0).c_str());
      ImGui::PopID();
    }
    ImGui::EndChild();
  };
  side("##us", inWar ? "Our side" : "Attackers", v.us);
  ImGui::SameLine(0, 10 * S); ImGui::PushFont(fItalic, 18.0f); text(BUR, "vs"); ImGui::PopFont(); ImGui::SameLine(0, 10 * S);
  side("##them", inWar ? "The enemy" : "Defenders", v.them);
  sh("War score");
  {
    double pc = clampv((v.score + 100) / 200.0, 0.0, 1.0);
    ImGui::PushFont(fBold, 13.0f);
    float lw = ImGui::CalcTextSize(cname(v.themL).c_str()).x, rw = ImGui::CalcTextSize(cname(v.usL).c_str()).x;
    text(INK, "%s", cname(v.themL).c_str()); ImGui::SameLine(0, 8 * S);
    ImVec2 p = ImGui::GetCursorScreenPos(); float bw = W - lw - rw - 24 * S, bh = 18 * S;
    dl->AddRectFilled(p, {p.x + bw, p.y + bh}, rgbU(0xd2, 0xbf, 0x95), 2 * S);
    float mid = p.x + bw / 2, at = p.x + (float)(bw * pc);
    if (at < mid) dl->AddRectFilled({at, p.y}, {mid, p.y + bh}, rgbU(0xa1, 0x24, 0x19, 200));
    else dl->AddRectFilled({mid, p.y}, {at, p.y + bh}, rgbU(0x2f, 0x6b, 0x24, 200));
    dl->AddLine({mid, p.y - 2 * S}, {mid, p.y + bh + 2 * S}, INK, 1.5f * S);
    dl->AddTriangleFilled({at - 5 * S, p.y - 4 * S}, {at + 5 * S, p.y - 4 * S}, {at, p.y + 2 * S}, BUR);
    dl->AddRect(p, {p.x + bw, p.y + bh}, RULE2, 2 * S);
    char sc[16]; snprintf(sc, sizeof sc, "%+d", v.score); ImVec2 ts = ImGui::CalcTextSize(sc);
    dl->AddText({mid - ts.x / 2, p.y + (bh - ts.y) / 2}, rgbU(0xff, 0xf6, 0xdc), sc);
    ImGui::Dummy({bw, bh}); ImGui::SameLine(0, 8 * S); text(INK, "%s", cname(v.usL).c_str());
    ImGui::PopFont();
  }
  ImGui::Dummy({1, 4 * S});
  {
    char b[6][3][96];
    snprintf(b[0][0], 96, "Their land we occupy"); snprintf(b[0][1], 96, "%d%%", jsRound(tu.occ)); snprintf(b[0][2], 96, "of their people \xC2\xB7 +%.1f", tu.occ);
    snprintf(b[1][0], 96, "Their cities we hold"); snprintf(b[1][1], 96, "%d%s", tu.nc, tu.cap ? " \xE2\x98\x85" : ""); snprintf(b[1][2], 96, "+%.1f", tu.cities);
    snprintf(b[2][0], 96, "Our battle record"); snprintf(b[2][1], 96, "%d won", tu.won); snprintf(b[2][2], 96, "%d armies destroyed \xC2\xB7 +%.1f", tu.kills, tu.battles);
    snprintf(b[3][0], 96, "Our land they occupy"); snprintf(b[3][1], 96, "%d%%", jsRound(tt.occ)); snprintf(b[3][2], 96, "-%.1f", tt.occ);
    snprintf(b[4][0], 96, "Our cities they hold"); snprintf(b[4][1], 96, "%d%s", tt.nc, tt.cap ? " \xE2\x98\x85" : ""); snprintf(b[4][2], 96, "-%.1f", tt.cities);
    snprintf(b[5][0], 96, "Their battle record"); snprintf(b[5][1], 96, "%d won", tt.won); snprintf(b[5][2], 96, "%d armies destroyed \xC2\xB7 -%.1f", tt.kills, tt.battles);
    float cw = (W - 16 * S) / 3, chh = 60 * S;
    for (int i = 0; i < 6; i++) {
      if (i % 3) ImGui::SameLine(0, 8 * S);
      ImVec2 p = ImGui::GetCursorScreenPos();
      dl->AddRectFilled(p, {p.x + cw, p.y + chh}, rgbU(255, 252, 240, 110), 2 * S); dl->AddRect(p, {p.x + cw, p.y + chh}, RULE, 2 * S);
      ImGui::SetCursorScreenPos({p.x + 8 * S, p.y + 4 * S});
      ImGui::BeginGroup();
      ImGui::PushFont(nullptr, 12.0f); text(MUTED, "%s", b[i][0]); ImGui::PopFont();
      ImGui::PushFont(fBold, 17.0f); text(i < 3 ? POS : NEG, "%s", b[i][1]); ImGui::PopFont();
      ImGui::PushFont(nullptr, 11.5f); text(MUTED, "%s", b[i][2]); ImGui::PopFont();
      ImGui::EndGroup();
      ImGui::SetCursorScreenPos(p); ImGui::Dummy({cw, chh});
    }
  }
  small(MUTED, "War score is what each side holds right now: occupied provinces count by their share of the enemy's people (all of it = 100), each city held adds %g (a capital %g), and every battle won adds %g and every army destroyed %g, up to %g. Updated daily.",
        def.wsCity, def.wsCapital, def.wsBattle, def.wsKill, def.wsBattleCap);
  sh("Casualties");
  {
    int won = 0, lost = 0, ongoing = 0;
    for (auto& bt : w->battles) { if (bt.end < 0) ongoing++; else if (bt.win == v.usSide) won++; else if (bt.win != SIDE_NONE) lost++; }
    double ku = sum(v.us, w->killed), kt = sum(v.them, w->killed);
    float cw = (W - 16 * S) / 3;
    auto cell = [&](const std::string& top, const std::string& big, ImU32 bc, const std::string& bottom) {
      ImGui::BeginGroup(); ImGui::PushFont(nullptr, 12.0f); text(MUTED, "%s", top.c_str()); ImGui::PopFont();
      ImGui::PushFont(fBold, 17.0f); text(bc, "%s", big.c_str()); ImGui::PopFont(); ImGui::PushFont(nullptr, 11.5f); text(MUTED, "%s", bottom.c_str()); ImGui::PopFont(); ImGui::EndGroup();
    };
    float x0 = ImGui::GetCursorPosX();
    cell(inWar ? "We lost" : cname(v.usL) + "'s side lost", fmtPop(casUs) + " men", NEG, std::to_string((int)ku) + (ku == 1 ? " army" : " armies") + " destroyed");
    ImGui::SameLine(x0 + cw + 8 * S);
    cell(inWar ? "They lost" : cname(v.themL) + "'s side lost", fmtPop(casThem) + " men", NEG, std::to_string((int)kt) + (kt == 1 ? " army" : " armies") + " destroyed");
    ImGui::SameLine(x0 + 2 * (cw + 8 * S));
    cell("Battles", std::to_string(w->battles.size()), INK, std::to_string(won) + " won \xC2\xB7 " + std::to_string(lost) + " lost \xC2\xB7 " + std::to_string(ongoing) + " ongoing");
  }
  sh("Battles");
  if (w->battles.empty()) small(MUTED, "No battles yet. A battle is all the fighting in one province, until a week passes without combat there.");
  else if (ImGui::BeginTable("##battles", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_ScrollY, {0, std::min(260 * S, 30 * S * (w->battles.size() + 1))})) {
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn("Battle", ImGuiTableColumnFlags_WidthStretch, 2);
    ImGui::TableSetupColumn((cname(v.usL) + " losses").c_str(), ImGuiTableColumnFlags_WidthStretch, 1);
    ImGui::TableSetupColumn((cname(v.themL) + " losses").c_str(), ImGuiTableColumnFlags_WidthStretch, 1);
    ImGui::TableSetupColumn("Result", ImGuiTableColumnFlags_WidthStretch, 1.2f);
    ImGui::PushStyleColor(ImGuiCol_Text, v4(BUR)); ImGui::TableHeadersRow(); ImGui::PopStyleColor();
    for (int i = (int)w->battles.size() - 1; i >= 0; i--) {
      const Battle& bt = w->battles[i];
      double lu = 0, lt = 0, ku = 0, kt = 0;
      for (size_t k = 0; k < bt.loss.size(); k++) {
        bool us = std::find(v.us.begin(), v.us.end(), (int)k) != v.us.end();
        (us ? lu : lt) += bt.loss[k]; (us ? ku : kt) += k < bt.killed.size() ? bt.killed[k] : 0;
      }
      ImGui::TableNextRow(); ImGui::PushID(i);
      ImGui::TableNextColumn();
      if (ImGui::Selectable("##b", false, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap)) gotoProv(bt.p);
      ImGui::SameLine(0, 0);
      ImGui::BeginGroup();
      ImGui::PushFont(fBold, 0.0f); text(INK, "Battle of %s", provs[bt.p].name.c_str()); ImGui::PopFont();
      small(MUTED, "%s%s", dateStr(bt.start, true).c_str(), bt.end >= 0 ? (" - " + dateStr(bt.end, true)).c_str() : "");
      ImGui::EndGroup();
      ImGui::TableNextColumn(); text(NEG, "%s", fmtPop(lu).c_str()); if (ku) { same(); small(NEG, "(%d arm%s)", (int)ku, ku > 1 ? "ies" : "y"); }
      ImGui::TableNextColumn(); text(NEG, "%s", fmtPop(lt).c_str()); if (kt) { same(); small(NEG, "(%d arm%s)", (int)kt, kt > 1 ? "ies" : "y"); }
      ImGui::TableNextColumn();
      if (bt.end < 0) tag("Ongoing", rgbU(0x8a, 0x6c, 0x14));
      else if (bt.win == v.usSide) tag((cname(v.usL) + " victory").c_str(), rgbU(0x3a, 0x6a, 0x2a));
      else tag((cname(v.themL) + " victory").c_str(), rgbU(0x8e, 0x1f, 0x17));
      ImGui::PopID();
    }
    ImGui::EndTable();
  }
  if (inWar) {
    ImGui::Dummy({1, 4 * S});
    for (size_t i = 0; i < v.them.size(); i++) {
      if (i) same(6 * S);
      ImGui::PushID((int)i);
      if (button(("Negotiate peace with " + cname(v.them[i]) + "\xE2\x80\xA6").c_str(), B_GOLD)) { computeWarScores(); openPeace(v.them[i]); }
      ImGui::PopID();
    }
  }
  ImGui::EndChild();
  endPanel();
}
