// The launcher: two screens side by side. Home on the left (Continue,
// Recently played, Favourites, All games, Settings), its names against its
// right edge and its scale at its right edge; the list Home opens on the
// right, names against its left edge and its scale at its left edge. Opening
// a list slides the view from one to the other, so the two scales pass each
// other at the seam.
//
// It runs in tile mode so that nothing is redrawn as it moves: each screen is
// a background layer, a ring of 16 rows of tiles that the GBA scrolls itself;
// a row is drawn once, when it comes near the screen. The white line and the
// violet square are sprites, the seam between the screens is a window, the
// fades at the top and bottom are the GBA's dimming, changed per scanline.
//
// Up/down moves, A or right opens or plays, B or left goes back, L / R jump a
// letter, L + SELECT adds or removes a favourite, START opens Settings (and
// saves there), SELECT resumes a game from its save state, SELECT + A plays
// without add-ons, L + A multiboot, L + START deletes.
#include <gba_base.h>
#include <gba_input.h>
#include <gba_video.h>
#include <gba_dma.h>
#include <gba_systemcalls.h>
#include <gba_interrupt.h>
#include <stdio.h>
#include <string.h>
#include "ff.h"
#include "ezkernel.h"
#include "lang.h"
#include "browse.h"
#include "settings.h"
#include "ui/ui.h"
#include "ui/tiles.h"
#include "ui/rule.h"
#include "art.h"

extern FM_FILE_FS pFilename_buffer[MAX_files];
extern FM_Folder_FS pFolder[MAX_folder];
extern u8 p_recently_play[10][512];
extern FIL gfile;
extern DIR dir;
extern FILINFO fileinfo;
extern FM_FILE_FS pFilename_temp;
u32 get_count(void);
u32 Check_file_type(TCHAR *pfilename);

// ---- layout ------------------------------------------------------------------------

#define ROW        24       // one row every 24 px: three tile rows, the name in the first two
#define SEL_Y      72       // top of the chosen name: it stays here, its middle on the screen's, and the list moves
#define EDGE       12       // names are dark in the top and bottom 12 px ...
#define EDGE_FADE  12       // ... and come in over the next 12
#define HOME_X     8        // Home's rows start here: its names end at 212, its scale at 232
#define LIST_X     24       // the list's rows: names from 28, its scale from 8
#define NAME_W     204
#define CUT_W      124      // a game's name is cut at 152, where its art begins, fading out

// ---- VRAM (mode 0) -----------------------------------------------------------------

#define HOME_CHR   ((u8 *)0x06000000)     // charblock 0: blank, ticks, Home's rows, the title
#define LIST_CHR   ((u8 *)0x06008000)     // charblock 2: blank, ticks, the list's rows
#define HOME_MAP   ((u16 *)0x06004000)    // screenblock 8
#define LIST_MAP   ((u16 *)0x0600F000)    // 30
#define OBJ_CHR    ((u32 *)0x06010000)
#define OAM        ((u16 *)0x07000000)
// the scale's tiles: a 4 px tick at each item, a 2 px one every 4 px between
#define T_MIN2     1        // two minor ticks (lines 0 and 4)
#define T_MAJ      2        // the item's tick, then a minor one
#define T_FAV      3        // the same, violet: a favourite
#define T_MAJ_END  4        // the last item's tick alone
#define T_FAV_END  5
#define SLOT_T0    8
#define HOME_SLOTS 8
_Static_assert((SLOT_T0 + HOME_SLOTS * TL_TILES) * 32 <= 0x4000, "Home's tiles reach its map");
#define LIST_SLOTS 10
_Static_assert(0x8000 + (SLOT_T0 + LIST_SLOTS * TL_TILES) * 32 <= 0xF000, "the list's tiles reach its map");

// palette banks
enum { P_HOME = 0, P_LIST = 3, P_TICK_LIST = 14, P_TICK_HOME = 15 };
#define GREY   C(139, 139, 139)
#define WHITE  C(255, 255, 255)
#define VIOLET C(124, 124, 255)
#define TICK1  C(60, 60, 60)
#define TICK2  C(106, 106, 106)

#define R16(a) (*(vu16 *)(0x04000000 + (a)))

// ---- the two screens ---------------------------------------------------------------

enum { HOME, LIST };
#define NONE (-0x7FFF)

typedef struct {
	u16 *map;
	u8 *chr;
	int col0, tick_col, flip, slots;
	int count, sel;
	s32 pos, vel;                  // 1/256 of a row
	s16 item[16];                  // the item a slot's tiles hold, NONE if none
	s16 shown[16];                 // the item whose map entries point at them, NONE if none
	u8 dirty[16];                  // its item changed in place: draw again (in VBlank if shown)
	u8 bank[16];                   // palette bank its entries have
	u8 tick[16][3];                // its ticks, in its three tile rows
	u8 blank;                      // clear every slot at the next VBlank
	int shown_f;                   // the row the scroll showed at the last VBlank
} Scr;
static Scr S[2];

// ---- Home ----------------------------------------------------------------------------

enum { H_CONTINUE, H_RECENT, H_FAV, H_ALL, H_SET };
static const char *const HOME_NAME[] = { "Continue", "Recently played", "Favourites", "All games", "Settings" };
static int home[5], home_n;
static int recent_n;

// ---- the list --------------------------------------------------------------------------

enum { L_NONE, L_RECENT, L_FAV, L_ALL, L_SET };
static int l_kind;                 // what the list holds
static int l_loading;              // still reading it: no rows yet
static int l_saved;                // Settings saved: "Saved" for a moment, then Home
static int sel_mem[5];             // where each list was left

// All games: every game on the card, in one list. The card's root's games
// first, then each folder's under its name (a big grey head), folders in name
// order and each folder's games in name order, as the card is read: a folder
// at a time, its subfolders next (depth first).
//
// The names are kept packed, one after the other: games' in the kernel's
// file buffer (pFilename_buffer, but for its last entry, which holds the
// game picked), folders' in its folder buffer.
extern u8 pReadCache[];
#define G_MAX     1024
#define F_MAX     255                    // folders; 0 is the card's root
#define ROWS_MAX  (G_MAX + F_MAX)
#define rows      ((u16 *)(pReadCache + 0x1E000))
#define game_off  ((u16 *)(pReadCache + 0x1EA00))
#define game_dir  ((u8 *)(pReadCache + 0x1F200))
#define fold_off  ((u16 *)(pReadCache + 0x1F600))
#define fold_par  ((u8 *)(pReadCache + 0x1F800))
#define fstack    ((u8 *)(pReadCache + 0x1F900))
#define fsub      ((u8 *)(pReadCache + 0x1FA00))
_Static_assert(0x1E000 + ROWS_MAX * 2 <= 0x1EA00 && 0x1FA00 + 256 <= 0x20000, "All games fits the buffer");
#define G_POOL    ((char *)pFilename_buffer)
#define G_POOL_N  (sizeof(FM_FILE_FS) * (MAX_files - 1))
#define PICK_SLOT (MAX_files - 1)
#define F_POOL    ((char *)pFolder)
#define F_POOL_N  (sizeof(FM_Folder_FS) * MAX_folder)
#define R_HEAD    0x8000                 // a folder's head: the low byte is the folder
#define R_GAME    0x4000                 // a game: the low bits are its number
static int nr, ng, nfold, g_used, f_used, nstack, nsub;
static int reading, loaded, cur_dir, seg, seg_games, more_games;
#define R_IX(i)   (rows[i] & 0x3FFF)
#define GAME(i)   (G_POOL + game_off[R_IX(i)])
#define FNAME(k)  (F_POOL + fold_off[k])
static int need_open;              // a folder to open, in a frame's spare time

