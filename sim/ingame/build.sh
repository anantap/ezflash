#!/usr/bin/env bash
# Builds the in-game menu's test ROMs → out/ingame-test.gba, out/state-test.gba, out/quick-test.gba
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
DKP=${DEVKITPRO:-/opt/devkitpro}; export PATH=$DKP/devkitARM/bin:$DKP/tools/bin:$PATH
B=$ROOT/sim/build/ingame; mkdir -p "$B" "$ROOT/out"
# ARM code: the menu returns with ldmfd {..., pc}, which on the GBA's CPU
# can't switch back to Thumb
# test ROM, its C file, the patch it carries, options
while read -r out src patch opt; do
  arm-none-eabi-gcc -marm -mcpu=arm7tdmi -O2 -specs=gba.specs $opt \
    -x assembler-with-cpp -I"$ROOT/omega/source" "$ROOT/omega/source/$patch.s" \
    -x none "$ROOT/sim/ingame/$src.c" -o "$B/$out.elf" </dev/null
  arm-none-eabi-objcopy -O binary "$B/$out.elf" "$ROOT/out/$out.gba"
  gbafix "$ROOT/out/$out.gba" >/dev/null
  echo "$ROOT/out/$out.gba"
done <<'T'
ingame-test main gba_rts_patch
state-test state gba_rts_patch
quick-test state gba_rts_only -DQUICK
T
