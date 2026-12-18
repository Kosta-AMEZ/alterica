// The parchment-and-leather look: fonts, colours and the small widgets every window is built from.
#include "ui.h"
#include "imgui_internal.h"
#include "mapfield.h"
#include <cstdarg>
#include <cstdio>
#include <algorithm>

namespace UI {
float S = 1;
ImFont *fSerif = nullptr, *fBold = nullptr, *fItalic = nullptr, *fCinzel = nullptr;
static Texture2D paperTex{};

static ImFont* addFont(const char* rel, bool symbols) {
  ImGuiIO& io = ImGui::GetIO();
  ImFontConfig cfg; cfg.OversampleH = 2; cfg.OversampleV = 2;
  ImFont* f = io.Fonts->AddFontFromFileTTF(dataPath(rel).c_str(), 15.0f, &cfg);
  if (!f) return io.Fonts->AddFontDefault();
  if (symbols) {
    ImFontConfig m; m.MergeMode = true; m.OversampleH = 2; m.OversampleV = 2;
    io.Fonts->AddFontFromFileTTF(dataPath("fonts/Symbols.ttf").c_str(), 15.0f, &m);
  }
  return f;
}
void loadFonts() {
  ImGuiIO& io = ImGui::GetIO();
  io.Fonts->Clear();
  fSerif = addFont("fonts/OldStandard-Regular.ttf", true);
  fBold = addFont("fonts/OldStandard-Bold.ttf", true);
  fItalic = addFont("fonts/OldStandard-Italic.ttf", true);
  fCinzel = addFont("fonts/Cinzel-VF.ttf", true);
  io.FontDefault = fSerif;
}

void setupStyle() {
  ImGuiStyle& st = ImGui::GetStyle();
  st = ImGuiStyle();
  st.WindowPadding = {14, 12}; st.FramePadding = {7, 4}; st.ItemSpacing = {7, 5}; st.ItemInnerSpacing = {5, 4};
  st.WindowRounding = 3; st.FrameRounding = 2; st.GrabRounding = 2; st.ScrollbarRounding = 2; st.ChildRounding = 2; st.PopupRounding = 3;
  st.WindowBorderSize = 0; st.FrameBorderSize = 1; st.PopupBorderSize = 1; st.ScrollbarSize = 12; st.GrabMinSize = 12;
  st.FontSizeBase = 15;
  ImVec4* c = st.Colors;
  c[ImGuiCol_Text] = v4(INK); c[ImGuiCol_TextDisabled] = v4(MUTED);
  c[ImGuiCol_WindowBg] = v4(PAPER); c[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0); c[ImGuiCol_PopupBg] = v4(rgbU(0xee, 0xe3, 0xc6, 250));
  c[ImGuiCol_Border] = v4(RULE2); c[ImGuiCol_BorderShadow] = ImVec4(0, 0, 0, 0);
  c[ImGuiCol_FrameBg] = v4(rgbU(0xf3, 0xea, 0xd4)); c[ImGuiCol_FrameBgHovered] = v4(rgbU(0xfb, 0xf3, 0xde)); c[ImGuiCol_FrameBgActive] = v4(rgbU(0xe4, 0xd2, 0xab));
  c[ImGuiCol_TitleBg] = v4(BUR2); c[ImGuiCol_TitleBgActive] = v4(BUR); c[ImGuiCol_TitleBgCollapsed] = v4(BUR2);
  c[ImGuiCol_ScrollbarBg] = v4(rgbU(0xc7, 0xb4, 0x8b, 120)); c[ImGuiCol_ScrollbarGrab] = v4(RULE2); c[ImGuiCol_ScrollbarGrabHovered] = v4(BUR); c[ImGuiCol_ScrollbarGrabActive] = v4(BUR2);
  c[ImGuiCol_CheckMark] = v4(BUR); c[ImGuiCol_SliderGrab] = v4(BUR); c[ImGuiCol_SliderGrabActive] = v4(BUR2);
  c[ImGuiCol_Button] = v4(BUR); c[ImGuiCol_ButtonHovered] = v4(rgbU(0x97, 0x40, 0x4a)); c[ImGuiCol_ButtonActive] = v4(BUR2);
  c[ImGuiCol_Header] = v4(rgbU(0x6b, 0x1c, 0x25, 40)); c[ImGuiCol_HeaderHovered] = v4(rgbU(0x6b, 0x1c, 0x25, 28)); c[ImGuiCol_HeaderActive] = v4(rgbU(0x6b, 0x1c, 0x25, 60));
  c[ImGuiCol_Separator] = v4(RULE); c[ImGuiCol_TableHeaderBg] = ImVec4(0, 0, 0, 0); c[ImGuiCol_TableBorderStrong] = v4(RULE2); c[ImGuiCol_TableBorderLight] = v4(rgbU(120, 90, 50, 46));
  c[ImGuiCol_TableRowBg] = ImVec4(0, 0, 0, 0); c[ImGuiCol_TableRowBgAlt] = v4(rgbU(255, 250, 235, 40));
  c[ImGuiCol_ModalWindowDimBg] = v4(rgbU(20, 10, 5, 110)); c[ImGuiCol_NavCursor] = v4(GILT);
  st.ScaleAllSizes(S);
  st.FontScaleDpi = S;
  // a faint paper grain, tiled over every panel
  Image im = GenImageColor(256, 256, BLANK);
  unsigned char* px = (unsigned char*)im.data;
  for (int y = 0; y < 256; y++) for (int x = 0; x < 256; x++) {
    double n = MF::fbm(x / 3.0, y / 3.0, 77, 3) * 0.6 + MF::fbm(x / 40.0, y / 40.0, 79, 3) * 0.4;
    unsigned char* o = &px[(y * 256 + x) * 4];
    int dark = n < 0.5; o[0] = dark ? 90 : 255; o[1] = dark ? 60 : 250; o[2] = dark ? 25 : 235;
    o[3] = (unsigned char)(std::abs(n - 0.5) * 2 * 70);
  }
  paperTex = LoadTextureFromImage(im); UnloadImage(im);
  SetTextureWrap(paperTex, TEXTURE_WRAP_REPEAT); SetTextureFilter(paperTex, TEXTURE_FILTER_BILINEAR);
}

// ---------------- panels ----------------
void panelFrame(ImDrawList* dl, ImVec2 a, ImVec2 b, bool big) {
  float s = S;
  dl->AddRectFilled(a, b, PAPER, 3 * s);
  // light from the upper left, warm shade at the lower right
  dl->AddRectFilledMultiColor(a, b, rgbU(255, 250, 235, 60), rgbU(255, 250, 235, 10), rgbU(150, 105, 45, 40), rgbU(255, 250, 235, 25));
  if (paperTex.id) dl->AddImage(ImTextureID(paperTex.id), a, b, {a.x / 256, a.y / 256}, {b.x / 256, b.y / 256});
  dl->AddRect(a, b, BUR3, 3 * s, 1.0f, 0);
  float i1 = (big ? 2.5f : 1.5f) * s;
  dl->AddRect({a.x + i1, a.y + i1}, {b.x - i1, b.y - i1}, BUR, 2 * s, 2 * s, 0);
  float i2 = (big ? 4 : 3) * s;
  dl->AddRect({a.x + i2, a.y + i2}, {b.x - i2, b.y - i2}, GILT, 2 * s, 1.0f, 0);
  if (big) {
    // gilt corner pieces
    float c = 18 * s, o = 7 * s;
    ImVec2 cs[4] = {{a.x + o, a.y + o}, {b.x - o, a.y + o}, {a.x + o, b.y - o}, {b.x - o, b.y - o}};
    for (int i = 0; i < 4; i++) {
      float sx = (i & 1) ? -1 : 1, sy = (i & 2) ? -1 : 1; ImVec2 p = cs[i];
      dl->AddLine({p.x, p.y + sy * c}, p, GILT, 1.6f * s); dl->AddLine(p, {p.x + sx * c, p.y}, GILT, 1.6f * s);
      dl->AddCircleFilled({p.x + sx * 4 * s, p.y + sy * 4 * s}, 2.2f * s, GILT);
    }
  }
}
bool beginPanel(const char* id, ImVec2 pos, ImVec2 size, ImGuiWindowFlags extra, ImVec2 pivot) {
  ImGui::SetNextWindowPos(pos, ImGuiCond_Always, pivot);
  if (size.x > 0 || size.y > 0) ImGui::SetNextWindowSize(size, ImGuiCond_Always);
  ImGui::PushStyleColor(ImGuiCol_WindowBg, v4(PAPER));
  ImGuiWindowFlags f = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | extra;
  bool open = ImGui::Begin(id, nullptr, f);
  ImGui::PopStyleColor();
  ImGuiWindow* w = ImGui::GetCurrentWindow();
  bool big = w->Size.x > 600 * S && w->Size.y > 300 * S;
  // the frame goes on top of the plain background, under the content
  ImDrawList* dl = ImGui::GetWindowDrawList();
  dl->PushClipRectFullScreen();
  panelFrame(dl, w->Pos, {w->Pos.x + w->Size.x, w->Pos.y + w->Size.y}, big);
  dl->PopClipRect();
  return open;
}
void endPanel() { ImGui::End(); }

bool closeButton(const char* id) {
  ImGuiWindow* w = ImGui::GetCurrentWindow();
  float s = 22 * S;
  ImVec2 p{w->Pos.x + w->Size.x - s - 9 * S, w->Pos.y + 6 * S};
  ImVec2 back = ImGui::GetCursorScreenPos();
  ImGui::SetCursorScreenPos(p);
  bool r = ImGui::InvisibleButton(id, {s, s});
  bool h = ImGui::IsItemHovered();
  ImDrawList* dl = ImGui::GetWindowDrawList();
  ImU32 c = h ? NEG : BUR; float m = 6 * S;
  dl->AddLine({p.x + m, p.y + m}, {p.x + s - m, p.y + s - m}, c, 2 * S); dl->AddLine({p.x + s - m, p.y + m}, {p.x + m, p.y + s - m}, c, 2 * S);
  ImGui::SetCursorScreenPos(back);
  return r;
}

// ---------------- text ----------------
static char buf[4096];
void text(ImU32 c, const char* fmt, ...) {
  va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap);
  ImGui::PushStyleColor(ImGuiCol_Text, c); ImGui::TextUnformatted(buf); ImGui::PopStyleColor();
}
// wrap at the window edge unless the caller already set a wrap position
static void wrapText(const char* t) {
  bool own = ImGui::GetCurrentWindow()->DC.TextWrapPos < 0;
  if (own) ImGui::PushTextWrapPos(0);
  ImGui::TextUnformatted(t);
  if (own) ImGui::PopTextWrapPos();
}
void textWrapped(ImU32 c, const char* fmt, ...) {
  va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap);
  ImGui::PushStyleColor(ImGuiCol_Text, c); wrapText(buf); ImGui::PopStyleColor();
}
void small(ImU32 c, const char* fmt, ...) {
  va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap);
  ImGui::PushFont(nullptr, 13.0f);
  ImGui::PushStyleColor(ImGuiCol_Text, c); wrapText(buf); ImGui::PopStyleColor();
  ImGui::PopFont();
}
void ph(const char* s) {
  ImGui::PushFont(fBold, 19.0f);
  text(BUR, "%s", s);
  ImGui::PopFont();
  ImVec2 p = ImGui::GetCursorScreenPos(); float w = ImGui::GetContentRegionAvail().x;
  ImDrawList* dl = ImGui::GetWindowDrawList();
  dl->AddLine({p.x, p.y}, {p.x + w, p.y}, BUR, 2 * S);
  dl->AddLine({p.x, p.y + 4 * S}, {p.x + w, p.y + 4 * S}, RULE, 1);
  ImGui::Dummy({w, 8 * S});
}
void sh(const char* s) {
  ImGui::Dummy({1, 3 * S});
  ImVec2 p = ImGui::GetCursorScreenPos(); float w = ImGui::GetContentRegionAvail().x;
  ImGui::PushFont(fBold, 14.5f);
  float h = ImGui::GetTextLineHeight() + 4 * S;
  ImDrawList* dl = ImGui::GetWindowDrawList();
  dl->AddRectFilledMultiColor(p, {p.x + w * 0.7f, p.y + h}, rgbU(107, 28, 37, 26), 0, 0, rgbU(107, 28, 37, 26));
  dl->AddLine({p.x, p.y + h}, {p.x + w, p.y + h}, RULE, 1);
  ImGui::SetCursorScreenPos({p.x + 6 * S, p.y + 2 * S});
  text(BUR, "%s", s);
  ImGui::PopFont();
  ImGui::SetCursorScreenPos({p.x, p.y + h + 4 * S});
  ImGui::Dummy({0, 0});
}
void kv(const char* key, float keyW) {
  if (keyW <= 0) keyW = 88 * S;
  float x = ImGui::GetCursorPosX();
  text(MUTED, "%s", key);
  ImGui::SameLine(x + keyW);
}
void same(float sp) { ImGui::SameLine(0, sp < 0 ? 4 * S : sp); }

