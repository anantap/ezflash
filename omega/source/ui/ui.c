// The menu's widgets. Everything draws into the off-screen buffer (ui_gfx.c)
// and is shown with ui_present().
#include <stdio.h>
#include <string.h>
#include "ui.h"

#define ROW_FONT   (&ui_font_bold)
#define BODY_FONT  (&ui_font_body)
#define HINT_FONT  (&ui_font_small)
#define LIST_W     (UI_W - 2 * UI_PAD)
#define TEXT_IN    8                     // pill edge to text

static void pill(int x, int y, int w, int h, u16 c)
{
	ui_rrect(x, y, w, h, h / 2, c, 16);
}

void ui_bg(int x, int y, int w, int h)
{
	ui_fill(x, y, w, h, UI_BLACK);
}

// ---- top line --------------------------------------------------------------

static u8 clock_hh = 0xFF, clock_mm = 0xFF;
#define CLOCK_W 38                       // fits "00:00" in the hint font, with padding

static void draw_clock(void)
{
	int x = UI_W - UI_PAD - CLOCK_W;
	ui_bg(x, 0, CLOCK_W + UI_PAD, UI_LIST_Y - 2);
	if (clock_hh > 23) return;
	char t[8];
	sprintf(t, "%02u:%02u", clock_hh, clock_mm);
	pill(x, UI_TOP_Y, CLOCK_W, UI_TOP_H, UI_PILL);
	ui_text_center(HINT_FONT, x + CLOCK_W / 2, UI_TOP_Y + (UI_TOP_H - HINT_FONT->height) / 2, t, UI_WHITE);
}

void ui_top(const char *title, int centre)
{
	ui_bg(0, 0, UI_W, UI_LIST_Y - 2);
	if (title && title[0]) {
		int maxw = centre ? UI_W - 2 * (UI_PAD + CLOCK_W + 6) : UI_W - 2 * UI_PAD - CLOCK_W - 8;
		int w = ui_text_width(HINT_FONT, title) + 2 * TEXT_IN;
		if (w > maxw) w = maxw;
		int x = centre ? (UI_W - w) / 2 : UI_PAD;
		int ty = UI_TOP_Y + (UI_TOP_H - HINT_FONT->height) / 2;
		pill(x, UI_TOP_Y, w, UI_TOP_H, UI_PILL);
		ui_text_fit(HINT_FONT, x + TEXT_IN, ty, w - 2 * TEXT_IN, title, centre ? UI_WHITE : UI_DIM);
	}
	draw_clock();
	ui_present(0, 0, UI_W, UI_LIST_Y - 2);
}

void ui_clock(u8 hh, u8 mm, int force)
{
	if (!force && hh == clock_hh && mm == clock_mm) return;
	clock_hh = hh; clock_mm = mm;
	draw_clock();
	ui_present(UI_W - UI_PAD - CLOCK_W, 0, CLOCK_W + UI_PAD, UI_LIST_Y - 2);
}

// ---- bottom line -----------------------------------------------------------

// Width of one key cap: a circle for one letter, a pill for words (START).
static int key_w(const char *key, int n)
{
	char t[12];
	if (n > 11) n = 11;
	memcpy(t, key, n); t[n] = 0;
	int w = ui_text_width(HINT_FONT, t) + 6;
	return w < 12 ? 12 : w;
}

// Measures (draw=0) or draws a hint group at x. Returns its width.
static int hint_group(const char *spec, int x, int draw)
{
	int w = 4;
	const char *p = spec;
	int first = 1;
	while (*p) {
		const char *k = p, *bar = strchr(k, '|');
		if (!bar) break;
		const char *l = bar + 1, *end = strchr(l, '|');
		int kn = bar - k, ln = end ? end - l : (int)strlen(l);
		char label[24];
		if (ln > 23) ln = 23;
		memcpy(label, l, ln); label[ln] = 0;
		if (!first) w += 8;
		first = 0;
		int kw = key_w(k, kn);
		if (draw) {
			char key[12];
			int n = kn > 11 ? 11 : kn;
			memcpy(key, k, n); key[n] = 0;
			int ty = UI_HINT_Y + (UI_HINT_H - HINT_FONT->height) / 2;
			ui_rrect(x + w, UI_HINT_Y + 2, kw, 12, 6, UI_WHITE, 16);
			ui_text_center(HINT_FONT, x + w + kw / 2, ty, key, UI_BLACK);
			ui_text(HINT_FONT, x + w + kw + 3, ty, label, UI_WHITE);
		}
		w += kw + 3 + ui_text_width(HINT_FONT, label);
		p = end ? end + 1 : l + ln;
	}
	return w + 5;
}

void ui_hints(const char *left, const char *right)
{
	ui_bg(0, UI_HINT_Y - 2, UI_W, UI_H - UI_HINT_Y + 2);
	if (left && left[0]) {
		int w = hint_group(left, 0, 0);
		pill(UI_PAD, UI_HINT_Y, w, UI_HINT_H, UI_PILL);
		hint_group(left, UI_PAD, 1);
	}
	if (right && right[0]) {
		int w = hint_group(right, 0, 0);
		int x = UI_W - UI_PAD - w;
		pill(x, UI_HINT_Y, w, UI_HINT_H, UI_PILL);
		hint_group(right, x, 1);
	}
	ui_present(0, UI_HINT_Y - 2, UI_W, UI_H - UI_HINT_Y + 2);
}

