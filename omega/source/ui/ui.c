// The menu's small parts, in Ukur's style. Everything draws into the
// off-screen buffer (ui_gfx.c) and is shown with ui_present().
#include <stdio.h>
#include <string.h>
#include "ui.h"

// ---- text by baseline ----------------------------------------------------------

static int place(int x, int w, int align) { return align == 1 ? x - w / 2 : align == 2 ? x - w : x; }

int ui_name_w(const char *s) { return ui_text_width(UI_NAME, s); }

int ui_name(int x, int base, const char *s, u16 c, int align)
{
	int w = ui_name_w(s);
	ui_text(UI_NAME, place(x, w, align), base - UI_NAME->ascent, s, c);
	return w;
}

int ui_name_fit(int x, int base, int w, const char *s, u16 c, int align)
{
	int full = ui_name_w(s);
	if (full <= w) return ui_name(x, base, s, c, align);
	return ui_text_fit(UI_NAME, place(x, w, align), base - UI_NAME->ascent, w, s, c);
}

static char up(char ch) { return ch >= 'a' && ch <= 'z' ? ch - 32 : ch; }

int ui_label_w(const char *s)
{
	int w = 0;
	char one[2] = { 0, 0 };
	for (; *s; s++) {
		if ((u8)*s >= 0x80 && s[1]) { w += 12 + 1; s++; continue; }
		one[0] = up(*s);
		w += ui_text_width(UI_LABEL, one) + 1;
	}
	return w ? w - 1 : 0;
}

int ui_label(int x, int base, const char *s, u16 c, int align)
{
	int w = ui_label_w(s);
	x = place(x, w, align);
	int top = base - UI_LABEL->ascent;
	char one[3] = { 0, 0, 0 };
	for (; *s; s++) {
		if ((u8)*s >= 0x80 && s[1]) {
			one[0] = s[0]; one[1] = s[1];
			x += ui_text(UI_LABEL, x, top, one, c) + 1;
			one[1] = 0; s++;
			continue;
		}
		one[0] = up(*s);
		x += ui_text(UI_LABEL, x, top, one, c) + 1;
	}
	return w;
}

void ui_bg(int x, int y, int w, int h)
{
	ui_fill(x, y, w, h, UI_BLACK);
}

// ---- top line ------------------------------------------------------------------

#define TOP_H 28
#define CLOCK_X (UI_W - UI_M)

int ui_clock_on = 1;
static u8 clock_hh = 0xFF, clock_mm = 0xFF;

static void draw_clock(void)
{
	ui_bg(CLOCK_X - 40, 0, UI_W - (CLOCK_X - 40), TOP_H);
	if (!ui_clock_on || clock_hh > 23) return;
	char t[8];
	sprintf(t, "%02u:%02u", clock_hh, clock_mm);
	ui_label(CLOCK_X, UI_TOP_BASE, t, UI_MUTE, 2);
}

void ui_top(const char *title, int centre)
{
	ui_bg(0, 0, UI_W, TOP_H);
	if (title && title[0]) {
		if (centre) ui_name(UI_CX, UI_TOP_BASE, title, UI_INK, 1);
		else ui_label(UI_M, UI_TOP_BASE, title, UI_MUTE, 0);
	}
	draw_clock();
	ui_present(0, 0, UI_W, TOP_H);
}

void ui_clock(u8 hh, u8 mm, int force)
{
	if (!force && hh == clock_hh && mm == clock_mm) return;
	clock_hh = hh; clock_mm = mm;
	draw_clock();
	ui_present(CLOCK_X - 40, 0, UI_W - (CLOCK_X - 40), TOP_H);
}

// ---- bottom line ---------------------------------------------------------------

#define NOTE_Y    128
#define NOTE_BASE 144

void ui_toast(const char *msg, u16 color)
{
	ui_bg(0, NOTE_Y, UI_W, UI_H - NOTE_Y);
	ui_label(UI_CX, NOTE_BASE, msg, color == UI_INK ? UI_INK : UI_MUTE, 1);
	ui_present(0, NOTE_Y, UI_W, UI_H - NOTE_Y);
}