// ---- favourites -----------------------------------------------------------------------
// Full paths, one a line, in /Favourites.txt on the card; in memory past the
// part of the kernel's file buffer that the menus' screen buffer uses.
#define FAV_MAX  100
#define FAV_LEN  256
#define FAV_FILE "/Favourites.txt"
#define FAV_WAIT (12 * 60)         // the browser writes them only after running this long
#define fav ((char (*)[FAV_LEN])(pReadCache + 0x13000))
_Static_assert(0x13000 >= UI_W * UI_H * 2 && 0x13000 + FAV_MAX * FAV_LEN <= 0x20000, "favourites fit the buffer");
static int fav_n, fav_dirty, fav_check, fav_ver;     // fav_check: the next one to look for on the card
static u8 fav_gone[FAV_MAX];
static u8 fav_list[FAV_MAX];                // the Favourites list: which favourites, in order
static int fav_shown;
static volatile u32 boot_vbl;               // VBlanks the browser has run

// ---- view and timing -------------------------------------------------------------------

static s32 view, view_vel;         // 0 Home .. 240 << 12 the list, in 1/4096 px
static s32 view_to;
static int g_all = 16, g_list;     // dark: the whole screen / the list's rows, 0..16
static int started;

static volatile u32 vbl;
static volatile u16 k_down, k_up, k_now;

// What the next VBlank puts in the registers, and the table the GBA reads the
// dimming from each scanline (two, used in turn).
typedef struct {
	u16 dispcnt, bg0h, bg0v, bg1h, bg1v, win0h, win1h, winin, winout, bldcnt, bldalpha;
	u16 oam[8][3];
	int home_f, list_f;
	s32 home_pos, list_pos;
	const u16 *fade;
} Regs;
static Regs next, now;
static volatile int next_ok;
static u16 fade_tab[2][160];
static int fade_cur;

#if defined(EZ_SIM) || defined(EZ_PERF)
#define EZ_TIMING
// read by sim/perf.sh ("peek"): per kind of frame (1 list moving, 2 slide,
// 3 still, 4 Home moving) count, total and most scanlines of work after the
// VBlank (a frame is 228); sim_t[0][0] frames missed. sim_load: reading a
// folder, from start to end, in scanlines.
volatile u32 sim_vbl, sim_t[9][3], sim_load[3], sim_phase[8];
static volatile int phase;
static int sim_was_moving;                    // the frame before moved something you can see                     // what the frame is doing, when a VBlank comes in the middle
static void sim_count(volatile u32 *t, u32 d) { t[0]++; t[1] += d; if (d > t[2]) t[2] = d; }
#endif

static int lines_since_vbl(void) { return ((*(vu16 *)0x04000006) + 228 - 160) % 228; }

// ---- names ---------------------------------------------------------------------------------

static const char *base_name(const char *path)
{
	const char *s = strrchr(path, '/');
	return s ? s + 1 : path;
}
// folder k's path from the root ("/A/B"), or with sep between names and no
// leading one ("A / B") for its head
static void folder_path(int k, char *out, const char *sep)
{
	int chain[32], n = 0;
	for (int f = k; f && n < 32; f = fold_par[f]) chain[n++] = f;
	out[0] = 0;
	if (!sep) strcpy(out, n ? "" : "/");
	while (n--) {
		if (sep) { if (out[0]) strcat(out, sep); }
		else strcat(out, "/");
		strcat(out, FNAME(chain[n]));
	}
}
static void join(char *out, const char *a, const char *b)
{
	if (strcmp(a, "/")) { strcpy(out, a); strcat(out, "/"); } else strcpy(out, "/");
	strcat(out, b);
}

static int is_game(int i)
{
	if (l_loading || i < 0 || i >= S[LIST].count) return 0;
	return l_kind == L_RECENT || l_kind == L_FAV || (l_kind == L_ALL && (rows[i] & R_GAME));
}
static int is_head(int scr, int i)
{
	if (scr != LIST || l_loading || i < 0 || i >= S[LIST].count) return 0;
	return l_kind == L_SET ? set_head(i) : l_kind == L_ALL && (rows[i] & R_HEAD);
}

// the full path of game i of the list
static void game_path(int i, char *out)
{
	if (l_kind == L_RECENT) strcpy(out, (char *)p_recently_play[i]);
	else if (l_kind == L_FAV) strcpy(out, fav[fav_list[i]]);
	else { char d[MAX_path_len]; folder_path(game_dir[R_IX(i)], d, 0); join(out, d, GAME(i)); }
}

static const char *item_name(int i, char *buf, int size)
{
	switch (l_kind) {
	case L_RECENT: ui_display_name(base_name((char *)p_recently_play[i]), buf, size); return buf;
	case L_FAV:    ui_display_name(base_name(fav[fav_list[i]]), buf, size); return buf;
	case L_SET:    return set_name(i);
	default:
		ui_display_name(GAME(i), buf, size);
		return buf;
	}
}

static int fav_find(const char *p)
{
	for (int k = 0; k < fav_n; k++) if (!fav_gone[k] && !strcmp(fav[k], p)) return k;
	return -1;
}
static int is_fav(int i)
{
	char p[MAX_path_len + 104];
	if (!is_game(i)) return 0;
	if (l_kind == L_FAV) return 1;
	game_path(i, p);
	return fav_find(p) >= 0;
}

// ---- a row in its tiles ---------------------------------------------------------------------

static const char *empty_text(void)
{
	return l_kind == L_RECENT ? "No game played yet" : l_kind == L_FAV ? "No favourites yet" : "No games";
}

static const char *list_title(void);

static void draw_item(int scr, int i)
{
	tl_clear();
	if (scr == HOME) {
		if (i >= 0 && i < home_n) tl_cut(&ui_font_title, 212 - HOME_X, TL_BASE_BIG, NAME_W - 8, HOME_NAME[home[i]], 0, 2);
		return;
	}
	int n = S[LIST].count, x = 28 - LIST_X, right = 232 - LIST_X;
	if (i == -1) {                                 // the title, big and white, going up with the list
		tl_cut(&ui_font_title, x, TL_BASE_BIG, NAME_W, list_title(), 1, 0);
		return;
	}
	if (!n) {
		if (i == 0 && !l_loading && l_kind != L_NONE) tl_fit(x, TL_BASE, NAME_W, empty_text(), 0, 0);
		return;
	}
	if (i < 0 || i >= n) return;
	char t[110];
	if (l_kind == L_SET) {
		if (set_head(i)) { tl_label(x, TL_BASE, set_name(i), 0, 0); return; }
		int on;
		set_value(i, t, &on);
		int vw = t[0] ? ui_name_w(t) : 0;
		if (vw) tl_text(UI_NAME, right - vw, TL_BASE, t, on, right);
		tl_fit(x, TL_BASE, NAME_W - vw - (vw ? 12 : 0), set_name(i), 0, 0);
		return;
	}
	if (is_head(LIST, i)) {                        // a folder's name, big and grey, over its games
		char l[MAX_path_len];
		folder_path(rows[i] & 0xFF, l, " / ");
		tl_cut(&ui_font_title, x, TL_BASE_BIG, NAME_W, l, 0, 0);
		return;
	}
	tl_cut(UI_NAME, x, TL_BASE, CUT_W, item_name(i, t, sizeof t), 0, 0);
}

// an item's ticks: the minor ones from the one before, its own, the minor ones to the next
static void ticks_of(int scr, int i, u8 *t)
{
	int n = scr == HOME ? home_n : S[LIST].count;
	t[0] = t[1] = t[2] = 0;
	if (i < 0 || i >= n || (scr == LIST && l_loading)) return;
	int next = i + 1 < n;
	t[0] = i > 0 ? T_MIN2 : 0;
	t[2] = next ? T_MIN2 : 0;
	if (is_head(scr, i)) t[1] = next ? T_MIN2 : 0;
	else if (scr == LIST && is_fav(i)) t[1] = next ? T_FAV : T_FAV_END;
	else t[1] = next ? T_MAJ : T_MAJ_END;
}

// Draws item i into slot s's tiles (and works out its ticks).
static void draw_slot(int scr, int s, int i)
{
	Scr *c = &S[scr];
#ifdef EZ_TIMING
	int t0 = lines_since_vbl();
#endif
	draw_item(scr, i);
#ifdef EZ_TIMING
	{ int d = (lines_since_vbl() - t0 + 228) % 228; if (d > (int)sim_t[6][2]) sim_t[6][2] = d; sim_t[6][0]++; sim_t[6][1] += d; }
#endif
	tl_put(c->chr + (SLOT_T0 + s * TL_TILES) * 32);
	ticks_of(scr, i, c->tick[s]);
	c->item[s] = i;
	c->dirty[s] = 0;
}

