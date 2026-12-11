/* level_fixture.h - build a level_t from 14 strings, for tests.
 *
 * Char map (same as the level files):
 *   .  empty      #  wall       ^  spike      <  conveyor left   >  conveyor right
 *   S  start      P  package    H  hatch      C  hidden crate    K  checkpoint
 * Letters only set positions; their tile stays empty.
 */
#ifndef LEVEL_FIXTURE_H
#define LEVEL_FIXTURE_H

#include <string.h>
#include "level.h"

static tpos_t g_fixture_checkpoints[MAX_CHECKPOINTS];

static void fixture_level(level_t *out, uint8_t *tile_buf,
                          const char *const rows[LEVEL_H])
{
    memset(out, 0, sizeof *out);
    out->name = "fixture";
    out->width = (uint16_t)strlen(rows[0]);
    out->tiles = tile_buf;
    out->par_ticks = 600;
    out->checkpoints = g_fixture_checkpoints;
    for (int y = 0; y < LEVEL_H; y++) {
        for (int x = 0; x < out->width; x++) {
            uint8_t t = TILE_EMPTY;
            tpos_t here = { (uint8_t)x, (uint8_t)y };
            switch (rows[y][x]) {
            case '#': t = TILE_WALL; break;
            case '^': t = TILE_SPIKE; break;
            case '<': t = TILE_CONV_L; break;
            case '>': t = TILE_CONV_R; break;
            case 'S': out->start = here; break;
            case 'P': out->package = here; break;
            case 'H': out->hatch = here; break;
            case 'C': out->crate = here; break;
            case 'K':
                if (out->n_checkpoints < MAX_CHECKPOINTS)
                    g_fixture_checkpoints[out->n_checkpoints++] = here;
                break;
            default: break;
            }
            tile_buf[y * out->width + x] = t;
        }
    }
}

#endif /* LEVEL_FIXTURE_H */
