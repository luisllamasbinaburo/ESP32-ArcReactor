# ESP32-ArcReactor

A luminous, procedural arc reactor for the M5StickC Plus: copper windings, machined titanium, and a breathing blue-white core.

<p align="center"><img src="docs/images/demo.gif" width="270" alt="Animated arc reactor with ten copper coils and circulating cyan light"></p>

![ESP32](https://img.shields.io/badge/platform-ESP32-blue)
![Arduino](https://img.shields.io/badge/framework-Arduino-00979D)
![M5Unified](https://img.shields.io/badge/display-M5Unified-orange)
![Apache 2.0](https://img.shields.io/badge/license-Apache--2.0-blue)

The reactor is drawn from geometry and light. There are no stored animation frames,
video clips, downloaded textures, or network dependencies. The desktop preview runs
the same sketch and renderer as the ESP32.

## Features

- Ten ribbed copper coils, radial bridges, recessed raceways, and slotted fasteners.
- A blue-white core with subtle moving interference, soft bloom, and a luminous rim.
- Counter-rotating energy sweeps and a gentle, continuous breathing cycle.
- A smooth 1.8-second power surge and a quiet mode with quarter-speed motion.
- A compact instrument display with a moving field indicator.
- Geometry cached at startup; no allocations or per-pixel trigonometry during rendering.
- Arduino-independent C++ renderer and a deterministic desktop simulator.

<p align="center">
  <img src="docs/images/reactor.png" width="180" alt="Normal reactor">
  <img src="docs/images/surge.png" width="180" alt="Peak power surge">
  <img src="docs/images/quiet.png" width="180" alt="Quiet field mode">
</p>

## How it works

At startup, each pixel in the square reactor area receives a cached polar coordinate,
an RGB565 material color, and emission and bloom masks. Radial bands define the
housing, two light raceways, the windings, and the core. Ten angular sectors form
the ribbed copper coils and the titanium bridges. A fixed upper-left light gives
the bezel its bevels and the metal its depth.

Each frame combines those materials with periodic light. The inner and outer
raceways carry broad, opposing energy sweeps. A smaller angular wave modulates
the core and bloom. All normal motion shares a six-second period, so the demo
loops continuously. Quiet mode changes phase speed without resetting the image.

Button A adds a sine-squared brightness envelope. Its slope is zero at both ends;
presses during an active surge are ignored so the brightness does not jump.
The finished frame is RGB565. M5GFX scales it uniformly to the display and sends it
in one image transfer, avoiding intermediate drawing on the panel.

## Hardware

| Device | Status |
|---|---|
| M5StickC Plus | Compiles with ESP32 core 4.0.0; not tested on physical hardware |

No additional wiring is required. The sketch uses only the display and buttons.
The composition is rendered at 135 x 240 in portrait orientation. It reads the
actual display dimensions and preserves the aspect ratio when scaling.
Other M5Unified devices are not claimed as verified targets.

## Controls

| Input | Action |
|---|---|
| Button A | Trigger a 1.8-second power surge |
| Button B | Toggle normal / quiet motion |
| Reset | Return to normal motion |

## Getting started

1. In Arduino IDE, open **File → Preferences** and add
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
   to **Additional boards manager URLs**.
2. Install **esp32 by Espressif Systems** in Boards Manager. The local verification
   environment uses core **4.0.0**.
3. Install **M5Unified 0.3.1** and **M5GFX 0.3.1** in Library Manager.
4. Open [ArcReactor/ArcReactor.ino](ArcReactor/ArcReactor.ino).
5. Select **Tools → Board → esp32 → M5StickCPlus**, choose the device port, and upload.

With Arduino CLI, from the repository root:

```sh
arduino-cli compile -b esp32:esp32:m5stack_stickc_plus ArcReactor
```

The target frame interval is 33 ms. Actual frame rate has not been measured on
hardware and depends on rendering and display transfer time. The desktop GIF
is sampled at 25 fps; it is a simulation, not a recording of a physical device.

## Configuration

Edit [Config.h](ArcReactor/Config.h):

| Constant | Default | Meaning |
|---|---|---|
| `RenderWidth` | `135` | Framebuffer width |
| `RenderHeight` | `240` | Framebuffer height |
| `FrameIntervalMs` | `33` | Minimum time between frames |
| `Brightness` | `180` | Display backlight, 0–255 |

The renderer accepts dimensions from 64 to 320 and returns `false` on allocation
failure. The default framebuffer uses 64,800 bytes; the cached 135 x 135 map uses
145,800 bytes. Larger maps need substantially more RAM. Keep the defaults on a
StickC Plus. The sketch shows an error if its geometry allocation fails.

To integrate with another display, call `begin(width, height)`, then
`render(buffer, pixelCount, millis())`. The buffer must hold `width * height`
native-endian RGB565 pixels. `render()` rejects null or undersized destinations.
For M5GFX, the sketch enables `setSwapBytes(true)` before transferring the image.
The renderer owns its cache; the caller owns the framebuffer.

## Simulator and checks

On Windows, with CMake, Visual Studio C++ tools, and ImageMagick installed:

```powershell
.\tools\simulator\make_images.ps1
```

This builds the renderer, runs its contract checks, executes the actual sketch
with scripted buttons, and regenerates all images in this README.
See [the simulator guide](tools/simulator/README.md) for individual commands and
the shell script. Renderer checks cover invalid inputs, buffer bounds, animation
changes, six-second periodicity, and different display sizes.

## Project structure

```text
ArcReactor/          Arduino sketch, configuration, and portable renderer
tools/simulator/    Host display adapter, frame capture, and image scripts
tests/              Renderer contract checks
docs/images/        Generated GIF and PNG previews
```

## License

Copyright 2026 Luis Llamas. Licensed under [Apache-2.0](LICENSE).

Made by [Luis Llamas](https://www.luisllamas.es).
