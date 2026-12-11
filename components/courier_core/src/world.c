/* world.c - the rules of a level: walking, flipping, the package, hazards,
 * checkpoints, the hidden crate and delivery. */
#include "world.h"
#include "buttons.h"
#include "env.h"
#include "tuning.h"

#define SPIKE_INSET_PX 3   /* spikes are a little forgiving at their edges */

static int overlap(int ax, int ay, int aw, int ah, int bx, int by, int bw, int bh)
{
    return ax < bx + bw && bx < ax + aw && ay < by + bh && by < ay + ah;
}

static int body_overlaps_tile(const body_t *b, tpos_t t, int inset)
{
    return overlap(body_px_x(b), body_px_y(b), b->w_px, b->h_px,
                   t.x * TILE_PX + inset, t.y * TILE_PX + inset,
                   TILE_PX - 2 * inset, TILE_PX - 2 * inset);
}

static int platform_hit(const platform_def_t *p, uint32_t t, int x, int y, int w, int h)
{
    int px, py;
    env_platform_pos(p, t, &px, &py);
    return overlap(x, y, w, h, px, py, p->w * TILE_PX, TILE_PX);
}

int world_rect_solid(void *ctx, int x, int y, int w, int h)
{
    world_t *wd = ctx;
    if (level_rect_solid((void *)wd->lv, x, y, w, h))
        return 1;
    for (uint8_t i = 0; i < wd->lv->n_platforms; i++)
        if (platform_hit(&wd->lv->platforms[i], wd->s.env_ticks, x, y, w, h))
            return 1;
    return 0;
}

static int laser_hit(const world_t *w, int x, int y, int wpx, int hpx)
{
    for (uint8_t i = 0; i < w->lv->n_lasers; i++) {
        const laser_def_t *l = &w->lv->lasers[i];
        int lx, ly, lw, lh;
        if (!env_laser_on(l, w->s.env_ticks))
            continue;
        env_laser_rect(l, &lx, &ly, &lw, &lh);
        if (overlap(x, y, wpx, hpx, lx, ly, lw, lh))
            return 1;
    }
    return 0;
}

int world_rect_hazard(const world_t *w, int x, int y, int wpx, int hpx)
{
    if (laser_hit(w, x, y, wpx, hpx))
        return 1;
    int tx0 = x / TILE_PX - 1, tx1 = (x + wpx) / TILE_PX + 1;
    int ty0 = y / TILE_PX - 1, ty1 = (y + hpx) / TILE_PX + 1;
    for (int ty = ty0; ty <= ty1; ty++)
        for (int tx = tx0; tx <= tx1; tx++)
            if (level_tile(w->lv, tx, ty) == TILE_SPIKE &&
                overlap(x, y, wpx, hpx,
                        tx * TILE_PX + SPIKE_INSET_PX, ty * TILE_PX + SPIKE_INSET_PX,
                        TILE_PX - 2 * SPIKE_INSET_PX, TILE_PX - 2 * SPIKE_INSET_PX))
                return 1;
    return 0;
}

static body_t make_body(tpos_t t, int w_px, int h_px)
{
    /* Centred in the tile, resting on its bottom edge. */
    body_t b = { FX(t.x * TILE_PX + (TILE_PX - w_px) / 2),
                 FX(t.y * TILE_PX + TILE_PX - h_px), 0, 0, 1, 0,
                 (uint8_t)w_px, (uint8_t)h_px };
    return b;
}

void world_init(world_t *w, const level_t *lv)
{
    w->lv = lv;
    w->s.robot = make_body(lv->start, ROBOT_W_PX, ROBOT_H_PX);
    w->s.pkg = make_body(lv->package, PACKAGE_PX, PACKAGE_PX);
    w->s.pkg_state = PKG_LOOSE;
    w->s.facing = 1;
    w->s.env_ticks = 0;
    w->checkpoint = w->s;
    w->timer_ticks = 0;
    w->crate_found = 0;
    w->delivered = 0;
    w->last_checkpoint = 0xFF;
}

/* Where a carried package sits: on the robot's head (the side away from gravity). */
static void place_carried(world_snap_t *s)
{
    s->pkg.x = s->robot.x + FX((ROBOT_W_PX - PACKAGE_PX) / 2);
    s->pkg.y = s->robot.grav > 0 ? s->robot.y - FX(PACKAGE_PX)
                                 : s->robot.y + FX(ROBOT_H_PX);
    s->pkg.vx = s->pkg.vy = 0;
    s->pkg.grav = s->robot.grav;
}

static uint16_t try_drop(world_t *w)
{
    world_snap_t *s = &w->s;
    int rx = body_px_x(&s->robot), ry = body_px_y(&s->robot);
    int px = s->facing > 0 ? rx + ROBOT_W_PX : rx - PACKAGE_PX;
    int py = s->robot.grav > 0 ? ry + ROBOT_H_PX - PACKAGE_PX : ry;
    const level_t *lv = w->lv;
    if (world_rect_solid(w, px, py, PACKAGE_PX, PACKAGE_PX) ||
        overlap(px, py, PACKAGE_PX, PACKAGE_PX, lv->hatch.x * TILE_PX,
                lv->hatch.y * TILE_PX, TILE_PX, TILE_PX))
        return EV_DROP_REFUSED;
    s->pkg.x = FX(px);
    s->pkg.y = FX(py);
    s->pkg.vx = s->pkg.vy = 0;
    s->pkg.grav = s->robot.grav;
    s->pkg.grounded = 0;
    s->pkg_state = PKG_LOOSE;
    return EV_DROP;
}

