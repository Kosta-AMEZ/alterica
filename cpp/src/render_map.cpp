// The painted map: a terrain raster built once at start-up, coloured per map mode into one big texture,
// and the soft occupation tint drawn over it.
#include "render_int.h"
#include "mapfield.h"
#include <algorithm>
#include <cstring>

using namespace D;

const char* MODE_NAMES[MODE_COUNT] = {"Political", "Terrain", "Diplomatic", "States", "Population", "Culture", "Unrest", "Resources"};
const char* MODE_TIPS[MODE_COUNT] = {
    "nations and who holds what",
    "the lie of the land: plains, forests, hills, marsh and mountains",
    "friends and foes of the nation you are looking at",
    "states, the groups of provinces around each city",
    "where people live, darker is more crowded",
    "the main culture in each province, stripes for a large minority",
    "militancy: green is content, red is close to revolt",
    "what each province produces",
};
ViewState VIEW;

namespace R {
std::vector<uint8_t> TER_RGB, SH8, INK8;
std::vector<uint8_t> MAPPX;          // RGBA, full map
Texture2D mapTex{};
std::vector<uint8_t> OVLPX;          // RGBA, twice the control grid
Texture2D ovlTex{};
bool mapAllDirty = true;
static double lastMapFlush = -1, lastOvl = -1;
static int lastMode = -1, lastViewer = -2, lastHi = -2;

static inline uint8_t u8(double v) { return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : (int)(v + 0.5)); }

