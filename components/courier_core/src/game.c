/* game.c - game state, the tick, and the play / pause / results screens. */
#include "game_internal.h"
#include "buttons.h"
#include "levels.h"

#define CONFIRM (BTN_A | BTN_START)

void game_init(game_t *g, const save_t *loaded)
{
    g->scr = SCR_BOOT;
    g->scr_ticks = 0;
    g->cursor = 0;
    g->level = 0;
    g->save = *loaded;
    g->save_dirty = 0;
    g->last_stars = 0;
    g->settings_changed = 0;
    input_init(&g->input);
    sound_init(&g->sound);
    sound_set_muted(&g->sound, !g->save.sound_on);
    world_init(&g->world, g_levels[0]);
    sound_play(&g->sound, SFX_BOOT);
}

int game_level_unlocked(const game_t *g, int level)
{
    if (level < 0 || level >= g_level_count || level >= GAME_GRID_SLOTS)
        return 0;
    return level == 0 || g->save.stars[level - 1] >= 1;
}

uint8_t game_brightness_pct(const game_t *g)
{
    return (uint8_t)(20 * (g->save.brightness + 1));
}

void game_go(game_t *g, screen_t scr, int8_t cursor)
{
    g->scr = scr;
    g->scr_ticks = 0;
    g->cursor = cursor;
    input_rearm(&g->input);
}

void game_start_level(game_t *g, int level)
{
    g->level = (int8_t)level;
    world_init(&g->world, g_levels[level]);
    game_go(g, SCR_PLAY, 0);
}

/* Up/Down (and Left/Right) step through a vertical menu of `count` items. */
int game_move_cursor(game_t *g, uint8_t pressed, int count)
{
    int c = g->cursor;
    if (pressed & (BTN_UP | BTN_LEFT))
        c--;
    if (pressed & (BTN_DOWN | BTN_RIGHT))
        c++;
    if (c < 0 || c >= count || c == g->cursor)
        return 0;
    g->cursor = (int8_t)c;
    sound_play(&g->sound, SFX_CLICK);
    return 1;
}

static void finish_level(game_t *g)
{
    g->last_stars = (uint8_t)world_stars(&g->world);
    save_record(&g->save, g->level, g->last_stars, g->world.timer_ticks);
    g->save_dirty = 1;
    game_go(g, SCR_RESULTS, RESULTS_NEXT);
}

static void play_tick(game_t *g, uint8_t held, uint8_t pressed)
{
    if (pressed & BTN_START) {
        sound_play(&g->sound, SFX_CLICK);
        game_go(g, SCR_PAUSE, PAUSE_RESUME);
        return;
    }
    uint16_t ev = world_step(&g->world, held, pressed);
    uint8_t sfx = sound_events_to_sfx(ev);
    if (sfx != SFX_NONE)
        sound_play(&g->sound, (sfx_t)sfx);
    if (g->world.delivered)
        finish_level(g);
}

static void pause_tick(game_t *g, uint8_t pressed)
{
    if (pressed & (BTN_B | BTN_START)) {
        game_go(g, SCR_PLAY, 0);
        return;
    }
    game_move_cursor(g, pressed, PAUSE_COUNT);
    if (!(pressed & BTN_A))
        return;
    sound_play(&g->sound, SFX_CLICK);
    switch (g->cursor) {
    case PAUSE_RESUME:  game_go(g, SCR_PLAY, 0); break;
    case PAUSE_RESTART: game_start_level(g, g->level); break;
    default:            game_go(g, SCR_LEVELS, g->level); break;
    }
}

static void results_tick(game_t *g, uint8_t pressed)
{
    if (pressed & BTN_B) {
        game_go(g, SCR_LEVELS, g->level);
        return;
    }
    game_move_cursor(g, pressed, RESULTS_COUNT);
    if (!(pressed & CONFIRM))
        return;
    sound_play(&g->sound, SFX_CLICK);
    int next = g->level + 1;
    switch (g->cursor) {
    case RESULTS_NEXT:
        if (game_level_unlocked(g, next))
            game_start_level(g, next);
        else
            game_go(g, SCR_LEVELS, g->level);
        break;
    case RESULTS_RETRY: game_start_level(g, g->level); break;
    default:            game_go(g, SCR_LEVELS, g->level); break;
    }
}

void game_tick(game_t *g, uint8_t raw_buttons, tone_fn tone, void *ctx)
{
    input_update(&g->input, raw_buttons);
    uint8_t held = input_held(&g->input), pressed = input_pressed(&g->input);
    if (g->scr_ticks < UINT16_MAX)
        g->scr_ticks++;
    switch (g->scr) {
    case SCR_BOOT:     game_boot_tick(g, pressed); break;
    case SCR_TITLE:    game_title_tick(g, pressed); break;
    case SCR_LEVELS:   game_levels_tick(g, pressed); break;
    case SCR_PLAY:     play_tick(g, held, pressed); break;
    case SCR_PAUSE:    pause_tick(g, pressed); break;
    case SCR_RESULTS:  results_tick(g, pressed); break;
    case SCR_SETTINGS: game_settings_tick(g, pressed); break;
    }
    sound_tick(&g->sound, tone, ctx);
}
