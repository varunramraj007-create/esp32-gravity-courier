/* input.c - debounce and press edges. */
#include "input.h"

void input_init(input_t *in)
{
    in->stable = in->prev_stable = in->candidate = 0;
    in->count = 0;
    in->armed = 0xFF;
}

void input_update(input_t *in, uint8_t raw)
{
    in->prev_stable = in->stable;
    if (raw == in->candidate) {
        if (in->count < DEBOUNCE_TICKS)
            in->count++;
    } else {
        in->candidate = raw;
        in->count = 1;
    }
    if (in->count >= DEBOUNCE_TICKS)
        in->stable = in->candidate;
    in->armed |= (uint8_t)~in->stable;   /* released buttons may fire again */
}

uint8_t input_held(const input_t *in)
{
    return in->stable;
}

uint8_t input_pressed(const input_t *in)
{
    return (uint8_t)(in->stable & ~in->prev_stable & in->armed);
}

void input_rearm(input_t *in)
{
    in->armed = (uint8_t)~in->stable;
    in->prev_stable = in->stable;
}
