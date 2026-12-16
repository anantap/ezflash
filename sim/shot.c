// Runs a ROM headless in mGBA, drives the buttons from a script and saves
// screenshots. Linux, needs libmgba-dev.
//   shot ROM SCRIPT OUTDIR
// Script lines:  wait FRAMES | peek ADDR N (hex address, N words to stderr) | press KEY [FRAMES] | hold KEY | release | shot NAME
//                 profile KEY STEPS: hold KEY for STEPS instructions, writing each PC to OUTDIR/profile.bin
// Env: SHOT_SRAM512=1 gives the ROM 64 KB of SRAM; SHOT_BANKS=1 also the Omega's
// 64 KB pages of it, picked by writing to 0x9C00000 (save states live there).
//   bankload FILE : a save state into the Omega's pages
// Keys: A B SELECT START RIGHT LEFT UP DOWN R L (hold combines: hold L+START)
#include <mgba/core/core.h>
#include <mgba/core/config.h>
#include <mgba/core/log.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <mgba/internal/arm/arm.h>
#include <mgba/internal/gba/gba.h>
#include <mgba/core/blip_buf.h>

static const char *names[] = {"A","B","SELECT","START","RIGHT","LEFT","UP","DOWN","R","L"};
static int keymask(const char *s) {
	int m = 0; char buf[64]; strncpy(buf, s, 63); buf[63] = 0;
	for (char *t = strtok(buf, "+"); t; t = strtok(NULL, "+"))
		for (int i = 0; i < 10; i++) if (!strcmp(t, names[i])) m |= 1 << i;
	return m;
}

// The Omega's save memory: 16 pages of 64 KB, the one at 0x0E000000 picked by a
// halfword write to 0x9C00000 (SetRampage in gba_rts_patch.s: 0x00, 0x10 .. 0xF0).
static unsigned char banks[16][0x10000];
static int bank;
static void (*store16)(struct ARMCore *, uint32_t, int16_t, int *);
// After a write to a state's pages (0x40..0xA0) the cart copies them to the SD
// card by itself, for seconds. SRAM used meanwhile came out damaged, on the card
// and in the game: "clash N" at the end counts the frames where that happens.
// A pause of up to 40 frames is still the same save.
static long now, rts_write = -100000, clashes, clash_at = -1;
static uint32_t (*load8)(struct ARMCore *, uint32_t, int *);
static void (*store8)(struct ARMCore *, uint32_t, int8_t, int *);
static void sram_used(void) {
	if (now - rts_write > 40 && now - rts_write < 590 && clash_at != now) { clashes++; clash_at = now; }
}
static uint32_t load8_banks(struct ARMCore *cpu, uint32_t a, int *cycles) {
	if (a >> 24 == 0xE) sram_used();
	return load8(cpu, a, cycles);
}
static void store8_banks(struct ARMCore *cpu, uint32_t a, int8_t v, int *cycles) {
	if (a >> 24 == 0xE) { sram_used(); if (bank >= 4 && bank <= 10) rts_write = now; }
	store8(cpu, a, v, cycles);
}
static void store16_banks(struct ARMCore *cpu, uint32_t a, int16_t v, int *cycles) {
	if (a == 0x09C00000) {
		unsigned char *sram = ((struct GBA *)cpu->master)->memory.savedata.data;
		memcpy(banks[bank], sram, 0x10000);
		bank = (v >> 4) & 15;
		memcpy(sram, banks[bank], 0x10000);
		return;
	}
	store16(cpu, a, v, cycles);
}

static void quiet(struct mLogger *l, int cat, enum mLogLevel lvl, const char *fmt, va_list a) {
	(void)l; (void)cat;
	if (lvl & (mLOG_FATAL | mLOG_ERROR)) { vfprintf(stderr, fmt, a); fputc('\n', stderr); }
}

