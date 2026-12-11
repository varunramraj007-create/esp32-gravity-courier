/* script.c - parse and load button scripts (host only: uses stdio). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "script.h"
#include "buttons.h"

#define MAX_STEP_TICKS 65535
#define MAX_FILE_BYTES (256 * 1024)

static int g_error_line;

int script_error_line(void)
{
    return g_error_line;
}

static int button_bit(char c)
{
    switch (c) {
    case 'U': return BTN_UP;
    case 'D': return BTN_DOWN;
    case 'L': return BTN_LEFT;
    case 'R': return BTN_RIGHT;
    case 'A': return BTN_A;
    case 'B': return BTN_B;
    case 'S': return BTN_START;
    default:  return -1;
    }
}

/* Parses one non-empty line into *out. Returns 0 on success. */
static int parse_line(const char *p, const char *end, step_t *out)
{
    char *num_end;
    long ticks = strtol(p, &num_end, 10);
    if (num_end == p || ticks < 1 || ticks > MAX_STEP_TICKS)
        return -1;
    p = num_end;
    while (p < end && (*p == ' ' || *p == '\t'))
        p++;
    if (p == end || p == num_end)
        return -1;                       /* buttons missing */
    int buttons = 0;
    if (*p == '-') {
        p++;
    } else {
        for (; p < end && *p != ' ' && *p != '\t'; p++) {
            int bit = button_bit(*p);
            if (bit < 0)
                return -1;
            buttons |= bit;
        }
    }
    while (p < end && (*p == ' ' || *p == '\t'))
        p++;
    if (p != end)
        return -1;                       /* trailing junk */
    out->ticks = (uint16_t)ticks;
    out->buttons = (uint8_t)buttons;
    return 0;
}

int script_parse(const char *text, step_t *out, int max)
{
    int n = 0, line = 0;
    g_error_line = 0;
    while (*text) {
        line++;
        const char *eol = strchr(text, '\n');
        const char *next = eol ? eol + 1 : text + strlen(text);
        const char *end = eol ? eol : next;
        const char *hash = memchr(text, '#', (size_t)(end - text));
        if (hash)
            end = hash;
        while (text < end && (*text == ' ' || *text == '\t'))
            text++;
        while (end > text && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r'))
            end--;
        if (text < end) {
            if (n >= max || parse_line(text, end, &out[n]) != 0) {
                g_error_line = line;
                return -1;
            }
            n++;
        }
        text = next;
    }
    return n;
}

int script_load(const char *path, step_t *out, int max)
{
    g_error_line = 0;
    FILE *f = fopen(path, "rb");
    if (!f)
        return -1;
    char *buf = malloc(MAX_FILE_BYTES + 1);
    size_t len = buf ? fread(buf, 1, MAX_FILE_BYTES, f) : 0;
    fclose(f);
    if (!buf)
        return -1;
    buf[len] = '\0';
    int n = script_parse(buf, out, max);
    free(buf);
    return n;
}

int script_total_ticks(const step_t *steps, int n)
{
    int total = 0;
    for (int i = 0; i < n; i++)
        total += steps[i].ticks;
    return total;
}

uint8_t script_buttons_at(const step_t *steps, int n, int tick)
{
    for (int i = 0; i < n; i++) {
        if (tick < steps[i].ticks)
            return steps[i].buttons;
        tick -= steps[i].ticks;
    }
    return 0;
}
