// Emulator preview (built with SIM=1): stands in for the cart hardware the
// kernel reads, so the menu runs in mGBA with a fake SD card. See sim/README.md.
#ifndef SIM_H
#define SIM_H
#ifdef EZ_SIM
#include <gba_base.h>
u32 sim_read_sectors(u32 sector, u16 count, u8 *buf);
void sim_gettime(u8 *bcd_hms);
void sim_getdate(u8 *bcd7);                 // as rtc_get: y m d wd h m s, BCD
void sim_settime(const u8 *bin7);           // as rtc_set: binary
u16 sim_read_set(u32 offset);
void sim_save_set(const u16 *buf, u32 bytes);
u32 sim_nor_count(void);
#endif
#endif
