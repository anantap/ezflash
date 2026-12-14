#!/usr/bin/env bash
# How long the slide rule takes to redraw, in scanlines (228 a frame: under
# 228 is a steady 60 fps). Plays sim/perf-omega.txt on the omega preview.
#   sim/perf.sh
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
export PATH=${DEVKITPRO:-/opt/devkitpro}/devkitARM/bin:$PATH
mkdir -p "$ROOT/sim/build"
[ "$ROOT/sim/build/shot" -nt "$ROOT/sim/shot.c" ] || gcc -O2 -o "$ROOT/sim/build/shot" "$ROOT/sim/shot.c" -lmgba
SDCARD=$ROOT/out/sdcard-big.bin EZ_SIM_BIG=400 "$ROOT/tools/build.sh" omega sim >"$ROOT/out/build.log" 2>&1 || { tail -20 "$ROOT/out/build.log"; exit 1; }
A=$(arm-none-eabi-nm "$ROOT/omega/preview.elf" | awk '$3 == "sim_t" { print $1 }')
L=$(arm-none-eabi-nm "$ROOT/omega/preview.elf" | awk '$3 == "sim_load" { print $1 }')
sed "s/SIM_T/$A/; s/SIM_LOAD/$L/" "$ROOT/sim/perf-omega.txt" > "$ROOT/sim/build/perf.txt"
"$ROOT/sim/build/shot" "$ROOT/out/omega-preview.gba" "$ROOT/sim/build/perf.txt" "$ROOT/sim/build" 2>&1 >/dev/null |
grep peek | python3 -c '
import sys
lines = sys.stdin.read().splitlines()
n, t, m = map(int, lines[0].split(":")[1].split())
print("%-22s %4d reads, %6d lines at most (%d ms)" % ("400-game folder", n, m, m * 734 // 10000))
v = list(map(int, lines[-1].split(":")[1].split()))
what = {1: "folders", 2: "games", 3: "both halves", 4: "blue square"}
for p in range(1, 8):
    n, t, m = v[3 * p:3 * p + 3]
    if n: print("%-22s %4d redraws, %3d lines on average, %3d at most" % (what.get(p, "folders or games + square"), n, t // n, m))'
