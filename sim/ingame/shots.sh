#!/usr/bin/env bash
# Builds the test ROM, plays sim/ingame/script.txt headless → out/shots-ingame/*.png
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
"$ROOT/sim/ingame/build.sh" >/dev/null
mkdir -p "$ROOT/sim/build" "$ROOT/out/shots-ingame"
[ "$ROOT/sim/build/shot" -nt "$ROOT/sim/shot.c" ] || gcc -O2 -o "$ROOT/sim/build/shot" "$ROOT/sim/shot.c" -lmgba
rm -f "$ROOT"/out/shots-ingame/*.png
SHOT_SRAM512=1 "$ROOT/sim/build/shot" "$ROOT/out/ingame-test.gba" "$ROOT/sim/ingame/script.txt" "$ROOT/out/shots-ingame" |
while read -r ppm; do convert "$ppm" -scale 300% "${ppm%.ppm}.png" && rm "$ppm"; done
ls "$ROOT"/out/shots-ingame
