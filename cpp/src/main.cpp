// Alterica: a grand strategy game. Entry point.
#include "core.h"
#include "game.h"
#include "mapfield.h"
#include "raylib.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>

#ifndef ALTERICA_SIMTEST
#include "app.h"
#endif

static void findBaseDir(const char* argv0) {
  // the data folder sits next to the exe; fall back to the current folder
  std::string dir = GetApplicationDirectory();
  if (FileExists((dir + "data/common/defines.txt").c_str())) { g_baseDir = dir; return; }
  (void)argv0;
  g_baseDir = "";
}

#ifdef ALTERICA_SIMTEST
// Headless check: simulate a few years as observer, save and load, and report how things went.
int main(int argc, char** argv) {
  SetTraceLogLevel(LOG_WARNING);
  findBaseDir(argv[0]);
  std::string err;
  auto t0 = std::chrono::steady_clock::now();
  if (!D::loadAll("", err)) { std::fprintf(stderr, "data error: %s\n", err.c_str()); return 1; }
  MF::build(); initGrid();
  auto t1 = std::chrono::steady_clock::now();
  std::printf("loaded: %d provinces, %d nations, %d cities, %d states (%.0f ms)\n", D::NP, D::NCT, (int)D::cities.size(), (int)D::states.size(),
              std::chrono::duration<double, std::milli>(t1 - t0).count());
  double years = argc > 1 ? std::atof(argv[1]) : 3;
  int wars = 0, peaces = 0, revolts = 0;
  onNews = [&](const News& n) { if (n.kind == NEWS_WAR) wars++; if (n.kind == NEWS_PEACE) peaces++; if (n.kind == NEWS_REVOLT) revolts++; };
  newGame(-1, 4242);
  std::printf("start: %d armies, gold DRI %.0f, pop DRI %s\n", (int)G->dots.size(), G->c[0].gold, fmtPop(nationPop(0)).c_str());
  buildHash(); computeSupply(); aiDaily();
  auto t2 = std::chrono::steady_clock::now();
  int steps = (int)(years * H_YEAR / HSTEP);
  for (int i = 0; i < steps; i++) {
    stepHour();
    if (std::fmod(G->hour, H_YEAR) == 0) {
      std::printf("%s: %d armies, %d wars, prices grain %.2f arms %.2f\n", dateStr(G->hour).c_str(), (int)G->dots.size(), (int)G->wars.size(), G->market.price[D::G_GRAIN], G->market.price[D::G_ARMS]);
      for (int k = 0; k < D::NCT; k++) std::printf("   %-9s %s provs %3d gold %7.0f pop %7s armies %3d mil %.2f\n", D::countries[k].key.c_str(), G->c[k].alive ? "alive" : "GONE ",
        (int)provsOf(k).size(), G->c[k].gold, fmtPop(nationPop(k)).c_str(), dotCount(k), 0.0);
    }
  }
  auto t3 = std::chrono::steady_clock::now();
  std::printf("simulated %.2f years in %.2f s (%.2f ms per game day): %d wars, %d peaces, %d revolts\n", years, std::chrono::duration<double>(t3 - t2).count(),
              std::chrono::duration<double, std::milli>(t3 - t2).count() / (years * 365.0), wars, peaces, revolts);
  std::string s = serialize();
  std::printf("save: %zu bytes\n", s.size());
  { std::ofstream f("/tmp/alterica_test_save.txt"); f << s; }
  double hour = G->hour; size_t dots = G->dots.size();
  try { deserialize(s); } catch (const std::exception& e) { std::fprintf(stderr, "load failed: %s\n", e.what()); return 1; }
  std::string s2 = serialize();
  std::printf("reload: hour %s, armies %zu vs %zu, second save %zu bytes\n", G->hour == hour ? "ok" : "MISMATCH", G->dots.size(), dots, s2.size());
  for (int i = 0; i < 30 * 12; i++) stepHour();
  std::printf("ran on after loading: %s, %d armies\n", dateStr(G->hour).c_str(), (int)G->dots.size());
  return 0;
}
#else
void installCrashHandler(const std::string& dir);
int main(int argc, char** argv) {
  findBaseDir(argc > 0 ? argv[0] : "");
  installCrashHandler(g_baseDir);
  return runApp();
}
#endif
