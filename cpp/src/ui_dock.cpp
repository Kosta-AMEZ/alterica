// The dock in the bottom-right corner: map modes, the newspaper settings and archive, and the gramophone.
#include "ui.h"
#include "script.h"
#include <algorithm>
#include <cfloat>
#include <cstdio>

using namespace D;
using namespace UI;

// ---------------- music ----------------
struct Track { std::string file, title, composer, note; };
static std::vector<Track> TRACKS;
static std::string musicCredit;
bool g_musOn = true; double g_musVol = 0.45; std::vector<bool> g_musEnabled;
static Music cur{}; static bool curLoaded = false, playing = false; static int curIdx = -1;
static std::vector<int> history;
static float spin = 0;

static void musStop() { if (curLoaded) { StopMusicStream(cur); UnloadMusicStream(cur); curLoaded = false; } playing = false; }
static void musPlay(int i) {
  if (i < 0 || i >= (int)TRACKS.size()) return;
  musStop();
  std::string path = dataPath("music/" + TRACKS[i].file + ".mp3");
  if (!FileExists(path.c_str())) { curIdx = i; return; }
  cur = LoadMusicStream(path.c_str());
  if (!IsMusicValid(cur)) { curIdx = i; return; }
  cur.looping = false; curLoaded = true; curIdx = i;
  SetMusicVolume(cur, (float)g_musVol);
  PlayMusicStream(cur); playing = true;
  history.push_back(i); if (history.size() > 20) history.erase(history.begin());
}
static void musNext() {
  std::vector<int> ok; for (int i = 0; i < (int)TRACKS.size(); i++) if (g_musEnabled[i]) ok.push_back(i);
  if (!g_musOn || ok.empty()) { musStop(); curIdx = -1; return; }
  std::vector<int> pool; if (ok.size() > 1) { for (int i : ok) if (i != curIdx) pool.push_back(i); } else pool = ok;
  musPlay(pool[GetRandomValue(0, (int)pool.size() - 1)]);
}
static void musPrev() {
  if (history.size() > 1) { history.pop_back(); int i = history.back(); history.pop_back(); musPlay(i); }
  else if (curIdx >= 0) musPlay(curIdx);
}
static void musToggle() {
  g_musOn = !g_musOn; saveSettings();
  if (!g_musOn) { if (curLoaded) PauseMusicStream(cur); playing = false; }
  else if (curLoaded) { ResumeMusicStream(cur); playing = true; } else musNext();
}
static void musPauseResume() {
  if (!g_musOn) { musToggle(); return; }
  if (!curLoaded) { musNext(); return; }
  if (playing) { PauseMusicStream(cur); playing = false; } else { ResumeMusicStream(cur); playing = true; }
}
void musicInit() {
  if (FileExists(dataPath("common/music.txt").c_str())) {
    try {
      ScriptNode r = loadScript(dataPath("common/music.txt"));
      for (auto* t : r.all("track")) TRACKS.push_back({t->str("file"), t->str("title"), t->str("composer"), t->str("note")});
      musicCredit = r.str("credit");
    } catch (...) {}
  }
  if (g_musEnabled.size() < TRACKS.size()) g_musEnabled.resize(TRACKS.size(), true);
  InitAudioDevice();
  if (IsAudioDeviceReady() && g_musOn) musNext();
}
void musicUpdate() {
  if (!curLoaded) return;
  UpdateMusicStream(cur);
  if (playing) {
    spin += GetFrameTime() * 2 * PI / 3.2f;
    float len = GetMusicTimeLength(cur), t = GetMusicTimePlayed(cur);
    if (!IsMusicStreamPlaying(cur) || (len > 0 && t >= len - 0.05f)) musNext();
  }
}
// ALTERICA_SHOTS=selftest: one music action per call, the same ones the gramophone's controls make
const char* musicSelfTest(int step) {
  int n = (int)TRACKS.size();
  switch (step) {
    case 0: A.musicPanel = true; return "open the gramophone";
    case 1: musToggle(); return "music off";
    case 2: musToggle(); return "music on";
    case 3: musNext(); return "next record";
    case 4: musPrev(); return "previous record";
    case 5: musPauseResume(); return "pause";
    case 6: musPauseResume(); return "play";
    case 7: g_musVol = 0.2; if (curLoaded) SetMusicVolume(cur, (float)g_musVol); saveSettings(); return "volume 20%";
    case 8: if (curIdx >= 0) { g_musEnabled[curIdx] = false; saveSettings(); if (playing) musNext(); } return "untick the playing record";
    default: break;
  }
  int i = step - 9;
  if (i < n) { g_musOn = true; g_musEnabled[i] = true; saveSettings(); musPlay(i); return "play a record from the list"; }
  i -= n;
  if (i < n) { g_musEnabled[i] = false; saveSettings(); if (i == curIdx && playing) musNext(); return "untick a record"; }
  i -= n;
  if (i == 0) { for (int t = 0; t < n; t++) g_musEnabled[t] = true; saveSettings(); musNext(); return "tick every record"; }
  if (i == 1) { A.musicPanel = false; return "close the gramophone"; }
  return nullptr;
}
void musicShutdown() { musStop(); if (IsAudioDeviceReady()) CloseAudioDevice(); }

