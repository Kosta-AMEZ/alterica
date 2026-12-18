// Drawing one frame of the map, the camera, nation labels and picking what is under the pointer.
#include "render_int.h"
#include "mapfield.h"
#include "rlgl.h"
#include <algorithm>
#include <cstring>

using namespace D;

namespace R {
Font fontLabel{}, fontSerif{}, fontSerifBold{}, fontSerifItalic{};
bool labelsDirty = true;
static double lastLabels = -1;
DragLine dragLine;

struct Label { int k; double x, y, ang, size; std::string name; };
static std::vector<Label> LABELS;

static std::vector<int> fontCodepoints() {
  std::vector<int> cps;
  for (int c = 32; c < 127; c++) cps.push_back(c);
  for (int c = 160; c < 384; c++) cps.push_back(c);
  for (int c : {0x2013, 0x2014, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2026, 0x2032, 0x2212}) cps.push_back(c);
  return cps;
}
static Font loadFont(const char* rel, int size) {
  auto cps = fontCodepoints();
  Font f = LoadFontEx(dataPath(rel).c_str(), size, cps.data(), (int)cps.size());
  GenTextureMipmaps(&f.texture);
  SetTextureFilter(f.texture, TEXTURE_FILTER_TRILINEAR);
  return f;
}

void init(void (*progress)(const char*, float)) {
  if (progress) progress("Painting the land", 0.1f);
  buildTerrain();
  if (progress) progress("Preparing the map", 0.6f);
  initMapTexture();
  initOverlay();
  initLines();
  if (progress) progress("Drawing rivers and borders", 0.75f);
  initVectors();
  if (progress) progress("Setting type", 0.9f);
  fontLabel = loadFont("fonts/Cinzel-VF.ttf", 96);
  fontSerif = loadFont("fonts/OldStandard-Regular.ttf", 36);
  fontSerifBold = loadFont("fonts/OldStandard-Bold.ttf", 36);
  fontSerifItalic = loadFont("fonts/OldStandard-Italic.ttf", 36);
  markAll();
}
void shutdown() {
  UnloadTexture(mapTex); UnloadTexture(ovlTex);
  UnloadFont(fontLabel); UnloadFont(fontSerif); UnloadFont(fontSerifBold); UnloadFont(fontSerifItalic);
}

// ---------------- camera ----------------
void clampView(int W, int H) {
  bool menu = VIEW.menu && VIEW.hi < 0;
  double minZ = menu ? std::max((double)W / MW, (double)H / MH) : std::min((double)W / MW, (double)H / MH) * 0.9;
  VIEW.z = clampv(VIEW.z, minZ, 14.0 * uiZoomScale);
  double vw = W / VIEW.z, vh = H / VIEW.z;
  VIEW.x = vw >= MW ? (MW - vw) / 2 : clampv(VIEW.x, 0.0, MW - vw);
  VIEW.y = vh >= MH ? (MH - vh) / 2 : clampv(VIEW.y, 0.0, MH - vh);
}
void fitView(int W, int H, const double* box, bool cover) {
  if (!box) box = focus;
  double fx = W / (box[2] - box[0]), fy = H / (box[3] - box[1]);
  double z = cover ? std::max(fx, fy) : std::min(fx, fy);
  VIEW.z = z; VIEW.x = (box[0] + box[2]) / 2 - W / 2.0 / z; VIEW.y = (box[1] + box[3]) / 2 - H / 2.0 / z;
  clampView(W, H);
}
void zoomAt(double sx, double sy, double f, int W, int H) {
  Vector2 w = toWorld(sx, sy);
  VIEW.z *= f; clampView(W, H);
  VIEW.x = w.x - sx / VIEW.z; VIEW.y = w.y - sy / VIEW.z; clampView(W, H);
}
int provAtScreen(double sx, double sy) {
  Vector2 w = toWorld(sx, sy); int x = (int)std::floor(w.x), y = (int)std::floor(w.y);
  if (x < 0 || y < 0 || x >= MW || y >= MH) return -3;
  return IDS[y * MW + x] - 2;
}
Dot* dotAt(double mx, double my) {
  if (!G) return nullptr;
  double zc = VIEW.z / uiZoomScale;
  double rr = std::max(def.dotR * 1.7, 7.5 / zc), bd = rr * rr; Dot* b = nullptr;
  for (auto& d : G->dots) { double q = (d->x - mx) * (d->x - mx) + (d->y - my) * (d->y - my); if (q < bd) { bd = q; b = d.get(); } }
  return b;
}

// ---------------- nation labels ----------------
// each name is placed by searching inside the nation's own land for the largest rotated box that fits it, avoiding cities
static void computeLabels() {
  LABELS.clear();
  if (!G) return;
  const int LG = 2, LW = (GW + LG - 1) / LG, LH = (GH + LG - 1) / LG;
  std::vector<int8_t> own(LW * LH, -1);
  for (int y = 0; y < LH; y++) for (int x = 0; x < LW; x++) {
    int c = std::min(GH - 1, y * LG) * GW + std::min(GW - 1, x * LG), p = cellProv[c];
    if (p >= 0) own[y * LW + x] = OWNI[p];
  }
  std::vector<float> Dm(LW * LH);
  std::vector<std::pair<double, double>> ucity;
  for (auto& ct : cities) ucity.push_back({ct.x / CELL / LG, ct.y / CELL / LG});
  for (int k = 0; k < NCT; k++) {
    if (!G->c[k].alive) continue;
    for (int i = 0; i < LW * LH; i++) Dm[i] = own[i] == k ? 1e6f : 0;
    for (int y = 0; y < LH; y++) for (int x = 0; x < LW; x++) {
      int i = y * LW + x; if (!Dm[i]) continue; float v = Dm[i];
      if (x > 0) v = std::min(v, Dm[i - 1] + 1);
      if (y > 0) { v = std::min(v, Dm[i - LW] + 1); if (x > 0) v = std::min(v, Dm[i - LW - 1] + 1.414f); if (x < LW - 1) v = std::min(v, Dm[i - LW + 1] + 1.414f); }
      Dm[i] = v;
    }
    for (int y = LH - 1; y >= 0; y--) for (int x = LW - 1; x >= 0; x--) {
      int i = y * LW + x; if (!Dm[i]) continue; float v = Dm[i];
      if (x < LW - 1) v = std::min(v, Dm[i + 1] + 1);
      if (y < LH - 1) { v = std::min(v, Dm[i + LW] + 1); if (x < LW - 1) v = std::min(v, Dm[i + LW + 1] + 1.414f); if (x > 0) v = std::min(v, Dm[i + LW - 1] + 1.414f); }
      Dm[i] = v;
    }
    std::vector<int> cand;
    for (int i = 0; i < LW * LH; i++) if (Dm[i] >= 1.5f) cand.push_back(i);
    if (cand.empty()) { int bi = -1; float bv = 0; for (int i = 0; i < LW * LH; i++) if (Dm[i] > bv) { bv = Dm[i]; bi = i; } if (bi < 0) continue; cand.push_back(bi); }
    std::stable_sort(cand.begin(), cand.end(), [&](int a, int b) { return Dm[a] > Dm[b]; });
    std::vector<std::pair<int, int>> picks;
    for (int i : cand) {
      int x = i % LW, y = i / LW; bool ok = true;
      for (auto& pk : picks) if ((pk.first - x) * (pk.first - x) + (pk.second - y) * (pk.second - y) <= 16) { ok = false; break; }
      if (ok) picks.push_back({x, y});
      if (picks.size() >= 36) break;
    }
    std::string name = cname(k); for (auto& ch : name) ch = (char)toupper((unsigned char)ch);
    int n = (int)name.size();
    auto inside = [&](double x, double y) { int xi = jsRound(x), yi = jsRound(y); return xi >= 0 && yi >= 0 && xi < LW && yi < LH && own[yi * LW + xi] == k; };
    auto fits = [&](double cx, double cy, double ca, double sa, double s) {
      double hl = n * 0.46 * s, hh = 0.36 * s;
      for (double t = -hl; t <= hl; t += 0.8) for (double o : {-hh, 0.0, hh}) if (!inside(cx + ca * t - sa * o, cy + sa * t + ca * o)) return false;
      return true;
    };
    auto cityHits = [&](double cx, double cy, double ca, double sa, double s) {
      double hl = n * 0.46 * s + 1, hh = 0.36 * s + 1; int h = 0;
      for (auto& [x, y] : ucity) { double dx = x - cx, dy = y - cy, u = dx * ca + dy * sa, v = -dx * sa + dy * ca; if (std::abs(u) <= hl && std::abs(v) <= hh) h++; }
      return h;
    };
    bool found = false; double bs = 0, bx = 0, by = 0, ba = 0, bsz = 0.9;
    for (auto& [cx, cy] : picks) for (double ang = -0.5; ang <= 0.501; ang += 0.125) {
      double ca = std::cos(ang), sa = std::sin(ang);
      if (!fits(cx, cy, ca, sa, 0.9)) continue;
      double lo = 0.9, hi = 7;
      for (int it = 0; it < 8; it++) { double m = (lo + hi) / 2; if (fits(cx, cy, ca, sa, m)) lo = m; else hi = m; }
      double score = lo * (1 - 0.12 * cityHits(cx, cy, ca, sa, lo)) - std::abs(ang) * 0.15;
      if (!found || score > bs) { found = true; bs = score; bx = cx; by = cy; ba = ang; bsz = lo; }
    }
    if (!found) { bx = picks[0].first; by = picks[0].second; ba = 0; bsz = 0.9; }
    double unit = LG * CELL;
    LABELS.push_back({k, (bx + 0.5) * unit, (by + 0.5) * unit, ba, bsz * unit, name});
  }
}

static Color rgba(RGB c, double a = 1) { return Color{(unsigned char)clampv(c.r, 0.f, 255.f), (unsigned char)clampv(c.g, 0.f, 255.f), (unsigned char)clampv(c.b, 0.f, 255.f), (unsigned char)clampv(a * 255, 0.0, 255.0)}; }
static Color hexc(unsigned v, double a = 1) { return Color{(unsigned char)(v >> 16), (unsigned char)(v >> 8), (unsigned char)v, (unsigned char)(a * 255)}; }

// text with a soft halo, centred on (x, y); rotation in radians
static void haloText(const Font& f, const char* s, Vector2 at, float size, float spacing, float rot, Color fill, Color halo, float haloW) {
  Vector2 m = MeasureTextEx(f, s, size, spacing);
  Vector2 org{m.x / 2, size * 0.52f};
  float deg = rot * 180 / (float)PI;
  if (halo.a) for (int i = 0; i < 8; i++) {
    float a = i * (float)PI / 4;
    DrawTextPro(f, s, {at.x + std::cos(a) * haloW, at.y + std::sin(a) * haloW}, org, deg, size, spacing, halo);
  }
  DrawTextPro(f, s, at, org, deg, size, spacing, fill);
}

static void drawStarShape(Vector2 c, float r, Color fill, Color line1, float w1, Color line2, float w2) {
  Vector2 pts[12]; pts[0] = c;
  for (int j = 0; j <= 10; j++) { double a = -PI / 2 - j * PI / 5; float q = (j % 2) ? r * 0.45f : r; pts[j + 1] = {c.x + (float)std::cos(a) * q, c.y + (float)std::sin(a) * q}; }
  DrawTriangleFan(pts, 12, fill);
  for (int pass = 0; pass < 2; pass++) {
    Color col = pass ? line2 : line1; float w = pass ? w2 : w1;
    for (int j = 1; j <= 10; j++) { DrawLineEx(pts[j], pts[j + 1], w, col); DrawCircleV(pts[j], w / 2, col); }
  }
}

static void drawMigration(double zc, int p) {
  auto pc = [](int q) { return Vector2{(float)provs[q].cx + 0.5f, (float)provs[q].cy + 0.5f}; };
  auto arrow = [&](int a, int b, double n, Color col) {
    Vector2 p0 = pc(a), p1 = pc(b); double dx = p1.x - p0.x, dy = p1.y - p0.y, L = std::hypot(dx, dy); if (L == 0) L = 1;
    double bend = std::min(60.0, L * 0.18);
    Vector2 m{(float)((p0.x + p1.x) / 2 - dy / L * bend), (float)((p0.y + p1.y) / 2 + dx / L * bend)};
    double w = std::max(1.6, std::min(7.0, 1 + std::log10(std::max(10.0, n)) * 1.4)) / std::sqrt(zc) * 1.2;
    double ml = std::hypot(p1.x - m.x, p1.y - m.y); if (ml == 0) ml = 1;
    Vector2 e{(float)(p1.x - (p1.x - m.x) / ml * 6 / zc), (float)(p1.y - (p1.y - m.y) / ml * 6 / zc)};
    DrawSplineSegmentBezierQuadratic(p0, m, e, (float)(w + 2.4 / zc), Color{255, 248, 230, 178});
    DrawSplineSegmentBezierQuadratic(p0, m, e, (float)w, col);
    double ang = std::atan2(p1.y - m.y, p1.x - m.x), hs = std::max(9 / zc, w * 2.6);
    Vector2 a1{(float)(p1.x - std::cos(ang - 0.45) * hs), (float)(p1.y - std::sin(ang - 0.45) * hs)};
    Vector2 a2{(float)(p1.x - std::cos(ang + 0.45) * hs), (float)(p1.y - std::sin(ang + 0.45) * hs)};
    DrawTriangle(p1, a1, a2, col); DrawTriangle(p1, a2, a1, col);
    std::string t = fmtPop(n);
    haloText(fontSerifBold, t.c_str(), m, (float)(12 / zc), 0, 0, col, Color{245, 236, 214, 230}, (float)(1.5 / zc));
  };
  for (auto& mg : G->migr) if (mg.a == p) arrow(mg.a, mg.b, mg.n, hexc(0x8e1a12));
  for (auto& mg : G->migr) if (mg.b == p) arrow(mg.a, mg.b, mg.n, hexc(0x2f6b24));
}

void drawFrame(int W, int H, double now, bool animate, double interp, float uiScale) {
  uiZoomScale = uiScale;
  rlDisableBackfaceCulling();
  ClearBackground(Color{0xc9, 0xd2, 0xd7, 255});
  flushMap(now);
  if (bordersDirty) buildBorderMeshes();
  const double z = VIEW.z, zc = z / uiScale;
  Camera2D cam{}; cam.target = {(float)VIEW.x, (float)VIEW.y}; cam.zoom = (float)z;
  BeginMode2D(cam);
  DrawTexture(mapTex, 0, 0, WHITE);
  // rivers, coasts and borders
  auto vectors = [&](bool anim) {
    drawLines(riverM, hexc(0x6e8fae), 0.85, 0.7 * uiScale, nullptr, false);
    if (zc > 0.35) {
      float ds[3] = {5, 14, (float)(anim ? std::fmod(now * 7, 14.0) : 0)};
      drawLines(riverM, Color{236, 242, 246, 89}, 0.32, 0.5 * uiScale, ds, false);
    }
    drawLines(coastM, Color{34, 30, 28, 224}, std::max(1.3, 0.95 / zc), 1);
    drawLines(provM, Color{45, 32, 20, 61}, std::max(0.6, 0.55 / zc), 1);
    drawLines(stateM, Color{45, 32, 20, 115}, std::max(1.0, 0.8 / zc), 1);
    drawLines(ctryM, Color{240, 230, 205, 89}, std::max(3.6, 2.6 / zc), 1);
    drawLines(ctryM, Color{18, 10, 6, 242}, std::max(2.1, 1.45 / zc), 1);
    drawLines(wildM, Color{18, 10, 6, 242}, std::max(2.1, 1.45 / zc), 1);
  };
  if (!G) {
    vectors(false);
    if (VIEW.hi >= 0) drawCountryOutline(VIEW.hi, Color{255, 214, 90, 89}, 9 / zc, hexc(0xffd65a), 2.4 / zc);
    EndMode2D();
    return;
  }
  flushOverlay(now);
  rlDrawRenderBatchActive();
  BeginBlendMode(BLEND_ALPHA_PREMULTIPLY);
  DrawTexturePro(ovlTex, {0, 0, (float)ovlTex.width, (float)ovlTex.height}, {0, 0, (float)(GW * CELL), (float)(GH * CELL)}, {0, 0}, 0, WHITE);
  EndBlendMode();
  vectors(animate);
  // front lines
  drawLines(frontM, Color{25, 12, 6, 204}, std::max(2.6 / zc, 1.5), 1, nullptr, false);
  { float ds[3] = {(float)(7 / zc), (float)(12 / zc), 0}; drawLines(frontM, hexc(0xff5a36), std::max(1.5 / zc, 0.9), 1, ds, false); }
  // selected and hovered province
  if (VIEW.sel >= 0) { drawProvOutline(VIEW.sel, Color{255, 255, 255, 242}, 3 / zc); drawProvOutline(VIEW.sel, Color{0, 0, 0, 153}, 1 / zc); }
  if (VIEW.mode == MODE_POPULATION && VIEW.sel >= 0) drawMigration(zc, VIEW.sel);
  if (VIEW.hover >= 0 && VIEW.hover != VIEW.sel && zc > 0.5) drawProvOutline(VIEW.hover, Color{255, 255, 255, 89}, 1.5 / zc);
  // nation names
  if (labelsDirty && now - lastLabels > 0.6) { computeLabels(); labelsDirty = false; lastLabels = now; }
  if (zc < 0.95) {
    double alpha = clampv((0.95 - zc) / 0.35, 0.0, 1.0);
    for (auto& L : LABELS) {
      float size = (float)L.size, sp = size * 0.26f;
      haloText(fontLabel, L.name.c_str(), {(float)L.x, (float)L.y}, size, sp, (float)L.ang, Color{30, 22, 16, (unsigned char)(0.82 * alpha * 255)},
               Color{240, 232, 212, (unsigned char)(0.35 * alpha * 255)}, size * 0.045f);
    }
  }
  // routes of the player's armies
  bool interpOn = animate;
  auto dotPos = [&](const Dot& d) -> Vector2 {
    double it = interpOn ? interp : 1;
    double x = d.hasPrev ? d.px + (d.x - d.px) * it : d.x, y = d.hasPrev ? d.py + (d.y - d.py) * it : d.y;
    return {(float)x, (float)y};
  };
  for (auto& dp : G->dots) {
    const Dot& d = *dp;
    if (d.oi != G->player || d.path.empty()) continue;
    bool sel = VIEW.selDots.count(d.id) > 0;
    Color col = sel ? Color{150, 255, 150, 217} : Color{120, 230, 120, 89};
    float w = (float)((sel ? 1.6 : 1) / zc);
    Vector2 a = dotPos(d);
    for (auto& q : d.path) { Vector2 b{(float)q.x, (float)q.y}; DrawLineEx(a, b, w, col); DrawCircleV(b, w / 2, col); a = b; }
    if (sel) DrawCircleV({(float)d.path.back().x, (float)d.path.back().y}, (float)(2.5 / zc), Color{150, 255, 150, 217});
  }
  // cities
  float cs = (float)std::max(def.dotR * 1.1, 4 / zc);
  for (size_t i = 0; i < cities.size(); i++) {
    const CityDef& ct = cities[i]; Vector2 c{(float)ct.x, (float)ct.y}; int k = CITYCTRL[i];
    Color fill = k >= 0 ? rgba(ccol(k)) : Color{136, 136, 136, 255};
    bool capNow = ct.p == G->c[G->owner[ct.p]].capital;
    if (capNow) drawStarShape(c, cs * 2, fill, Color{0, 0, 0, 204}, (float)(3 / zc), hexc(0xffd84a), (float)(1.6 / zc));
    else {
      DrawRectangleRec({c.x - cs, c.y - cs, cs * 2, cs * 2}, fill);
      float w1 = (float)(2.6 / zc), w2 = (float)(1.2 / zc);
      DrawRectangleLinesEx({c.x - cs - w1 / 2, c.y - cs - w1 / 2, cs * 2 + w1, cs * 2 + w1}, w1, Color{0, 0, 0, 191});
      DrawRectangleLinesEx({c.x - cs - w2 / 2, c.y - cs - w2 / 2, cs * 2 + w2, cs * 2 + w2}, w2, hexc(0xf4efe2));
    }
    if (k >= 0 && k != OWNI[ct.p]) DrawLineEx({c.x - cs, c.y - cs}, {c.x + cs, c.y + cs}, (float)(1.4 / zc), hexc(0xff3b30));
  }
  // armies: a pie of their strength in the nation's colour
  float rd = (float)(std::max(def.dotR * 0.8, 3.2 / zc) * 1.3);
  int segs = std::clamp((int)(rd * z * 1.5), 10, 36);
  for (auto& dp : G->dots) {
    const Dot& d = *dp; Vector2 c = dotPos(d);
    RGB col = ccol(d.oi);
    DrawCircleSector(c, rd, 0, 360, segs, rgba({col.r * 0.42f, col.g * 0.42f, col.b * 0.42f}));
    double f = clampv(d.hp / 100, 0.0, 1.0);
    if (f > 0) DrawCircleSector(c, rd, -90, (float)(-90 + 360 * f), segs, rgba(col));
    float lw = (float)std::max(1.4 / zc, 0.45);
    DrawRing(c, rd - lw / 2, rd + lw / 2, 0, 360, segs, hexc(0x0d0805));
    if (VIEW.selDots.count(d.id)) { float r2 = rd + (float)(1.6 / zc), w = (float)(1.6 / zc); DrawRing(c, r2 - w / 2, r2 + w / 2, 0, 360, segs, WHITE); }
    else if (d.eng) { float r2 = rd + (float)(1.3 / zc), w = (float)(1.2 / zc); DrawRing(c, r2 - w / 2, r2 + w / 2, 0, 360, segs, Color{255, 70, 40, 242}); }
  }
  // line formation being dragged
  if (dragLine.on) {
    Vector2 a{dragLine.x0, dragLine.y0}, b{dragLine.x1, dragLine.y1};
    double L = std::hypot(b.x - a.x, b.y - a.y), on = 6 / zc, per = 10 / zc;
    for (double t = 0; t < L; t += per) {
      double t1 = std::min(L, t + on);
      Vector2 p0{(float)(a.x + (b.x - a.x) * t / L), (float)(a.y + (b.y - a.y) * t / L)}, p1{(float)(a.x + (b.x - a.x) * t1 / L), (float)(a.y + (b.y - a.y) * t1 / L)};
      DrawLineEx(p0, p1, (float)(2 / zc), Color{150, 255, 150, 230});
    }
  }
  EndMode2D();
  // city and province names, in screen space
  if (zc >= 1.5) {
    float fs = 11 * uiScale;
    for (int p = 0; p < NP; p++) {
      if (isCityProv(p) && false) continue;
      bool hasCity = false; for (auto& ct : cities) if (ct.p == p) { hasCity = true; break; }
      if (hasCity) continue;
      Vector2 s = toScreen(provs[p].cx + 0.5, provs[p].cy + 0.5);
      if (s.x < -60 || s.y < -30 || s.x > W + 60 || s.y > H + 30) continue;
      haloText(fontSerifItalic, provs[p].name.c_str(), {s.x, s.y + 16 * uiScale}, fs, 0, 0, Color{45, 32, 20, 204}, Color{240, 232, 212, 153}, 1.5f * uiScale);
    }
  }
  if (zc >= 0.5) {
    float fs = (zc > 1.5 ? 13 : 11) * uiScale;
    for (auto& ct : cities) {
      Vector2 s = toScreen(ct.x, ct.y);
      if (s.x < -60 || s.y < -30 || s.x > W + 60 || s.y > H + 30) continue;
      float yy = s.y - cs * (float)z - 9 * uiScale;
      haloText(fontSerifBold, ct.name.c_str(), {s.x, yy}, fs, 0, 0, ct.cap ? hexc(0x5e1018) : hexc(0x24180e), Color{242, 234, 214, 217}, 1.6f * uiScale);
    }
  }
}
}  // namespace R
