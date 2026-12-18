// Fields over the whole map computed at start-up: local terrain patches, noise, distances to water.
// Shared by the simulation (armies feel the local terrain) and the map renderer.
#pragma once
#include <cstdint>
#include <vector>

namespace MF {
extern int HW, HH, HN;                  // half-resolution size
extern std::vector<uint8_t> TERR;       // terrain index per half-res pixel (local patches included)
extern std::vector<uint8_t> wildT;      // terrain of the wilderness
extern std::vector<float> PVF, PVH, PVM; // patch noise: forest, hills, marsh
extern std::vector<uint8_t> dist;       // distance to land, for sea pixels (0 on land)
extern std::vector<uint8_t> wd;         // distance from water and rivers, inland
void build();                            // call once after the province image is loaded
int terrainAt(double x, double y);       // terrain index at a map pixel
int patchTerrain(int t0, float vf, float vh, float vm, int wdist);  // local patch inside a province

double hash2(int x, int y, int s);
double vnoise(double x, double y, int s);
double fbm(double x, double y, int s, int oct);
std::vector<float> boxBlur(const std::vector<float>& src, int w, int h, int r);
// run fn(y0, y1) over rows split across the machine's cores
void parallelRows(int h, void (*fn)(int, int, void*), void* ctx);
}  // namespace MF
