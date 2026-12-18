// Shared between the renderer's source files only.
#pragma once
#include "render.h"
#include <vector>

namespace R {
extern std::vector<uint8_t> TER_RGB, SH8, INK8, MAPPX;
extern Texture2D mapTex;
extern std::vector<int8_t> FLAB;   // control field: 3 labels per cell, best first
extern std::vector<float> FVAL;
extern bool mapAllDirty, labelsDirty, bordersDirty, frontsDirty;
extern double lastFront;
extern float uiZoomScale;   // physical pixels per CSS pixel: zoom thresholds use VIEW.z / this
void buildTerrain();
void initMapTexture();
void initOverlay();
void flushMap(double now);
void flushOverlay(double now);
void buildFronts();

// thick lines drawn on the GPU: each vertex carries the centre line point and the offset direction,
// the width is a uniform so zooming needs no rebuild
struct LinePt { float x, y, w; };
struct LineMesh {
  std::vector<float> pos, nrm, uv, w;   // built on the CPU
  Mesh mesh{}; bool uploaded = false; int verts = 0;
  void clear();
  void add(const std::vector<LinePt>& pts, bool closed = false);
  void upload();
  void release();
};
void initLines();
// draw with width in world units; pixel minimum keeps far-out lines visible.
// dash = {on, period, offset} in world units, period 0 for solid
void drawLines(LineMesh& m, Color col, double width, double minPx, const float* dash = nullptr, bool fade = true);
std::vector<LinePt> chaikin(std::vector<LinePt> pts, int it);
std::vector<LinePt> rdp(const std::vector<LinePt>& pts, double eps);

extern LineMesh coastM, wildM, provM, stateM, ctryM, ctryOccM, frontM, riverM, hiM;
extern std::vector<std::vector<std::vector<LinePt>>> POUTS;   // smoothed outline pieces per province
void initVectors();
void buildBorderMeshes();
void drawProvOutline(int p, Color col, double width);
void drawCountryOutline(int k, Color halo, double haloW, Color col, double w);
}  // namespace R
