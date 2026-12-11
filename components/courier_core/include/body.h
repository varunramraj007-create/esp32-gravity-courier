/* body.h - a box that walks, falls toward its gravity and collides. */
#ifndef BODY_H
#define BODY_H

#include <stdint.h>
#include "fx.h"

typedef struct {
    fx_t x, y;          /* top-left corner */
    fx_t vx, vy;
    int8_t grav;        /* +1 falls down, -1 falls up */
    uint8_t grounded;   /* standing on something in the gravity direction */
    uint8_t w_px, h_px;
} body_t;

/* Returns 1 if the pixel rectangle overlaps anything solid. */
typedef int (*solid_fn)(void *ctx, int px_x, int px_y, int px_w, int px_h);

/* One tick: walk at want_vx, fall toward grav (capped at MAX_FALL), collide. */
void body_step(body_t *b, fx_t want_vx, solid_fn solid, void *ctx);

/* Flip gravity, only while grounded. Returns 1 if it flipped. */
int body_try_flip(body_t *b);

/* A solid_fn over a level's tiles (ctx is a const level_t *). */
int level_rect_solid(void *lv, int px_x, int px_y, int px_w, int px_h);

/* 1 when the body is completely above or below the play area. */
int body_out_of_level(const body_t *b);

/* Pixel position helpers. */
static inline int body_px_x(const body_t *b) { return FX_TO_PX(b->x); }
static inline int body_px_y(const body_t *b) { return FX_TO_PX(b->y); }

#endif /* BODY_H */
