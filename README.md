# A new menu for the EZ-FLASH Omega DE

A fork of the official Omega Definitive Edition kernel (k1.06) with a redesigned
menu. Game loading, saves, save states, patches, the clock and NOR handling are
the official code, unchanged; only what is drawn on screen is new.

| Stock | New |
|---|---|
| ![stock](docs/stock.png) | ![new](docs/04-sd-list.png) |

| Box art (SELECT) | Game menu | Recently played (START) | NOR |
|---|---|---|---|
| ![](docs/02-sd-art-game.png) | ![](docs/05-game-menu.png) | ![](docs/07-recent.png) | ![](docs/08-nor.png) |

- Dark theme, anti-aliased Inter text, icons per file type (GBA, GB/GBC, NES, folders).
- Box art as a card beside the list, with the game code and size.
- Menus and questions as a card over the dimmed list; loading screens with progress.
- Long names scroll; sizes in MB; path and position in the footer; clock in the header.
- Settings, Help and Cheats keep their stock layout and font for now, in the new colours.

Screenshots come from the emulator preview below, with a fake SD card.

## Status: not yet tried on a cart

Everything here runs in mGBA on a simulated card. **It has not run on real
hardware yet.** Before you flash it:

1. Check you have the **Omega DE** (Definitive Edition). The original Omega runs
   a different kernel and this file is not for it.
2. Know how to get back to the official kernel. I could not confirm EZ-Flash's
   update or Safe Loader steps from here (their site was unreachable): check
   their manual or site for how a kernel is installed and how the DE's Safe
   Loader recovers from a bad one, and keep the official `ezkernelnew.bin` at hand.

The build keeps the official `image.bin` (UI pictures and the FPGA bitstreams)
byte for byte, and lays out `ezkernelnew.bin` exactly as the official tool
does: built from the unmodified source, it matches the official file in size,
header and image part.

## Building

On Linux (or anywhere with devkitPro's devkitARM):

```
sudo apt-get install gcc-arm-none-eabi libnewlib-arm-none-eabi   # Linux only
tools/setup-toolchain.sh        # devkitARM-compatible tree in /opt/devkitpro
tools/build.sh                  # → out/ezkernelnew.bin
```

With devkitPro installed, skip `setup-toolchain.sh` and set `DEVKITPRO`.

## Trying it in an emulator

```
tools/build.sh sim              # → out/preview.gba, opens in any mGBA
sim/shots.sh                    # plays sim/tour.txt headless → out/shots/*.png
```

See [sim/README.md](sim/README.md).

## Where things are

- `kernel/` — the kernel. `kernel/UPSTREAM.md` names the official commit it
  started from; the git history shows every change since.
- `kernel/source/ui/` — the new menu: drawing, text, widgets, theme (`ui.h`).
- `tools/make-fonts.py` — bakes `assets/fonts/Inter.ttf` into `ui_fonts.c`.
- `sim/` — the emulator preview and screenshot runner.

## Licences

The kernel is EZ-FLASH's, Apache License 2.0 (`kernel/LICENSE`); changes here are
under the same licence. Inter is under the SIL Open Font License (`assets/fonts/OFL.txt`).