// ---------------- icons ----------------
static void modeIcon(ImDrawList* dl, int m, ImVec2 o, float s, ImU32 c) {
  auto P = [&](float x, float y) { return ImVec2{o.x + x * s / 18, o.y + y * s / 18}; };
  float w = 1.5f * s / 18;
  ImU32 ca = (c & 0x00ffffff) | (90u << 24);
  switch (m) {
    case MODE_POLITICAL: { ImVec2 f[] = {P(4, 3), P(14, 3), P(12, 6.5f), P(14, 10), P(4, 10)}; dl->AddConcavePolyFilled(f, 5, ca); dl->AddPolyline(f, 5, c, w, ImDrawFlags_Closed); dl->AddLine(P(4, 2), P(4, 17), c, w * 1.1f); break; }
    case MODE_TERRAIN: { ImVec2 f[] = {P(1, 16), P(6.5f, 7), P(9.5f, 11.5f), P(12, 8), P(17, 16)}; dl->AddConcavePolyFilled(f, 5, ca); dl->AddPolyline(f, 5, c, w, ImDrawFlags_Closed); dl->AddCircleFilled(P(14, 4.5f), 1.8f * s / 18, c); break; }
    case MODE_DIPLOMATIC: dl->AddCircle(P(6.5f, 9), 4.5f * s / 18, c, 0, w); dl->AddCircleFilled(P(11.5f, 9), 4.5f * s / 18, ca); dl->AddCircle(P(11.5f, 9), 4.5f * s / 18, c, 0, w); break;
    case MODE_STATE: dl->AddRect(P(2, 3), P(16, 15), c, 0, w, 0); dl->AddLine(P(2, 9), P(9, 9), c, w * 0.8f); dl->AddLine(P(9, 9), P(11, 3), c, w * 0.8f); dl->AddLine(P(9, 9), P(11, 15), c, w * 0.8f); dl->AddRectFilled(P(11.5f, 9.5f), P(14.5f, 12.5f), c); break;
    case MODE_POPULATION: dl->AddCircleFilled(P(9, 5), 2.6f * s / 18, c); dl->PathArcTo(P(9, 16), 4.5f * s / 18, 3.14159265f, 2 * 3.14159265f); dl->PathFillConvex(c);
      dl->AddCircleFilled(P(3.5f, 7.5f), 1.8f * s / 18, ca); dl->AddCircleFilled(P(14.5f, 7.5f), 1.8f * s / 18, ca); break;
    case MODE_CULTURE: { dl->PathLineTo(P(3, 3)); dl->PathLineTo(P(15, 3)); dl->PathLineTo(P(15, 10)); dl->PathArcTo(P(9, 10), 6 * s / 18, 0, 3.14159265f); dl->PathLineTo(P(3, 3));
      dl->PathStroke(c, w, ImDrawFlags_Closed); dl->AddCircleFilled(P(6.5f, 7.5f), s / 18, c); dl->AddCircleFilled(P(11.5f, 7.5f), s / 18, c);
      dl->AddBezierQuadratic(P(6, 11.5f), P(9, 14), P(12, 11.5f), c, w * 0.9f); break; }
    case MODE_UNREST: { std::vector<ImVec2> f; for (int i = 0; i <= 16; i++) { float a = 3.14159265f * i / 16; f.push_back(P(9 + 4.5f * cosf(a), 10.5f + 4.5f * sinf(a))); }
      f.push_back(P(4.5f, 10.5f)); f.push_back(P(6.5f, 6.5f)); f.push_back(P(8.3f, 9)); f.push_back(P(9, 1.5f)); f.push_back(P(13.5f, 10.5f));
      dl->AddConcavePolyFilled(f.data(), (int)f.size(), ca); dl->AddPolyline(f.data(), (int)f.size(), c, w, ImDrawFlags_Closed); break; }
    case MODE_RESOURCES: dl->AddLine(P(9, 17), P(9, 5), c, w);
      for (int i = 0; i < 3; i++) { float y = 6 + i * 4; dl->AddEllipseFilled(P(6.8f, y), {2.2f * s / 18, 1.1f * s / 18}, c, -0.6f); dl->AddEllipseFilled(P(11.2f, y), {2.2f * s / 18, 1.1f * s / 18}, c, 0.6f); }
      break;
  }
}
static void newsIcon(ImDrawList* dl, ImVec2 o, float s, ImU32 c) {
  auto P = [&](float x, float y) { return ImVec2{o.x + x * s / 18, o.y + y * s / 18}; };
  float w = 1.4f * s / 18;
  dl->AddRectFilled(P(2, 3), P(13, 15), (c & 0x00ffffff) | (64u << 24)); dl->AddRect(P(2, 3), P(13, 15), c, 0, w, 0);
  dl->AddRect(P(13, 6), P(16, 15), c, 0, w, 0);
  dl->AddLine(P(4.5f, 6), P(10.5f, 6), c, w * 0.85f); dl->AddLine(P(4.5f, 8.5f), P(10.5f, 8.5f), c, w * 0.85f); dl->AddLine(P(4.5f, 11), P(8.5f, 11), c, w * 0.85f);
}
static void record(ImDrawList* dl, ImVec2 c, float r, float ang, bool dim) {
  ImU32 a = dim ? 150 : 255;
  dl->AddCircleFilled({c.x + 1.5f, c.y + 2}, r, rgbU(0, 0, 0, 90));
  dl->AddCircleFilled(c, r, rgbU(0x14, 0x12, 0x10, a)); dl->AddCircle(c, r, rgbU(0x3a, 0x33, 0x28, a));
  for (float q : {0.84f, 0.71f, 0.58f, 0.45f}) dl->AddCircle(c, r * q, rgbU(0x2c, 0x28, 0x22, a), 0, 0.8f);
  dl->PathArcTo(c, r * 0.74f, ang + 3.6f, ang + 4.3f); dl->PathStroke(rgbU(255, 255, 255, 46), 1.6f, 0);
  dl->AddCircleFilled(c, r * 0.32f, rgbU(0x9c, 0x2f, 0x22, a)); dl->AddCircle(c, r * 0.24f, rgbU(0xd9, 0xb4, 0x5a, a), 0, 0.6f);
  dl->AddCircleFilled({c.x + cosf(ang) * r * 0.16f, c.y + sinf(ang) * r * 0.16f}, r * 0.04f, rgbU(0xd9, 0xb4, 0x5a, a));
  dl->AddCircleFilled(c, r * 0.06f, rgbU(0x0c, 0x0a, 0x08, a));
}

