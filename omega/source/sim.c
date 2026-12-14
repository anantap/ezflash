// Emulator preview: the fake SD card and clock. Only built with SIM=1.
#ifdef EZ_SIM
#include <string.h>
#include "sim.h"
#include "ezkernel.h"

// tools/build.sh sim puts the sparse SD image (sim/make-sdcard.py) here.
#define SIM_SD ((const u8 *)0x08800000)

static u32 rd32(const u8 *p) { return p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24; }

u32 sim_read_sectors(u32 sector, u16 count, u8 *buf)
{
	u32 n = rd32(SIM_SD + 12);
	const u8 *idx = SIM_SD + 16, *data = idx + n * 4;
	for (u32 k = 0; k < count; k++, sector++, buf += 512) {
		u32 lo = 0, hi = n;  // the sector list is sorted
		while (lo < hi) {
			u32 mid = (lo + hi) / 2;
			if (rd32(idx + mid * 4) < sector) lo = mid + 1; else hi = mid;
		}
		if (lo < n && rd32(idx + lo * 4) == sector)
			memcpy(buf, data + lo * 512, 512);
		else
			memset(buf, 0, 512);
	}
	return 0;
}

// A clock that starts on 13 December 2026 at 21:41:30 and moves on a second
// every 30 reads (the menu reads it about twice a second). Settings can set it.
static u32 sim_base = 21 * 3600 + 41 * 60 + 30, sim_calls;
static u8 sim_y = 26, sim_mo = 12, sim_d = 13;
static u8 bcd(u32 v) { return (v / 10) << 4 | v % 10; }

void sim_gettime(u8 *out)
{
	u32 s = sim_base + sim_calls++ / 30;
	out[0] = bcd((s / 3600) % 24);
	out[1] = bcd((s / 60) % 60);
	out[2] = bcd(s % 60);
}

void sim_getdate(u8 *out)
{
	u8 t[3];
	sim_gettime(t);
	out[0] = bcd(sim_y); out[1] = bcd(sim_mo); out[2] = bcd(sim_d); out[3] = 0;
	out[4] = t[0]; out[5] = t[1]; out[6] = t[2];
}

void sim_settime(const u8 *d)
{
	sim_y = d[0]; sim_mo = d[1]; sim_d = d[2];
	sim_base = d[4] * 3600 + d[5] * 60 + d[6];
	sim_calls = 0;
}

// The settings block, in RAM: empty (0xFFFF, so the kernel's defaults) until saved.
static u16 sim_set[0x100];
static int sim_set_saved;

u16 sim_read_set(u32 offset)
{
	return sim_set_saved && offset < 0x100 ? sim_set[offset] : 0xFFFF;
}

void sim_save_set(const u16 *buf, u32 bytes)
{
	if (bytes > sizeof sim_set) bytes = sizeof sim_set;
	memcpy(sim_set, buf, bytes);
	sim_set_saved = 1;
}

// No real NOR to walk: the NOR table the preview ROM carries is the list.
u32 sim_nor_count(void)
{
	u32 c = 0;
	while (c < MAX_NOR && pNorFS[c].filename[0] && (u8)pNorFS[c].filename[0] != 0xFF) c++;
	return c;
}
#endif
