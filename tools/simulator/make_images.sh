#!/usr/bin/env bash
set -euo pipefail
repo="$(cd "$(dirname "$0")/../.." && pwd)"
build="$repo/build/simulator"
captures="$repo/build/captures"
images="$repo/docs/images"
cmake -S "$repo/tools/simulator" -B "$build" -DCMAKE_BUILD_TYPE=Release
cmake --build "$build" --config Release
ctest --test-dir "$build" -C Release --output-on-failure
exe="$build/raycaster_sim"
if [[ -f "$build/Release/raycaster_sim.exe" ]]; then exe="$build/Release/raycaster_sim.exe"; fi
mkdir -p "$captures" "$images"
"$exe" "$captures"
for name in textured flat beacons gallery-four; do
    magick "$captures/$name.ppm" "$captures/$name.png"
done
for name in textured flat beacons; do cp "$captures/$name.png" "$images/"; done
magick montage "$captures/textured.png" "$captures/flat.png" "$captures/beacons.png" "$captures/gallery-four.png" \
    -tile 2x2 -geometry +8+8 -background '#0d1117' "$images/gallery.png"
cp "$captures/demo.gif" "$images/"
