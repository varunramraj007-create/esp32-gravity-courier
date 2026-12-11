/* render.c - the play screen (level, moving parts, robot, HUD) and dispatch. */
#include <stdio.h>
#include "render_internal.h"
#include "env.h"
#include "tuning.h"

#define CONVEYOR_FRAME_TICKS 6
#define WALK_FRAME_TICKS     6
#define LASER_WARN_TICKS     20
#define LASER_BLINK_TICKS    4
#define HASH_STRIP_H         24
#define STAR_GAP             2

static const sprite_t *const ROBOT_FRAMES[4] = {
    &SPR_ROBOT_WALK0, &SPR_ROBOT_WALK1, &SPR_ROBOT_WALK2, &SPR_ROBOT_WALK3,
};
static const sprite_t *const WALLS[3] = { &SPR_WALL0, &SPR_WALL1, &SPR_WALL2 };

int render_camera_x(const world_t *w)
{
    int level_px = w->lv->width * TILE_PX;
    if (level_px <= SCREEN_W)
        return 0;
    int cam = body_px_x(&w->s.robot) + w->s.robot.w_px / 2 - SCREEN_W / 2;
    if (cam < 0)
        return 0;
    return cam > level_px - SCREEN_W ? level_px - SCREEN_W : cam;
}

static void draw_tile(strip_t *s, const level_t *lv, int tx, int ty, int sx, int sy,
                      uint32_t env)
{
    int conv_frame = (int)(env / CONVEYOR_FRAME_TICKS) & 1;
    const sprite_t *conv = conv_frame ? &SPR_CONV1 : &SPR_CONV0;
    switch (level_tile(lv, tx, ty)) {
    case TILE_WALL:
        draw_sprite(s, WALLS[lv->zone % 3], sx, sy, 0, 0);
        break;
    case TILE_SPIKE: {
        int ceiling = level_solid(lv, tx, ty - 1) && !level_solid(lv, tx, ty + 1);
        draw_sprite(s, &SPR_SPIKE, sx, sy, ceiling, 0);
        break;
    }
    case TILE_CONV_R: draw_sprite(s, conv, sx, sy, 0, 0); break;
    case TILE_CONV_L: draw_sprite(s, conv, sx, sy, 0, 1); break;
    default:
        draw_fill(s, sx, sy, 1, 1, COL(PAL_DGREY));   /* faint grid dot */
        break;
    }
}

/* Only the tiles this strip can see. */
static void draw_tiles(strip_t *s, const world_t *w, int cam)
{
    int top = s->y0 > HUD_H ? s->y0 : HUD_H;
    int bottom = s->y0 + s->h < SCREEN_H ? s->y0 + s->h : SCREEN_H;
    if (top >= bottom)
        return;
    int ty0 = (top - HUD_H) / TILE_PX, ty1 = (bottom - 1 - HUD_H) / TILE_PX;
    int tx0 = cam / TILE_PX, tx1 = (cam + SCREEN_W - 1) / TILE_PX;
    for (int ty = ty0; ty <= ty1; ty++)
        for (int tx = tx0; tx <= tx1; tx++)
            draw_tile(s, w->lv, tx, ty, tx * TILE_PX - cam, ty * TILE_PX + HUD_H,
                      w->s.env_ticks);
}

static void draw_laser(strip_t *s, const laser_def_t *l, uint32_t env, int cam)
{
    int x, y, w, h;
    env_laser_rect(l, &x, &y, &w, &h);
    int end_x = l->vertical ? l->at.x : l->at.x + l->len - 1;
    int end_y = l->vertical ? l->at.y + l->len - 1 : l->at.y;
    draw_sprite(s, &SPR_LASER, l->at.x * TILE_PX - cam, l->at.y * TILE_PX + HUD_H, 0, 0);
    draw_sprite(s, &SPR_LASER, end_x * TILE_PX - cam, end_y * TILE_PX + HUD_H, 0, 0);
    x -= cam;
    y += HUD_H;
    if (env_laser_on(l, env)) {
        draw_fill(s, x, y, w, h, COL(PAL_RED));
        if (l->vertical)
            draw_fill(s, x + 1, y, w - 2, h, COL(PAL_WHITE));
        else
            draw_fill(s, x, y + 1, w, h - 2, COL(PAL_WHITE));
        return;
    }
    uint32_t cycle = (uint32_t)l->on + l->off;
    uint32_t to_on = cycle - (env + l->phase) % cycle;
    if (to_on <= LASER_WARN_TICKS && (env / LASER_BLINK_TICKS) % 2) {
        if (l->vertical)
            draw_fill(s, x + w / 2, y, 1, h, COL(PAL_RED));
        else
            draw_fill(s, x, y + h / 2, w, 1, COL(PAL_RED));
    }
}

