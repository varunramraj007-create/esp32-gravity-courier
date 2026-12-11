/* script.h - button scripts: one step per line, "<ticks> <buttons>".
 *
 *   40 R      hold Right for 40 ticks (60 ticks = 1 second)
 *   1 RA      Right and A together for 1 tick
 *   20 -      nothing pressed for 20 ticks
 *   # ...     comment (also allowed after a step)
 *
 * Buttons: U D L R A B S (S = START).
 */
#ifndef SCRIPT_H
#define SCRIPT_H

#include <stdint.h>

typedef struct {
    uint16_t ticks;
    uint8_t buttons;
} step_t;

int script_parse(const char *text, step_t *out, int max);   /* count, or -1 */
int script_load(const char *path, step_t *out, int max);     /* count, or -1 */
int script_error_line(void);                                 /* after a -1 */
int script_total_ticks(const step_t *steps, int n);
uint8_t script_buttons_at(const step_t *steps, int n, int tick);

#endif /* SCRIPT_H */
