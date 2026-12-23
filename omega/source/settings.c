// Settings: the rows, their values and what the keys do to them. The browser
// draws them as one of its lists (browse.c). Nothing is written until
// set_save(); then the stock kernel's own save_set_info() stores it in the
// cart's settings block, and the clock is set if it changed.
#include <gba_base.h>
#include <gba_input.h>
#include <gba_systemcalls.h>
#include <stdio.h>
#include <string.h>
#include "ezkernel.h"
#include "Ezcard_OP.h"
#include "RTC.h"
#include "lang.h"
#include "settings.h"
#include "ui/ui.h"

// the stock settings window's state, which save_set_info() writes (setwindow.c)
extern u16 v_reset, v_rts, v_sleep, v_cheat, language_sel, engine_sel;
extern u8 edit_sleephotkey[3], edit_rtshotkey[3];
extern u16 gl_select_lang, gl_engine_sel, gl_ingame_RTC_open_status;
void save_set_info(void);
void CheckLanguage(void);
void CheckSwitch(void);

enum { HEAD, CHOICE, STEP, TOGGLE, KEYS, VALUE };
enum { S_LANG, S_HOUR, S_MIN, S_DAY, S_MONTH, S_YEAR, S_GAMECLOCK, S_RESET, S_RTS, S_SLEEP,
       S_ENGINE, S_SLEEPKEYS, S_MENUKEYS, S_NONE };

typedef struct { u8 kind, id; const char *name; const char *value; } Row;

static const Row rows[] = {
	{ HEAD, S_NONE, "General", 0 },
	{ CHOICE, S_LANG, "Language", 0 },
	{ HEAD, S_NONE, "Clock", 0 },
	{ STEP, S_HOUR, "Hour", 0 },
	{ STEP, S_MIN, "Minute", 0 },
	{ STEP, S_DAY, "Day", 0 },
	{ STEP, S_MONTH, "Month", 0 },
	{ STEP, S_YEAR, "Year", 0 },
	{ TOGGLE, S_GAMECLOCK, "Game clock", 0 },
	{ HEAD, S_NONE, "In game", 0 },
	{ TOGGLE, S_RESET, "Quit to menu", 0 },
	{ TOGGLE, S_RTS, "Save state", 0 },
	{ TOGGLE, S_SLEEP, "Sleep", 0 },
	{ TOGGLE, S_ENGINE, "Patch engine", 0 },
	{ HEAD, S_NONE, "Keys", 0 },
	{ KEYS, S_SLEEPKEYS, "Sleep keys", 0 },
	{ KEYS, S_MENUKEYS, "Menu keys", 0 },
	{ HEAD, S_NONE, "Buttons", 0 },
	{ VALUE, S_NONE, "Move", "UP  DOWN" },
	{ VALUE, S_NONE, "Open or play", "A  RIGHT" },
	{ VALUE, S_NONE, "Back", "B  LEFT" },
	{ VALUE, S_NONE, "Jump a letter", "L  R" },
	{ VALUE, S_NONE, "Favourite", "L + SELECT" },
	{ VALUE, S_NONE, "Resume save state", "SELECT" },
	{ VALUE, S_NONE, "Play without add-ons", "SELECT + A" },
	{ VALUE, S_NONE, "Multiboot", "L + A" },
	{ VALUE, S_NONE, "Delete file", "L + START" },
	{ VALUE, S_NONE, "Settings", "START" },
	{ VALUE, S_NONE, "Change a setting", "LEFT  RIGHT" },
	{ VALUE, S_NONE, "Save settings", "START" },
	{ VALUE, S_NONE, "Leave unsaved", "B" },
	{ VALUE, S_NONE, "Section back / on", "L  R" },
	{ HEAD, S_NONE, "About", 0 },
	{ VALUE, S_NONE, "Version", 0 },
};
#define NROWS ((int)(sizeof rows / sizeof rows[0]))

// ---- the values being edited ----------------------------------------------------

static int val[S_NONE];
static int old[S_NONE];
static u8 keys_sleep[3], keys_menu[3];
static u8 old_sleep[3], old_menu[3];

