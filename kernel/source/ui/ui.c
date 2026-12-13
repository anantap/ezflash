#include <stdio.h>
#include <string.h>
#include "ui.h"

// ---- icons (12 x 10) -------------------------------------------------------

static const char *const ic_folder[] = {
	".666666.....",
	"6666666666..",
	"############",
	"############",
	"############",
	"############",
	"############",
	"############",
	"############",
	".##########.",
	0 };
static const char *const ic_gba[] = {    // a GBA cartridge, label and contacts
	".##########.",
	"############",
	"##........##",
	"##........##",
	"##........##",
	"##........##",
	"############",
	"############",
	"#.#.#.#.#.##",
	".##########.",
	0 };
static const char *const ic_gb[] = {     // a Game Boy cartridge with its cut corner
	"..########..",
	"..#########.",
	"..##....###.",
	"..##....###.",
	"..##....###.",
	"..#########.",
	"..#########.",
	"..#########.",
	"..#.#.#.#.#.",
	"..#########.",
	0 };
static const char *const ic_nes[] = {    // a wide cartridge with grooves
	"############",
	"#..........#",
	"#.########.#",
	"#.########.#",
	"#.########.#",
	"#..........#",
	"#.#.#.#.#..#",
	"#.#.#.#.#..#",
	"#..........#",
	"############",
	0 };
static const char *const ic_file[] = {
	"..######5...",
	"..#.....#5..",
	"..#.....###.",
	"..#.......#.",
	"..#.###...#.",
	"..#.......#.",
	"..#.####..#.",
	"..#.......#.",
	"..#.......#.",
	"..#########.",
	0 };
static const char *const ic_chip[] = {   // NOR flash: a chip
	".#.#.#.#.#..",
	"##########..",
	"##########..",
	"##5#######..",
	"##########..",
	"##########..",
	"##########..",
	".#.#.#.#.#..",
	"............",
	"............",
	0 };
static const char *const ic_chevron[] = {
	"5#...",
	".5#..",
	"..5#.",
	".5#..",
	"5#...",
	0 };

static const char *const *kind_icon(int kind)
{
	switch (kind) {
	case UI_KIND_FOLDER: return ic_folder;
	case UI_KIND_GBA:    return ic_gba;
	case UI_KIND_GB:     return ic_gb;
	case UI_KIND_NES:    return ic_nes;
	case UI_KIND_NOR:    return ic_chip;
	default:             return ic_file;
	}
}

static u16 kind_color(int kind)
{
	switch (kind) {
	case UI_KIND_FOLDER: return C(255, 196, 92);
	case UI_KIND_GBA:    return C(150, 136, 255);
	case UI_KIND_GB:     return C(120, 210, 130);
	case UI_KIND_NES:    return C(240, 110, 110);
	case UI_KIND_NOR:    return C(110, 190, 255);
	default:             return UI_DIM;
	}
}

static void icon_scaled(const char *const *rows, int x, int y, int s, u16 c)
{
	for (int j = 0; rows[j]; j++)
		for (int i = 0; rows[j][i]; i++) {
			char ch = rows[j][i];
			int a = ch == '#' ? 16 : (ch >= '1' && ch <= '9') ? (ch - '0') * 16 / 10 : 0;
			if (a) ui_shade(x + i * s, y + j * s, s, s, c, a);
		}
}

// ---- background, header, footer --------------------------------------------

void ui_bg(int x, int y, int w, int h)
{
	ui_vgrad(x, y, w, h, UI_BG_TOP, UI_BG_BOTTOM, UI_HEADER_H, UI_FOOTER_Y);
}

static u16 bg_at(int y)
{
	int t = y <= UI_HEADER_H ? 0 : y >= UI_FOOTER_Y ? 16 : (y - UI_HEADER_H) * 16 / (UI_FOOTER_Y - UI_HEADER_H);
	return ui_mix(UI_BG_TOP, UI_BG_BOTTOM, t);
}

static int keycap(int x, int y, const char *k)
{
	int w = ui_text_width(&ui_font_small, k) + 6;
	if (w < 11) w = 11;
	ui_rrect(x, y, w, 11, 3, UI_LINE, 16);
	ui_text_center(&ui_font_small, x + w / 2, y + 0, k, UI_TEXT);
	return w;
}

