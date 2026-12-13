// The menu's look: theme, layout and widgets. The kernel's screen functions
// (ezkernelnew.c) call these; nothing here touches the cart.
#ifndef UI_MENU_H
#define UI_MENU_H
#include "ui_gfx.h"

// Theme
#define UI_BG_TOP     C(17, 19, 30)
#define UI_BG_BOTTOM  C(27, 30, 48)
#define UI_BAR        C(28, 31, 49)
#define UI_LINE       C(48, 52, 78)
#define UI_CARD       C(36, 40, 62)
#define UI_TEXT       C(236, 238, 246)
#define UI_DIM        C(146, 151, 178)
#define UI_FAINT      C(92, 97, 124)
#define UI_ACCENT     C(255, 140, 96)
#define UI_ON_ACCENT  C(28, 22, 32)
#define UI_GOOD       C(110, 214, 140)
#define UI_BAD        C(255, 104, 104)

// Layout
#define UI_HEADER_H   20
#define UI_FOOTER_Y   147
#define UI_LIST_Y     21
#define UI_ROW_H      14
#define UI_ROWS       9
#define UI_ART_X      118            // list ends here when box art is on
#define UI_SB_W       4              // the scrollbar's strip at the list's right edge

enum { UI_PAGE_SD, UI_PAGE_NOR, UI_PAGE_SET, UI_PAGE_HELP, UI_PAGE_RECENT };
enum { UI_KIND_FOLDER, UI_KIND_GBA, UI_KIND_GB, UI_KIND_NES, UI_KIND_OTHER, UI_KIND_NOR };

void ui_bg(int x, int y, int w, int h);
void ui_header(int page, const char *subtitle);
void ui_clock(u8 hh, u8 mm, int force);             // redraws and shows the clock if it changed
void ui_footer(const char *left, u32 pos, u32 total);

int  ui_kind_of(const char *filename);
void ui_size_text(u32 bytes, char *out);
// One list row (0 .. UI_ROWS-1), drawn and shown. scroll: marquee offset in pixels.
void ui_row(int line, int kind, const char *name, const char *right, int selected, int right_edge, int scroll);
void ui_row_clear(int line, int right_edge);
int  ui_row_text_width(int kind, const char *right, int right_edge);   // room for the name
void ui_list_empty(const char *msg, int right_edge);
void ui_scrollbar(u32 offset, u32 total, int right_edge);

// Box art card on the right. art: 120x80 BGR555, or 0 for a placeholder.
void ui_art_card(const u16 *art, int kind, const char *name, const char *code, u32 size);

// Dialogs: a card in the middle of the screen with a title.
void ui_dialog(int x, int y, int w, int h, const char *title);
void ui_dialog_item(int x, int y, int w, const char *label, const char *value, int selected, u16 color);
void ui_hint(int x, int y, const char *key, const char *label);   // a key cap and its meaning
void ui_message(const char *line1, const char *line2, u16 color);  // full screen, centred
void ui_toast(const char *msg, u16 color);                        // a strip over the footer

void ui_boot(const char *status, int progress);                    // splash with a status line
void ui_loading(int kind, const char *name, const char *status);   // full screen while a game loads
void ui_progress(u32 done, u32 total, const char *label);         // the bar on the loading screen
void ui_status(const char *msg);                                  // its status line
#endif