// ---------------- marks ----------------
void chip(RGB c, float size) {
  if (size <= 0) size = 11 * S;
  ImVec2 p = ImGui::GetCursorScreenPos(); float lh = ImGui::GetTextLineHeight();
  ImVec2 a{p.x, p.y + (lh - size) / 2 + 1}, b{a.x + size, a.y + size};
  ImDrawList* dl = ImGui::GetWindowDrawList();
  dl->AddRectFilled(a, b, col(c), 1.5f * S); dl->AddRect(a, b, rgbU(0x2a, 0x1c, 0x10), 1.5f * S);
  ImGui::Dummy({size + 3 * S, lh});
}
bool nationLink(int k, bool bold) {
  ImGui::BeginGroup();
  chip(ccol(k)); ImGui::SameLine(0, 0);
  if (bold) ImGui::PushFont(fBold, 0.0f);
  const char* nm = cname(k).c_str();
  ImVec2 p = ImGui::GetCursorScreenPos(); ImVec2 ts = ImGui::CalcTextSize(nm);
  ImGui::PushID(k + 10000);
  bool r = ImGui::InvisibleButton("nl", {ts.x, ImGui::GetTextLineHeight()});
  bool h = ImGui::IsItemHovered();
  ImGui::PopID();
  ImDrawList* dl = ImGui::GetWindowDrawList();
  dl->AddText({p.x, p.y}, h ? BUR : INK, nm);
  dl->AddLine({p.x, p.y + ts.y}, {p.x + ts.x, p.y + ts.y}, h ? BUR : RULE2, 1);
  if (bold) ImGui::PopFont();
  ImGui::EndGroup();
  if (h) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
  if (r && G) openCountry(k);
  return r;
}
void tag(const char* s, ImU32 bg, ImU32 fg) {
  ImGui::PushFont(nullptr, 12.0f);
  ImVec2 ts = ImGui::CalcTextSize(s); ImVec2 p = ImGui::GetCursorScreenPos();
  float px = 5 * S, py = 1 * S;
  ImDrawList* dl = ImGui::GetWindowDrawList();
  float lh = ImGui::GetTextLineHeight();
  dl->AddRectFilled({p.x, p.y}, {p.x + ts.x + px * 2, p.y + lh + py * 2}, bg, 2 * S);
  dl->AddRect({p.x, p.y}, {p.x + ts.x + px * 2, p.y + lh + py * 2}, rgbU(40, 20, 10, 100), 2 * S);
  dl->AddText({p.x + px, p.y + py}, fg, s);
  ImGui::Dummy({ts.x + px * 2, lh + py * 2});
  ImGui::PopFont();
}
void meter(double v, ImU32 fill, float w, float h) {
  if (w <= 0) w = 60 * S; if (h <= 0) h = 7 * S;
  ImVec2 p = ImGui::GetCursorScreenPos(); float lh = ImGui::GetTextLineHeight();
  ImVec2 a{p.x, p.y + (lh - h) / 2 + 1}, b{a.x + w, a.y + h};
  ImDrawList* dl = ImGui::GetWindowDrawList();
  dl->AddRectFilled(a, b, rgbU(0xd2, 0xbf, 0x95), 1.5f * S);
  float f = (float)clampv(v, 0.0, 1.0);
  if (f > 0) dl->AddRectFilledMultiColor(a, {a.x + w * f, b.y}, fill, fill, (fill & 0x00ffffff) | 0xff000000, (fill & 0x00ffffff) | 0xff000000);
  dl->AddRect(a, b, RULE2, 1.5f * S);
  ImGui::Dummy({w, lh});
}
void stackBar(const std::vector<std::pair<double, ImU32>>& parts, const std::vector<std::string>& labels, float w, float h) {
  if (w <= 0) w = ImGui::GetContentRegionAvail().x; if (h <= 0) h = 10 * S;
  double tot = 0; for (auto& p : parts) tot += std::max(0.0, p.first);
  ImVec2 a = ImGui::GetCursorScreenPos(); ImDrawList* dl = ImGui::GetWindowDrawList();
  dl->AddRectFilled(a, {a.x + w, a.y + h}, rgbU(0xd2, 0xbf, 0x95));
  float x = a.x; ImVec2 m = ImGui::GetMousePos();
  for (size_t i = 0; i < parts.size(); i++) {
    if (parts[i].first <= 0 || tot <= 0) continue;
    float pw = (float)(parts[i].first / tot * w);
    dl->AddRectFilled({x, a.y}, {x + pw, a.y + h}, parts[i].second);
    if (m.x >= x && m.x < x + pw && m.y >= a.y && m.y < a.y + h && ImGui::IsWindowHovered())
      ImGui::SetTooltip("%s: %s (%s)", labels[i].c_str(), fmtPop(parts[i].first).c_str(), pct(parts[i].first / tot).c_str());
    x += pw;
  }
  dl->AddRect(a, {a.x + w, a.y + h}, RULE2);
  ImGui::Dummy({w, h});
}
void icon(int which, float size) {
  float lh = ImGui::GetTextLineHeight(); if (size <= 0) size = lh * 0.95f;
  ImVec2 p = ImGui::GetCursorScreenPos(); ImVec2 c{p.x + size / 2, p.y + lh / 2 + 0.5f};
  ImDrawList* dl = ImGui::GetWindowDrawList(); float r = size * 0.42f;
  switch (which) {
    case IC_GOLD:
      dl->AddCircleFilled(c, r, rgbU(0xd9, 0xb2, 0x4c)); dl->AddCircle(c, r, rgbU(0x7a, 0x55, 0x10), 0, 1.2f);
      dl->AddCircle(c, r * 0.62f, rgbU(0x9a, 0x70, 0x1c), 0, 1); break;
    case IC_PEOPLE:
      dl->AddCircleFilled({c.x - r * 0.45f, c.y - r * 0.45f}, r * 0.32f, rgbU(0x5a, 0x3a, 0x1c));
      dl->AddCircleFilled({c.x + r * 0.45f, c.y - r * 0.35f}, r * 0.28f, rgbU(0x5a, 0x3a, 0x1c, 200));
      dl->PathArcTo({c.x - r * 0.45f, c.y + r}, r * 0.62f, 3.14159265f, 2 * 3.14159265f); dl->PathFillConvex(rgbU(0x5a, 0x3a, 0x1c));
      dl->PathArcTo({c.x + r * 0.45f, c.y + r}, r * 0.52f, 3.14159265f, 2 * 3.14159265f); dl->PathFillConvex(rgbU(0x5a, 0x3a, 0x1c, 200));
      break;
    case IC_MEN: {
      ImU32 k = rgbU(0x3a, 0x2a, 0x1a);
      dl->AddCircleFilled({c.x, c.y - r * 0.35f}, r * 0.36f, k);
      dl->PathArcTo({c.x, c.y + r}, r * 0.7f, 3.14159265f, 2 * 3.14159265f); dl->PathFillConvex(k);
      dl->AddLine({c.x + r * 0.75f, c.y + r}, {c.x + r * 0.75f, c.y - r}, k, 1.3f);
      break;
    }
    case IC_ARMY: dl->AddCircleFilled(c, r * 0.8f, rgbU(0x6b, 0x1c, 0x25)); dl->AddCircle(c, r * 0.8f, INK, 0, 1.2f); break;
    case IC_CITY: dl->AddRectFilled({c.x - r * 0.7f, c.y - r * 0.7f}, {c.x + r * 0.7f, c.y + r * 0.7f}, rgbU(0x6b, 0x1c, 0x25)); dl->AddRect({c.x - r * 0.7f, c.y - r * 0.7f}, {c.x + r * 0.7f, c.y + r * 0.7f}, INK); break;
    case IC_WAR: {
      ImU32 k = rgbU(0xc8, 0x46, 0x3a);
      dl->AddLine({c.x - r, c.y + r}, {c.x + r, c.y - r}, k, 2); dl->AddLine({c.x - r, c.y - r}, {c.x + r, c.y + r}, k, 2);
      break;
    }
    case IC_STAR: {
      ImVec2 pts[10];
      for (int j = 0; j < 10; j++) { float a = -3.14159265f / 2 + j * 3.14159265f / 5, q = (j % 2) ? r * 0.45f : r; pts[j] = {c.x + cosf(a) * q, c.y + sinf(a) * q}; }
      dl->AddConcavePolyFilled(pts, 10, GILT); dl->AddPolyline(pts, 10, rgbU(0x5a, 0x3a, 0x12), 1.0f, ImDrawFlags_Closed);
      break;
    }
  }
  ImGui::Dummy({size, lh});
}
void tip(const char* fmt, ...) {
  if (!ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled | ImGuiHoveredFlags_DelayShort)) return;
  va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap);
  ImGui::BeginTooltip(); ImGui::PushTextWrapPos(340 * S); ImGui::TextUnformatted(buf); ImGui::PopTextWrapPos(); ImGui::EndTooltip();
}
void tipWrapped(const std::string& s) { tip("%s", s.c_str()); }

