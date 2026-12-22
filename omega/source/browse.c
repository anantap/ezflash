// The slide-rule browser (see the prototype in the README). Two scales: the
// folders of the current folder on top (with "Recently played" first on the
// card's top level, and the folder itself when it holds games), the games of
// the folder on the line below. Up/down picks the scale, left/right slides it,
// L/R jump by first letter, A opens or plays, B goes back, START opens
// Settings, SELECT resumes a
// game from its save state, SELECT + A plays without add-ons, L + A multiboot, L + START deletes.
#include <gba_base.h>
#include <gba_input.h>
#include <gba_video.h>
#include <gba_systemcalls.h>
#include <gba_interrupt.h>
#include <stdio.h>
#include <string.h>
#include "ff.h"
#include "ezkernel.h"
#include "lang.h"
#include "browse.h"
#include "settings.h"
#include "ui/rule.h"

extern FM_FILE_FS pFilename_buffer[MAX_files];
extern FM_Folder_FS pFolder[MAX_folder];
extern u8 p_recently_play[10][512];
extern u32 folder_total;
extern FIL gfile;
extern DIR dir;
extern FILINFO fileinfo;
u32 get_count(void);
void Sort_folder(u32 n);
void Sort_file(u32 n);
u32 Check_file_type(TCHAR *pfilename);

// layout (as the prototype)
#define DIR_BASE    32
#define DIR_TICKS   52     // folder ticks stand above this, under the folder names
#define GAME_BASE   88
#define GAME_TICKS  60     // game ticks hang below this, over the game names
#define LINE_Y      40
#define LINE_H      32
#define DOT_ABOVE   13     // 8 px over the folder names
#define DOT_BELOW   101    // 8 px under the game names
#define BAND_Y      8     // what is drawn each frame: under the top line ...
#define BAND_H      112    // ... to just under the lower dot, below a second line
#define BAND_MID    56     // folders above, games below: each half redraws on its own
#define GAMES_Y     72     // the games names fade in below this (the centre line ends here)
#define FADE_Y      16
#define FADE_H      96
#define PATH_BASE   12     // the folder you're in, at the top left
#define HINT_Y      136    // the keys at the bottom: START at the left, SELECT at the right
#define HINT_BASE   148

enum { T_RECENT, T_SELF, T_DIR };

static TCHAR br_path[MAX_path_len] = "/";
static int has_recent, has_self, loaded;
static int dir_sel, game_sel, row;             // row 0: folders, 1: games
static s32 dir_pos, game_pos, dir_vel, game_vel;   // where each scale is, and how fast it moves
static int dot_low = DOT_BELOW;                // the lower square: further down under two lines
static int dot = 0;                            // 0 above (folders) .. 16 below (games)
static int g_for = -1, g_count, g_has_dirs, g_wait;
static int reading, r_count;                   // a folder open in dir, being read for g_for; how many so far
static u16 last_game[MAX_folder + 2];
#ifdef EZ_PERF
static u32 shown_f = ~0u, shown_l = ~0u;       // what perf_note last drew
#endif

static int top_count(void) { return has_recent + has_self + (int)folder_total; }
static int top_kind(int i, int *j)
{
	if (i < has_recent) return T_RECENT;
	i -= has_recent;
	if (i < has_self) return T_SELF;
	*j = i - has_self;
	return T_DIR;
}
static const char *base_name(const char *path)
{
	const char *s = strrchr(path, '/');
	return s ? s + 1 : path;
}
static int at_root(void) { return strcmp(br_path, "/") == 0; }

static const char *top_name(int i, char *buf, int size)
{
	int j = 0;
	switch (top_kind(i, &j)) {
	case T_RECENT: return gl_recently_play;
	case T_SELF:   return at_root() ? "SD" : base_name(br_path);
	default:       strncpy(buf, (char *)pFolder[j].filename, size - 1); buf[size - 1] = 0; return buf;
	}
}
static int recent_mode(void) { int j; return g_for >= 0 && top_kind(g_for, &j) == T_RECENT; }

