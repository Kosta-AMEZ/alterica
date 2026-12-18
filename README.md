# Alterica

A real-time-with-pause grand strategy game set in the rival realms of Alterica: diplomacy,
divisions and front lines, a population-driven economy, rebels, newspapers and a hand-drawn map.
It runs as a Windows desktop app built with Electron.

## Playing

Download the latest build from the **Actions** tab (workflow "Build Windows exe", artifact
`Alterica-windows`). It contains:

- `Alterica-Setup-<version>.exe`, an installer
- `Alterica-<version>-portable.exe`, a single file that runs without installing

In game: Space pauses, 1 to 5 set the speed, drag or WASD pans, the mouse wheel zooms,
F11 toggles fullscreen.

## Developing

Requires Node.js 22.

```
npm install
npm start        # build and open the game in a window
npm run dist     # build the Windows installer and portable exe (on Windows)
```

### Layout

| Path | What it is |
| --- | --- |
| `src/js/` | Game code, one file per system (simulation, diplomacy, economy, AI, map drawing, UI…) |
| `src/data/` | Map data (provinces, borders, cities) and the province id image |
| `src/css/style.css` | All styles |
| `src/body.html`, `src/index.template.html` | Page markup |
| `assets/music/` | Soundtrack |
| `tools/build.mjs` | Assembles everything into `app/`, which Electron loads |
| `tools/order.json` | Load order of the files in `src/js/` |
| `main.js` | Electron window |

The files in `src/js/` share one scope: `tools/build.mjs` joins them in the order given in
`tools/order.json` into `app/game.js`. When adding a file, add it to `order.json` too.

Saves are kept in the app's local storage, in `%APPDATA%\Alterica`.
