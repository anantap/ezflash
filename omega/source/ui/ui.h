// The menu's look, after the Ukur light meter: black, off-white type, grey
// for what is not chosen, one blue accent. Geist 12 for names, small tracked
// Geist capitals for labels. The kernel's screen functions call these;
// nothing here touches the cart.
#ifndef UI_MENU_H
#define UI_MENU_H
#include "ui_gfx.h"

// Colours (Ukur's Theme.swift)
#define UI_BLACK    C(0, 0, 0)
#define UI_INK      C(242, 242, 242)
#define UI_MUTE     C(139, 139, 139)
#define UI_FAINT    C(58, 58, 58)
#define UI_HAIR     C(38, 38, 38)
#define UI_BLUE     C(124, 124, 255)
// older names the kernel's code still uses
#define UI_WHITE    UI_INK
#define UI_DIM      UI_MUTE
#define UI_BAD      UI_INK                  // Ukur has no red: errors are plain

#define UI_NAME     (&ui_font_body)         // Geist 12
#define UI_LABEL    (&ui_font_small)        // Geist 8, drawn as tracked capitals
#define UI_CX       120
#define UI_M        16                      // side margin
#define UI_TOP_BASE 20                      // baseline of the top line

// Text by its baseline. align: 0 left, 1 centre, 2 right. Returns the width.
int  ui_name(int x, int base, const char *s, u16 c, int align);
int  ui_name_w(const char *s);
// The same, cut with "..." to at most w pixels.
int  ui_name_fit(int x, int base, int w, const char *s, u16 c, int align);
// Small tracked capitals (lower case is raised), as Ukur's labels.
int  ui_label(int x, int base, const char *s, u16 c, int align);
int  ui_label_w(const char *s);

void ui_bg(int x, int y, int w, int h);

// The top line: a label at the left (0 for none) and the clock at the right.
void ui_top(const char *title, int centre);
void ui_clock(u8 hh, u8 mm, int force);   // redraws the clock if it changed
extern int ui_clock_on;                   // screens without a clock clear this

// A line of small grey text near the bottom, for errors and notes.
void ui_toast(const char *msg, u16 color);

// The name as the menu shows it: without .gba, .gbc, .gb or .nes.
void ui_display_name(const char *filename, char *out, int size);

// Whole screens
void ui_message(const char *line1, const char *line2, u16 color);
// A question: the name in the middle, a line under it, keys at the bottom such as "B|CANCEL|A|DELETE".
void ui_confirm(const char *title, const char *line1, const char *line2, const char *hints);
void ui_boot(const char *status);
// Starting a game: its name, a thin bar, and what it starts with (set before).
void ui_loading(const char *name, const char *status);
extern const char *ui_loading_addons;
void ui_progress(u32 done, u32 total, const char *label);   // the bar
void ui_status(const char *msg);                            // the small line under it

// Fades by the GBA's own dimming, a few frames each. ui_fade_out darkens the
// screen and leaves it dark for the next screen to be drawn; ui_fade_in
// brings it back (it does nothing unless the screen is dark).
void ui_fade_out(void);
void ui_fade_in(void);
// The screen was made dark some other way (the browser, leaving tile mode).
void ui_dark(void);
// Dims rows y0..y1 by level (0 .. 16 black; 0 turns it off). Call in VBlank.
void ui_band_dim(int y0, int y1, int level);
#endif
