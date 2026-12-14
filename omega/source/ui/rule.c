#include <string.h>
#include "rule.h"

#define GAP      16          // between two names
#define SEL_W    200         // the chosen name is cut to this
#define TICK     28          // short ticks; every fourth is long
#define NAME_LEN 100

#define FAST IWRAM_CODE ARM_CODE

#define MAXV     16          // names that can be on screen in one scale

typedef struct { char t[NAME_LEN]; s16 x, w, full; u8 front; } Spot;
typedef struct {
	int on, base, boundary, up, off, n;
	Spot v[MAXV];
} Scale;

// EWRAM is full, so the layouts borrow the end of the kernel's 128 KB
// off-screen buffer, past the 75 KB the screen uses. Only game loading
// writes there, and the browser lays both scales out afresh each time it
// comes back on screen.
extern u8 pReadCache[];
#define sc ((Scale *)(pReadCache + UI_W * UI_H * 2))
_Static_assert(UI_W * UI_H * 2 + 2 * sizeof(Scale) <= 0x20000, "layouts don't fit after the screen");

static int name_w(const char *s, int fitted)
{
	int w = ui_name_w(s);
	return fitted && w > SEL_W ? SEL_W : w;
}

static void put(int k, const char *t, int x, int fit, int front, int full)
{
	if (sc[k].n >= MAXV) return;
	Spot *p = &sc[k].v[sc[k].n++];
	int i = 0;
	for (; i < NAME_LEN - 1 && t[i]; i++) p->t[i] = t[i];
	p->t[i] = 0;
	p->x = x; p->w = fit; p->front = front; p->full = full;
}

// One name, centred on its x; measured once, in rule_layout.
static void spot(const Spot *p, int base, int w, u16 c)
{
	if (p->full <= w) ui_text(UI_NAME, p->x - p->full / 2, base - UI_NAME->ascent, p->t, c);
	else ui_name_fit(p->x, base, w, p->t, c, 1);
}

void rule_layout(int k, const RuleScale *s, int base, int boundary, int up)
{
	char buf[NAME_LEN];
	sc[k].on = s != 0; sc[k].n = 0;
	if (!s) return;
	sc[k].base = base; sc[k].boundary = boundary; sc[k].up = up;

	// ticks on a fixed grid that scrolls with the scale
	int off = (int)((s->pos * TICK * 4) >> 8) % (TICK * 4);
	if (off < 0) off += TICK * 4;
	sc[k].off = off;

	int n = s->count;
	if (n <= 0) return;

	// names: each keeps its own width, GAP apart; positions are measured from
	// item f (the one at or just before pos) and slid by the fraction
	int f = s->pos >> 8, fr = s->pos & 255;
	if (f < 0) { f = 0; fr = 0; }
	if (f >= n) { f = n - 1; fr = 0; }
	int near = (s->pos + 128) >> 8;
	if (near < 0) near = 0;
	if (near >= n) near = n - 1;

	int wf = name_w(s->name(f, buf, NAME_LEN), f == s->sel);
	int step = 0;
	if (f + 1 < n) step = wf / 2 + GAP + name_w(s->name(f + 1, buf, NAME_LEN), f + 1 == s->sel) / 2;
	int at = (step * fr) >> 8;

	// right of f
	int c = 0, w = wf;
	for (int i = f; i < n; i++) {
		const char *t = s->name(i, buf, NAME_LEN);
		int full = ui_name_w(t), wi = i == s->sel && full > SEL_W ? SEL_W : full;
		if (i > f) c += w / 2 + GAP + wi / 2;
		w = wi;
		int x = UI_CX + c - at;
		if (x - wi / 2 > UI_W) break;
		put(k, t, x, i == s->sel || i == near ? SEL_W : 999, i == near, full);
	}
	// left of f
	c = 0; w = wf;
	for (int i = f - 1; i >= 0; i--) {
		const char *t = s->name(i, buf, NAME_LEN);
		int full = ui_name_w(t), wi = i == s->sel && full > SEL_W ? SEL_W : full;
		c -= w / 2 + GAP + wi / 2;
		w = wi;
		int x = UI_CX + c - at;
		if (x + wi / 2 < 0) break;
		put(k, t, x, i == s->sel || i == near ? SEL_W : 999, i == near, full);
	}
}

