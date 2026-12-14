// Drawing for the new menu: everything is drawn into an off-screen 240x160
// buffer (the kernel's Vcache) and copied to the screen with ui_present().
#ifndef UI_GFX_H
#define UI_GFX_H
#include <gba_base.h>

#define UI_W 240
#define UI_H 160

// 8-bit RGB to the GBA's 15-bit BGR.
#define C(r, g, b) ((u16)(((r) >> 3) | (((g) >> 3) << 5) | (((b) >> 3) << 10)))

typedef struct { u8 adv, w, h; s8 x, y; u16 off; } UiGlyph;   // y: from the top of the line
typedef struct {
	u8 height, ascent, first, count;
	const UiGlyph *g;
	const u8 *bits;                                             // 4 bits per pixel, rows padded to bytes
} UiFont;

extern const UiFont ui_font_body, ui_font_bold, ui_font_small, ui_font_title;
extern u16 *ui_buf;
extern int ui_y0, ui_y1;                                       // rows drawing may touch

u16  ui_mix(u16 a, u16 b, int t);                              // t: 0 (a) .. 16 (b)
void ui_fill(int x, int y, int w, int h, u16 c);
void ui_shade(int x, int y, int w, int h, u16 c, int a);       // blend c over, a: 0..16
void ui_vgrad(int x, int y, int w, int h, u16 top, u16 bottom, int y0, int y1); // gradient from y0 to y1
void ui_rrect(int x, int y, int w, int h, int r, u16 c, int a); // rounded, anti-aliased corners
void ui_blit(const u16 *src, int x, int y, int w, int h);

// Icons: rows of characters, '.' clear, '1'..'9' and '#' increasing cover.
void ui_icon(const char *const *rows, int x, int y, u16 c);

// Text. y is the top of the line box (font->height tall). Clipped to [cx0, cx1).
// Bytes >= 0x80 are GBK and drawn with the kernel's 12-pixel Chinese font.
int  ui_text_clip(const UiFont *f, int x, int y, const char *s, u16 c, int cx0, int cx1);
int  ui_text(const UiFont *f, int x, int y, const char *s, u16 c);
int  ui_text_width(const UiFont *f, const char *s);
// Draws s in at most w pixels, ending it with "..." if it doesn't fit. Returns the width used.
int  ui_text_fit(const UiFont *f, int x, int y, int w, const char *s, u16 c);
int  ui_text_right(const UiFont *f, int right, int y, const char *s, u16 c);
int  ui_text_center(const UiFont *f, int cx, int y, const char *s, u16 c);

extern int ui_hold;                                            // while set, ui_present() shows nothing
void ui_present(int x, int y, int w, int h);                   // buffer → screen
void ui_present_all(void);

// Draws straight to the screen, a few rows at a time, through a buffer in
// fast IWRAM: begin clears it and limits drawing to those rows, end copies
// them to the screen. Nothing reaches the off-screen buffer meanwhile.
#define UI_STRIP_H 8
void ui_strip_begin(int y, int h);
void ui_strip_end(void);

#endif