bool button(const char* label, int style, bool enabled, const char* sub, float w) {
  ImGui::PushID(label); ImGui::PushID(sub ? sub : "");
  const char* end = ImGui::FindRenderedTextEnd(label);
  bool mini = style == B_MINI || style == B_MINI_ON, top = style == B_TOP || style == B_TOP_ON;
  float fs = mini ? 13.0f : top ? 14.0f : 14.5f;
  ImGui::PushFont(top ? fBold : nullptr, fs);
  ImVec2 ts = ImGui::CalcTextSize(label, end);
  ImVec2 ss{0, 0};
  if (sub) { ImGui::PushFont(nullptr, 12.0f); ss = ImGui::CalcTextSize(sub); ImGui::PopFont(); }
  float padX = (mini ? 7 : 12) * S, padY = (mini ? 2 : top ? 4 : 5) * S;
  float bw = w > 0 ? w : std::max(ts.x, ss.x) + padX * 2;
  float bh = ts.y + padY * 2 + (sub ? ss.y : 0);
  ImVec2 p = ImGui::GetCursorScreenPos();
  bool r = ImGui::InvisibleButton("b", {bw, bh}) && enabled;
  bool h = ImGui::IsItemHovered() && enabled, act = ImGui::IsItemActive() && enabled;
  ImDrawList* dl = ImGui::GetWindowDrawList();
  ImVec2 a = p, b{p.x + bw, p.y + bh};
  ImU32 t1, t2, txt, border; float rnd = 2 * S;
  switch (style) {
    case B_GOLD: t1 = h ? rgbU(0xf0, 0xd7, 0x8f) : rgbU(0xe6, 0xc9, 0x77); t2 = rgbU(0x9c, 0x74, 0x26); txt = rgbU(0x2a, 0x1a, 0x08); border = rgbU(0x6a, 0x4a, 0x14); break;
    case B_RED: t1 = h ? rgbU(0xb8, 0x36, 0x2a) : rgbU(0xa3, 0x2a, 0x1f); t2 = rgbU(0x7a, 0x18, 0x10); txt = rgbU(0xf5, 0xe7, 0xc4); border = rgbU(0x3e, 0x09, 0x05); break;
    case B_GHOST: t1 = t2 = h ? rgbU(107, 28, 37, 20) : 0; txt = h ? BUR : INK; border = RULE2; break;
    case B_MINI: t1 = h ? rgbU(0xfb, 0xf3, 0xde) : rgbU(0xf3, 0xea, 0xd4); t2 = rgbU(0xdc, 0xcb, 0xa5); txt = h ? BUR : INK; border = h ? BUR : RULE2; break;
    case B_MINI_ON: t1 = rgbU(0xe2, 0xc0, 0x6a); t2 = rgbU(0xb8, 0x8d, 0x34); txt = rgbU(0x2a, 0x14, 0x06); border = rgbU(0x6a, 0x4a, 0x14); break;
    case B_TOP: t1 = h ? rgbU(0xfb, 0xf3, 0xde) : rgbU(0xf2, 0xe7, 0xcd); t2 = h ? rgbU(0xe4, 0xd2, 0xab) : rgbU(0xd9, 0xc5, 0x9c); txt = h ? rgbU(0x8a, 0x1e, 0x2a) : BUR2; border = rgbU(0x2a, 0x08, 0x0d); break;
    case B_TOP_ON: t1 = rgbU(0xe2, 0xc0, 0x6a); t2 = rgbU(0xb8, 0x8d, 0x34); txt = rgbU(0x2a, 0x14, 0x06); border = rgbU(0x2a, 0x08, 0x0d); break;
    default: t1 = h ? rgbU(0x97, 0x40, 0x4a) : rgbU(0x83, 0x31, 0x3a); t2 = h ? rgbU(0x56, 0x18, 0x21) : rgbU(0x4d, 0x14, 0x1b); txt = h ? rgbU(0xff, 0xf6, 0xdc) : rgbU(0xf5, 0xe7, 0xc4); border = BUR3; break;
  }
  if (act) std::swap(t1, t2);
  if (t1 || t2) dl->AddRectFilledMultiColor(a, b, t1, t1, t2, t2);
  if (style == B_LEATHER || style == B_RED) dl->AddRect({a.x + 1, a.y + 1}, {b.x - 1, b.y - 1}, h ? GILT2 : rgbU(201, 162, 74, 115), rnd);
  dl->AddRect(a, b, border, rnd);
  if (!enabled) dl->AddRectFilled(a, b, rgbU(0xdc, 0xcd, 0xaa, 140), rnd);
  float ty = a.y + padY;
  dl->AddText({a.x + (bw - ts.x) / 2, ty}, txt, label, end);
  ImGui::PopFont();
  if (sub) {
    ImGui::PushFont(nullptr, 12.0f);
    ImU32 sc = style == B_GOLD ? rgbU(0x4a, 0x32, 0x0c) : style == B_LEATHER || style == B_RED ? rgbU(0xe6, 0xcf, 0x9c) : MUTED;
    dl->AddText({a.x + (bw - ss.x) / 2, ty + ts.y}, sc, sub);
    ImGui::PopFont();
  }
  if (h) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
  ImGui::PopID(); ImGui::PopID();
  return r;
}
bool selectable(const char* id, bool sel, float h) {
  ImVec2 p = ImGui::GetCursorScreenPos(); float w = ImGui::GetContentRegionAvail().x;
  bool r = ImGui::InvisibleButton(id, {w, h});
  bool hv = ImGui::IsItemHovered();
  ImDrawList* dl = ImGui::GetWindowDrawList();
  if (sel) dl->AddRectFilled(p, {p.x + w, p.y + h}, rgbU(201, 162, 74, 70), 2 * S);
  else if (hv) dl->AddRectFilled(p, {p.x + w, p.y + h}, rgbU(107, 28, 37, 18), 2 * S);
  if (hv) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
  ImGui::SetCursorScreenPos(p);
  return r;
}

