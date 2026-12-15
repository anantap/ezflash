#include <string.h>
#include "rule.h"

#define GAP      16          // between two names
#define LINE_W   200         // a name wider than this goes over two lines, each cut to it
#define LEAD     16          // from one line to the next
#define TICK     28          // short ticks; every fourth is long
#define NAME_LEN 100

#define FAST IWRAM_CODE ARM_CODE

#define MAXV     16          // names that can be on screen in one scale

#define KEEP     32          // names remembered per scale: a power of two, over MAXV

// Item i's name as it is drawn: its line, or two, cut to fit and their widths
// (w2 0: one line). w is the room the name takes.
typedef struct { int i; s16 w, w1, w2; char t1[NAME_LEN], t2[NAME_LEN]; } Name;
typedef struct { const Name *name; s16 x; u8 front; } Spot;
typedef struct {
	int on, base, boundary, up, off, n;
	Spot v[MAXV];
	Name names[KEEP];
} Scale;

// EWRAM is full, so the layouts borrow the end of the kernel's 128 KB
// off-screen buffer, past the 75 KB the screen uses. Only game loading
// writes there, and the browser lays both scales out afresh each time it
// comes back on screen.
extern u8 pReadCache[];
#define sc ((Scale *)(pReadCache + UI_W * UI_H * 2))
_Static_assert(UI_W * UI_H * 2 + 2 * sizeof(Scale) <= 0x20000, "layouts don't fit after the screen");

int rule_split;

void rule_forget(int k)
{
	for (int i = 0; i < KEEP; i++) sc[k].names[i].i = -1;
}

// Cuts a line that is too wide, ending it in "...". Returns its width.
static int fit(char *t)
{
	int w = ui_name_w(t), dots = ui_name_w("...");
	if (w <= LINE_W) return w;
	int i = 0, used = 0;
	while (t[i]) {
		char one[3] = { t[i], 0, 0 };
		if ((u8)t[i] >= 0x80) one[1] = t[i + 1];     // a Chinese character: two bytes
		int adv = ui_name_w(one);
		if (used + adv + dots > LINE_W || i > NAME_LEN - 6) break;
		used += adv;
		i += one[1] ? 2 : 1;
	}
	while (i && t[i - 1] == ' ') i--;
	strcpy(t + i, "...");
	return ui_name_w(t);
}

// Splits a name at its " - " if it has one (the dash goes), else at the space
// nearest the middle. One with neither stays on one line.
static void split(Name *m)
{
	char *t = m->t1, *d = strstr(t, " - ");
	int cut = 0, next = 0;
	if (d) { cut = d - t; next = cut + 3; }
	else {
		int mid = strlen(t) / 2, best = NAME_LEN;
		for (int i = 1; t[i]; i++) {
			int off = i < mid ? mid - i : i - mid;
			if (t[i] == ' ' && off < best) { best = off; cut = i; next = i + 1; }
		}
	}
	if (!cut || !t[next]) return;
	strcpy(m->t2, t + next);
	t[cut] = 0;
}

// Item i's name. Reading, measuring and splitting it takes a while, and the
// same few names are on screen frame after frame, so they are remembered.
static const Name *name_of(int k, const RuleScale *s, int i)
{
	Name *m = &sc[k].names[i & (KEEP - 1)];
	if (m->i == i) return m;
	const char *t = s->name(i, m->t1, NAME_LEN);
	if (t != m->t1) { strncpy(m->t1, t, NAME_LEN - 1); m->t1[NAME_LEN - 1] = 0; }
	m->i = i;
	m->t2[0] = 0;
	// folders stay on one line: the ticks are right under them
	if (k == 1 && (ui_name_w(m->t1) > LINE_W || (rule_split && strstr(m->t1, " - ")))) split(m);
	m->w1 = fit(m->t1);
	m->w2 = m->t2[0] ? fit(m->t2) : 0;
	m->w = m->w1 > m->w2 ? m->w1 : m->w2;
	return m;
}