static u8 clock_hh = 0xFF, clock_mm = 0xFF;

static void draw_clock(void)
{
	char t[8];
	ui_fill(196, 0, 44, UI_HEADER_H, UI_BAR);
	if (clock_hh > 23) return;
	sprintf(t, "%02u:%02u", clock_hh, clock_mm);
	ui_text_right(&ui_font_bold, 236, 3, t, UI_TEXT);
}

void ui_header(int page, const char *subtitle)
{
	static const char *const tabs[] = { "SD", "NOR", "Settings", "Help" };
	ui_fill(0, 0, UI_W, UI_HEADER_H, UI_BAR);
	ui_fill(0, UI_HEADER_H, UI_W, 1, UI_LINE);
	int x = 4;
	if (page == UI_PAGE_RECENT) {
		x += keycap(x, 5, "B") + 6;
		ui_text(&ui_font_bold, x, 3, subtitle ? subtitle : "Recently played", UI_TEXT);
	} else {
		x += keycap(x, 5, "L") + 6;
		for (int i = 0; i < 4; i++) {
			int on = i == page;
			const UiFont *f = on ? &ui_font_bold : &ui_font_body;
			int w = ui_text(f, x, on ? 3 : 4, tabs[i], on ? UI_TEXT : UI_DIM);
			if (on) ui_rrect(x, UI_HEADER_H - 3, w, 3, 1, UI_ACCENT, 16);
			x += w + 8;
		}
		keycap(x - 2, 5, "R");
	}
	draw_clock();
}

void ui_clock(u8 hh, u8 mm, int force)
{
	if (!force && hh == clock_hh && mm == clock_mm) return;
	clock_hh = hh; clock_mm = mm;
	draw_clock();
	ui_present(196, 0, 44, UI_HEADER_H);
}

void ui_footer(const char *left, u32 pos, u32 total)
{
	char t[24];
	ui_bg(0, UI_FOOTER_Y, UI_W, UI_H - UI_FOOTER_Y);
	ui_shade(0, UI_FOOTER_Y, UI_W, 1, UI_LINE, 10);
	int rw = 0;
	if (total) {
		sprintf(t, "%lu / %lu", pos, total);
		rw = ui_text_right(&ui_font_small, 236, UI_FOOTER_Y + 1, t, UI_DIM);
	}
	if (left) ui_text_fit(&ui_font_small, 5, UI_FOOTER_Y + 1, 236 - rw - 14, left, UI_FAINT);
}

// ---- list ------------------------------------------------------------------

static int ends_with(const char *s, const char *ext)
{
	int n = strlen(s), m = strlen(ext);
	if (n < m) return 0;
	for (int i = 0; i < m; i++) {
		char a = s[n - m + i];
		if (a >= 'A' && a <= 'Z') a += 32;
		if (a != ext[i]) return 0;
	}
	return 1;
}

int ui_kind_of(const char *f)
{
	if (ends_with(f, ".gba")) return UI_KIND_GBA;
	if (ends_with(f, ".gbc") || ends_with(f, ".gb")) return UI_KIND_GB;
	if (ends_with(f, ".nes")) return UI_KIND_NES;
	return UI_KIND_OTHER;
}

void ui_size_text(u32 b, char *out)
{
	if (b >= (1 << 20)) {
		u32 tenths = (b * 10ULL + (1 << 19)) >> 20;
		if (tenths % 10 == 0 || tenths >= 100) sprintf(out, "%lu MB", (tenths + 5) / 10);
		else sprintf(out, "%lu.%lu MB", tenths / 10, tenths % 10);
	}
	else if (b >= 1024) sprintf(out, "%lu KB", (b + 512) >> 10);
	else sprintf(out, "%lu B", b);
}

static int row_y(int line) { return UI_LIST_Y + line * UI_ROW_H; }

#define NAME_X 22

int ui_row_text_width(int kind, const char *right, int right_edge)
{
	int r = right_edge - UI_SB_W - 6;
	if (kind == UI_KIND_FOLDER) r -= 9;
	else if (right && *right) r -= ui_text_width(&ui_font_small, right) + 8;
	return r - NAME_X;
}