void pie(const char* title, const std::vector<std::pair<double, ImU32>>& parts, const std::vector<std::string>& labels, float r) {
  if (r <= 0) r = 34 * S;
  double tot = 0; for (auto& p : parts) tot += std::max(0.0, p.first);
  ImGui::BeginGroup();
  ImGui::PushFont(fBold, 13.0f); text(BUR, "%s", title); ImGui::PopFont();
  ImVec2 p = ImGui::GetCursorScreenPos(); ImVec2 c{p.x + r + 2, p.y + r + 2};
  ImDrawList* dl = ImGui::GetWindowDrawList();
  if (tot <= 0) dl->AddCircleFilled(c, r, rgbU(0x2a, 0x25, 0x1d));
  else {
    float a = -3.14159265f / 2;
    for (auto& pr : parts) {
      if (pr.first <= 0) continue;
      float b = a + (float)(pr.first / tot) * 2 * 3.14159265f;
      dl->PathLineTo(c); dl->PathArcTo(c, r, a, b, std::max(4, (int)((b - a) * 20))); dl->PathFillConvex(pr.second);
      a = b;
    }
  }
  dl->AddCircle(c, r, rgbU(0x2a, 0x1c, 0x10), 0, 1.2f);
  ImGui::Dummy({r * 2 + 4, r * 2 + 4});
  ImGui::SameLine();
  ImGui::BeginGroup();
  std::vector<int> idx; for (size_t i = 0; i < parts.size(); i++) if (parts[i].first > 0) idx.push_back((int)i);
  std::stable_sort(idx.begin(), idx.end(), [&](int x, int y) { return parts[x].first > parts[y].first; });
  ImGui::PushFont(nullptr, 12.5f);
  for (size_t j = 0; j < idx.size() && j < 6; j++) {
    int i = idx[j];
    ImVec2 q = ImGui::GetCursorScreenPos(); float lh = ImGui::GetTextLineHeight();
    dl->AddRectFilled({q.x, q.y + lh * 0.25f}, {q.x + lh * 0.5f, q.y + lh * 0.75f}, parts[i].second);
    ImGui::Dummy({lh * 0.5f + 3 * S, lh}); ImGui::SameLine(0, 0);
    text(INK2, "%s", labels[i].c_str()); ImGui::SameLine(); text(INK, "%s", pct(parts[i].first / tot).c_str());
  }
  if (idx.size() > 6) text(MUTED, "+%d more", (int)idx.size() - 6);
  ImGui::PopFont();
  ImGui::EndGroup();
  ImGui::EndGroup();
}

