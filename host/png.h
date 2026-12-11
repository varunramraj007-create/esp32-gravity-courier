/* png.h - write an RGB565 frame as a PNG (no zlib: stored deflate blocks). */
#ifndef PNG_H
#define PNG_H

#include <stdint.h>

int png_write(const char *path, const uint16_t *rgb565, int w, int h);   /* 0 = ok */

#endif /* PNG_H */
