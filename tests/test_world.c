/* test_world.c - package, hazards, checkpoints, delivery and stars. */
#include "test_util.h"
#include "world.h"
#include "buttons.h"
#include "tuning.h"
#include "level_fixture.h"

static uint8_t g_buf[LEVEL_H * LEVEL_MAX_W];

#define ROOM_TOP  "############", "#..........#", "#..........#", "#..........#", \
                  "#..........#", "#..........#", "#..........#", "#..........#", \
                  "#..........#", "#..........#", "#..........#", "#..........#"

static level_t make(const char *row12, const char *row13)
{
    const char *rows[LEVEL_H] = { ROOM_TOP, row12, row13 };
    level_t lv;
    fixture_level(&lv, g_buf, rows);
    return lv;
}

/* Hold `held` for n ticks; `press` counts as pressed on the first tick only. */
static uint16_t run(world_t *w, uint8_t held, uint8_t press, int n)
{
    uint16_t ev = 0;
    for (int i = 0; i < n; i++)
        ev |= world_step(w, (uint8_t)(held | (i == 0 ? press : 0)),
                         (uint8_t)(i == 0 ? press : 0));
    return ev;
}

static void settle(world_t *w) { run(w, 0, 0, 5); }

/* Hold `held` until one of `stop` happens (or max ticks). Returns all events. */
static uint16_t run_until(world_t *w, uint8_t held, uint16_t stop, int max)
{
    uint16_t ev = 0;
    for (int i = 0; i < max && !(ev & stop); i++)
        ev |= world_step(w, held, 0);
    return ev;
}

static void test_grab_and_deliver(void)
{
    level_t lv = make("#S.P......H#", "############");
    world_t w;
    world_init(&w, &lv);
    settle(&w);
    run(&w, BTN_RIGHT, 0, 15);
    CHECK(run(&w, 0, BTN_B, 1) & EV_GRAB);
    CHECK_INT(w.s.pkg_state, PKG_CARRIED);
    uint16_t ev = run(&w, BTN_RIGHT, 0, 120);
    CHECK(ev & EV_DELIVERED);
    CHECK(w.delivered);
    CHECK(world_stars(&w) >= 1);
}

static void test_global_gravity(void)
{
    level_t lv = make("#S.P.......#", "############");
    world_t w;
    world_init(&w, &lv);
    settle(&w);
    run(&w, BTN_RIGHT, 0, 15);
    run(&w, 0, BTN_B, 1);                     /* grab */
    CHECK(run(&w, 0, BTN_B, 1) & EV_DROP);    /* drop in front */
    CHECK_INT(w.s.pkg_state, PKG_LOOSE);
    run(&w, 0, 0, 30);
    CHECK(run(&w, 0, BTN_A, 1) & EV_FLIP);
    run(&w, 0, 0, 120);
    CHECK_INT(w.s.pkg.grav, -1);
    CHECK(w.s.pkg.grounded);
    CHECK_INT(body_px_y(&w.s.pkg), 1 * TILE_PX);   /* resting on the ceiling */
}

static void test_spike_fail_keeps_timer(void)
{
    level_t lv = make("#S...^....#", "############");
    world_t w;
    world_init(&w, &lv);
    fx_t start_x = w.s.robot.x;
    uint16_t ev = run_until(&w, BTN_RIGHT, EV_FAIL, 200);
    CHECK(ev & EV_FAIL);
    uint32_t t = w.timer_ticks;
    CHECK(t > 10);
    CHECK_INT(w.s.robot.x, start_x);         /* back at the start */
    run(&w, 0, 0, 5);
    CHECK_INT(w.timer_ticks, t + 5);         /* the timer kept running */
}

static void test_checkpoint_restore(void)
{
    level_t lv = make("#S.K..^...#", "############");
    world_t w;
    world_init(&w, &lv);
    CHECK(run_until(&w, BTN_RIGHT, EV_CHECKPOINT, 200) & EV_CHECKPOINT);
    fx_t at_k = w.checkpoint.robot.x;
    CHECK(run_until(&w, BTN_RIGHT, EV_FAIL, 200) & EV_FAIL);
    CHECK_INT(w.s.robot.x, at_k);
    CHECK(body_px_x(&w.s.robot) >= 2 * TILE_PX);
}

static void test_crate_kept_after_fail(void)
{
    level_t lv = make("#S.C..^...#", "############");
    world_t w;
    world_init(&w, &lv);
    uint16_t ev = run(&w, BTN_RIGHT, 0, 80);
    CHECK(ev & EV_CRATE);
    CHECK(ev & EV_FAIL);
    CHECK_INT(w.crate_found, 1);
}