// ---------------- terrain raster ----------------
struct TerrCtx {
  std::vector<float> hgt, shade, cnz, wnz, snz;
};
static void terrainRows(int y0, int y1, void* vctx) {
  TerrCtx& T = *(TerrCtx*)vctx;
  const int HW = MF::HW, HH = MF::HH;
  auto& TC = terrains;
  for (int y = y0; y < y1; y++) for (int x = 0; x < MW; x++) {
    int i = y * MW + x, id = IDS[i], o = i * 3;
    int hx = std::min(HW - 1, x >> 1), hy = std::min(HH - 1, y >> 1), h = hy * HW + hx;
    double fx = std::min(HW - 1.001, x / 2.0), fy = std::min(HH - 1.001, y / 2.0);
    int x0 = (int)fx, yy0 = (int)fy; double ax = fx - x0, ay = fy - yy0; int h0 = yy0 * HW + x0;
    auto bil = [&](const std::vector<float>& A) { return (A[h0] * (1 - ax) + A[h0 + 1] * ax) * (1 - ay) + (A[h0 + HW] * (1 - ax) + A[h0 + HW + 1] * ax) * ay; };
    double r, g, b;
    if (id == 0) {
      bool lake = FLAGS[i] & 2;
      double t = std::pow(std::min(MF::dist[h] / 70.0, 1.0), 0.7);
      double nz = T.wnz[h] * 14;
      double dd = (MF::dist[h0] * (1 - ax) + MF::dist[h0 + 1] * ax) * (1 - ay) + (MF::dist[h0 + HW] * (1 - ax) + MF::dist[h0 + HW + 1] * ax) * ay;
      if (lake) { r = 192; g = 208; b = 216; }
      else { r = 204 - 10 * t; g = 213 - 9 * t; b = 218 - 6 * t; }
      if (dd <= 6) { double k = 1 - dd / 6.5; r += 18 * k; g += 15 * k; b += 12 * k; }
      if (!lake) {
        const double LK[2][2] = {{8, 1}, {16, 0.5}};
        for (auto& lk : LK) { double e = std::max(0.0, 1 - std::abs(dd - lk[0]) / 0.75); if (e > 0) { r -= 24 * lk[1] * e; g -= 19 * lk[1] * e; b -= 15 * lk[1] * e; } }
      }
      nz *= 0.35; r += nz; g += nz; b += nz;
      SH8[i] = 128; INK8[i] = 0;
    } else {
      int ti = id >= 2 ? MF::TERR[h] : MF::wildT[h];
      if (id >= 2) {
        int t0 = provs[id - 2].terrain; if (t0 == TR_MOUNTAINS) t0 = TR_HILLS;
        ti = MF::patchTerrain(t0, (float)bil(MF::PVF), (float)bil(MF::PVH), (float)bil(MF::PVM), MF::wd[h]);
      }
      const RGB c = TC[ti].col;
      double nz = 1 + T.cnz[h] * 0.22;
      r = c.r * nz; g = c.g * nz; b = c.b * nz;
      if (ti == TR_FOREST && MF::hash2(x >> 1, y >> 1, 3) < 0.3) { r *= 0.78; g *= 0.82; b *= 0.78; }
      if (ti == TR_FARMLAND) { double hv = MF::hash2((int)std::floor(x / 12.0 + std::floor(y / 12.0) * 0.5), (int)std::floor(y / 12.0), 8); r *= 0.92 + hv * 0.16; g *= 0.94 + hv * 0.12; }
      if (ti == TR_MARSH && MF::hash2(x >> 2, y >> 1, 4) < 0.15) { r = r * 0.8 + 20; g = g * 0.85 + 35; b = b * 0.8 + 45; }
      double hh = bil(T.hgt), sh = bil(T.shade);
      r *= sh; g *= sh; b *= sh;
      if (id >= 2) {
        double ma = (FLAGS[i] >> 4) / 15.0;
        if (ma > 0) { double m = std::min(1.0, ma * 1.3), rn = 0.9 + bil(T.cnz) * 0.5; r += (124 * rn - r) * m; g += (112 * rn - g) * m; b += (100 * rn - b) * m; }
        if (FLAGS[i] & 8) {
          r = r * 0.6 + 18; g = g * 0.52 + 10; b = b * 0.48 + 4;
          double sn = clampv((hh - 1.08) * 4 + bil(T.snz) * 0.9, 0.0, 1.0) * 0.7;
          r += (232 - r) * sn; g += (234 - g) * sn; b += (240 - b) * sn;
          bool edge = (x > 0 && !(FLAGS[i - 1] & 8)) || (x < MW - 1 && !(FLAGS[i + 1] & 8)) || (y > 0 && !(FLAGS[i - MW] & 8)) || (y < MH - 1 && !(FLAGS[i + MW] & 8));
          if (edge) { r *= 0.55; g *= 0.5; b *= 0.48; }
        }
      } else if (hh > 1.0) { double s = std::min(1.0, (hh - 1.0) * 4); r += (235 - r) * s; g += (235 - g) * s; b += (240 - b) * s; }
      double relief = (1 + (sh - 1) * (id == 1 ? 0.4 : 0.6)) * (1 + T.snz[h] * 0.06 + (MF::hash2(x, y, 5) - 0.5) * 0.03);
      SH8[i] = u8(relief * 128);
      INK8[i] = (uint8_t)ti;
      if (FLAGS[i] & 1) { r *= 0.9; g *= 0.94; b *= 0.96; }
      if (id == 1) {
        r = 222; g = 212; b = 188;
        const TerrainDef& td = TC[ti];
        if (td.hasTint) { double k = td.tintK * 0.6; r += (td.tint.r - r) * k; g += (td.tint.g - g) * k; b += (td.tint.b - b) * k; }
        r *= relief; g *= relief; b *= relief;
      } else { r = r * 0.85 + 222 * 0.15; g = g * 0.85 + 212 * 0.15; b = b * 0.85 + 188 * 0.15; }
    }
    TER_RGB[o] = u8(r); TER_RGB[o + 1] = u8(g); TER_RGB[o + 2] = u8(b);
  }
}

