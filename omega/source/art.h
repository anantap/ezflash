// Box art for the launcher: the thumbnails of the IMGS pack (/IMGS/A/X/AXVE.bmp,
// 120 x 80, named after the game's code in its ROM header), shown as 8-bit
// affine sprites at twice their size.
//
// A thumbnail is read and converted a piece at a time, in a frame's spare
// time: its 224 most used colours (on 4 bits a channel) become the palette,
// and Floyd-Steinberg dithering takes care of the rest. The fade towards the
// names is part of the picture, so a strip has its own palette.
#ifndef ART_H
#define ART_H
#include <gba_base.h>

enum { ART_HOME, ART_LIST };                // which half: Home's left, the list's right
enum { ART_NONE, ART_BUSY, ART_READY };

#define ART_STRIP_T 128                     // its sprites' first tile (in 32 byte units)
#define ART_PAL0    32                      // its colours: OBJ palette 32 .. 255
#define ART_X0      76                      // where the list's picture starts (Home's: -76, at 2x)

// What the launcher wants to show: path NULL for nothing. Drops a read for
// anything else. The art in VRAM changes only while it isn't shown.
void art_want(const char *path, int side);
// Goes on with it until line `until` of the frame. ART_OPEN_ROM: it may open
// a game to read its code (a few frames' worth in a big folder: only once
// the list stands still). ART_VRAM: no art shows, so the palette and the
// tiles may change; without it the read stops short of them.
#define ART_OPEN_ROM 1
#define ART_VRAM     2
void art_work(int until, int flags);
int  art_state(void);
// Reads a game's code into the cache, if it isn't there, so its art can
// start without opening it. Returns 0 if it should be asked again (too late
// in the frame). Opening it can take a few frames: only while all rests.
int  art_prefetch(const char *path);                       // of what was last wanted
void art_reset(void);                       // VRAM was cleared: convert again when wanted
#endif
