/* input.h - button debounce and "pressed this tick" edges.
 *
 * Call input_update once per 60 Hz tick with the raw button bits. A change
 * only counts after DEBOUNCE_TICKS identical samples (50 ms), which hides
 * switch bounce. input_rearm() is called on every screen change so a button
 * still held from the previous screen doesn't fire on the new one.
 */
#ifndef INPUT_H
#define INPUT_H

#include <stdint.h>

#define DEBOUNCE_TICKS 3

typedef struct {
    uint8_t stable;       /* debounced state */
    uint8_t prev_stable;  /* stable before the last update */
    uint8_t candidate;    /* raw value being timed */
    uint8_t count;        /* how many ticks candidate has been seen */
    uint8_t armed;        /* bits allowed to report a press */
} input_t;

void input_init(input_t *in);
void input_update(input_t *in, uint8_t raw);
uint8_t input_held(const input_t *in);
uint8_t input_pressed(const input_t *in);
void input_rearm(input_t *in);

#endif /* INPUT_H */
