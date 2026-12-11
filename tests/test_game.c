/* test_game.c - screens, flow and the hold-a-button-across-screens rule. */
#include "test_util.h"
#include "game.h"
#include "buttons.h"
#include "levels.h"

#define SETTLE 4   /* > DEBOUNCE_TICKS: long enough for a change to register */

static int g_nonzero_tones;

static void tone(void *ctx, uint16_t hz)
{
    (void)ctx;
    if (hz)
        g_nonzero_tones++;
}

static void ticks(game_t *g, uint8_t raw, int n)
{
    for (int i = 0; i < n; i++)
        game_tick(g, raw, tone, 0);
}

static void press(game_t *g, uint8_t btn)
{
    ticks(g, btn, SETTLE);
    ticks(g, 0, SETTLE);
}

static void fresh(game_t *g)
{
    save_t s;
    save_defaults(&s);
    game_init(g, &s);
}

static void to_title(game_t *g)
{
    fresh(g);
    press(g, BTN_A);
}

static void test_boot(void)
{
    game_t g;
    fresh(&g);
    ticks(&g, 0, 119);
    CHECK_INT(g.scr, SCR_BOOT);
    ticks(&g, 0, 1);
    CHECK_INT(g.scr, SCR_TITLE);

    fresh(&g);
    press(&g, BTN_START);
    CHECK_INT(g.scr, SCR_TITLE);
}

static void test_play_starts_first_level(void)
{
    game_t g;
    to_title(&g);
    press(&g, BTN_A);
    CHECK_INT(g.scr, SCR_PLAY);
    CHECK_INT(g.level, 0);
    CHECK(g.world.lv == g_levels[0]);
}

static void test_locked_level(void)
{
    game_t g;
    to_title(&g);
    CHECK(game_level_unlocked(&g, 0));
    CHECK(!game_level_unlocked(&g, 1));
    CHECK(!game_level_unlocked(&g, -1));
    CHECK(!game_level_unlocked(&g, GAME_GRID_SLOTS));
    press(&g, BTN_DOWN);
    press(&g, BTN_A);
    CHECK_INT(g.scr, SCR_LEVELS);
    press(&g, BTN_RIGHT);
    CHECK_INT(g.cursor, 1);
    press(&g, BTN_A);
    CHECK_INT(g.scr, SCR_LEVELS);       /* locked: stays put */
    press(&g, BTN_B);
    CHECK_INT(g.scr, SCR_TITLE);

    g.save.stars[0] = 1;
    CHECK_INT(game_level_unlocked(&g, 1), 1 < g_level_count);
}

static void start_level0(game_t *g)
{
    to_title(g);
    press(g, BTN_A);
}

static void test_pause_restart(void)
{
    game_t g;
    start_level0(&g);
    g.world.crate_found = 1;
    g.world.timer_ticks = 500;
    press(&g, BTN_START);
    CHECK_INT(g.scr, SCR_PAUSE);
    uint32_t frozen = g.world.timer_ticks;
    ticks(&g, 0, 30);
    CHECK_INT(g.world.timer_ticks, frozen);   /* paused: time stands still */
    press(&g, BTN_DOWN);
    press(&g, BTN_A);
    CHECK_INT(g.scr, SCR_PLAY);
    CHECK_INT(g.world.crate_found, 0);
    CHECK(g.world.timer_ticks < 10);

    press(&g, BTN_START);
    press(&g, BTN_B);                         /* B in pause = resume */
    CHECK_INT(g.scr, SCR_PLAY);
}

static void test_delivery_results(void)
{
    game_t g;
    start_level0(&g);
    CHECK_INT(g.save_dirty, 0);
    g.world.delivered = 1;
    ticks(&g, 0, 1);
    CHECK_INT(g.scr, SCR_RESULTS);
    CHECK(g.save.stars[0] >= 1);
    CHECK(g.save.best_ticks[0] > 0);
    CHECK_INT(g.last_stars, g.save.stars[0]);
    CHECK_INT(g.save_dirty, 1);
}

/* Review Focus 4, end to end: A held from RESULTS into the next level. */
static void test_held_a_does_not_flip(void)
{
    game_t g;
    start_level0(&g);
    g.world.delivered = 1;
    ticks(&g, 0, 1);
    if (g_level_count < 2)
        press(&g, BTN_DOWN);                  /* only one level: use Retry */
    ticks(&g, BTN_A, SETTLE);
    CHECK_INT(g.scr, SCR_PLAY);
    int flipped = 0;
    for (int i = 0; i < 30; i++) {
        ticks(&g, BTN_A, 1);
        flipped |= g.world.s.robot.grav != 1;
    }
    CHECK(!flipped);
    CHECK(g.world.s.robot.grounded);          /* so a real press could flip */
    ticks(&g, 0, SETTLE);                     /* release, then a fresh press */
    press(&g, BTN_A);
    CHECK_INT(g.world.s.robot.grav, -1);
}

static void test_settings(void)
{
    game_t g;
    to_title(&g);
    press(&g, BTN_DOWN);
    press(&g, BTN_DOWN);
    press(&g, BTN_A);
    CHECK_INT(g.scr, SCR_SETTINGS);
    press(&g, BTN_A);                         /* sound off */
    CHECK_INT(g.save.sound_on, 0);
    ticks(&g, 0, 60);                         /* let any click finish */
    g_nonzero_tones = 0;
    press(&g, BTN_DOWN);                      /* a menu move plays a click */
    ticks(&g, 0, 30);
    CHECK_INT(g_nonzero_tones, 0);

    CHECK_INT(game_brightness_pct(&g), 80);
    press(&g, BTN_RIGHT);
    CHECK_INT(g.save.brightness, 4);
    press(&g, BTN_RIGHT);
    CHECK_INT(g.save.brightness, 4);          /* clamped */
    CHECK_INT(game_brightness_pct(&g), 100);

    CHECK_INT(g.save_dirty, 0);
    press(&g, BTN_B);
    CHECK_INT(g.scr, SCR_TITLE);
    CHECK_INT(g.save_dirty, 1);

    game_t h;
    to_title(&h);
    press(&h, BTN_DOWN);
    press(&h, BTN_DOWN);
    press(&h, BTN_A);
    press(&h, BTN_B);                         /* nothing changed */
    CHECK_INT(h.save_dirty, 0);
}

static void test_loaded_save_mutes(void)
{
    save_t s;
    save_defaults(&s);
    s.sound_on = 0;
    game_t g;
    g_nonzero_tones = 0;
    game_init(&g, &s);
    ticks(&g, 0, 200);                        /* boot jingle would play here */
    CHECK_INT(g_nonzero_tones, 0);
}

int main(void)
{
    test_boot();
    test_play_starts_first_level();
    test_locked_level();
    test_pause_restart();
    test_delivery_results();
    test_held_a_does_not_flip();
    test_settings();
    test_loaded_save_mutes();
    return TEST_REPORT("test_game");
}