// In Recently played a game's folder stands over its name when it adds to it:
// "Zelda" over "The Minish Cap". Not a folder that only sorts (a genre, a
// system, two series together as "Mario & Wario"), nor one the name already
// mentions ("Spider-Man", "Spider-Man 2").
static int sorts_only(const char *w, int n)
{
	static const char *const words[] = { "action", "platform", "platformer", "platformers", "adventure", "arcade",
		"fighting", "fighters", "homebrew", "puzzle", "puzzles", "rpg", "rpgs", "racing", "shooter", "shooters",
		"sport", "sports", "strategy", "tactics", "simulation", "sim", "music", "party", "kids", "games", "game",
		"roms", "rom", "gba", "gbc", "gb", "nes", "advance", "color", "boy", "favorites", "favourites", "new",
		"misc", "other", "others", "various", "demos", "demo", "hacks", "translations", "and", 0 };
	for (int i = 0; words[i]; i++) if ((int)strlen(words[i]) == n && !strncasecmp(words[i], w, n)) return 1;
	return 0;
}
static int in_name(const char *w, int n, const char *name)
{
	for (; *name; name++) if (!strncasecmp(name, w, n)) return 1;
	return 0;
}
static int folder_adds(const char *d, int n, const char *name)
{
	int adds = 0;
	if (memchr(d, '&', n)) return 0;
	for (int i = 0; i < n; ) {
		int j = i;
		while (j < n && d[j] != ' ' && d[j] != '-' && d[j] != ',') j++;
		if (j > i && !sorts_only(d + i, j - i)) {
			adds = 1;
			if (j - i > 3 && in_name(d + i, j - i, name)) return 0;
		}
		i = j + 1;
	}
	return adds && !(n == (int)strlen(name) && !strncasecmp(d, name, n));
}

static const char *game_name(int i, char *buf, int size)
{
	if (!recent_mode()) {
		ui_display_name((char *)pFilename_buffer[i].filename, buf, size);
		return buf;
	}
	const char *p = (char *)p_recently_play[i], *file = base_name(p), *d = file - 1;
	ui_display_name(file, buf, size);
	while (d > p && d[-1] != '/') d--;
	int n = d > p ? file - 1 - d : 0;
	if (n > 0 && n <= 40 && folder_adds(d, n, buf)) {       // "folder - game": rule.c puts them on two lines
		memcpy(buf, d, n);
		memcpy(buf + n, " - ", 3);
		ui_display_name(file, buf + n + 3, size - n - 3);
	}
	return buf;
}

static void join(TCHAR *out, const TCHAR *a, const char *b)
{
	if (strcmp(a, "/") == 0) sprintf(out, "/%s", b);
	else sprintf(out, "%s/%s", a, b);
}

// The folder a top item stands for.
static void item_path(int i, TCHAR *out)
{
	int j = 0;
	if (top_kind(i, &j) == T_DIR) join(out, br_path, (char *)pFolder[j].filename);
	else strcpy(out, br_path);
}

// the kernel's own folders on the card's top level hold no games
static int hidden(const char *name)
{
	return at_root() && (!strcasecmp(name, "SAVER") || !strcasecmp(name, "IMGS"));
}

static int is_dir(FILINFO *fi) { return fi->fattrib == AM_DIR || fi->fattrib == 0x30; }

// Reads the current folder: its subfolders, and whether it holds games.
static void read_level(void)
{
	rule_forget(0); rule_forget(1);
	if (reading) { f_closedir(&dir); reading = 0; }
	folder_total = 0;
	has_self = 0;
	if (f_opendir(&dir, br_path) == FR_OK) {
		while (f_readdir(&dir, &fileinfo) == FR_OK && fileinfo.fname[0]) {
			if (fileinfo.fname[0] == '.') continue;
			if (is_dir(&fileinfo)) {
				if (folder_total >= MAX_folder || hidden(fileinfo.fname)) continue;
				memcpy(pFolder[folder_total].filename, fileinfo.fname, 100);
				pFolder[folder_total++].filename[99] = 0;
			} else if (Check_file_type(fileinfo.fname) != 0xff) has_self = 1;
		}
		f_closedir(&dir);
	}
	Sort_folder(folder_total);
	has_recent = at_root();
	g_for = -1;
	memset(last_game, 0, sizeof last_game);
	loaded = 1;
}

// Reads the games of top item i into pFilename_buffer (or the recent list),
// a piece at a time: read_start opens the folder, read_step reads entries
// until the frame's time is up, keeping them in name order as they come
// (order[] holds their indices, each one put in its place by a binary
// search), and puts the buffer itself in that order at the end. A big folder
// on a cart takes the better part of a second to read; this way the menu
// keeps answering meanwhile, and moving on drops the read.
static u16 order[MAX_files];
extern FM_FILE_FS pFilename_temp;

