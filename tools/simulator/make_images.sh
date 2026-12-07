#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
exe=build/arc_sim
[[ ! -f build/Release/arc_sim.exe ]] || exe=build/Release/arc_sim.exe
"$exe" build/frames
mkdir -p docs/images
magick build/frames/frame-{000,025,050,075,100,125}.ppm +append +dither -colors 256 -unique-colors build/palette.png
magick -delay 4 -loop 0 build/frames/frame-*.ppm +dither -remap build/palette.png -filter point -resize 200% -layers Optimize docs/images/demo.gif
for name in reactor surge quiet; do
    magick "build/frames/$name.ppm" -filter point -resize 300% "docs/images/$name.png"
done
