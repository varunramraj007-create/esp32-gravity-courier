/* env.c - moving platforms, laser timing and conveyor belts. */
#include "env.h"
#include "tuning.h"

#define LASER_BEAM_PX 4

static int lerp(int from, int to, uint32_t step, uint32_t steps)
{
    return from + (to - from) * (int)step / (int)steps;
}

void env_platform_pos(const platform_def_t *p, uint32_t env_ticks, int *px_x, int *px_y)
{
    uint32_t period = p->period < 2 ? 2 : p->period;
    uint32_t c = env_ticks % period, half = period / 2;
    int ax = p->a.x * TILE_PX, ay = p->a.y * TILE_PX;
    int bx = p->b.x * TILE_PX, by = p->b.y * TILE_PX;
    if (c < half) {
        *px_x = lerp(ax, bx, c, half);
        *px_y = lerp(ay, by, c, half);
    } else {
        *px_x = lerp(bx, ax, c - half, period - half);
        *px_y = lerp(by, ay, c - half, period - half);
    }
}

int env_laser_on(const laser_def_t *l, uint32_t env_ticks)
{
    uint32_t cycle = (uint32_t)l->on + l->off;
    if (cycle == 0)
        return 0;
    return (env_ticks + l->phase) % cycle < l->on;
}

void env_laser_rect(const laser_def_t *l, int *x, int *y, int *w, int *h)
{
    int inset = (TILE_PX - LASER_BEAM_PX) / 2;
    if (l->vertical) {
        *x = l->at.x * TILE_PX + inset;  *w = LASER_BEAM_PX;
        *y = l->at.y * TILE_PX;          *h = l->len * TILE_PX;
    } else {
        *x = l->at.x * TILE_PX;          *w = l->len * TILE_PX;
        *y = l->at.y * TILE_PX + inset;  *h = LASER_BEAM_PX;
    }
}

fx_t env_conveyor_push(const level_t *lv, const body_t *b)
{
    if (!b->grounded)
        return 0;
    int cx = body_px_x(b) + b->w_px / 2;
    int feet = b->grav > 0 ? body_px_y(b) + b->h_px : body_px_y(b) - 1;
    int tx = cx >= 0 ? cx / TILE_PX : -1;
    int ty = feet >= 0 ? feet / TILE_PX : -1;
    switch (level_tile(lv, tx, ty)) {
    case TILE_CONV_R: return CONVEYOR_SPEED;
    case TILE_CONV_L: return -CONVEYOR_SPEED;
    default:          return 0;
    }
}
