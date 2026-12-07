# ESP32-ArcReactor

A glowing, fully procedural arc reactor for the M5StickC Plus, with an ignition sequence, power surges, six colors and reflections that follow the tilt of the device.

<p align="center">
  <img src="docs/images/demo.gif" width="326" alt="Arc reactor on an M5StickC Plus: ignition, surge, color changes and shutdown">
</p>

<p align="center">
  <img src="https://img.shields.io/badge/platform-ESP32-blue" alt="ESP32">
  <img src="https://img.shields.io/badge/device-M5StickC%20Plus-orange" alt="M5StickC Plus">
  <img src="https://img.shields.io/badge/framework-Arduino-00979D" alt="Arduino">
  <img src="https://img.shields.io/badge/license-Apache--2.0-green" alt="Apache-2.0">
</p>

Ten copper coils, translucent light blocks, a gunmetal ring and a honeycomb core, all drawn from math on a 135 x 240 screen.
There are no images or video frames in the firmware: every pixel is shaded each frame from a cached geometry, a light
direction and the state of the reactor. Clip it to your shirt and press A.

## Features

- **Ignition sequence**: the core strikes like a fluorescent tube, the chamber follows, the ten blocks light up one by one clockwise and the reactor locks in with a pulse.
- **Power surge** with a shockwave that runs across the metal.
- **Shutdown** in reverse, with a flickering core that fades last.
- **Six colors**: cyan, ice, amber, crimson, venom and violet. The HUD follows the color.
- **Tilt lighting**: move the device and the highlights slide over the copper and the bezels.
- **Real battery level** in the HUD; under 15 % the reactor goes into *low power* (dimmer, with brownouts).
- **Sound effects** on the built-in buzzer (rising whine, surge chirp, power-down).
- **Prop mode**: hide the HUD and leave the reactor alone on a black screen.
- Desktop **simulator** that runs the real sketch and generates every image in this README.

<p align="center">
  <img src="docs/images/ignition.png" width="860" alt="Ignition sequence in five steps">
</p>

## How it works

<img src="docs/images/closeup.png" width="240" align="right" alt="The reactor rendered at 320 x 320">

**Geometry, once.** At startup a function describes the reactor seen from the front, ring by ring: core lens with a
honeycomb grille, polished bezel, light chamber with dark vanes, gunmetal ring, ten copper coils with their brackets,
translucent blocks between them and the outer housing. For every pixel it stores the surface color, the surface normal,
how much light it emits, which light group it belongs to and its polar coordinates (3 x 3 samples per pixel, so edges are smooth).
The design is symmetric on both axes, so only one quadrant is stored (68 x 68 cells, ~65 KB) and mirrored.

**Bloom, once.** The emitted light is blurred twice (a tight glow and a wide halo, three box blurs each) and stored per pixel,
so the glow costs nothing at run time.

**Shading, every frame.** Each pixel adds:

- metal lit by a directional light: diffuse plus a Blinn specular highlight from a lookup table. The IMU moves the light;
- reactor light reflected by the metal (copper turns cyan at the edges, like the real thing);
- its own emission, tinted with the palette and pushed towards white in the hottest spots;
- bloom and the surge shockwave.

Overexposed channels spill into the others, so a hot core turns white instead of saturating to flat cyan.

**Light groups.** Core, chamber, each of the ten blocks and the rim have their own level. Ignition, shutdown, surge and
low power only change those twelve numbers; the idle animation (breathing, a sweep around the ring, a counter-rotating
sweep in the chamber and ripples in the core) repeats exactly every 6 seconds.

## Hardware

| Device | Status |
|---|---|
| M5StickC Plus | 🟡 compiles, not tested on hardware yet |

Nothing to wire: it uses the screen, buttons A and B, the IMU, the buzzer and the battery gauge.
The sketch uses [M5Unified](https://github.com/m5stack/M5Unified), so other M5Stack devices should run it (larger screens get the
image scaled), but they have not been compiled or tested.

## Controls

| Input | Action |
|---|---|
| A (click) | Power surge. When the reactor is off: ignition |
| A (hold 0.8 s) | Shutdown |
| B (click) | Next color |
| B (hold 0.8 s) | Show / hide the HUD |
| Tilt | Moves the reflections on the metal |

<p align="center">
  <img src="docs/images/modes.png" width="860" alt="Online, surge, low power, HUD hidden and offline">
</p>

## Getting started

1. Install the [Arduino IDE](https://www.arduino.cc/en/software).
2. In **File → Preferences → Additional boards manager URLs** add
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`.
3. In **Tools → Board → Boards Manager** install **esp32** by Espressif Systems (compiled with **4.0.0**).
4. In **Tools → Manage Libraries** install **M5Unified** (0.3.1 or later). It also installs **M5GFX** (0.3.1 or later).
5. Open `ArcReactor/ArcReactor.ino`.
6. Select **Tools → Board → esp32 → M5StickCPlus**, choose the port and click **Upload**.

With `arduino-cli`, from the repository root:

```sh
arduino-cli compile -b esp32:esp32:m5stack_stickc_plus ArcReactor
arduino-cli upload -b esp32:esp32:m5stack_stickc_plus -p COM5 ArcReactor
```

## Configuration

Everything is in [`ArcReactor/Config.h`](ArcReactor/Config.h):

| Setting | Default | Meaning |
|---|---|---|
| `FrameIntervalMs` | `33` | Minimum time between frames (~30 fps cap) |
| `Brightness` | `200` | Display backlight, 0..255 |
| `StartOnBoot` | `true` | Run the ignition sequence at power-up |
| `ShowHud` | `true` | HUD visible at start |
| `HoldMs` | `800` | Long press time |
| `SoundEnabled` / `SoundVolume` | `true` / `96` | Buzzer effects and volume |
| `TiltLighting` / `TiltGain` | `true` / `2.5` | Reflections follow the IMU, and how much |
| `LowBatteryPercent` | `15` | Below this, and not charging: low power mode |
| `Palettes` | 6 colors | Name and RGB of each color (add your own) |

<p align="center">
  <img src="docs/images/palettes.png" width="860" alt="The six colors">
</p>

The renderer (`Reactor.h/.cpp`) and the HUD (`Hud.h/.cpp`) have no Arduino dependencies: give them an RGB565 buffer
and they work with any display library.

## Simulator

`tools/simulator` compiles the real sketch on a PC against a fake `M5Unified.h` (screen in RAM, scripted buttons, IMU,
battery and a silent buzzer), plays a scripted session and writes the GIF and PNGs above, inside a drawn M5StickC Plus.
Needs CMake, a C++17 compiler and ImageMagick:

```sh
bash tools/simulator/make_images.sh
```

The frame rate in the GIF is simulated time; the frame rate on the device has not been measured yet.
See [tools/simulator/README.md](tools/simulator/README.md).

## Project structure

```text
ArcReactor/
  ArcReactor.ino   setup/loop: buttons, IMU, battery, sound, display
  Config.h         settings and color palettes
  Reactor.h/.cpp   portable renderer and state machine (off, ignition, online, shutdown)
  Hud.h/.cpp       read-out above and below the reactor, with a 3x5 pixel font
tools/simulator/   PC simulator that generates docs/images
docs/images/       GIF and screenshots
```

## License

[Apache-2.0](LICENSE). Made by [Luis Llamas](https://www.luisllamas.es).
