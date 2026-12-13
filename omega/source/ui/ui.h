// The menu's look: black, white type, the selection in a white pill, button
// hints in grey pills along the bottom. The kernel's screen functions
// (ezkernel.c and friends) call these; nothing here touches the cart.
#ifndef UI_MENU_H
#define UI_MENU_H
#include "ui_gfx.h"

// Colours
#define UI_BLACK    C(0, 0, 0)
#define UI_WHITE    C(255, 255, 255)
#define UI_PILL     C(48, 48, 48)       // grey pills: section, clock, hints
#define UI_DIM      C(150, 150, 150)
#define UI_FAINT    C(90, 90, 90)
#define UI_BAD      C(255, 110, 100)

// Layout (240x160), on an 8 px grid: 8 px margins, 16 px pills.
#define UI_M        8                   // screen edge to pills, pill edge to text
#define UI_TOP_Y    8                   // section and clock pills
#define UI_TOP_H    16
#define UI_LIST_Y   32
#define UI_ROW_H    16                  // rows touch: the selection pill is the row
#define UI_ROWS     6
#define UI_HINT_Y   136
#define UI_HINT_H   16

enum { UI_PAGE_SD, UI_PAGE_NOR, UI_PAGE_SET, UI_PAGE_HELP };

void ui_bg(int x, int y, int w, int h);
// Where to draw text (the top of its line box) so it sits centred in a box
// y..y+h: mixed case by its full height (ascenders to descenders), capitals
// only (button labels, the clock) by its capital height.
int  ui_text_top(const UiFont *f, int y, int h);
int  ui_caps_top(const UiFont *f, int y, int h);

// The top line: a grey pill with what this is (left, or centred when
// centre is set), and the clock on the right.
void ui_top(const char *title, int centre);
void ui_clock(u8 hh, u8 mm, int force);   // redraws and shows the clock if it changed

// The bottom line: button hints in grey pills. Each side is a list of key,
// label pairs separated by '|': "B|BACK|A|OPEN". Either may be 0.
void ui_hints(const char *left, const char *right);
void ui_toast(const char *msg, u16 color);  // a message pill where the hints go

// The name as the list shows it: without .gba, .gbc, .gb or .nes.
void ui_display_name(const char *filename, char *out, int size);

// One list row (0 .. UI_ROWS-1), drawn and shown. value: dim, at the right
// (0 for none). scroll: how far a long selected name has scrolled, in pixels.
void ui_row(int line, const char *name, const char *value, int selected, int scroll);
void ui_row_clear(int line);
int  ui_row_fits(const char *name, const char *value);   // the name fits without scrolling
void ui_list_empty(const char *msg);

// Whole screens
void ui_message(const char *line1, const char *line2, u16 color);
// A question: title in the top pill, two lines in the middle, hints such as "B|CANCEL|A|DELETE".
void ui_confirm(const char *title, const char *line1, const char *line2, const char *hints);
void ui_boot(const char *status);
void ui_loading(const char *name, const char *status);
void ui_progress(u32 done, u32 total, const char *label);   // the bar on the loading screen
void ui_status(const char *msg);                            // the line under it
#endif
