#include <gba_base.h>
#include <gba_dma.h>
#include <stdio.h>
#include <string.h>
#include "ff.h"
#include "art.h"
#if defined(EZ_SIM) || defined(EZ_PERF)
#define EZ_TIMING
#endif

extern u8 pReadCache[];
u32 Check_file_type(TCHAR *pfilename);

// The picture as read: a 54 byte header, then 120 x 80 GBA colours, top row
// first. Past the favourites, in the part of the file buffer the launcher
// keeps.
#define RAW       (pReadCache + 0x19400)
#define RAW_SIZE  0x4B38
#define PIX       ((const u16 *)(RAW + 54))
#define W 120
#define H 80

// Work space: the part of the buffer that the kernel's own screens draw in,
// free while the launcher runs (they clear it before they draw).
#define S_COUNT   ((u16 *)(pReadCache + 0x0000))      // per colour (4 bits a channel): how many
#define S_LUT     ((u8 *)(pReadCache + 0x2000))       // per colour: its palette entry, 0xFF not yet
#define S_CHIST   ((u16 *)(pReadCache + 0x3000))      // how many colours are used n times
#define S_SUM     ((u32 *)(pReadCache + 0x3800))      // per entry: red, green, blue, pixels
#define S_FIL     ((FIL *)(pReadCache + 0x5400))
#define NPAL      224
_Static_assert(sizeof(FIL) <= 0xC00, "the file fits");

static u8 pal_r[NPAL], pal_g[NPAL], pal_b[NPAL];
static s16 S_ERR[2 * 3 * 128];             // two rows of error, 3 x 128 each, in 1/16: in fast RAM
static int npal;

enum { ST_IDLE, ST_ROM, ST_OPEN, ST_READ, ST_HIST, ST_PICK, ST_SUM, ST_DITHER, ST_READY, ST_NONE, ST_FILL };
static int st = ST_IDLE;
#ifdef EZ_TIMING
extern volatile u32 sim_vbl;
// sim_art[st]: the frame each state was reached in; [5] a dithered row's
// lines at most, [9] fill steps, [11] a fill step's lines at most, [12] calls
// in ST_FILL; [0], [13] .. [15] set by the launcher (a press, settled, still,
// the art showing)
volatile u32 sim_art[16];
#define AT(x) (sim_art[x] = sim_vbl)
#else
#define AT(x) ((void)0)
#endif
static char want_path[300];
static int want_side;
static char raw_path[300];                 // the picture in RAW is this game's
static int raw_ok;
static int conv_side = -1;                 // what the strip's tiles hold
static int file_open;
static UINT got;
static int row;                            // where a pass over the picture is
static u16 kcol[W];                        // the fade: 0 .. 256 per column

// Game codes already read, so going back to a game opens nothing: the
// path's hash and its code (0: none). Opening a ROM in a big folder can take
// a few frames.
#define CODES 64
static u32 code_hash[CODES], code_val[CODES];
static int code_next;
static u32 hash(const char *s) { u32 h = 2166136261u; while (*s) h = (h ^ (u8)*s++) * 16777619u; return h | 1; }

static int lines(void) { return ((*(vu16 *)0x04000006) + 228 - 160) % 228; }

static void close_file(void) { if (file_open) { f_close(S_FIL); file_open = 0; } }

// the game's code: from the cache, or read from its header (and kept)
static int game_code(const char *path, char *code, int may_open)
{
	u32 h = hash(path);
	for (int k = 0; k < CODES; k++)
		if (code_hash[k] == h) { memcpy(code, &code_val[k], 4); return code_val[k] ? 1 : 0; }
	if (!may_open) return -1;
	int ok = 0;
	if (f_open(S_FIL, path, FA_READ) == FR_OK) {
		if (f_lseek(S_FIL, 0xAC) == FR_OK && f_read(S_FIL, code, 4, &got) == FR_OK && got == 4) ok = 1;
		f_close(S_FIL);
	}
	for (int k = 0; k < 4 && ok; k++) {
		int c = (u8)code[k];
		if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))) ok = 0;
	}
	code_hash[code_next] = h;
	if (ok) memcpy(&code_val[code_next], code, 4); else code_val[code_next] = 0;
	code_next = (code_next + 1) % CODES;
	return ok;
}

int art_prefetch(const char *path)
{
	char code[4];
	if (!path || !path[0] || file_open) return 1;
	const char *f = strrchr(path, '/');
	if (Check_file_type((TCHAR *)(f ? f + 1 : path)) != 0) return 1;
	if (game_code(path, code, 0) >= 0) return 1;
	if (lines() > 40) return 0;
	game_code(path, code, 1);
	return 1;
}

