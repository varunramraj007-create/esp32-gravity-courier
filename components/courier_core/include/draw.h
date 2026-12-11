/* draw.h - draws into one horizontal strip of the screen at a time.
 *
 * A strip is SCREEN_W pixels wide and covers screen rows y0..y0+h-1.
 * Every function takes SCREEN coordinates and clips to both the strip and
 * the screen, so callers draw the whole frame and each strip keeps only
 * its own rows.
 */
#ifndef DRAW_H
#define DRAW_H

#include <stdint.h>
#include "sprite.h"

#define SCREEN_W 240
#define SCREEN_H 240
#define GLYPH_W  5
#define GLYPH_H  7
#define GLYPH_ADVANCE 6   /* glyph plus one column of spacing */

typedef struct {
    uint16_t *px;   /* SCREEN_W * h pixels, RGB565 */
    int y0, h;
} strip_t;

uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b);
void draw_fill(strip_t *s, int x, int y, int w, int h, uint16_t c);
void draw_sprite(strip_t *s, const sprite_t *spr, int x, int y, int flip_v, int flip_h);
void draw_text(strip_t *s, int x, int y, const char *text, uint16_t c, int scale);
int draw_text_width(const char *text, int scale);   /* in pixels, no trailing gap */

#endif /* DRAW_H */
