# New menus for the EZ-FLASH Omega

Forks of EZ-FLASH's official Omega kernels with redesigned menus. Game loading,
saves, save states, patches, the clock and NOR handling are the official code,
unchanged; what is drawn on screen is new.

There are two carts and two kernels, and a kernel only runs on its own cart:

| Cart | Folder | Kernel it started from | Upgrade file | Look |
|---|---|---|---|---|
| **Omega** (original) | `omega/` | k1.10 | `out/ezkernel.bin` | two-screen launcher, after Ukur |
| **Omega DE** (Definitive Edition) | `kernel/` | k1.06 | `out/ezkernelnew.bin` | dark navy, box art cards |

To tell them apart, open Settings: the original Omega shows something like
`FW:9 K:1.09` at the top and has four tabs (SD, NOR, Settings, Help); the DE
has an extra LED page.

## Original Omega: the launcher

| Stock | New: Home |
|---|---|
| ![stock](docs/omega/stock.png) | ![new](docs/omega/01-home.png) |

| Opening a list | Recently played, with its art | All games, with its art |
|---|---|---|
| ![](docs/omega/02-slide.png) | ![](docs/omega/03-recent.png) | ![](docs/omega/04-all-games.png) |

| All games: a folder and its subfolder | Favourites | Settings |
|---|---|---|
| ![](docs/omega/05-folder.png) | ![](docs/omega/06-favourites.png) | ![](docs/omega/07-settings.png) |

| Settings, In game | A long folder name | Nothing played yet | 400 games |
|---|---|---|---|
| ![](docs/omega/08-settings-in-game.png) | ![](docs/omega/09-long-folder.png) | ![](docs/omega/10-nothing-played.png) | ![](docs/omega/11-big-folder.png) |

| Loading, with add-ons |
|---|
| ![](docs/omega/13-loading.png) |