// Item i's place in the map: tile rows 3i .. 3i + 2 of the 32, each taken
// round on its own (the map is 256 px tall, and scrolls round): ten items
// in a row never meet.
// The list's title (item -1) sits a tile row higher, for room under it.
static u16 *map_row(Scr *c, int i, int r) { return c->map + ((3 * i + r - (i == -1)) & 31) * 32; }

// the map entries of item i, held by slot s: its tiles in bank b, its ticks; or nothing
static void map_slot(Scr *c, int s, int i, int on, int b)
{
	int tick_bank = (c == &S[HOME] ? P_TICK_HOME : P_TICK_LIST) << 12;
	for (int r = 0; r < 2; r++) {
		u16 *row = map_row(c, i, r) + c->col0;
		int t = SLOT_T0 + s * TL_TILES + r * TL_COLS;
		for (int k = 0; k < TL_COLS; k++) row[k] = on ? (t + k) | b << 12 : 0;
	}
	if (i >= 0)
		for (int r = 0; r < 3; r++)
			map_row(c, i, r)[c->tick_col] = on && c->tick[s][r] ? c->tick[s][r] | c->flip | tick_bank : 0;
	c->bank[s] = b;
	c->shown[s] = on ? i : NONE;
}

static int floor_row(s32 pos) { return pos >> 8; }   // arithmetic: rounds down below 0 too
// the items whose rows are kept: four over the line, five under (the ten slots;
// three over and four under can show)
static int in_range(int i, int f) { return i >= f - 4 && i <= f + 5; }
// the items a screen has: Home's five; the list's, and its title over them
static int valid(int scr, int i)
{
	if (scr == HOME) return i >= 0 && i < home_n;
	if (i == -1) return l_kind != L_NONE;
	if (l_loading || l_kind == L_NONE) return 0;
	if (!S[LIST].count) return i == 0;             // "No games"
	return i >= 0 && i < S[LIST].count;
}
static int slot_for(Scr *c, int i) { int n = c->slots; return ((i % n) + n) % n; }

// ---- palettes --------------------------------------------------------------------------------

static u16 dimmed(u16 c, int dark) { return dark ? ui_mix(c, 0, dark) : c; }

// bank b: ramp 1..7 to colour c, 9..15 to white; dark 0..16
static void bank(int b, u16 c, int dark)
{
	u16 *p = (u16 *)0x05000000 + b * 16;
	for (int k = 1; k <= 7; k++) {
		p[k] = dimmed(ui_mix(0, c, (k * 16 + 3) / 7), dark);
		p[8 + k] = dimmed(ui_mix(0, WHITE, (k * 16 + 3) / 7), dark);
	}
}

// The row on the line is white, the next one part white as it comes:
// even and odd items take turns in the two highlight banks. Undimmed, the
// colours come from a table; a bank is only written when it changes.
static u16 ramp_tab[17][16];
static void make_ramps(void)
{
	for (int t = 0; t <= 16; t++) {
		u16 c = ui_mix(GREY, WHITE, t);
		for (int k = 1; k <= 7; k++) {
			ramp_tab[t][k] = ui_mix(0, c, (k * 16 + 3) / 7);
			ramp_tab[t][8 + k] = ui_mix(0, WHITE, (k * 16 + 3) / 7);
		}
	}
}
static int bank_key[16], ticks_dark = -1;
static int line_fav;               // the list's line is violet: its item is a favourite
static void bank_t(int b, int t, int dark)
{
	int key = t | dark << 8 | 1 << 16;
	if (bank_key[b] == key) return;
	bank_key[b] = key;
	if (dark) { bank(b, ui_mix(GREY, WHITE, t), dark); return; }
	u32 *p = (u32 *)((u16 *)0x05000000 + b * 16), *q = (u32 *)ramp_tab[t];
	for (int k = 0; k < 8; k++) p[k] = q[k];
}
static void highlight(int scr, s32 pos, int dark)
{
	int f = floor_row(pos), fr = pos & 255;
	int b = scr == HOME ? P_HOME : P_LIST;
	int te = f & 1 ? fr : 256 - fr, to = f & 1 ? 256 - fr : fr;
	bank_t(b, 0, dark);
	bank_t(b + 1, te >> 4, dark);
	bank_t(b + 2, to >> 4, dark);
}

static int bank_for(int scr, int i, int f)
{
	int b = scr == HOME ? P_HOME : P_LIST;
	if ((i == f || i == f + 1) && !is_head(scr, i)) return b + 1 + (i & 1);
	return b;
}

// ---- the VBlank ------------------------------------------------------------------------------

static void apply(void)
{
	R16(0x10) = now.bg0h; R16(0x12) = now.bg0v;
	R16(0x14) = now.bg1h; R16(0x16) = now.bg1v;
	R16(0x40) = now.win0h;
	R16(0x42) = now.win1h;
	R16(0x48) = now.winin;
	R16(0x4A) = now.winout;
	R16(0x50) = now.bldcnt;
	R16(0x52) = now.bldalpha;
	R16(0x00) = now.dispcnt;
	for (int k = 0; k < 8; k++) { OAM[k * 4] = now.oam[k][0]; OAM[k * 4 + 1] = now.oam[k][1]; OAM[k * 4 + 2] = now.oam[k][2]; }

}

static void key_irq(void)
{
	vbl++;
	boot_vbl++;
#ifdef EZ_TIMING
	sim_vbl++;
#endif
#ifdef EZ_TIMING
	if (phase) sim_phase[phase]++;
#endif
	if (next_ok) { now = next; next_ok = 0; apply(); }
	// the dimming, from the table, line by line
	*(vu16 *)0x040000BA = 0;
	R16(0x54) = now.fade[0];
	*(vu32 *)0x040000B0 = (u32)(now.fade + 1);
	*(vu32 *)0x040000B4 = 0x04000054;
	*(vu32 *)0x040000B8 = 1 | (0xA260u << 16);       // on, at each HBlank, repeated, one halfword, address kept
	u16 k = ~REG_KEYINPUT & 0x3FF;
	k_down |= k & ~k_now;
	k_up |= k_now & ~k;
	k_now = k;
}

static void keys_take(u16 *down, u16 *held, u16 *up)
{
	REG_IME = 0;
	u16 k = ~REG_KEYINPUT & 0x3FF;
	k_down |= k & ~k_now; k_up |= k_now & ~k; k_now = k;
	*down = k_down; *up = k_up; *held = k_now;
	k_down = k_up = 0;
	REG_IME = 1;
}

// After the registers changed: slots that left the rows the scroll can show
// go, slots drawn since come, banks follow the line; rows changed in place
// are drawn again now, while nothing is on screen.
static void vblank_work(void)
{
	for (int scr = 0; scr < 2; scr++) {
		Scr *c = &S[scr];
		int f = scr == HOME ? now.home_f : now.list_f;
		if (c->blank) {
			static u32 zero;
			zero = 0;
			DMA3COPY(&zero, c->map, DMA_SRC_FIXED | DMA32 | (32 * 32 * 2 / 4));
			for (int s = 0; s < 16; s++) { c->shown[s] = NONE; c->item[s] = NONE; c->dirty[s] = 0; }
			c->blank = 0;
		}
		for (int s = 0; s < c->slots; s++) {            // first take off what goes: two rows that
			int i = c->item[s], was = c->shown[s];      // meet in the map are never both kept
			if (was != NONE && (was != i || !in_range(was, f))) map_slot(c, s, was, 0, 0);
		}
		for (int s = 0; s < c->slots; s++) {
			int i = c->item[s], was = c->shown[s];
			if (i == NONE || !in_range(i, f)) continue;
			int b = bank_for(scr, i, f);
			if (was == i && c->dirty[s] && lines_since_vbl() < 56) { draw_slot(scr, s, i); map_slot(c, s, i, 1, b); }
			else if (was != i || c->bank[s] != b) map_slot(c, s, i, 1, b);
		}
		c->shown_f = f;
	}
	highlight(HOME, now.home_pos, 0);
	highlight(LIST, now.list_pos, g_list);
	if (ticks_dark != (g_list | line_fav << 8)) {
		ticks_dark = g_list | line_fav << 8;
		u16 *tp = (u16 *)0x05000000 + P_TICK_LIST * 16;
		tp[1] = dimmed(TICK1, g_list); tp[2] = dimmed(TICK2, g_list); tp[3] = dimmed(VIOLET, g_list);
		u16 *op = (u16 *)0x05000200 + 16;          // the list's sprites
		op[1] = dimmed(line_fav ? VIOLET : WHITE, g_list); op[2] = dimmed(VIOLET, g_list);
	}
}

