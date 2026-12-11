/* test_save.c - versioned save data with CRC. */
#include "test_util.h"
#include "save.h"

static int same(const save_t *a, const save_t *b)
{
    if (a->sound_on != b->sound_on || a->brightness != b->brightness)
        return 0;
    for (int i = 0; i < SAVE_MAX_LEVELS; i++)
        if (a->stars[i] != b->stars[i] || a->best_ticks[i] != b->best_ticks[i])
            return 0;
    return 1;
}

static save_t sample(void)
{
    save_t s;
    save_defaults(&s);
    s.stars[0] = 3; s.best_ticks[0] = 1234;
    s.stars[5] = 1; s.best_ticks[5] = 99999;
    s.sound_on = 0; s.brightness = 1;
    return s;
}

static void test_defaults(void)
{
    save_t s;
    save_defaults(&s);
    CHECK_INT(s.sound_on, 1);
    CHECK_INT(s.brightness, 3);
    CHECK_INT(s.stars[0], 0);
    CHECK_INT(s.best_ticks[SAVE_MAX_LEVELS - 1], 0);
}

static void test_round_trip(void)
{
    save_t s = sample(), out;
    uint8_t buf[SAVE_BYTES], buf2[SAVE_BYTES];
    save_encode(&s, buf);
    CHECK(memcmp(buf, "GCSV", 4) == 0);
    CHECK_INT(save_decode(buf, sizeof buf, &out), 1);
    CHECK(same(&s, &out));
    save_encode(&s, buf2);
    CHECK(memcmp(buf, buf2, SAVE_BYTES) == 0);   /* deterministic bytes */
}

static void test_corruption_gives_defaults(void)
{
    save_t s = sample(), out, def;
    save_defaults(&def);
    uint8_t buf[SAVE_BYTES];
    save_encode(&s, buf);
    buf[10] ^= 0x01;
    CHECK_INT(save_decode(buf, sizeof buf, &out), 0);
    CHECK(same(&out, &def));
}

/* Review Focus 5: blank or foreign flash on first boot. */
static void test_blank_and_foreign(void)
{
    save_t out, def;
    save_defaults(&def);
    uint8_t buf[SAVE_BYTES];

    CHECK_INT(save_decode(buf, 0, &out), 0);
    CHECK(same(&out, &def));

    memset(buf, 0xFF, sizeof buf);
    CHECK_INT(save_decode(buf, sizeof buf, &out), 0);
    CHECK(same(&out, &def));

    save_t s = sample();
    save_encode(&s, buf);
    buf[4] = 2;                                   /* version 2 (little-endian) */
    CHECK_INT(save_decode(buf, sizeof buf, &out), 0);
    CHECK(same(&out, &def));

    CHECK_INT(save_decode(buf, SAVE_BYTES - 1, &out), 0);   /* truncated */
}

static void test_record_keeps_best(void)
{
    save_t s;
    save_defaults(&s);
    save_record(&s, 2, 2, 5000);
    CHECK_INT(s.stars[2], 2); CHECK_INT(s.best_ticks[2], 5000);
    save_record(&s, 2, 1, 4000);                   /* faster but fewer stars */
    CHECK_INT(s.stars[2], 2); CHECK_INT(s.best_ticks[2], 4000);
    save_record(&s, 2, 3, 6000);
    CHECK_INT(s.stars[2], 3); CHECK_INT(s.best_ticks[2], 4000);
    save_record(&s, -1, 3, 1);                     /* out of range: ignored */
    save_record(&s, SAVE_MAX_LEVELS, 3, 1);
    CHECK_INT(s.stars[0], 0);
}

int main(void)
{
    test_defaults();
    test_round_trip();
    test_corruption_gives_defaults();
    test_blank_and_foreign();
    test_record_keeps_best();
    return TEST_REPORT("test_save");
}
