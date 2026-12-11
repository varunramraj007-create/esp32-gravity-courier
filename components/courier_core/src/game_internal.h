/* game_internal.h - helpers shared by game.c and game_menus.c (not public). */
#ifndef GAME_INTERNAL_H
#define GAME_INTERNAL_H

#include "game.h"

void game_go(game_t *g, screen_t scr, int8_t cursor);
void game_start_level(game_t *g, int level);
int game_move_cursor(game_t *g, uint8_t pressed, int count);   /* 1 if moved */

void game_boot_tick(game_t *g, uint8_t pressed);
void game_title_tick(game_t *g, uint8_t pressed);
void game_levels_tick(game_t *g, uint8_t pressed);
void game_settings_tick(game_t *g, uint8_t pressed);

#endif /* GAME_INTERNAL_H */
