// Emulator preview: the fake SD card and clock. Only built with SIM=1.
#ifdef EZ_SIM
#include <string.h>
#include "sim.h"
#include "ez_define.h"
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

// A clock that starts at 21:41:30 and runs at about real speed: the menu asks
// for the time once per loop, every second frame.
void sim_gettime(u8 *bcd)
{
	static u32 calls;
	u32 s = 21 * 3600 + 41 * 60 + 30 + calls++ / 30;
	u32 h = (s / 3600) % 24, m = (s / 60) % 60, sec = s % 60;
	bcd[0] = (h / 10) << 4 | h % 10;
	bcd[1] = (m / 10) << 4 | m % 10;
	bcd[2] = (sec / 10) << 4 | sec % 10;
}

// No real NOR to walk: the NOR table the preview ROM carries is the list.
u32 sim_nor_count(void)
{
	u32 c = 0;
	while (c < MAX_NOR && pNorFS[c].filename[0] && (u8)pNorFS[c].filename[0] != 0xFF) c++;
	return c;
}
#endif