static void read_start(int i)
{
	int j;
	TCHAR p[MAX_path_len];
	if (reading) { f_closedir(&dir); reading = 0; }
	g_count = r_count = 0;
	rule_forget(1);
	g_has_dirs = 0;
	g_for = i;
	if (top_kind(i, &j) == T_RECENT) {
		g_count = get_count();
	} else {
		item_path(i, p);
		if (f_opendir(&dir, p) == FR_OK) { reading = 1; return; }
	}
	game_sel = last_game[i] < g_count ? last_game[i] : 0;
	game_pos = game_sel << 8; game_vel = 0;
}

// Takes order[] into the buffer itself: position k gets entry order[k].
static void read_finish(void)
{
	f_closedir(&dir);
	reading = 0;
	g_count = r_count;
	rule_forget(1);
	for (int i = 0; i < g_count; i++) {
		if (order[i] == i) continue;
		memcpy(&pFilename_temp, &pFilename_buffer[i], sizeof(FM_FILE_FS));
		int j = i;
		while (1) {
			int k = order[j];
			order[j] = j;
			if (k == i) { memcpy(&pFilename_buffer[j], &pFilename_temp, sizeof(FM_FILE_FS)); break; }
			memcpy(&pFilename_buffer[j], &pFilename_buffer[k], sizeof(FM_FILE_FS));
			j = k;
		}
	}
	game_sel = last_game[g_for] < g_count ? last_game[g_for] : 0;
	game_pos = game_sel << 8; game_vel = 0;
}

// order[lo..n) one place on, to make room at lo: from fast IWRAM, as ARM
// (memmove from the cart copies these a byte at a time)
static IWRAM_CODE ARM_CODE __attribute__((noinline, optimize("no-tree-loop-distribute-patterns")))
void order_open(int lo, int n)
{
	for (int k = n; k > lo; k--) order[k] = order[k - 1];
}

// A frame starts once the LCD has passed the scales, not at VBlank: what is
// drawn then has 40 lines more before the LCD comes by again.
#define FRAME_LINE (BAND_Y + BAND_H)
static int since_start(void) { return ((*(vu16 *)0x04000006) + 228 - FRAME_LINE) % 228; }

// Reads on while the frame has time left (until scanline `until` counted
// from the frame's start; 0: to the end). Returns 1 once the folder is read.
static int read_step(int until)
{
	if (!reading) return 1;
	do {
		if (f_readdir(&dir, &fileinfo) != FR_OK || !fileinfo.fname[0]) { read_finish(); return 1; }
		if (fileinfo.fname[0] == '.') continue;
		if (is_dir(&fileinfo)) { g_has_dirs = 1; continue; }
		if (Check_file_type(fileinfo.fname) == 0xff || r_count >= MAX_files) continue;
		int n = r_count++;
		memcpy(pFilename_buffer[n].filename, fileinfo.fname, 100);
		pFilename_buffer[n].filename[99] = 0;
		pFilename_buffer[n].filesize = fileinfo.fsize;
		// its place among those read so far: after any equal name, as a stable sort
		int lo = 0, hi = n;
		const char *t = (const char *)pFilename_buffer[n].filename;
		while (lo < hi) {
			int mid = (lo + hi) >> 1;
			if (strcmp((const char *)pFilename_buffer[order[mid]].filename, t) <= 0) lo = mid + 1; else hi = mid;
		}
		order_open(lo, n);
		order[lo] = n;
	} while (!until || since_start() < until);
	return 0;
}

static void read_games(int i)
{
	read_start(i);
	read_step(0);
}

void browse_reload(void) { loaded = 0; }

// The first time the browser shows (switching on, or coming back from a game
// with Quit to menu, which restarts the kernel): Recently played, on the game
// played last, so A carries on with it. Nothing played yet: the first folder.
static int started;
static void resume_last(void)
{
	started = 1;
	if (!get_count()) return;
	strcpy(br_path, "/");
	read_level();
	dir_sel = 0; dir_pos = 0; dir_vel = 0;
	read_games(0);
	if (g_count) { row = 1; dot = 16; game_sel = 0; }   // on the games, the square below
}

// ---- drawing ---------------------------------------------------------------------

