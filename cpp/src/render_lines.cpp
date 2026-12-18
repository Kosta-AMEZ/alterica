// Smooth vector lines over the map: coasts, borders, rivers, front lines and outlines.
#include "render_int.h"
#include "rlgl.h"
#include "raymath.h"
#include <algorithm>
#include <map>
#include <unordered_map>

using namespace D;

namespace R {
static Shader lineShader{};
static Material lineMat{};
static int locHalfW = -1, locMinHalf = -1, locDash = -1;
bool bordersDirty = true, frontsDirty = true;
float uiZoomScale = 1;
double lastFront = -1;

static const char* LINE_VS = R"(#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec2 vertexTexCoord2;
uniform mat4 mvp;
uniform float halfW;
uniform float minHalf;
out float vDist;
void main() {
  float w = max(vertexTexCoord2.x * halfW, minHalf);
  vDist = vertexTexCoord.x;
  gl_Position = mvp * vec4(vertexPosition.xy + vertexNormal.xy * w, 0.0, 1.0);
}
)";
static const char* LINE_FS = R"(#version 330
in float vDist;
uniform vec4 colDiffuse;
uniform vec3 dash;
out vec4 finalColor;
void main() {
  if (dash.y > 0.0 && mod(vDist + dash.z, dash.y) > dash.x) discard;
  finalColor = colDiffuse;
}
)";

void initLines() {
  lineShader = LoadShaderFromMemory(LINE_VS, LINE_FS);
  locHalfW = GetShaderLocation(lineShader, "halfW");
  locMinHalf = GetShaderLocation(lineShader, "minHalf");
  locDash = GetShaderLocation(lineShader, "dash");
  lineMat = LoadMaterialDefault();
  lineMat.shader = lineShader;
}

void LineMesh::clear() { pos.clear(); nrm.clear(); uv.clear(); w.clear(); }
void LineMesh::release() { if (uploaded) { UnloadMesh(mesh); uploaded = false; } mesh = Mesh{}; verts = 0; }
void LineMesh::add(const std::vector<LinePt>& in, bool closed) {
  std::vector<LinePt> p; p.reserve(in.size() + 1);
  for (const auto& q : in) if (p.empty() || std::abs(q.x - p.back().x) + std::abs(q.y - p.back().y) > 1e-4f) p.push_back(q);
  if (closed && p.size() > 2) p.push_back(p[0]);
  size_t n = p.size(); if (n < 2) return;
  std::vector<Vector2> nr(n - 1);
  for (size_t i = 0; i + 1 < n; i++) { Vector2 d = Vector2Normalize({p[i + 1].x - p[i].x, p[i + 1].y - p[i].y}); nr[i] = {-d.y, d.x}; }
  std::vector<Vector2> off(n);
  for (size_t i = 0; i < n; i++) {
    if (i == 0 || i == n - 1) { off[i] = nr[i == 0 ? 0 : n - 2]; continue; }
    Vector2 m = Vector2Add(nr[i - 1], nr[i]); float L = Vector2Length(m);
    if (L < 1e-4f) { off[i] = nr[i]; continue; }
    m = Vector2Scale(m, 1 / L); float d = std::max(0.3f, Vector2DotProduct(m, nr[i]));
    off[i] = Vector2Scale(m, 1 / d);
  }
  std::vector<float> dist(n, 0);
  for (size_t i = 1; i < n; i++) dist[i] = dist[i - 1] + std::hypot(p[i].x - p[i - 1].x, p[i].y - p[i - 1].y);
  auto V = [&](size_t i, float side) {
    pos.push_back(p[i].x); pos.push_back(p[i].y); pos.push_back(0);
    nrm.push_back(off[i].x * side); nrm.push_back(off[i].y * side); nrm.push_back(0);
    uv.push_back(dist[i]); uv.push_back(side);
    w.push_back(p[i].w); w.push_back(0);
  };
  for (size_t i = 0; i + 1 < n; i++) { V(i, 1); V(i, -1); V(i + 1, 1); V(i, -1); V(i + 1, -1); V(i + 1, 1); }
}
void LineMesh::upload() {
  release();
  verts = (int)(pos.size() / 3);
  if (!verts) return;
  mesh.vertexCount = verts; mesh.triangleCount = verts / 3;
  auto cp = [](const std::vector<float>& v) { float* d = (float*)MemAlloc((unsigned)(v.size() * sizeof(float))); std::copy(v.begin(), v.end(), d); return d; };
  mesh.vertices = cp(pos); mesh.normals = cp(nrm); mesh.texcoords = cp(uv); mesh.texcoords2 = cp(w);
  UploadMesh(&mesh, false);
  uploaded = true;
  clear();
}

