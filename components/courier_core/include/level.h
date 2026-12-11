/* level.h - level data (generated from the levels folder) and tile lookups. */
#ifndef LEVEL_H_INCLUDED
#define LEVEL_H_INCLUDED

#include <stdint.h>

#define LEVEL_H          14   /* play area height in tiles */
#define TILE_PX          16
#define LEVEL_MAX_W      256  /* tiles */
#define MAX_PLATFORMS    8
#define MAX_LASERS       8
#define MAX_CHECKPOINTS  8

typedef enum {
    TILE_EMPTY = 0,
    TILE_WALL,
    TILE_SPIKE,
    TILE_CONV_L,
    TILE_CONV_R,
} tile_t;

typedef struct { uint8_t x, y; } tpos_t;

/* A platform w tiles wide and 1 tall, moving a -> b -> a over `period` ticks. */
typedef struct {
    tpos_t a, b;
    uint8_t w;
    uint16_t period;
} platform_def_t;

/* A laser beam starting at `at`, `len` tiles long, on for `on` ticks then off
 * for `off` ticks; `phase` shifts the cycle. */
typedef struct {
    tpos_t at;
    uint8_t len;
    uint8_t vertical;
    uint16_t on, off, phase;
} laser_def_t;

typedef struct {
    const char *name;
    uint8_t zone;                 /* 0 Loading Dock, 1 Assembly Line, 2 Furnace */
    uint16_t width;               /* tiles */
    const uint8_t *tiles;         /* row-major, width * LEVEL_H, values tile_t */
    tpos_t start, package, hatch, crate;
    uint8_t heavy;                /* package is heavy */
    uint16_t par_ticks;
    uint8_t n_platforms;
    const platform_def_t *platforms;
    uint8_t n_lasers;
    const laser_def_t *lasers;
    uint8_t n_checkpoints;
    const tpos_t *checkpoints;
} level_t;

/* Outside the sides counts as wall; above and below is open (you can fall out). */
tile_t level_tile(const level_t *lv, int tx, int ty);

/* Walls and conveyors are solid. */
int level_solid(const level_t *lv, int tx, int ty);

#endif /* LEVEL_H_INCLUDED */