// "B|CANCEL|A|DELETE" as small labels, centred: the key in ink, what it does in grey.
static void keys(int base, const char *spec)
{
	char part[24];
	int n = 0, w = 0, pass;
	for (pass = 0; pass < 2; pass++) {
		int x = UI_CX - w / 2, i = 0;
		const char *p = spec;
		while (*p) {
			const char *bar = strchr(p, '|');
			int len = bar ? bar - p : (int)strlen(p);
			if (len > 23) len = 23;
			memcpy(part, p, len); part[len] = 0;
			int pw = ui_label_w(part);
			int gap = i == 0 ? 0 : (i & 1) ? 6 : 16;     // key 6 px from its word, 16 px between pairs
			x += gap;
			if (pass) ui_label(x, base, part, (i & 1) ? UI_MUTE : UI_INK, 0);
			x += pw;
			i++;
			p = bar ? bar + 1 : p + len;
		}
		w = x - (UI_CX - w / 2);
		n = i;
	}
	(void)n;
}

// ---- names ---------------------------------------------------------------------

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

// ---- whole screens ---------------------------------------------------------------
// The middle of the screen: a name on baseline 76, the thin bar at 88, small
// labels at 104 and below.

#define NAME_BASE  76
#define BAR_X      64
#define BAR_W      112
#define BAR_Y      88
#define BAR_H      2
#define ADDON_BASE 104
#define STATUS_Y   112
#define STATUS_BASE 128
#define NAME_W     200

void ui_message(const char *line1, const char *line2, u16 color)
{
	ui_clock_on = 0;
	ui_bg(0, 0, UI_W, UI_H);
	if (line1) ui_name_fit(UI_CX, NAME_BASE, NAME_W, line1, color, 1);
	if (line2) ui_label(UI_CX, NAME_BASE + 20, line2, UI_MUTE, 1);
	ui_present_all();
}

void ui_confirm(const char *title, const char *line1, const char *line2, const char *hints)
{
	ui_clock_on = 0;
	ui_bg(0, 0, UI_W, UI_H);
	if (title) ui_name(UI_CX, UI_TOP_BASE, title, UI_INK, 1);
	if (line1) ui_name_fit(UI_CX, NAME_BASE, NAME_W, line1, UI_INK, 1);
	if (line2) ui_label(UI_CX, NAME_BASE + 20, line2, UI_MUTE, 1);
	if (hints) keys(NOTE_BASE, hints);
	ui_present_all();
}

void ui_boot(const char *status)
{
	ui_clock_on = 0;
	ui_bg(0, 0, UI_W, UI_H);
	ui_label(UI_CX, NAME_BASE, "EZ-FLASH OMEGA", UI_INK, 1);
	if (status) ui_label(UI_CX, ADDON_BASE, status, UI_MUTE, 1);
	ui_present_all();
}

const char *ui_loading_addons;

void ui_loading(const char *name, const char *status)
{
	ui_clock_on = 0;
	ui_bg(0, 0, UI_W, UI_H);
	if (name) {
		char t[100];
		ui_display_name(name, t, sizeof t);
		ui_name_fit(UI_CX, NAME_BASE, NAME_W, t, UI_INK, 1);
	}
	ui_fill(BAR_X, BAR_Y, BAR_W, BAR_H, UI_FAINT);
	if (ui_loading_addons) ui_label(UI_CX, ADDON_BASE, ui_loading_addons, UI_MUTE, 1);
	if (status) ui_label(UI_CX, STATUS_BASE, status, UI_MUTE, 1);
	ui_present_all();
}

void ui_progress(u32 done, u32 total, const char *label)
{
	int w = total ? (int)(done * (unsigned long long)BAR_W / total) : 0;
	if (w > BAR_W) w = BAR_W;
	ui_fill(BAR_X, BAR_Y, BAR_W, BAR_H, UI_FAINT);
	if (w > 0) ui_fill(BAR_X, BAR_Y, w, BAR_H, UI_INK);
	ui_present(0, BAR_Y, UI_W, BAR_H);
	if (label) ui_status(label);
}

void ui_status(const char *msg)
{
	ui_bg(0, STATUS_Y, UI_W, 24);
	if (msg) ui_label(UI_CX, STATUS_BASE, msg, UI_FAINT, 1);
	ui_present(0, STATUS_Y, UI_W, 24);
}