void drawLines(LineMesh& m, Color col, double width, double minPx, const float* dash, bool fade) {
  if (!m.uploaded || !m.verts) return;
  double z = VIEW.z / uiZoomScale, half = width / 2, minHalf = minPx / 2 / z;
  if (fade && width * z < minPx) { col.a = (unsigned char)(col.a * std::max(0.15, width * z / minPx)); }
  float hw = (float)half, mh = (float)minHalf, ds[3] = {0, 0, 0};
  if (dash) { ds[0] = dash[0]; ds[1] = dash[1]; ds[2] = dash[2]; }
  rlDrawRenderBatchActive();
  SetShaderValue(lineShader, locHalfW, &hw, SHADER_UNIFORM_FLOAT);
  SetShaderValue(lineShader, locMinHalf, &mh, SHADER_UNIFORM_FLOAT);
  SetShaderValue(lineShader, locDash, ds, SHADER_UNIFORM_VEC3);
  lineMat.maps[MATERIAL_MAP_DIFFUSE].color = col;
  rlDisableBackfaceCulling();
  DrawMesh(m.mesh, lineMat, MatrixIdentity());
}

std::vector<LinePt> chaikin(std::vector<LinePt> pts, int it) {
  for (int k = 0; k < it && pts.size() > 2; k++) {
    std::vector<LinePt> o; o.reserve(pts.size() * 2);
    o.push_back(pts[0]);
    for (size_t i = 0; i + 1 < pts.size(); i++) {
      const LinePt &a = pts[i], &b = pts[i + 1];
      o.push_back({a.x * 0.75f + b.x * 0.25f, a.y * 0.75f + b.y * 0.25f, a.w * 0.75f + b.w * 0.25f});
      o.push_back({a.x * 0.25f + b.x * 0.75f, a.y * 0.25f + b.y * 0.75f, a.w * 0.25f + b.w * 0.75f});
    }
    o.push_back(pts.back()); pts.swap(o);
  }
  return pts;
}
std::vector<LinePt> rdp(const std::vector<LinePt>& pts, double eps) {
  if (pts.size() < 3) return pts;
  std::vector<uint8_t> keep(pts.size(), 0); keep[0] = keep[pts.size() - 1] = 1;
  std::vector<std::pair<int, int>> st{{0, (int)pts.size() - 1}};
  while (!st.empty()) {
    auto [i0, i1] = st.back(); st.pop_back();
    double ax = pts[i0].x, ay = pts[i0].y, dx = pts[i1].x - ax, dy = pts[i1].y - ay, L = std::hypot(dx, dy); if (L == 0) L = 1;
    int bi = -1; double bd = eps;
    for (int i = i0 + 1; i < i1; i++) { double d = std::abs((pts[i].x - ax) * dy - (pts[i].y - ay) * dx) / L; if (d > bd) { bd = d; bi = i; } }
    if (bi >= 0) { keep[bi] = 1; st.push_back({i0, bi}); st.push_back({bi, i1}); }
  }
  std::vector<LinePt> o; for (size_t i = 0; i < pts.size(); i++) if (keep[i]) o.push_back(pts[i]);
  return o;
}

// ---------------- borders and rivers ----------------
LineMesh coastM, wildM, provM, stateM, ctryM, frontM, riverM, hiM;
std::vector<std::vector<std::vector<LinePt>>> POUTS;
struct SB { int a, b, kind; std::vector<LinePt> sp; };   // kind 0 coast, 1 wild, 2 province
static std::vector<SB> SBORD;

void initVectors() {
  SBORD.clear(); POUTS.assign(NP, {});
  for (const auto& br : borders) for (const auto& ln : br.lines) {
    std::vector<LinePt> pts; for (size_t i = 0; i + 1 < ln.size(); i += 2) pts.push_back({ln[i], ln[i + 1], 1});
    SB rec{br.a, br.b, (br.a == 0 || br.b == 0) ? 0 : (br.a == 1 || br.b == 1) ? 1 : 2, chaikin(pts, 3)};
    if (rec.a >= 2) POUTS[rec.a - 2].push_back(rec.sp);
    if (rec.b >= 2) POUTS[rec.b - 2].push_back(rec.sp);
    if (rec.kind == 0) coastM.add(rec.sp); else if (rec.kind == 1) wildM.add(rec.sp);
    SBORD.push_back(std::move(rec));
  }
  coastM.upload(); wildM.upload();
  // rivers carry on to the nearest shore and a little way into the water
  auto wet = [](double x, double y) { int n = 0; for (int dy = -7; dy <= 7; dy += 2) for (int dx = -7; dx <= 7; dx += 2) { int xx = jsRound(x + dx), yy = jsRound(y + dy); if (xx >= 0 && yy >= 0 && xx < MW && yy < MH && IDS[yy * MW + xx] == 0) n++; } return n; };
  for (const auto& rv : rivers) {
    std::vector<LinePt> pts; for (size_t i = 0; i + 2 < rv.size(); i += 3) pts.push_back({rv[i], rv[i + 1], rv[i + 2]});
    if (pts.size() < 2) continue;
    auto sp = chaikin(pts, 3);
    int wa = wet(pts[0].x, pts[0].y), wb = wet(pts.back().x, pts.back().y);
    if (wa > wb && wa > 0) std::reverse(sp.begin(), sp.end());
    if (std::max(wa, wb) > 0) {
      LinePt L = sp.back(); double lx = L.x, ly = L.y; int bx = 0, by = 0, bd = 1000000000;
      for (int dy = -30; dy <= 30; dy++) for (int dx = -30; dx <= 30; dx++) {
        int q = dx * dx + dy * dy; if (q >= bd || q > 900) continue;
        int xx = jsRound(lx + dx), yy = jsRound(ly + dy);
        if (xx >= 0 && yy >= 0 && xx < MW && yy < MH && IDS[yy * MW + xx] == 0) { bd = q; bx = dx; by = dy; }
      }
      if (bd < 1000000000) {
        double d = std::sqrt((double)bd); if (d == 0) d = 1;
        double ux = bx / d, uy = by / d, out = d + 1.5;
        for (double u = std::min(2.0, out); u <= out + 1e-6;) {
          sp.push_back({(float)(L.x + ux * u), (float)(L.y + uy * u), L.w});
          double step = std::min(2.0, out - u); if (step <= 0) step = 2; u += std::max(0.5, step);
        }
      }
    }
    riverM.add(sp);
  }
  riverM.upload();
  bordersDirty = true;
}
static int ownerOfId(int id) { return id >= 2 ? (G ? G->owner[id - 2] : provs[id - 2].owner) : -1; }
void buildBorderMeshes() {
  provM.clear(); stateM.clear(); ctryM.clear();
  for (const auto& r : SBORD) {
    if (r.kind != 2) continue;
    bool same = ownerOfId(r.a) == ownerOfId(r.b);
    LineMesh& M = !same ? ctryM : (PSTATE[r.a - 2] != PSTATE[r.b - 2] ? stateM : provM);
    M.add(r.sp);
  }
  provM.upload(); stateM.upload(); ctryM.upload();
  bordersDirty = false;
}

