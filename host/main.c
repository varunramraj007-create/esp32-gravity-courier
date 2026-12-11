/* main.c - play Gravity Courier on a laptop from a button script.
 *
 *   courier [--level N] [--script FILE] [--gif OUT.gif] [--gif-step K]
 *           [--png-every K --out DIR] [--png-at T --out DIR] [--tail T]
 *           [--hash] [--trace]
 *
 * --level N starts straight in PLAY on level N (1-based), otherwise the game
 * starts at the boot screen. Exit code: 0 delivered, 2 not delivered, 1 error.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "draw.h"
#include "game.h"
#include "gif.h"
#include "levels.h"
#include "png.h"
#include "render.h"
#include "script.h"

#define MAX_STEPS     4096
#define DEFAULT_TAIL  90          /* ticks after the script, to show the results */
#define GIF_CS_PER_TICK_X3 5      /* 60 Hz tick = 5/3 centiseconds */

typedef struct {
    int level;                    /* 0 = start at boot */
    const char *script, *gif, *out;
    int gif_step, png_every, png_at, tail, hash, trace;
} options_t;

static step_t g_steps[MAX_STEPS];
static uint16_t g_frame[SCREEN_W * SCREEN_H];

static int usage(void)
{
    fprintf(stderr, "usage: courier [--level N] [--script FILE] [--gif OUT] [--gif-step K]\n"
                    "               [--png-every K --out DIR] [--png-at T --out DIR]\n"
                    "               [--tail T] [--hash] [--trace]\n");
    return 1;
}

static int parse_args(int argc, char **argv, options_t *o)
{
    memset(o, 0, sizeof *o);
    o->gif_step = 2;
    o->png_at = -1;
    o->tail = DEFAULT_TAIL;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i], *v = i + 1 < argc ? argv[i + 1] : NULL;
        if (!strcmp(a, "--hash")) { o->hash = 1; continue; }
        if (!strcmp(a, "--trace")) { o->trace = 1; continue; }
        if (!v)
            return -1;
        i++;
        if (!strcmp(a, "--level")) o->level = atoi(v);
        else if (!strcmp(a, "--script")) o->script = v;
        else if (!strcmp(a, "--gif")) o->gif = v;
        else if (!strcmp(a, "--gif-step")) o->gif_step = atoi(v);
        else if (!strcmp(a, "--png-every")) o->png_every = atoi(v);
        else if (!strcmp(a, "--png-at")) o->png_at = atoi(v);
        else if (!strcmp(a, "--out")) o->out = v;
        else if (!strcmp(a, "--tail")) o->tail = atoi(v);
        else return -1;
    }
    if (o->level < 0 || o->level > g_level_count || o->gif_step < 1 || o->tail < 0)
        return -1;
    if ((o->png_every > 0 || o->png_at >= 0) && !o->out)
        return -1;
    return 0;
}

static void full_frame(const game_t *g)
{
    render_strip(g, 0, SCREEN_H, g_frame);
}

static int save_png(const options_t *o, int t)
{
    char path[512];
    snprintf(path, sizeof path, "%s/frame_%05d.png", o->out, t);
    if (png_write(path, g_frame, SCREEN_W, SCREEN_H) != 0) {
        fprintf(stderr, "courier: cannot write %s\n", path);
        return -1;
    }
    return 0;
}

static void trace(const game_t *g, int t, int step)
{
    const world_t *w = &g->world;
    const body_t *r = &w->s.robot;
    int x = body_px_x(r), y = body_px_y(r);
    printf("t=%5d step=%3d scr=%d robot=(%4d,%3d) tile=(%3d,%2d) grav=%+d %s pkg=%s"
           " cp=%d crate=%d done=%d\n",
           t, step, g->scr, x, y, (x + r->w_px / 2) / TILE_PX, (y + r->h_px / 2) / TILE_PX,
           r->grav, r->grounded ? "ground" : "air   ",
           w->s.pkg_state == PKG_CARRIED ? "carried" : "loose  ",
           w->last_checkpoint == 0xFF ? -1 : w->last_checkpoint, w->crate_found, w->delivered);
}

static int run(const options_t *o, const step_t *steps, int n, game_t *g, gif_t *gif)
{
    int total = script_total_ticks(steps, n) + o->tail, step = 0, step_end = n ? steps[0].ticks : 0;
    int cs_x3 = 0;
    for (int t = 0; t < total; t++) {
        game_tick(g, script_buttons_at(steps, n, t), NULL, NULL);
        if (o->trace && step < n && t + 1 == step_end) {
            trace(g, t + 1, step);
            if (++step < n)
                step_end += steps[step].ticks;
        }
        int want_png = (o->png_every > 0 && t % o->png_every == 0) || t == o->png_at;
        if ((gif->f && t % o->gif_step == 0) || want_png)
            full_frame(g);
        if (want_png && save_png(o, t) != 0)
            return -1;
        if (gif->f && t % o->gif_step == 0) {
            cs_x3 += GIF_CS_PER_TICK_X3 * o->gif_step;
            int cs = cs_x3 / 3;
            cs_x3 -= cs * 3;
            if (gif_frame(gif, g_frame, cs) != 0)
                return -1;
        }
    }
    return 0;
}

int main(int argc, char **argv)
{
    options_t o;
    if (parse_args(argc, argv, &o) != 0)
        return usage();
    int n = 0;
    if (o.script) {
        n = script_load(o.script, g_steps, MAX_STEPS);
        if (n < 0) {
            fprintf(stderr, "courier: %s: bad script (line %d)\n", o.script, script_error_line());
            return 1;
        }
    }
    save_t save;
    save_defaults(&save);
    static game_t g;
    game_init(&g, &save);
    if (o.level > 0)
        game_start_level(&g, o.level - 1);
    gif_t gif = { 0 };
    if (o.gif && gif_begin(&gif, o.gif, SCREEN_W, SCREEN_H) != 0) {
        fprintf(stderr, "courier: cannot write %s\n", o.gif);
        return 1;
    }
    int err = run(&o, g_steps, n, &g, &gif);
    if (gif_end(&gif) != 0)
        err = -1;
    if (err)
        return 1;
    if (o.hash)
        printf("%08lx\n", (unsigned long)render_frame_hash(&g));
    int delivered = g.world.delivered || g.scr == SCR_RESULTS;
    printf("%s: %s, %d star%s, time %.1fs\n",
           g.world.lv->name, delivered ? "delivered" : "not delivered",
           world_stars(&g.world), world_stars(&g.world) == 1 ? "" : "s",
           g.world.timer_ticks / 60.0);
    return delivered ? 0 : 2;
}
