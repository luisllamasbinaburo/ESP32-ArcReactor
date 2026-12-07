# Desktop simulator

The simulator compiles `ArcReactor.ino` and the real `Reactor.cpp`. A minimal
M5Unified adapter supplies a 135 x 240 RGB565 framebuffer, a deterministic clock,
and scripted button edges. It does not contain a second animation implementation.

Requirements: CMake 3.16+, a C++17 compiler, and ImageMagick 7 for encoding images.
On Windows, install Visual Studio's Desktop development with C++ workload.

From the repository root:

```powershell
.\tools\simulator\make_images.ps1
```

On Linux/macOS, with a C++17 toolchain and ImageMagick:

```sh
bash tools/simulator/make_images.sh
```

Only Windows/MSVC has been verified locally. To build without ImageMagick:

```sh
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Run `build/Release/arc_sim.exe build/frames` on Windows, or
`build/arc_sim build/frames` with a single-configuration generator.
The executable creates 150 numbered PPM frames sampled at 25 fps, plus
`reactor.ppm`, `surge.ppm`, and `quiet.ppm`. It checks that both sketch buttons,
the display transfer, and RGB565 byte-swap configuration are exercised.

The image scripts generate a six-second looping `demo.gif` at 2x nearest-neighbor
scale and three PNG captures at 3x scale. All four files go to `docs/images`.
The GIF uses a shared 256-color palette without dithering, so quantization does
not introduce temporal color flicker.
The GIF shows normal operation; surge and quiet mode are separate still captures.
Frame timing in this host adapter is synthetic. It does not measure SPI transfer
speed, battery life, or ESP32 frame rate.