void ui_row_clear(int line, int right_edge)
{
	int y = row_y(line);
	ui_bg(0, y, right_edge - UI_SB_W, UI_ROW_H);
	ui_present(0, y, right_edge - UI_SB_W, UI_ROW_H);
}

void ui_row(int line, int kind, const char *name, const char *right, int selected, int right_edge, int scroll)
{
	int y = row_y(line);
	right_edge -= UI_SB_W;                 // the scrollbar keeps the last few pixels
	ui_bg(0, y, right_edge, UI_ROW_H);
	u16 tc = UI_TEXT, ic = kind_color(kind), rc = UI_DIM;
	if (selected) {
		ui_rrect(3, y + 1, right_edge - 4, UI_ROW_H - 1, 4, UI_ACCENT, 16);
		tc = ic = UI_ON_ACCENT;
		rc = ui_mix(UI_ACCENT, UI_ON_ACCENT, 11);
	}
	ui_icon(kind_icon(kind), 7, y + 3, ic);
	int room = ui_row_text_width(kind, right, right_edge + UI_SB_W);
	int ty = y + 1 + (UI_ROW_H - ui_font_body.height) / 2;
	if (scroll) {                       // marquee: name, a gap, the name again
		int w = ui_text_width(&ui_font_body, name) + 28;
		int off = scroll % w;
		ui_text_clip(&ui_font_body, NAME_X - off, ty, name, tc, NAME_X, NAME_X + room);
		ui_text_clip(&ui_font_body, NAME_X - off + w, ty, name, tc, NAME_X, NAME_X + room);
	}
	else ui_text_fit(&ui_font_body, NAME_X, ty, room, name, tc);
	if (kind == UI_KIND_FOLDER) ui_icon(ic_chevron, right_edge - 10, y + 5, rc);
	else if (right && *right) ui_text_right(&ui_font_small, right_edge - 6, y + 2, right, rc);
	ui_present(0, y, right_edge, UI_ROW_H);
}

void ui_list_empty(const char *msg, int right_edge)
{
	ui_bg(0, UI_LIST_Y, right_edge, UI_ROWS * UI_ROW_H);
	ui_text_center(&ui_font_body, right_edge / 2, UI_LIST_Y + 50, msg, UI_DIM);
	ui_present(0, UI_LIST_Y, right_edge, UI_ROWS * UI_ROW_H);
}

void ui_scrollbar(u32 offset, u32 total, int right_edge)
{
	int x = right_edge - 3, h = UI_ROWS * UI_ROW_H - 4, y = UI_LIST_Y + 2;
	ui_bg(right_edge - UI_SB_W, UI_LIST_Y, UI_SB_W, UI_ROWS * UI_ROW_H);
	if (total > UI_ROWS) {
		int th = h * UI_ROWS / total; if (th < 8) th = 8;
		int ty = y + (h - th) * offset / (total - UI_ROWS);
		ui_shade(x, y, 2, h, UI_LINE, 12);
		ui_fill(x, ty, 2, th, UI_DIM);
	}
	ui_present(right_edge - UI_SB_W, UI_LIST_Y, UI_SB_W, UI_ROWS * UI_ROW_H);
}

// ---- box art -----------------------------------------------------------------

// Rounds the corners of whatever is at (x, y, w, h) into the page background.
static void round_corners(int x, int y, int w, int h, int r)
{
	for (int j = 0; j < r; j++)
		for (int i = 0; i < r; i++) {
			// coverage of the rounded shape at this corner pixel, on a 4x4 grid
			int n = 0;
			for (int sy = 0; sy < 4; sy++)
				for (int sx = 0; sx < 4; sx++) {
					int px = r * 8 - (i * 8 + sx * 2 + 1), py = r * 8 - (j * 8 + sy * 2 + 1);
					if (px < 0 || py < 0 || px * px + py * py <= r * r * 64) n++;
				}
			if (n == 16) continue;
			int xs[2] = { x + i, x + w - 1 - i }, ys[2] = { y + j, y + h - 1 - j };
			for (int a = 0; a < 2; a++)
				for (int b = 0; b < 2; b++) {
					u16 *p = ui_buf + ys[b] * UI_W + xs[a];
					*p = ui_mix(bg_at(ys[b]), *p, n);
				}
		}
}

