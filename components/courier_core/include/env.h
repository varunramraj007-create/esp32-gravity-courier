/* env.h - the level's moving parts: platforms, lasers and conveyor belts.
 * Everything is a pure function of env_ticks, so a checkpoint can rewind it. */
#ifndef ENV_H
#define ENV_H

#include <stdint.h>
#include "body.h"
#include "level.h"

/* Platform top-left in pixels: a at tick 0, b at period/2, back at a at period. */
void env_platform_pos(const platform_def_t *p, uint32_t env_ticks, int *px_x, int *px_y);

/* 1 while the laser is on: the first `on` ticks of each (on+off) cycle. */
int env_laser_on(const laser_def_t *l, uint32_t env_ticks);

/* The beam's hit box in pixels (a thin strip down the middle of its tiles). */
void env_laser_rect(const laser_def_t *l, int *x, int *y, int *w, int *h);

/* Belt push (fx per tick) for a body standing on a conveyor, else 0. */
fx_t env_conveyor_push(const level_t *lv, const body_t *b);

#endif /* ENV_H */
