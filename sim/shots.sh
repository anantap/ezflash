#!/usr/bin/env bash
# Builds the preview, plays a script in headless mGBA, saves PNGs at 3x.
#   sim/shots.sh [script] → out/shots/*.png     (default: sim/tour.txt)
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
SCRIPT=${1:-$ROOT/sim/tour.txt}
mkdir -p "$ROOT/sim/build" "$ROOT/out/shots"
[ "$ROOT/sim/build/shot" -nt "$ROOT/sim/shot.c" ] || gcc -O2 -o "$ROOT/sim/build/shot" "$ROOT/sim/shot.c" -lmgba
"$ROOT/tools/build.sh" sim >"$ROOT/out/build.log" 2>&1 || { tail -20 "$ROOT/out/build.log"; exit 1; }
rm -f "$ROOT"/out/shots/*.png
"$ROOT/sim/build/shot" "$ROOT/out/preview.gba" "$SCRIPT" "$ROOT/out/shots" | while read -r ppm; do
  convert "$ppm" -scale 300% "${ppm%.ppm}.png" && rm "$ppm"
done
ls "$ROOT"/out/shots
