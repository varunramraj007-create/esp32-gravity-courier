/* sprite.h - a sprite is a small grid of palette indices (0 = transparent).
 * The art lives in the sprites folder; tools/spritec.py turns it into sprites_gen.c. */
#ifndef SPRITE_H
#define SPRITE_H

#include <stdint.h>

typedef struct {
    uint8_t w, h;
    const uint8_t *px;   /* w*h palette indices, row by row */
} sprite_t;

#endif /* SPRITE_H */
