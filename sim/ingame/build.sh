#!/usr/bin/env bash
# Builds the in-game menu test ROM → out/ingame-test.gba
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
export PATH=/opt/devkitpro/devkitARM/bin:/opt/devkitpro/tools/bin:$PATH
B=$ROOT/sim/build/ingame; mkdir -p "$B" "$ROOT/out"
# ARM code: the menu returns with ldmfd {..., pc}, which on the GBA's CPU
# can't switch back to Thumb
arm-none-eabi-gcc -marm -mcpu=arm7tdmi -O2 -specs=gba.specs \
  -x assembler-with-cpp -I"$ROOT/omega/source" "$ROOT/omega/source/gba_rts_patch.s" \
  -x none "$ROOT/sim/ingame/main.c" -o "$B/ingame-test.elf"
arm-none-eabi-objcopy -O binary "$B/ingame-test.elf" "$ROOT/out/ingame-test.gba"
gbafix "$ROOT/out/ingame-test.gba" >/dev/null
echo "$ROOT/out/ingame-test.gba"
