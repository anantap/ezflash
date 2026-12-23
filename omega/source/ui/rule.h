// The lists' motion, after Ukur's slide rule.
#ifndef UI_RULE_H
#define UI_RULE_H
#include "ui.h"

// Moves pos towards sel on a spring, vel its speed (both in 1/256 of an
// item, per frame): it starts softly, carries its speed when sel moves on
// (holding a direction glides), and settles in about 8 frames without
// overshooting. Set vel to 0 wherever pos jumps. Returns 1 while it moves.
int rule_spring(s32 *pos, s32 *vel, int sel);
#endif