// The folder you're in, at the top left, short of the square in the middle.
// Its lower rows are in the band, so the band draws it too.
static char path_label[40];
static void label_path(void) { if (path_label[0]) ui_label(UI_M, PATH_BASE, path_label, UI_MUTE, 0); }

static void draw_top(void)
{
	path_label[0] = 0;
	if (!at_root()) {
		const char *d = base_name(br_path);
		int n = strlen(d);
		if (n > 36) n = 36;
		memcpy(path_label, d, n); path_label[n] = 0;
		while (n && ui_label_w(path_label) > UI_CX - 16 - UI_M) {
			n -= (u8)path_label[n - 1] >= 0x80 ? 2 : 1;        // a Chinese character is two bytes
			strcpy(path_label + (n > 0 ? n : 0), "...");
		}
	}
	ui_bg(0, 0, UI_W, BAND_Y);
	label_path();
	ui_present(0, 0, UI_W, BAND_Y);
}

// ---- resume ----------------------------------------------------------------------
// SELECT starts the game on the line and loads its save state, when it has
// one: a file in /RTS that the in-game menu has marked at its end (the kernel
// makes the file, empty, the first time a game starts with Save state on).

static int can_resume;                         // the game on the line has a state
static int resume_for = -1;                    // the item looked up: g_for and game_sel, -1 none