// ---------------- panels ----------------
static void musicPanel() {
  beginPanel("##music", {A.W - 10 * S, A.H - 64 * S}, {330 * S, 0}, ImGuiWindowFlags_AlwaysAutoResize, {1, 1});
  if (closeButton("##mx")) A.musicPanel = false;
  ImDrawList* dl = ImGui::GetWindowDrawList();
  { ImVec2 p = ImGui::GetCursorScreenPos(); record(dl, {p.x + 20 * S, p.y + 20 * S}, 19 * S, spin, false); ImGui::Dummy({40 * S, 40 * S}); }
  ImGui::SameLine(0, 10 * S);
  ImGui::BeginGroup(); ImGui::Dummy({1, 2 * S});
  ImGui::PushFont(fBold, 17.0f); text(BUR, "The Gramophone"); ImGui::PopFont();
  ImGui::PushFont(fItalic, 12.5f); text(MUTED, "Music of the age"); ImGui::PopFont();
  ImGui::EndGroup();
  bool on = g_musOn;
  if (ImGui::Checkbox(on ? "Music on" : "Music off", &on)) musToggle();
  {
    ImVec2 p = ImGui::GetCursorScreenPos(); float w = ImGui::GetContentRegionAvail().x, h = 54 * S;
    dl->AddRectFilled(p, {p.x + w, p.y + h}, rgbU(255, 252, 240, g_musOn ? 120 : 60), 2 * S); dl->AddRect(p, {p.x + w, p.y + h}, RULE, 2 * S);
    ImGui::SetCursorScreenPos({p.x + 8 * S, p.y + 4 * S});
    ImGui::BeginGroup();
    const Track* t = curIdx >= 0 ? &TRACKS[curIdx] : nullptr;
    small(MUTED, "%s", playing ? "Now playing" : t ? "Paused" : "Nothing playing");
    ImGui::PushFont(fBold, 14.0f); text(g_musOn ? INK : MUTED, "%s", t ? t->title.c_str() : "-"); ImGui::PopFont();
    if (t) small(MUTED, "%s", t->composer.c_str());
    ImGui::EndGroup();
    ImGui::SetCursorScreenPos({p.x, p.y + h + 6 * S});
  }
  if (button("\xE2\x8F\xAE", B_MINI)) { if (!g_musOn) { g_musOn = true; saveSettings(); } musPrev(); }
  tip("Previous");
  same(3 * S); if (button(playing ? "\xE2\x9D\x9A\xE2\x9D\x9A" : "\xE2\x96\xB6", B_MINI)) musPauseResume();
  tip("Play / pause");
  same(3 * S); if (button("\xE2\x8F\xAD", B_MINI)) { if (!g_musOn) { g_musOn = true; saveSettings(); } musNext(); }
  tip("Next");
  same(10 * S);
  int vol = jsRound(g_musVol * 100);
  ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
  if (ImGui::SliderInt("##vol", &vol, 0, 100, "Volume %d%%")) { g_musVol = vol / 100.0; if (curLoaded) SetMusicVolume(cur, (float)g_musVol); }
  if (ImGui::IsItemDeactivatedAfterEdit()) saveSettings();
  ImGui::Dummy({1, 4 * S});
  // the record list scrolls once it is taller than about half the screen
  if (!TRACKS.empty()) {
    ImGui::SetNextWindowSizeConstraints({0, 0}, {FLT_MAX, std::max(120 * S, A.H * 0.45f)});
    ImGui::BeginChild("##tracks", {0, 0}, ImGuiChildFlags_AutoResizeY);
  }
  for (int i = 0; i < (int)TRACKS.size(); i++) {
    ImGui::PushID(i);
    bool en = g_musEnabled[i];
    if (ImGui::Checkbox("##en", &en)) {
      g_musEnabled[i] = en; saveSettings();
      if (!en && i == curIdx && playing) musNext();
    }
    tip("Include in the playlist");
    ImGui::SameLine();
    ImVec2 p = ImGui::GetCursorScreenPos();
    if (selectable("##tr", i == curIdx, 36 * S)) { if (!g_musOn) g_musOn = true; g_musEnabled[i] = true; saveSettings(); musPlay(i); }
    ImGui::SetCursorScreenPos(p);
    ImGui::BeginGroup();
    ImGui::PushFont(fBold, 13.5f); text(INK, "%s", TRACKS[i].title.c_str()); ImGui::PopFont();
    small(MUTED, "%s%s", TRACKS[i].composer.c_str(), TRACKS[i].note.empty() ? "" : (" \xC2\xB7 " + TRACKS[i].note).c_str());
    ImGui::EndGroup();
    if (i == curIdx && playing) {
      // a drawn quaver (the fonts have no music-note glyph)
      ImGui::SameLine(); ImVec2 q = ImGui::GetCursorScreenPos(); ImDrawList* d2 = ImGui::GetWindowDrawList();
      float u = S;
      d2->AddCircleFilled({q.x + 4 * u, q.y + 13 * u}, 3 * u, BUR);
      d2->AddLine({q.x + 6.6f * u, q.y + 13 * u}, {q.x + 6.6f * u, q.y + 2 * u}, BUR, 1.4f * u);
      d2->AddBezierQuadratic({q.x + 6.6f * u, q.y + 2 * u}, {q.x + 11 * u, q.y + 5 * u}, {q.x + 10 * u, q.y + 9 * u}, BUR, 1.4f * u);
      ImGui::Dummy({12 * u, 16 * u});
    }
    ImGui::PopID();
  }
  if (!TRACKS.empty()) ImGui::EndChild();
  if (TRACKS.empty()) small(MUTED, "No records found in data/music.");
  if (!musicCredit.empty()) { ImGui::Dummy({1, 4 * S}); small(MUTED, "%s", musicCredit.c_str()); }
  endPanel();
}
static void newsPanel() {
  beginPanel("##newsp", {A.W - 10 * S, A.H - 64 * S}, {360 * S, 0}, ImGuiWindowFlags_AlwaysAutoResize, {1, 1});
  if (closeButton("##nx")) A.newsPanel = false;
  ImDrawList* dl = ImGui::GetWindowDrawList();
  { ImVec2 p = ImGui::GetCursorScreenPos(); newsIcon(dl, p, 36 * S, BUR); ImGui::Dummy({36 * S, 36 * S}); }
  ImGui::SameLine(0, 10 * S);
  ImGui::BeginGroup();
  ImGui::PushFont(fBold, 17.0f); text(BUR, "The Press"); ImGui::PopFont();
  ImGui::PushFont(fItalic, 12.5f); text(MUTED, "Newspapers of the realms"); ImGui::PopFont();
  ImGui::EndGroup();
  int me = meOrViewer();
  auto opt = [&](int m, const char* l, const std::string& d) {
    ImGui::PushID(m);
    ImVec2 p = ImGui::GetCursorScreenPos(); float w = ImGui::GetContentRegionAvail().x, h = 40 * S;
    if (ImGui::InvisibleButton("##o", {w, h})) setNewsMode(m);
    bool hv = ImGui::IsItemHovered();
    if (A.newsMode == m) { dl->AddRectFilledMultiColor(p, {p.x + w, p.y + h}, rgbU(201, 162, 74, 56), 0, 0, rgbU(201, 162, 74, 56)); dl->AddRect(p, {p.x + w, p.y + h}, BUR, 2 * S); }
    else if (hv) dl->AddRectFilled(p, {p.x + w, p.y + h}, rgbU(107, 28, 37, 15));
    dl->AddCircle({p.x + 12 * S, p.y + 12 * S}, 5 * S, BUR, 0, 1.2f * S);
    if (A.newsMode == m) dl->AddCircleFilled({p.x + 12 * S, p.y + 12 * S}, 3 * S, BUR);
    ImGui::SetCursorScreenPos({p.x + 24 * S, p.y + 3 * S});
    ImGui::BeginGroup();
    ImGui::PushFont(fBold, 14.5f); text(INK, "%s", l); ImGui::PopFont();
    ImGui::PushFont(nullptr, 12.0f); text(MUTED, "%s", d.c_str()); ImGui::PopFont();
    ImGui::EndGroup();
    ImGui::SetCursorScreenPos({p.x, p.y + h + 2 * S});
    ImGui::PopID();
  };
  opt(NEWS_ALL, "All newspapers", "Every war, peace, fallen capital and revolt across the world");
  opt(NEWS_MINE, "Only my nation", me >= 0 ? "Editions about " + cname(me) + " and its wars" : "Pick a nation to use this");
  opt(NEWS_OFF, "No newspapers", "Editions are still kept in the archive below");
  sh("Past editions");
  if (button(("About " + (me >= 0 ? cname(me) : std::string("us"))).c_str(), A.newsFilter == 1 ? B_MINI_ON : B_MINI)) A.newsFilter = 1;
  same(3 * S); if (button("All", A.newsFilter == 0 ? B_MINI_ON : B_MINI)) A.newsFilter = 0;
  ImGui::BeginChild("##arch", {0, std::min(280 * S, A.H * 0.35f)}, ImGuiChildFlags_Borders);
  int shown = 0;
  for (int i = (int)G->newsArch.size() - 1; i >= 0 && shown < 40; i--) {
    const NewsArch& e = G->newsArch[i];
    if (A.newsFilter == 1 && me >= 0 && !e.mine) continue;
    shown++;
    ImGui::PushID(i);
    ImVec2 p = ImGui::GetCursorScreenPos();
    if (selectable("##a", false, 38 * S)) { A.newsPanel = false; showNews(e.n); }
    ImGui::SetCursorScreenPos({p.x + 6 * S, p.y + 2 * S});
    ImGui::BeginGroup();
    ImGui::PushFont(nullptr, 11.0f); text(MUTED, "%s", dateStr(e.n.h, true).c_str()); ImGui::PopFont();
    std::string h = e.head; for (auto& ch : h) ch = (char)toupper((unsigned char)ch);
    ImGui::PushFont(fBold, 13.0f); text(INK, "%s", h.c_str()); ImGui::PopFont();
    ImGui::EndGroup();
    ImGui::SetCursorScreenPos({p.x, p.y + 40 * S});
    ImGui::PopID();
  }
  if (!shown) small(MUTED, "No editions yet.");
  else ImGui::Dummy({0, 0});   // the last row moved the cursor by hand; give it an item to close on
  ImGui::EndChild();
  endPanel();
}

