#!/usr/bin/env python3
"""Lays out the emulator preview ROM like the Omega's NOR in kernel mode:
kernel at 0 (on the DE, image.bin at 1 MB after it), the NOR and settings
tables at their real offsets, and the sparse SD image at 8 MB (where the
kernel's sim.c reads it).
    sim/pack-preview.py kernel.gba image.bin|- sdcard.bin out.gba
"""
import struct, sys

kernel, image, sd, out = sys.argv[1:]
rom = bytearray(b"\xff" * 0x800000)
k = open(kernel, "rb").read()
if image == "-":                         # the original Omega: pictures are in the kernel
    assert len(k) <= 0x7A0000, "kernel runs into the NOR table"
    rom[0:len(k)] = k
else:                                    # the DE: kernel padded to 1 MB, then image.bin
    assert len(k) <= 0x100000, "kernel over 1 MB"
    rom[0:len(k)] = k
    rom[len(k):0x100000] = bytes(0x100000 - len(k))
    i = open(image, "rb").read()
    rom[0x100000:0x100000 + len(i)] = i

# Settings (u16 each): English, box art on; the rest erased, so defaults.
SET = 0x7B0000
def setting(n, v): rom[SET + n * 2:SET + n * 2 + 2] = struct.pack("<H", v)
setting(0, 0xE1E1)   # language: English
setting(12, 1)       # show box art

# Games already written to NOR (FM_NOR_FS, 0x84 bytes each).
NOR = 0x7A0000
games = [("Kitsune Moon Quest.gba", 32, "KITSUNEMOON"), ("Harbor Town Story.gba", 16, "HARBORTOWN"),
         ("Beetle Kart Advance.gba", 8, "BEETLEKART")]
rompage = 0
for n, (name, mb, title) in enumerate(games):
    e = bytearray(0x84)
    e[0:len(name)] = name.encode()
    struct.pack_into("<HHHHI", e, 100, rompage, 0, 0, 0, mb << 20)
    e[0x74:0x74 + len(title)] = title.encode()
    rom[NOR + n * 0x84:NOR + (n + 1) * 0x84] = e
    rompage += mb * 8
rom[NOR + len(games) * 0x84:NOR + len(games) * 0x84 + 0x84] = bytes(0x84)

rom += open(sd, "rb").read()
open(out, "wb").write(rom)
print(f"{out}: {len(rom) // 1024} KB")