static int has_state(void)
{
	static const char mark[16] = { 'E','Z','-','O','m','e','g','a','R','T','C','F','I','L','E','.' };
	const char *f = recent_mode() ? base_name((char *)p_recently_play[game_sel]) : (char *)pFilename_buffer[game_sel].filename;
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

static void draw_hints(void)
{
	ui_bg(0, HINT_Y, UI_W, UI_H - HINT_Y);
	int x = UI_M + ui_label(UI_M, HINT_BASE, "Start", UI_INK, 0) + 6;
	ui_label(x, HINT_BASE, "Settings", UI_MUTE, 0);
	if (can_resume) {
		x = UI_W - UI_M - ui_label(UI_W - UI_M, HINT_BASE, "Resume", UI_MUTE, 2) - 6;
		ui_label(x, HINT_BASE, "Select", UI_INK, 2);
	}
	ui_present(0, HINT_Y, UI_W, UI_H - HINT_Y);
}

// ---- start screen ------------------------------------------------------------------
// Switching on with a save state for the game played last: its name, and A to
// carry on from that state or B for the browser (on that game). Not after Quit
// to menu, which comes back here too (gl_power_on).
static int start_screen(void)
{
	if (!gl_power_on || row != 1 || !recent_mode() || !has_state()) return 0;
	char t[100];
	ui_clock_on = 0;
	ui_bg(0, 0, UI_W, UI_H);
	ui_label(UI_CX, 56, "Last played", UI_MUTE, 1);
	ui_display_name(base_name((char *)p_recently_play[0]), t, sizeof t);
	ui_name_fit(UI_CX, 80, 200, t, UI_INK, 1);
	int x = UI_M + ui_label(UI_M, HINT_BASE, "A", UI_INK, 0) + 6;
	ui_label(x, HINT_BASE, "Continue", UI_MUTE, 0);
	x = UI_W - UI_M - ui_label(UI_W - UI_M, HINT_BASE, "Home", UI_MUTE, 2) - 6;
	ui_label(x, HINT_BASE, "B", UI_INK, 2);
	ui_present_all();
	ui_fade_in();
	u16 was = ~REG_KEYINPUT & 0x3FF;           // a key held since switching on doesn't count
	while (1) {
		VBlankIntrWait();
		u16 now = ~REG_KEYINPUT & 0x3FF, down = now & ~was;
		was = now;
		if (down & KEY_A) return 1;
		if (down & KEY_B) { ui_fade_out(); return 0; }
	}
}

// Looks the game up once it rests on the line; the hint goes as soon as it moves.
static void update_resume(int resting)
{
	int now = resting && row == 1 && g_count && g_for == dir_sel && !reading ? g_for << 16 | game_sel : -1;
	if (now == resume_for) return;
	int had = can_resume;
	resume_for = now;
	can_resume = now >= 0 && has_state();
	if (can_resume != had) draw_hints();
}

// After another screen: clear what the band doesn't cover, then the top line.
static void draw_all(void)
{
	rule_forget(0); rule_forget(1);
	can_resume = 0; resume_for = -1;
	ui_bg(0, 0, UI_W, UI_H);
	ui_present_all();
#ifdef EZ_PERF
	shown_f = shown_l = ~0u;
#endif
	draw_top();
	draw_hints();
}

#ifdef EZ_SIM
// strips that reached the screen after the LCD got to them (a tear), for sim/perf.sh;
// not when both halves are drawn at once, which no longer slides anything
static int late_on;
volatile u32 sim_late[3];                      // strips, late ones, most lines late
static void beam_late(int y)
{
	if (!late_on) return;
	int t = since_start() - (228 - FRAME_LINE + y);
	sim_late[0]++;
	if (t > 0) { sim_late[1]++; if (t > (int)sim_late[2]) sim_late[2] = t; }
}
#endif

static void draw_strips(int y0, int y1)
{
	for (int y = y0; y < y1; y += UI_STRIP_H) {
		ui_strip_begin(y, y1 - y);
		rule_draw(FADE_Y, FADE_Y + FADE_H);
		if (g_for == dir_sel && !reading && !g_count && ui_y0 < GAME_BASE + 4 && ui_y1 > GAME_BASE - 12)
			ui_label(UI_CX, GAME_BASE, recent_mode() ? gl_no_game_played : "No games", UI_MUTE, 1);
		if (ui_y0 < PATH_BASE + 3) label_path();
		rule_line(LINE_Y, LINE_H);
		rule_dot(DOT_ABOVE, 16 - dot);
		rule_dot(dot_low, dot);
		ui_strip_end();
#ifdef EZ_SIM
		beam_late(y);
#endif
	}
}

static int dot_moves;                          // the lower square is on its way: draw on

// part: 1 redraws the folder half, 2 the games half, 4 only the strips with
// the blue squares (while one fades into the other)
static void draw_band(int part)
{
	RuleScale top = { top_count(), dir_sel, dir_pos, top_name };
	RuleScale low = { g_count, game_sel, game_pos, game_name };
	int games = g_for == dir_sel && g_count;
	if (part & 1) rule_layout(0, &top, DIR_BASE, DIR_TICKS, 1);
	if (part & 2) {
		rule_split = recent_mode();
		rule_layout(1, games ? &low : 0, GAME_BASE, GAME_TICKS, 0);
		int to = DOT_BELOW + (rule_two_lines(1) ? 16 : 0);
		dot_low += dot_low < to ? 2 : dot_low > to ? -2 : 0;
		dot_moves = dot_low != to;
	}
#ifdef EZ_SIM
	late_on = (part & 3) != 3;
#endif
	if (part & 3) {
		int y0 = part & 1 ? BAND_Y : BAND_MID, y1 = part & 2 ? BAND_Y + BAND_H : BAND_MID;
		draw_strips(y0, y1);
	}
	if ((part & 5) == 4) draw_strips(DOT_ABOVE & ~7, (DOT_ABOVE & ~7) + UI_STRIP_H);
	if ((part & 6) == 4) draw_strips((dot_low - 2) & ~7, ((dot_low + 2) & ~7) + UI_STRIP_H);
}

// ---- input -------------------------------------------------------------------------

static int first_letter(const char *s)
{
	int c = (u8)s[0];
	return c >= 'a' && c <= 'z' ? c - 32 : c;
}

// The index after (dir 1) or before (dir -1) sel where the first letter changes.
static int letter_jump(RuleScale *s, int dir)
{
	char a[100], b[100];
	int n = s->count, t = s->sel;
	if (n <= 0) return 0;
	int cur = first_letter(s->name(t, a, sizeof a));
	if (dir > 0) {
		while (t < n - 1 && first_letter(s->name(t, b, sizeof b)) == cur) t++;
	} else {
		if (t > 0) t--;
		int c = first_letter(s->name(t, a, sizeof a));
		while (t > 0 && first_letter(s->name(t - 1, b, sizeof b)) == c) t--;
	}
	return t;
}

static void pick_dir(int s)
{
	int n = top_count();
	if (s < 0) s = 0;
	if (s > n - 1) s = n - 1;
	if (s == dir_sel) return;
	if (g_for == dir_sel && !reading && g_for >= 0 && g_for < MAX_folder + 2) last_game[g_for] = game_sel;
	dir_sel = s;
	g_wait = 6;              // read its games once the scale has stopped
}

static void open_dir(int i)
{
	int j = 0;
	if (top_kind(i, &j) != T_DIR) return;
	TCHAR p[MAX_path_len];
	item_path(i, p);
	strcpy(br_path, p);
	read_level();
	dir_sel = 0; dir_pos = 0; dir_vel = 0;
	g_wait = 0;
}

static void go_up(void)
{
	if (at_root()) return;
	char from[100];
	strncpy(from, base_name(br_path), 99); from[99] = 0;
	char *s = strrchr(br_path, '/');
	if (s == br_path) br_path[1] = 0; else *s = 0;
	read_level();
	dir_sel = 0;
	for (int i = 0; i < top_count(); i++) {
		int j = 0;
		if (top_kind(i, &j) == T_DIR && strcmp((char *)pFolder[j].filename, from) == 0) { dir_sel = i; break; }
	}
	dir_pos = dir_sel << 8; dir_vel = 0;
	g_wait = 0;
}

// asks, then deletes the chosen game from the card
static void delete_game(void)
{
	if (recent_mode() || !g_count) return;
	char name[100];
	ui_display_name((char *)pFilename_buffer[game_sel].filename, name, sizeof name);
	ui_confirm(gl_LSTART_help, name, "Delete this file from the SD card?", "B|CANCEL|A|DELETE");
	scanKeys();                                 // only presses from here on count
	keysDown(); keysUp();                       // (libgba keeps presses until they're read)
	while (1) {
		VBlankIntrWait();
		scanKeys();
		u16 k = keysDown();
		if (k & KEY_A) {
			TCHAR p[MAX_path_len];
			item_path(g_for, p);
			f_chdir(p);
			f_unlink((TCHAR *)pFilename_buffer[game_sel].filename);
			int keep = game_sel;
			read_games(g_for);
			game_sel = keep < g_count ? keep : (g_count ? g_count - 1 : 0);
			game_pos = game_sel << 8; game_vel = 0;
			break;
		}
		if (k & KEY_B) break;
	}
}

// Presses are caught in the VBlank interrupt, so a frame that takes longer
// to draw can't drop one.
static volatile u16 k_down, k_up, k_now;
#if defined(EZ_SIM) || defined(EZ_PERF)
#define EZ_TIMING
// timing, read by sim/perf.sh ("peek") and, in a PERF=1 build, shown at the
// bottom of the screen: per part (1..7) count, total and longest draw, in
// scanlines (228 a frame); sim_load the same for reading a folder's games
volatile u32 sim_vbl, sim_t[8][3], sim_load[3];
// scanlines since the frame began (sim_vbl counts at the start of VBlank,
// line 160). Read twice if VBlank came between; and right at line 160 the
// interrupt may not have counted yet (its flag still up in REG_IF).
static u32 SIM_NOW(void)
{
	u32 v, l;
	do { v = sim_vbl; l = ((*(vu16 *)0x04000006) + 68) % 228; } while (v != sim_vbl);
	if (l < 114 && (*(vu16 *)0x04000202 & 1)) v++;
	return v * 228 + l;
}
static void sim_count(volatile u32 *t, u32 d)
{
	t[0]++; t[1] += d;
	if (d > t[2]) t[2] = d;
}
#endif
static void keys_read(void)
{
	u16 k = ~REG_KEYINPUT & 0x3FF;
	k_down |= k & ~k_now;
	k_up |= k_now & ~k;
	k_now = k;
}
static void key_irq(void)
{
#ifdef EZ_TIMING
	sim_vbl++;
#endif
	keys_read();
}
static void keys_on(void)
{
	k_now = ~REG_KEYINPUT & 0x3FF;          // what is held coming in counts as already pressed
	k_down = k_up = 0;
	irqSet(IRQ_VBLANK, key_irq);
	REG_DISPSTAT = (REG_DISPSTAT & 0xFF) | FRAME_LINE << 8;
	irqEnable(IRQ_VCOUNT);
}
static void keys_off(void) { irqDisable(IRQ_VCOUNT); irqSet(IRQ_VBLANK, 0); }
static void keys_take(u16 *down, u16 *held, u16 *up)
{
	REG_IME = 0;
	keys_read();                             // as they are now, not at the last VBlank
	*down = k_down; *up = k_up; *held = k_now;
	k_down = k_up = 0;
	REG_IME = 1;
}

#ifdef EZ_TIMING
// PERF=1: the slowest frame of sliding and the slowest folder read, at the
// top of the screen, to see on a cart whether it keeps up
static void perf_note(void)
{
#ifdef EZ_PERF
	u32 f = 0;
	for (int p = 1; p < 8; p++) if (p != 3 && sim_t[p][2] > f) f = sim_t[p][2];   // 3: a whole redraw after a screen change
	u32 l = sim_load[2];
	if (f == shown_f && l == shown_l) return;
	shown_f = f; shown_l = l;
	char t[48];
	sprintf(t, "FRAME %lu/228   FOLDER %lu MS", (unsigned long)f, (unsigned long)(l * 734 / 10000));
	ui_bg(0, 0, UI_W, BAND_Y);
	ui_label(UI_CX, PATH_BASE, t, UI_MUTE, 1);
	ui_present(0, 0, UI_W, BAND_Y);
#endif
}
#endif

// reading a folder stops at this scanline, counted from the frame's start: a frame of
// sliding takes at most 180 of 228, and a read only runs once it has stopped
#define READ_UNTIL 222

void browse(TCHAR *path, BrowsePick *pick)
{
#ifdef EZ_TIMING
	u32 load_t0 = 0;
#endif
	if (!started) {
		resume_last();
		if (start_screen()) {                   // Continue: the game played last, from its state
			last_game[g_for] = 0;
			pick->recent = 1; pick->index = 0; pick->resume = 1; pick->clean = 0; pick->keyL = 0;
			ui_fade_out();
			return;
		}
	}
	if (!loaded) { read_level(); if (dir_sel >= top_count()) dir_sel = 0; dir_pos = dir_sel << 8; dir_vel = 0; }
	if (top_count() && dir_sel == 0 && has_recent && top_count() > 1 && g_for < 0) {
		dir_sel = 1; dir_pos = 1 << 8; dir_vel = 0;         // start on the first folder, not on Recently played
	}
	if (g_for != dir_sel && top_count()) read_games(dir_sel);
	if (!g_count) row = 0;

	int hold = 0, hold_dir = 0, hold_acc = 0, l_used = 0, sel_used = 0, frame = 0, still = 0, dirty = 1;
	int fade_after = 1;                        // fade in once the scales are drawn (after Settings, or a game that wasn't one)
	int games_fade = 0;                        // the games scale fading in: 16 dark .. 0
	draw_all();
	keys_on();

	while (1) {
		IntrWait(1, IRQ_VCOUNT);
		if (games_fade > 0) { games_fade -= 2; ui_band_dim(GAMES_Y, BAND_Y + BAND_H, games_fade); }
		u16 down, held, up;
		keys_take(&down, &held, &up);

		// settings
		if ((down & KEY_START) && !(held & KEY_L)) {
			if (reading) { f_closedir(&dir); reading = 0; g_for = -1; }
			games_fade = 0;
			ui_fade_out();                      // settings fades in once drawn
			keys_off();
			settings_screen();
			keys_on();
			ui_fade_out();
			draw_all();
			dirty = 1;
			fade_after = 1;
			continue;
		}
		if ((down & KEY_START) && (held & KEY_L)) {
			l_used = 1;
			if (row == 1) { keys_off(); delete_game(); keys_on(); draw_all(); dirty = 1; }
			continue;
		}

		// up/down: which scale
		if ((down & KEY_UP) && row) row = 0;
		if ((down & KEY_DOWN) && !row && g_for == dir_sel && g_count) row = 1;

		// left/right; held, after a pause it moves on at a speed that builds
		// from 1/7 to 1/2 of an item a frame over two seconds, so the scale
		// glides rather than stepping in beats
		int move = 0;
		if (down & (KEY_LEFT | KEY_RIGHT)) {
			hold_dir = (down & KEY_LEFT) ? -1 : 1;
			hold = 0;
			hold_acc = 256 - 37;           // the first repeat comes at frame 17, as before
			move = hold_dir;
		} else if (hold_dir && (held & (hold_dir < 0 ? KEY_LEFT : KEY_RIGHT))) {
			hold++;
			if (hold >= 17) {
				int rate = 37 + (hold - 17) * 3 / 4;
				hold_acc += rate > 128 ? 128 : rate;
				if (hold_acc >= 256) { hold_acc -= 256; move = hold_dir; }
			}
		} else hold_dir = 0;
		if (move) {
			if (row) { int s = game_sel + move; if (s >= 0 && s < g_count) game_sel = s; }
			else pick_dir(dir_sel + move);
		}

		// L / R: a letter back / on. L acts when let go, unless A or START went with it.
		if (down & KEY_L) l_used = 0;
		if ((up & KEY_L) && !l_used) {
			RuleScale s = row ? (RuleScale){ g_count, game_sel, 0, game_name } : (RuleScale){ top_count(), dir_sel, 0, top_name };
			int t = letter_jump(&s, -1);
			if (row) game_sel = t; else pick_dir(t);
		}
		if (down & KEY_R) {
			RuleScale s = row ? (RuleScale){ g_count, game_sel, 0, game_name } : (RuleScale){ top_count(), dir_sel, 0, top_name };
			int t = letter_jump(&s, 1);
			if (row) game_sel = t; else pick_dir(t);
		}

		// A: open or play; SELECT, let go without A: resume
		if (down & KEY_SELECT) sel_used = 0;
		if ((held & KEY_SELECT) && (down & ~KEY_SELECT)) sel_used = 1;
		int resume = (up & KEY_SELECT) && !sel_used && can_resume;
		if ((down & KEY_A) || resume) {
			if (held & KEY_L) l_used = 1;
			if (row == 1 && g_count) {
				last_game[g_for] = game_sel;
				pick->recent = recent_mode();
				pick->index = game_sel;
				pick->resume = resume;
				pick->clean = !resume && (held & KEY_SELECT) != 0;
				pick->keyL = !resume && (held & KEY_L) != 0;
				if (!pick->recent) item_path(g_for, path);
				ui_fade_out();                  // the loading screen fades in
				keys_off();
				return;
			}
			if (row == 0 && top_count()) {
				int j = 0;
				if (g_for != dir_sel) read_start(dir_sel);
				read_step(0);
				if (top_kind(dir_sel, &j) == T_DIR && g_has_dirs) { open_dir(dir_sel); draw_top(); }
				else if (g_count) row = 1;
			}
		}
		// B: back to the folders, then up a folder
		if (down & KEY_B) {
			if (row) row = 0;
			else if (!at_root()) { go_up(); draw_top(); }
		}

		// the games follow the folder once it has stopped (read a piece a frame,
		// after drawing, below); moving on drops a read
		if (reading && g_for != dir_sel) { f_closedir(&dir); reading = 0; g_for = -1; }
		if (g_for != dir_sel) {
			if (g_wait > 0) g_wait--;
			if (g_wait <= 0 && (dir_pos >> 8) == dir_sel) {
#ifdef EZ_TIMING
				load_t0 = SIM_NOW();
#endif
				read_start(dir_sel);
				if (!reading) { dirty = 1; if (g_count) { games_fade = 16; ui_band_dim(GAMES_Y, BAND_Y + BAND_H, 16); } }
			}
		}
		if (!g_count) row = 0;

		int part = rule_spring(&dir_pos, &dir_vel, dir_sel) | rule_spring(&game_pos, &game_vel, game_sel) << 1;
		if (dot_moves) part |= 2;
		int t = row ? 16 : 0;
		if (dot != t) { dot += dot < t ? 1 : -1; part |= 4; }      // about 0.25 s from one to the other
		still = part || hold_dir || move ? 0 : still + 1;
		// the arrows only move the scales and the square, drawn above as they move
		if (dirty || (down & ~(KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT))) part = 3;
#ifdef EZ_TIMING
		u32 t0 = SIM_NOW();
#endif
		if (part) draw_band(part);
		if (fade_after) { ui_fade_in(); fade_after = 0; }
#ifdef EZ_TIMING
		if (part) sim_count(sim_t[part], SIM_NOW() - t0);
		if (frame % 30 == 0) perf_note();
#endif
		dirty = 0;
		frame++;
		update_resume(still > 5);
		if (reading && read_step(READ_UNTIL)) {
			dirty = 1;
			if (g_count) { games_fade = 16; ui_band_dim(GAMES_Y, BAND_Y + BAND_H, 16); }
#ifdef EZ_TIMING
			sim_count(sim_load, SIM_NOW() - load_t0);
#endif
		}
	}
}