// One line, centred on x. Only x0..x1 is drawn.
static void line(const char *t, int x, int w, int base, u16 c, int x0, int x1)
{
	int top = base - UI_NAME->ascent;
	if (top >= ui_y1 || top + UI_NAME->height <= ui_y0) return;
	ui_text_clip(UI_NAME, x - w / 2, top, t, c, x0, x1);
}

static void spot(const Spot *p, int base, u16 c, int x0, int x1)
{
	const Name *m = p->name;
	line(m->t1, p->x, m->w1, base, c, x0, x1);
	if (m->w2) line(m->t2, p->x, m->w2, base + LEAD, c, x0, x1);
}

int rule_two_lines(int k)
{
	for (int i = 0; sc[k].on && i < sc[k].n; i++) if (sc[k].v[i].front) return sc[k].v[i].name->w2 != 0;
	return 0;
}

void rule_layout(int k, const RuleScale *s, int base, int boundary, int up)
{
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

	int wf = name_of(k, s, f)->w;
	int step = f + 1 < n ? wf / 2 + GAP + name_of(k, s, f + 1)->w / 2 : 0;
	int at = (step * fr) >> 8;

	// right of f, then left of it
	for (int dir = 1; dir >= -1; dir -= 2) {
		int c = 0, w = wf;
		for (int i = dir > 0 ? f : f - 1; i >= 0 && i < n && sc[k].n < MAXV; i += dir) {
			const Name *m = name_of(k, s, i);
			if (i != f) c += dir * (w / 2 + GAP + m->w / 2);
			w = m->w;
			int x = UI_CX + c - at;
			if (dir > 0 ? x - w / 2 > UI_W : x + w / 2 < 0) break;
			Spot *p = &sc[k].v[sc[k].n++];
			p->name = m; p->x = x; p->front = i == near;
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

// Nothing is drawn in the outer 16 px; the next 32 fade, two pixels a step.
static FAST __attribute__((noinline)) void fade_rows(int y0, int y1)
{
	for (int y = y0; y < y1; y++) {
		u32 *l = (u32 *)(ui_buf + y * UI_W + 16), *r = (u32 *)(ui_buf + y * UI_W + UI_W - 18);
		for (int keep = 0; keep < 16; keep++, l++, r--) {
			u32 v = *l;
			if (v) *l = dim(v & 0xFFFF, keep) | (u32)dim(v >> 16, keep) << 16;
			v = *r;
			if (v) *r = dim(v & 0xFFFF, keep) | (u32)dim(v >> 16, keep) << 16;
		}
	}
}

// Does the strip hold any row of a name on baseline base?
static int in_strip(int base)
{
	int top = base - UI_NAME->ascent;
	return top < ui_y1 && top + UI_NAME->height + (base > UI_H / 2 ? LEAD : 0) > ui_y0;
}

FAST void rule_draw(int fy0, int fy1)
{
	for (int k = 0; k < 2; k++) {
		if (!sc[k].on) continue;
		int b = sc[k].boundary, t0 = sc[k].up ? b - 8 : b;
		if (t0 < ui_y1 && t0 + 8 > ui_y0)
			for (int j = -8; j < 16; j++) {
				int x = UI_CX + j * TICK - sc[k].off;
				if (x < 16 || x >= UI_W - 16 || x == UI_CX) continue;
				int major = ((j % 4) + 4) % 4 == 0;
				int h = major ? 8 : 4;
				ui_fill(x, sc[k].up ? b - h : b, 1, h, major ? C(90, 90, 90) : C(50, 50, 50));
			}
		if (!in_strip(sc[k].base)) continue;
		for (int i = 0; i < sc[k].n; i++)
			if (!sc[k].v[i].front) spot(&sc[k].v[i], sc[k].base, UI_MUTE, 16, UI_W - 16)   /* the rest fades to black */;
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
			if (sc[k].v[i].front) spot(&sc[k].v[i], sc[k].base, UI_INK, 0, UI_W);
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
