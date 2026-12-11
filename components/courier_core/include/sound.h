/* sound.h - short buzzer effects played by a sequencer that never blocks.
 *
 * sound_tick() runs once per 60 Hz tick and calls the platform's tone
 * function only when the frequency changes (0 = silence).
 */
#ifndef SOUND_H
#define SOUND_H

#include <stdint.h>

typedef enum {
    SFX_NONE, SFX_FLIP, SFX_GRAB, SFX_DROP, SFX_FAIL, SFX_CLICK,
    SFX_DELIVER, SFX_STAR, SFX_CHECKPOINT, SFX_BOOT, SFX_COUNT
} sfx_t;

typedef void (*tone_fn)(void *ctx, uint16_t freq_hz);

struct note { uint16_t freq_hz; uint8_t ticks; };   /* ticks == 0 ends a sequence */

typedef struct {
    const struct note *seq;   /* NULL when silent */
    uint8_t idx;
    uint16_t left;
    uint8_t muted;
    uint16_t cur_freq;
} sound_t;

void sound_init(sound_t *s);
void sound_play(sound_t *s, sfx_t sfx);          /* replaces whatever is playing */
void sound_tick(sound_t *s, tone_fn tone, void *ctx);
void sound_set_muted(sound_t *s, int muted);

int sound_length(sfx_t sfx);       /* total ticks */
int sound_note_count(sfx_t sfx);

/* The one effect to play for a tick's world events (most important wins). */
uint8_t sound_events_to_sfx(uint16_t world_events);

#endif /* SOUND_H */
