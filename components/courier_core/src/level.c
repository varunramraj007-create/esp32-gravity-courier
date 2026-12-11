/* level.c - tile map lookups. */
#include "level.h"

tile_t level_tile(const level_t *lv, int tx, int ty)
{
    if (tx < 0 || tx >= lv->width)
        return TILE_WALL;
    if (ty < 0 || ty >= LEVEL_H)
        return TILE_EMPTY;
    return (tile_t)lv->tiles[ty * lv->width + tx];
}

int level_solid(const level_t *lv, int tx, int ty)
{
    tile_t t = level_tile(lv, tx, ty);
    return t == TILE_WALL || t == TILE_CONV_L || t == TILE_CONV_R;
}
