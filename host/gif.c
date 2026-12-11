/* gif.c - GIF89a writer with its own LZW encoder (16-colour palette). */
#include <stdlib.h>
#include <string.h>
#include "gif.h"
#include "sprites.h"

#define COLOURS    16
#define MIN_CODE   4               /* log2(COLOURS) */
#define MAX_CODES  4096
#define CLEAR_CODE (1 << MIN_CODE)
#define EOI_CODE   (CLEAR_CODE + 1)

/* ---- palette ---------------------------------------------------------- */

static void rgb_of(uint16_t v, int *r, int *g, int *b)
{
    *r = ((v >> 11) & 31) * 255 / 31;
    *g = ((v >> 5) & 63) * 255 / 63;
    *b = (v & 31) * 255 / 31;
}

static uint8_t index_of(uint16_t v)
{
    int best = 0, best_d = 1 << 30, r, g, b;
    rgb_of(v, &r, &g, &b);
    for (int i = 1; i < COLOURS; i++) {   /* 0 is "transparent" in art: skip */
        if (g_palette[i] == v)
            return (uint8_t)i;
        int pr, pg, pb;
        rgb_of(g_palette[i], &pr, &pg, &pb);
        int d = (r - pr) * (r - pr) + (g - pg) * (g - pg) + (b - pb) * (b - pb);
        if (d < best_d) {
            best_d = d;
            best = i;
        }
    }
    return (uint8_t)best;
}

/* ---- LZW bit packing into 255-byte sub-blocks -------------------------- */

typedef struct {
    FILE *f;
    uint8_t block[255];
    int len;
    uint32_t bits;
    int nbits;
} packer_t;

static void flush_block(packer_t *p)
{
    if (p->len == 0)
        return;
    fputc(p->len, p->f);
    fwrite(p->block, 1, (size_t)p->len, p->f);
    p->len = 0;
}

static void put_code(packer_t *p, int code, int size)
{
    p->bits |= (uint32_t)code << p->nbits;
    p->nbits += size;
    while (p->nbits >= 8) {
        p->block[p->len++] = (uint8_t)p->bits;
        p->bits >>= 8;
        p->nbits -= 8;
        if (p->len == 255)
            flush_block(p);
    }
}

static void lzw_encode(FILE *f, const uint8_t *px, int n)
{
    static uint16_t next[MAX_CODES][COLOURS];   /* trie: (code, symbol) -> code */
    packer_t p = { f, {0}, 0, 0, 0 };
    int size = MIN_CODE + 1, avail = EOI_CODE + 1;
    memset(next, 0, sizeof next);
    fputc(MIN_CODE, f);
    put_code(&p, CLEAR_CODE, size);
    int cur = px[0];
    for (int i = 1; i < n; i++) {
        int k = px[i];
        if (next[cur][k]) {
            cur = next[cur][k];
            continue;
        }
        put_code(&p, cur, size);
        if (avail < MAX_CODES) {
            next[cur][k] = (uint16_t)avail++;
            if (avail > (1 << size) && size < 12)
                size++;
        } else {
            put_code(&p, CLEAR_CODE, size);
            memset(next, 0, sizeof next);
            size = MIN_CODE + 1;
            avail = EOI_CODE + 1;
        }
        cur = k;
    }
    put_code(&p, cur, size);
    put_code(&p, EOI_CODE, size);
    if (p.nbits > 0)
        put_code(&p, 0, 8 - p.nbits);
    flush_block(&p);
    fputc(0, f);
}

/* ---- file structure ---------------------------------------------------- */

static void put16(FILE *f, int v)
{
    fputc(v & 0xFF, f);
    fputc((v >> 8) & 0xFF, f);
}

int gif_begin(gif_t *g, const char *path, int w, int h)
{
    memset(g, 0, sizeof *g);
    g->w = w;
    g->h = h;
    g->prev = malloc((size_t)w * h);
    g->cur = malloc((size_t)w * h);
    g->f = fopen(path, "wb");
    if (!g->prev || !g->cur || !g->f) {
        gif_end(g);
        return -1;
    }
    fwrite("GIF89a", 1, 6, g->f);
    put16(g->f, w);
    put16(g->f, h);
    fputc(0xB3, g->f);                     /* global table, 16 entries */
    fputc(0, g->f);
    fputc(0, g->f);
    for (int i = 0; i < COLOURS; i++) {
        int r, gg, b;
        rgb_of(g_palette[i], &r, &gg, &b);
        fputc(r, g->f); fputc(gg, g->f); fputc(b, g->f);
    }
    static const uint8_t LOOP[19] = { 0x21, 0xFF, 0x0B, 'N', 'E', 'T', 'S', 'C', 'A', 'P',
                                      'E', '2', '.', '0', 0x03, 0x01, 0x00, 0x00, 0x00 };
    fwrite(LOOP, 1, sizeof LOOP, g->f);
    return 0;
}

/* Bounding box of pixels that differ from the previous frame. */
static void changed_rect(const gif_t *g, int *x0, int *y0, int *x1, int *y1)
{
    *x0 = g->w; *y0 = g->h; *x1 = -1; *y1 = -1;
    for (int y = 0; y < g->h; y++)
        for (int x = 0; x < g->w; x++)
            if (g->cur[y * g->w + x] != g->prev[y * g->w + x]) {
                if (x < *x0) *x0 = x;
                if (x > *x1) *x1 = x;
                if (y < *y0) *y0 = y;
                if (y > *y1) *y1 = y;
            }
    if (*x1 < 0) {                         /* nothing changed: 1 pixel frame */
        *x0 = *y0 = *x1 = *y1 = 0;
    }
}

int gif_frame(gif_t *g, const uint16_t *rgb565, int delay_cs)
{
    if (!g->f)
        return -1;
    for (int i = 0; i < g->w * g->h; i++)
        g->cur[i] = index_of(rgb565[i]);
    int x0 = 0, y0 = 0, x1 = g->w - 1, y1 = g->h - 1;
    if (g->frames > 0)
        changed_rect(g, &x0, &y0, &x1, &y1);
    int rw = x1 - x0 + 1, rh = y1 - y0 + 1;
    static const uint8_t GCE[4] = { 0x21, 0xF9, 0x04, 0x04 };   /* keep previous */
    fwrite(GCE, 1, 4, g->f);
    put16(g->f, delay_cs);
    fputc(0, g->f);
    fputc(0, g->f);
    fputc(0x2C, g->f);
    put16(g->f, x0); put16(g->f, y0); put16(g->f, rw); put16(g->f, rh);
    fputc(0, g->f);
    uint8_t *sub = malloc((size_t)rw * rh);
    if (!sub)
        return -1;
    for (int y = 0; y < rh; y++)
        memcpy(sub + y * rw, g->cur + (y0 + y) * g->w + x0, (size_t)rw);
    lzw_encode(g->f, sub, rw * rh);
    free(sub);
    uint8_t *t = g->prev; g->prev = g->cur; g->cur = t;
    g->frames++;
    return ferror(g->f) ? -1 : 0;
}

int gif_end(gif_t *g)
{
    int err = 0;
    if (g->f) {
        fputc(0x3B, g->f);
        err = fclose(g->f) != 0;
    }
    free(g->prev);
    free(g->cur);
    memset(g, 0, sizeof *g);
    return err ? -1 : 0;
}
