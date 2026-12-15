#include <string.h>
#include <gba_dma.h>
#include "ui_gfx.h"
#include <gba_base.h>

extern u8 pReadCache[];
extern const unsigned char acHZK12[];     // the kernel's GB2312 12x12 font (draw.c)

// The kernel's own off-screen buffer. Load and save routines reuse it as a
// file buffer, so the menu always redraws in full after any of them.
u16 *ui_buf = (u16 *)pReadCache;

// Rows that drawing may touch. A strip narrows them to the rows it holds.
int ui_y0 = 0, ui_y1 = UI_H;

#define FAST IWRAM_CODE ARM_CODE

// Blends two 15-bit colours, t from 0 (a) to 16 (b). Channels are spread out
// in a 32-bit word so all three are mixed with two multiplies.
static inline __attribute__((always_inline)) u16 mix(u16 a, u16 b, int t)
{
	u32 xa = (a | (a << 16)) & 0x03E07C1F;
	u32 xb = (b | (b << 16)) & 0x03E07C1F;
	u32 x = ((xa * (16 - t) + xb * t) >> 4) & 0x03E07C1F;
	return (u16)(x | (x >> 16));
}

FAST u16 ui_mix(u16 a, u16 b, int t) { return mix(a, b, t); }

static int clipr(int *x, int *y, int *w, int *h)
{
	if (*x < 0) { *w += *x; *x = 0; }
	if (*y < ui_y0) { *h -= ui_y0 - *y; *y = ui_y0; }
	if (*x + *w > UI_W) *w = UI_W - *x;
	if (*y + *h > ui_y1) *h = ui_y1 - *y;
	return *w > 0 && *h > 0;
}

FAST void ui_fill(int x, int y, int w, int h, u16 c)
{
	if (!clipr(&x, &y, &w, &h)) return;
	u32 cc = c | (c << 16);
	for (int j = y; j < y + h; j++) {
		u16 *p = ui_buf + j * UI_W + x;
		int n = w;
		if ((u32)p & 2) { *p++ = c; n--; }
		u32 *q = (u32 *)p;
		for (; n >= 2; n -= 2) *q++ = cc;
		if (n) *(u16 *)q = c;
	}
}

FAST void ui_shade(int x, int y, int w, int h, u16 c, int a)
{
	if (!clipr(&x, &y, &w, &h)) return;
	for (int j = y; j < y + h; j++) {
		u16 *p = ui_buf + j * UI_W + x;
		for (int i = 0; i < w; i++) p[i] = mix(p[i], c, a);
	}
}

void ui_vgrad(int x, int y, int w, int h, u16 top, u16 bottom, int y0, int y1)
{
	for (int j = y; j < y + h; j++) {
		// Position in 1/64 steps; rows between two steps get a checkerboard of
		// both colours, which keeps the gradient from banding.
		int tf = j <= y0 ? 0 : j >= y1 ? 1024 : ((j - y0) * 1024) / (y1 - y0);
		int lo = tf >> 6, frac = tf & 63;
		u16 c0 = ui_mix(top, bottom, lo), c1 = ui_mix(top, bottom, lo < 16 ? lo + 1 : 16);
		if (frac < 16 || c0 == c1) ui_fill(x, j, w, 1, c0);
		else if (frac > 48) ui_fill(x, j, w, 1, c1);
		else {
			int xx = x, ww = w, yy = j, hh = 1;
			if (!clipr(&xx, &yy, &ww, &hh)) continue;
			u16 *p = ui_buf + yy * UI_W + xx;
			for (int i = 0; i < ww; i++) p[i] = ((i + j) & 1) ? c1 : c0;
		}
	}
}

// Coverage (0..16) of a corner pixel at (i, j) inside a quarter circle of radius r,
// measured on a 4x4 grid.
static int corner_cover(int i, int j, int r)
{
	int n = 0;
	for (int sy = 0; sy < 4; sy++)
		for (int sx = 0; sx < 4; sx++) {
			int px = (r * 8) - (i * 8 + sx * 2 + 1);   // distance from the circle centre, in 1/8 px
			int py = (r * 8) - (j * 8 + sy * 2 + 1);
			if (px < 0 || py < 0 || px * px + py * py <= r * r * 64) n++;
		}
	return n;
}

void ui_rrect(int x, int y, int w, int h, int r, u16 c, int a)
{
	if (r * 2 > h) r = h / 2;
	if (r * 2 > w) r = w / 2;
	// Middle band and the straight parts of the top and bottom rows.
	if (a >= 16) ui_fill(x, y + r, w, h - 2 * r, c); else ui_shade(x, y + r, w, h - 2 * r, c, a);
	for (int j = 0; j < r; j++) {
		int inset = 0;
		while (inset < r && corner_cover(inset, j, r) == 0) inset++;
		for (int side = 0; side < 2; side++) {
			int yy = side ? y + h - 1 - j : y + j;
			if (yy < ui_y0 || yy >= ui_y1) continue;
			for (int i = inset; i < r; i++) {
				int cov = corner_cover(i, j, r) * a / 16;
				int xl = x + i, xr = x + w - 1 - i;
				if (xl >= 0 && xl < UI_W) ui_buf[yy * UI_W + xl] = ui_mix(ui_buf[yy * UI_W + xl], c, cov);
				if (xr >= 0 && xr < UI_W) ui_buf[yy * UI_W + xr] = ui_mix(ui_buf[yy * UI_W + xr], c, cov);
			}
			if (a >= 16) ui_fill(x + r, yy, w - 2 * r, 1, c); else ui_shade(x + r, yy, w - 2 * r, 1, c, a);
		}
	}
}