// Draws what scr will show next that isn't drawn yet, nearest the line
// first, until the frame's time runs out. Never into a slot whose rows are
// on screen: one changed in place is drawn in the VBlank, and one that still
// shows another item waits until the VBlank has taken it off.
static int render(int scr, s32 pos, int until)
{
	Scr *c = &S[scr];
	if (c->blank) return 0;
	int f = floor_row(pos);
	for (int k = 0; k < 24; k++) {
		int i = f + (k & 1 ? -((k + 1) >> 1) : k >> 1);
		if (!in_range(i, f) || !valid(scr, i)) continue;
		int s = slot_for(c, i);
		if (c->item[s] == i && !c->dirty[s]) continue;
		if (c->shown[s] != NONE && (c->shown[s] == i || in_range(c->shown[s], c->shown_f))) continue;
		if (lines_since_vbl() > until) return 1;
		draw_slot(scr, s, i);
	}
	return 0;
}

// Is every row the list shows drawn and shown?
static int list_ready(void)
{
	Scr *c = &S[LIST];
	if (c->blank || l_loading) return 0;
	int f = floor_row(c->pos);
	for (int i = f - 3; i <= f + 4; i++) {
		if (!valid(LIST, i)) continue;
		int s = slot_for(c, i);
		if (c->item[s] != i || c->shown[s] != i) return 0;
	}
	return 1;
}

// ---- the dimming table -----------------------------------------------------------------------

static int fade_key = -1;
static void make_fade(void)
{
	if (g_all == fade_key) return;
	fade_key = g_all;
	fade_cur ^= 1;
	u16 *t = fade_tab[fade_cur];
	for (int y = 0; y < 160; y++) {
		int d = y < 80 ? y : 159 - y, e = 0;           // from the nearer edge
		if (d < EDGE) e = 16;
		else if (d < EDGE + EDGE_FADE) e = (EDGE + EDGE_FADE - d) * 16 / EDGE_FADE;
		t[y] = e > g_all ? e : g_all;
	}
}

// ---- the registers for the next frame --------------------------------------------------------

static u16 obj0(int y, int on) { return on ? (y & 0xFF) : 0x0200; }

// ---- box art ------------------------------------------------------------------------------
// Four affine sprites, 8-bit, twice their size: the picture's 128 x 96 tiles
// (64 x 64, 64 x 64, 64 x 32, 64 x 32) cover 256 x 192 px. Semi-transparent
// over the black backdrop, so the GBA's blending fades it.

static int art_k;                  // how much it shows, 0 .. 64
static int art_side = ART_LIST;
static char art_path[MAX_path_len + 104];   // the game whose art is in VRAM, or is coming
static int settled;                // the choice has stood a few frames: the art may load
static int art_rest;               // frames everything has been still

static void art_oam(Regs *r, int v)
{
	static const u8 dx[4] = { 0, 128, 0, 128 }, dy[4] = { 0, 0, 128, 128 };
	static const u16 shape[4] = { 0, 0, 0x4000, 0x4000 }, t_off[4] = { 0, 128, 256, 320 };
	int x0 = art_side == ART_LIST ? 240 + ART_X0 - v : -ART_X0 - v;
	int t0 = ART_STRIP_T;
	for (int k = 0; k < 4; k++) {
		u16 *o = r->oam[4 + k];
		if (!art_k) { o[0] = 0x0200; o[1] = 0; o[2] = 0; continue; }
		o[0] = dy[k] | 0x0300 | 0x0400 | 0x2000 | shape[k];      // affine, double size, semi-transparent, 8-bit
		o[1] = ((x0 + dx[k]) & 511) | 3 << 14;                    // 64 wide, matrix 0
		o[2] = (t0 + t_off[k]) | 2 << 10;                         // under the names
	}
}

static void plan_regs(void)
{
	int v = (view + 2048) >> 12, seam = 240 - v;
	Regs r;
	r.bg0h = v & 511;
	r.bg1h = (v - 240) & 511;
	r.bg0v = (((S[HOME].pos * ROW) >> 8) - SEL_Y) & 511;
	r.bg1v = (((S[LIST].pos * ROW) >> 8) - SEL_Y) & 511;
	r.win0h = seam;                                   // window 0: Home, x 0 .. the seam
	r.win1h = 0;
	r.winin = seam ? 0x31 : 0x32;                     // in 0 Home and sprites
	r.winout = 0x32;                                  // outside: the list and sprites
	r.dispcnt = 0x0040 | 0x0300 | 0x1000 | 0x2000;    // BG0, BG1, sprites, window 0
	r.bldcnt = (g_all ? 0xFF : 0xD3) | 0x2000;        // dimming: the whole screen, or the rows; the art over the backdrop
	int eva = art_k * (16 - g_all) / 64;
	r.bldalpha = eva;
	int home_on = home_n > 0, list_on = S[LIST].count > 0 && !l_loading && !l_saved;
	r.oam[0][0] = obj0(SEL_Y + 8, home_on); r.oam[0][1] = (224 - v) & 511;
	r.oam[1][0] = obj0(SEL_Y + 6, home_on); r.oam[1][1] = (215 - v) & 511;
	r.oam[2][0] = obj0(SEL_Y + 8, list_on); r.oam[2][1] = (248 - v) & 511;
	r.oam[3][0] = obj0(SEL_Y + 6, list_on); r.oam[3][1] = (260 - v) & 511;
	r.oam[0][2] = 1; r.oam[1][2] = 2; r.oam[2][2] = 1 | 1 << 12; r.oam[3][2] = 2 | 1 << 12;
	art_oam(&r, v);
	r.home_f = floor_row(S[HOME].pos); r.list_f = floor_row(S[LIST].pos);
	r.home_pos = S[HOME].pos; r.list_pos = S[LIST].pos;
	make_fade();
	r.fade = fade_tab[fade_cur];
	REG_IME = 0;
	next = r; next_ok = 1;
	REG_IME = 1;
}

// ---- entering and leaving tile mode ------------------------------------------------------------

static void screen_init(Scr *c, u16 *map, u8 *chr, int col0, int tick_col, int flip, int slots)
{
	c->map = map; c->chr = chr; c->col0 = col0; c->tick_col = tick_col; c->flip = flip;
	c->slots = slots;
	for (int s = 0; s < 16; s++) { c->item[s] = NONE; c->shown[s] = NONE; c->dirty[s] = 0; }
	c->blank = 0;
	c->shown_f = floor_row(c->pos);
}

static void tick_tiles(u8 *chr)
{
	u32 *t = (u32 *)chr;
	t[8 * T_MIN2] = t[8 * T_MIN2 + 4] = 0x00000011;   // 2 px, colour 1
	t[8 * T_MAJ] = 0x00002222;                         // 4 px, colour 2 ...
	t[8 * T_MAJ + 4] = 0x00000011;                     // ... and 4 px on a minor one
	t[8 * T_FAV] = 0x00003333;                         // violet
	t[8 * T_FAV + 4] = 0x00000011;
	t[8 * T_MAJ_END] = 0x00002222;
	t[8 * T_FAV_END] = 0x00003333;
}


