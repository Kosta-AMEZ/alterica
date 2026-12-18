#include "mapfield.h"
#include "core.h"
#include <algorithm>
#include <thread>

namespace MF {
int HW = 0, HH = 0, HN = 0;
std::vector<uint8_t> TERR, wildT, dist, wd;
std::vector<float> PVF, PVH, PVM;

double hash2(int x, int y, int s) {
  uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)s * 2246822519u;
  h = (h ^ (h >> 13)) * 1274126177u;
  h ^= h >> 16;
  return h / 4294967296.0;
}
double vnoise(double x, double y, int s) {
  int xi = (int)std::floor(x), yi = (int)std::floor(y);
  double xf = x - xi, yf = y - yi;
  double u = xf * xf * (3 - 2 * xf), v = yf * yf * (3 - 2 * yf);
  double a = hash2(xi, yi, s), b = hash2(xi + 1, yi, s), c = hash2(xi, yi + 1, s), d = hash2(xi + 1, yi + 1, s);
  return a + (b - a) * u + (c - a) * v + (a - b - c + d) * u * v;
}
double fbm(double x, double y, int s, int oct) {
  double t = 0, a = 0.5, f = 1, n = 0;
  for (int i = 0; i < oct; i++) { t += vnoise(x * f, y * f, s + i * 17) * a; n += a; a *= 0.5; f *= 2; }
  return t / n;
}
std::vector<float> boxBlur(const std::vector<float>& src, int w, int h, int r) {
  std::vector<float> tmp(w * h), out(w * h); double k = 1.0 / (2 * r + 1);
  for (int y = 0; y < h; y++) {
    double acc = 0; int o = y * w;
    for (int x = -r; x <= r; x++) acc += src[o + clampv(x, 0, w - 1)];
    for (int x = 0; x < w; x++) { tmp[o + x] = (float)(acc * k); acc += src[o + std::min(w - 1, x + r + 1)] - src[o + std::max(0, x - r)]; }
  }
  for (int x = 0; x < w; x++) {
    double acc = 0;
    for (int y = -r; y <= r; y++) acc += tmp[clampv(y, 0, h - 1) * w + x];
    for (int y = 0; y < h; y++) { out[y * w + x] = (float)(acc * k); acc += tmp[std::min(h - 1, y + r + 1) * w + x] - tmp[std::max(0, y - r) * w + x]; }
  }
  return out;
}
void parallelRows(int h, void (*fn)(int, int, void*), void* ctx) {
  int n = (int)std::max(1u, std::min(16u, std::thread::hardware_concurrency()));
  std::vector<std::thread> th;
  for (int i = 0; i < n; i++) {
    int y0 = h * i / n, y1 = h * (i + 1) / n;
    th.emplace_back([=] { fn(y0, y1, ctx); });
  }
  for (auto& t : th) t.join();
}

int patchTerrain(int t0, float vf, float vh, float vm, int wdist) {
  using namespace D;
  if (t0 == TR_PLAINS || t0 == TR_FARMLAND) {
    if (vh > 0.66f) return TR_HILLS; if (vf > 0.64f) return TR_FOREST; if (vm > 0.66f && wdist < 12) return TR_MARSH; return t0;
  }
  if (t0 == TR_FOREST) { if (vf < 0.34f) return vm > 0.5f ? TR_FARMLAND : TR_PLAINS; if (vh > 0.7f) return TR_HILLS; return t0; }
  if (t0 == TR_HILLS) { if (vh < 0.33f) return TR_PLAINS; if (vf > 0.66f) return TR_FOREST; return t0; }
  if (t0 == TR_MARSH) { if (vm < 0.32f) return TR_PLAINS; if (vf > 0.7f) return TR_FOREST; return t0; }
  return t0;
}

int terrainAt(double x, double y) {
  if (TERR.empty()) return D::TR_PLAINS;
  int xi = std::max(0, (int)x), yi = std::max(0, (int)y);
  return TERR[std::min(HH - 1, yi >> 1) * HW + std::min(HW - 1, xi >> 1)];
}

static void bfs(std::vector<uint8_t>& d, int maxd) {
  std::vector<int> q; q.reserve(HN);
  for (int h = 0; h < HN; h++) if (d[h] == 0) q.push_back(h);
  for (size_t qh = 0; qh < q.size(); qh++) {
    int h = q[qh], dd = d[h]; if (dd >= maxd) continue;
    int x = h % HW;
    if (x > 0 && d[h - 1] == 255) { d[h - 1] = dd + 1; q.push_back(h - 1); }
    if (x < HW - 1 && d[h + 1] == 255) { d[h + 1] = dd + 1; q.push_back(h + 1); }
    if (h >= HW && d[h - HW] == 255) { d[h - HW] = dd + 1; q.push_back(h - HW); }
    if (h + HW < HN && d[h + HW] == 255) { d[h + HW] = dd + 1; q.push_back(h + HW); }
  }
}

static void classifyRows(int y0, int y1, void*) {
  using namespace D;
  for (int y = y0; y < y1; y++) for (int x = 0; x < HW; x++) {
    int h = y * HW + x, i = (y * 2) * MW + x * 2, id = IDS[i];
    if (id == 0) continue;
    int ti;
    if (id >= 2) { ti = provs[id - 2].terrain; if (ti == TR_MOUNTAINS) ti = TR_HILLS; }
    else { double v = fbm(x * 2 / 220.0, y * 2 / 220.0, 99, 3); ti = v > 0.66 ? TR_MOUNTAINS : v > 0.57 ? TR_HILLS : v > 0.47 ? TR_FOREST : v < 0.3 ? TR_MARSH : TR_PLAINS; }
    if (id >= 2) {
      float vf = (float)fbm(x / 24.0, y / 24.0, 41, 3), vh = (float)fbm(x / 30.0, y / 30.0, 43, 3), vm = (float)fbm(x / 18.0, y / 18.0, 47, 3);
      PVF[h] = vf; PVH[h] = vh; PVM[h] = vm;
      ti = patchTerrain(ti, vf, vh, vm, wd[h]);
    }
    TERR[h] = (uint8_t)ti;
    if (id < 2) wildT[h] = (uint8_t)ti;
  }
}

void build() {
  using namespace D;
  HW = MW >> 1; HH = MH >> 1; HN = HW * HH;
  TERR.assign(HN, 0); wildT.assign(HN, 0); PVF.assign(HN, 0); PVH.assign(HN, 0); PVM.assign(HN, 0);
  // water distance (for the sea's shading near the shore)
  dist.assign(HN, 255);
  for (int h = 0; h < HN; h++) { int i = ((h / HW) * 2) * MW + (h % HW) * 2; if (IDS[i] != 0) dist[h] = 0; }
  bfs(dist, 80);
  // inland distance from water/rivers (for marsh)
  wd.assign(HN, 255);
  for (int h = 0; h < HN; h++) { int i = ((h / HW) * 2) * MW + (h % HW) * 2; if (IDS[i] == 0 || (FLAGS[i] & 1)) wd[h] = 0; }
  bfs(wd, 30);
  parallelRows(HH, classifyRows, nullptr);
}
}  // namespace MF
