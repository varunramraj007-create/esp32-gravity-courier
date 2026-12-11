/* tuning.h - the numbers that decide how the game feels.
 * Units: fx (1/16 px) per tick at 60 ticks per second.
 */
#ifndef TUNING_H
#define TUNING_H

#include "fx.h"
#include "level.h"

#define WALK_SPEED        24   /* 1.5 px/tick = 90 px/s */
#define HEAVY_WALK_SPEED  14   /* carrying a heavy package */
#define CONVEYOR_SPEED    12   /* added while standing on a belt */
#define GRAVITY            4   /* 0.25 px/tick^2 */
#define MAX_FALL          96   /* 6 px/tick */

#define ROBOT_W_PX        12
#define ROBOT_H_PX        14
#define PACKAGE_PX        12
#define GRAB_REACH_PX      4   /* how far beyond touching the robot can grab */

_Static_assert(MAX_FALL < FX(TILE_PX), "falling must never skip a whole tile");

#endif /* TUNING_H */