Laid out like the PSP launcher ([psp-launcher](https://github.com/anantap/psp-launcher)),
in the look of [Ukur](https://github.com/anantap/ukur): black, Geist type, no
icons. Two screens side by side. **Home** is on the left, its names big and
against its right edge: Continue, Recently played, Favourites, All games,
Settings. The **list** Home opens is on the right, its names against its left
edge. Opening a list slides the view across, and the two tick scales pass each
other at the seam like two halves of one ruler: a 4 px tick at each item, a
2 px one every 4 px between, violet for a favourite.

The chosen row stays in the middle of the screen and the list moves behind it,
with an 8 px white line on the scale (violet on a favourite) and Ukur's violet
square beside the name. Rows are 24 px apart. The list's title is big and
white over its first row, and goes up with it. All games is every game on the
card in one list, each folder's games under its name in big grey type.
Names fade out at the top and bottom
edges. A game's name is cut where its art begins, fading out.

**Box art** comes from the IMGS pack, the thumbnails the stock kernel shows
(see Installing). A game's art fills the half of the screen away from the
names, at twice its size, fading to black towards them: on the right in a
list, on the left for Continue. It goes as soon as anything moves and comes
back about half a second after a press. Starting a game fades the
screen to black, art and all, then the loading screen comes. GBA games only:
the art is found by the game code in the ROM's header, which GB, GBC and NES
games don't have. A game with no picture leaves the half black.

| Button | Does |
|---|---|
| Up / down | Move; hold to glide |
| A or right | Open, or play with the add-ons switched on in Settings |
| B or left | Back to Home |
| L / R | Back / on to the next folder in All games, the next first letter in the other lists, a section in Settings |
| L + SELECT | Add or take out a favourite |
| SELECT | Resume the game from its save state |
| SELECT + A | Play once without any add-ons |
| START | Settings; in Settings, save (B leaves without saving) |
| L + START | Delete the game (asks first) |
| L + A | Multiboot, as in the stock kernel |

- **Continue** is chosen when the cart switches on (and after **Quit to
  menu** in a game, which restarts the kernel). A plays the game played last,
  from its save state when it has one. It isn't there until a game has been
  played.
- **All games** is every game on the card in one list: the games in the
  card's root first, then each folder's under its name, folders in name order
  and a subfolder's right after its folder ("Homebrew / Jam entries"). A
  folder with no games doesn't show. Nothing opens or closes: L and R jump
  to the next or the folder before (or the top of this one). The kernel's own
  folders (SAVER, IMGS, RTS) are left out. Up to 1,024 games and 254 folders,
  as long as their names fit the kernel's file buffer (about 53 KB, 51
  letters a name on average for 1,024); past that the rest are left out.
- **Favourites** are full paths, one a line, in `/Favourites.txt` on the
  card, apart from the saves. A favourite whose file has gone is skipped. The
  file is only written once the menu has run 12 s (a save state saved just
  before Quit to menu could still be copying to the card), or as it leaves to
  start a game.
- **SELECT** resumes: the game starts as always, and once its sound timer
  runs (5 seconds at most) the in-game menu's code loads the state, once. GBA
  games only, with Save state on. `sim/ingame/state.sh` tests it in mGBA.
- **Settings** is a list in the same layout, the values against the right
  edge (a switch that is on in white): language, clock and date, game clock,
  the in-game add-ons (quit to menu, save state, sleep, patch engine), the
  sleep and menu key combinations, the buttons, and the version. Left and
  right change the setting; START saves ("Saved", then Home).
- The loading screen says which add-ons the game starts with.
- **Not in this menu:** NOR (writing games to the cart's own memory), the
  per-game cheat picker, and choosing a save type by hand. The stock code for
  them is still there; a save type set in a game's `.mde` file still counts.

**How it stays at 60 fps.** The menu runs in the GBA's tile mode, so nothing
is redrawn as it moves. Home and the list are each a background layer: a ring
of rows of tiles (an item takes three of the map's 32 tile rows; ten items
in a row never meet, and the list's title is one of them) that the GBA scrolls
itself. A row is drawn once, when it comes near the screen, into a bitmap in
fast internal RAM, two pixels a byte, then cut into tiles. The white line and
the violet square are sprites; the seam between the screens is a window; the
fades at the edges are the GBA's dimming, changed each scanline from a table
by DMA. Registers, palettes and the map change only in the VBlank. The white
of the chosen row is a palette, so it follows the list as it moves.

The art is four 8-bit affine sprites at twice their size, semi-transparent
over the black backdrop, so the GBA's blending fades it in and out. Once the
choice has stood two frames, the game's code and its thumbnail are read a
piece per frame (`omega/source/art.c`), then turned into the 224 colours a
sprite palette leaves room for: the picture's most used colours (on 4 bits a
channel), averaged, with Floyd–Steinberg dithering for the rest. The fade
towards the names is part of the picture before it is reduced. Every other
colour's nearest of the 224 is found for all 4,096 at once, spreading them
out over the colour cube a channel at a time (about 3 frames). Moving on drops
the read. In the emulator the art starts to show 25 frames (0.4 s) after a
press; on a cart, reading the picture from the SD card adds to that.

A game's code is the one thing that needs its ROM opened, which can take a few
frames in a big folder, so that waits until the list stands still. The last
64 codes are kept, and while you rest on a game the codes of the games above
and below it are read too, so moving one game on opens nothing.

In the emulator, at a real cart's memory timings (`sim/perf.sh`):

| | Work per frame (of 228 scanlines) |
|---|---|
| List gliding | 61 on average, 201 at most |
| Screen slide | 61 on average, 215 at most |
| Drawing a row | 54 on average, 77 at most |
| VBlank work | 9 on average, 37 at most |
| A card with 414 games | read in 1.6 s, a piece per frame; nothing waits for it |

No frame is missed while anything moves or fades, also while the card is
read. Frames are missed only while everything is at rest: opening a ROM to
read its game code can take a few frames in a big folder (FatFs looks the
name up in the folder), as in the stock kernel, which does it on every move.
Nothing moves then, but a button pressed at that moment is answered a few
frames late. Reading the card stops in time for the next frame; leaving All
games before it is read drops the read. The slide is a softer spring than the lists' (about 1/3 s, no overshoot
you can see), kept in 1/4096 px so it settles; the lists keep `rule_spring()`.

### In-game menu

| Menu keys, in a game | Save and continue, counting down | With cheats, Save state off |
|---|---|---|
| ![](docs/omega/20-ingame-menu.png) | ![](docs/omega/21-ingame-saved.png) | ![](docs/omega/22-ingame-cheats.png) |

The menu that opens over a game (the menu keys from Settings) is drawn like
the launcher's lists: a small grey PAUSED, the rows in Geist, a tick
scale on the left, and on the row you're on the white line and the violet
square. Rows are 22 px apart here, so six fit.
Up / down choose (they wrap), A does it. It opens on **Return to game**, so A,
like B, goes back.
**Cheats** only shows when the game has cheats, and A switches it On or Off.

- Rows: Return to game, **Save and continue**, **Save and quit**, Load state,
  Quit to menu, and Cheats.
- **Save and continue** saves, says Saving and counts down from 10, then goes
  back to the game by itself. **Save and quit** does the same, then quits to
  the launcher (where Continue picks it up). Move the square
  off the row while it counts and the menu stays open instead. Until the count
  ends the other rows wait: they use the same memory the cart is copying from.
  The screen goes dark for a moment near the end, while the game's picture is
  saved. With Save state off in Settings the first save row says Off.
- **Wait for Saved before you switch off** (10 seconds with the quick keys, which
  show nothing). The cart copies a state from its SRAM to the SD card by itself
  and can't say when it is done; the countdown is that wait.
- A state saved with the quick keys loads from the menu and the other way
  round: the two keep the registers differently, and the kernel rewrites them
  (`rts_layout.h`) when Settings changed in between.
- **Load state** fades out and says Loading; the game appears once it runs,
  as only it knows where its layers stand; the stock
  menu showed the game's graphics as noise meanwhile. The quick load keys blank
  the screen to the game's background colour.
- **Quit to menu** (the stock kernel's "Reset") ends the game and goes back to
  the browser, on that game: it switches the cart back to the kernel and
  restarts. What the game saved itself is already on the card, in its `.sav`.
- The game fades out, the menu fades in, and back the other way (about an
  eighth of a second each, with the GBA's own brightness fade). The screen
  stays black while the menu keeps and restores the game's picture; the stock
  menu showed the game's graphics as coloured noise meanwhile.
- Its drawing, names and order are new, and so are the two save rows.
  What is saved and loaded, and where, is EZ-FLASH's own code, as before: the menu is hand-written ARM (`omega/source/gba_rts_patch.s`) that the
  kernel copies onto the end of each game. The stock kernel kept 4 KB free there;
  this one keeps what the menu needs (4.2 KB, `PATCH_LENGTH` in `GBApatch.c`).
  The words are prerendered letters in 4 shades (`tools/make-ingame-art.py`),
  and `tools/build.sh` stops past 5 KB, to leave room for cheats.
- It opens when Save state is on together with Quit to menu or Sleep (or with
  cheats). With Quit to menu on and Save state off, the menu keys quit straight
  away. With Save state the only add-on there is no menu, as in the stock
  kernel: one key combination saves and another loads (L + R + SELECT and
  L + R + START unless changed). Settings then calls the two rows under Keys
  Quick save and Quick load instead of Sleep keys and Menu keys.
- Tested in mGBA with stand-in games (`sim/ingame/`): drawing, moving, going
  back, Cheats, and with the Omega's SRAM pages imitated, saving and loading
  (`sim/ingame/state.sh`). Quitting restarts the cart and needs a real one.

The earlier MinUI-style look for this cart is in the git history, up to commit
`c5e03a7`.

## Omega DE: dark theme with box art

| Stock | New |
|---|---|
| ![stock](docs/de/stock.png) | ![new](docs/de/04-sd-list.png) |

| Box art (SELECT) | Game menu | Recently played (START) | NOR |
|---|---|---|---|
| ![](docs/de/02-sd-art-game.png) | ![](docs/de/05-game-menu.png) | ![](docs/de/07-recent.png) | ![](docs/de/08-nor.png) |

Dark theme, icons per file type, box art as a card beside the list, menus as a
card over the dimmed list. Settings, Help and Cheats keep their stock layout.

## Installing

**Original Omega:** download [ezkernel.bin](https://github.com/anantap/ezflash/releases/latest/download/ezkernel.bin)
(all versions are under [Releases](https://github.com/anantap/ezflash/releases)). It runs on a real cart.
**Omega DE:** only tried in mGBA on a simulated SD card, **not on real hardware
yet**; build it as below.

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
5. Box art (original Omega): put EZ-FLASH's thumbnail pack, the `IMGS` folder
   the stock kernel uses, in the card's root, so that a game's picture is at
   `/IMGS/A/X/AXVE.bmp` (its 4-letter game code, the first two letters as
   folders; 120 x 80, GBA colours after a 54-byte header). Without it the
   launcher works the same, with no art.

The original Omega's upgrade file is the built kernel alone (847 KB of the
2 MB its NOR keeps for it; the stock kernel is 1.35 MB). The stock pictures
the new menu never shows (page backgrounds, splash, icons, manuals) are left
out. The DE's is the kernel padded to 1 MB followed by
the official `image.bin`, byte for byte, as EZ-FLASH's tool lays it out.

## Building

On Linux (or anywhere with devkitPro's devkitARM):

```
sudo apt-get install gcc-arm-none-eabi libnewlib-arm-none-eabi   # Linux only
tools/setup-toolchain.sh        # devkitARM-compatible tree in /opt/devkitpro
tools/build.sh omega            # → out/ezkernel.bin      (original Omega)
tools/build.sh de               # → out/ezkernelnew.bin   (Omega DE)
```

With devkitPro installed, skip `setup-toolchain.sh` and set `DEVKITPRO`. On a
Mac without it, unpack Arm's arm-none-eabi toolchain and run
`ARM_TOOLCHAIN=<its folder> tools/setup-toolchain.sh ~/opt/devkitpro`, then
build with `DEVKITPRO=~/opt/devkitpro`.

## Trying it in an emulator

```
tools/build.sh omega sim        # → out/omega-preview.gba, opens in any mGBA
tools/build.sh de sim           # → out/de-preview.gba
sim/shots.sh omega              # plays sim/tour-omega.txt headless → out/shots/*.png
sim/ingame/shots.sh             # the in-game menu over a stand-in game → out/shots-ingame/
```

To try the controls by hand, in a browser: `tools/build.sh omega sim`, then
`node sim/web/serve.mjs` and open http://localhost:8765. It runs the preview
kernel in mGBA (WebAssembly) with the GBA's buttons on screen and on the
keyboard: arrows, X or Enter = A, Z or Backspace = B, A / S = L / R,
Shift = START, Space = SELECT.

See [sim/README.md](sim/README.md).

## Where things are

- `omega/`, `kernel/`: the two kernels. Each has an `UPSTREAM.md` naming the
  official commit it started from; the git history shows every change since.
- `omega/source/ui/`, `kernel/source/ui/`: each menu's drawing, text, widgets
  and theme (`ui.h`).
- `omega/source/gba_rts_patch.s`: the in-game menu; `tools/make-ingame-art.py`
  makes its words (`ingame_menu_art.inc`).
- `tools/make-fonts.py`: bakes Inter (DE) and Geist (Omega) into each `ui_fonts.c`.
- `sim/`: the emulator preview and screenshot runner.

## Licences

The kernels are EZ-FLASH's, Apache License 2.0 (`omega/LICENSE`, `kernel/LICENSE`);
changes here are under the same licence. Inter and Geist are under the SIL Open
Font License (`assets/fonts/OFL.txt`, `assets/fonts/geist/OFL.txt`).
