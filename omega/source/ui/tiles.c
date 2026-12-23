#include <string.h>
#include <gba_dma.h>
#include "tiles.h"
#include "ui.h"

extern const unsigned char acHZK12[];     // the kernel's GB2312 12x12 font (draw.c)

#define FAST IWRAM_CODE ARM_CODE

// Drawn first as a plain 4-bit bitmap, 104 bytes a line (two pixels a
// byte, the left one low, as in the font and in tiles), then cut into tiles.
#define LINE 104
static u32 buf32[LINE * 16 / 4];
#define buf ((u8 *)buf32)

// a byte of the font (two covers 0..15) as two colours: level 0..7 (+8 for white)
static u8 lut[2][256];
static int lut_ready;
static void make_lut(void)
{
	static const u8 level[16] = { 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 7 };
	for (int r = 0; r < 2; r++)
		for (int v = 0; v < 256; v++) {
			int a = level[v & 15], b = level[v >> 4];
			if (a) a |= r << 3;
			if (b) b |= r << 3;
			lut[r][v] = a | b << 4;
		}
	lut_ready = 1;
}

void tl_clear(void)
{
	static u32 zero;
	zero = 0;
	DMA3COPY(&zero, buf32, DMA_SRC_FIXED | DMA32 | (sizeof buf32 / 4));
}

// into tiles: tile row r, column c, its line l is 4 bytes of bitmap line r * 8 + l
FAST void tl_put(void *dst)
{
	u32 *d = (u32 *)dst;
	for (int r = 0; r < TL_ROWS; r++)
		for (int c = 0; c < TL_COLS; c++) {
			const u32 *s = buf32 + (r * 8) * (LINE / 4) + c;
			for (int l = 0; l < 8; l++) *d++ = s[l * (LINE / 4)];
		}
}

// keeps the higher of two colours in each half of a byte (they are both of one ramp)
static inline __attribute__((always_inline)) u32 merge(u32 d, u32 v)
{
	if (!d) return v;
	u32 lo = (v & 7) > (d & 7) ? v & 15 : d & 15;
	u32 hi = ((v >> 4) & 7) > ((d >> 4) & 7) ? v & 0xF0 : d & 0xF0;
	return lo | hi;
}

static FAST __attribute__((noinline)) void glyph(const UiFont *f, const UiGlyph *g, int x, int y, int ramp, int x1)
{
	const u8 *b = f->bits + g->off;
	const u8 *lt = lut[ramp];
	int stride = (g->w + 1) >> 1;
	int gx = x + g->x, gy = y + g->y;
	int w = g->w;
	if (gx + w > x1) w = x1 - gx;                  // cut at x1
	if (gx < 0 || w <= 0) return;
	int bytes = (w + 1) >> 1;
	for (int j = 0; j < g->h; j++) {
		int yy = gy + j;
		if ((unsigned)yy >= 16) continue;
		const u8 *br = b + j * stride;
		u8 *row = buf + yy * LINE + (gx >> 1);
		if (!(gx & 1)) {
			for (int i = 0; i < bytes; i++) {
				u32 v = br[i];
				if (i == bytes - 1 && (w & 1)) v &= 15;
				if (v) row[i] = merge(row[i], lt[v]);
			}
		} else {                                   // half a byte on: each byte spans two
			for (int i = 0; i < bytes; i++) {
				u32 v = br[i];
				if (i == bytes - 1 && (w & 1)) v &= 15;
				if (!v) continue;
				u32 c = lt[v];
				row[i] = merge(row[i], (c << 4) & 0xF0);
				if (c >> 4 && (gx >> 1) + i + 1 < LINE) row[i + 1] = merge(row[i + 1], c >> 4);
			}
		}
	}
}

static inline __attribute__((always_inline)) void px(int x, int y, u32 q)
{
	if ((unsigned)x >= TL_W || (unsigned)y >= 16) return;
	u8 *p = buf + y * LINE + (x >> 1);
	*p = merge(*p, x & 1 ? q << 4 : q);
}

static void hz(const unsigned char *s, int x, int y, u32 ramp, int x1)
{
	if (s[0] < 0xA1 || s[1] < 0xA1) return;
	u32 loc = s[0] < 0xB0 ? ((s[0] - 0xA1) * 94 + (s[1] - 0xA1)) * 24
	                      : (9 * 94 + (s[0] - 0xB0) * 94 + (s[1] - 0xA1)) * 24;
	for (int j = 0; j < 12; j++) {
		u16 bits = acHZK12[loc + j * 2] << 8 | acHZK12[loc + j * 2 + 1];
		for (int i = 0; i < 12; i++)
			if ((bits & (0x8000 >> i)) && x + i < x1) px(x + i, y + j, 7 | ramp);
	}
}

