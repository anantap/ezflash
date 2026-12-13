#!/usr/bin/env bash
# Builds a preview, plays a key script in headless mGBA, saves PNGs at 3x.
#   sim/shots.sh omega|de [script] → out/shots/*.png
#   (default script: sim/tour-omega.txt or sim/tour.txt)
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
CART=${1:?omega or de}
case "$CART" in omega) DEF=$ROOT/sim/tour-omega.txt ;; de) DEF=$ROOT/sim/tour.txt ;; *) exit 2 ;; esac
SCRIPT=${2:-$DEF}
mkdir -p "$ROOT/sim/build" "$ROOT/out/shots"
[ "$ROOT/sim/build/shot" -nt "$ROOT/sim/shot.c" ] || gcc -O2 -o "$ROOT/sim/build/shot" "$ROOT/sim/shot.c" -lmgba
"$ROOT/tools/build.sh" "$CART" sim >"$ROOT/out/build.log" 2>&1 || { tail -20 "$ROOT/out/build.log"; exit 1; }
rm -f "$ROOT"/out/shots/*.png
"$ROOT/sim/build/shot" "$ROOT/out/$CART-preview.gba" "$SCRIPT" "$ROOT/out/shots" | while read -r ppm; do
  convert "$ppm" -scale 300% "${ppm%.ppm}.png" && rm "$ppm"
done
ls "$ROOT"/out/shots
