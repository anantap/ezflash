#include "rule.h"

int rule_spring(s32 *pos, s32 *vel, int sel)
{
	s32 t = sel << 8, d = t - *pos;
	if (!d && !*vel) return 0;
	if (d > -4 && d < 4 && *vel > -4 && *vel < 4) { *pos = t; *vel = 0; return 1; }
	*vel += (60 * d - 180 * *vel) >> 8;          // a spring a little under critical damping
	*pos += *vel;
	return 1;
}