void ui_blit(const u16 *src, int x, int y, int w, int h)
{
	for (int j = 0; j < h; j++) {
		int yy = y + j;
		if (yy < ui_y0 || yy >= ui_y1) continue;
		for (int i = 0; i < w; i++) {
			int xx = x + i;
			if (xx >= 0 && xx < UI_W) ui_buf[yy * UI_W + xx] = src[j * w + i] & 0x7FFF;
		}
	}
}

void ui_icon(const char *const *rows, int x, int y, u16 c)
{
	for (int j = 0; rows[j]; j++)
		for (int i = 0; rows[j][i]; i++) {
			char ch = rows[j][i];
			int a = ch == '#' ? 16 : (ch >= '1' && ch <= '9') ? (ch - '0') * 16 / 10 : 0;
			int xx = x + i, yy = y + j;
			if (a && xx >= 0 && xx < UI_W && yy >= ui_y0 && yy < ui_y1)
				ui_buf[yy * UI_W + xx] = ui_mix(ui_buf[yy * UI_W + xx], c, a);
		}
}

// ---- text --------------------------------------------------------------

// The text colour at each cover over black, where nearly all text is: worked
// out once per colour. Two are kept, for the chosen name and the others.
static struct { u16 c, on[16]; } shades[2];
static int shade_next;
static const u16 *shades_of(u16 c)
{
	for (int k = 0; k < 2; k++) if (shades[k].c == c && shades[k].on[15] == c) return shades[k].on;
	int k = shade_next; shade_next ^= 1;
	shades[k].c = c;
	for (int a = 0; a < 16; a++) shades[k].on[a] = a == 15 ? c : mix(0, c, a + (a >> 3));
	return shades[k].on;
}

// one pixel of cover a (0..15) in c
static inline __attribute__((always_inline)) void px(u16 *p, u32 a, u16 c, const u16 *on)
{
	if (!a) return;
	if (a == 15 || !*p) { *p = on[a]; return; }
	*p = mix(*p, c, a + (a >> 3));            // 1..14 to 1..15 of 16
}

static FAST __attribute__((noinline)) void glyph(const UiFont *f, const UiGlyph *g, int x, int y, u16 c, const u16 *on, int cx0, int cx1)
{
	const u8 *b = f->bits + g->off;
	int stride = (g->w + 1) >> 1;
	int gx = x + g->x, gy = y + g->y;
	int i0 = cx0 - gx, i1 = cx1 - gx, j0 = ui_y0 - gy, j1 = ui_y1 - gy;
	if (i0 < 0) i0 = 0;
	if (i1 > g->w) i1 = g->w;
	if (j0 < 0) j0 = 0;
	if (j1 > g->h) j1 = g->h;
	// a byte holds two pixels, low nibble first: read it once for both
	for (int j = j0; j < j1; j++) {
		u16 *row = ui_buf + (gy + j) * UI_W + gx;
		const u8 *br = b + j * stride;
		int i = i0;
		if (i & 1) { px(row + i, br[i >> 1] >> 4, c, on); i++; }
		for (; i + 1 < i1; i += 2) {
			u32 byte = br[i >> 1];
			if (!byte) continue;
			px(row + i, byte & 15, c, on);
			px(row + i + 1, byte >> 4, c, on);
		}
		if (i < i1) px(row + i, br[i >> 1] & 15, c, on);
	}
}

// One GBK character from the kernel's 12x12 font (as draw.c reads it).
static void hz(const unsigned char *s, int x, int y, u16 c, int cx0, int cx1)
{
	if (s[0] < 0xA1 || s[1] < 0xA1) return;   // outside GB2312: draw nothing
	u32 loc = s[0] < 0xB0 ? ((s[0] - 0xA1) * 94 + (s[1] - 0xA1)) * 24
	                      : (9 * 94 + (s[0] - 0xB0) * 94 + (s[1] - 0xA1)) * 24;
	for (int j = 0; j < 12; j++) {
		int yy = y + j;
		if (yy < ui_y0 || yy >= ui_y1) continue;
		u16 bits = acHZK12[loc + j * 2] << 8 | acHZK12[loc + j * 2 + 1];
		for (int i = 0; i < 12; i++)
			if (bits & (0x8000 >> i)) {
				int xx = x + i;
				if (xx >= cx0 && xx < cx1) ui_buf[yy * UI_W + xx] = c;
			}
	}
}

