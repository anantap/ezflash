#!/usr/bin/env python3
"""Bakes the in-game menu's words into omega/source/ingame_menu_art.inc.

The in-game menu runs inside the game, from code the kernel copies onto the
end of the ROM, so it can't use the kernel's font routines. It draws a few
fixed words instead, from the letters they need, prerendered here in Geist
Pixel at the kernel menu's size: 2 bits a pixel (lowest bits first), each
letter cut to its box. Geist Pixel is drawn without grey edges, so a pixel is
off or full (0 or 3).

Room is tight: the kernel keeps 0x1000 bytes at the end of a game for the
whole patch (PATCH_LENGTH in GBApatch.c), so the letters are stored once and
each word is a list of (x, letter), placed as Geist places them, kerning kept.

It draws on black, so a pixel needs no blending: cover 1..3 picks one of
3 shades of the text colour from a table, also made here.

  tools/make-ingame-art.py        (needs Pillow)
"""
import os
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FONT = os.path.join(ROOT, "assets/fonts/geist/GeistPixel-Square.ttf")
OUT = os.path.join(ROOT, "omega/source/ingame_menu_art.inc")
SIZE = 0.625 * 1000 / 38   # as the kernel menu's names (ui_font_body): 5/8 of a dot a pixel
SMALL = 0.5 * 1000 / 38    # as its small titles (ui_font_small), tracked 1 px
WORD_H = 16        # rows a word may take: from BASE above the baseline to 4 under it
BASE = 13          # capitals 12 px, round ones a pixel over

WORDS = [
    ("w_paused", "PAUSED"),        # the title, in the small font
    ("w_return", "Return to game"),
    ("w_quit", "Quit to menu"),
    ("w_save", "Save and continue"),
    ("w_savequit", "Save and quit"),
    ("w_load", "Load state"),
    ("w_cheats", "Cheats"),
    ("w_on", "On"),
    ("w_off", "Off"),
    ("w_saved", "Saved"),
    ("w_loading", "Loading"),
]

SMALL_WORDS = {"w_paused"}
COLOURS = [("c_ink", (255, 255, 255)), ("c_mute", (139, 139, 139))]


def bgr15(r, g, b):
    return (r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10)


def glyph(c, font):
    """A letter at pen x 0, baseline BASE: its box, as (dx, dy, w, h, data)."""
    im = Image.new("L", (32, WORD_H + 8), 0)
    d = ImageDraw.Draw(im)
    d.fontmode = "1"
    d.text((8, BASE), c, font=font, fill=255, anchor="ls")
    x0, y0, x1, y1 = im.getbbox()
    assert y1 <= WORD_H, c                    # nothing hangs below the rows kept
    px = im.load()
    out = bytearray()
    for y in range(y0, y1):
        for x in range(x0, x1, 4):
            b = 0
            for k in range(4):
                if x + k < x1:
                    b |= ((px[x + k, y] * 3 + 127) // 255) << (2 * k)
            out.append(b)
    return x0 - 8, y0, x1 - x0, y1 - y0, bytes(out)


def main():
    fonts = {0: ImageFont.truetype(FONT, SIZE), 1: ImageFont.truetype(FONT, SMALL)}
    letters = sorted({(n in SMALL_WORDS, c) for n, t in WORDS for c in t} - {(0, " "), (1, " ")})
    lines = [
        "@ Made by tools/make-ingame-art.py: the in-game menu's words and colours.",
        "@ #included by gba_rts_patch.s.",
        "@ A word: .hword width, then .byte x, letter pairs, ended by 0xFF.",
        "@ A letter (igm_letters + its .hword offset in igm_letter_at): .byte w, h,",
        "@ dx (signed, from the pen), dy (from the top of the line), then 2-bit",
        "@ cover, lowest bits first, rows padded to bytes.",
        "",
        f"@ IGM_BASE = {BASE} (in gba_rts_patch.s): rows above the baseline",
        "",
        "\t.align 1",
    ]
    for name, (r, g, b) in COLOURS:
        shades = [0] + [bgr15(r * k // 3, g * k // 3, b * k // 3) for k in range(1, 4)]
        lines.append(f"{name}:")
        lines.append("\t.hword " + ",".join(f"0x{v:04X}" for v in shades))
    size = 0
    for name, text in WORDS:
        sm = name in SMALL_WORDS
        font, track = fonts[sm], (1 if sm else 0)
        pairs = []
        for i, c in enumerate(text):
            if c != " ":
                pairs += [round(font.getlength(text[:i])) + track * i, letters.index((sm, c))]
        width = round(font.getlength(text)) + track * (len(text) - 1)
        lines.append(f"\t.equ {name}_w, {width}")
        lines.append(f"{name}:\t@ {text}")
        lines.append(f"\t.hword {width}")
        lines.append("\t.byte " + ",".join(map(str, pairs + [255])))
        lines.append("\t.align 1")
        size += 2 + len(pairs) + 1 + 1
    blobs = [glyph(c, fonts[sm]) for sm, c in letters]
    lines.append("igm_letter_at:\t@ " + "".join(c for _, c in letters))
    offs, at = [], 0
    for dx, dy, w, h, data in blobs:
        offs.append(at)
        at += 4 + len(data)
    lines.append("\t.hword " + ",".join(map(str, offs)))
    lines.append("igm_letters:")
    for (_, c), (dx, dy, w, h, data) in zip(letters, blobs):
        lines.append(f"\t.byte {w},{h},{dx},{dy}\t@ {c}")
        for i in range(0, len(data), 16):
            lines.append("\t.byte " + ",".join(f"0x{v:02X}" for v in data[i:i + 16]))
    lines += ["\t.align 2", ""]
    open(OUT, "w").write("\n".join(lines))
    print(f"{OUT}: {size + 2 * len(letters) + at} bytes of words and letters")


main()
