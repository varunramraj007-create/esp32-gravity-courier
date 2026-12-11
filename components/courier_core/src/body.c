/* body.c - fixed-point movement with exact, pixel-by-pixel collision.
 *
 * Movement is applied one axis at a time and one pixel at a time, so a body
 * can never skip over a wall, whatever its speed.
 */
#include "body.h"
#include "level.h"
#include "tuning.h"

static int floor_div(int a, int b)
{
    return a >= 0 ? a / b : -((-a + b - 1) / b);
}

int level_rect_solid(void *ctx, int px_x, int px_y, int px_w, int px_h)
{
    const level_t *lv = ctx;
    int tx0 = floor_div(px_x, TILE_PX), tx1 = floor_div(px_x + px_w - 1, TILE_PX);
    int ty0 = floor_div(px_y, TILE_PX), ty1 = floor_div(px_y + px_h - 1, TILE_PX);
    for (int ty = ty0; ty <= ty1; ty++)
        for (int tx = tx0; tx <= tx1; tx++)
            if (level_solid(lv, tx, ty))
                return 1;
    return 0;
}

/* Move along one axis by d. Returns 1 if a wall stopped the move. */
static int move_axis(body_t *b, fx_t d, int vertical, solid_fn solid, void *ctx)
{
    fx_t *pos = vertical ? &b->y : &b->x;
    int px = FX_TO_PX(*pos);
    int target_px = FX_TO_PX(*pos + d);
    int step = target_px > px ? 1 : -1;
    while (px != target_px) {
        int nx = vertical ? body_px_x(b) : px + step;
        int ny = vertical ? px + step : body_px_y(b);
        if (solid(ctx, nx, ny, b->w_px, b->h_px)) {
            *pos = FX(px);
            return 1;
        }
        px += step;
    }
    *pos += d;
    return 0;
}

static fx_t clamp_fall(fx_t vy)
{
    if (vy > MAX_FALL) return MAX_FALL;
    if (vy < -MAX_FALL) return -MAX_FALL;
    return vy;
}

void body_step(body_t *b, fx_t want_vx, solid_fn solid, void *ctx)
{
    b->vx = want_vx;
    if (b->vx != 0 && move_axis(b, b->vx, 0, solid, ctx))
        b->vx = 0;

    b->vy = clamp_fall(b->vy + b->grav * GRAVITY);
    if (b->vy != 0 && move_axis(b, b->vy, 1, solid, ctx))
        b->vy = 0;

    /* Standing on something in the gravity direction? */
    b->grounded = (uint8_t)solid(ctx, body_px_x(b), body_px_y(b) + b->grav,
                                 b->w_px, b->h_px);
    if (b->grounded) {
        if (b->vy * b->grav > 0)
            b->vy = 0;
        b->y = FX(body_px_y(b));   /* rest exactly on the pixel */
    }
}

int body_try_flip(body_t *b)
{
    if (!b->grounded)
        return 0;
    b->grav = (int8_t)-b->grav;
    b->grounded = 0;
    b->vy = 0;
    return 1;
}

int body_out_of_level(const body_t *b)
{
    int y = body_px_y(b);
    return y + b->h_px <= 0 || y >= LEVEL_H * TILE_PX;
}
