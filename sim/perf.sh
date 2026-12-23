#!/usr/bin/env bash
# How long the launcher takes each frame, in scanlines (228 a frame: under
# 228 is a steady 60 fps). Plays sim/perf-omega.txt on the omega preview.
#   sim/perf.sh
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
export PATH=${DEVKITPRO:-/opt/devkitpro}/devkitARM/bin:$PATH
mkdir -p "$ROOT/sim/build"
[ "$ROOT/sim/build/shot" -nt "$ROOT/sim/shot.c" ] || gcc -O2 -o "$ROOT/sim/build/shot" "$ROOT/sim/shot.c" -lmgba
SDCARD=$ROOT/out/sdcard-big.bin EZ_SIM_BIG=400 "$ROOT/tools/build.sh" omega sim >"$ROOT/out/build.log" 2>&1 || { tail -20 "$ROOT/out/build.log"; exit 1; }
A=$(arm-none-eabi-nm "$ROOT/omega/preview.elf" | awk '$3 == "sim_t" { print $1 }')
P=$(arm-none-eabi-nm "$ROOT/omega/preview.elf" | awk '$3 == "sim_phase" { print $1 }')
L=$(arm-none-eabi-nm "$ROOT/omega/preview.elf" | awk '$3 == "sim_load" { print $1 }')
sed "s/SIM_T/$A/; s/SIM_LOAD/$L/; s/SIM_PHASE/$P/" "$ROOT/sim/perf-omega.txt" > "$ROOT/sim/build/perf.txt"
"$ROOT/sim/build/shot" "$ROOT/out/omega-preview.gba" "$ROOT/sim/build/perf.txt" "$ROOT/sim/build" 2>&1 >/dev/null |
grep peek | python3 -c '
import sys
lines = sys.stdin.read().splitlines()
n, t, m = map(int, lines[0].split(":")[1].split())
print("%-22s %4d reads, %6d lines (%d ms)" % ("400-game folder", n, m, m * 734 // 10000))
v = list(map(int, lines[-2].split(":")[1].split()))
ph = list(map(int, lines[-1].split(":")[1].split()))
print("%-22s %s" % ("VBlank came during", " ".join("%s %d" % (n, ph[k]) for k, n in [(1, "vblank work"), (2, "keys"), (3, "drawing rows"), (4, "reading")] if ph[k]) or "nothing"))
what = {1: "list moving", 2: "screen slide", 3: "still", 4: "Home moving"}
print("%-22s %4d (%d while reading, %d not; %d while anything moves or fades, %d at rest)" % ("frames missed", v[0], v[1], v[2], v[24], v[25]))
print("%-22s %4d, longest %d lines; opening one %d" % ("folder entries read", v[15], v[17], v[16]))
print("%-22s %4d, %d lines on average, longest %d" % ("rows drawn", v[18], v[19] // max(v[18], 1), v[20]))
print("%-22s %d lines on average, longest %d" % ("VBlank work", v[22] // max(v[21], 1), v[23]))
for p in range(1, 5):
    n, t, m = v[3 * p:3 * p + 3]
    if n: print("%-22s %4d frames, %3d lines of work on average, %3d at most (of 228)" % (what[p], n, t // n, m))'