struct FieldCtx { TerrCtx* T; std::vector<float>* baseH; std::vector<float>* bh; std::vector<float>* ba; };
static void noiseRows(int y0, int y1, void* vctx) {
  FieldCtx& F = *(FieldCtx*)vctx; TerrCtx& T = *F.T; const int HW = MF::HW;
  for (int y = y0; y < y1; y++) for (int x = 0; x < HW; x++) {
    int h = y * HW + x;
    double n = MF::fbm(x / 16.0, y / 16.0, 7, 4) - 0.5;
    double ridge = 1 - std::abs(MF::fbm(x / 30.0, y / 30.0, 3, 3) * 2 - 1);
    T.hgt[h] = (float)((*F.bh)[h] + (*F.ba)[h] * (n * 2 + ridge * 0.8));
    if ((*F.baseH)[h] < 0) T.wnz[h] = (float)(MF::fbm(x / 40.0, y / 40.0, 5, 3) - 0.5);
    else { T.cnz[h] = (float)(MF::fbm(x / 9.0, y / 9.0, 11, 3) - 0.5); T.snz[h] = (float)(MF::fbm(x / 5.0, y / 5.0, 31, 2) - 0.5); }
  }
}

void buildTerrain() {
  const int HW = MF::HW, HH = MF::HH, HN = MF::HN;
  std::vector<float> baseH(HN, 0), amp(HN, 0);
  for (int y = 0; y < HH; y++) for (int x = 0; x < HW; x++) {
    int h = y * HW + x, i = (y * 2) * MW + x * 2, id = IDS[i];
    if (id == 0) { baseH[h] = -0.15f; continue; }
    int ti = MF::TERR[h];
    baseH[h] = (float)terrains[ti].h; amp[h] = (float)terrains[ti].amp;
    if (id < 2 && ti == TR_MOUNTAINS) { baseH[h] = 0.85f; amp[h] = 0.4f; }
    if (id >= 2) { double ma = (FLAGS[i] >> 4) / 15.0; if (ma > 0) { baseH[h] += (float)(ma * 0.75); amp[h] += (float)(ma * 0.3); } }
  }
  auto bh = MF::boxBlur(MF::boxBlur(baseH, HW, HH, 9), HW, HH, 9);
  auto ba = MF::boxBlur(amp, HW, HH, 7);
  TerrCtx T; T.hgt.assign(HN, 0); T.cnz.assign(HN, 0); T.wnz.assign(HN, 0); T.snz.assign(HN, 0); T.shade.assign(HN, 1);
  FieldCtx F{&T, &baseH, &bh, &ba};
  MF::parallelRows(HH, noiseRows, &F);
  for (int y = 0; y < HH; y++) for (int x = 0; x < HW; x++) {
    int h = y * HW + x; float hh = T.hgt[h];
    float gx = (x > 0 ? T.hgt[h - 1] : hh) - (x < HW - 1 ? T.hgt[h + 1] : hh);
    float gy = (y > 0 ? T.hgt[h - HW] : hh) - (y < HH - 1 ? T.hgt[h + HW] : hh);
    T.shade[h] = clampv(1 + (gx * 0.8f + gy) * 9, 0.55f, 1.45f);
  }
  TER_RGB.assign((size_t)NPIX * 3, 0); SH8.assign(NPIX, 128); INK8.assign(NPIX, 0);
  MF::parallelRows(MH, terrainRows, &T);
}

// ---------------- per-mode province colours ----------------
static std::vector<float> MODECOL, MODECOL2, MODEA, MODESH2;   // per image id
static std::vector<int> OWNIDX;

RGB diploColor(int viewer, int k) {
  if (viewer < 0) return ccol(k);
  if (k == viewer) return {70, 170, 70};
  if (atWar(viewer, k)) return {205, 50, 45};
  if (k >= NCT) return {165, 165, 165};
  if (isAlly(viewer, k)) return {70, 120, 225};
  if (sameSide(viewer, k)) return {110, 150, 230};
  if (hasNap(viewer, k)) return {120, 200, 215};
  if (truceUntil(viewer, k) > 0) return {225, 200, 90};
  double r = rel(viewer, k);
  return r > 50 ? RGB{170, 200, 170} : r < -50 ? RGB{200, 150, 140} : RGB{165, 165, 165};
}
static const RGB PASTELS[12] = {{183, 205, 170}, {214, 196, 160}, {170, 192, 208}, {212, 180, 176}, {196, 186, 214}, {222, 214, 168},
                                {168, 206, 196}, {206, 190, 200}, {190, 178, 152}, {176, 196, 182}, {218, 200, 186}, {184, 184, 200}};