int tl_text(const UiFont *f, int x, int base, const char *str, int ramp, int x1)
{
	const unsigned char *s = (const unsigned char *)str;
	u32 r = ramp ? 8 : 0;
	int x0 = x, top = base - f->ascent;
	if (!lut_ready) make_lut();
	if (x1 > TL_W) x1 = TL_W;
	while (*s && x < x1) {
		if (s[0] >= 0x80 && s[1]) {
			hz(s, x, top + (f->height - 12 + 1) / 2, r, x1);
			x += 12; s += 2;
			continue;
		}
		unsigned ch = *s++;
		if (ch < ' ') continue;
		if (ch < f->first || ch >= f->first + f->count) ch = '?';
		const UiGlyph *g = &f->g[ch - f->first];
		glyph(f, g, x, top, ramp ? 1 : 0, x1);
		x += g->adv;
	}
	return x - x0;
}

int tl_fit(int x, int base, int w, const char *str, int ramp, int align)
{
	int full = ui_name_w(str);
	if (full <= w) return tl_text(UI_NAME, align == 2 ? x - full : x, base, str, ramp, TL_W);
	char t[104];
	int dots = ui_name_w("..."), used = 0, n = 0;
	const unsigned char *s = (const unsigned char *)str;
	while (s[n] && n < 96) {
		int len = s[n] >= 0x80 && s[n + 1] ? 2 : 1;
		char one[3] = { s[n], len == 2 ? s[n + 1] : 0, 0 };
		int adv = ui_name_w(one);
		if (used + adv + dots > w) break;
		used += adv; n += len;
	}
	while (n && s[n - 1] == ' ') { n--; used -= ui_name_w(" "); }
	memcpy(t, str, n);
	strcpy(t + n, "...");
	int tw = ui_name_w(t);
	return tl_text(UI_NAME, align == 2 ? x - tw : x, base, t, ramp, TL_W);
}

// Fades the pixels of columns x0 .. x1 (exclusive) of the buffer towards
// nothing, in steps of a level: x0 still full, x1 gone.
static FAST void fade_cols(int x0, int x1)
{
	if (x0 < 0) x0 = 0;
	if (x1 > TL_W) x1 = TL_W;
	int n = x1 - x0;
	if (n <= 0) return;
	for (int x = x0; x < x1; x++) {
		int k = (x1 - x) * 16 / n;                  // 16 .. 1
		int sh = x & 1 ? 4 : 0;
		u8 *p = buf + (x >> 1);
		for (int y = 0; y < 16; y++, p += LINE) {
			int v = (*p >> sh) & 15, l = v & 7;
			if (!l) continue;
			l = (l * k + 8) >> 4;
			v = l ? (v & 8) | l : 0;
			*p = (*p & ~(15 << sh)) | v << sh;
		}
	}
	int b0 = (x1 + 1) >> 1;                         // and nothing past x1
	for (int y = 0; y < 16; y++) {
		u8 *row = buf + y * LINE;
		if (x1 & 1) row[x1 >> 1] &= 0x0F;
		if (b0 < TL_W / 2) memset(row + b0, 0, TL_W / 2 - b0);
	}
}

int tl_cut(const UiFont *f, int x, int base, int w, const char *str, int ramp, int align)
{
	int full = ui_text_width(f, str);
	if (full <= w) return tl_text(f, align == 2 ? x - full : x, base, str, ramp, TL_W);
	if (align == 2) x -= w;
	tl_text(f, x, base, str, ramp, x + w + 8);
	fade_cols(x + w - 16, x + w);
	return w;
}

int tl_label(int x, int base, const char *str, int ramp, int align)
{
	char t[104];
	const char *s = str;
	int w = ui_label_w(s);
	if (w > TL_W - x) {                       // too wide: as much as fits, then "..."
		int n = strlen(s) < 96 ? strlen(s) : 96;
		memcpy(t, s, n); t[n] = 0;
		while (n > 0) {
			n -= n > 1 && (u8)t[n - 2] >= 0x80 ? 2 : 1;
			while (n > 0 && t[n - 1] == ' ') n--;
			strcpy(t + n, "...");
			if (ui_label_w(t) <= TL_W - x) break;
		}
		s = t;
		w = ui_label_w(s);
	}
	if (align == 2) x -= w;
	char one[3] = { 0, 0, 0 };
	for (; *s; s++) {
		if ((u8)*s >= 0x80 && s[1]) {
			one[0] = s[0]; one[1] = s[1]; s++;
			x += tl_text(UI_LABEL, x, base, one, ramp, TL_W) + 1;
			one[1] = 0;
			continue;
		}
		one[0] = *s >= 'a' && *s <= 'z' ? *s - 32 : *s;
		x += tl_text(UI_LABEL, x, base, one, ramp, TL_W) + 1;
	}
	return w;
}
