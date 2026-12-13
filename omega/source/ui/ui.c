// The menu's widgets. Everything draws into the off-screen buffer (ui_gfx.c)
// and is shown with ui_present().
//
// Layout is on an 8 px grid (ui.h): 8 px margins, 16 px pills. Mixed-case
// text is centred by its full height, ascenders to descenders; capitals-only
// labels (hints, the clock) by their capital height.
#include <stdio.h>
#include <string.h>
#include "ui.h"

#define ROW_FONT   (&ui_font_bold)
#define BODY_FONT  (&ui_font_body)
#define HINT_FONT  (&ui_font_small)
#define RIGHT      (UI_W - UI_M)         // right edge of pills
#define TOP_ZONE   UI_LIST_Y             // 0 .. 32: the top line
#define HINT_ZONE  (UI_LIST_Y + UI_ROWS * UI_ROW_H)   // 128 .. 160: the bottom line
#define CLOCK_W    40

static void pill(int x, int y, int w, int h, u16 c)
{
	ui_rrect(x, y, w, h, h / 2, c, 16);
}

void ui_bg(int x, int y, int w, int h)
{
	ui_fill(x, y, w, h, UI_BLACK);
}

int ui_text_top(const UiFont *f, int y, int h)
{
	// ink from the top of 'l' to the bottom of 'p', centred
	const UiGlyph *l = &f->g['l' - f->first], *p = &f->g['p' - f->first];
	int top = l->y, bottom = p->y + p->h;
	return y + (h - (bottom - top)) / 2 - top;
}

int ui_caps_top(const UiFont *f, int y, int h)
{
	const UiGlyph *H = &f->g['H' - f->first];
	return y + (h - H->h + 1) / 2 - H->y;
}

// ---- top line --------------------------------------------------------------

static u8 clock_hh = 0xFF, clock_mm = 0xFF;

static void draw_clock(void)
{
	int x = RIGHT - CLOCK_W;
	ui_bg(x, 0, UI_W - x, TOP_ZONE);
	if (clock_hh > 23) return;
	char t[8];
	sprintf(t, "%02u:%02u", clock_hh, clock_mm);
	pill(x, UI_TOP_Y, CLOCK_W, UI_TOP_H, UI_PILL);
	ui_text_center(HINT_FONT, x + CLOCK_W / 2, ui_caps_top(HINT_FONT, UI_TOP_Y, UI_TOP_H), t, UI_WHITE);
}

void ui_top(const char *title, int centre)
{
	ui_bg(0, 0, UI_W, TOP_ZONE);
	if (title && title[0]) {
		int maxw = centre ? UI_W - 2 * (UI_M + CLOCK_W + UI_M) : RIGHT - CLOCK_W - UI_M - UI_M;
		int w = ui_text_width(HINT_FONT, title) + 2 * UI_M;
		if (w > maxw) w = maxw;
		int x = centre ? (UI_W - w) / 2 : UI_M;
		pill(x, UI_TOP_Y, w, UI_TOP_H, UI_PILL);
		ui_text_fit(HINT_FONT, x + UI_M, ui_text_top(HINT_FONT, UI_TOP_Y, UI_TOP_H), w - 2 * UI_M,
		            title, centre ? UI_WHITE : UI_DIM);
	}
	draw_clock();
	ui_present(0, 0, UI_W, TOP_ZONE);
}

void ui_clock(u8 hh, u8 mm, int force)
{
	if (!force && hh == clock_hh && mm == clock_mm) return;
	clock_hh = hh; clock_mm = mm;
	draw_clock();
	ui_present(RIGHT - CLOCK_W, 0, UI_W - RIGHT + CLOCK_W, TOP_ZONE);
}

// ---- bottom line -----------------------------------------------------------

#define KEY_H    12                      // key caps inside a 16 px pill: 2 px all round
#define KEY_IN   2

// Width of one key cap: a circle for one letter, a pill for words (START).
static int key_w(const char *key)
{
	int w = ui_text_width(HINT_FONT, key) + 6;
	return w < KEY_H ? KEY_H : w;
}