static inline __attribute__((always_inline)) int char_adv(const UiFont *f, const unsigned char *s, int *len)
{
	if (s[0] >= 0x80 && s[1]) { *len = 2; return 12; }
	*len = 1;
	unsigned ch = s[0];
	if (ch < ' ') return 0;                    // \r, \n, tabs: nothing
	if (ch < f->first || ch >= f->first + f->count) ch = '?';
	return f->g[ch - f->first].adv;
}

// Text runs every frame of the slide rule: in IWRAM, as ARM code
FAST int ui_text_clip(const UiFont *f, int x, int y, const char *str, u16 c, int cx0, int cx1)
{
	const unsigned char *s = (const unsigned char *)str;
	const u16 *on = shades_of(c);
	int x0 = x;
	if (cx0 < 0) cx0 = 0;
	if (cx1 > UI_W) cx1 = UI_W;
	while (*s) {
		int len, adv = char_adv(f, s, &len);
		if (x >= cx1) break;
		if (x + adv + 2 > cx0) {
			if (len == 2) hz(s, x, y + (f->height - 12 + 1) / 2, c, cx0, cx1);
			else if (s[0] >= ' ') {
				unsigned ch = s[0];
				if (ch < f->first || ch >= f->first + f->count) ch = '?';
				glyph(f, &f->g[ch - f->first], x, y, c, on, cx0, cx1);
			}
		}
		x += adv;
		s += len;
	}
	return x - x0;
}

int ui_text(const UiFont *f, int x, int y, const char *s, u16 c)
{
	return ui_text_clip(f, x, y, s, c, 0, UI_W);
}

FAST int ui_text_width(const UiFont *f, const char *str)
{
	const unsigned char *s = (const unsigned char *)str;
	int w = 0, len;
	while (*s) { w += char_adv(f, s, &len); s += len; }
	return w;
}

FAST int ui_text_fit(const UiFont *f, int x, int y, int w, const char *str, u16 c)
{
	int full = ui_text_width(f, str);
	if (full <= w) return ui_text(f, x, y, str, c);
	int dots = ui_text_width(f, "...");
	const unsigned char *s = (const unsigned char *)str;
	int used = 0, len;
	while (*s) {                                // find how much fits next to "..."
		int adv = char_adv(f, s, &len);
		if (used + adv + dots > w) break;
		used += adv;
		s += len;
	}
	while (s > (const unsigned char *)str && s[-1] == ' ') { s--; used -= char_adv(f, s, &len); }
	ui_text_clip(f, x, y, str, c, x, x + used);
	ui_text(f, x + used, y, "...", c);
	return used + dots;
}

int ui_text_right(const UiFont *f, int right, int y, const char *s, u16 c)
{
	int w = ui_text_width(f, s);
	ui_text(f, right - w, y, s, c);
	return w;
}

int ui_text_center(const UiFont *f, int cx, int y, const char *s, u16 c)
{
	int w = ui_text_width(f, s);
	ui_text(f, cx - w / 2, y, s, c);
	return w;
}

// ---- to the screen -------------------------------------------------------

int ui_hold;

void ui_present(int x, int y, int w, int h)
{
	if (x < 0) { w += x; x = 0; }
	if (y < 0) { h += y; y = 0; }
	if (x + w > UI_W) w = UI_W - x;
	if (y + h > UI_H) h = UI_H - y;
	if (ui_hold || w <= 0 || h <= 0) return;
	u16 *vram = (u16 *)0x06000000;
	if (x == 0 && w == UI_W) {
		dmaCopy(ui_buf + y * UI_W, vram + y * UI_W, h * UI_W * 2);
		return;
	}
	for (int j = y; j < y + h; j++)
		dmaCopy(ui_buf + j * UI_W + x, vram + j * UI_W + x, w * 2);
}

// The strip lives in IWRAM: drawing there is several times quicker than in
// the EWRAM buffer, so screens that redraw every frame draw in strips.
static u16 strip[UI_W * UI_STRIP_H] __attribute__((aligned(4)));
static int strip_y;

void ui_strip_begin(int y, int h)
{
	if (h > UI_STRIP_H) h = UI_STRIP_H;
	strip_y = y;
	ui_buf = strip - y * UI_W;
	ui_y0 = y; ui_y1 = y + h;
	static u32 zero;                    // in RAM: DMA can't hold a fixed address in cart ROM
	DMA3COPY(&zero, strip, DMA_SRC_FIXED | DMA32 | (h * UI_W / 2));
}

void ui_strip_end(void)
{
	int h = ui_y1 - ui_y0;
	if (!ui_hold) dmaCopy(strip, (u16 *)0x06000000 + strip_y * UI_W, h * UI_W * 2);
	ui_buf = (u16 *)pReadCache;
	ui_y0 = 0; ui_y1 = UI_H;
}

void ui_present_all(void)
{
	if (!ui_hold) dmaCopy(ui_buf, (u16 *)0x06000000, UI_W * UI_H * 2);
}
