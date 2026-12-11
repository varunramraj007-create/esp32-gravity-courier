/* render_internal.h - shared by render.c and render_menus.c (not public). */
#ifndef RENDER_INTERNAL_H
#define RENDER_INTERNAL_H

#include "draw.h"
#include "render.h"
#include "sprites.h"

/* Palette indices, matching sprites/palette.txt. */
enum {
    PAL_CLEAR, PAL_BLACK, PAL_WHITE, PAL_LGREY, PAL_DGREY, PAL_NAVY, PAL_YELLOW,
    PAL_ORANGE, PAL_RED, PAL_BROWN, PAL_TAN, PAL_CYAN, PAL_BLUE, PAL_LIME,
    PAL_MAGENTA, PAL_STEEL
};
#define COL(i) (g_palette[(i)])

#define TIME_TEXT_LEN 12

void render_play(strip_t *s, const game_t *g);
void render_boot(strip_t *s, const game_t *g);
void render_title(strip_t *s, const game_t *g);
void render_levels(strip_t *s, const game_t *g);
void render_pause(strip_t *s, const game_t *g);
void render_results(strip_t *s, const game_t *g);
void render_settings(strip_t *s, const game_t *g);

void render_text_centered(strip_t *s, int y, const char *text, uint16_t c, int scale);
void render_stars(strip_t *s, int x, int y, int filled, int gap);
void render_format_time(char out[TIME_TEXT_LEN], uint32_t ticks);   /* "mm:ss.t" */

#endif /* RENDER_INTERNAL_H */