// Measures (draw=0) or draws a hint group whose pill starts at x. Returns
// the pill's width: 2 px in to the first key, 4 px from key to label,
// 8 px between pairs and after the last label.
static int hint_group(const char *spec, int x, int draw)
{
	int w = KEY_IN;
	int ty = ui_caps_top(HINT_FONT, UI_HINT_Y, UI_HINT_H);
	const char *p = spec;
	while (*p) {
		const char *bar = strchr(p, '|');
		if (!bar) break;
		const char *l = bar + 1, *end = strchr(l, '|');
		char key[12], label[24];
		int kn = bar - p, ln = end ? end - l : (int)strlen(l);
		if (kn > 11) kn = 11;
		if (ln > 23) ln = 23;
		memcpy(key, p, kn); key[kn] = 0;
		memcpy(label, l, ln); label[ln] = 0;
		if (w > KEY_IN) w += UI_M;
		int kw = key_w(key);
		if (draw) {
			ui_rrect(x + w, UI_HINT_Y + KEY_IN, kw, KEY_H, KEY_H / 2, UI_WHITE, 16);
			ui_text_center(HINT_FONT, x + w + (kw + 1) / 2, ty, key, UI_BLACK);
			ui_text(HINT_FONT, x + w + kw + 4, ty, label, UI_WHITE);
		}
		w += kw + 4 + ui_text_width(HINT_FONT, label);
		p = end ? end + 1 : l + ln;
	}
	return w + UI_M;
}

void ui_hints(const char *left, const char *right)
{
	ui_bg(0, HINT_ZONE, UI_W, UI_H - HINT_ZONE);
	if (left && left[0]) {
		int w = hint_group(left, 0, 0);
		pill(UI_M, UI_HINT_Y, w, UI_HINT_H, UI_PILL);
		hint_group(left, UI_M, 1);
	}
	if (right && right[0]) {
		int w = hint_group(right, 0, 0);
		pill(RIGHT - w, UI_HINT_Y, w, UI_HINT_H, UI_PILL);
		hint_group(right, RIGHT - w, 1);
	}
	ui_present(0, HINT_ZONE, UI_W, UI_H - HINT_ZONE);
}

void ui_toast(const char *msg, u16 color)
{
	ui_bg(0, HINT_ZONE, UI_W, UI_H - HINT_ZONE);
	int w = ui_text_width(BODY_FONT, msg) + 2 * UI_M;
	if (w > RIGHT - UI_M) w = RIGHT - UI_M;
	int x = (UI_W - w) / 2;
	pill(x, UI_HINT_Y, w, UI_HINT_H, UI_PILL);
	ui_text_fit(BODY_FONT, x + UI_M, ui_text_top(BODY_FONT, UI_HINT_Y, UI_HINT_H), w - 2 * UI_M, msg, color);
	ui_present(0, HINT_ZONE, UI_W, UI_H - HINT_ZONE);
}

// ---- list --------------------------------------------------------------------

void ui_display_name(const char *filename, char *out, int size)
{
	strncpy(out, filename, size - 1);
	out[size - 1] = 0;
	int n = strlen(out);
	while (n && (u8)out[n - 1] < ' ') out[--n] = 0;      // a line end left on it
	char *dot = strrchr(out, '.');
	if (dot && (!strcasecmp(dot, ".gba") || !strcasecmp(dot, ".gbc") ||
	            !strcasecmp(dot, ".gb") || !strcasecmp(dot, ".nes")))
		*dot = 0;
}

static int row_y(int line) { return UI_LIST_Y + line * UI_ROW_H; }

void ui_row_clear(int line)
{
	ui_bg(0, row_y(line), UI_W, UI_ROW_H);
	ui_present(0, row_y(line), UI_W, UI_ROW_H);
}

// Room for the name: the row's text area less the value at its right.
static int name_room(const char *value)
{
	int room = RIGHT - UI_M - (UI_M + UI_M);
	if (value && value[0]) room -= ui_text_width(ROW_FONT, value) + UI_M;
	return room;
}

int ui_row_fits(const char *name, const char *value)
{
	return ui_text_width(ROW_FONT, name) <= name_room(value);
}

