/* save.h - progress and settings, stored on the board (NVS) between power-offs.
 *
 * Byte layout (little-endian), SAVE_BYTES long:
 *   "GCSV" | version u16 | stars[32] u8 | best_ticks[32] u32 |
 *   sound_on u8 | brightness u8 | CRC32 of everything before it
 * Anything that doesn't check out (blank flash, other version, bad CRC)
 * decodes to the defaults.
 */
#ifndef SAVE_H
#define SAVE_H

#include <stddef.h>
#include <stdint.h>

#define SAVE_MAX_LEVELS 32
#define SAVE_VERSION    1
#define SAVE_BYTES      (4 + 2 + SAVE_MAX_LEVELS + 4 * SAVE_MAX_LEVELS + 2 + 4)

typedef struct {
    uint8_t stars[SAVE_MAX_LEVELS];        /* best stars per level, 0-3 */
    uint32_t best_ticks[SAVE_MAX_LEVELS];  /* best time, 0 = never finished */
    uint8_t sound_on;
    uint8_t brightness;                    /* 0-4 */
} save_t;

void save_defaults(save_t *s);
void save_encode(const save_t *s, uint8_t out[SAVE_BYTES]);
int save_decode(const uint8_t *buf, size_t len, save_t *out);   /* 1 = ok */
void save_record(save_t *s, int level, int stars, uint32_t ticks);
uint32_t save_crc32(const uint8_t *data, size_t len);

#endif /* SAVE_H */
