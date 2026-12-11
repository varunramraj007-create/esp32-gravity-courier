/* test_env.c - conveyors, moving platforms and laser gates. */
#include <stdlib.h>
#include "test_util.h"
#include "env.h"
#include "world.h"
#include "buttons.h"
#include "tuning.h"
#include "level_fixture.h"

static uint8_t g_buf[LEVEL_H * LEVEL_MAX_W];

static const char *const OPEN_ROOM[LEVEL_H] = {
    "################", "#..............#", "#..............#", "#..............#",
    "#..............#", "#..............#", "#..............#", "#..............#",
    "#..............#", "#..............#", "#..............#", "#..............#",
    "#..............#", "################",
};

static void test_platform_position(void)
{
    platform_def_t p = { {2, 5}, {6, 5}, 2, 120 };
    int x, y;
    env_platform_pos(&p, 0, &x, &y);
    CHECK_INT(x, 2 * TILE_PX); CHECK_INT(y, 5 * TILE_PX);
    env_platform_pos(&p, 60, &x, &y);
    CHECK_INT(x, 6 * TILE_PX); CHECK_INT(y, 5 * TILE_PX);
    env_platform_pos(&p, 30, &x, &y);
    CHECK(abs(x - 4 * TILE_PX) <= 1);
    env_platform_pos(&p, 120, &x, &y);           /* full cycle: back at a */
    CHECK_INT(x, 2 * TILE_PX);
    platform_def_t v = { {3, 10}, {3, 4}, 1, 60 };
    env_platform_pos(&v, 30, &x, &y);
    CHECK_INT(y, 4 * TILE_PX);
}

static void test_laser_cycle(void)
{
    laser_def_t l = { {5, 1}, 4, 1, 30, 20, 0 };
    CHECK(env_laser_on(&l, 0));
    CHECK(env_laser_on(&l, 29));
    CHECK(!env_laser_on(&l, 30));
    CHECK(!env_laser_on(&l, 49));
    CHECK(env_laser_on(&l, 50));
    laser_def_t shifted = { {5, 1}, 4, 1, 30, 20, 30 };
    CHECK(!env_laser_on(&shifted, 0));            /* phase moves it into "off" */
    CHECK(env_laser_on(&shifted, 20));
}

static void test_conveyor_pushes(void)
{
    static const char *const BELT[LEVEL_H] = {
        "################", "#..............#", "#..............#", "#..............#",
        "#..............#", "#..............#", "#..............#", "#..............#",
        "#..............#", "#..............#", "#..............#", "#..............#",
        "#S.............#", "#>>>>>>>>>>>>>>#",
    };
    level_t lv;
    fixture_level(&lv, g_buf, BELT);
    world_t w;
    world_init(&w, &lv);
    for (int i = 0; i < 3; i++) world_step(&w, 0, 0);
    fx_t x0 = w.s.robot.x;
    for (int i = 0; i < 10; i++) world_step(&w, 0, 0);
    CHECK_INT(w.s.robot.x - x0, 10 * CONVEYOR_SPEED);
}

static void test_rides_platform(void)
{
    static const platform_def_t plat[] = { { {3, 10}, {8, 10}, 3, 240 } };
    level_t lv;
    fixture_level(&lv, g_buf, OPEN_ROOM);
    lv.start = (tpos_t){ 4, 9 };
    lv.platforms = plat;
    lv.n_platforms = 1;
    world_t w;
    world_init(&w, &lv);
    world_step(&w, 0, 0);
    CHECK(w.s.robot.grounded);
    int px, py;
    env_platform_pos(&plat[0], w.s.env_ticks, &px, &py);
    int offset = body_px_x(&w.s.robot) - px;
    int min_off = offset, max_off = offset, grounded_all = 1;
    for (int i = 0; i < 240; i++) {
        world_step(&w, 0, 0);
        env_platform_pos(&plat[0], w.s.env_ticks, &px, &py);
        int off = body_px_x(&w.s.robot) - px;
        if (off < min_off) min_off = off;
        if (off > max_off) max_off = off;
        grounded_all &= w.s.robot.grounded;
        CHECK_INT(body_px_y(&w.s.robot) + ROBOT_H_PX, py);
    }
    CHECK(grounded_all);
    CHECK(max_off - min_off <= 1);
}

static void test_laser_kills_only_when_on(void)
{
    static const laser_def_t on_now[] = { { {1, 1}, 12, 1, 100, 100, 0 } };
    static const laser_def_t off_now[] = { { {1, 1}, 12, 1, 100, 100, 100 } };
    level_t lv;
    fixture_level(&lv, g_buf, OPEN_ROOM);
    lv.start = (tpos_t){ 1, 12 };
    lv.lasers = on_now;
    lv.n_lasers = 1;
    world_t w;
    world_init(&w, &lv);
    CHECK(world_step(&w, 0, 0) & EV_FAIL);

    lv.lasers = off_now;
    world_init(&w, &lv);
    uint16_t ev = 0;
    for (int i = 0; i < 50; i++) ev |= world_step(&w, 0, 0);
    CHECK(!(ev & EV_FAIL));
}

static void test_checkpoint_restores_env_time(void)
{
    static const char *const ROWS[LEVEL_H] = {
        "################", "#..............#", "#..............#", "#..............#",
        "#..............#", "#..............#", "#..............#", "#..............#",
        "#..............#", "#..............#", "#..............#", "#..............#",
        "#S..K.....^....#", "################",
    };
    static const platform_def_t plat[] = { { {2, 4}, {10, 4}, 2, 300 } };
    level_t lv;
    fixture_level(&lv, g_buf, ROWS);
    lv.platforms = plat;
    lv.n_platforms = 1;
    world_t w;
    world_init(&w, &lv);
    uint16_t ev = 0;
    while (!(ev & EV_CHECKPOINT) && w.timer_ticks < 400) ev |= world_step(&w, BTN_RIGHT, 0);
    uint32_t env_at_k = w.checkpoint.env_ticks;
    ev = 0;
    while (!(ev & EV_FAIL) && w.timer_ticks < 800) ev |= world_step(&w, BTN_RIGHT, 0);
    CHECK(ev & EV_FAIL);
    CHECK_INT(w.s.env_ticks, env_at_k);
    CHECK(w.timer_ticks > env_at_k);
}

int main(void)
{
    test_platform_position();
    test_laser_cycle();
    test_conveyor_pushes();
    test_rides_platform();
    test_laser_kills_only_when_on();
    test_checkpoint_restores_env_time();
    return TEST_REPORT("test_env");
}
