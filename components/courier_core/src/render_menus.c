/* render_menus.c - boot, title, level grid, pause, results and settings. */
#include <stdio.h>
#include "render_internal.h"
#include "levels.h"

#define FLOOR_Y        (SCREEN_H - TILE_PX)
#define LOGO_X         ((SCREEN_W - 16) / 2)
#define BOOT_DROP_TICKS 60
#define BOOT_LOGO_Y    96
#define BOOT_TEXT_TICKS 3
#define CELL           50
#define CELL_GAP       6
#define GRID_X         ((SCREEN_W - GAME_GRID_COLS * CELL - (GAME_GRID_COLS - 1) * CELL_GAP) / 2)
#define GRID_Y         28
#define STAR_REVEAL_TICKS 20

static const char *const TITLE_ITEMS[TITLE_COUNT] = { "PLAY", "LEVELS", "SETTINGS" };
static const char *const PAUSE_ITEMS[PAUSE_COUNT] = { "RESUME", "RESTART", "QUIT" };
static const char *const RESULT_ITEMS[RESULTS_COUNT] = { "NEXT", "RETRY", "LEVELS" };

void render_text_centered(strip_t *s, int y, const char *text, uint16_t c, int scale)
{
    draw_text(s, (SCREEN_W - draw_text_width(text, scale)) / 2, y, text, c, scale);
}

void render_stars(strip_t *s, int x, int y, int filled, int gap)
{
    for (int i = 0; i < 3; i++)
        draw_sprite(s, i < filled ? &SPR_STAR : &SPR_STAR_EMPTY,
                    x + i * (SPR_STAR.w + gap), y, 0, 0);
}

static void menu(strip_t *s, int y, int spacing, const char *const *items, int n, int cursor)
{
    for (int i = 0; i < n; i++) {
        int sel = i == cursor;
        int yy = y + i * spacing;
        render_text_centered(s, yy, items[i], COL(sel ? PAL_YELLOW : PAL_WHITE), 2);
        if (sel) {
            int half = draw_text_width(items[i], 2) / 2;
            draw_text(s, SCREEN_W / 2 - half - 18, yy, ">", COL(PAL_YELLOW), 2);
            draw_text(s, SCREEN_W / 2 + half + 8, yy, "<", COL(PAL_YELLOW), 2);
        }
    }
}

static void backdrop(strip_t *s)
{
    draw_fill(s, 0, 0, SCREEN_W, SCREEN_H, COL(PAL_NAVY));
    for (int x = 0; x < SCREEN_W; x += TILE_PX)
        draw_sprite(s, &SPR_WALL0, x, FLOOR_Y, 0, 0);
}

void render_boot(strip_t *s, const game_t *g)
{
    int t = g->scr_ticks;
    backdrop(s);
    int y = t >= BOOT_DROP_TICKS ? BOOT_LOGO_Y
                                 : -16 + (BOOT_LOGO_Y + 16) * t / BOOT_DROP_TICKS;
    draw_sprite(s, &SPR_LOGO, LOGO_X, y, 0, 0);
    if (t < BOOT_DROP_TICKS)
        return;
    static const char TITLE[] = "GRAVITY COURIER";
    char shown[sizeof TITLE];
    int n = (t - BOOT_DROP_TICKS) / BOOT_TEXT_TICKS;
    if (n > (int)sizeof TITLE - 1)
        n = (int)sizeof TITLE - 1;
    snprintf(shown, sizeof shown, "%.*s", n, TITLE);
    int x = (SCREEN_W - draw_text_width(TITLE, 2)) / 2;
    draw_text(s, x, BOOT_LOGO_Y + 28, shown, COL(PAL_YELLOW), 2);
}

void render_title(strip_t *s, const game_t *g)
{
    backdrop(s);
    draw_sprite(s, &SPR_LOGO, LOGO_X, 20, 0, 0);
    render_text_centered(s, 44, "GRAVITY", COL(PAL_CYAN), 3);
    render_text_centered(s, 70, "COURIER", COL(PAL_YELLOW), 3);
    menu(s, 116, 24, TITLE_ITEMS, TITLE_COUNT, g->cursor);
    int x = (int)(g->scr_ticks / 2) % (SCREEN_W + 24) - 12;
    const sprite_t *frames[2] = { &SPR_ROBOT_WALK1, &SPR_ROBOT_WALK2 };
    draw_sprite(s, frames[(g->scr_ticks / 6) % 2], x, FLOOR_Y - 14, 0, 0);
}

static void lock_icon(strip_t *s, int x, int y)
{
    draw_fill(s, x + 3, y, 8, 2, COL(PAL_DGREY));
    draw_fill(s, x + 3, y, 2, 6, COL(PAL_DGREY));
    draw_fill(s, x + 9, y, 2, 6, COL(PAL_DGREY));
    draw_fill(s, x, y + 6, 14, 10, COL(PAL_DGREY));
    draw_fill(s, x + 6, y + 9, 2, 4, COL(PAL_BLACK));
}

