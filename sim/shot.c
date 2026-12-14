// Runs a ROM headless in mGBA, drives the buttons from a script and saves
// screenshots. Linux, needs libmgba-dev.
//   shot ROM SCRIPT OUTDIR
// Script lines:  wait FRAMES | press KEY [FRAMES] | hold KEY | release | shot NAME
//                 profile KEY STEPS: hold KEY for STEPS instructions, writing each PC to OUTDIR/profile.bin
// Env: SHOT_SRAM512=1 gives the ROM 64 KB of SRAM.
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

static const char *names[] = {"A","B","SELECT","START","RIGHT","LEFT","UP","DOWN","R","L"};
static int keymask(const char *s) {
	int m = 0; char buf[64]; strncpy(buf, s, 63); buf[63] = 0;
	for (char *t = strtok(buf, "+"); t; t = strtok(NULL, "+"))
		for (int i = 0; i < 10; i++) if (!strcmp(t, names[i])) m |= 1 << i;
	return m;
}

static void quiet(struct mLogger *l, int cat, enum mLogLevel lvl, const char *fmt, va_list a) {
	(void)l; (void)cat;
	if (lvl & (mLOG_FATAL | mLOG_ERROR)) { vfprintf(stderr, fmt, a); fputc('\n', stderr); }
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
	// SHOT_SRAM512=1: 64 KB of SRAM, as the Omega gives a game (the in-game
	// menu keeps the screen there); mGBA's own guess is 32 KB
	if (getenv("SHOT_SRAM512"))
		GBASavedataInitSRAM512(&((struct GBA *)core->board)->memory.savedata);
	FILE *sc = fopen(argv[2], "r");
	char line[256]; int held = 0;
	while (fgets(line, sizeof line, sc)) {
		char cmd[32] = "", arg[200] = ""; int n = 0;
		if (sscanf(line, "%31s %199s %d", cmd, arg, &n) < 1 || cmd[0] == '#') continue;
		if (!strcmp(cmd, "wait")) { n = atoi(arg); for (int i = 0; i < n; i++) core->runFrame(core); }
		else if (!strcmp(cmd, "press")) {
			core->setKeys(core, held | keymask(arg));
			for (int i = 0; i < (n ? n : 4); i++) core->runFrame(core);
			core->setKeys(core, held);
			for (int i = 0; i < 8; i++) core->runFrame(core);
		}
		else if (!strcmp(cmd, "profile")) {
			// profile KEY STEPS: hold KEY, step STEPS instructions, write each PC to OUTDIR/profile.txt
			core->setKeys(core, held | keymask(arg));
			struct ARMCore *cpu = core->cpu;
			char path[512]; snprintf(path, sizeof path, "%s/profile.bin", argv[3]);
			FILE *f = fopen(path, "wb");
			for (int i = 0; i < n; i++) { uint32_t pc = cpu->gprs[ARM_PC]; fwrite(&pc, 4, 1, f); core->step(core); }
			fclose(f);
			core->setKeys(core, held);
		}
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
	core->deinit(core);
	return 0;
}