// wav NAME .. wavend: what is heard meanwhile, 32768 Hz stereo, into OUTDIR/NAME.wav
static FILE *wav;
static void le(FILE *f, unsigned v, int n) { while (n--) { fputc(v & 255, f); v >>= 8; } }
static void wav_open(const char *path) {
	wav = fopen(path, "wb");
	fwrite("RIFF\0\0\0\0WAVEfmt ", 1, 16, wav); le(wav, 16, 4); le(wav, 1, 2); le(wav, 2, 2);
	le(wav, 32768, 4); le(wav, 32768 * 4, 4); le(wav, 4, 2); le(wav, 16, 2);
	fwrite("data\0\0\0\0", 1, 8, wav);
}
static void wav_close(void) {
	long n = ftell(wav);
	fseek(wav, 4, SEEK_SET); le(wav, n - 8, 4); fseek(wav, 40, SEEK_SET); le(wav, n - 44, 4);
	fclose(wav); wav = 0;
}
static void frame(struct mCore *core) {
	now++;
	core->runFrame(core);
	struct blip_t *l = core->getAudioChannel(core, 0), *r = core->getAudioChannel(core, 1);
	for (int n; (n = blip_samples_avail(l)) > 0; ) {
		static short b[2048];
		if (n > 1024) n = 1024;
		blip_read_samples(l, b, n, 1); blip_read_samples(r, b + 1, n, 1);
		if (wav) fwrite(b, 4, n, wav);
	}
}