void art_reset(void) { conv_side = -1; if (st == ST_READY) st = ST_IDLE; }

int art_state(void)
{
	if (!want_path[0] || st == ST_NONE) return ART_NONE;
	return st == ST_READY ? ART_READY : ART_BUSY;
}

void art_want(const char *path, int side)
{
	if (!path) path = "";
	if (!strcmp(path, want_path) && side == want_side && st != ST_IDLE) return;
	close_file();
	strncpy(want_path, path, sizeof want_path - 1);
	want_side = side;
	if (!path[0]) { st = ST_IDLE; return; }
	if (raw_ok && !strcmp(raw_path, path)) {
		st = conv_side == side ? ST_READY : ST_HIST;
		row = 0;
		return;
	}
	const char *f = strrchr(path, '/');
	st = Check_file_type((TCHAR *)(f ? f + 1 : path)) == 0 ? ST_ROM : ST_NONE;   // GBA games only
}

// The picture's place, as the PSP launcher has it: its middle in the middle
// of its half, 16 px outwards (at twice the size it is as wide as the whole
// screen), and black for the 27 % of the half nearest the names, coming in
// over the next 50 %. x0: where the picture starts on its screen.
#define X0_LIST 76
#define X0_HOME (-76)
static void make_fade(int side)
{
	for (int x = 0; x < W; x++) {
		int k = 256;
		if (side >= 0) {
			int sx = (side == ART_LIST ? X0_LIST : X0_HOME) + 2 * x + 1;   // the column's middle, on its screen
			int at = side == ART_LIST ? sx - 120 : 120 - sx;                // into the half from the names, 0 .. 120
			if (at <= 0 || at >= 120) k = 0;                                // outside its half
			else {
				k = (at * 256 / 120 - 69) * 2;                              // (at - .27) / .5
				k = k < 0 ? 0 : k > 256 ? 256 : k;
			}
		}
		kcol[x] = k;
	}
}

static inline __attribute__((always_inline)) u32 faded(u16 c, int k, int *r, int *g, int *b)
{
	*r = ((c & 31) * k) >> 8;
	*g = (((c >> 5) & 31) * k) >> 8;
	*b = (((c >> 10) & 31) * k) >> 8;
	return (*r >> 1) << 8 | (*g >> 1) << 4 | (*b >> 1);
}

static IWRAM_CODE ARM_CODE __attribute__((noinline)) int nearest(int r, int g, int b)
{
	int best = 0, bd = 0x7FFFFFFF;
	for (int k = 0; k < npal; k++) {
		int dr = r - pal_r[k], dg = g - pal_g[k], db = b - pal_b[k];
		int d = 3 * dr * dr + 4 * dg * dg + 2 * db * db;
		if (d < bd) { bd = d; best = k; }
	}
	return best;
}

// pixel x, y of the picture, as a byte in the 8-bit tiles from tile t:
// sprites of 64 x 64 for the top 64 rows, 64 x 32 under them
static inline __attribute__((always_inline)) u32 tile_byte(int t, int x, int y)
{
	int base = y < 64 ? t + (x >> 6) * 128 : t + 256 + (x >> 6) * 64;
	int ly = y & 63, lx = x & 63;
	return base * 32 + ((ly >> 3) * 8 + (lx >> 3)) * 64 + (ly & 7) * 8 + (lx & 7);
}

// one row, dithered, into the tiles from t
static IWRAM_CODE ARM_CODE __attribute__((noinline)) void dither_row(int y, int t)
{
	s16 *cur = S_ERR + (y & 1) * 3 * 128, *nxt = S_ERR + (~y & 1) * 3 * 128;
	for (int k = 0; k < 3 * 128; k++) nxt[k] = 0;
	const u16 *src = PIX + y * W;
	u8 *lut = S_LUT;
	u16 pair = 0;
	vu16 *vram = (vu16 *)0x06010000;
	for (int x = 0; x < W; x++) {
		int k = kcol[x], idx = 0;
		if (k) {
			int r, g, b;
			faded(src[x], k, &r, &g, &b);
			s16 *e = cur + 3 * (x + 1);
			int R = r * 16 + e[0], G = g * 16 + e[1], B = b * 16 + e[2];
			R = R < 0 ? 0 : R > 31 * 16 ? 31 * 16 : R;
			G = G < 0 ? 0 : G > 31 * 16 ? 31 * 16 : G;
			B = B < 0 ? 0 : B > 31 * 16 ? 31 * 16 : B;
			u32 bin = (R >> 5) << 8 | (G >> 5) << 4 | (B >> 5);
			int s = lut[bin];
			if (s == 0xFF) s = lut[bin] = nearest(((R >> 5) << 1) | 1, ((G >> 5) << 1) | 1, ((B >> 5) << 1) | 1);
			int er = R - pal_r[s] * 16, eg = G - pal_g[s] * 16, eb = B - pal_b[s] * 16;
			e[3] += er * 7 >> 4; e[4] += eg * 7 >> 4; e[5] += eb * 7 >> 4;
			s16 *n = nxt + 3 * x;                               // x - 1, x, x + 1 of the next row
			n[0] += er * 3 >> 4; n[1] += eg * 3 >> 4; n[2] += eb * 3 >> 4;
			n[3] += er * 5 >> 4; n[4] += eg * 5 >> 4; n[5] += eb * 5 >> 4;
			n[6] += er >> 4;     n[7] += eg >> 4;     n[8] += eb >> 4;
			idx = ART_PAL0 + s;
		}
		if (x & 1) vram[tile_byte(t, x - 1, y) >> 1] = pair | idx << 8;
		else pair = idx;
	}
}