void ui_art_card(const u16 *art, int kind, const char *name, const char *code, u32 size)
{
	const int x = UI_ART_X, y = UI_LIST_Y + 3, w = UI_W - UI_ART_X - 2;
	ui_bg(x - 2, UI_LIST_Y, UI_W - x + 2, UI_ROWS * UI_ROW_H);
	if (art) {
		ui_blit(art, x, y, 120, 80);
		round_corners(x, y, 120, 80, 6);
	} else {
		ui_rrect(x, y, 120, 80, 6, UI_CARD, 16);
		icon_scaled(kind_icon(kind), x + 60 - 18, y + 18, 3, kind_color(kind));
		ui_text_center(&ui_font_small, x + 60, y + 58, kind == UI_KIND_FOLDER ? "Folder" : "No box art", UI_DIM);
	}
	if (name) {
		char t[100];
		strncpy(t, name, 99); t[99] = 0;
		char *dot = strrchr(t, '.');
		if (dot && kind != UI_KIND_FOLDER) *dot = 0;
		ui_text_fit(&ui_font_bold, x + 1, y + 84, w - 2, t, UI_TEXT);
	}
	char meta[40] = "";
	if (code && code[0]) { strncpy(meta, code, 4); meta[4] = 0; }
	if (size) {
		char s[16];
		ui_size_text(size, s);
		if (meta[0]) strcat(meta, "  \x7f  ");    // separator drawn below
		strcat(meta, s);
	}
	if (meta[0]) {
		char *sep = strchr(meta, 0x7f);
		if (sep) {
			*sep = 0;
			int w1 = ui_text(&ui_font_small, x + 1, y + 100, meta, UI_DIM);
			ui_fill(x + 1 + w1 + 1, y + 106, 2, 2, UI_FAINT);
			ui_text(&ui_font_small, x + 1 + w1 + 5, y + 100, sep + 1, UI_DIM);
		}
		else ui_text(&ui_font_small, x + 1, y + 100, meta, UI_DIM);
	}
	ui_present(x - 2, UI_LIST_Y, UI_W - x + 2, UI_ROWS * UI_ROW_H);
}

// ---- dialogs -------------------------------------------------------------------

void ui_dialog(int x, int y, int w, int h, const char *title)
{
	ui_shade(0, 0, UI_W, UI_H, C(6, 7, 12), 9);                  // dim the page
	ui_rrect(x + 1, y + 3, w, h, 8, C(0, 0, 0), 7);             // shadow
	ui_rrect(x - 1, y - 1, w + 2, h + 2, 9, UI_LINE, 16);       // border
	ui_rrect(x, y, w, h, 8, UI_CARD, 16);
	if (title) {
		ui_text_fit(&ui_font_bold, x + 10, y + 6, w - 20, title, UI_TEXT);
		ui_shade(x + 8, y + 23, w - 16, 1, UI_LINE, 16);
	}
	ui_present_all();
}

void ui_dialog_item(int x, int y, int w, const char *label, const char *value, int selected, u16 color)
{
	ui_fill(x - 2, y, w + 4, UI_ROW_H, UI_CARD);
	u16 tc = color, vc = UI_DIM;
	if (selected) {
		ui_rrect(x, y + 1, w, UI_ROW_H - 1, 4, UI_ACCENT, 16);
		tc = UI_ON_ACCENT;
		vc = ui_mix(UI_ACCENT, UI_ON_ACCENT, 11);
	}
	int ty = y + 1 + (UI_ROW_H - ui_font_body.height) / 2;
	int vw = value && *value ? ui_text_width(&ui_font_body, value) : 0;
	ui_text_fit(&ui_font_body, x + 7, ty, w - 14 - (vw ? vw + 8 : 0), label, tc);
	if (vw) ui_text_right(&ui_font_body, x + w - 7, ty, value, vc);
	ui_present(x - 2, y, w + 4, UI_ROW_H);
}

void ui_hint(int x, int y, const char *key, const char *label)
{
	int w = keycap(x, y, key);
	ui_text(&ui_font_small, x + w + 4, y, label, UI_DIM);
}

