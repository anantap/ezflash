#!/usr/bin/env bash
# Builds a kernel upgrade file, or an emulator preview of it.
#   tools/build.sh omega        → out/ezkernel.bin      (original Omega)
#   tools/build.sh de           → out/ezkernelnew.bin   (Omega Definitive Edition)
#   tools/build.sh omega sim    → out/omega-preview.gba (emulators, fake SD card)
#   tools/build.sh de sim       → out/de-preview.gba
#   tools/build.sh omega perf   → out/perf/ezkernel.bin (shows its own timing at the bottom)
# On the DE the upgrade file is the kernel padded with zeros to 1 MB, then
# image.bin (UI pictures and the FPGA bitstreams) unchanged at 0x100000, as
# EZ-FLASH's Link_kernel_image.exe makes it. On the original Omega it is the
# kernel alone.
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
export DEVKITPRO=${DEVKITPRO:-/opt/devkitpro}
export DEVKITARM=${DEVKITARM:-$DEVKITPRO/devkitARM}
export LIBGBA=${LIBGBA:-$DEVKITPRO/libgba}
export PATH=$DEVKITARM/bin:$DEVKITPRO/tools/bin:$PATH
mkdir -p "$ROOT/out"

usage() { sed -n '3,7p' "$0" | sed 's/^# //'; exit 2; }
case "${1:-}" in
  omega) DIR=$ROOT/omega  TARGET=ezkernel    IMAGE=- ;;
  de)    DIR=$ROOT/kernel TARGET=ezkernelnew IMAGE=$ROOT/kernel/image.bin ;;
  *) usage ;;
esac
CART=$1

# EWRAM is 256 KB at 0x02000000 and the linker doesn't stop at its end:
# anything past it wraps around onto the kernel's own buffers.
check_ewram() {
  local end
  end=$(arm-none-eabi-nm "$1" | awk '$3 == "__end__" { print $1 }')
  [ $((16#$end)) -le $((0x$2)) ] && return
  echo "$1: EWRAM ends at 0x$end, past 0x$2" >&2; exit 1
}
# The stock DE kernel already ends at 0x02040268: the last 616 bytes of its
# 24 KB cheat buffer (pCHEAT) wrap onto the start of EWRAM. That is EZ-FLASH's
# own layout, left as shipped; the check only stops it from growing.
# The in-game menu (gba_rts_patch.s) is copied onto the end of each game, in
# the room GBApatch.c keeps there for it (PATCH_LENGTH, worked out from its size).
check_patch() {
  local a b
  a=$(arm-none-eabi-nm "$1" | awk '$3 == "RTS_ReplaceIRQ_start" { print $1 }')
  b=$(arm-none-eabi-nm "$1" | awk '$3 == "no_CHEAT_end" { print $1 }')
  # GBApatch.c keeps room for it as built; past 5 KB the 8 KB kept with cheats
  # would leave less than 3 KB for them
  [ $((16#$b - 16#$a)) -le $((0x1400)) ] && return
  echo "$1: in-game menu is $((16#$b - 16#$a)) bytes, over 5120" >&2; exit 1
}
case "$CART" in omega) EWRAM_END=02040000 ;; de) EWRAM_END=02040268 ;; esac

if [ "${2:-}" = sim ]; then
  SD=${SDCARD:-$ROOT/out/sdcard.bin}          # sim/perf.sh passes its own, with a big folder
  [ -f "$SD" ] && [ "$SD" -nt "$ROOT/sim/make-sdcard.py" ] || python3 "$ROOT/sim/make-sdcard.py" "$SD"
  make -s -C "$DIR" BUILD=build-sim SIM=1 TARGET=preview
  check_ewram "$DIR/preview.elf" $EWRAM_END
  check_patch "$DIR/preview.elf"
  python3 "$ROOT/sim/pack-preview.py" "$DIR/preview.gba" "$IMAGE" \
    "$SD" "$ROOT/out/$CART-preview.gba"
  exit 0
fi
OUT=$ROOT/out
if [ "${2:-}" = perf ] && [ "$CART" = omega ]; then
  make -s -C "$DIR" BUILD=build-perf PERF=1 TARGET=perf
  TARGET=perf OUT=$ROOT/out/perf; mkdir -p "$OUT"
else
  [ -z "${2:-}" ] || usage
  make -s -C "$DIR" TARGET=$TARGET
fi
check_ewram "$DIR/$TARGET.elf" $EWRAM_END
check_patch "$DIR/$TARGET.elf"
NAME=$TARGET; [ "$TARGET" = perf ] && NAME=ezkernel
python3 - "$DIR/$TARGET.gba" "$IMAGE" "$OUT/$NAME.bin" <<'PY'
import sys
gba, img, out = sys.argv[1:]
k = bytearray(open(gba, 'rb').read())
if img == '-':
    # The original Omega keeps its kernel at 0x40000-0x240000 in NOR: 2 MB at most.
    if len(k) > 0x200000:
        sys.exit(f"kernel is {len(k)} bytes: over the 2 MB the Omega keeps for it")
    open(out, 'wb').write(k)
    print(f"{out}: kernel {len(k)//1024} KB of 2048")
    sys.exit()
i = open(img, 'rb').read()
if len(k) > 0x100000:
    sys.exit(f"kernel is {len(k)} bytes: over 1 MB, it would overwrite image.bin")
# Header as on the official kernels: blank title and game code, maker "01".
k[0xA0:0xB0] = bytes(16)
k[0xB0:0xB2] = b"01"
k[0xBD] = (-(sum(k[0xA0:0xBD]) + 0x19)) & 0xFF
open(out, 'wb').write(bytes(k) + bytes(0x100000 - len(k)) + i)
print(f"{out}: kernel {len(k)//1024} KB of 1024, {0x100000-len(k)} bytes free")
PY
