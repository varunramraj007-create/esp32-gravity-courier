/* test_draw.c - strip blitter: fills, sprites, text, clipping. */
#include "test_util.h"
#include "draw.h"
#include "sprites.h"

#define STRIP_Y0  24
#define STRIP_H   24
#define GUARD     64
#define SENTINEL  0xABCD

static uint16_t g_buf[GUARD + SCREEN_W * STRIP_H + GUARD];

static strip_t fresh_strip(void)
{
    for (size_t i = 0; i < sizeof g_buf / sizeof g_buf[0]; i++)
        g_buf[i] = SENTINEL;
    return (strip_t){ g_buf + GUARD, STRIP_Y0, STRIP_H };
}

static int guards_intact(void)
{
    for (int i = 0; i < GUARD; i++)
        if (g_buf[i] != SENTINEL || g_buf[GUARD + SCREEN_W * STRIP_H + i] != SENTINEL)
            return 0;
    return 1;
}

static uint16_t at(const strip_t *s, int x, int screen_y)
{
    return s->px[(screen_y - s->y0) * SCREEN_W + x];
}

/* A 3x8 test sprite: row r uses palette index r+1, so every row is distinct. */
static const uint8_t ROWS_PX[24] = {
    1, 1, 1, 2, 2, 2, 3, 3, 3, 4, 4, 4, 5, 5, 5, 6, 6, 6, 7, 7, 7, 8, 8, 8,
};
static const sprite_t ROWS = { 3, 8, ROWS_PX };

static void test_rgb565(void)
{
    CHECK_INT(rgb565(255, 0, 0), 0xF800);
    CHECK_INT(rgb565(0, 255, 0), 0x07E0);
    CHECK_INT(rgb565(0, 0, 255), 0x001F);
    CHECK_INT(rgb565(255, 255, 255), 0xFFFF);
}

static void test_fill_touches_only_strip_rows(void)
{
    strip_t s = fresh_strip();
    draw_fill(&s, 0, 0, SCREEN_W, SCREEN_H, 0x1111);
    int all = 1;
    for (int i = 0; i < SCREEN_W * STRIP_H; i++)
        all &= s.px[i] == 0x1111;
    CHECK(all);
    CHECK(guards_intact());

    s = fresh_strip();
    draw_fill(&s, 10, 10, 5, 5, 0x2222);                 /* rows 10-14: above */
    draw_fill(&s, 10, STRIP_Y0 + STRIP_H, 5, 5, 0x2222); /* just below */
    int untouched = 1;
    for (int i = 0; i < SCREEN_W * STRIP_H; i++)
        untouched &= s.px[i] == SENTINEL;
    CHECK(untouched);
}

static void test_sprite_straddling_strip_top(void)
{
    strip_t s = fresh_strip();
    draw_sprite(&s, &ROWS, 50, 20, 0, 0);     /* rows 0-3 above the strip */
    for (int r = 4; r < 8; r++)
        for (int c = 0; c < 3; c++)
            CHECK_INT(at(&s, 50 + c, 20 + r), g_palette[r + 1]);
    CHECK_INT(at(&s, 53, 24), SENTINEL);
    CHECK_INT(at(&s, 50, 28), SENTINEL);
    CHECK(guards_intact());
}

static void test_flips(void)
{
    strip_t s = fresh_strip();
    draw_sprite(&s, &ROWS, 0, STRIP_Y0, 1, 0);
    CHECK_INT(at(&s, 0, STRIP_Y0), g_palette[8]);
    CHECK_INT(at(&s, 0, STRIP_Y0 + 7), g_palette[1]);

    static const uint8_t COLS_PX[3] = { 1, 2, 3 };
    static const sprite_t COLS = { 3, 1, COLS_PX };
    s = fresh_strip();
    draw_sprite(&s, &COLS, 0, STRIP_Y0, 0, 1);
    CHECK_INT(at(&s, 0, STRIP_Y0), g_palette[3]);
    CHECK_INT(at(&s, 2, STRIP_Y0), g_palette[1]);
}

static void test_transparent_untouched(void)
{
    static const uint8_t HOLE_PX[9] = { 2, 2, 2, 2, 0, 2, 2, 2, 2 };
    static const sprite_t HOLE = { 3, 3, HOLE_PX };
    strip_t s = fresh_strip();
    draw_sprite(&s, &HOLE, 5, STRIP_Y0 + 1, 0, 0);
    CHECK_INT(at(&s, 6, STRIP_Y0 + 2), SENTINEL);
    CHECK_INT(at(&s, 5, STRIP_Y0 + 2), g_palette[2]);
}

static void test_text_bits(void)
{
    strip_t s = fresh_strip();
    draw_text(&s, 0, STRIP_Y0, "A", 0x0F0F, 1);
    int exact = 1;
    for (int r = 0; r < 7; r++)
        for (int c = 0; c < 6; c++) {
            int on = c < 5 && ((g_font5x7['A' - 32][r] >> (4 - c)) & 1);
            exact &= at(&s, c, STRIP_Y0 + r) == (on ? 0x0F0F : SENTINEL);
        }
    CHECK(exact);
    CHECK(g_font5x7['A' - 32][3] != 0);          /* the glyph isn't blank */
    CHECK_INT(draw_text_width("AB", 1), 11);
    CHECK_INT(draw_text_width("AB", 2), 22);
    CHECK_INT(draw_text_width("", 3), 0);
}

static void test_clipping(void)
{
    strip_t s = fresh_strip();
    draw_sprite(&s, &ROWS, -2, STRIP_Y0, 0, 0);
    draw_sprite(&s, &ROWS, SCREEN_W - 1, STRIP_Y0 + 10, 0, 0);
    draw_sprite(&s, &ROWS, 0, STRIP_Y0 + STRIP_H - 2, 0, 0);
    draw_fill(&s, -5, STRIP_Y0, 20, 30, 0x3333);
    draw_fill(&s, 236, STRIP_Y0 - 5, 50, 50, 0x3333);
    draw_text(&s, -5, STRIP_Y0, "WWW", 0x4444, 2);
    draw_text(&s, 236, STRIP_Y0 + 4, "WWW", 0x4444, 3);
    CHECK(guards_intact());
    CHECK_INT(at(&s, SCREEN_W - 1, STRIP_Y0 + 10), 0x3333);

    s = fresh_strip();
    draw_sprite(&s, &ROWS, -2, STRIP_Y0, 0, 0);  /* only the last column shows */
    CHECK_INT(at(&s, 0, STRIP_Y0), g_palette[1]);
    CHECK_INT(at(&s, 1, STRIP_Y0), SENTINEL);
}

int main(void)
{
    test_rgb565();
    test_fill_touches_only_strip_rows();
    test_sprite_straddling_strip_top();
    test_flips();
    test_transparent_untouched();
    test_text_bits();
    test_clipping();
    return TEST_REPORT("test_draw");
}