RGB stateColor(int s) {
  static std::vector<int> col;
  if (col.empty()) {
    int NS = (int)states.size();
    std::vector<std::set<int>> nb(NS);
    for (int p = 0; p < NP; p++) for (auto& e : NEI[p]) { int a = PSTATE[p], b = PSTATE[e.to]; if (a != b) { nb[a].insert(b); nb[b].insert(a); } }
    col.assign(NS, -1);
    std::vector<int> order(NS); for (int i = 0; i < NS; i++) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return nb[a].size() > nb[b].size(); });
    for (int st : order) {
      std::set<int> used; for (int x : nb[st]) used.insert(col[x]);
      int start = (int)std::floor(hashP(st, 33) * 12);
      for (int i = 0; i < 12; i++) { int c = (start + i) % 12; if (!used.count(c)) { col[st] = c; break; } }
      if (col[st] < 0) col[st] = start;
    }
  }
  return PASTELS[col[s]];
}
static int viewerNow() { return G && G->player >= 0 ? G->player : VIEW.viewer; }

static void prepModeColors() {
  int N = NP + 2;
  MODECOL.assign(N * 3, 0); MODECOL2.assign(N * 3, 0); MODEA.assign(N, 0); MODESH2.assign(N, 0); OWNIDX.assign(N, -1);
  int mode = VIEW.mode, viewer = viewerNow();
  double popMax = 1;
  if (G && mode == MODE_POPULATION) for (int q = 0; q < NP; q++) popMax = std::max(popMax, provPop(q));
  for (int id = 2; id < N; id++) {
    int p = id - 2, ow = G ? G->owner[p] : provs[p].owner;
    RGB c; double a = 0.62;
    if (mode == MODE_TERRAIN) { c = {0, 0, 0}; a = 0; }
    else if (mode == MODE_DIPLOMATIC) { RGB d = diploColor(viewer, ow); c = {d.r * 0.7f + 226 * 0.3f, d.g * 0.7f + 216 * 0.3f, d.b * 0.7f + 194 * 0.3f}; a = 0.7; }
    else if (G && isEconMode(mode)) {
      a = 0.78;
      if (mode == MODE_POPULATION) { double t = std::pow(clampv(provPop(p) / popMax, 0.0, 1.0), 0.75); c = {(float)(245 - 40 * t), (float)(236 - 170 * t), (float)(190 - 160 * t)}; }
      else if (mode == MODE_CULTURE) { int cu = majorityCulture(p); c = cu >= 0 ? ccol(cu) : RGB{128, 128, 128}; }
      else if (mode == MODE_UNREST) { double t = clampv(provMil(p) / 7, 0.0, 1.0); c = t < 0.5 ? RGB{(float)(90 + 300 * t), 175, 80} : RGB{240, (float)(175 - 250 * (t - 0.5)), (float)(80 - 60 * (t - 0.5))}; }
      else if (mode == MODE_RESOURCES) c = goods[RGO[p]].col;
      else c = stateColor(PSTATE[p]);
    } else c = ccol(ow);
    if (VIEW.hi >= 0 && ow != VIEW.hi && mode == MODE_POLITICAL) { float l = (c.r + c.g + c.b) / 3; c = {l * 0.35f + 55, l * 0.35f + 55, l * 0.35f + 58}; a = 0.75; }
    MODECOL[id * 3] = c.r; MODECOL[id * 3 + 1] = c.g; MODECOL[id * 3 + 2] = c.b; MODEA[id] = (float)a;
    if (G && mode == MODE_CULTURE) {
      std::map<int, double> by; double tot = 0;
      for (auto& x : G->pops[p]) { by[x.c] += x.n; tot += x.n; }
      std::vector<std::pair<double, int>> ks; for (auto& kv : by) ks.push_back({-kv.second, kv.first});
      std::stable_sort(ks.begin(), ks.end());
      if (ks.size() > 1 && tot > 0 && -ks[1].first / tot >= 0.2) {
        RGB c2 = ccol(ks[1].second); MODECOL2[id * 3] = c2.r; MODECOL2[id * 3 + 1] = c2.g; MODECOL2[id * 3 + 2] = c2.b; MODESH2[id] = (float)(-ks[1].first / tot);
      }
    }
    OWNIDX[id] = ow;
  }
}