static void test_package_falls_out(void)
{
    level_t lv = make("#S......P..#", "########.###");
    world_t w;
    world_init(&w, &lv);
    CHECK(run(&w, 0, 0, 200) & EV_FAIL);
}

static void test_stars(void)
{
    level_t lv = make("#S.P.C....H#", "############");
    lv.par_ticks = 60 * 60;
    world_t w;
    world_init(&w, &lv);
    settle(&w);
    run(&w, BTN_RIGHT, 0, 15);
    run(&w, 0, BTN_B, 1);
    run(&w, BTN_RIGHT, 0, 120);
    CHECK(w.delivered);
    CHECK_INT(world_stars(&w), 3);

    level_t slow = make("#S.P......H#", "############");
    slow.par_ticks = 1;
    world_init(&w, &slow);
    CHECK_INT(world_stars(&w), 0);           /* not delivered yet */
    settle(&w);
    run(&w, BTN_RIGHT, 0, 15);
    run(&w, 0, BTN_B, 1);
    run(&w, BTN_RIGHT, 0, 120);
    CHECK_INT(world_stars(&w), 1);
}

static void test_heavy_package(void)
{
    level_t lv = make("#S.P.......#", "############");
    lv.heavy = 1;
    world_t w;
    world_init(&w, &lv);
    settle(&w);
    run(&w, BTN_RIGHT, 0, 15);
    run(&w, 0, BTN_B, 1);
    fx_t x0 = w.s.robot.x;
    run(&w, BTN_RIGHT, 0, 10);
    CHECK_INT(w.s.robot.x - x0, 10 * HEAVY_WALK_SPEED);
}

/* Review Focus 3: no dropping the package into a wall. */
static void test_drop_refused_at_wall(void)
{
    level_t lv = make("#S.P.......#", "############");
    world_t w;
    world_init(&w, &lv);
    settle(&w);
    run(&w, BTN_RIGHT, 0, 15);
    run(&w, 0, BTN_B, 1);
    run(&w, BTN_RIGHT, 0, 200);              /* press against the right wall */
    uint16_t ev = run(&w, 0, BTN_B, 1);
    CHECK(ev & EV_DROP_REFUSED);
    CHECK(!(ev & EV_DROP));
    CHECK_INT(w.s.pkg_state, PKG_CARRIED);
}

/* A checkpoint touched in mid-air would save a moment that's already a fall:
 * it only counts once the robot stands on something. */
static void test_checkpoint_ignored_in_mid_air(void)
{
    const char *rows[LEVEL_H] = {
        "############", "#S.........#", "#..........#", "#..........#",
        "#..........#", "#..........#", "#K.........#", "#..........#",
        "#..........#", "#..........#", "#..........#", "#..........#",
        "#..P......H#", "############",
    };
    level_t lv;
    fixture_level(&lv, g_buf, rows);
    world_t w;
    world_init(&w, &lv);
    uint16_t ev = run(&w, 0, 0, 120);          /* fall from row 1 past K to the floor */
    CHECK(w.s.robot.grounded);
    CHECK(!(ev & EV_CHECKPOINT));
    CHECK_INT(w.last_checkpoint, 0xFF);
}

/* A loose package riding a belt into spikes is already lost: touching a
 * checkpoint then must not save that moment (or every retry fails again). */
static void test_checkpoint_ignored_while_package_doomed(void)
{
    level_t lv = make("#S.K..P..^H#", "######>>>>##");
    world_t w;
    world_init(&w, &lv);
    uint16_t ev = run(&w, BTN_RIGHT, 0, 25);    /* reach K before the package dies */
    CHECK(!(ev & EV_CHECKPOINT));
    CHECK(run_until(&w, 0, EV_FAIL, 200) & EV_FAIL);
    run(&w, 0, 0, 200);                          /* after the restart: no fail loop */
    CHECK_INT(w.last_checkpoint, 0xFF);
    CHECK(body_px_x(&w.s.robot) < 2 * TILE_PX);  /* back at the start */
}

int main(void)
{
    test_grab_and_deliver();
    test_global_gravity();
    test_spike_fail_keeps_timer();
    test_checkpoint_restore();
    test_crate_kept_after_fail();
    test_package_falls_out();
    test_stars();
    test_heavy_package();
    test_drop_refused_at_wall();
    test_checkpoint_ignored_in_mid_air();
    test_checkpoint_ignored_while_package_doomed();
    return TEST_REPORT("test_world");
}