int main(int argc, char **argv) {
	static struct mLogger logger = { .log = quiet };
	mLogSetDefaultLogger(&logger);
	if (argc < 4) { fprintf(stderr, "usage: shot ROM SCRIPT OUTDIR\n"); return 2; }
	struct mCore *core = mCoreFind(argv[1]);
	if (!core || !core->init(core)) { fprintf(stderr, "no core\n"); return 1; }
	mCoreInitConfig(core, NULL);
	unsigned w, h; core->desiredVideoDimensions(core, &w, &h);
	color_t *fb = calloc(w * h, sizeof(color_t));
	core->setVideoBuffer(core, fb, w);
	if (!mCoreLoadFile(core, argv[1])) { fprintf(stderr, "can't load\n"); return 1; }
	core->reset(core);
	core->setAudioBufferSize(core, 2048);
	blip_set_rates(core->getAudioChannel(core, 0), core->frequency(core), 32768);
	blip_set_rates(core->getAudioChannel(core, 1), core->frequency(core), 32768);
	// SHOT_SRAM512=1: 64 KB of SRAM, as the Omega gives a game (the in-game
	// menu keeps the screen there); mGBA's own guess is 32 KB
	if (getenv("SHOT_SRAM512"))
		GBASavedataInitSRAM512(&((struct GBA *)core->board)->memory.savedata);
	if (getenv("SHOT_BANKS")) {
		struct ARMCore *cpu = core->cpu;
		GBASavedataInitSRAM512(&((struct GBA *)core->board)->memory.savedata);
		store16 = cpu->memory.store16;
		cpu->memory.store16 = store16_banks;
		load8 = cpu->memory.load8; cpu->memory.load8 = load8_banks;
		store8 = cpu->memory.store8; cpu->memory.store8 = store8_banks;
	}
	FILE *sc = fopen(argv[2], "r");
	char line[256]; int held = 0;
	while (fgets(line, sizeof line, sc)) {
		char cmd[32] = "", arg[200] = ""; int n = 0;
		if (sscanf(line, "%31s %199s %d", cmd, arg, &n) < 1 || cmd[0] == '#') continue;
		if (!strcmp(cmd, "wait")) { n = atoi(arg); for (int i = 0; i < n; i++) frame(core); }
		else if (!strcmp(cmd, "press")) {
			core->setKeys(core, held | keymask(arg));
			for (int i = 0; i < (n ? n : 4); i++) frame(core);
			core->setKeys(core, held);
			for (int i = 0; i < 8; i++) frame(core);
		}
		else if (!strcmp(cmd, "profile")) {
			// profile KEY STEPS: hold KEY, step STEPS instructions, write each PC to OUTDIR/profile.txt
			core->setKeys(core, held | keymask(arg));
			struct ARMCore *cpu = core->cpu;
			char path[512]; snprintf(path, sizeof path, "%s/profile.bin", argv[3]);
			FILE *f = fopen(path, "wb");
			snprintf(path, sizeof path, "%s/cycles.bin", argv[3]);
			FILE *fc = fopen(path, "wb");    // the cycles each instruction took, for profile.py
			for (int i = 0; i < n; i++) {
				uint32_t pc = cpu->gprs[ARM_PC]; int32_t c0 = cpu->cycles;
				fwrite(&pc, 4, 1, f); core->step(core);
				int32_t d = cpu->cycles - c0; uint16_t dc = d > 0 && d < 65536 ? d : 0;
				fwrite(&dc, 2, 1, fc);
			}
			fclose(f); fclose(fc);
			core->setKeys(core, held);
		}
		else if (!strcmp(cmd, "peek")) {
			// peek ADDR N: print N words from ADDR (hex)
			uint32_t a = strtoul(arg, 0, 16);
			fprintf(stderr, "peek %08x:", a);
			for (int i = 0; i < (n ? n : 1); i++) fprintf(stderr, " %u", core->rawRead32(core, a + 4 * i, -1));
			fprintf(stderr, "\n");
		}
		else if (!strcmp(cmd, "until")) {
			// until ADDR N: run until the word at ADDR (hex) is N or more, a minute at most
			uint32_t a = strtoul(arg, 0, 16);
			for (int i = 0; i < 3600 && core->rawRead32(core, a, -1) < (uint32_t)n; i++) frame(core);
		}
		else if (!strcmp(cmd, "wav")) { char path[512]; snprintf(path, sizeof path, "%s/%s.wav", argv[3], arg); wav_open(path); }
		else if (!strcmp(cmd, "wavend")) wav_close();
		else if (!strcmp(cmd, "banksave")) {
			// banksave FILE: those pages as the cart would leave them on the SD card
			memcpy(banks[bank], ((struct GBA *)core->board)->memory.savedata.data, 0x10000);
			FILE *f = fopen(arg, "wb"); fwrite(banks[4], 1, 7 * 0x10000, f); fclose(f);
		}
		else if (!strcmp(cmd, "bankload")) {
			// bankload FILE: a save state file (7 pages of 64 KB) into pages 0x40..0xA0
			FILE *f = fopen(arg, "rb");
			if (f) { for (int i = 4; i < 11; i++) if (fread(banks[i], 1, 0x10000, f) != 0x10000) break; fclose(f); }
		}
		else if (!strcmp(cmd, "reset")) { core->reset(core); rts_write = -100000; }    // the kernel, and time, in between
		else if (!strcmp(cmd, "hold")) { held = keymask(arg); core->setKeys(core, held); }
		else if (!strcmp(cmd, "release")) { held = 0; core->setKeys(core, 0); }
		else if (!strcmp(cmd, "shot")) {
			char path[512]; snprintf(path, sizeof path, "%s/%s.ppm", argv[3], arg);
			FILE *f = fopen(path, "wb");
			fprintf(f, "P6\n%u %u\n255\n", w, h);
			for (unsigned i = 0; i < w * h; i++) {
				uint32_t c = fb[i];  // mGBA's 32-bit buffer is 0xXXBBGGRR
				unsigned char px[3] = {c & 0xFF, (c >> 8) & 0xFF, (c >> 16) & 0xFF};
				fwrite(px, 1, 3, f);
			}
			fclose(f);
			printf("%s\n", path);
		}
	}
	if (getenv("SHOT_BANKS")) fprintf(stderr, "clash %ld\n", clashes);
	core->deinit(core);
	return 0;
}
