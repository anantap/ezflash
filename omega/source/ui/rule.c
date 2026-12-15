#include <string.h>
#include "rule.h"

#define GAP      16          // between two names
#define LINE_W   200         // a line is cut to this
#ifndef WRAP_W
#define WRAP_W   200         // a name wider than this goes over two lines
#endif
#define LEAD     16          // from one line to the next
#define TICK     28          // short ticks; every fourth is long
#define NAME_LEN 100

#define FAST IWRAM_CODE ARM_CODE

#define MAXV     16          // names that can be on screen in one scale

// A name on one line (w2 0) or two: t holds both, the second from t[two].
typedef struct { char t[NAME_LEN]; s16 x, w1, w2; u8 two, front; } Spot;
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

int rule_split;

// Splits a name that is too wide, in place: at its " - " if it has one (the
// dash goes), else at the space nearest the middle. Returns the width it
// takes (lines 1: it stays on one, as folders do); w1, w2 are the lines' own widths, two where the second starts.
static int wrap(char *t, int lines, int *w1, int *w2, int *two)
{
	int full = ui_name_w(t), cut = 0, next = 0;
	*w1 = full; *w2 = 0; *two = 0;
	char *d = lines > 1 ? strstr(t, " - ") : 0;
	if (full <= WRAP_W && !rule_split) d = 0;
	if (d || (lines > 1 && full > WRAP_W)) {
		if (d) { cut = d - t; next = cut + 3; }
		else {
			int mid = strlen(t) / 2, best = NAME_LEN;
			for (int i = 1; t[i]; i++) {
				int off = i < mid ? mid - i : i - mid;
				if (t[i] == ' ' && off < best) { best = off; cut = i; next = i + 1; }
			}
		}
		if (cut && t[next]) {
			t[cut] = 0;
			*two = next;
			*w1 = ui_name_w(t);
			*w2 = ui_name_w(t + next);
		}
	}
	int w = *w1 > *w2 ? *w1 : *w2;
	return w > LINE_W ? LINE_W : w;
}

static void put(int k, const char *t, int x, int front, int w1, int w2, int two)
{
	if (sc[k].n >= MAXV) return;
	Spot *p = &sc[k].v[sc[k].n++];
	memcpy(p->t, t, NAME_LEN);
	p->x = x; p->w1 = w1; p->w2 = w2; p->two = two; p->front = front;
}

static void line(const char *t, int x, int w, int base, u16 c)
{
	if (base - UI_NAME->ascent >= ui_y1 || base - UI_NAME->ascent + UI_NAME->height <= ui_y0) return;
	if (w <= LINE_W) ui_text(UI_NAME, x - w / 2, base - UI_NAME->ascent, t, c);
	else ui_name_fit(x, base, LINE_W, t, c, 1);
}

// One name, its lines centred on its x; measured once, in rule_layout.
static void spot(const Spot *p, int base, u16 c)
{
	line(p->t, p->x, p->w1, base, c);
	if (p->two) line(p->t + p->two, p->x, p->w2, base + LEAD, c);
}

int rule_two_lines(int k)
{
	for (int i = 0; sc[k].on && i < sc[k].n; i++) if (sc[k].v[i].front) return sc[k].v[i].two != 0;
	return 0;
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

	int w1, w2, two;
	const char *nm = s->name(f, buf, NAME_LEN);
	if (nm != buf) { strncpy(buf, nm, NAME_LEN - 1); buf[NAME_LEN - 1] = 0; }
	int wf = wrap(buf, k + 1, &w1, &w2, &two);
	int step = 0;
	if (f + 1 < n) {
		char next[NAME_LEN];
		int a, b, t;
		nm = s->name(f + 1, next, NAME_LEN);
		if (nm != next) { strncpy(next, nm, NAME_LEN - 1); next[NAME_LEN - 1] = 0; }
		step = wf / 2 + GAP + wrap(next, k + 1, &a, &b, &t) / 2;
	}
	int at = (step * fr) >> 8;

	// right of f, then left of it
	for (int dir = 1; dir >= -1; dir -= 2) {
		int c = 0, w = wf;
		for (int i = dir > 0 ? f : f - 1; i >= 0 && i < n; i += dir) {
			const char *t = s->name(i, buf, NAME_LEN);
			if (t != buf) { strncpy(buf, t, NAME_LEN - 1); buf[NAME_LEN - 1] = 0; }
			int wi = wrap(buf, k + 1, &w1, &w2, &two);
			if (i != f) c += dir * (w / 2 + GAP + wi / 2);
			w = wi;
			int x = UI_CX + c - at;
			if (dir > 0 ? x - wi / 2 > UI_W : x + wi / 2 < 0) break;
			put(k, buf, x, i == near, w1, w2, two);
		}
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
	return top < ui_y1 && top + UI_NAME->height + LEAD > ui_y0;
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
			if (!sc[k].v[i].front) spot(&sc[k].v[i], sc[k].base, UI_MUTE);
	}
	// fade only the rows that hold something: names and ticks
	for (int k = 0; k < 2; k++) {
		if (!sc[k].on) continue;
		int b = sc[k].boundary, top = sc[k].base - UI_NAME->ascent;
		int r[2][2] = { { top, top + UI_NAME->height + (k ? LEAD : 0) }, { sc[k].up ? b - 8 : b, sc[k].up ? b : b + 8 } };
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
			if (sc[k].v[i].front) spot(&sc[k].v[i], sc[k].base, UI_INK);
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