struct RegionCtx { int x0, y0, x1, y1; };
static void regionRows(int r0, int r1, void* vctx) {
  RegionCtx& Rg = *(RegionCtx*)vctx;
  for (int y = Rg.y0 + r0; y < Rg.y0 + r1; y++) for (int x = Rg.x0; x <= Rg.x1; x++) {
    int i = y * MW + x, id = IDS[i], t3 = i * 3;
    float r = TER_RGB[t3], g = TER_RGB[t3 + 1], b = TER_RGB[t3 + 2];
    if (id >= 2 && MODEA[id] > 0) {
      int fl = FLAGS[i], k = id * 3; float rl = SH8[i] / 128.f;
      float cr = MODECOL[k], cg = MODECOL[k + 1], cb = MODECOL[k + 2];
      float s2 = MODESH2[id];
      if (s2 > 0 && (((x - y) % 18) + 18) % 18 < 18 * std::min(0.5f, std::max(0.18f, s2))) { cr = MODECOL2[k]; cg = MODECOL2[k + 1]; cb = MODECOL2[k + 2]; }
      const TerrainDef& td = terrains[INK8[i]];
      if (td.hasTint) { float m = (float)td.tintK; cr += (td.tint.r - cr) * m; cg += (td.tint.g - cg) * m; cb += (td.tint.b - cb) * m; }
      float ma = (fl >> 4) / 15.f;
      if (fl & 8) {
        float l = (r + g + b) / 3;
        if (l > 185) { r = r * 0.9f + cr * 0.1f; g = g * 0.9f + cg * 0.1f; b = b * 0.9f + cb * 0.1f; }
        else { float v = 40 + l * 0.95f; r = v * 0.95f * 0.88f + cr * 0.12f; g = v * 0.95f * 0.88f + cg * 0.12f; b = v * 1.02f * 0.88f + cb * 0.12f; }
      } else {
        if (ma > 0) { float m = std::min(0.6f, ma * 0.6f); cr += (150 - cr) * m; cg += (138 - cg) * m; cb += (122 - cb) * m; }
        r = cr * rl; g = cg * rl; b = cb * rl;
      }
    }
    uint8_t* o = &MAPPX[(size_t)i * 4];
    o[0] = u8(r); o[1] = u8(g); o[2] = u8(b); o[3] = 255;
  }
}
static void renderRegion(int x0, int y0, int x1, int y1) {
  x0 = std::max(0, x0); y0 = std::max(0, y0); x1 = std::min(MW - 1, x1); y1 = std::min(MH - 1, y1);
  if (x1 < x0 || y1 < y0) return;
  RegionCtx Rg{x0, y0, x1, y1};
  MF::parallelRows(y1 - y0 + 1, regionRows, &Rg);
}
static void uploadRows(int y0, int y1) {
  // whole rows are contiguous in MAPPX, so they can go up in one call
  Rectangle rc{0, (float)y0, (float)MW, (float)(y1 - y0 + 1)};
  UpdateTextureRec(mapTex, rc, &MAPPX[(size_t)y0 * MW * 4]);
}

