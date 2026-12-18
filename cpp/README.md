# Alterica in C++

This folder holds the native C++ version of Alterica. The JavaScript version in the rest of the
repository stays as it is; both read the same map and play the same game.

The game is one `Alterica.exe` plus a `data` folder. There is no installer and no browser engine,
so the download is a few megabytes plus the music.

## What it is built with

| Part | Library | Why |
| --- | --- | --- |
| Window, drawing, input, sound | [raylib](https://www.raylib.com) 5.5 | Small, plain C, builds anywhere |
| Panels, ledgers, menus | [Dear ImGui](https://github.com/ocornut/imgui) 1.92 with [rlImGui](https://github.com/raylib-extras/rlImGui) | Fast to build complex windows |
| Build | CMake 3.20+ | Downloads the libraries above by itself |

Multiplayer (host and join by IP, for Hamachi) will add [ENet](http://enet.bespin.org). The
simulation already runs in fixed two-hour steps apart from drawing, so every player can run the
same steps in lockstep.

## Building on Windows

Install Visual Studio 2022 (the "Desktop development with C++" workload) and CMake, then from the
repository root:

```
cmake -S cpp -B build -A x64
cmake --build build --config Release --target Alterica
```

The game is in `build/Release/`: `Alterica.exe` and its `data` folder, with the music copied in.
Zip those two to share the game.

GitHub builds the same thing on every push that touches `cpp/`: open the run under **Actions →
Build C++ Windows exe** and download the `Alterica-cpp-windows` artifact.

## Building on Linux

```
sudo apt install build-essential cmake libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl1-mesa-dev libasound2-dev
cmake -S cpp -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target Alterica -j
./build/Alterica
```

`cmake --build build --target simtest` builds a headless check that plays three years as observer,
saves and reloads. Run it from inside `cpp/`.

## Where things are

```
cpp/
  data/            everything the game reads at start (edit these to mod the game)
    common/        countries, terrain, goods, factories, pop types, AI personalities, defines, music
    map/           provinces.png (one colour per province) and the province, city and border tables
    fonts/         Cinzel, Old Standard and a symbol font (all SIL Open Font License)
    icon.png       window icon
  res/             Windows icon and resource file
  src/
    script.*       reader for the data files (the same "key = value { }" style as Victoria 2)
    data.cpp       loads data/ into tables
    mapfield.*     terrain field and distances used by movement and drawing
    sim_*.cpp      the simulation: world and armies, diplomacy and war, economy, AI
    saveload.cpp   save games
    render_*.cpp   the map: terrain, map modes, borders, fronts, labels, armies
    ui_*.cpp       the interface: top bar, side panels, ledgers, war panel, newspapers, music
    app.cpp        main loop, input, title screen
  tools/convert_map.js   converts the JavaScript map into data/map (only needed if the map changes)
```

## Modding

Everything in `data/common` is plain text. Change a number in `defines.txt`, a country's colour in
`countries.txt` or a factory's inputs in `factories.txt`, and start the game again. Lines starting
with `#` are comments.

## Saves and settings

Saves go in `saves/` and settings in `settings.txt`, both next to the exe. Keep the game in a folder
you can write to (Documents or the desktop, not Program Files).

## Checking the interface

Running with the environment variable `ALTERICA_SHOTS=1` walks through the main screens and saves a
screenshot of each in the current folder, then quits. `ALTERICA_SHOTS_YEARS=1.5` plays that many
years first, so wars and newspapers show up.
