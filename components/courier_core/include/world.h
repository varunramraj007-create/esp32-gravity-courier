/* world.h - one level being played: robot, package, hazards, checkpoints. */
#ifndef WORLD_H
#define WORLD_H

#include <stdint.h>
#include "body.h"
#include "level.h"

/* Events returned by world_step (several can happen in one tick). */
enum {
    EV_FLIP         = 1 << 0,
    EV_GRAB         = 1 << 1,
    EV_DROP         = 1 << 2,
    EV_FAIL         = 1 << 3,
    EV_CHECKPOINT   = 1 << 4,
    EV_CRATE        = 1 << 5,
    EV_DELIVERED    = 1 << 6,
    EV_DROP_REFUSED = 1 << 7,
};

typedef enum { PKG_LOOSE, PKG_CARRIED } pkg_state_t;

/* Everything a checkpoint restores. */
typedef struct {
    body_t robot;
    body_t pkg;
    pkg_state_t pkg_state;
    int8_t facing;          /* +1 right, -1 left */
    uint32_t env_ticks;     /* drives platforms and lasers */
} world_snap_t;

typedef struct {
    const level_t *lv;
    world_snap_t s;           /* current state */
    world_snap_t checkpoint;  /* restored on a fail */
    uint32_t timer_ticks;     /* level timer: NOT restored on a fail */
    uint8_t crate_found;      /* kept across fails, reset by Restart */
    uint8_t delivered;
    uint8_t last_checkpoint;  /* index, or 0xFF for none */
} world_t;

void world_init(world_t *w, const level_t *lv);

/* One 60 Hz tick. held = buttons down, pressed = buttons newly pressed.
 * Returns a mask of EV_* events. Does nothing once delivered. */
uint16_t world_step(world_t *w, uint8_t held, uint8_t pressed);

/* 0 before delivery; else 1 + under par + crate found. */
int world_stars(const world_t *w);

/* Collision queries over tiles and moving parts (ctx is a world_t *). */
int world_rect_solid(void *w, int px_x, int px_y, int px_w, int px_h);
int world_rect_hazard(const world_t *w, int px_x, int px_y, int px_w, int px_h);

#endif /* WORLD_H */
