// A stand-in game for testing save states in the in-game menu
// (omega/source/gba_rts_patch.s) in mGBA, with sim/shot's SHOT_BANKS=1. Unlike
// main.c the menu comes in the way it does on the cart: as the interrupt
// handler, in front of the game's own, on L + R + START.
// The game is tiles and a see-through sprite, all moved by one frame counter,
// also kept in EWRAM and VRAM: after a load everything must be back where it
// was at the save, and counting on.
// IN_ROM (the resume-* ROMs): the patch stays in ROM, as on the cart, with
// RTS_resume set by build.sh; SELECT held at the start resumes, else that is
// marked as done. UP held: no sound timer is ever started.
// WAIT: the state is saved while the game waits in the BIOS, and loaded while not.
#include <stdint.h>
#include <string.h>

typedef volatile uint16_t vu16;
typedef volatile uint32_t vu32;
#define R16(a) (*(vu16 *)(0x04000000 + (a)))
#define VRAM ((vu16 *)0x06000000)
#define PAL  ((vu16 *)0x05000000)
#define OAM  ((vu16 *)0x07000000)

#ifdef BOTH                                  // both patches: SELECT held at the start picks the quick keys
#include "rts_layout.h"
extern char RTS_only_irq[];
#endif
#ifdef QUICK                                 // no menu: L + R + SELECT saves, L + R + START loads
#define RTS_ReplaceIRQ_start RTS_only_ReplaceIRQ_start
#define RTS_ReplaceIRQ_end   RTS_only_ReplaceIRQ_end
#define RTS_irq              RTS_only_irq
#else
extern char RTS_switch[];
#endif
extern char RTS_ReplaceIRQ_start[], RTS_ReplaceIRQ_end[], RTS_irq[];
const char save_tag[] __attribute__((used)) = "SRAM_V113";
#define COPY ((char *)0x02010000)

vu32 frames;                                 // IWRAM: read by the script ("peek")
#define IN_EWRAM (*(vu32 *)0x02020000)
#define IN_VRAM  (*(vu32 *)0x06017FF0)       // past what the menu draws over

#ifdef SOUND
// Direct Sound as most games have it (m4a): DMA 1 and 2 feed the FIFOs from two
// buffers of 7 frames, each VBlank fills the next frame's part, and every 7th
// starts the DMAs over. A steady tone; what lies past the buffers is noise, as
// whatever a game keeps there would be.
#define PER 224                              // samples a frame, at 13379 Hz
#define BUF ((volatile int8_t *)0x02030000)
static int left, phase, on;
static void fill(int f) {
	for (int i = 0; i < PER; i++, phase = (phase + 1) % 32) {
		int t = phase < 16 ? phase * 4 - 32 : 96 - phase * 4;
		BUF[f * PER + i] = t; BUF[0x2000 + f * PER + i] = t;
	}
}
static void dmas(void) {
	R16(0xC6) = 0; R16(0xD2) = 0;
	R16(0xC6) = 0xB640; R16(0xD2) = 0xB640;
	left = 7;
}
static void sound(void) {
	if (!on) {
		if (frames < 50) return;
		on = 1;
		uint32_t x = 1;
		for (int i = 0; i < 0x8000; i++) { x ^= x << 13; x ^= x >> 17; x ^= x << 5; BUF[i] = x; }
		for (int f = 0; f < 7; f++) fill(f);
		R16(0x84) = 0x80; R16(0x80) = 0; R16(0x82) = 0xBB0C;
		*(vu32 *)0x040000BC = (uint32_t)BUF; *(vu32 *)0x040000C0 = 0x040000A0;
		*(vu32 *)0x040000C8 = (uint32_t)BUF + 0x2000; *(vu32 *)0x040000CC = 0x040000A4;
		*(vu32 *)0x04000100 = 0x00800000 | (0x10000 - 1254);
		dmas();
		return;
	}
	if (--left == 0) dmas();
	fill((8 - left) % 7);
}
#endif

static void vblank(void) {
	R16(0x202) = 1;
	*(vu16 *)0x03007FF8 |= 1;
	uint32_t f = ++frames;
#ifdef SOUND
	sound();
#endif
	IN_EWRAM = f; IN_VRAM = ~f;
	R16(0x10) = f;                             // the tiles slide
	OAM[0] = 60 | 0x0400; OAM[1] = (f & 127) + 40 | 0xC000; OAM[2] = 0;
	for (int i = 0; i < 16; i++) VRAM[0x7000 + 32 * 18 + 16 - i] = f >> i & 1 ? 1 : 2;   // the counter, in binary
	PAL[3] = (f >> 2) & 31;
}

int main(void) {
	for (int t = 0; t < 4; t++) for (int i = 0; i < 16; i++) VRAM[t * 16 + i] = t * 0x1111;
	for (int i = 0; i < 16; i++) VRAM[4 * 16 + i] = i & 2 ? 0x1122 : 0x2211;
	for (int i = 0; i < 0x400; i++) VRAM[0x7000 + i] = (i / 32) % 5 == 2 ? 3 : 4;
	for (int i = 0; i < 1024; i++) VRAM[0x8000 + i] = 0x1111;
	PAL[0] = 0x2000; PAL[1] = 0x7FFF; PAL[2] = 0x3D08; PAL[256 + 1] = 0x03FF;
	for (int i = 0; i < 128; i++) OAM[i * 4] = 0x0200;
	R16(0x08) = 0x1C00;                        // BG0: map at 0xE000
	R16(0x50) = 0x0140; R16(0x52) = 0x0808;    // the sprite blends with BG0

	int keys = ~R16(0x130);
#ifdef IN_ROM
	*(vu32 *)0x03007FFC = (uint32_t)RTS_irq;
#ifndef BOTH
	*(vu32 *)0x03007FE4 = keys & 4 ? 0 : 0x80000000;
#endif
#ifdef BOTH
	if (keys & 4) *(vu32 *)0x03007FFC = (uint32_t)RTS_only_irq;
	*(vu16 *)0x09C00000 = 0xA0;                // as the kernel does when it starts a game
	rts_layout((volatile unsigned char *)0x0E000000, !(keys & 4));
	*(vu16 *)0x09C00000 = 0;
#endif
#else
	memcpy(COPY, RTS_ReplaceIRQ_start, RTS_ReplaceIRQ_end - RTS_ReplaceIRQ_start);
#ifndef QUICK
	*(vu32 *)(COPY + (RTS_switch - RTS_ReplaceIRQ_start)) = 1;
#endif
	*(vu32 *)0x03007FFC = (uint32_t)(COPY + (RTS_irq - RTS_ReplaceIRQ_start));
#endif
	*(vu32 *)0x03007FE0 = 0;
	*(vu32 *)0x03007FF4 = (uint32_t)vblank;
	R16(4) = 8; R16(0x200) = 1; R16(0x208) = 1;
	R16(0) = 0x1140;                           // mode 0, BG0, sprites
	uint32_t seen = 0;
#ifdef SOUND
	keys = 64;
#endif
#ifdef WAIT                                  // half the time in the BIOS until the next frame, as games wait, half not
	for (;;) if (frames / 256 & 1) __asm__ volatile ("swi 0x050000" ::: "r0", "r1", "r2", "r3", "r12", "lr", "memory");
#endif
	for (;;) { if (frames == 50 && !(keys & 64)) *(vu32 *)0x04000100 = 0x0080FD00; if (seen != frames) seen = frames; }
}
