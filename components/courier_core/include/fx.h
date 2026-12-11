/* fx.h - integer fixed point: 1 unit = 1/16 pixel.
 *
 * Integers (not floats) make the game behave identically on the laptop and
 * on the ESP32, which is what lets laptop tests stand in for the device.
 */
#ifndef FX_H
#define FX_H

#include <stdint.h>

typedef int32_t fx_t;

#define FX_ONE 16
#define FX(px) ((fx_t)(px) * FX_ONE)

/* Floor division by 16, also correct for negative values (-1 -> -1 px). */
static inline int fx_to_px(fx_t f)
{
    return (int)(f >= 0 ? f / FX_ONE : -((-f + FX_ONE - 1) / FX_ONE));
}
#define FX_TO_PX(f) fx_to_px(f)

#endif /* FX_H */