void initMapTexture() {
  MAPPX.assign((size_t)NPIX * 4, 255);
  Image img{MAPPX.data(), MW, MH, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
  mapTex = LoadTextureFromImage(img);
  GenTextureMipmaps(&mapTex);
  SetTextureFilter(mapTex, TEXTURE_FILTER_TRILINEAR);
  SetTextureWrap(mapTex, TEXTURE_WRAP_CLAMP);
  mapAllDirty = true;
}

void flushMap(double now) {
  int viewer = viewerNow();
  if (VIEW.mode != lastMode || viewer != lastViewer || VIEW.hi != lastHi) { mapAllDirty = true; lastMode = VIEW.mode; lastViewer = viewer; lastHi = VIEW.hi; }
  if (mapAllDirty) {
    prepModeColors(); renderRegion(0, 0, MW - 1, MH - 1); uploadRows(0, MH - 1); GenTextureMipmaps(&mapTex);
    mapAllDirty = false; dirtyProvs.clear(); lastMapFlush = now; labelsDirty = true; bordersDirty = true; return;
  }
  if (dirtyProvs.empty() || now - lastMapFlush < 0.25) return;
  prepModeColors();
  int ymin = MH, ymax = -1;
  if (dirtyProvs.size() > 40) { renderRegion(0, 0, MW - 1, MH - 1); ymin = 0; ymax = MH - 1; }
  else for (int p : dirtyProvs) {
    const int* bb = provs[p].bbox;
    renderRegion(bb[0] - 1, bb[1] - 1, bb[2] + 1, bb[3] + 1);
    ymin = std::min(ymin, std::max(0, bb[1] - 1)); ymax = std::max(ymax, std::min(MH - 1, bb[3] + 1));
  }
  dirtyProvs.clear(); lastMapFlush = now;
  if (ymax >= ymin) { uploadRows(ymin, ymax); GenTextureMipmaps(&mapTex); }
  bordersDirty = true; labelsDirty = true;
}

// ---------------- occupation tint ----------------
static RGB OVL_COL[64];
static void ovlPrepColors() {
  int viewer = viewerNow();
  for (int x = 0; x < NA; x++) OVL_COL[x] = VIEW.mode == MODE_DIPLOMATIC ? diploColor(viewer, x) : ccol(x);
}
static inline int occAt(int gx, int gy) {
  gx = clampv(gx, 0, GW - 1); gy = clampv(gy, 0, GH - 1);
  int c = gy * GW + gx, p = cellProv[c], x = CTRL[c] - 1;
  return p < 0 || x < 0 || x == OWNI[p] ? -1 : x;
}
static void ovlRegion(int cx0, int cy0, int cx1, int cy1) {
  int OW = GW * 2, OH = GH * 2;
  int u0 = std::max(0, cx0 * 2 - 2), v0 = std::max(0, cy0 * 2 - 2), u1 = std::min(OW - 1, cx1 * 2 + 3), v1 = std::min(OH - 1, cy1 * 2 + 3);
  for (int v = v0; v <= v1; v++) {
    double fy = (v + 0.5) / 2 - 0.5; int y0 = (int)std::floor(fy); double ay = fy - y0;
    int my = std::min(MH - 1, v * 2 + 1);
    for (int u = u0; u <= u1; u++) {
      uint8_t* o = &OVLPX[((size_t)v * OW + u) * 4];
      int mx = std::min(MW - 1, u * 2 + 1);
      if (IDS[my * MW + mx] < 2) { o[0] = o[1] = o[2] = o[3] = 0; continue; }
      double fx = (u + 0.5) / 2 - 0.5; int x0 = (int)std::floor(fx); double ax = fx - x0;
      int vals[4] = {occAt(x0, y0), occAt(x0 + 1, y0), occAt(x0, y0 + 1), occAt(x0 + 1, y0 + 1)};
      if (vals[0] < 0 && vals[1] < 0 && vals[2] < 0 && vals[3] < 0) { o[0] = o[1] = o[2] = o[3] = 0; continue; }
      double wts[4] = {(1 - ax) * (1 - ay), ax * (1 - ay), (1 - ax) * ay, ax * ay};
      int best = -1; double bw = 0;
      for (int i = 0; i < 4; i++) { if (vals[i] < 0) continue; double w = 0; for (int j = 0; j < 4; j++) if (vals[j] == vals[i]) w += wts[j]; if (w > bw) { bw = w; best = vals[i]; } }
      if (best < 0 || bw < 0.5) { o[0] = o[1] = o[2] = o[3] = 0; continue; }
      // stored premultiplied-free; drawn with alpha 105/255
      o[0] = u8(OVL_COL[best].r * 105 / 255); o[1] = u8(OVL_COL[best].g * 105 / 255); o[2] = u8(OVL_COL[best].b * 105 / 255); o[3] = 105;   // premultiplied
    }
  }
  // upload whole rows of the touched band
  Rectangle rc{0, (float)v0, (float)OW, (float)(v1 - v0 + 1)};
  UpdateTextureRec(ovlTex, rc, &OVLPX[(size_t)v0 * OW * 4]);
}
void initOverlay() {
  OVLPX.assign((size_t)GW * 2 * GH * 2 * 4, 0);
  Image img{OVLPX.data(), GW * 2, GH * 2, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
  ovlTex = LoadTextureFromImage(img);
  SetTextureFilter(ovlTex, TEXTURE_FILTER_BILINEAR);
  SetTextureWrap(ovlTex, TEXTURE_WRAP_CLAMP);
}
static int lastOvlMode = -1, lastOvlViewer = -2;
void flushOverlay(double now) {
  if (!G) return;
  int viewer = viewerNow();
  if (VIEW.mode != lastOvlMode || viewer != lastOvlViewer) { ctrlAllDirty = true; lastOvlMode = VIEW.mode; lastOvlViewer = viewer; }
  if ((frontsDirty || !ctrlDirty.empty() || ctrlAllDirty) && now - lastFront > 0.25) { frontsDirty = false; lastFront = now; buildFronts(); }
  if (ctrlAllDirty) { ovlPrepColors(); ovlRegion(0, 0, GW - 1, GH - 1); ctrlAllDirty = false; ctrlDirty.clear(); lastOvl = now; return; }
  if (ctrlDirty.empty() || now - lastOvl < 0.09) return;
  ovlPrepColors();
  int x0 = GW, y0 = GH, x1 = 0, y1 = 0;
  for (int c : ctrlDirty) { int x = c % GW, y = c / GW; x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); }
  ctrlDirty.clear(); lastOvl = now;
  ovlRegion(x0, y0, x1, y1);
}

void markAll() { mapAllDirty = true; ctrlAllDirty = true; bordersDirty = true; labelsDirty = true; frontsDirty = true; }
void markBorders() { bordersDirty = true; }
void markLabels() { labelsDirty = true; }
void markFronts() { frontsDirty = true; }

Image mapSnapshot(int cx, int cy, int radius, int outW, int outH) {
  // a sepia print of the political map around (cx, cy) for the newspaper
  Image im = GenImageColor(outW, outH, BLANK);
  uint8_t* px = (uint8_t*)im.data;
  double sx = radius * 2.0 / outW, sy = radius * 2.0 * outH / outW / outH;
  for (int y = 0; y < outH; y++) for (int x = 0; x < outW; x++) {
    int mx = clampv((int)(cx - radius + x * sx), 0, MW - 1), my = clampv((int)(cy - radius * (double)outH / outW + y * sy), 0, MH - 1);
    int i = my * MW + mx; const uint8_t* s = &MAPPX[(size_t)i * 4];
    double l = (s[0] * 0.3 + s[1] * 0.59 + s[2] * 0.11) / 255.0;
    double r = 60 + 175 * l, g = 45 + 160 * l, b = 25 + 130 * l;
    uint8_t* o = &px[((size_t)y * outW + x) * 4];
    o[0] = u8(r); o[1] = u8(g); o[2] = u8(b); o[3] = 255;
  }
  return im;
}
}  // namespace R
