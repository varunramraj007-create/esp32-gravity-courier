/* test_sound.c - the non-blocking buzzer sequencer. */
#include "test_util.h"
#include "sound.h"
#include "world.h"

static int g_calls, g_nonzero;
static uint16_t g_last;

static void tone(void *ctx, uint16_t hz)
{
    (void)ctx;
    g_calls++;
    g_last = hz;
    if (hz)
        g_nonzero++;
}

static void reset(void) { g_calls = g_nonzero = 0; g_last = 0xFFFF; }

static void test_plays_then_stops(void)
{
    sound_t s;
    sound_init(&s);
    reset();
    sound_play(&s, SFX_FLIP);
    int len = sound_length(SFX_FLIP);
    CHECK(len > 0);
    sound_tick(&s, tone, 0);
    CHECK(g_last > 0);
    for (int i = 1; i < len; i++)
        sound_tick(&s, tone, 0);
    CHECK(g_last > 0);                    /* still playing on its last tick */
    sound_tick(&s, tone, 0);
    CHECK_INT(g_last, 0);                 /* then silence */
    CHECK(g_calls <= sound_note_count(SFX_FLIP) + 1);   /* only on changes */
    int calls = g_calls;
    for (int i = 0; i < 20; i++)
        sound_tick(&s, tone, 0);
    CHECK_INT(g_calls, calls);            /* silent: no more callbacks */
}

static void test_muted(void)
{
    sound_t s;
    sound_init(&s);
    sound_set_muted(&s, 1);
    reset();
    sound_play(&s, SFX_DELIVER);
    for (int i = 0; i < 200; i++)
        sound_tick(&s, tone, 0);
    CHECK_INT(g_nonzero, 0);
}

static void test_interrupt(void)
{
    sound_t s, ref;
    sound_init(&s);
    sound_init(&ref);
    reset();
    sound_play(&ref, SFX_FAIL);
    sound_tick(&ref, tone, 0);
    uint16_t fail_first = g_last;
    reset();
    sound_play(&s, SFX_DELIVER);
    sound_tick(&s, tone, 0);
    sound_play(&s, SFX_FAIL);
    sound_tick(&s, tone, 0);
    CHECK_INT(g_last, fail_first);
}

static void test_event_priority(void)
{
    CHECK_INT(sound_events_to_sfx(0), SFX_NONE);
    CHECK_INT(sound_events_to_sfx(EV_DELIVERED | EV_FLIP | EV_FAIL), SFX_DELIVER);
    CHECK_INT(sound_events_to_sfx(EV_FAIL | EV_GRAB), SFX_FAIL);
    CHECK_INT(sound_events_to_sfx(EV_CRATE | EV_CHECKPOINT), SFX_STAR);
    CHECK_INT(sound_events_to_sfx(EV_CHECKPOINT | EV_FLIP), SFX_CHECKPOINT);
    CHECK_INT(sound_events_to_sfx(EV_FLIP | EV_GRAB), SFX_FLIP);
    CHECK_INT(sound_events_to_sfx(EV_GRAB), SFX_GRAB);
    CHECK_INT(sound_events_to_sfx(EV_DROP), SFX_DROP);
    CHECK_INT(sound_events_to_sfx(EV_DROP_REFUSED), SFX_CLICK);
}

static void test_every_sfx_has_notes(void)
{
    for (int i = SFX_NONE + 1; i < SFX_COUNT; i++)
        CHECK(sound_length((sfx_t)i) > 0);
}

int main(void)
{
    test_plays_then_stops();
    test_muted();
    test_interrupt();
    test_event_priority();
    test_every_sfx_has_notes();
    return TEST_REPORT("test_sound");
}
