/* test_body.c - walking, gravity, the flip rule and tile collision. */
#include "test_util.h"
#include "body.h"
#include "tuning.h"
#include "level_fixture.h"

static uint8_t g_buf[LEVEL_H * LEVEL_MAX_W];

static const char *const ROOM[LEVEL_H] = {
    "################",
    "#..............#",
    "#..............#",
    "#..............#",
    "#..............#",
    "#..............#",
    "#..............#",
    "#..............#",
    "#..............#",
    "#..............#",
    "#..............#",
    "#..............#",
    "#.........#....#",
    "################",
};

static body_t robot_at(int px_x, int px_y)
{
    body_t b = { FX(px_x), FX(px_y), 0, 0, 1, 0, ROBOT_W_PX, ROBOT_H_PX };
    return b;
}

static void run(body_t *b, const level_t *lv, fx_t vx, int ticks)
{
    for (int i = 0; i < ticks; i++)
        body_step(b, vx, level_rect_solid, (void *)lv);
}

static void test_falls_and_lands(void)
{
    level_t lv;
    fixture_level(&lv, g_buf, ROOM);
    body_t b = robot_at(32, 40);
    run(&b, &lv, 0, 120);
    CHECK(b.grounded);
    CHECK_INT(FX_TO_PX(b.y) + ROBOT_H_PX, 13 * TILE_PX);   /* feet on the floor */
    CHECK_INT(b.vy, 0);
}

static void test_walks_and_is_blocked(void)
{
    level_t lv;
    fixture_level(&lv, g_buf, ROOM);
    body_t b = robot_at(40, 13 * TILE_PX - ROBOT_H_PX);
    run(&b, &lv, 0, 2);                      /* settle on the floor */
    fx_t x0 = b.x;
    run(&b, &lv, WALK_SPEED, 10);
    CHECK_INT(b.x - x0, 10 * WALK_SPEED);
    run(&b, &lv, WALK_SPEED, 300);           /* walk into the block at column 10 */
    CHECK_INT(FX_TO_PX(b.x) + ROBOT_W_PX, 10 * TILE_PX);
}

static void test_flip_rule(void)
{
    level_t lv;
    fixture_level(&lv, g_buf, ROOM);
    body_t b = robot_at(32, 40);
    CHECK_INT(body_try_flip(&b), 0);         /* mid-air: no flip */
    run(&b, &lv, 0, 120);
    CHECK_INT(body_try_flip(&b), 1);
    CHECK_INT(b.grav, -1);
    CHECK(!b.grounded);
    CHECK_INT(body_try_flip(&b), 0);         /* no double flip in the air */
    run(&b, &lv, 0, 120);
    CHECK(b.grounded);
    CHECK_INT(FX_TO_PX(b.y), 1 * TILE_PX);   /* head on the ceiling */
}

/* Review Focus 1: max fall speed never tunnels through a 1-tile floor. */
static void test_no_tunnelling(void)
{
    static const char *const THIN[LEVEL_H] = {
        "....", "....", "....", "....", "....", "....", "....",
        "####",
        "....", "....", "....", "....", "....", "....",
    };
    level_t lv;
    fixture_level(&lv, g_buf, THIN);
    body_t b = robot_at(10, -200);           /* start high above: full speed */
    b.vy = MAX_FALL;
    run(&b, &lv, 0, 200);
    CHECK(b.grounded);
    CHECK_INT(FX_TO_PX(b.y) + ROBOT_H_PX, 7 * TILE_PX);
    CHECK(MAX_FALL < FX(TILE_PX));
}

/* Review Focus 2: the left edge of the level is a wall. */
static void test_left_edge(void)
{
    static const char *const OPEN[LEVEL_H] = {
        "....", "....", "....", "....", "....", "....", "....",
        "....", "....", "....", "....", "....", "....", "####",
    };
    level_t lv;
    fixture_level(&lv, g_buf, OPEN);
    body_t b = robot_at(0, 13 * TILE_PX - ROBOT_H_PX);
    run(&b, &lv, -WALK_SPEED, 30);
    CHECK_INT(b.x, 0);
    run(&b, &lv, WALK_SPEED, 300);
    CHECK_INT(FX_TO_PX(b.x) + ROBOT_W_PX, 4 * TILE_PX);   /* right edge too */
}

static void test_low_corridor_flip(void)
{
    static const char *const LOW[LEVEL_H] = {
        "....", "....", "....", "....", "....", "....", "....",
        "....", "....", "....", "....",
        "####",
        "....",
        "####",
    };
    level_t lv;
    fixture_level(&lv, g_buf, LOW);
    body_t b = robot_at(10, 13 * TILE_PX - ROBOT_H_PX);
    run(&b, &lv, 0, 2);
    CHECK(b.grounded);
    CHECK_INT(body_try_flip(&b), 1);
    run(&b, &lv, 0, 3);              /* starts from rest: reaches the ceiling on tick 3 */
    CHECK(b.grounded);
    CHECK_INT(FX_TO_PX(b.y), 12 * TILE_PX);
    CHECK(!body_out_of_level(&b));
}

static void test_falls_out(void)
{
    static const char *const GAP[LEVEL_H] = {
        "....", "....", "....", "....", "....", "....", "....",
        "....", "....", "....", "....", "....", "....", "#..#",
    };
    level_t lv;
    fixture_level(&lv, g_buf, GAP);
    body_t b = robot_at(18, 100);
    CHECK(!body_out_of_level(&b));
    run(&b, &lv, 0, 200);
    CHECK(body_out_of_level(&b));
}

int main(void)
{
    test_falls_and_lands();
    test_walks_and_is_blocked();
    test_flip_rule();
    test_no_tunnelling();
    test_left_edge();
    test_low_corridor_flip();
    test_falls_out();
    return TEST_REPORT("test_body");
}