static const char *const MONTHS[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                        "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
// key numbers as the patch reads them (bit positions in KEYINPUT)
static const char *const KEY_NAME[10] = { "A", "B", "SELECT", "START", "RIGHT", "LEFT", "UP", "DOWN", "R", "L" };
#define K_A 0
#define K_B 1
#define K_SELECT 2
#define K_START 3
#define K_R 8
#define K_L 9
static const u8 PRESETS[][3] = {
	{ K_L, K_R, K_SELECT }, { K_L, K_R, K_START }, { K_L, K_R, K_A }, { K_L, K_R, K_B },
	{ K_SELECT, K_START, K_L }, { K_SELECT, K_START, K_R },
};
#define NPRESETS ((int)(sizeof PRESETS / sizeof PRESETS[0]))

static int days_in(int month, int year)
{
	static const u8 d[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
	return month == 2 && year % 4 == 0 ? 29 : d[month - 1];
}

static int range_lo(int id) { return id == S_DAY || id == S_MONTH ? 1 : 0; }
static int range_hi(int id)
{
	switch (id) {
	case S_HOUR: return 23;
	case S_MIN: return 59;
	case S_DAY: return days_in(val[S_MONTH], val[S_YEAR]);
	case S_MONTH: return 12;
	case S_YEAR: return 99;
	default: return 1;
	}
}

static int preset_of(const u8 *k)
{
	for (int i = 0; i < NPRESETS; i++)
		if (!memcmp(PRESETS[i], k, 3)) return i;
	return -1;
}

// With Save state the only add-on no menu opens in a game: GBApatch.c then
// gives the sleep keys to saving and the menu keys to loading, so that is
// what their rows are called (as in the stock settings).
static int quick(void) { return val[S_RTS] && !val[S_RESET] && !val[S_SLEEP] && !v_cheat; }
static const char *row_name(const Row *r)
{
	if (r->id == S_SLEEPKEYS && quick()) return "Quick save";
	if (r->id == S_MENUKEYS && quick()) return "Quick load";
	return r->name;
}

static void keys_text(const u8 *k, char *out)
{
	out[0] = 0;
	for (int i = 0; i < 3; i++) {
		if (i) strcat(out, " + ");
		strcat(out, k[i] < 10 ? KEY_NAME[k[i]] : "?");
	}
}

static u16 clamp01(u16 v, u16 dflt) { return v == 0 || v == 1 ? v : dflt; }
static u8 key_or(u16 v, u8 dflt) { return v > 9 ? dflt : (u8)v; }

static void load(void)
{
	u8 dt[7];
	rtc_enable();
	rtc_get(dt);
	rtc_disenable();
	val[S_YEAR] = UNBCD(dt[_YEAR]);
	val[S_MONTH] = UNBCD(dt[_MONTH] & 0x1F);
	val[S_DAY] = UNBCD(dt[_DAY] & 0x3F);
	val[S_HOUR] = UNBCD(dt[_HOUR] & 0x3F);
	val[S_MIN] = UNBCD(dt[_MIN] & 0x7F);
	if (val[S_YEAR] > 99) val[S_YEAR] = 0;
	if (val[S_MONTH] < 1 || val[S_MONTH] > 12) val[S_MONTH] = 1;
	if (val[S_DAY] < 1 || val[S_DAY] > days_in(val[S_MONTH], val[S_YEAR])) val[S_DAY] = 1;
	if (val[S_HOUR] > 23) val[S_HOUR] = 0;
	if (val[S_MIN] > 59) val[S_MIN] = 0;

	val[S_LANG] = gl_select_lang == 0xE2E2;
	val[S_GAMECLOCK] = gl_ingame_RTC_open_status == 1;
	val[S_RESET] = clamp01(Read_SET_info(1), 0);
	val[S_RTS] = clamp01(Read_SET_info(2), 0);
	val[S_SLEEP] = clamp01(Read_SET_info(3), 0);
	v_cheat = clamp01(Read_SET_info(4), 0);           // kept as it is: cheats are picked per game
	val[S_ENGINE] = gl_engine_sel == 1;

	keys_sleep[0] = key_or(Read_SET_info(5), K_L);
	keys_sleep[1] = key_or(Read_SET_info(6), K_R);
	keys_sleep[2] = key_or(Read_SET_info(7), K_SELECT);
	keys_menu[0] = key_or(Read_SET_info(8), K_L);
	keys_menu[1] = key_or(Read_SET_info(9), K_R);
	keys_menu[2] = key_or(Read_SET_info(10), K_START);

	memcpy(old, val, sizeof val);
	memcpy(old_sleep, keys_sleep, 3);
	memcpy(old_menu, keys_menu, 3);
}

static int weekday(int y, int m, int d)                // 0 Sunday, for 2000 + y
{
	static const u8 t[12] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 };
	int yy = 2000 + y - (m < 3);
	return (yy + yy / 4 - yy / 100 + yy / 400 + t[m - 1] + d) % 7;
}

static void save(void)
{
	language_sel = val[S_LANG];
	v_reset = val[S_RESET];
	v_rts = val[S_RTS];
	v_sleep = val[S_SLEEP];
	engine_sel = val[S_ENGINE];
	gl_ingame_RTC_open_status = val[S_GAMECLOCK];
	memcpy(edit_sleephotkey, keys_sleep, 3);
	memcpy(edit_rtshotkey, keys_menu, 3);
	save_set_info();
	CheckSwitch();
	CheckLanguage();

	if (val[S_YEAR] != old[S_YEAR] || val[S_MONTH] != old[S_MONTH] || val[S_DAY] != old[S_DAY] ||
	    val[S_HOUR] != old[S_HOUR] || val[S_MIN] != old[S_MIN]) {
		u8 dt[7];
		dt[_YEAR] = val[S_YEAR]; dt[_MONTH] = val[S_MONTH]; dt[_DAY] = val[S_DAY];
		dt[_WKD] = weekday(val[S_YEAR], val[S_MONTH], val[S_DAY]);
		dt[_HOUR] = val[S_HOUR]; dt[_MIN] = val[S_MIN]; dt[_SEC] = 0;
		rtc_enable();
		rtc_set(dt);
		rtc_disenable();
	}
}

static void change(const Row *r, int d)
{
	if (r->kind == TOGGLE) { val[r->id] = d > 0; return; }
	if (r->kind == CHOICE) { val[r->id] = d > 0 ? 1 : 0; return; }
	if (r->kind == STEP) {
		int v = val[r->id] + d;
		if (v < range_lo(r->id)) v = range_lo(r->id);
		if (v > range_hi(r->id)) v = range_hi(r->id);
		val[r->id] = v;
		if (val[S_DAY] > days_in(val[S_MONTH], val[S_YEAR])) val[S_DAY] = days_in(val[S_MONTH], val[S_YEAR]);
		return;
	}
	if (r->kind == KEYS) {
		int sleep = r->id == S_SLEEPKEYS;
		u8 *k = sleep ? keys_sleep : keys_menu;
		int p = preset_of(k), taken = preset_of(sleep ? keys_menu : keys_sleep);
		p = p < 0 ? (d > 0 ? 0 : NPRESETS - 1) : p + d;
		if (p == taken) p += d;                       // the same keys can't do both
		if (p < 0 || p >= NPRESETS) return;
		memcpy(k, PRESETS[p], 3);
	}
}

// ---- what the browser asks ------------------------------------------------------

void set_open(void) { load(); }
int  set_count(void) { return NROWS; }
int  set_head(int i) { return rows[i].kind == HEAD; }
const char *set_name(int i) { return row_name(&rows[i]); }
// the row's value as text, "" for none; *on: white (a switch that is on)
void set_value(int i, char *t, int *on)
{
	const Row *r = &rows[i];
	*on = 0; t[0] = 0;
	switch (r->kind) {
	case TOGGLE: strcpy(t, val[r->id] ? "On" : "Off"); *on = val[r->id]; break;
	case CHOICE: strcpy(t, val[r->id] ? "\xD6\xD0\xCE\xC4" : "English"); break;   // Chinese, in GBK
	case STEP: {
		int v = val[r->id];
		if (r->id == S_MONTH) strcpy(t, MONTHS[v - 1]);
		else if (r->id == S_YEAR) sprintf(t, "%d", 2000 + v);
		else if (r->id == S_HOUR || r->id == S_MIN) sprintf(t, "%02d", v);
		else sprintf(t, "%d", v);
		break;
	}
	case KEYS: keys_text(r->id == S_SLEEPKEYS ? keys_sleep : keys_menu, t); break;
	case VALUE:
		if (r->value) strcpy(t, r->value);
		else sprintf(t, "K 1.10  FW %d", Read_FPGA_ver());
		break;
	}
}
// left / right (d -1 / 1) and A (d 0: flips a switch). Returns 1 if anything changed.
int set_change(int i, int d)
{
	const Row *r = &rows[i];
	int before[S_NONE];
	u8 ks[3], km[3];
	memcpy(before, val, sizeof val); memcpy(ks, keys_sleep, 3); memcpy(km, keys_menu, 3);
	if (d == 0) { if (r->kind == TOGGLE) val[r->id] = !val[r->id]; }
	else change(r, d);
	return memcmp(before, val, sizeof val) || memcmp(ks, keys_sleep, 3) || memcmp(km, keys_menu, 3);
}
void set_save(void) { save(); }
// L / R: the first setting of the previous / next section
int set_section(int i, int d)
{
	int h = -1;
	for (int j = 0; j <= i && j < NROWS; j++) if (rows[j].kind == HEAD) h = j;
	int to = -1;
	if (d > 0) {
		for (int j = h + 1; j < NROWS; j++) if (rows[j].kind == HEAD) { to = j; break; }
	} else {
		for (int j = h - 1; j >= 0; j--) if (rows[j].kind == HEAD) { to = j; break; }
		if (to < 0) to = h;
	}
	if (to < 0) return i;
	for (int j = to; j < NROWS; j++) if (rows[j].kind != HEAD) return j;
	return i;
}