void drawDock() {
  float bs = 32 * S;
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {8 * S, 6 * S});
  beginPanel("##dock", {A.W - 10 * S, A.H - 10 * S}, {0, 0}, ImGuiWindowFlags_AlwaysAutoResize, {1, 1});
  ImGui::PopStyleVar();
  ImDrawList* dl = ImGui::GetWindowDrawList();
  // every item sits on one row as tall as the gramophone record, centred on the same line
  float r = 21 * S, rowH = 2 * r, rowY = ImGui::GetCursorScreenPos().y;
  auto place = [&](float h) { ImVec2 p{ImGui::GetCursorScreenPos().x, rowY + (rowH - h) / 2}; ImGui::SetCursorScreenPos(p); return p; };
  for (int m = 0; m < MODE_COUNT; m++) {
    if (m) ImGui::SameLine(0, 2 * S);
    ImGui::PushID(m);
    ImVec2 p = place(bs);
    if (ImGui::InvisibleButton("##m", {bs, bs})) setMode(m);
    bool hv = ImGui::IsItemHovered(), on = VIEW.mode == m;
    ImU32 t1 = on ? rgbU(0xe2, 0xc0, 0x6a) : hv ? rgbU(0xfd, 0xf6, 0xe4) : rgbU(0xf4, 0xea, 0xd2), t2 = on ? rgbU(0xb8, 0x8d, 0x34) : hv ? rgbU(0xe6, 0xd4, 0xad) : rgbU(0xd9, 0xc6, 0x9e);
    dl->AddRectFilledMultiColor(p, {p.x + bs, p.y + bs}, t1, t1, t2, t2);
    dl->AddRect(p, {p.x + bs, p.y + bs}, rgbU(0x2a, 0x08, 0x0d), 3 * S);
    modeIcon(dl, m, {p.x + 6.5f * S, p.y + 6.5f * S}, 19 * S, on ? rgbU(0x2a, 0x14, 0x06) : hv ? rgbU(0x8a, 0x1e, 0x2a) : BUR2);
    if (hv) { ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); ImGui::SetTooltip("%s map - %s", MODE_NAMES[m], MODE_TIPS[m]); }
    ImGui::PopID();
  }
  ImGui::SameLine(0, 8 * S);
  { ImVec2 p = place(26 * S); dl->AddLine({p.x, p.y}, {p.x, p.y + 26 * S}, rgbU(0xc9, 0xa2, 0x4a, 150)); ImGui::Dummy({1, 26 * S}); }
  ImGui::SameLine(0, 8 * S);
  {
    ImVec2 p = place(bs);
    if (ImGui::InvisibleButton("##news", {bs, bs})) { A.newsPanel = !A.newsPanel; if (A.newsPanel) A.musicPanel = false; }
    bool hv = ImGui::IsItemHovered(), on = A.newsMode != NEWS_OFF;
    ImU32 t1 = on ? rgbU(0xe2, 0xc0, 0x6a) : rgbU(0xf4, 0xea, 0xd2), t2 = on ? rgbU(0xb8, 0x8d, 0x34) : rgbU(0xd9, 0xc6, 0x9e);
    dl->AddRectFilledMultiColor(p, {p.x + bs, p.y + bs}, t1, t1, t2, t2);
    dl->AddRect(p, {p.x + bs, p.y + bs}, A.newsPanel ? GILT2 : rgbU(0x2a, 0x08, 0x0d), 3 * S, A.newsPanel ? 2 * S : 1, 0);
    newsIcon(dl, {p.x + 6.5f * S, p.y + 6.5f * S}, 19 * S, on ? rgbU(0x2a, 0x14, 0x06) : BUR2);
    if (A.newsMode == NEWS_OFF) dl->AddLine({p.x + 5 * S, p.y + bs - 9 * S}, {p.x + bs - 5 * S, p.y + 9 * S}, rgbU(0xc8, 0x46, 0x3a), 2 * S);
    if (A.newsMode == NEWS_MINE) dl->AddCircleFilled({p.x + bs - 6 * S, p.y + bs - 6 * S}, 3.5f * S, BUR);
    if (hv) { ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); ImGui::SetTooltip("Newspapers: %s - click for settings and past editions", A.newsMode == NEWS_ALL ? "all editions" : A.newsMode == NEWS_MINE ? "only about your nation" : "off"); }
  }
  ImGui::SameLine(0, 6 * S);
  {
    ImVec2 p = place(rowH);
    if (ImGui::InvisibleButton("##rec", {r * 2, r * 2})) { A.musicPanel = !A.musicPanel; if (A.musicPanel) A.newsPanel = false; }
    bool hv = ImGui::IsItemHovered();
    if (hv || A.musicPanel) dl->AddCircleFilled({p.x + r, p.y + r}, r + 3 * S, rgbU(217, 180, 90, A.musicPanel ? 120 : 70));
    record(dl, {p.x + r, p.y + r}, r, spin, !g_musOn);
    if (hv) { ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); ImGui::SetTooltip("Music%s", g_musOn ? (curIdx >= 0 ? (": " + TRACKS[curIdx].title).c_str() : "") : " (off)"); }
  }
  endPanel();
  if (A.musicPanel) musicPanel();
  if (A.newsPanel) newsPanel();
}
