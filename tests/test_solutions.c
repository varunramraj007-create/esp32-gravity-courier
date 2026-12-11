/* test_solutions.c - every level can be finished: levels/solutions/NN.txt is
 * replayed through the same debounce and world_step the game uses. */
#include <stdio.h>
#include "test_util.h"
#include "script.h"
#include "input.h"
#include "levels.h"
#include "world.h"

#define MAX_STEPS 1024

static step_t g_steps[MAX_STEPS];

/* Returns stars earned (0 = not delivered). */
static int replay(int level, const step_t *steps, int n)
{
    world_t w;
    input_t in;
    world_init(&w, g_levels[level]);
    input_init(&in);
    int total = script_total_ticks(steps, n);
    for (int t = 0; t < total && !w.delivered; t++) {
        input_update(&in, script_buttons_at(steps, n, t));
        world_step(&w, input_held(&in), input_pressed(&in));
    }
    return world_stars(&w);
}

static void test_level_set(void)
{
    static const int ZONES[12] = { 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2 };
    CHECK_INT(g_level_count, 12);
    for (int i = 0; i < g_level_count && i < 12; i++)
        CHECK_INT(g_levels[i]->zone, ZONES[i]);
}

static void test_every_solution_delivers(void)
{
    for (int i = 0; i < g_level_count; i++) {
        char path[64];
        snprintf(path, sizeof path, "../levels/solutions/%02d.txt", i + 1);
        int n = script_load(path, g_steps, MAX_STEPS);
        if (n < 0) {
            printf("  %s: cannot load (line %d)\n", path, script_error_line());
            CHECK(0);
            continue;
        }
        int stars = replay(i, g_steps, n);
        printf("  level %2d %-18s %d star%s\n", i + 1, g_levels[i]->name, stars,
               stars == 1 ? "" : "s");
        CHECK(stars >= 1);
    }
}

int main(void)
{
    test_level_set();
    test_every_solution_delivers();
    return TEST_REPORT("test_solutions");
}