// c scaled by keep/16, all three channels at once
static inline __attribute__((always_inline)) u16 dim(u16 c, int keep)
{
	u32 x = (c | (c << 16)) & 0x03E07C1F;
	x = ((x * keep) >> 4) & 0x03E07C1F;
	return (u16)(x | (x >> 16));
}

static FAST __attribute__((noinline)) void fade_rows(int y0, int y1)
{
	for (int y = y0; y < y1; y++) {
		u16 *row = ui_buf + y * UI_W;
		for (int x = 0; x < 16; x++) { row[x] = 0; row[UI_W - 1 - x] = 0; }
		for (int x = 16; x < 48; x++) {
			int keep = (x - 16) >> 1;                 // 0 .. 15 of 16
			u16 *l = row + x, *r = row + UI_W - 1 - x;
			if (*l) *l = dim(*l, keep);
			if (*r) *r = dim(*r, keep);
		}
	}
}

// Does the strip hold any row of a name on baseline base?
static int in_strip(int base)
{
	int top = base - UI_NAME->ascent;
	return top < ui_y1 && top + UI_NAME->height > ui_y0;
}

FAST void rule_draw(int fy0, int fy1)
{
	for (int k = 0; k < 2; k++) {
		if (!sc[k].on) continue;
		int b = sc[k].boundary, t0 = sc[k].up ? b - 8 : b;
		if (t0 < ui_y1 && t0 + 8 > ui_y0)
			for (int j = -8; j < 16; j++) {
				int x = UI_CX + j * TICK - sc[k].off;
				if (x < 0 || x >= UI_W || x == UI_CX) continue;
				int major = ((j % 4) + 4) % 4 == 0;
				int h = major ? 8 : 4;
				ui_fill(x, sc[k].up ? b - h : b, 1, h, major ? C(90, 90, 90) : C(50, 50, 50));
			}
		if (!in_strip(sc[k].base)) continue;
		for (int i = 0; i < sc[k].n; i++)
			if (!sc[k].v[i].front) spot(&sc[k].v[i], sc[k].base, sc[k].v[i].w, UI_MUTE);
	}
	// fade only the rows that hold something: names and ticks
	for (int k = 0; k < 2; k++) {
		if (!sc[k].on) continue;
		int b = sc[k].boundary, top = sc[k].base - UI_NAME->ascent;
		int r[2][2] = { { top, top + UI_NAME->height }, { sc[k].up ? b - 8 : b, sc[k].up ? b : b + 8 } };
		for (int m = 0; m < 2; m++) {
			int y0 = r[m][0], y1 = r[m][1];
			if (y0 < fy0) y0 = fy0;
			if (y0 < ui_y0) y0 = ui_y0;
			if (y1 > fy1) y1 = fy1;
			if (y1 > ui_y1) y1 = ui_y1;
			if (y0 < y1) fade_rows(y0, y1);
		}
	}
	for (int k = 0; k < 2; k++) {
		if (!sc[k].on || !in_strip(sc[k].base)) continue;
		for (int i = 0; i < sc[k].n; i++)
			if (sc[k].v[i].front) spot(&sc[k].v[i], sc[k].base, SEL_W, UI_INK);
	}
}

void rule_line(int y, int h) { ui_fill(UI_CX, y, 1, h, UI_INK); }

void rule_dot(int cy, int a)
{
	if (a <= 0) return;
	if (a >= 16) ui_fill(UI_CX - 2, cy - 2, 5, 5, UI_BLUE);
	else ui_shade(UI_CX - 2, cy - 2, 5, 5, UI_BLUE, a);
}

int rule_spring(s32 *pos, s32 *vel, int sel)
{
	s32 t = sel << 8, d = t - *pos;
	if (!d && !*vel) return 0;
	if (d > -4 && d < 4 && *vel > -4 && *vel < 4) { *pos = t; *vel = 0; return 1; }
	*vel += (60 * d - 180 * *vel) >> 8;          // a spring a little under critical damping
	*pos += *vel;
	return 1;
}