static uint16_t grab_or_drop(world_t *w)
{
    world_snap_t *s = &w->s;
    if (s->pkg_state == PKG_CARRIED)
        return try_drop(w);
    const body_t *r = &s->robot, *p = &s->pkg;
    if (!overlap(body_px_x(r) - GRAB_REACH_PX, body_px_y(r) - GRAB_REACH_PX,
                 r->w_px + 2 * GRAB_REACH_PX, r->h_px + 2 * GRAB_REACH_PX,
                 body_px_x(p), body_px_y(p), p->w_px, p->h_px))
        return 0;
    s->pkg_state = PKG_CARRIED;
    return EV_GRAB;
}

static fx_t walk_speed(const world_t *w, uint8_t held)
{
    int dir = ((held & BTN_RIGHT) ? 1 : 0) - ((held & BTN_LEFT) ? 1 : 0);
    int heavy = w->lv->heavy && w->s.pkg_state == PKG_CARRIED;
    return dir * (heavy ? HEAVY_WALK_SPEED : WALK_SPEED);
}

static uint16_t handle_input(world_t *w, uint8_t pressed)
{
    uint16_t ev = 0;
    world_snap_t *s = &w->s;
    if ((pressed & BTN_A) && body_try_flip(&s->robot)) {
        ev |= EV_FLIP;
        s->pkg.grav = s->robot.grav;   /* gravity is global */
        s->pkg.grounded = 0;
    }
    if (pressed & BTN_B)
        ev |= grab_or_drop(w);
    return ev;
}

static int failed(const world_t *w)
{
    const world_snap_t *s = &w->s;
    const body_t *r = &s->robot;
    if (body_out_of_level(r) ||
        world_rect_hazard(w, body_px_x(r), body_px_y(r), r->w_px, r->h_px))
        return 1;
    if (s->pkg_state == PKG_LOOSE) {
        const body_t *p = &s->pkg;
        return body_out_of_level(p) ||
               world_rect_hazard(w, body_px_x(p), body_px_y(p), p->w_px, p->h_px);
    }
    return 0;
}

/* A checkpoint only saves a moment the player can recover from: the robot
 * standing, and the package carried or at rest off any belt. */
static int safe_to_save(const world_t *w)
{
    const world_snap_t *s = &w->s;
    if (!s->robot.grounded)
        return 0;
    if (s->pkg_state == PKG_CARRIED)
        return 1;
    return s->pkg.grounded && env_conveyor_push(w->lv, &s->pkg) == 0;
}

static uint16_t pickups(world_t *w)
{
    uint16_t ev = 0;
    const level_t *lv = w->lv;
    const body_t *r = &w->s.robot;
    if (!w->crate_found && body_overlaps_tile(r, lv->crate, 0)) {
        w->crate_found = 1;
        ev |= EV_CRATE;
    }
    for (uint8_t i = 0; i < lv->n_checkpoints && safe_to_save(w); i++) {
        if (i != w->last_checkpoint && body_overlaps_tile(r, lv->checkpoints[i], 0)) {
            w->last_checkpoint = i;
            w->checkpoint = w->s;
            ev |= EV_CHECKPOINT;
        }
    }
    if (w->s.pkg_state == PKG_CARRIED && body_overlaps_tile(r, lv->hatch, 0)) {
        w->delivered = 1;
        ev |= EV_DELIVERED;
    }
    return ev;
}

/* A body standing on a platform moves with it. Called after env_ticks has
 * advanced: the platform moved from its (t-1) position to its t position. */
static void ride_platforms(world_t *w, body_t *b)
{
    const level_t *lv = w->lv;
    uint32_t t = w->s.env_ticks;
    int bx = body_px_x(b), by = body_px_y(b);
    for (uint8_t i = 0; i < lv->n_platforms; i++) {
        const platform_def_t *p = &lv->platforms[i];
        if (!platform_hit(p, t - 1, bx, by + b->grav, b->w_px, b->h_px) ||
            platform_hit(p, t - 1, bx, by, b->w_px, b->h_px))
            continue;
        int ox, oy, nx, ny;
        env_platform_pos(p, t - 1, &ox, &oy);
        env_platform_pos(p, t, &nx, &ny);
        if (!world_rect_solid(w, bx + nx - ox, by + ny - oy, b->w_px, b->h_px)) {
            b->x += FX(nx - ox);
            b->y += FX(ny - oy);
        }
        return;
    }
}

uint16_t world_step(world_t *w, uint8_t held, uint8_t pressed)
{
    if (w->delivered)
        return 0;
    world_snap_t *s = &w->s;
    w->timer_ticks++;
    s->env_ticks++;
    if (held & BTN_RIGHT) s->facing = 1;
    if (held & BTN_LEFT) s->facing = -1;

    uint16_t ev = handle_input(w, pressed);
    ride_platforms(w, &s->robot);
    body_step(&s->robot, walk_speed(w, held) + env_conveyor_push(w->lv, &s->robot),
              world_rect_solid, w);
    if (s->pkg_state == PKG_CARRIED) {
        place_carried(s);
    } else {
        ride_platforms(w, &s->pkg);
        body_step(&s->pkg, env_conveyor_push(w->lv, &s->pkg), world_rect_solid, w);
    }

    if (failed(w)) {
        w->s = w->checkpoint;
        return (uint16_t)(ev | EV_FAIL);
    }
    return (uint16_t)(ev | pickups(w));
}

int world_stars(const world_t *w)
{
    if (!w->delivered)
        return 0;
    return 1 + (w->timer_ticks <= w->lv->par_ticks) + (w->crate_found ? 1 : 0);
}
