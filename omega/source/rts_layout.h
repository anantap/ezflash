// The two in-game patches keep the registers of a save state in the same 128
// bytes (page 0xA0, 0x8400), but not at the same places:
//            gba_rts_patch.s (the menu)        gba_rts_only.s (the quick keys)
//   0x30     the game's sp and lr              IME, then timers 0-3 CNT_H
//   0x40     sound registers 0x60-0x91         nothing
//   0x50     (sound)                           the game's sp and lr
//   0x72     DMA 0-3 CNT_H                     nothing
// A state saved with one and loaded with the other (Settings changed in
// between) gave the game a wrong stack. rts_layout rewrites those bytes for
// the patch about to be used, from the I/O registers the state also holds.
// p: page 0xA0 in SRAM, only read and written a byte at a time.
#ifndef RTS_LAYOUT_H
#define RTS_LAYOUT_H

static unsigned rts_get(volatile unsigned char *p, int at) { return p[at] | p[at + 1] << 8; }
static void rts_put(volatile unsigned char *p, int at, unsigned v) { p[at] = v; p[at + 1] = v >> 8; }
// a stack pointer: in IWRAM or EWRAM, and a whole word
static int rts_is_sp(volatile unsigned char *p, int at)
{
	unsigned hi = rts_get(p, at + 2), lo = rts_get(p, at);
	return !(lo & 3) && ((hi == 0x0300 && lo >= 0x100 && lo < 0x8000) || (hi >= 0x0200 && hi <= 0x0203));
}

// Returns 1 if it changed something.
static int rts_layout(volatile unsigned char *p, int menu)
{
	enum { R = 0x8400, IO = 0x9000 };
	int i, at30 = rts_is_sp(p, R + 0x30), at50 = rts_is_sp(p, R + 0x50);
	if (menu && !at30 && at50) {
		// gba_rts_only.s switches IME and the timers off before it keeps the I/O
		rts_put(p, IO + 0x208, rts_get(p, R + 0x30));
		for (i = 0; i < 4; i++) rts_put(p, IO + 0x102 + 4 * i, rts_get(p, R + 0x32 + 2 * i));
		for (i = 0; i < 8; i++) p[R + 0x30 + i] = p[R + 0x50 + i];
		for (i = 0; i < 0x32; i++) p[R + 0x40 + i] = p[IO + 0x60 + i];
		for (i = 0; i < 4; i++) rts_put(p, R + 0x72 + 2 * i, rts_get(p, IO + 0xBA + 12 * i));
		return 1;
	}
	if (!menu && at30 && !at50) {
		for (i = 0; i < 4; i++) rts_put(p, IO + 0xBA + 12 * i, rts_get(p, R + 0x72 + 2 * i));
		for (i = 0; i < 8; i++) p[R + 0x50 + i] = p[R + 0x30 + i];
		rts_put(p, R + 0x30, rts_get(p, IO + 0x208));
		for (i = 0; i < 4; i++) rts_put(p, R + 0x32 + 2 * i, rts_get(p, IO + 0x102 + 4 * i));
		return 1;
	}
	return 0;
}
#endif