void spark(const std::vector<double>& vals, float w, float h, ImU32 c, bool grid, bool zero, double base, int dp, const char* unit) {
  ImVec2 p = ImGui::GetCursorScreenPos(); ImDrawList* dl = ImGui::GetWindowDrawList();
  ImU32 lab = rgbU(0x75, 0x60, 0x4a);
  if (vals.size() < 2) {
    ImGui::PushFont(fItalic, 12.0f);
    const char* t = "No history yet - check back next month";
    ImVec2 ts = ImGui::CalcTextSize(t); dl->AddText({p.x + (w - ts.x) / 2, p.y + (h - ts.y) / 2}, lab, t);
    ImGui::PopFont(); ImGui::Dummy({w, h}); return;
  }
  double lo = *std::min_element(vals.begin(), vals.end()), hi = *std::max_element(vals.begin(), vals.end());
  if (!std::isnan(base)) { lo = std::min(lo, base); hi = std::max(hi, base); }
  if (zero) lo = std::min(lo, 0.0);
  if (hi - lo < 1e-6) { hi += 1; lo -= 1; }
  double span = hi - lo; hi += span * 0.08; lo -= span * 0.08;
  float pl = (grid ? 46 : 4) * S, pr = 8 * S, pt = 8 * S, pb = (grid ? 20 : 4) * S;
  size_t n = vals.size();
  auto X = [&](size_t i) { return p.x + pl + (float)i / (n - 1) * (w - pl - pr); };
  auto Y = [&](double v) { return p.y + pt + (float)((hi - v) / (hi - lo)) * (h - pt - pb); };
  ImGui::PushFont(nullptr, 11.0f);
  if (grid) {
    for (int k = 0; k <= 4; k++) {
      double v = lo + (hi - lo) * k / 4; float y = Y(v);
      dl->AddLine({p.x + pl, y}, {p.x + w - pr, y}, k ? rgbU(0xb4, 0x9c, 0x70, 115) : rgbU(0xb4, 0x9c, 0x70, 204));
      char t[32]; snprintf(t, sizeof t, "%.*f", dp >= 0 ? dp : (hi - lo < 8 ? 1 : 0), v);
      ImVec2 ts = ImGui::CalcTextSize(t); dl->AddText({p.x + pl - 6 * S - ts.x, y - ts.y / 2}, lab, t);
    }
    size_t step = std::max<size_t>(1, (size_t)std::ceil(n / (double)std::max(2, (int)((w - pl - pr) / (64 * S)))));
    for (size_t i = 0; i < n; i++) {
      size_t back = n - 1 - i; if (back % step) continue;
      float x = X(i); dl->AddLine({x, p.y + pt}, {x, p.y + h - pb}, rgbU(0xb4, 0x9c, 0x70, 64));
      char t[32]; if (back) snprintf(t, sizeof t, "-%d %s", (int)back, unit); else snprintf(t, sizeof t, "now");
      ImVec2 ts = ImGui::CalcTextSize(t); dl->AddText({back ? x - ts.x / 2 : x - ts.x, p.y + h - pb + 3 * S}, lab, t);
    }
  }
  if (!std::isnan(base)) { float y = Y(base); for (float x = p.x + pl; x < p.x + w - pr; x += 9 * S) dl->AddLine({x, y}, {std::min(x + 5 * S, p.x + w - pr), y}, rgbU(0x6b, 0x1c, 0x25, 140)); }
  if (zero && lo < 0 && hi > 0) dl->AddLine({p.x + pl, Y(0)}, {p.x + w - pr, Y(0)}, rgbU(0xa1, 0x24, 0x19, 153));
  ImU32 ca = (c & 0x00ffffff) | (70u << 24), c0 = c & 0x00ffffff;
  float bottom = p.y + h - pb;
  for (size_t i = 0; i + 1 < n; i++) {
    ImVec2 q0{X(i), Y(vals[i])}, q1{X(i + 1), Y(vals[i + 1])};
    dl->AddQuadFilled(q0, q1, {q1.x, bottom}, {q0.x, bottom}, (ca & 0x00ffffff) | (40u << 24));
  }
  (void)c0;
  std::vector<ImVec2> pts; for (size_t i = 0; i < n; i++) pts.push_back({X(i), Y(vals[i])});
  dl->AddPolyline(pts.data(), (int)n, c, 2.2f * S, 0);
  dl->AddCircleFilled(pts.back(), 3.5f * S, c); dl->AddCircle(pts.back(), 3.5f * S, rgbU(0xf6, 0xee, 0xdb), 0, 1.5f * S);
  ImGui::PopFont();
  ImGui::Dummy({w, h});
  // hover readout
  if (ImGui::IsItemHovered()) {
    float mx = ImGui::GetMousePos().x; size_t bi = 0; float bd = 1e9f;
    for (size_t i = 0; i < n; i++) { float d = std::abs(X(i) - mx); if (d < bd) { bd = d; bi = i; } }
    dl->AddLine({X(bi), p.y + pt}, {X(bi), bottom}, rgbU(0x6b, 0x1c, 0x25, 90));
    ImGui::SetTooltip("%s: %.*f", n - 1 - bi ? (std::to_string(n - 1 - bi) + " " + unit + " ago").c_str() : "now", dp >= 0 ? dp : 1, vals[bi]);
  }
}
ImU32 milCol(double m) { return m >= 6 ? NEG : m >= 3 ? WARN : POS; }
ImU32 needCol(double v) { return v > 0.9 ? POS : v > 0.5 ? WARN : NEG; }
}  // namespace UI
