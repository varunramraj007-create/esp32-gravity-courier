/* display.h - ST7789 over SPI with two DMA strip buffers (ping-pong). */
#ifndef DISPLAY_H
#define DISPLAY_H

#include <stdint.h>
#include "esp_err.h"
#include "game.h"

typedef struct {
    uint32_t render_us;   /* time spent drawing strips */
    uint32_t wait_us;     /* time spent waiting for the SPI bus */
    uint32_t frame_us;    /* whole frame, start to last strip queued */
} display_stats_t;

esp_err_t display_init(void);
void display_set_brightness(uint8_t pct);
void display_draw_frame(const game_t *g, display_stats_t *stats);

#endif /* DISPLAY_H */
