/* buzzer.h - passive buzzer driven by an LEDC square wave. */
#ifndef BUZZER_H
#define BUZZER_H

#include <stdint.h>
#include "esp_err.h"

esp_err_t buzzer_init(void);
void buzzer_tone(void *ctx, uint16_t hz);   /* a tone_fn: 0 = silence */

#endif /* BUZZER_H */
