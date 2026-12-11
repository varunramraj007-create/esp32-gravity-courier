/* game.h - the whole game as one state machine, ticked at 60 Hz.
 *
 * BOOT -> TITLE -> LEVELS -> PLAY <-> PAUSE, PLAY -> RESULTS, TITLE <-> SETTINGS.
 * A/START confirm and B goes back in menus. In PLAY, A flips, B grabs or
 * drops and START pauses. Every screen change re-arms input, so a button
 * still held from the last screen does nothing until it's released.
 */
#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include "input.h"
#include "save.h"
#include "sound.h"
#include "world.h"

#define GAME_TICK_HZ     60
#define GAME_BOOT_TICKS  120
#define GAME_GRID_COLS   4
#define GAME_GRID_ROWS   3
#define GAME_GRID_SLOTS  (GAME_GRID_COLS * GAME_GRID_ROWS)

typedef enum {
    SCR_BOOT, SCR_TITLE, SCR_LEVELS, SCR_PLAY, SCR_PAUSE, SCR_RESULTS, SCR_SETTINGS
} screen_t;

/* Menu items, in on-screen order. */
enum { TITLE_PLAY, TITLE_LEVELS, TITLE_SETTINGS, TITLE_COUNT };
enum { PAUSE_RESUME, PAUSE_RESTART, PAUSE_QUIT, PAUSE_COUNT };
enum { RESULTS_NEXT, RESULTS_RETRY, RESULTS_LEVELS, RESULTS_COUNT };
enum { SETTINGS_SOUND, SETTINGS_BRIGHTNESS, SETTINGS_COUNT };

typedef struct {
    screen_t scr;
    uint16_t scr_ticks;        /* ticks since this screen opened (saturates) */
    int8_t cursor;             /* selected menu item or level slot */
    int8_t level;              /* level being played, index into g_levels */
    world_t world;
    input_t input;
    sound_t sound;
    save_t save;
    uint8_t save_dirty;        /* the platform writes the save and clears this */
    uint8_t last_stars;        /* stars from the run that just finished */
    uint8_t settings_changed;  /* something changed since SETTINGS opened */
} game_t;

void game_init(game_t *g, const save_t *loaded);
void game_tick(game_t *g, uint8_t raw_buttons, tone_fn tone, void *ctx);
int game_level_unlocked(const game_t *g, int level);
uint8_t game_brightness_pct(const game_t *g);

/* Jump straight into PLAY on a level (used by menus and the laptop player). */
void game_start_level(game_t *g, int level);

#endif /* GAME_H */