// Every other colour's entry: the nearest of the 224, found for all 4096 at
// once by spreading them out over the colour cube, a channel at a time (see
// fill_step). The distances go where the counts were.
#define S_DIST S_COUNT
static void fill_start(void)
{
	for (int k = 0; k < 4096; k++) S_DIST[k] = S_LUT[k] == 0xFF ? 0xFFFF : 0;
}
// One channel's pass over half the cube's lines along it: each colour takes
// the entry of its neighbour along the line if that is nearer, forwards and
// back. After all three channels each colour has its nearest by distance
// along the channels (7 a step of red, 8 of green, 6 of blue).
static IWRAM_CODE ARM_CODE __attribute__((noinline)) void fill_step(int k)
{
	static const int stride[3] = { 1, 16, 256 }, other[3][2] = { { 16, 256 }, { 1, 256 }, { 1, 16 } }, cost[3] = { 6, 8, 7 };
	int ax = k >> 1, st = stride[ax], w = cost[ax], o1 = other[ax][0], o2 = other[ax][1];
	u16 *D = S_DIST;
	u8 *L = S_LUT;
	for (int a = (k & 1) * 8; a < (k & 1) * 8 + 8; a++)
		for (int c = 0; c < 16; c++) {
			int base = a * o1 + c * o2;
			u32 prev = D[base];
			for (int i = 1, p = base + st; i < 16; i++, p += st) {
				u32 d = D[p], n = prev + w;
				if (n < d) { D[p] = d = n; L[p] = L[p - st]; }
				prev = d;
			}
			for (int i = 14, p = base + 14 * st; i >= 0; i--, p -= st) {
				u32 d = D[p], n = prev + w;
				if (n < d) { D[p] = d = n; L[p] = L[p + st]; }
				prev = d;
			}
		}
}

static void hist_start(int side)
{
	make_fade(side);
	memset(S_COUNT, 0, 4096 * 2);
	row = 0;
}

static IWRAM_CODE ARM_CODE __attribute__((noinline)) void hist_rows(int until)
{
	while (row < H && (until < 0 || lines() < until)) {
		const u16 *src = PIX + row * W;
		for (int x = 0; x < W; x++) {
			if (!kcol[x]) continue;
			int r, g, b;
			S_COUNT[faded(src[x], kcol[x], &r, &g, &b)]++;
		}
		row++;
	}
}

// the 224 most used colours: their entries in the LUT, the rest 0xFF
static IWRAM_CODE ARM_CODE __attribute__((noinline)) void pick(void)
{
	memset(S_CHIST, 0, 1024 * 2);
	for (int k = 0; k < 4096; k++) if (S_COUNT[k]) S_CHIST[S_COUNT[k] > 1023 ? 1023 : S_COUNT[k]]++;
	int t = 1023, have = 0;
	while (t > 0 && have + S_CHIST[t] <= NPAL) have += S_CHIST[t--];
	// every colour used more than t times, then as many used t times as fit
	npal = 0;
	memset(S_LUT, 0xFF, 4096);
	for (int k = 0; k < 4096; k++) {
		int n = S_COUNT[k] > 1023 ? 1023 : S_COUNT[k];
		if (n > t) S_LUT[k] = npal++;
	}
	for (int k = 0; k < 4096 && npal < NPAL && t > 0; k++)
		if (S_COUNT[k] && (S_COUNT[k] > 1023 ? 1023 : S_COUNT[k]) == t) S_LUT[k] = npal++;
	if (!npal) { npal = 1; S_LUT[0] = 0; }
	memset(S_SUM, 0, NPAL * 16);
	row = 0;
}

