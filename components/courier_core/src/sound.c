/* sound.c - effect tables and the sequencer. */
#include <stddef.h>
#include "sound.h"
#include "world.h"

/* Notes in Hz. A passive buzzer is loudest roughly between 1 and 4 kHz. */
static const struct note FLIP[]       = { {880, 3}, {1320, 3}, {1760, 4}, {0, 0} };
static const struct note GRAB[]       = { {1568, 3}, {2093, 4}, {0, 0} };
static const struct note DROP[]       = { {1568, 3}, {1047, 4}, {0, 0} };
static const struct note FAIL[]       = { {784, 6}, {587, 6}, {440, 6}, {294, 12}, {0, 0} };
static const struct note CLICK[]      = { {2637, 2}, {0, 0} };
static const struct note DELIVER[]    = { {1047, 6}, {1319, 6}, {1568, 6}, {2093, 18}, {0, 0} };
static const struct note STAR[]       = { {2093, 4}, {2637, 4}, {3136, 8}, {0, 0} };
static const struct note CHECKPOINT[] = { {1319, 5}, {1760, 8}, {0, 0} };
static const struct note BOOT[]       = { {523, 8}, {784, 8}, {1047, 8}, {1568, 16}, {0, 0} };

static const struct note *const TABLE[SFX_COUNT] = {
    [SFX_NONE] = NULL,       [SFX_FLIP] = FLIP,       [SFX_GRAB] = GRAB,
    [SFX_DROP] = DROP,       [SFX_FAIL] = FAIL,       [SFX_CLICK] = CLICK,
    [SFX_DELIVER] = DELIVER, [SFX_STAR] = STAR,       [SFX_CHECKPOINT] = CHECKPOINT,
    [SFX_BOOT] = BOOT,
};

void sound_init(sound_t *s)
{
    s->seq = NULL;
    s->idx = 0;
    s->left = 0;
    s->muted = 0;
    s->cur_freq = 0;
}

void sound_play(sound_t *s, sfx_t sfx)
{
    if (sfx <= SFX_NONE || sfx >= SFX_COUNT)
        return;
    s->seq = TABLE[sfx];
    s->idx = 0;
    s->left = s->seq[0].ticks;
}

void sound_tick(sound_t *s, tone_fn tone, void *ctx)
{
    uint16_t f = 0;
    if (s->seq) {
        f = s->muted ? 0 : s->seq[s->idx].freq_hz;
        if (--s->left == 0) {
            s->idx++;
            if (s->seq[s->idx].ticks == 0)
                s->seq = NULL;
            else
                s->left = s->seq[s->idx].ticks;
        }
    }
    if (f != s->cur_freq) {
        s->cur_freq = f;
        if (tone)
            tone(ctx, f);
    }
}

void sound_set_muted(sound_t *s, int muted)
{
    s->muted = muted ? 1 : 0;
}

int sound_length(sfx_t sfx)
{
    int total = 0;
    if (sfx > SFX_NONE && sfx < SFX_COUNT)
        for (const struct note *n = TABLE[sfx]; n->ticks; n++)
            total += n->ticks;
    return total;
}

int sound_note_count(sfx_t sfx)
{
    int count = 0;
    if (sfx > SFX_NONE && sfx < SFX_COUNT)
        for (const struct note *n = TABLE[sfx]; n->ticks; n++)
            count++;
    return count;
}

uint8_t sound_events_to_sfx(uint16_t ev)
{
    if (ev & EV_DELIVERED)    return SFX_DELIVER;
    if (ev & EV_FAIL)         return SFX_FAIL;
    if (ev & EV_CRATE)        return SFX_STAR;
    if (ev & EV_CHECKPOINT)   return SFX_CHECKPOINT;
    if (ev & EV_FLIP)         return SFX_FLIP;
    if (ev & EV_GRAB)         return SFX_GRAB;
    if (ev & EV_DROP)         return SFX_DROP;
    if (ev & EV_DROP_REFUSED) return SFX_CLICK;
    return SFX_NONE;
}
