/* test_render.c - strip equivalence, camera, golden hashes, determinism.
 *
 *   bin/test_render                  check against golden.txt
 *   bin/test_render --update-golden  rewrite golden.txt (after checking PNGs)
 */
#include <stdio.h>
#include <string.h>
#include "test_util.h"
#include "render.h"
#include "buttons.h"
#include "draw.h"
#include "levels.h"
#include "level_fixture.h"
#include "tuning.h"

#define GOLDEN_PATH "golden.txt"
#define N_SCENES    6
#define SETTLE      4

static uint16_t g_frame_a[SCREEN_W * SCREEN_H];
static uint16_t g_frame_b[SCREEN_W * SCREEN_H];

static void ticks(game_t *g, uint8_t raw, int n)
{
    for (int i = 0; i < n; i++)
        game_tick(g, raw, NULL, NULL);
}

static void press(game_t *g, uint8_t btn)
{
    ticks(g, btn, SETTLE);
    ticks(g, 0, SETTLE);
}

static void scene(game_t *g, int which)
{
    save_t s;
    save_defaults(&s);
    s.stars[0] = 2;
    game_init(g, &s);
    if (which == 0) {                       /* boot, mid-animation */
        ticks(g, 0, 60);
        return;
    }
    ticks(g, 0, GAME_BOOT_TICKS);           /* title */
    if (which == 1)
        return;
    if (which == 2) {                       /* level grid */
        press(g, BTN_DOWN);
        press(g, BTN_A);
        return;
    }
    press(g, BTN_A);                        /* play start */
    if (which == 3)
        return;
    if (which == 4) {                       /* mid-level, gravity flipped */
        ticks(g, BTN_RIGHT, 40);
        ticks(g, 0, SETTLE);
        press(g, BTN_A);
        ticks(g, 0, 30);
        return;
    }
    g->world.delivered = 1;                 /* results */
    ticks(g, 0, 1);
}

static const char *const SCENE_NAMES[N_SCENES] = {
    "boot", "title", "levels", "play_start", "play_flipped", "results",
};

static void render_with(const game_t *g, int strip_h, uint16_t *frame)
{
    for (int y = 0; y < SCREEN_H; y += strip_h) {
        int h = SCREEN_H - y < strip_h ? SCREEN_H - y : strip_h;
        render_strip(g, y, h, frame + y * SCREEN_W);
    }
}

static void test_strip_equivalence(void)
{
    static const int HEIGHTS[] = { 1, 7, 24 };
    for (int sc = 0; sc < N_SCENES; sc++) {
        game_t g;
        scene(&g, sc);
        render_with(&g, SCREEN_H, g_frame_a);
        for (unsigned i = 0; i < sizeof HEIGHTS / sizeof HEIGHTS[0]; i++) {
            memset(g_frame_b, 0x5A, sizeof g_frame_b);
            render_with(&g, HEIGHTS[i], g_frame_b);
            if (memcmp(g_frame_a, g_frame_b, sizeof g_frame_a) != 0) {
                printf("  strip %d differs in scene %s\n", HEIGHTS[i], SCENE_NAMES[sc]);
                CHECK(0);
            }
        }
    }
    CHECK(1);
}

static void test_scenes_differ(void)
{
    uint32_t h[N_SCENES];
    for (int sc = 0; sc < N_SCENES; sc++) {
        game_t g;
        scene(&g, sc);
        h[sc] = render_frame_hash(&g);
    }
    for (int a = 0; a < N_SCENES; a++)
        for (int b = a + 1; b < N_SCENES; b++)
            CHECK(h[a] != h[b]);
}

static void test_camera(void)
{
    static uint8_t buf[LEVEL_H * LEVEL_MAX_W];
    static char rows[LEVEL_H][41];
    const char *ptrs[LEVEL_H];
    for (int y = 0; y < LEVEL_H; y++) {
        for (int x = 0; x < 40; x++)
            rows[y][x] = (y == 0 || y == LEVEL_H - 1 || x == 0 || x == 39) ? '#' : '.';
        rows[y][40] = '\0';
        ptrs[y] = rows[y];
    }
    level_t lv;
    fixture_level(&lv, buf, ptrs);
    world_t w;
    world_init(&w, &lv);
    int max_cam = 40 * TILE_PX - SCREEN_W;
    w.s.robot.x = FX(20);
    CHECK_INT(render_camera_x(&w), 0);
    w.s.robot.x = FX(40 * TILE_PX - 20);
    CHECK_INT(render_camera_x(&w), max_cam);
    w.s.robot.x = FX(300);
    CHECK_INT(render_camera_x(&w), 300 + ROBOT_W_PX / 2 - SCREEN_W / 2);

    lv.width = 10;                          /* narrower than the screen */
    CHECK_INT(render_camera_x(&w), 0);
}

static int load_golden(uint32_t out[N_SCENES])
{
    FILE *f = fopen(GOLDEN_PATH, "r");
    if (!f)
        return 0;
    char name[64];
    unsigned long hash;
    int found = 0;
    while (fscanf(f, "%63s %lx", name, &hash) == 2)
        for (int i = 0; i < N_SCENES; i++)
            if (strcmp(name, SCENE_NAMES[i]) == 0) {
                out[i] = (uint32_t)hash;
                found++;
            }
    fclose(f);
    return found == N_SCENES;
}

static void golden(int update)
{
    uint32_t now[N_SCENES], want[N_SCENES];
    for (int sc = 0; sc < N_SCENES; sc++) {
        game_t g;
        scene(&g, sc);
        now[sc] = render_frame_hash(&g);
    }
    if (update) {
        FILE *f = fopen(GOLDEN_PATH, "w");
        CHECK(f != NULL);
        if (!f)
            return;
        for (int sc = 0; sc < N_SCENES; sc++)
            fprintf(f, "%s %08lx\n", SCENE_NAMES[sc], (unsigned long)now[sc]);
        fclose(f);
        printf("  wrote %s\n", GOLDEN_PATH);
        return;
    }
    CHECK(load_golden(want));
    for (int sc = 0; sc < N_SCENES; sc++)
        if (now[sc] != want[sc]) {
            printf("  golden mismatch: %s now %08lx\n", SCENE_NAMES[sc], (unsigned long)now[sc]);
            CHECK(0);
        }
}

static uint8_t scripted(int t)
{
    if (t < 140) return 0;
    if (t < 150) return BTN_A;              /* leave the title */
    if (t < 160) return 0;
    if (t < 200) return BTN_RIGHT;
    if (t < 210) return BTN_A;
    if (t < 230) return BTN_LEFT | BTN_B;
    return (t / 13) % 2 ? BTN_RIGHT : 0;
}

static void test_determinism(void)
{
    static uint32_t first[300];
    int same = 1;
    for (int run = 0; run < 2; run++) {
        save_t s;
        save_defaults(&s);
        game_t g;
        game_init(&g, &s);
        for (int t = 0; t < 300; t++) {
            game_tick(&g, scripted(t), NULL, NULL);
            uint32_t h = render_frame_hash(&g);
            if (run == 0)
                first[t] = h;
            else
                same &= first[t] == h;
        }
    }
    CHECK(same);
}

int main(int argc, char **argv)
{
    int update = argc > 1 && strcmp(argv[1], "--update-golden") == 0;
    test_strip_equivalence();
    test_scenes_differ();
    test_camera();
    test_determinism();
    golden(update);
    return TEST_REPORT("test_render");
}
