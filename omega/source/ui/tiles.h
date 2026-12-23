// Text drawn into 4-bit tiles, for the menus that run in tile mode (the
// browser): a row of 26 x 2 tiles (208 x 16 px) is drawn at a time into a
// buffer in IWRAM, then copied to its place in VRAM.
//
// A pixel's colour number is its cover: 1..7 on the first ramp of its palette
// (the row's colour), 9..15 on the second (always white, for values that are
// on). Glyphs side by side keep the higher cover.
#ifndef UI_TILES_H
#define UI_TILES_H
#include "ui_gfx.h"

#define TL_COLS   26
#define TL_ROWS   2
#define TL_TILES  (TL_COLS * TL_ROWS)
#define TL_BYTES  (TL_TILES * 32)
#define TL_W      (TL_COLS * 8)
#define TL_BASE   12                  // baseline of a name in its 16 px row

void tl_clear(void);
// Draws s on baseline base (in the row), from x, cut at x1 (exclusive).
// ramp: 0 the row's colour, 1 white. Returns the width drawn.
int  tl_text(const UiFont *f, int x, int base, const char *s, int ramp, int x1);
// The same in at most w pixels, ending it with "..." when it doesn't fit.
// align: 0 left, 2 right (x is then the right edge).
int  tl_fit(int x, int base, int w, const char *s, int ramp, int align);
// In font f, cut at w with its last 16 px fading out when it doesn't fit.
int  tl_cut(const UiFont *f, int x, int base, int w, const char *s, int ramp, int align);
#define TL_BASE_BIG 13                // the big font's baseline (Geist 16)
// Small tracked capitals, as ui_label.
int  tl_label(int x, int base, const char *s, int ramp, int align);
// Copies the buffer to VRAM at dst (TL_BYTES).
void tl_put(void *dst);
#endif
