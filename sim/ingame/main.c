// A stand-in game for testing the in-game menu (omega/source/gba_rts_patch.s)
// in mGBA. It copies the patch into EWRAM as the kernel copies it onto the end
// of a game, fills in what GBApatch.c fills in, and opens the menu:
//   START   save state on, no cheats
//   SELECT  save state off, two cheats (to see the Cheats row and the
//           "Save state is off" line)
// Reset, Save and Load jump into the game's own IRQ handler and are only
// tested on the cart.
#include <stdint.h>
#include <string.h>

typedef volatile uint16_t vu16;
typedef volatile uint32_t vu32;
#define REG_DISPCNT  (*(vu16 *)0x04000000)
#define REG_VCOUNT   (*(vu16 *)0x04000006)
#define REG_KEYINPUT (*(vu16 *)0x04000130)
#define VRAM         ((vu16 *)0x06000000)
#define CHEAT_ON     (*(vu32 *)0x03007FE0)	// CheatONOFF in the patch

extern char RTS_ReplaceIRQ_start[], RTS_ReplaceIRQ_end[], ingamemenu_now[];
extern char RTS_switch[], Cheat_count[];

// mGBA picks the save type from this string: the menu keeps the screen in SRAM
const char save_tag[] __attribute__((used)) = "SRAM_V113";

#define COPY ((char *)0x02010000)

static void rect(int x, int y, int w, int h, uint16_t c) {
	for (int j = y; j < y + h; j++)
		for (int i = x; i < x + w; i++) VRAM[j * 240 + i] = c;
}

static void game(void) {
	for (int y = 0; y < 160; y++)
		for (int x = 0; x < 240; x++)
			VRAM[y * 240 + x] = (x * 31 / 240) | ((y * 31 / 160) << 5) | (12 << 10);
	rect(20, 100, 200, 40, 0x7FFF);
	rect(24, 104, 192, 32, 0x0C63);
	rect(100, 30, 40, 40, 0x03FF);
}

// the cheat switch, as the menu left it: green on, red off
static void lamp(void) { rect(8, 8, 12, 12, CHEAT_ON == 1 ? 0x03E0 : 0x001F); }

static void open_menu(int rts, int cheats) {
	int n = RTS_ReplaceIRQ_end - RTS_ReplaceIRQ_start;
	memcpy(COPY, RTS_ReplaceIRQ_start, n);
	*(uint32_t *)(COPY + (RTS_switch - RTS_ReplaceIRQ_start)) = rts;
	*(uint32_t *)(COPY + (Cheat_count - RTS_ReplaceIRQ_start)) = cheats;
	void (*menu)(void) = (void (*)(void))(COPY + (ingamemenu_now - RTS_ReplaceIRQ_start));
	menu();		// puts the game's screen back from SRAM
	lamp();
}

int main(void) {
	CHEAT_ON = 0;
	REG_DISPCNT = 0x0403;	// mode 3, BG2
	game();
	lamp();
	uint16_t was = 0x3FF;
	for (;;) {
		while (REG_VCOUNT >= 160) ;
		while (REG_VCOUNT < 160) ;
		uint16_t k = REG_KEYINPUT, down = was & ~k;
		was = k;
		if (down & 8) open_menu(1, 0);
		if (down & 4) open_menu(0, 2);
	}
}
