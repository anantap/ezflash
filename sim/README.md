# Emulator preview

Runs a kernel in mGBA with a fake SD card, to see the menu without flashing
the cart. `tools/build.sh omega sim` (or `de sim`) builds it with `SIM=1`,
which changes only what the kernel reads from the hardware (`source/sim.c`):

- SD sectors come from a FAT32 image packed into the ROM at 8 MB
  (`make-sdcard.py`: folders, ROM files with real headers and sizes, box art,
  a recently-played list). Only non-empty sectors are stored. Writes are dropped.
- The clock starts at 21:41:30; the firmware check is skipped; the NOR list is
  the NOR table in the ROM.
- Settings, the NOR table and the save table sit at their real NOR offsets
  (`pack-preview.py`); on the DE, `image.bin` sits at 1 MB.

Launching a game does nothing useful here: there is no PSRAM.

```
tools/build.sh omega sim   # → out/omega-preview.gba, open it in any mGBA
sim/shots.sh omega         # plays sim/tour-omega.txt headless → out/shots/*.png
sim/shots.sh de            # the DE: sim/tour.txt
```

`shots.sh` needs `libmgba-dev` and ImageMagick (Linux).
