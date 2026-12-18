// The map renderer: the painted terrain, nation colours, borders, rivers, front lines, armies and labels.
#pragma once
#include "game.h"
#include "raylib.h"
#include <set>

enum MapMode { MODE_POLITICAL, MODE_TERRAIN, MODE_DIPLOMATIC, MODE_STATE, MODE_POPULATION, MODE_CULTURE, MODE_UNREST, MODE_RESOURCES, MODE_COUNT };
extern const char* MODE_NAMES[MODE_COUNT];
extern const char* MODE_TIPS[MODE_COUNT];
inline bool isEconMode(int m) { return m >= MODE_STATE; }

struct ViewState {
  double x = 0, y = 0, z = 0.5;          // top-left corner of the screen in map pixels, and zoom
  int mode = MODE_POLITICAL;
  int hi = -1;                            // nation highlighted on the start screen
  int sel = -1, hover = -1;               // selected / hovered province
  std::set<int> selDots;
  int viewer = -1;                        // whose eyes the diplomatic map uses when observing
  bool menu = true;                       // on the start screen the map always covers the window
};
extern ViewState VIEW;

namespace R {
extern Font fontLabel;                    // Cinzel, for the nation names on the map
extern Font fontSerif, fontSerifBold, fontSerifItalic;
// set-up: needs D::loadAll and MF::build first. progress(text, 0..1) is called while it works
void init(void (*progress)(const char*, float));
void shutdown();
// marks: something changed and the map must be redrawn
void markAll();                           // colours of every province (mode change, new game)
void markBorders();                       // a province changed hands
void markLabels();
void markFronts();
// camera
void fitView(int W, int H, const double* box = nullptr, bool cover = false);
void clampView(int W, int H);
void zoomAt(double sx, double sy, double f, int W, int H);
inline Vector2 toScreen(double x, double y) { return {(float)((x - VIEW.x) * VIEW.z), (float)((y - VIEW.y) * VIEW.z)}; }
inline Vector2 toWorld(double sx, double sy) { return {(float)(sx / VIEW.z + VIEW.x), (float)(sy / VIEW.z + VIEW.y)}; }
int provAtScreen(double sx, double sy);   // -3 off the map, -2 sea, -1 wilderness, else province
Dot* dotAt(double wx, double wy);
// drawing. interp: 0..1 position between the last two simulation steps, for smooth army movement
struct DragLine { bool on = false; float x0, y0, x1, y1; };
extern DragLine dragLine;
void drawFrame(int W, int H, double now, bool animate, double interp, float uiScale);
// a sepia copy of part of the map, for newspapers (RGBA, w*h*4 bytes)
Image mapSnapshot(int cx, int cy, int radius, int outW, int outH);
RGB diploColor(int viewer, int k);
RGB stateColor(int s);
}  // namespace R