// ---------------- front lines between nations at war ----------------
void buildFronts() {
  std::unordered_map<int, std::vector<int>> adj; int ne = 0;
  auto Vx = [](int x, int y) { return y * (GW + 1) + x; };
  auto add = [&](int a, int b) { adj[a].push_back(b); adj[b].push_back(a); ne++; };
  for (int y = 0; y < GH; y++) for (int x = 0; x < GW; x++) {
    int c = y * GW + x, a = CTRL[c] - 1; if (a < 0) continue;
    if (x + 1 < GW) { int b = CTRL[c + 1] - 1; if (b >= 0 && b != a && WARM[a * NA + b]) add(Vx(x + 1, y), Vx(x + 1, y + 1)); }
    if (y + 1 < GH) { int b = CTRL[c + GW] - 1; if (b >= 0 && b != a && WARM[a * NA + b]) add(Vx(x, y + 1), Vx(x + 1, y + 1)); }
  }
  frontM.clear();
  if (!ne) { frontM.upload(); return; }
  std::unordered_map<long long, bool> used;
  auto ek = [](int a, int b) { return a < b ? (long long)a * 10000000LL + b : (long long)b * 10000000LL + a; };
  std::vector<int> starts; for (auto& kv : adj) starts.push_back(kv.first);
  std::sort(starts.begin(), starts.end());
  std::stable_sort(starts.begin(), starts.end(), [&](int a, int b) { return (adj[a].size() == 2) < (adj[b].size() == 2); });
  int W1 = GW + 1; double sc = CELL;
  for (int s : starts) for (int n0 : adj[s]) {
    if (used.count(ek(s, n0))) continue;
    std::vector<int> line{s}; int cur = s, nxt = n0;
    for (;;) {
      used[ek(cur, nxt)] = true; line.push_back(nxt);
      int cand = -1; for (int v : adj[nxt]) if (!used.count(ek(nxt, v))) { cand = v; break; }
      if (cand < 0) break; cur = nxt; nxt = cand;
    }
    if (line.size() < 3) continue;
    std::vector<LinePt> pts; for (int v : line) pts.push_back({(float)((v % W1) * sc), (float)((v / W1) * sc), 1});
    pts = chaikin(rdp(pts, sc * 0.75), 4);
    frontM.add(pts);
  }
  frontM.upload();
}

// ---------------- outlines of one province or one nation ----------------
static std::map<int, LineMesh> provOutlines, ctryOutlines;
void drawProvOutline(int p, Color col, double width) {
  auto it = provOutlines.find(p);
  if (it == provOutlines.end()) { LineMesh& m = provOutlines[p]; for (auto& sp : POUTS[p]) m.add(sp); m.upload(); it = provOutlines.find(p); }
  drawLines(it->second, col, width, 0.8);
}
void drawCountryOutline(int k, Color halo, double haloW, Color col, double w) {
  auto it = ctryOutlines.find(k);
  if (it == ctryOutlines.end()) {
    LineMesh& m = ctryOutlines[k];
    for (const auto& r : SBORD) {
      int ka = r.a >= 2 ? provs[r.a - 2].owner : -1, kb = r.b >= 2 ? provs[r.b - 2].owner : -1;
      if ((ka == k) == (kb == k)) continue;
      m.add(r.sp);
    }
    m.upload(); it = ctryOutlines.find(k);
  }
  drawLines(it->second, halo, haloW, 1, nullptr, false);
  drawLines(it->second, col, w, 1, nullptr, false);
}
}  // namespace R
