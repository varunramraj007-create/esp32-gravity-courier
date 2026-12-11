/* test_level.c - fixed point helpers and tile map lookups. */
#include "test_util.h"
#include "fx.h"
#include "level.h"
#include "level_fixture.h"

static const char *const ROWS[LEVEL_H] = {
    "##########",
    "#........#",
    "#........#",
    "#........#",
    "#........#",
    "#.....C..#",
    "#........#",
    "#........#",
    "#........#",
    "#...K....#",
    "#........#",
    "#........#",
    "#S.P..^.H#",
    "###<>#####",
};

static uint8_t g_tiles[LEVEL_H * 10];

static void test_fixed_point(void)
{
    CHECK_INT(FX_ONE, 16);
    CHECK_INT(FX(3), 48);
    CHECK_INT(FX_TO_PX(FX(5)), 5);
    CHECK_INT(FX_TO_PX(FX(5) + 15), 5);
    CHECK_INT(FX_TO_PX(FX(-1) - 1), -2);   /* floor, not truncation */
    CHECK_INT(FX_TO_PX(-1), -1);
}

static void test_tiles(void)
{
    level_t lv;
    fixture_level(&lv, g_tiles, ROWS);
    CHECK_INT(lv.width, 10);
    CHECK_INT(level_tile(&lv, 0, 13), TILE_WALL);
    CHECK_INT(level_tile(&lv, 3, 13), TILE_CONV_L);
    CHECK_INT(level_tile(&lv, 4, 13), TILE_CONV_R);
    CHECK_INT(level_tile(&lv, 6, 12), TILE_SPIKE);
    CHECK_INT(level_tile(&lv, 2, 12), TILE_EMPTY);
}

static void test_out_of_range(void)
{
    level_t lv;
    fixture_level(&lv, g_tiles, ROWS);
    CHECK_INT(level_tile(&lv, -1, 5), TILE_WALL);        /* sides act as walls */
    CHECK_INT(level_tile(&lv, lv.width, 5), TILE_WALL);
    CHECK_INT(level_tile(&lv, 2, -1), TILE_EMPTY);       /* open above and below */
    CHECK_INT(level_tile(&lv, 2, LEVEL_H), TILE_EMPTY);
    CHECK_INT(level_tile(&lv, -50, -50), TILE_WALL);
}

static void test_solid(void)
{
    level_t lv;
    fixture_level(&lv, g_tiles, ROWS);
    CHECK(level_solid(&lv, 0, 0));
    CHECK(level_solid(&lv, 3, 13));     /* conveyor is solid */
    CHECK(!level_solid(&lv, 6, 12));    /* spike is not solid */
    CHECK(!level_solid(&lv, 2, 12));
    CHECK(level_solid(&lv, -1, 3));
    CHECK(!level_solid(&lv, 2, 20));
}

static void test_fixture_positions(void)
{
    level_t lv;
    fixture_level(&lv, g_tiles, ROWS);
    CHECK_INT(lv.start.x, 1);   CHECK_INT(lv.start.y, 12);
    CHECK_INT(lv.package.x, 3); CHECK_INT(lv.package.y, 12);
    CHECK_INT(lv.hatch.x, 8);   CHECK_INT(lv.hatch.y, 12);
    CHECK_INT(lv.crate.x, 6);   CHECK_INT(lv.crate.y, 5);
    CHECK_INT(lv.n_checkpoints, 1);
    CHECK_INT(lv.checkpoints[0].x, 4);
}

int main(void)
{
    test_fixed_point();
    test_tiles();
    test_out_of_range();
    test_solid();
    test_fixture_positions();
    return TEST_REPORT("test_level");
}
