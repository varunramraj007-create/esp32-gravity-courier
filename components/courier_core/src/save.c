/* save.c - encode/decode save data with an explicit byte layout and CRC32. */
#include <string.h>
#include "save.h"

#define MAX_BRIGHTNESS 4

static const uint8_t MAGIC[4] = { 'G', 'C', 'S', 'V' };

uint32_t save_crc32(const uint8_t *data, size_t len)
{
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int b = 0; b < 8; b++)
            crc = (crc >> 1) ^ (0xEDB88320u & (uint32_t)-(int32_t)(crc & 1));
    }
    return ~crc;
}

static void put_u16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static uint16_t get_u16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }

static void put_u32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; i++)
        p[i] = (uint8_t)(v >> (8 * i));
}

static uint32_t get_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

void save_defaults(save_t *s)
{
    memset(s, 0, sizeof *s);
    s->sound_on = 1;
    s->brightness = 3;
}

void save_encode(const save_t *s, uint8_t out[SAVE_BYTES])
{
    uint8_t *p = out;
    memcpy(p, MAGIC, 4);                     p += 4;
    put_u16(p, SAVE_VERSION);                p += 2;
    memcpy(p, s->stars, SAVE_MAX_LEVELS);    p += SAVE_MAX_LEVELS;
    for (int i = 0; i < SAVE_MAX_LEVELS; i++, p += 4)
        put_u32(p, s->best_ticks[i]);
    *p++ = s->sound_on;
    *p++ = s->brightness;
    put_u32(p, save_crc32(out, (size_t)(p - out)));
}

int save_decode(const uint8_t *buf, size_t len, save_t *out)
{
    save_defaults(out);
    if (buf == NULL || len < SAVE_BYTES || memcmp(buf, MAGIC, 4) != 0 ||
        get_u16(buf + 4) != SAVE_VERSION ||
        get_u32(buf + SAVE_BYTES - 4) != save_crc32(buf, SAVE_BYTES - 4))
        return 0;
    const uint8_t *p = buf + 6;
    save_t s;
    for (int i = 0; i < SAVE_MAX_LEVELS; i++)
        s.stars[i] = p[i] > 3 ? 3 : p[i];
    p += SAVE_MAX_LEVELS;
    for (int i = 0; i < SAVE_MAX_LEVELS; i++, p += 4)
        s.best_ticks[i] = get_u32(p);
    s.sound_on = p[0] ? 1 : 0;
    s.brightness = p[1] > MAX_BRIGHTNESS ? MAX_BRIGHTNESS : p[1];
    *out = s;
    return 1;
}

void save_record(save_t *s, int level, int stars, uint32_t ticks)
{
    if (level < 0 || level >= SAVE_MAX_LEVELS || stars < 0)
        return;
    if (stars > s->stars[level])
        s->stars[level] = (uint8_t)(stars > 3 ? 3 : stars);
    if (ticks != 0 && (s->best_ticks[level] == 0 || ticks < s->best_ticks[level]))
        s->best_ticks[level] = ticks;
}
