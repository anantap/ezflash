#!/usr/bin/env bash
# Builds the kernel and links it with image.bin into ezkernelnew.bin,
# the file the Omega DE installs. Does what Link_kernel_image.exe did:
# kernel padded with zeros to 1 MB, then image.bin (UI pictures and the
# FPGA bitstreams) unchanged at 0x100000.
#   tools/build.sh          → out/ezkernelnew.bin
#   tools/build.sh sim      → out/preview.gba, for emulators (fake SD card)
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
export DEVKITPRO=${DEVKITPRO:-/opt/devkitpro}
export DEVKITARM=${DEVKITARM:-$DEVKITPRO/devkitARM}
export LIBGBA=${LIBGBA:-$DEVKITPRO/libgba}
export PATH=$DEVKITARM/bin:$DEVKITPRO/tools/bin:$PATH
mkdir -p "$ROOT/out"

if [ "${1:-}" = sim ]; then
  [ -f "$ROOT/out/sdcard.bin" ] && [ "$ROOT/out/sdcard.bin" -nt "$ROOT/sim/make-sdcard.py" ] ||
    python3 "$ROOT/sim/make-sdcard.py" "$ROOT/out/sdcard.bin"
  make -s -C "$ROOT/kernel" BUILD=build-sim SIM=1 TARGET=preview
  python3 "$ROOT/sim/pack-preview.py" "$ROOT/kernel/preview.gba" "$ROOT/kernel/image.bin" \
    "$ROOT/out/sdcard.bin" "$ROOT/out/preview.gba"
  exit 0
fi

make -s -C "$ROOT/kernel" TARGET=ezkernelnew
python3 - "$ROOT/kernel/ezkernelnew.gba" "$ROOT/kernel/image.bin" "$ROOT/out/ezkernelnew.bin" <<'PY'
import sys
gba, img, out = sys.argv[1:]
k = bytearray(open(gba, 'rb').read())
i = open(img, 'rb').read()
if len(k) > 0x100000:
    sys.exit(f"kernel is {len(k)} bytes: over 1 MB, it would overwrite image.bin")
# Header as on the official kernels: blank title and game code, maker "01".
k[0xA0:0xB0] = bytes(16)
k[0xB0:0xB2] = b"01"
k[0xBD] = (-(sum(k[0xA0:0xBD]) + 0x19)) & 0xFF
open(out, 'wb').write(bytes(k) + bytes(0x100000 - len(k)) + i)
print(f"out/ezkernelnew.bin: kernel {len(k)//1024} KB of 1024, {0x100000-len(k)} bytes free")
PY
