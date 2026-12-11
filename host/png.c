/* png.c - minimal PNG writer: 8-bit RGB, filter 0, stored (uncompressed)
 * deflate blocks, CRC32 per chunk and Adler32 over the image data. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "png.h"
#include "save.h"   /* save_crc32: the same CRC-32 PNG uses */

#define STORED_MAX 65535

static void put_be32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);  p[3] = (uint8_t)v;
}

static int write_chunk(FILE *f, const char type[4], const uint8_t *data, uint32_t len)
{
    uint8_t hdr[8];
    put_be32(hdr, len);
    memcpy(hdr + 4, type, 4);
    uint8_t *crc_buf = malloc(len + 4);
    if (!crc_buf)
        return -1;
    memcpy(crc_buf, type, 4);
    if (len)
        memcpy(crc_buf + 4, data, len);
    uint8_t crc[4];
    put_be32(crc, save_crc32(crc_buf, len + 4));
    free(crc_buf);
    int ok = fwrite(hdr, 1, 8, f) == 8 && (len == 0 || fwrite(data, 1, len, f) == len) &&
             fwrite(crc, 1, 4, f) == 4;
    return ok ? 0 : -1;
}

static void expand(uint16_t v, uint8_t *rgb)
{
    uint8_t r = (v >> 11) & 31, g = (v >> 5) & 63, b = v & 31;
    rgb[0] = (uint8_t)((r << 3) | (r >> 2));
    rgb[1] = (uint8_t)((g << 2) | (g >> 4));
    rgb[2] = (uint8_t)((b << 3) | (b >> 2));
}

/* Raw scanlines -> zlib stream made of stored blocks. */
static uint8_t *zlib_stored(const uint8_t *raw, size_t n, size_t *out_len)
{
    size_t blocks = n / STORED_MAX + 1;
    uint8_t *z = malloc(2 + n + blocks * 5 + 4), *p = z;
    if (!z)
        return NULL;
    *p++ = 0x78;
    *p++ = 0x01;
    uint32_t a = 1, b = 0;
    size_t off = 0;
    do {
        size_t len = n - off > STORED_MAX ? STORED_MAX : n - off;
        *p++ = off + len == n ? 1 : 0;   /* BFINAL, BTYPE=00 */
        *p++ = (uint8_t)len;  *p++ = (uint8_t)(len >> 8);
        *p++ = (uint8_t)~len; *p++ = (uint8_t)(~len >> 8);
        memcpy(p, raw + off, len);
        for (size_t i = 0; i < len; i++) {
            a = (a + raw[off + i]) % 65521;
            b = (b + a) % 65521;
        }
        p += len;
        off += len;
    } while (off < n);
    put_be32(p, (b << 16) | a);
    *out_len = (size_t)(p + 4 - z);
    return z;
}

int png_write(const char *path, const uint16_t *rgb565, int w, int h)
{
    size_t row = 1 + (size_t)w * 3, n = row * (size_t)h, zlen = 0;
    uint8_t *raw = malloc(n);
    if (!raw)
        return -1;
    for (int y = 0; y < h; y++) {
        raw[y * row] = 0;
        for (int x = 0; x < w; x++)
            expand(rgb565[y * w + x], raw + y * row + 1 + x * 3);
    }
    uint8_t *z = zlib_stored(raw, n, &zlen);
    free(raw);
    FILE *f = z ? fopen(path, "wb") : NULL;
    if (!f) {
        free(z);
        return -1;
    }
    static const uint8_t SIG[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
    uint8_t ihdr[13];
    put_be32(ihdr, (uint32_t)w);
    put_be32(ihdr + 4, (uint32_t)h);
    ihdr[8] = 8; ihdr[9] = 2; ihdr[10] = ihdr[11] = ihdr[12] = 0;
    int err = fwrite(SIG, 1, 8, f) != 8 || write_chunk(f, "IHDR", ihdr, 13) ||
              write_chunk(f, "IDAT", z, (uint32_t)zlen) || write_chunk(f, "IEND", NULL, 0);
    free(z);
    return (fclose(f) != 0 || err) ? -1 : 0;
}