static void draw_parts(strip_t *s, const world_t *w, int cam)
{
    const level_t *lv = w->lv;
    uint32_t env = w->s.env_ticks;
    for (uint8_t i = 0; i < lv->n_platforms; i++) {
        int px, py;
        env_platform_pos(&lv->platforms[i], env, &px, &py);
        for (int k = 0; k < lv->platforms[i].w; k++)
            draw_sprite(s, &SPR_PLATFORM, px + k * TILE_PX - cam, py + HUD_H, 0, 0);
    }
    for (uint8_t i = 0; i < lv->n_lasers; i++)
        draw_laser(s, &lv->lasers[i], env, cam);
    for (uint8_t i = 0; i < lv->n_checkpoints; i++)
        draw_sprite(s, w->last_checkpoint == i ? &SPR_CHECK_ON : &SPR_CHECK_OFF,
                    lv->checkpoints[i].x * TILE_PX - cam,
                    lv->checkpoints[i].y * TILE_PX + HUD_H, 0, 0);
    if (!w->crate_found)
        draw_sprite(s, &SPR_CRATE, lv->crate.x * TILE_PX + 2 - cam,
                    lv->crate.y * TILE_PX + 4 + HUD_H, 0, 0);
    draw_sprite(s, &SPR_HATCH, lv->hatch.x * TILE_PX - cam, lv->hatch.y * TILE_PX + HUD_H, 0, 0);
}

static void draw_actors(strip_t *s, const world_t *w, int cam)
{
    const body_t *p = &w->s.pkg, *r = &w->s.robot;
    draw_sprite(s, w->lv->heavy ? &SPR_PACKAGE_HEAVY : &SPR_PACKAGE,
                body_px_x(p) - cam, body_px_y(p) + HUD_H, p->grav < 0, 0);
    int walking = r->vx != 0 && r->grounded;
    int frame = walking ? (int)(w->timer_ticks / WALK_FRAME_TICKS) % 4 : 0;
    draw_sprite(s, ROBOT_FRAMES[frame], body_px_x(r) - cam, body_px_y(r) + HUD_H,
                r->grav < 0, w->s.facing < 0);
}

void render_format_time(char out[TIME_TEXT_LEN], uint32_t ticks)
{
    uint32_t tenths = ticks / (GAME_TICK_HZ / 10);
    uint32_t mins = tenths / 600;
    if (mins > 99)
        mins = 99;
    snprintf(out, TIME_TEXT_LEN, "%02u:%02u.%u", (unsigned)mins,
             (unsigned)(tenths / 10 % 60), (unsigned)(tenths % 10));
}

static void draw_hud(strip_t *s, const game_t *g)
{
    const world_t *w = &g->world;
    if (s->y0 >= HUD_H)
        return;
    draw_fill(s, 0, 0, SCREEN_W, HUD_H, COL(PAL_BLACK));
    draw_fill(s, 0, HUD_H - 1, SCREEN_W, 1, COL(PAL_DGREY));
    char t[TIME_TEXT_LEN];
    render_format_time(t, w->timer_ticks);
    int under_par = w->timer_ticks < w->lv->par_ticks;
    draw_text(s, 4, 4, t, COL(under_par ? PAL_WHITE : PAL_ORANGE), 1);
    draw_text(s, 56, 4, w->lv->name, COL(PAL_LGREY), 1);
    if (w->s.pkg_state == PKG_CARRIED) {
        draw_sprite(s, w->lv->heavy ? &SPR_PACKAGE_HEAVY : &SPR_PACKAGE, 180, 2, 0, 0);
    } else {
        draw_fill(s, 180, 2, 12, 1, COL(PAL_DGREY));
        draw_fill(s, 180, 13, 12, 1, COL(PAL_DGREY));
        draw_fill(s, 180, 2, 1, 12, COL(PAL_DGREY));
        draw_fill(s, 191, 2, 1, 12, COL(PAL_DGREY));
    }
    int x = SCREEN_W - 3 * (SPR_STAR.w + STAR_GAP);
    draw_sprite(s, w->delivered ? &SPR_STAR : &SPR_STAR_EMPTY, x, 2, 0, 0);
    draw_sprite(s, under_par ? &SPR_STAR : &SPR_STAR_EMPTY, x + SPR_STAR.w + STAR_GAP, 2, 0, 0);
    draw_sprite(s, w->crate_found ? &SPR_STAR : &SPR_STAR_EMPTY,
                x + 2 * (SPR_STAR.w + STAR_GAP), 2, 0, 0);
}

void render_play(strip_t *s, const game_t *g)
{
    const world_t *w = &g->world;
    int cam = render_camera_x(w);
    draw_fill(s, 0, HUD_H, SCREEN_W, SCREEN_H - HUD_H, COL(PAL_NAVY));
    draw_tiles(s, w, cam);
    draw_parts(s, w, cam);
    draw_actors(s, w, cam);
    draw_hud(s, g);
}

void render_strip(const game_t *g, int y0, int h, uint16_t *out)
{
    strip_t s = { out, y0, h };
    switch (g->scr) {
    case SCR_BOOT:     render_boot(&s, g); break;
    case SCR_TITLE:    render_title(&s, g); break;
    case SCR_LEVELS:   render_levels(&s, g); break;
    case SCR_PLAY:     render_play(&s, g); break;
    case SCR_PAUSE:    render_play(&s, g); render_pause(&s, g); break;
    case SCR_RESULTS:  render_results(&s, g); break;
    case SCR_SETTINGS: render_settings(&s, g); break;
    }
}

uint32_t render_frame_hash(const game_t *g)
{
    static uint16_t strip[SCREEN_W * HASH_STRIP_H];
    uint32_t h = 2166136261u;
    for (int y = 0; y < SCREEN_H; y += HASH_STRIP_H) {
        render_strip(g, y, HASH_STRIP_H, strip);
        for (int i = 0; i < SCREEN_W * HASH_STRIP_H; i++) {
            h = (h ^ (strip[i] & 0xFFu)) * 16777619u;
            h = (h ^ (strip[i] >> 8)) * 16777619u;
        }
    }
    return h;
}