void ui_toast(const char *msg, u16 color)
{
	ui_bg(0, UI_HINT_Y - 2, UI_W, UI_H - UI_HINT_Y + 2);
	int w = ui_text_width(BODY_FONT, msg) + 2 * TEXT_IN;
	if (w > LIST_W) w = LIST_W;
	pill((UI_W - w) / 2, UI_HINT_Y, w, UI_HINT_H, UI_PILL);
	ui_text_fit(BODY_FONT, (UI_W - w) / 2 + TEXT_IN, UI_HINT_Y + (UI_HINT_H - BODY_FONT->height) / 2,
	            w - 2 * TEXT_IN, msg, color);
	ui_present(0, UI_HINT_Y - 2, UI_W, UI_H - UI_HINT_Y + 2);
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

// Room for the name: the row less the value at its right.
static int name_room(const char *value)
{
	int room = LIST_W - 2 * TEXT_IN;
	if (value && value[0]) room -= ui_text_width(ROW_FONT, value) + 12;
	return room;
}

int ui_row_fits(const char *name, const char *value)
{
	return ui_text_width(ROW_FONT, name) <= name_room(value);
}

void ui_row(int line, const char *name, const char *value, int selected, int scroll)
{
	int y = row_y(line), ty = y + (UI_ROW_H - 1 - ROW_FONT->height) / 2;
	int room = name_room(value);
	int w = ui_text_width(ROW_FONT, name);
	ui_bg(0, y, UI_W, UI_ROW_H);
	if (selected) {
		int pw = (w < room ? w : room) + 2 * TEXT_IN;
		pill(UI_PAD, y, pw, UI_ROW_H - 1, UI_WHITE);
		int x0 = UI_PAD + TEXT_IN, x1 = x0 + room;
		if (w <= room) ui_text(ROW_FONT, x0, ty, name, UI_BLACK);
		else if (scroll) {
			// a long name runs through the pill and comes round again
			int gap = 28;
			ui_text_clip(ROW_FONT, x0 - scroll, ty, name, UI_BLACK, x0, x1);
			ui_text_clip(ROW_FONT, x0 - scroll + w + gap, ty, name, UI_BLACK, x0, x1);
		} else ui_text_fit(ROW_FONT, x0, ty, room, name, UI_BLACK);
	} else
		ui_text_fit(ROW_FONT, UI_PAD + TEXT_IN, ty, room, name, UI_WHITE);
	if (value && value[0])
		ui_text_right(ROW_FONT, UI_W - UI_PAD - TEXT_IN, ty, value, selected ? UI_WHITE : UI_DIM);
	ui_present(0, y, UI_W, UI_ROW_H);
}

void ui_list_empty(const char *msg)
{
	ui_bg(0, UI_LIST_Y, UI_W, UI_ROWS * UI_ROW_H);
	ui_text_center(BODY_FONT, UI_W / 2, UI_LIST_Y + 2 * UI_ROW_H, msg, UI_DIM);
	ui_present(0, UI_LIST_Y, UI_W, UI_ROWS * UI_ROW_H);
}

// ---- whole screens -----------------------------------------------------------

// Centred bold line, cut with "..." when it doesn't fit.
static void centre_line(const UiFont *f, int y, const char *s, u16 c)
{
	int w = ui_text_width(f, s);
	if (w > UI_W - 20) ui_text_fit(f, 10, y, UI_W - 20, s, c);
	else ui_text(f, (UI_W - w) / 2, y, s, c);
}

void ui_message(const char *line1, const char *line2, u16 color)
{
	ui_bg(0, 0, UI_W, UI_H);
	if (line1) centre_line(ROW_FONT, 62, line1, color);
	if (line2) centre_line(BODY_FONT, 84, line2, UI_DIM);
	ui_present_all();
}

void ui_boot(const char *status)
{
	ui_bg(0, 0, UI_W, UI_H);
	centre_line(ROW_FONT, 62, "EZ-FLASH OMEGA", UI_WHITE);
	if (status) centre_line(BODY_FONT, 84, status, UI_DIM);
	ui_present_all();
}

#define BAR_X 60
#define BAR_Y 86
#define BAR_W 120

void ui_loading(const char *name, const char *status)
{
	ui_bg(0, 0, UI_W, UI_H);
	if (name) {
		char t[100];
		ui_display_name(name, t, sizeof t);
		centre_line(ROW_FONT, 60, t, UI_WHITE);
	}
	if (status) centre_line(HINT_FONT, BAR_Y + 12, status, UI_DIM);
	ui_present_all();
}

void ui_progress(u32 done, u32 total, const char *label)
{
	ui_bg(0, BAR_Y - 2, UI_W, 30);
	pill(BAR_X, BAR_Y, BAR_W, 6, UI_PILL);
	int w = total ? (int)(done * (unsigned long long)BAR_W / total) : 0;
	if (w > 0) pill(BAR_X, BAR_Y, w < 6 ? 6 : w, 6, UI_WHITE);
	if (label) centre_line(HINT_FONT, BAR_Y + 12, label, UI_DIM);
	ui_present(0, BAR_Y - 2, UI_W, 30);
}

void ui_status(const char *msg)
{
	ui_bg(0, BAR_Y + 10, UI_W, 16);
	if (msg) centre_line(HINT_FONT, BAR_Y + 12, msg, UI_DIM);
	ui_present(0, BAR_Y + 10, UI_W, 16);
}

void ui_confirm(const char *title, const char *line1, const char *line2, const char *hints)
{
	ui_bg(0, 0, UI_W, UI_H);
	if (line1) centre_line(ROW_FONT, 56, line1, UI_WHITE);
	if (line2) centre_line(BODY_FONT, 78, line2, UI_DIM);
	ui_present_all();
	ui_top(title, 1);
	ui_hints(0, hints);
}