void ui_message(const char *line1, const char *line2, u16 color)
{
	ui_bg(0, 0, UI_W, UI_H);
	ui_text_center(&ui_font_bold, UI_W / 2, line2 ? 62 : 70, line1, color);
	if (line2) ui_text_center(&ui_font_body, UI_W / 2, 80, line2, UI_DIM);
	ui_present_all();
}

void ui_toast(const char *msg, u16 color)
{
	int w = ui_text_width(&ui_font_body, msg) + 24;
	if (w > UI_W - 8) w = UI_W - 8;
	int x = (UI_W - w) / 2, y = UI_H - 24;
	ui_rrect(x + 1, y + 2, w, 18, 9, C(0, 0, 0), 8);
	ui_rrect(x, y, w, 18, 9, UI_CARD, 16);
	ui_fill(x + 9, y + 7, 4, 4, color);
	ui_text_fit(&ui_font_body, x + 17, y + 2, w - 24, msg, UI_TEXT);
	ui_present(x, y, w + 2, 20);
}

// ---- boot ------------------------------------------------------------------------

void ui_boot(const char *status, int progress)
{
	ui_vgrad(0, 0, UI_W, UI_H, C(22, 18, 36), C(10, 12, 20), 0, UI_H);
	// A cartridge mark: the GBA icon, large, in the accent colour.
	icon_scaled(ic_gba, UI_W / 2 - 24, 30, 4, UI_ACCENT);
	ui_text_center(&ui_font_title, UI_W / 2, 78, "EZ-FLASH Omega", UI_TEXT);
	ui_text_center(&ui_font_small, UI_W / 2, 98, "DEFINITIVE EDITION", UI_DIM);
	if (status) ui_text_center(&ui_font_body, UI_W / 2, 122, status, UI_DIM);
	if (progress >= 0) {
		ui_rrect(70, 140, 100, 4, 2, UI_LINE, 16);
		if (progress) ui_rrect(70, 140, progress > 100 ? 100 : progress, 4, 2, UI_ACCENT, 16);
	}
	ui_present_all();
}

// ---- loading ---------------------------------------------------------------------

void ui_loading(int kind, const char *name, const char *status)
{
	ui_vgrad(0, 0, UI_W, UI_H, C(22, 18, 36), C(10, 12, 20), 0, UI_H);
	icon_scaled(kind_icon(kind), UI_W / 2 - 18, 34, 3, kind_color(kind));
	if (name) {
		char t[100];
		strncpy(t, name, 99); t[99] = 0;
		char *dot = strrchr(t, '.');
		if (dot && kind != UI_KIND_FOLDER) *dot = 0;
		int w = ui_text_width(&ui_font_bold, t);
		if (w > 220) ui_text_fit(&ui_font_bold, 10, 74, 220, t, UI_TEXT);
		else ui_text(&ui_font_bold, (UI_W - w) / 2, 74, t, UI_TEXT);
	}
	if (status) ui_text_center(&ui_font_body, UI_W / 2, 94, status, UI_DIM);
	ui_rrect(50, 120, 140, 4, 2, UI_LINE, 16);
	ui_present_all();
}

void ui_progress(u32 done, u32 total, const char *label)
{
	ui_vgrad(40, 112, 160, 28, C(22, 18, 36), C(10, 12, 20), 0, UI_H);
	ui_rrect(50, 120, 140, 4, 2, UI_LINE, 16);
	int w = total ? (int)(done * 140ULL / total) : 0;
	if (w > 0) ui_rrect(50, 120, w < 4 ? 4 : w, 4, 2, UI_ACCENT, 16);
	if (label) ui_text_center(&ui_font_small, UI_W / 2, 127, label, UI_FAINT);
	ui_present(40, 112, 160, 28);
}

// The status line of the loading screen ("Checking save file", ...).
void ui_status(const char *msg)
{
	ui_vgrad(0, 90, UI_W, 18, C(22, 18, 36), C(10, 12, 20), 0, UI_H);
	if (msg) ui_text_center(&ui_font_body, UI_W / 2, 94, msg, UI_DIM);
	ui_present(0, 90, UI_W, 18);
}
