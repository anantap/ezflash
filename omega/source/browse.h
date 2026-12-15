// The slide-rule browser: folders on the top scale, the games of the folder
// on the line below. Runs until a game is chosen.
#ifndef BROWSE_H
#define BROWSE_H
#include "ff.h"

typedef struct {
	int recent;      // 1: index is a line of the recently played list (p_recently_play)
	int index;       // otherwise pFilename_buffer[index], in the folder put in path
	int clean;       // SELECT + A: start without add-ons, this once
	int resume;      // SELECT: load its save state once it runs
	int keyL;        // L was held (L + A)
} BrowsePick;

void browse(TCHAR *path, BrowsePick *pick);
void browse_reload(void);     // after a game failed to start: read the card again
#endif
