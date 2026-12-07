#!/usr/bin/env bash
# Builds the simulator and regenerates docs/images. Needs CMake, a C++17 compiler
# and ImageMagick (`magick`) to encode the GIF.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
SIM="$ROOT/tools/simulator"
OUT="$ROOT/docs/images"
WORK="$SIM/build/out"

cmake -S "$SIM" -B "$SIM/build" > /dev/null
cmake --build "$SIM/build" --config Release > /dev/null

EXE="$SIM/build/arc_sim"
[ -f "$SIM/build/Release/arc_sim.exe" ] && EXE="$SIM/build/Release/arc_sim.exe"
rm -rf "$WORK"
mkdir -p "$WORK" "$OUT"
"$EXE" "$WORK"

# One shared 255-color palette for every frame (no flicker), no dithering (smaller file)
# magick expands the quoted wildcard itself (the shell's list is too long on Windows)
(cd "$WORK/frames" && magick -delay 5 -loop 0 'frame-*.png' -filter point -resize 200% +dither +remap -fuzz 3% -layers OptimizeTransparency "$OUT/demo.gif")
for name in ignition modes palettes closeup; do
  magick "$WORK/$name.png" -define png:compression-level=9 "$OUT/$name.png"
done
ls -la "$OUT"