static void enter(void)
{
	ui_fade_out();                                 // whatever was on screen goes dark first
	VBlankIntrWait();
	R16(0x50) = 0xFF;                              // everything dims ...
	R16(0x54) = 16;                                // ... to black
	R16(0x00) = 0x0040;                            // mode 0, nothing on yet
	static u32 zero;
	zero = 0;
	DMA3COPY(&zero, (void *)0x06000000, DMA_SRC_FIXED | DMA32 | (0x18000 / 4));
	tick_tiles(HOME_CHR); tick_tiles(LIST_CHR);
	OBJ_CHR[8 * 1] = 0x11111111;                   // the line: 8 px
	for (int y = 0; y < 5; y++) OBJ_CHR[8 * 2 + y] = 0x00022222;   // the square: 5 x 5
	for (int k = 0; k < 128; k++) { OAM[k * 4] = 0x0200; OAM[k * 4 + 1] = 0; OAM[k * 4 + 2] = 0; }
	OAM[2] = 1; OAM[6] = 2; OAM[10] = 1 | 1 << 12; OAM[14] = 2 | 1 << 12;
	OAM[3] = 0x80; OAM[7] = 0; OAM[11] = 0; OAM[15] = 0x80;      // matrix 0: twice the size
	art_reset();
	art_k = 0; art_path[0] = 0;
	u16 *op = (u16 *)0x05000200;
	op[1] = WHITE; op[2] = VIOLET;
	u16 *tp = (u16 *)0x05000000 + P_TICK_HOME * 16;
	tp[1] = TICK1; tp[2] = TICK2; tp[3] = VIOLET;
	*(u16 *)0x05000000 = 0;                        // the backdrop: black
	make_ramps();
	memset(bank_key, 0, sizeof bank_key);
	ticks_dark = -1;
	R16(0x08) = 1 | 0 << 2 | 8 << 8;               // BG0 Home
	R16(0x0A) = 1 | 2 << 2 | 30 << 8;              // BG1 the list
	R16(0x1A) = 0;
	R16(0x44) = 160;                               // window 0: all of Home's height
	R16(0x46) = 160;
	R16(0x4A) = 0x32;                              // outside: the list and sprites
	screen_init(&S[HOME], HOME_MAP, HOME_CHR, HOME_X / 8, 28, 0x400, HOME_SLOTS);
	screen_init(&S[LIST], LIST_MAP, LIST_CHR, LIST_X / 8, 1, 0, LIST_SLOTS);
	g_all = 16; fade_key = -1;
	plan_regs();
	now = next; next_ok = 0;
	apply();
	R16(0x00) = next.dispcnt;
	k_now = ~REG_KEYINPUT & 0x3FF;                 // what is held coming in counts as pressed
	k_down = k_up = 0;
	irqSet(IRQ_VBLANK, key_irq);
}

static void flush_favs(void);

static void frame(void) { plan_regs(); VBlankIntrWait(); vblank_work(); }

// Fades out and leaves tile mode for the kernel's own screens (mode 3),
// dark, as ui_fade_out() leaves them.
static void leave(void)
{
	while (g_all < 16) {
		g_all = g_all + 3 > 16 ? 16 : g_all + 3;
		frame();
	}
	VBlankIntrWait();
	VBlankIntrWait();
	irqSet(IRQ_VBLANK, 0);
	art_k = 0;
	*(vu16 *)0x040000BA = 0;                       // the dimming table off
	R16(0x50) = 0xFF; R16(0x54) = 16;
	R16(0x00) = MODE_3 | BG2_ENABLE;
	static u32 zero;
	zero = 0;
	DMA3COPY(&zero, (void *)0x06000000, DMA_SRC_FIXED | DMA32 | (UI_W * UI_H * 2 / 4));
	ui_dark();
	if (reading) { f_closedir(&dir); reading = 0; loaded = 0; }
	flush_favs();
}

// ---- reading -------------------------------------------------------------------------------------
// The card is read a piece at a time, in a frame's spare time: a folder's
// games go into its part of the rows in name order as they come (each put in
// its place by a binary search), its subfolders into a list in name order,
// which goes on the stack to read next. Moving on drops a read.

static int hidden(const char *name)
{
	return cur_dir == 0 && (!strcasecmp(name, "SAVER") || !strcasecmp(name, "IMGS") || !strcasecmp(name, "RTS"));
}
static int is_dir(FILINFO *fi) { return fi->fattrib & AM_DIR; }

static IWRAM_CODE ARM_CODE __attribute__((noinline, optimize("no-tree-loop-distribute-patterns")))
void open_rows(int lo, int n) { for (int k = n; k > lo; k--) rows[k] = rows[k - 1]; }

#ifdef EZ_TIMING
static u32 read_t0;
#endif

static int pool_add(char *pool, int *used, int size, const char *name)
{
	int n = strlen(name) + 1;
	if (*used + n > size) return -1;
	memcpy(pool + *used, name, n);
	*used += n;
	return *used - n;
}

static void read_start(void)
{
	if (reading) f_closedir(&dir);
	reading = 0; loaded = 0;
	nr = ng = g_used = f_used = nsub = more_games = 0;
	nfold = 1; fold_off[0] = 0; fold_par[0] = 0;
	pool_add(F_POOL, &f_used, F_POOL_N, "");
	nstack = 1; fstack[0] = 0;
	cur_dir = -1;
#ifdef EZ_TIMING
	read_t0 = sim_vbl * 228 + lines_since_vbl();
#endif
}

static void read_finish(void)
{
	if (reading) f_closedir(&dir);
	reading = 0;
	loaded = 1;
#ifdef EZ_TIMING
	sim_count(sim_load, sim_vbl * 228 + lines_since_vbl() - read_t0);
#endif
}

// the folder read: its head goes if it has no games, its subfolders go on the stack
static void folder_done(void)
{
	f_closedir(&dir);
	reading = 0;
	if (cur_dir && nr == seg_games) nr = seg;
	for (int k = nsub - 1; k >= 0 && nstack < 256; k--) fstack[nstack++] = fsub[k];
	nsub = 0;
	cur_dir = -1;
}

// Reads on until line `until` of the frame. Returns 1 once the card is read.
static int read_step(int until)
{
	while (lines_since_vbl() < until) {
		if (cur_dir < 0) {                                  // the next folder
			if (!nstack) { read_finish(); return 1; }
			if (lines_since_vbl() > 100) return 0;          // opening one takes up to ~110 lines
			char p[MAX_path_len];
			int k = fstack[--nstack];
			folder_path(k, p, 0);
#ifdef EZ_TIMING
			int t0 = lines_since_vbl();
#endif
			if (f_opendir(&dir, p) != FR_OK) continue;
#ifdef EZ_TIMING
			{ int d = (lines_since_vbl() - t0 + 228) % 228; if (d > (int)sim_t[5][1]) sim_t[5][1] = d; }
#endif
			reading = 1; cur_dir = k;
			seg = nr;
			if (k) rows[nr++] = R_HEAD | k;
			seg_games = nr;
			continue;
		}
#ifdef EZ_TIMING
		int t0 = lines_since_vbl();
#endif
		if (f_readdir(&dir, &fileinfo) != FR_OK || !fileinfo.fname[0]) { folder_done(); continue; }
#ifdef EZ_TIMING
		{ int d = lines_since_vbl() - t0; if (d > (int)sim_t[5][2]) sim_t[5][2] = d; sim_t[5][0]++; }
#endif
		if (fileinfo.fname[0] == '.') continue;
		if (is_dir(&fileinfo)) {
			if (nfold >= F_MAX || hidden(fileinfo.fname)) continue;
			int o = pool_add(F_POOL, &f_used, F_POOL_N, fileinfo.fname);
			if (o < 0) continue;
			int n = nfold++;
			fold_off[n] = o; fold_par[n] = cur_dir;
			int lo = 0, hi = nsub;
			while (lo < hi) {
				int mid = (lo + hi) >> 1;
				if (strcasecmp(FNAME(fsub[mid]), FNAME(n)) <= 0) lo = mid + 1; else hi = mid;
			}
			for (int k = nsub; k > lo; k--) fsub[k] = fsub[k - 1];
			fsub[lo] = n; nsub++;
			continue;
		}
		if (Check_file_type(fileinfo.fname) == 0xff) continue;
		if (ng >= G_MAX || nr >= ROWS_MAX) { more_games = 1; continue; }
		int o = pool_add(G_POOL, &g_used, G_POOL_N, fileinfo.fname);
		if (o < 0) { more_games = 1; continue; }
		int g = ng++;
		game_off[g] = o; game_dir[g] = cur_dir;
		int lo = seg_games, hi = nr;
		while (lo < hi) {
			int mid = (lo + hi) >> 1;
			if (strcasecmp(G_POOL + game_off[rows[mid] & 0x3FFF], G_POOL + o) <= 0) lo = mid + 1; else hi = mid;
		}
		open_rows(lo, nr);
		rows[lo] = R_GAME | g;
		nr++;
	}
	return 0;
}

