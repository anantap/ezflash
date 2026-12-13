# New menus for the EZ-FLASH Omega

Forks of EZ-FLASH's official Omega kernels with redesigned menus. Game loading,
saves, save states, patches, the clock and NOR handling are the official code,
unchanged; what is drawn on screen is new.

There are two carts and two kernels, and a kernel only runs on its own cart:

| Cart | Folder | Kernel it started from | Upgrade file | Look |
|---|---|---|---|---|
| **Omega** (original) | `omega/` | k1.10 | `out/ezkernel.bin` | minimal: black, white pills |
| **Omega DE** (Definitive Edition) | `kernel/` | k1.06 | `out/ezkernelnew.bin` | dark navy, box art cards |

To tell them apart, open Settings: the original Omega shows something like
`FW:9 K:1.09` at the top and has four tabs (SD, NOR, Settings, Help); the DE
has an extra LED page.

## Original Omega: the minimal menu

| Stock | New |
|---|---|
| ![stock](docs/omega/stock.png) | ![new](docs/omega/01-sd.png) |

| Game menu | Recently played | A folder, long name scrolling |
|---|---|---|
| ![](docs/omega/03-game-menu.png) | ![](docs/omega/05-recent.png) | ![](docs/omega/08-folder-long-name.png) |

| NOR | Help |
|---|---|
| ![](docs/omega/09-nor.png) | ![](docs/omega/12-help.png) |

- Black screen, big white type in Inter, the selected row in a white pill.
- What the buttons do, in grey pills along the bottom; the clock top right;
  the folder you are in top left.
- An 8 px grid: 8 px margins, 16 px pills, six rows that touch. Text is centred
  in its pill by its full height, so descenders clear the edge.
- Game names without `.gba`, `.gbc`, `.gb` or `.nes`.
- **Recently played** is the first row of the card's top folder (START still opens it too).
- The game menu, recently played, delete and erase questions, loading and help
  are full screens in the same style. Long names scroll inside their pill.
- No box art: the menu doesn't load it, and SELECT no longer switches it on.
- Settings and Cheats keep their stock layout and pixel font for now, in grey and white.
- The button hints are in English whatever the language setting; Chinese menu
  text and Chinese file names still show.

## Omega DE: dark theme with box art

| Stock | New |
|---|---|
| ![stock](docs/de/stock.png) | ![new](docs/de/04-sd-list.png) |

| Box art (SELECT) | Game menu | Recently played (START) | NOR |
|---|---|---|---|
| ![](docs/de/02-sd-art-game.png) | ![](docs/de/05-game-menu.png) | ![](docs/de/07-recent.png) | ![](docs/de/08-nor.png) |

Dark theme, icons per file type, box art as a card beside the list, menus as a
card over the dimmed list. Settings, Help and Cheats keep their stock layout.

## Status: not yet tried on a cart

Both menus run in mGBA on a simulated SD card (the screenshots above). **Neither
has run on real hardware yet.** Before you flash one:

1. Check which cart you have (above), and use only its file.
2. Install it the way EZ-FLASH kernels are installed. Community guides agree
   (I couldn't open EZ-FLASH's own manual from here): put `ezkernel.bin`
   (original Omega) or `ezkernelnew.bin` (DE) in the SD card's root, hold R
   while switching on and keep holding until the "EZ-FLASH UPDATE MODE" screen
   appears, and keep the power on until it restarts. Settings then shows the
   kernel version. Keep the official kernel file to go back the same way.
3. The Omega's own document (`omega/docs/`) puts the bootloader, which runs the
   update mode, in its own part of NOR, apart from the kernel, so a bad kernel
   should not lock you out of it. That is my reading of the memory map, not a
   tested recovery.
4. Firmware: this kernel carries FPGA firmware 9 and only updates carts with an
   older one. A cart already on `FW:9` is left as it is.

The original Omega's upgrade file is the built kernel alone (1.35 MB of the
2 MB its NOR keeps for it). The DE's is the kernel padded to 1 MB followed by
the official `image.bin`, byte for byte, as EZ-FLASH's tool lays it out.

## Building

On Linux (or anywhere with devkitPro's devkitARM):

```
sudo apt-get install gcc-arm-none-eabi libnewlib-arm-none-eabi   # Linux only
tools/setup-toolchain.sh        # devkitARM-compatible tree in /opt/devkitpro
tools/build.sh omega            # → out/ezkernel.bin      (original Omega)
tools/build.sh de               # → out/ezkernelnew.bin   (Omega DE)
```

With devkitPro installed, skip `setup-toolchain.sh` and set `DEVKITPRO`.

## Trying it in an emulator

```
tools/build.sh omega sim        # → out/omega-preview.gba, opens in any mGBA
tools/build.sh de sim           # → out/de-preview.gba
sim/shots.sh omega              # plays sim/tour-omega.txt headless → out/shots/*.png
```

See [sim/README.md](sim/README.md).

## Where things are

- `omega/`, `kernel/`: the two kernels. Each has an `UPSTREAM.md` naming the
  official commit it started from; the git history shows every change since.
- `omega/source/ui/`, `kernel/source/ui/`: each menu's drawing, text, widgets
  and theme (`ui.h`).
- `tools/make-fonts.py`: bakes `assets/fonts/Inter.ttf` into each `ui_fonts.c`.
- `sim/`: the emulator preview and screenshot runner.

## Licences

The kernels are EZ-FLASH's, Apache License 2.0 (`omega/LICENSE`, `kernel/LICENSE`);
changes here are under the same licence. Inter is under the SIL Open Font
License (`assets/fonts/OFL.txt`).
