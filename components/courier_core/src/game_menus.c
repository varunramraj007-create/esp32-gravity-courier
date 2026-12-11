/* game_menus.c - boot, title, level select and settings screens. */
#include "game_internal.h"
#include "buttons.h"
#include "levels.h"

#define CONFIRM     (BTN_A | BTN_START)
#define MAX_STARS   3
#define MAX_BRIGHT  4

void game_boot_tick(game_t *g, uint8_t pressed)
{
    if (pressed || g->scr_ticks >= GAME_BOOT_TICKS)
        game_go(g, SCR_TITLE, TITLE_PLAY);
}

/* Play continues where the player is: the first open level not yet perfect. */
static int play_target(const game_t *g)
{
    for (int i = 0; i < g_level_count && i < GAME_GRID_SLOTS; i++)
        if (game_level_unlocked(g, i) && g->save.stars[i] < MAX_STARS)
            return i;
    return 0;
}

void game_title_tick(game_t *g, uint8_t pressed)
{
    game_move_cursor(g, pressed, TITLE_COUNT);
    if (!(pressed & CONFIRM))
        return;
    sound_play(&g->sound, SFX_CLICK);
    switch (g->cursor) {
    case TITLE_PLAY:   game_start_level(g, play_target(g)); break;
    case TITLE_LEVELS: game_go(g, SCR_LEVELS, (int8_t)play_target(g)); break;
    default:
        g->settings_changed = 0;
        game_go(g, SCR_SETTINGS, SETTINGS_SOUND);
        break;
    }
}

void game_levels_tick(game_t *g, uint8_t pressed)
{
    if (pressed & BTN_B) {
        game_go(g, SCR_TITLE, TITLE_LEVELS);
        return;
    }
    int c = g->cursor;
    if (pressed & BTN_LEFT)  c--;
    if (pressed & BTN_RIGHT) c++;
    if (pressed & BTN_UP)    c -= GAME_GRID_COLS;
    if (pressed & BTN_DOWN)  c += GAME_GRID_COLS;
    if (c != g->cursor && c >= 0 && c < GAME_GRID_SLOTS) {
        g->cursor = (int8_t)c;
        sound_play(&g->sound, SFX_CLICK);
    }
    if (!(pressed & CONFIRM))
        return;
    if (game_level_unlocked(g, g->cursor))
        game_start_level(g, g->cursor);
    else
        sound_play(&g->sound, SFX_CLICK);   /* locked: just a click */
}

static void change_setting(game_t *g, int delta)
{
    if (g->cursor == SETTINGS_SOUND) {
        g->save.sound_on = !g->save.sound_on;
        sound_set_muted(&g->sound, !g->save.sound_on);
    } else {
        int b = g->save.brightness + delta;
        if (b < 0 || b > MAX_BRIGHT)
            return;
        g->save.brightness = (uint8_t)b;
    }
    g->settings_changed = 1;
    sound_play(&g->sound, SFX_CLICK);
}

void game_settings_tick(game_t *g, uint8_t pressed)
{
    if (pressed & BTN_B) {
        if (g->settings_changed)
            g->save_dirty = 1;
        game_go(g, SCR_TITLE, TITLE_SETTINGS);
        return;
    }
    int c = g->cursor;
    if (pressed & BTN_UP)   c--;
    if (pressed & BTN_DOWN) c++;
    if (c != g->cursor && c >= 0 && c < SETTINGS_COUNT) {
        g->cursor = (int8_t)c;
        sound_play(&g->sound, SFX_CLICK);
    }
    if (pressed & BTN_LEFT)
        change_setting(g, -1);
    else if (pressed & (BTN_RIGHT | CONFIRM))
        change_setting(g, +1);
}
