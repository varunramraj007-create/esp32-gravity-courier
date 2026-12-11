/* draw.c - clipped fills, sprites and 5x7 text into a strip. */
#include <string.h>
#include "draw.h"
#include "sprites.h"

#define FONT_FIRST 32
#define FONT_LAST  126

static int max_i(int a, int b) { return a > b ? a : b; }
static int min_i(int a, int b) { return a < b ? a : b; }

uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b)
{
    return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

/* Screen rows this strip shows: [top, bottom). */
static int strip_top(const strip_t *s) { return max_i(s->y0, 0); }
static int strip_bottom(const strip_t *s) { return min_i(s->y0 + s->h, SCREEN_H); }

void draw_fill(strip_t *s, int x, int y, int w, int h, uint16_t c)
{
    int x0 = max_i(x, 0), x1 = min_i(x + w, SCREEN_W);
    int y0 = max_i(y, strip_top(s)), y1 = min_i(y + h, strip_bottom(s));
    for (int yy = y0; yy < y1; yy++) {
        uint16_t *row = s->px + (yy - s->y0) * SCREEN_W;
        for (int xx = x0; xx < x1; xx++)
            row[xx] = c;
    }
}

void draw_sprite(strip_t *s, const sprite_t *spr, int x, int y, int flip_v, int flip_h)
{
    int sy0 = max_i(0, strip_top(s) - y), sy1 = min_i(spr->h, strip_bottom(s) - y);
    int sx0 = max_i(0, -x), sx1 = min_i(spr->w, SCREEN_W - x);
    for (int sy = sy0; sy < sy1; sy++) {
        const uint8_t *src = spr->px + (flip_v ? spr->h - 1 - sy : sy) * spr->w;
        uint16_t *dst = s->px + (y + sy - s->y0) * SCREEN_W + x;
        for (int sx = sx0; sx < sx1; sx++) {
            uint8_t idx = src[flip_h ? spr->w - 1 - sx : sx];
            if (idx)
                dst[sx] = g_palette[idx];
        }
    }
}

static const uint8_t *glyph(char ch)
{
    unsigned char u = (unsigned char)ch;
    if (u < FONT_FIRST || u > FONT_LAST)
        u = '?';
    return g_font5x7[u - FONT_FIRST];
}

void draw_text(strip_t *s, int x, int y, const char *text, uint16_t c, int scale)
{
    if (y >= strip_bottom(s) || y + GLYPH_H * scale <= strip_top(s))
        return;
    for (; *text; text++, x += GLYPH_ADVANCE * scale) {
        if (x >= SCREEN_W)
            return;
        const uint8_t *g = glyph(*text);
        for (int r = 0; r < GLYPH_H; r++)
            for (int col = 0; col < GLYPH_W; col++)
                if ((g[r] >> (GLYPH_W - 1 - col)) & 1)
                    draw_fill(s, x + col * scale, y + r * scale, scale, scale, c);
    }
}

int draw_text_width(const char *text, int scale)
{
    int n = (int)strlen(text);
    return n ? (n * GLYPH_ADVANCE - 1) * scale : 0;
}
