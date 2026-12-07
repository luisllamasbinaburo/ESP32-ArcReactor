# ArcReactor simulator

Runs the real sketch (`ArcReactor.ino`, `Reactor.cpp`, `Hud.cpp`) on a PC and generates the images of the README.

## Build and run

Needs CMake 3.10+, a C++17 compiler (Visual Studio 2022 on Windows, gcc/clang elsewhere) and ImageMagick 7 (`magick`).
From the repository root:

```sh
bash tools/simulator/make_images.sh
```

Or by hand:

```sh
cmake -S tools/simulator -B tools/simulator/build
cmake --build tools/simulator/build --config Release
tools/simulator/build/Release/arc_sim.exe out     # build/arc_sim on Linux / macOS
```

## Output

| File | Content |
|---|---|
| `frames/frame-NNN.png` | every frame of the demo session (20 fps), turned into `docs/images/demo.gif` |
| `ignition.png` | five steps of the ignition sequence |
| `modes.png` | online, surge, low power, HUD hidden, offline |
| `palettes.png` | the six colors |
| `closeup.png` | the reactor alone at 320 x 320 |

## How it works

- `fake/Arduino.h` and `fake/M5Unified.h` implement only what the sketch uses: a 135 x 240 RGB565 screen,
  buttons with click / hold events, IMU, battery level and a silent speaker.
- Time only advances when the simulator says so, so every run produces exactly the same frames.
- `main.cpp` includes the `.ino`, presses the buttons and tilts the device on a timeline, and draws the screen inside
  an M5StickC Plus body (just the shape).
- The script checks that every state was reached (ignition, surge, low power, HUD hidden, offline) and fails otherwise.