static IWRAM_CODE ARM_CODE __attribute__((noinline)) void sum_rows(int until)
{
	while (row < H && (until < 0 || lines() < until)) {
		const u16 *src = PIX + row * W;
		for (int x = 0; x < W; x++) {
			if (!kcol[x]) continue;
			int r, g, b;
			int s = S_LUT[faded(src[x], kcol[x], &r, &g, &b)];
			if (s == 0xFF) continue;
			u32 *q = S_SUM + 4 * s;
			q[0] += r; q[1] += g; q[2] += b; q[3]++;
		}
		row++;
	}
}

// the palette from the sums, into pal (OBJ palette RAM, or the copy kept aside)
static void make_palette(u16 *pal)
{
	for (int s = 0; s < npal; s++) {
		u32 *q = S_SUM + 4 * s, n = q[3] ? q[3] : 1;
		pal_r[s] = (q[0] + n / 2) / n; pal_g[s] = (q[1] + n / 2) / n; pal_b[s] = (q[2] + n / 2) / n;
		pal[s] = pal_r[s] | pal_g[s] << 5 | pal_b[s] << 10;
	}
	memset(S_ERR, 0, 2 * 3 * 128 * 2);
	row = 0;
}

void art_work(int until, int flags)
{
	while (lines() < until) {
#ifdef EZ_TIMING
		{ static int was = -1; if (st != was) { AT(st); was = st; } }
#endif
		switch (st) {
		case ST_ROM: {                                      // the game's code, from its header
			char code[4];
			int ok = game_code(want_path, code, (flags & ART_OPEN_ROM) && lines() <= 120);   // opening one can take a frame's worth
			if (ok < 0) return;
			if (!ok) { st = ST_NONE; return; }
			snprintf(raw_path, sizeof raw_path, "/IMGS/%c/%c/%c%c%c%c.bmp", code[0], code[1], code[0], code[1], code[2], code[3]);
			raw_ok = 0;
			st = ST_OPEN;
			break;
		}
		case ST_OPEN:                                       // a small folder: quick
			if (lines() > 60) return;
			if (f_open(S_FIL, raw_path, FA_READ) != FR_OK) { st = ST_NONE; return; }
			file_open = 1;
			row = 0;                                        // bytes read, here
			st = ST_READ;
			break;
		case ST_READ: {
			if (lines() > until - 60) return;
			int n = RAW_SIZE - row > 4096 ? 4096 : RAW_SIZE - row;
			if (f_read(S_FIL, RAW + row, n, &got) != FR_OK) { close_file(); st = ST_NONE; return; }
			row += got;
			if (got < (UINT)n && row < 54 + W * H * 2) { close_file(); st = ST_NONE; return; }   // too short
			if (row >= RAW_SIZE || got < (UINT)n) {
				close_file();
				strcpy(raw_path, want_path);                // RAW now holds this game's picture
				raw_ok = 1;
				st = ST_HIST;
				row = 0;
			}
			break;
		}
		case ST_HIST:
			if (!row) hist_start(want_side);
			hist_rows(until);
			if (row >= H) { pick(); st = ST_SUM; }
			break;
		case ST_SUM:
			sum_rows(until);
			if (row >= H) { fill_start(); row = 0; st = ST_FILL; }
			break;
		case ST_FILL:                                       // three channels, in halves
#ifdef EZ_TIMING
			sim_art[12]++;
			while (row < 6 && lines() < until - 40) { int t0 = lines(); fill_step(row++); sim_art[9]++; int d = lines() - t0; if (d > (int)sim_art[11]) sim_art[11] = d; }
#else
			while (row < 6 && lines() < until - 40) fill_step(row++);
#endif
			if (row < 6) return;
			{
				if (!(flags & ART_VRAM)) return;              // the art isn't shown while it changes
				make_palette((u16 *)0x05000200 + ART_PAL0);
				conv_side = -1;
				st = ST_DITHER;
			}
			break;
		case ST_DITHER:
			if (!(flags & ART_VRAM) || lines() > until - 20) return;
#ifdef EZ_TIMING
			{ int t0 = lines(); dither_row(row++, ART_STRIP_T); int d = lines() - t0; if (d > (int)sim_art[5]) sim_art[5] = d; }
#else
			dither_row(row++, ART_STRIP_T);
#endif
			if (row >= H) { conv_side = want_side; st = ST_READY; }
			break;
		default:
			return;
		}
	}
}