static void level_cell(strip_t *s, const game_t *g, int i)
{
    int x = GRID_X + (i % GAME_GRID_COLS) * (CELL + CELL_GAP);
    int y = GRID_Y + (i / GAME_GRID_COLS) * (CELL + CELL_GAP);
    int sel = i == g->cursor;
    draw_fill(s, x, y, CELL, CELL, COL(sel ? PAL_YELLOW : PAL_DGREY));
    draw_fill(s, x + 2, y + 2, CELL - 4, CELL - 4, COL(PAL_BLACK));
    if (!game_level_unlocked(g, i)) {
        lock_icon(s, x + (CELL - 14) / 2, y + 16);
        return;
    }
    char num[4];
    snprintf(num, sizeof num, "%d", i + 1);
    draw_text(s, x + (CELL - draw_text_width(num, 2)) / 2, y + 8, num, COL(PAL_WHITE), 2);
    render_stars(s, x + (CELL - (3 * SPR_STAR.w + 4)) / 2, y + 30, g->save.stars[i], 2);
}

void render_levels(strip_t *s, const game_t *g)
{
    draw_fill(s, 0, 0, SCREEN_W, SCREEN_H, COL(PAL_NAVY));
    render_text_centered(s, 8, "SELECT LEVEL", COL(PAL_WHITE), 2);
    for (int i = 0; i < GAME_GRID_SLOTS; i++)
        level_cell(s, g, i);
    int c = g->cursor;
    if (!game_level_unlocked(g, c)) {
        render_text_centered(s, 206, "LOCKED", COL(PAL_DGREY), 1);
        return;
    }
    render_text_centered(s, 202, g_levels[c]->name, COL(PAL_CYAN), 1);
    char line[24], t[TIME_TEXT_LEN];
    if (g->save.best_ticks[c]) {
        render_format_time(t, g->save.best_ticks[c]);
        snprintf(line, sizeof line, "BEST %s", t);
    } else {
        snprintf(line, sizeof line, "NOT DELIVERED YET");
    }
    render_text_centered(s, 216, line, COL(PAL_LGREY), 1);
}

void render_pause(strip_t *s, const game_t *g)
{
    draw_fill(s, 48, 68, 144, 104, COL(PAL_WHITE));
    draw_fill(s, 50, 70, 140, 100, COL(PAL_NAVY));
    render_text_centered(s, 80, "PAUSED", COL(PAL_CYAN), 2);
    menu(s, 106, 20, PAUSE_ITEMS, PAUSE_COUNT, g->cursor);
}

static void results_line(strip_t *s, int y, const char *label, uint32_t ticks, int pal)
{
    char t[TIME_TEXT_LEN], line[24];
    render_format_time(t, ticks);
    snprintf(line, sizeof line, "%-5s %s", label, t);
    render_text_centered(s, y, line, COL(pal), 1);
}

void render_results(strip_t *s, const game_t *g)
{
    const world_t *w = &g->world;
    backdrop(s);
    render_text_centered(s, 16, "DELIVERED!", COL(PAL_LIME), 2);
    int shown = g->scr_ticks / STAR_REVEAL_TICKS;
    if (shown > g->last_stars)
        shown = g->last_stars;
    render_stars(s, (SCREEN_W - (3 * SPR_STAR.w + 2 * 8)) / 2, 42, shown, 8);
    int under = w->timer_ticks < w->lv->par_ticks;
    results_line(s, 66, "TIME", w->timer_ticks, under ? PAL_WHITE : PAL_ORANGE);
    results_line(s, 78, "PAR", w->lv->par_ticks, PAL_LGREY);
    results_line(s, 90, "BEST", g->save.best_ticks[g->level], PAL_LGREY);
    render_text_centered(s, 102, w->crate_found ? "CRATE FOUND" : "CRATE MISSED",
                         COL(w->crate_found ? PAL_YELLOW : PAL_DGREY), 1);
    menu(s, 128, 24, RESULT_ITEMS, RESULTS_COUNT, g->cursor);
}

void render_settings(strip_t *s, const game_t *g)
{
    draw_fill(s, 0, 0, SCREEN_W, SCREEN_H, COL(PAL_NAVY));
    render_text_centered(s, 20, "SETTINGS", COL(PAL_CYAN), 2);
    int sel_sound = g->cursor == SETTINGS_SOUND;
    render_text_centered(s, 76, g->save.sound_on ? "SOUND  ON" : "SOUND  OFF",
                         COL(sel_sound ? PAL_YELLOW : PAL_WHITE), 2);
    render_text_centered(s, 118, "BRIGHTNESS", COL(sel_sound ? PAL_WHITE : PAL_YELLOW), 2);
    for (int i = 0; i < 5; i++) {
        int x = (SCREEN_W - (5 * 16 + 4 * 4)) / 2 + i * 20;
        draw_fill(s, x, 142, 16, 10, COL(i <= g->save.brightness ? PAL_YELLOW : PAL_DGREY));
    }
    render_text_centered(s, 196, "LEFT/RIGHT: CHANGE", COL(PAL_LGREY), 1);
    render_text_centered(s, 208, "B: BACK", COL(PAL_LGREY), 1);
}
