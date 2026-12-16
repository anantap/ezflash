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

`sim/perf.sh` times the slide rule's redraws in scanlines (228 a frame), from
counters the `SIM=1` build keeps in `browse.c`. `shot`'s `profile` command
records where the instructions and cycles go; `sim/profile.py` sums them by
function.

`shots.sh` needs `libmgba-dev` and ImageMagick (Linux).

## The in-game menu

`sim/ingame/` is a stand-in game: a mode 3 picture that copies the in-game
menu (`omega/source/gba_rts_patch.s`) into EWRAM, as the kernel copies it onto
the end of a game, and opens it. START opens it with save state on and no
cheats; SELECT with save state off and two cheats. A lamp top left shows the
cheat switch the menu left (green on, red off).

```
sim/ingame/build.sh             # → out/ingame-test.gba
sim/ingame/shots.sh             # plays sim/ingame/script.txt → out/shots-ingame/*.png
```

`shot` runs it with `SHOT_BANKS=1`: 16 pages of 64 KB of SRAM, switched as on
the Omega, where the menu keeps the game's screen and save states.

`sim/ingame/state.sh` tests saving and loading for real, with a second stand-in
game (`state.c`) that counts frames: save and stay, return, load, save twice.
After each the picture must be the same as in a run that never opened the menu.
It does the same for the quick save and quick load keys (`gba_rts_only.s`).
It also resumes across a restart, and records the sound of a game with music
(`shot`'s `wav`) to check that loading makes no noise.
Quit to menu restarts the cart and isn't tested here.