// ---- favourites on the card -------------------------------------------------------------------------

static void load_favs(void)
{
	fav_n = 0;
	if (f_open(&gfile, FAV_FILE, FA_READ) != FR_OK) return;
	char line[FAV_LEN];
	while (fav_n < FAV_MAX && f_gets(line, sizeof line, &gfile)) {
		int n = strlen(line);
		while (n && (line[n - 1] == '\n' || line[n - 1] == '\r' || line[n - 1] == ' ')) line[--n] = 0;
		if (line[0] != '/') continue;
		strcpy(fav[fav_n], line);
		fav_gone[fav_n++] = 0;
	}
	f_close(&gfile);
}

// Writes the favourites, without those found gone or taken out: only once
// the browser has run FAV_WAIT (a save state saved just before Quit to menu
// could still be copying), or when it leaves to start a game.
static void write_favs(void)
{
	int k = 0;
	for (int j = 0; j < fav_n; j++) if (!fav_gone[j]) { if (k != j) strcpy(fav[k], fav[j]); k++; }
	fav_n = k;
	memset(fav_gone, 0, sizeof fav_gone);
	if (l_kind == L_FAV && !l_loading) { fav_check = fav_n; fav_shown = 0; for (int j = 0; j < fav_n; j++) fav_list[fav_shown++] = j; }
	fav_dirty = 0;
	if (f_open(&gfile, FAV_FILE, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK) return;
	UINT w;
	for (int j = 0; j < fav_n; j++) { f_write(&gfile, fav[j], strlen(fav[j]), &w); f_write(&gfile, "\n", 1, &w); }
	f_close(&gfile);
}
static void flush_favs(void) { if (fav_dirty) write_favs(); }

// ---- the list's content ----------------------------------------------------------------------------

// The list's title: item -1 of its rows. title_changed() draws it again.
static const char *list_title(void)
{
	switch (l_kind) {
	case L_RECENT: return "Recently played";
	case L_FAV:    return "Favourites";
	case L_SET:    return l_saved ? "Saved" : "Settings";
	case L_ALL:    return "All games";
	}
	return "";
}
static void title_changed(void)
{
	Scr *c = &S[LIST];
	int s = slot_for(c, -1);
	if (c->item[s] == -1) c->dirty[s] = 1;
}

static int first_row(int from)
{
	for (int i = from; i < S[LIST].count; i++) if (!is_head(LIST, i)) return i;
	return from;
}

static void list_set_sel(int sel)
{
	Scr *c = &S[LIST];
	if (sel >= c->count) sel = c->count - 1;
	if (sel < 0) sel = 0;
	if (c->count && is_head(LIST, sel)) sel = first_row(sel);
	c->sel = sel; c->pos = sel << 8; c->vel = 0;
}

static void build_favs(void)
{
	fav_shown = 0;
	for (int k = 0; k < fav_n; k++) if (!fav_gone[k]) fav_list[fav_shown++] = k;
}

// Puts kind into the list. Its rows go at the next VBlank and come back as
// they are drawn; the list stays dark until all of them are.
static void list_open(int kind, int sel)
{
	Scr *c = &S[LIST];
	if (reading && kind != L_ALL) { f_closedir(&dir); reading = 0; loaded = 0; }
	need_open = 0;
	l_kind = kind; l_loading = 0; l_saved = 0;
	c->blank = 1;
	g_list = 16;
	switch (kind) {
	case L_RECENT: c->count = recent_n; break;
	case L_SET:    set_open(); c->count = set_count(); break;
	case L_FAV:    c->count = 0; l_loading = 1; fav_check = 0; break;
	case L_ALL:
		if (loaded && !reading) { c->count = nr; break; }
		c->count = 0; l_loading = 1;
		if (reading) f_closedir(&dir);
		reading = 0; loaded = 0; need_open = 1;
		break;
	}
	list_set_sel(sel);
}

// a frame's spare time on what the list is still waiting for
static void list_work(int until)
{
	Scr *c = &S[LIST];
	if (!l_loading) return;
	if (l_kind == L_ALL) {
		if (need_open) { need_open = 0; read_start(); }
		if (!read_step(until)) return;
		c->count = nr;
		l_loading = 0;
		c->blank = 1;
		list_set_sel(sel_mem[L_ALL]);
		return;
	}
	if (l_kind == L_FAV) {
		while (fav_check < fav_n && lines_since_vbl() < until) {
			FILINFO fi;
			if (!fav_gone[fav_check]) fav_gone[fav_check] = f_stat(fav[fav_check], &fi) != FR_OK;
			fav_check++;
		}
		if (fav_check < fav_n) return;
		build_favs();
		c->count = fav_shown;
		l_loading = 0;
		c->blank = 1;
		list_set_sel(sel_mem[L_FAV]);
	}
}

// the list changed under the rows on screen (a favourite taken out)
static void list_refresh(void)
{
	Scr *c = &S[LIST];
	if (l_kind == L_FAV) { build_favs(); c->count = fav_shown; }
	c->blank = 1;
	list_set_sel(c->sel);
}

// ---- resume ---------------------------------------------------------------------------------------
// A game has a save state when its file in /RTS is marked at its end by the
// in-game menu (the kernel makes the file, empty, the first time a game
// starts with Save state on).

static int has_state(const char *path)
{
	static const char mark[16] = { 'E','Z','-','O','m','e','g','a','R','T','C','F','I','L','E','.' };
	const char *f = base_name(path);
	char p[110], got[16];
	int n = strlen(f);
	UINT ret = 0;
	if (gl_rts_on != 1 || n < 5 || n > 99 || Check_file_type((TCHAR *)f) != 0) return 0;
	sprintf(p, "/RTS/%s", f);
	strcpy(p + 5 + n - 3, "rts");
	if (f_open(&gfile, p, FA_READ) != FR_OK) return 0;
	if (f_lseek(&gfile, 0x6FFF0) == FR_OK) f_read(&gfile, got, 16, &ret);
	f_close(&gfile);
	return ret == 16 && !memcmp(got, mark, 16);
}

// ---- moving -----------------------------------------------------------------------------------------

// The screen slide: a softer spring than the lists', about 1/3 s, with no
// overshoot you can see (vel += (15 d - 112 vel) / 256). In 1/4096 px, so
// the last steps don't round to nothing.
static int slide_spring(s32 *pos, s32 *vel, s32 to)
{
	s32 d = to - *pos;
	if (!d && !*vel) return 0;
	if (d > -1024 && d < 1024 && *vel > -256 && *vel < 256) { *pos = to; *vel = 0; return 1; }
	*vel += (15 * d - 112 * *vel) >> 8;
	*pos += *vel;
	return 1;
}

// first letter of an item (Recently played, Favourites); in All games L / R
// go by folder instead
static int letter(int i)
{
	const char *t = l_kind == L_RECENT ? base_name((char *)p_recently_play[i]) :
	                l_kind == L_FAV ? base_name(fav[fav_list[i]]) : "";
	int c = (u8)t[0];
	if (c >= 'a' && c <= 'z') c -= 32;
	return c >= 'A' && c <= 'Z' ? c : '#';
}
static int letter_jump(int dir)
{
	Scr *c = &S[LIST];
	int n = c->count, t = c->sel;
	if (n <= 0) return t;
	if (l_kind == L_ALL) {                     // the next folder's first game, or this / the one before's
		if (dir > 0) {
			int k = t + 1;
			while (k < n && !is_head(LIST, k)) k++;
			return k < n - 1 ? k + 1 : t;
		}
		int h = t - 1;
		while (h >= 0 && !is_head(LIST, h)) h--;    // this folder's head
		if (h == t - 1) {                           // already its first game: the folder before
			h--;
			while (h >= 0 && !is_head(LIST, h)) h--;
		}
		return h < 0 ? 0 : h + 1;
	}
	int cur = letter(t);
	if (dir > 0) {
		while (t < n - 1 && letter(t) == cur) t++;
	} else {
		if (t > 0) t--;
		int l = letter(t);
		while (t > 0 && letter(t - 1) == l) t--;
	}
	return t;
}

static int step_sel(Scr *c, int scr, int d)
{
	int s = c->sel + d;
	while (s >= 0 && s < c->count && is_head(scr, s)) s += d;
	if (s < 0 || s >= c->count) return c->sel;
	return s;
}

// ---- the browser --------------------------------------------------------------------------------------

void browse_reload(void) { loaded = 0; }

static void build_home(void)
{
	home_n = 0;
	if (recent_n) home[home_n++] = H_CONTINUE;
	home[home_n++] = H_RECENT;
	home[home_n++] = H_FAV;
	home[home_n++] = H_ALL;
	home[home_n++] = H_SET;
	S[HOME].count = home_n;
}

static void set_pick(BrowsePick *pick, int recent, int index, int resume, int clean, int keyL)
{
	pick->recent = recent; pick->index = index; pick->resume = resume;
	pick->clean = clean; pick->keyL = keyL;
}

static void dirty_all(void) { for (int s = 0; s < LIST_SLOTS; s++) S[LIST].dirty[s] = 1; }

void browse(TCHAR *path, BrowsePick *pick)
{
	recent_n = get_count();
	load_favs();
	int first = !started, had_continue = home_n && home[0] == H_CONTINUE;
	started = 1;
	build_home();
	if (first) {
		S[HOME].sel = 0;                       // Continue (or the first item if there's nothing to continue)
		view = view_to = view_vel = 0;
		l_kind = L_NONE;
	} else if (had_continue != (home[0] == H_CONTINUE))
		S[HOME].sel += home[0] == H_CONTINUE ? 1 : -1;
	if (S[HOME].sel >= home_n) S[HOME].sel = home_n - 1;
	if (S[HOME].sel < 0) S[HOME].sel = 0;
	S[HOME].pos = S[HOME].sel << 8; S[HOME].vel = 0;
	int kind = l_kind;
	enter();
	if (kind != L_NONE) list_open(kind, S[LIST].sel);
	else S[LIST].count = 0;

	int hold = 0, hold_dir = 0, hold_acc = 0, l_used = 0, sel_used = 0;
#ifdef EZ_TIMING
	u32 last_vbl = vbl;
#endif
	while (1) {
#ifdef EZ_TIMING
		phase = 0;
#endif
		VBlankIntrWait();
#ifdef EZ_TIMING
		phase = 1;
		if (vbl - last_vbl > 1) { sim_t[0][0] += vbl - last_vbl - 1; sim_t[0][l_loading ? 1 : 2]++; sim_t[8][sim_was_moving ? 0 : 1] += vbl - last_vbl - 1; }
		last_vbl = vbl;
#endif
		vblank_work();
#ifdef EZ_TIMING
		{ int d = lines_since_vbl(); if (d > (int)sim_t[7][2]) sim_t[7][2] = d; sim_t[7][0]++; sim_t[7][1] += d; }
#endif

		u16 down, held, up;
		keys_take(&down, &held, &up);
#ifdef EZ_TIMING
		phase = 2;
#endif
		int on_list = view_to != 0;
		Scr *c = on_list ? &S[LIST] : &S[HOME];
		int scr = on_list ? LIST : HOME;

		if (l_saved && ++l_saved > 30) {           // "Saved" for half a second, then Home
			l_saved = 0;
			title_changed();
			view_to = 0;
			on_list = 0;
		}
		int busy = g_all > 0 || l_saved;           // fading in, or "Saved": keys wait
		if (busy) down = up = 0;

		// up/down; held, after a pause it moves on at a speed that builds
		// from 1/7 to 1/2 of a row a frame over two seconds, so it glides
		int move = 0;
		if (down & (KEY_UP | KEY_DOWN)) {
			hold_dir = (down & KEY_UP) ? -1 : 1;
			hold = 0;
			hold_acc = 256 - 37;
			move = hold_dir;
		} else if (hold_dir && !busy && (held & (hold_dir < 0 ? KEY_UP : KEY_DOWN))) {
			hold++;
			if (hold >= 17) {
				int rate = 37 + (hold - 17) * 3 / 4;
				hold_acc += rate > 128 ? 128 : rate;
				if (hold_acc >= 256) { hold_acc -= 256; move = hold_dir; }
			}
		} else hold_dir = 0;
		if (move && !(on_list && l_loading)) c->sel = step_sel(c, scr, move);

		int game = on_list && is_game(c->sel);
		{                                          // the line goes violet on a favourite
			static int was_sel = -1, was_v = -1, was_kind = -1;
			if (S[LIST].sel != was_sel || fav_ver != was_v || l_kind != was_kind) {
				was_sel = S[LIST].sel; was_v = fav_ver; was_kind = l_kind;
				line_fav = is_fav(S[LIST].sel);
			}
		}
		char p[MAX_path_len + 104];

		// L: a letter back when let go, unless it went with A, START or SELECT; R: a letter on
		if (down & KEY_L) l_used = 0;
		if ((held & KEY_L) && (down & (KEY_A | KEY_START | KEY_SELECT))) l_used = 1;
		if ((up & KEY_L) && !l_used && on_list && !l_loading && l_kind != L_NONE)
			c->sel = l_kind == L_SET ? set_section(c->sel, -1) : letter_jump(-1);
		if ((down & KEY_R) && on_list && !l_loading && l_kind != L_NONE)
			c->sel = l_kind == L_SET ? set_section(c->sel, 1) : letter_jump(1);

		// L + SELECT: add or take out a favourite
		if ((down & KEY_SELECT) && (held & KEY_L)) {
			sel_used = 1;
			if (game) {
				game_path(c->sel, p);
				int k = fav_find(p);
				if (k >= 0) fav_gone[k] = 1;       // out of the list now; the file is written without it
				else if (fav_n < FAV_MAX && strlen(p) < FAV_LEN) {
					for (int j = fav_n; j > 0; j--) { strcpy(fav[j], fav[j - 1]); fav_gone[j] = fav_gone[j - 1]; }
					strcpy(fav[0], p);
					fav_gone[0] = 0; fav_n++;
				}
				fav_dirty = 1;
				fav_ver++;
				if (l_kind == L_FAV) list_refresh();
				else c->dirty[slot_for(c, c->sel)] = 1;   // its tick
			}
		}

		// START: Settings; in Settings, save
		if ((down & KEY_START) && !(held & KEY_L)) {
			if (on_list && l_kind == L_SET) {
				set_save();
				l_saved = 1;
				title_changed();
				dirty_all();
			} else {
				if (l_kind == L_ALL || l_kind == L_RECENT || l_kind == L_FAV) sel_mem[l_kind] = S[LIST].sel;
				list_open(L_SET, 0);
				for (int k = 0; k < home_n; k++) if (home[k] == H_SET) S[HOME].sel = k;
				view_to = 240 << 12;
			}
		}

		// L + START: delete the game from the card
		if ((down & KEY_START) && (held & KEY_L) && game && l_kind == L_ALL) {
			char name[100];
			int keep = c->sel;
			ui_display_name(GAME(keep), name, sizeof name);
			leave();
			ui_confirm(gl_LSTART_help, name, "Delete this file from the SD card?", "B|CANCEL|A|DELETE");
			ui_fade_in();
			int yes = 0;
			u16 was = ~REG_KEYINPUT & 0x3FF;
			while (1) {
				VBlankIntrWait();
				u16 k = ~REG_KEYINPUT & 0x3FF, d = k & ~was;
				was = k;
				if (d & KEY_A) { yes = 1; break; }
				if (d & KEY_B) break;
			}
			if (yes) {
				game_path(keep, p);
				f_unlink((TCHAR *)p);
				loaded = 0;
			}
			enter();
			list_open(L_ALL, keep);
			continue;
		}

		// SELECT, let go alone: resume; A or right: open or play (with SELECT: without add-ons, with L: multiboot)
		if ((down & KEY_SELECT) && !(held & KEY_L)) sel_used = 0;
		if ((held & KEY_SELECT) && (down & ~KEY_SELECT)) sel_used = 1;
		int resume = (up & KEY_SELECT) && !sel_used;
		int set_list = on_list && l_kind == L_SET;
		int a = (down & KEY_A) || ((down & KEY_RIGHT) && !set_list);
		if (resume || a) {
			int clean = !resume && (held & KEY_SELECT) != 0, keyL = !resume && (held & KEY_L) != 0;
			if (!on_list) {
				int h = home[S[HOME].sel];
				if (h == H_CONTINUE) {                 // the game played last, from its state if it has one
					int st = !clean && !keyL && has_state((char *)p_recently_play[0]);
					if (!resume || st) {
						set_pick(pick, 1, 0, st, clean, keyL);
						leave();
						return;
					}
				} else if (a) {
					int kd = h == H_RECENT ? L_RECENT : h == H_FAV ? L_FAV : h == H_ALL ? L_ALL : L_SET;
					if (kd != l_kind || kd == L_SET || kd == L_FAV) list_open(kd, kd == L_SET ? 0 : sel_mem[kd]);
					view_to = 240 << 12;
				}
			} else if (!l_loading && c->count) {
				if (game) {
					game_path(c->sel, p);
					int st = resume && has_state(p);
					if (!resume || st) {
						sel_mem[l_kind] = c->sel;
						if (l_kind == L_RECENT) set_pick(pick, 1, c->sel, st, clean, keyL);
						else {                         // its folder, and its file in the entry kept for it
							char *s = strrchr(p, '/');
							*s = 0;
							strcpy(path, p[0] ? p : "/");
							memset(pFilename_buffer[PICK_SLOT].filename, 0, sizeof pFilename_buffer[PICK_SLOT].filename);
							strncpy((char *)pFilename_buffer[PICK_SLOT].filename, s + 1, 99);
							set_pick(pick, 0, PICK_SLOT, st, clean, keyL);
						}
						leave();
						return;
					}
				} else if (set_list && (down & KEY_A)) {
					if (set_change(c->sel, 0)) dirty_all();
				}
			}
		}

		// Settings: left / right change the setting
		if (set_list) {
			int d = (down & KEY_LEFT) ? -1 : (down & KEY_RIGHT) ? 1 : 0;
			if (d && set_change(c->sel, d)) dirty_all();
		}

		// B or left: back (up a folder, or Home)
		int back = (down & KEY_B) || ((down & KEY_LEFT) && !set_list);
		if (back && on_list) {
			if (l_kind != L_SET && l_kind != L_NONE) sel_mem[l_kind] = c->sel;
			view_to = 0;
		}

		// motion: rows on rule_spring, never more than 3 rows from where they go; the slide on its own spring
		int moving = 0;
		for (int k = 0; k < 2; k++) {
			Scr *m = &S[k];
			s32 t = m->sel << 8;
			if (m->pos < t - (3 << 8)) { m->pos = t - (3 << 8); m->vel = 0; }
			if (m->pos > t + (3 << 8)) { m->pos = t + (3 << 8); m->vel = 0; }
			if (rule_spring(&m->pos, &m->vel, m->sel)) moving |= 1 << k;
		}
		int sliding = slide_spring(&view, &view_vel, view_to);

		// fades: in on entering; the list's rows once they are all there
		if (g_all > 0) g_all = g_all > 3 ? g_all - 3 : 0;
		if (g_list > 0 && list_ready()) g_list = g_list > 3 ? g_list - 3 : 0;

		// box art: the chosen game's, once everything is still. It fades out
		// as anything moves; the art in VRAM only changes while none shows.
		// The read starts once the choice has stood for a few frames and no
		// key moves it, while the rows still settle; a game is opened for its
		// code only once they stand still.
		int still = !moving && !sliding && !g_all && !l_loading;
		{
			static int was_h = -1, was_l = -1, was_on = -1, stood;
			if (S[HOME].sel != was_h || S[LIST].sel != was_l || on_list != was_on || hold_dir) stood = 0;
			else if (stood < 255) stood++;
			was_h = S[HOME].sel; was_l = S[LIST].sel; was_on = on_list;
			settled = stood >= 2 && !sliding && !g_all && !l_loading;
		}
		art_rest = settled ? art_rest + 1 : 0;
		{
			static char want[MAX_path_len + 104];
			int side = ART_LIST;
			want[0] = 0;
			if (!on_list && home_n && home[S[HOME].sel] == H_CONTINUE) { strcpy(want, (char *)p_recently_play[0]); side = ART_HOME; }
			else if (on_list && is_game(S[LIST].sel) && !l_saved) game_path(S[LIST].sel, want);
			int same = side == art_side && !strcmp(want, art_path);
			if (settled && !same) {                    // the read can start while the old art fades
				strcpy(art_path, want); art_side = side;
				art_want(want[0] ? want : NULL, side);
				same = 1;
			}
			int show = same && settled && want[0] && art_state() == ART_READY;
#ifdef EZ_TIMING
			{                                          // sim_art: the frame of a press, then of each step to the art showing
				extern volatile u32 sim_art[16];
				static int ws, wst, wk;
				if (down) sim_art[0] = sim_vbl;
				if (settled && !ws) sim_art[13] = sim_vbl;
				if (still && !wst) sim_art[14] = sim_vbl;
				if (art_k && !wk) sim_art[15] = sim_vbl;
				ws = settled; wst = still; wk = art_k;
			}
#endif
			if (!show) art_k = art_k > 13 ? art_k - 13 : 0;
			else if (art_rest >= 6 && art_k < 64) art_k = art_k + 8 > 64 ? 64 : art_k + 8;
		}

		plan_regs();
		// draw what comes next, then read
#ifdef EZ_TIMING
		phase = 3;
#endif
		int left = render(HOME, S[HOME].pos, 150);           // a row takes up to ~70 lines
		left |= render(LIST, S[LIST].pos, 150);
#ifdef EZ_TIMING
		phase = 4;
#endif
		if (!left) list_work(175);                             // a folder entry up to ~40
		if (!left && settled) art_work(185, (still ? ART_OPEN_ROM : 0) | (art_k ? 0 : ART_VRAM));
		// resting on a game with its art up: the codes of the games above and
		// below, so moving to one needn't wait for the list to stand still
		if (!left && still && on_list && art_k == 64 && art_rest > 30) {
			static int pf_sel = -1, pf_kind = -1, pf_step;
			if (S[LIST].sel != pf_sel || l_kind != pf_kind) { pf_sel = S[LIST].sel; pf_kind = l_kind; pf_step = 0; }
			while (pf_step < 2) {
				int t = step_sel(&S[LIST], LIST, pf_step ? -1 : 1);
				if (t == S[LIST].sel || !is_game(t)) { pf_step++; continue; }
				static char pf[MAX_path_len + 104];
				game_path(t, pf);
				if (!art_prefetch(pf)) break;
				pf_step++;
				break;                               // one a frame
			}
		}
		if (!left && fav_dirty && boot_vbl > FAV_WAIT && !moving && !sliding && !l_loading) write_favs();
#ifdef EZ_TIMING
		sim_count(sim_t[sliding ? 2 : moving & 2 ? 1 : moving & 1 ? 4 : 3], lines_since_vbl());
		sim_was_moving = moving || sliding || (art_k > 0 && art_k < 64);
#endif
	}
}
