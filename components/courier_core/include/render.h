/* render.h - draws any screen of the game, one horizontal strip at a time.
 *
 * Both the ESP32 (strips sent over SPI with DMA) and the host player (strips
 * written into a PNG/GIF frame) call render_strip; the output is identical
 * whatever the strip height, which the tests check.
 */
#ifndef RENDER_H
#define RENDER_H

#include <stdint.h>
#include "game.h"

#define HUD_H 16   /* status bar above the 14-tile play area */

/* Writes 240*h RGB565 pixels (native byte order) for screen rows y0..y0+h-1. */
void render_strip(const game_t *g, int y0, int h, uint16_t *out);

/* Left edge of the view in level pixels: robot centred, clamped to the level. */
int render_camera_x(const world_t *w);

/* FNV-1a over a full-frame render, for golden tests and determinism. */
uint32_t render_frame_hash(const game_t *g);

#endif /* RENDER_H */
