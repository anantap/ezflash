// The slide rule, after Ukur's: names on a scale that slides under a fixed
// white centre line, ticks that move with it, the outer edges fading out.
#ifndef UI_RULE_H
#define UI_RULE_H
#include "ui.h"

// One scale. pos is the animated position in 1/256 of an item; sel is where
// it is going (its name is the one shown in full, up to 200 px).
typedef const char *(*RuleName)(int i, char *buf, int size);
typedef struct { int count, sel; s32 pos; RuleName name; } RuleScale;

// Works out where scale k (0 or 1) puts its names, on baseline base, and its
// ticks against boundary: up = 1 above it, 0 below. s = 0 leaves k empty.
// The layout stays until the next call for k, so a scale that hasn't moved
// can be drawn again without one.
void rule_layout(int k, const RuleScale *s, int base, int boundary, int up);
// Draws both scales into the rows the strip holds: ticks, names, the outer
// 48 px of rows fy0..fy1 faded to black, then the name on the line in full.
void rule_draw(int fy0, int fy1);
void rule_line(int y, int h);             // the white centre line
void rule_dot(int cy, int a);             // Ukur's square mode dot, a: 0..16

// Moves pos a third of the way to sel, as the prototype's easing. Returns 1 while it moves.
int rule_ease(s32 *pos, int sel);
#endif
