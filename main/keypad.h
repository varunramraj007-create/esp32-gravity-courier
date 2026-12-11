/* keypad.h - the 7 game buttons (active low, internal pull-ups).
 * Named keypad, not buttons, so it doesn't hide the core's buttons.h. */
#ifndef KEYPAD_H
#define KEYPAD_H

#include <stdint.h>
#include "esp_err.h"

esp_err_t keypad_init(void);
uint8_t keypad_read(void);   /* raw BTN_* bits, debounced later by input.c */

#endif /* KEYPAD_H */
