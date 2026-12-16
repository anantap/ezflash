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
  patch=$ROOT/omega/source/${patch//+/.s+$ROOT/omega/source/}.s
  arm-none-eabi-gcc -marm -mcpu=arm7tdmi -O2 -specs=gba.specs $opt \
    -x assembler-with-cpp -I"$ROOT/omega/source" ${patch//+/ } \
    -x none "$ROOT/sim/ingame/$src.c" -o "$B/$out.elf" </dev/null
  arm-none-eabi-objcopy -O binary "$B/$out.elf" "$ROOT/out/$out.gba"
  gbafix "$ROOT/out/$out.gba" >/dev/null
  echo "$ROOT/out/$out.gba"
done <<'T'
ingame-test main gba_rts_patch
state-test state gba_rts_patch
quick-test state gba_rts_only -DQUICK
resume-test state gba_rts_patch -DIN_ROM
resume-quick state gba_rts_only -DQUICK -DIN_ROM
sound-test state gba_rts_patch -DIN_ROM -DSOUND
sound-quick state gba_rts_only -DQUICK -DIN_ROM -DSOUND
layout-test state gba_rts_patch+gba_rts_only -DBOTH -DIN_ROM
wait-test state gba_rts_patch -DWAIT
wait-quick state gba_rts_only -DQUICK -DWAIT
T
# what GBApatch.c writes into the patch, here into the ROM
poke() { # ROM, symbol
  local a; a=$(arm-none-eabi-nm "$B/$1.elf" | awk -v s="$2" '$3 == s { print $1 }')
  printf '\001' | dd of="$ROOT/out/$1.gba" bs=1 seek=$((16#$a - 16#08000000)) conv=notrunc 2>/dev/null
}
poke resume-test RTS_switch; poke resume-test RTS_resume; poke resume-quick RTS_only_resume
poke sound-test RTS_switch; poke sound-test RTS_resume; poke sound-quick RTS_only_resume
poke layout-test RTS_switch
