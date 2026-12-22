# New menus for the EZ-FLASH Omega

Forks of EZ-FLASH's official Omega kernels with redesigned menus. Game loading,
saves, save states, patches, the clock and NOR handling are the official code,
unchanged; what is drawn on screen is new.

There are two carts and two kernels, and a kernel only runs on its own cart:

| Cart | Folder | Kernel it started from | Upgrade file | Look |
|---|---|---|---|---|
| **Omega** (original) | `omega/` | k1.10 | `out/ezkernel.bin` | slide rule, after Ukur |
| **Omega DE** (Definitive Edition) | `kernel/` | k1.06 | `out/ezkernelnew.bin` | dark navy, box art cards |

To tell them apart, open Settings: the original Omega shows something like
`FW:9 K:1.09` at the top and has four tabs (SD, NOR, Settings, Help); the DE
has an extra LED page.

## Original Omega: the slide rule

| Stock | New |
|---|---|
| ![stock](docs/omega/stock.png) | ![new](docs/omega/02-games.png) |

| Inside a folder | Recently played | Settings |
|---|---|---|
| ![](docs/omega/05-in-homebrew.png) | ![](docs/omega/08-recent.png) | ![](docs/omega/10-settings.png) |

| Settings, In game | Loading, with add-ons |
|---|---|
| ![](docs/omega/11-settings-in-game.png) | ![](docs/omega/13-loading.png) |

After the slide rule in [Ukur](https://github.com/anantap/ukur): folders on the
top scale, that folder's games on the bottom one, a white line where you are,
and Ukur's blue square marking which scale moves. Black, Geist type, no icons.

| Button | Does |
|---|---|
| Up / down | Folders or games |
| Left / right | Slide; hold to go faster |
| L / R | Back / on to the next first letter |
| A | Open the folder, or play with the add-ons switched on in Settings |
| SELECT | Resume the game from its save state |
| SELECT + A | Play once without any add-ons |
| B | Back to the folders, then up a folder |
| START | Settings: A or START on **Save** keeps changes, B leaves without them |
| L + START | Delete the game (asks first) |
| L + A | Multiboot, as in the stock kernel |

- **Recently played** is the first folder; a folder's own games show under its
  name, its subfolders beside it.
- In Recently played a game's folder stands over its name ("Zelda" over "The
  Minish Cap") when it adds something: not a folder that only
  sorts ("Fighting", "NES", "Mario & Wario"), nor one the name already mentions
  ("Spider-Man", "Spider-Man 2"). A name with a " - " takes two lines there. A name too wide for one line (200 px) goes over two: at its " - ", or
  else at the space nearest the middle.
- It opens on Recently played, on the game played last, so A carries on with it
  (also after **Quit to menu** in a game, which restarts the kernel).
- **Start screen:** switching on, when the game played last has a save
  state, shows its name first: A continues it from that state (as SELECT does),
  B goes to the browser, on that game. It doesn't show after **Quit to menu**:
  that writes a mark into work RAM (`QUIT_MARK` in `ezkernel.h`) just before
  it restarts the GBA, which switching off loses. It brings back the last save
  state, not the moment of switching off: a GBA gets no warning of that.

  ![](docs/omega/23-start.png)
- The bottom line says what START does, and SELECT when the game on the line
  has a save state. The clock is gone; it is still set in Settings, for games
  that use it.
- **SELECT** resumes: the game starts as always, and once its sound timer runs
  (5 seconds at most) the in-game menu's code loads the state, once. A state
  doesn't hold how that timer is set, so loading at power-on would cost the
  sound. GBA games only, with Save state on. Resuming only reads the state: a
  write to the cart's SRAM would make it copy the state to the SD card again
  while the game reads it. `sim/ingame/state.sh` tests it in mGBA.
- Settings is one list, after Ukur's Setup screen: language, clock and date,
  game clock, the in-game add-ons (quit to menu, save state, sleep, patch engine), the
  sleep and menu key combinations, the buttons, and the version.
  The blue square marks the setting you're on; L and R jump a section back or on.
- The loading screen says which add-ons the game starts with.
- **Not in this menu:** NOR (writing games to the cart's own memory), the
  per-game cheat picker, and choosing a save type by hand. The stock code for
  them is still there; a save type set in a game's `.mde` file still counts.
- Each frame of sliding is drawn a few rows at a time in the GBA's fast
  internal RAM and copied to the screen, top to bottom ahead of the LCD, so
  nothing tears. The text code runs from that RAM too. In the emulator, at a
  real cart's memory timings, a frame of sliding takes at most 186 of the 228
  scanlines a frame has (games; folders 123), so it stays at 60 fps. Each
  frame starts as soon as the LCD has passed the scales, so it is drawn before
  the LCD comes by again. Moving between the scales redraws only the blue squares. Presses are caught in the
  VBlank interrupt, so a slower frame can't drop one. `sim/perf.sh` measures it.
- Sliding eases on a spring (a soft start, no snap at the end), and holding
  left or right glides at a speed that builds up instead of stepping in beats.
- A folder's games are read a piece per frame and sorted as they come, so a
  big folder never freezes the menu, and moving on drops the read. The stock
  bubble sort took 7 s on a 400-game folder in the emulator; it now loads in
  about 1 s, and the games fade in. Settings and the loading screen fade
  through black, by the GBA's own dimming.
- `tools/build.sh omega perf` makes a test kernel (`out/perf/ezkernel.bin`)
  that shows its slowest frame of sliding and its slowest folder load at the
  bottom of the screen, to check a real cart keeps up.

### In-game menu

| Menu keys, in a game | Save and continue | With cheats, Save state off |
|---|---|---|
| ![](docs/omega/20-ingame-menu.png) | ![](docs/omega/21-ingame-saved.png) | ![](docs/omega/22-ingame-cheats.png) |

The menu that opens over a game (the menu keys from Settings) is drawn in the
same style: "Paused", the rows in Geist, the blue square on the row you're on.
Up / down choose (they wrap), A does it. It opens on **Return to game**, so A,
like B, goes back.
**Cheats** only shows when the game has cheats, and A switches it On or Off.

- Rows: Return to game, **Save and continue**, **Save and quit**, Load state,
  Quit to menu, and Cheats.
- **Save and continue** saves, says Saving and counts down from 10, then goes
  back to the game by itself. **Save and quit** does the same, then quits to
  the browser (so the start screen can continue from there). Move the square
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
  this one keeps what the menu needs (4.1 KB, `PATCH_LENGTH` in `GBApatch.c`).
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

The original Omega's upgrade file is the built kernel alone (827 KB of the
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
