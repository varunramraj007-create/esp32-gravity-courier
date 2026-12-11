/* gif.h - animated GIF writer for game replays.
 *
 * The palette is the game's 16 colours (every pixel the renderer draws comes
 * from it; anything else maps to the nearest entry). Each frame after the
 * first only stores the rectangle that changed, which keeps files small.
 */
#ifndef GIF_H
#define GIF_H

#include <stdint.h>
#include <stdio.h>

typedef struct {
    FILE *f;
    int w, h;
    uint8_t *prev;    /* previous frame as palette indices */
    uint8_t *cur;
    int frames;
} gif_t;

int gif_begin(gif_t *g, const char *path, int w, int h);          /* 0 = ok */
int gif_frame(gif_t *g, const uint16_t *rgb565, int delay_cs);    /* 1/100 s */
int gif_end(gif_t *g);

#endif /* GIF_H */