void ui_row(int line, const char *name, const char *value, int selected, int scroll)
{
	int y = row_y(line), ty = ui_text_top(ROW_FONT, y, UI_ROW_H);
	int room = name_room(value);
	int w = ui_text_width(ROW_FONT, name);
	int x0 = UI_M + UI_M, x1 = x0 + room;
	ui_bg(0, y, UI_W, UI_ROW_H);
	if (selected) {
		pill(UI_M, y, (w < room ? w : room) + 2 * UI_M, UI_ROW_H, UI_WHITE);
		if (w <= room) ui_text(ROW_FONT, x0, ty, name, UI_BLACK);
		else if (scroll) {
			// a long name runs through the pill and comes round again
			int gap = 32;
			ui_text_clip(ROW_FONT, x0 - scroll, ty, name, UI_BLACK, x0, x1);
			ui_text_clip(ROW_FONT, x0 - scroll + w + gap, ty, name, UI_BLACK, x0, x1);
		} else ui_text_fit(ROW_FONT, x0, ty, room, name, UI_BLACK);
	} else
		ui_text_fit(ROW_FONT, x0, ty, room, name, UI_WHITE);
	if (value && value[0])
		ui_text_right(ROW_FONT, RIGHT - UI_M, ty, value, selected ? UI_WHITE : UI_DIM);
	ui_present(0, y, UI_W, UI_ROW_H);
}

void ui_list_empty(const char *msg)
{
	ui_bg(0, UI_LIST_Y, UI_W, UI_ROWS * UI_ROW_H);
	ui_text_center(BODY_FONT, UI_W / 2, ui_text_top(BODY_FONT, UI_LIST_Y + 2 * UI_ROW_H, UI_ROW_H), msg, UI_DIM);
	ui_present(0, UI_LIST_Y, UI_W, UI_ROWS * UI_ROW_H);
}

// ---- whole screens -----------------------------------------------------------
// Lines in the middle sit in 16 px boxes at y 64 and 88 (or 96 under the
// loading bar, which is centred on y 88).

#define LINE1_Y 64
#define LINE2_Y 88
#define BAR_X   64
#define BAR_W   112
#define BAR_Y   86
#define BAR_H   4
#define STATUS_Y 96

// One centred line in the box y..y+16, cut with "..." when it doesn't fit.
static void centre_line(const UiFont *f, int y, const char *s, u16 c)
{
	int top = ui_text_top(f, y, 16);
	int w = ui_text_width(f, s);
	if (w > UI_W - 4 * UI_M) ui_text_fit(f, 2 * UI_M, top, UI_W - 4 * UI_M, s, c);
	else ui_text(f, (UI_W - w) / 2, top, s, c);
}

void ui_message(const char *line1, const char *line2, u16 color)
{
	ui_bg(0, 0, UI_W, UI_H);
	if (line1) centre_line(ROW_FONT, LINE1_Y, line1, color);
	if (line2) centre_line(BODY_FONT, LINE2_Y, line2, UI_DIM);
	ui_present_all();
}

void ui_confirm(const char *title, const char *line1, const char *line2, const char *hints)
{
	ui_bg(0, 0, UI_W, UI_H);
	if (line1) centre_line(ROW_FONT, LINE1_Y, line1, UI_WHITE);
	if (line2) centre_line(BODY_FONT, LINE2_Y, line2, UI_DIM);
	ui_present_all();
	ui_top(title, 1);
	ui_hints(0, hints);
}

void ui_boot(const char *status)
{
	ui_bg(0, 0, UI_W, UI_H);
	centre_line(ROW_FONT, LINE1_Y, "EZ-FLASH OMEGA", UI_WHITE);
	if (status) centre_line(BODY_FONT, LINE2_Y, status, UI_DIM);
	ui_present_all();
}

void ui_loading(const char *name, const char *status)
{
	ui_bg(0, 0, UI_W, UI_H);
	if (name) {
		char t[100];
		ui_display_name(name, t, sizeof t);
		centre_line(ROW_FONT, LINE1_Y, t, UI_WHITE);
	}
	if (status) centre_line(BODY_FONT, STATUS_Y, status, UI_DIM);
	ui_present_all();
}

void ui_progress(u32 done, u32 total, const char *label)
{
	ui_bg(0, BAR_Y, UI_W, STATUS_Y + 16 - BAR_Y);
	pill(BAR_X, BAR_Y, BAR_W, BAR_H, UI_PILL);
	int w = total ? (int)(done * (unsigned long long)BAR_W / total) : 0;
	if (w > 0) pill(BAR_X, BAR_Y, w < BAR_H ? BAR_H : w, BAR_H, UI_WHITE);
	if (label) centre_line(BODY_FONT, STATUS_Y, label, UI_DIM);
	ui_present(0, BAR_Y, UI_W, STATUS_Y + 16 - BAR_Y);
}

void ui_status(const char *msg)
{
	ui_bg(0, STATUS_Y, UI_W, 16);
	if (msg) centre_line(BODY_FONT, STATUS_Y, msg, UI_DIM);
	ui_present(0, STATUS_Y, UI_W, 16);
}
