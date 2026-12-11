# Gravity Courier Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build Gravity Courier, an original gravity-flip platformer, as a pocket console on ESP32 + ST7789 240×240, with the same game core running on the laptop for tests and GIF previews.

**Architecture:** All game logic, rendering and menus live in `components/courier_core` (pure C11, no ESP-IDF headers) and are unit-tested on the laptop. Levels and sprites are text files that a stdlib-only Python tool compiles into `components/courier_assets`. `main/` is a thin ESP32 platform layer (esp_lcd SPI + DMA strips, GPIO buttons, LEDC buzzer, NVS). `host/` is a thin laptop platform that replays input scripts and writes PNG/GIF.

**Tech Stack:** C11, ESP-IDF 5.4.4 (`esp_lcd`, `esp_lcd_panel_st7789`, LEDC, NVS, GPIO), Python 3 stdlib, gcc + make (WSL Ubuntu 24.04), GitHub Actions.

**Spec:** `docs/design.md`

## Global Constraints

- ESP-IDF **5.4.4**, target **esp32** (ESP32-WROOM-32, 4 MB flash, no PSRAM). Local firmware build: `powershell -NoProfile -ExecutionPolicy Bypass -File C:\Users\varun\AppData\Local\Temp\claude\s\267204971910\scratchpad\idf54.ps1 D:\Linux\project6\gravity-courier build`
- `components/courier_core` must not include any ESP-IDF or FreeRTOS header.
- C11, `-Wall -Wextra -Werror` for host builds; no compiler warnings in the firmware build.
- Host side: no dependencies beyond libc and Python 3 stdlib. Vendored third-party code: single file + licence.
- Physics uses **integer fixed point, 1/16 px** (`FX_ONE = 16`). No floats in `courier_core`.
- Screen 240×240 RGB565. HUD bar 16 px; play area **14 tiles × 16 px** tall; levels up to **256 tiles** wide; horizontal scrolling only.
- Game logic tick **60 Hz**; device target **30 fps**.
- **7 buttons**: Up, Down, Left, Right, A, B, START.
- 12 levels, 3 zones (Loading Dock, Assembly Line, Furnace). Stars: delivered / under par / hidden crate in the same run.
- Original art, names and levels only.
- Files < 800 lines, functions about 50 lines or fewer. Test style: `tests/test_util.h` (`CHECK`, `CHECK_INT`, `CHECK_STR`, `TEST_REPORT`) copied from sub3.
- Host test command (used in every task): `wsl -d Ubuntu-24.04 -- make -C /mnt/d/Linux/project6/gravity-courier/tests`, which prints `ALL HOST TESTS PASSED` on success.
- Python tool tests: `wsl -d Ubuntu-24.04 -- bash -c "cd /mnt/d/Linux/project6/gravity-courier && python3 -m unittest discover -s tools -v"`.
- Commits are **local only**, Conventional Commits, `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>` trailer. **No push** without the owner's OK.

## Review Focus

1. **High speed vs thin walls:** a robot falling at max speed must never pass through a 1-tile floor or ceiling. Max speed per tick must stay below one tile (pinned in Task 3).
2. **Level side edges:** walking into x < 0 or x ≥ width acts like a wall, never reads out of bounds (Task 1 + Task 3).
3. **Dropping the package where it can't go:** dropping while the drop spot overlaps a wall or the hatch is refused, and the package stays carried (Task 4).
4. **Buttons held across screens:** A held when a level starts (from "Next" on results) must not trigger a flip. Actions fire on a fresh press only, and the input state is re-armed on screen change (Tasks 6 and 9).
5. **Blank or foreign flash on first boot:** an empty, all-0xFF or wrong-version save decodes to defaults without crashing (Task 7).

---

### Task 1: Repo skeleton, test harness, fixed point and tile map

**Files:**
- Create: `CMakeLists.txt`, `main/CMakeLists.txt`, `main/main.c` (empty `app_main` stub), `components/courier_core/CMakeLists.txt`, `components/courier_core/include/fx.h`, `components/courier_core/include/level.h`, `components/courier_core/src/level.c`, `tests/Makefile`, `tests/test_util.h`, `tests/test_level.c`, `tests/level_fixture.h`, `.gitignore`, `LICENSE` (MIT, "Gravity Courier contributors"), `.gitattributes`

**Interfaces:**
- Produces:
  - `fx.h`: `typedef int32_t fx_t; #define FX_ONE 16; #define FX(px) ((fx_t)(px) * FX_ONE); #define FX_TO_PX(f)` (floor division, correct for negatives).
  - `level.h`: `#define LEVEL_H 14`, `#define TILE_PX 16`, `#define LEVEL_MAX_W 256`, `#define MAX_PLATFORMS 8`, `#define MAX_LASERS 8`, `#define MAX_CHECKPOINTS 8`.
  - `typedef enum { TILE_EMPTY=0, TILE_WALL, TILE_SPIKE, TILE_CONV_L, TILE_CONV_R } tile_t;`
  - `typedef struct { uint8_t x, y; } tpos_t;`
  - `typedef struct { tpos_t a, b; uint8_t w; uint16_t period; } platform_def_t;` (w tiles wide, 1 tall, moves a→b→a over `period` ticks, linear.)
  - `typedef struct { tpos_t at; uint8_t len; uint8_t vertical; uint16_t on, off, phase; } laser_def_t;`
  - `typedef struct { const char *name; uint8_t zone; uint16_t width; const uint8_t *tiles; tpos_t start, package, hatch, crate; uint8_t heavy; uint16_t par_ticks; uint8_t n_platforms; const platform_def_t *platforms; uint8_t n_lasers; const laser_def_t *lasers; uint8_t n_checkpoints; const tpos_t *checkpoints; } level_t;` (`tiles` is row-major, `width * LEVEL_H`.)
  - `tile_t level_tile(const level_t *lv, int tx, int ty);` returns `TILE_WALL` for tx < 0 or tx ≥ width, and `TILE_EMPTY` for ty < 0 or ty ≥ LEVEL_H (open above and below, so falling out is possible).
  - `int level_solid(const level_t *lv, int tx, int ty);` (wall or conveyor = solid.)
  - `tests/level_fixture.h`: `void fixture_level(level_t *out, uint8_t *tile_buf, const char *const rows[LEVEL_H]);` builds a level from rows using the char map `.` empty, `#` wall, `^` spike, `<`/`>` conveyors, `S` start, `P` package, `H` hatch, `C` crate, `K` checkpoint (letters set positions and leave TILE_EMPTY). It's a header-only static function so every test can use it.

- [ ] **Step 1: Write the failing test** `tests/test_level.c`: `FX_TO_PX(FX(-1) - 1) == -2`; `FX_TO_PX(FX(5)) == 5`; on a fixture with a `#` at (3,13): `level_tile(lv,3,13)==TILE_WALL`; `level_tile(lv,-1,5)==TILE_WALL`; `level_tile(lv,lv.width,5)==TILE_WALL`; `level_tile(lv,2,-1)==TILE_EMPTY`; `level_tile(lv,2,LEVEL_H)==TILE_EMPTY`; `level_solid` true for `<`, false for `^`; fixture sets `start`/`package`/`hatch`/`crate` from letters.
- [ ] **Step 2: Run the host tests.** Expected: build fails (`level.h` missing).
- [ ] **Step 3: Implement** `fx.h`, `level.h`, `level.c`, the fixture, and the Makefile, modelled on sub3's (`CORE := ../components/courier_core`, list of tests, `ALL HOST TESTS PASSED`). Top `CMakeLists.txt` uses `project(gravity_courier)`.
- [ ] **Step 4: Run the host tests.** Expected: `ALL HOST TESTS PASSED`.
- [ ] **Step 5: Commit** `chore: project skeleton, test harness, fixed point and tile map`.

### Task 2: Level text format, compiler and validator

**Files:**
- Create: `tools/levelc.py`, `tools/test_levelc.py`, `levels/00_test.txt` (temporary level, replaced in Task 11), `components/courier_assets/CMakeLists.txt`, `components/courier_assets/include/levels.h`, `components/courier_assets/levels_gen.c` (generated), `LEVELS.md` (format reference)

**Interfaces:**
- Consumes: `level_t`, `platform_def_t`, `laser_def_t`, `tpos_t` (Task 1).
- Produces: `levels.h`: `extern const level_t *const g_levels[]; extern const int g_level_count;`. CLI: `python3 tools/levelc.py levels/ components/courier_assets/levels_gen.c` writes the file; `--check` exits 1 if the file on disk differs from what would be generated.
- Format (one file per level, sorted by filename):
  ```
  name: First Delivery
  zone: 0
  par: 25            # seconds; stored as par*60 ticks
  heavy: no
  platform: 10,6 -> 10,2 w=3 period=180
  laser: 20,1 len=12 vertical on=90 off=60 phase=0
  ---
  <exactly 14 rows, equal width, chars as in Task 1>
  ```
- Validator errors (raise `LevelError(file, line, message)`, exit 1): not 14 rows; uneven row width; width > 256; not exactly one each of S, P, H, C; more than 8 platforms, lasers or checkpoints; unknown char; platform or laser outside the grid; zone not 0–2; missing name or par.

- [ ] **Step 1: Write the failing tests** `tools/test_levelc.py` (unittest): parses a minimal level into a dict with `width`, `start == (1, 12)`, `par_ticks == 1500`; each validator error above raises `LevelError` whose message contains a keyword (`"14 rows"`, `"width"`, `"exactly one S"`, `"unknown char"`, …); generated C contains `const int g_level_count = 1;`; `--check` returns 1 when the output file is stale and 0 after regeneration.
- [ ] **Step 2: Run the Python tests.** Expected: FAIL (module missing).
- [ ] **Step 3: Implement** `levelc.py` (`parse_level(text, filename) -> dict`, `generate_c(levels) -> str`, `main(argv) -> int`). The output starts with a "GENERATED, do not edit" comment and is deterministic (sorted, stable formatting). Write `levels/00_test.txt`, generate `levels_gen.c`, and write `LEVELS.md`.
- [ ] **Step 4: Run the Python tests and the host tests.** Expected: both pass.
- [ ] **Step 5: Commit** `feat: level text format with compiler and validator`.

### Task 3: Body physics: walking, gravity, flip rule, collision

**Files:**
- Create: `components/courier_core/include/tuning.h`, `components/courier_core/include/body.h`, `components/courier_core/src/body.c`, `tests/test_body.c`

**Interfaces:**
- Consumes: `fx.h`, `level.h`.
- Produces:
  - `tuning.h` (builder picks values; tests use the names): `WALK_SPEED`, `HEAVY_WALK_SPEED`, `GRAVITY` (fx per tick²), `MAX_FALL` (fx per tick, **must be < FX(TILE_PX)**, checked by `_Static_assert`), `ROBOT_W_PX 12`, `ROBOT_H_PX 14`, `PACKAGE_PX 12`.
  - `typedef struct { fx_t x, y, vx, vy; int8_t grav; uint8_t grounded; uint8_t w_px, h_px; } body_t;` (`x`,`y` = top-left; `grav` +1 = down, -1 = up.)
  - `typedef int (*solid_fn)(void *ctx, int px_x, int px_y, int px_w, int px_h);` returns 1 if the rect overlaps something solid (lets Task 5 add platforms).
  - `void body_step(body_t *b, fx_t want_vx, solid_fn solid, void *ctx);` sets vx = want_vx, applies gravity toward `grav` up to MAX_FALL, moves X then Y with per-axis collision resolution, and sets `grounded` when blocked in the gravity direction.
  - `int body_try_flip(body_t *b);` flips only if `grounded`, clears `grounded`, returns 1 if flipped.
  - `int level_rect_solid(void *lv, int px_x, int px_y, int px_w, int px_h);` (a `solid_fn` over tiles.)
  - `int body_out_of_level(const body_t *b);` returns 1 when fully above y=0 or below LEVEL_H*TILE_PX.

- [ ] **Step 1: Write the failing tests** `tests/test_body.c`:
  - Falls and lands: robot above a floor ends `grounded`, bottom edge exactly on the tile top, vy == 0.
  - Walks: 10 ticks of `WALK_SPEED` moves x by `10*WALK_SPEED`; blocked by a wall with its right edge touching the wall.
  - Flip: `body_try_flip` on the ground returns 1 and grav becomes -1; mid-air returns 0. After flipping in an open room it lands on the ceiling and is `grounded`.
  - **Review Focus 1:** falling from row 0 to a 1-tile floor at MAX_FALL for 200 ticks ends standing on that floor, never below it.
  - **Review Focus 2:** walking left at x=0 for 30 ticks keeps x == 0.
  - 1-tile-tall corridor: flip while grounded leads, within 2 ticks, to grounded on the opposite side and no out-of-level.
  - `body_out_of_level` true after falling through a gap in an open-bottom level.
- [ ] **Step 2: Run the host tests.** Expected: FAIL (missing symbols).
- [ ] **Step 3: Implement** `body.c`. Per-axis movement in steps of at most 1 px, to keep collision simple and exact.
- [ ] **Step 4: Run the host tests.** Expected: `ALL HOST TESTS PASSED`.
- [ ] **Step 5: Commit** `feat: fixed-point body physics with gravity flip`.

### Task 4: World rules: package, hazards, checkpoints, delivery, stars

**Files:**
- Create: `components/courier_core/include/buttons.h`, `components/courier_core/include/world.h`, `components/courier_core/src/world.c`, `tests/test_world.c`

**Interfaces:**
- Consumes: Task 1 and Task 3.
- Produces:
  - `buttons.h` (shared by everything): `enum { BTN_UP=1<<0, BTN_DOWN=1<<1, BTN_LEFT=1<<2, BTN_RIGHT=1<<3, BTN_A=1<<4, BTN_B=1<<5, BTN_START=1<<6 };`
  - Events: `enum { EV_FLIP=1<<0, EV_GRAB=1<<1, EV_DROP=1<<2, EV_FAIL=1<<3, EV_CHECKPOINT=1<<4, EV_CRATE=1<<5, EV_DELIVERED=1<<6, EV_DROP_REFUSED=1<<7 };`
  - `typedef enum { PKG_LOOSE, PKG_CARRIED } pkg_state_t;`
  - `typedef struct { body_t robot; body_t pkg; pkg_state_t pkg_state; uint32_t env_ticks; } world_snap_t;`
  - `typedef struct { const level_t *lv; world_snap_t s; world_snap_t checkpoint; uint32_t timer_ticks; uint8_t crate_found, delivered, last_checkpoint; } world_t;`
  - `void world_init(world_t *w, const level_t *lv);` (snapshot = start state.)
  - `uint16_t world_step(world_t *w, uint8_t held, uint8_t pressed);` returns an event mask. Order per tick: input (walk from held L/R; A pressed → flip; B pressed → grab/drop), env (Task 5 hook), physics for robot and loose package (the package flips with global gravity), hazards (spike overlap, out of level, package spike or out of level → EV_FAIL and restore `checkpoint`; timer and crate are kept), pickups (crate, checkpoint), delivery (robot overlapping hatch tile while carrying → `delivered`).
  - `int world_stars(const world_t *w);` returns 0 if not delivered, else 1 + (timer_ticks ≤ par_ticks) + crate_found.
  - Carried package: drawn and positioned above the robot on the side opposite gravity. Heavy package → `HEAVY_WALK_SPEED` while carried.
  - Grab range: robot rect overlapping the package rect, grown by 4 px.

- [ ] **Step 1: Write the failing tests** `tests/test_world.c` (using the fixture):
  - Grab then deliver: walk to P, press B → EV_GRAB and PKG_CARRIED; walk to H → EV_DELIVERED, `world_stars ≥ 1`.
  - Global gravity: drop the package on the floor, flip → the loose package ends grounded on the ceiling.
  - Spike → EV_FAIL, robot back at start, `timer_ticks` not reset.
  - Checkpoint: touch K (EV_CHECKPOINT), then die → robot restored at the K position, with the package state as it was at K.
  - Crate kept across a fail: crate found, then die → `crate_found` still 1.
  - Package falls out of the level → EV_FAIL.
  - Stars: delivered under par with crate → 3; over par without crate → 1.
  - Heavy package: carried walk over 10 ticks moves `10*HEAVY_WALK_SPEED`.
  - **Review Focus 3:** drop while the drop spot overlaps a wall → EV_DROP_REFUSED, still PKG_CARRIED.
- [ ] **Step 2: Run the host tests.** Expected: FAIL.
- [ ] **Step 3: Implement** `world.c` and `buttons.h`.
- [ ] **Step 4: Run the host tests.** Expected: `ALL HOST TESTS PASSED`.
- [ ] **Step 5: Commit** `feat: world rules for package, hazards, checkpoints and stars`.

### Task 5: Moving parts: conveyors, platforms, lasers

**Files:**
- Create: `components/courier_core/include/env.h`, `components/courier_core/src/env.c`, `tests/test_env.c`
- Modify: `components/courier_core/src/world.c` (call env, use the combined solid function)

**Interfaces:**
- Consumes: Tasks 1, 3 and 4.
- Produces:
  - `void env_platform_pos(const platform_def_t *p, uint32_t env_ticks, int *px_x, int *px_y);` gives a linear ping-pong between a and b with a period of `p->period` ticks; at env_ticks=0 it's at a, at period/2 it's at b.
  - `int env_laser_on(const laser_def_t *l, uint32_t env_ticks);` is on during `[0,on)` of the cycle `(env_ticks + phase) % (on+off)`.
  - `int world_rect_solid(void *w, int x, int y, int wpx, int hpx);` covers tiles plus platforms at the current env_ticks.
  - `int world_rect_hazard(const world_t *w, int x, int y, int wpx, int hpx);` covers spikes plus active lasers.
  - Conveyor: a body grounded on TILE_CONV_L/R gets ±`CONVEYOR_SPEED` (in tuning.h) added to vx. On the ceiling the direction is the same as the tile arrow.
  - Platform carry: a body grounded on a platform moves by the platform's displacement that tick, before its own step.

- [ ] **Step 1: Write the failing tests** `tests/test_env.c`: platform position at 0, period/4 (midpoint ±1 px) and period/2; laser on/off over a full cycle with phase; robot standing on `>` for 10 ticks moves +10*CONVEYOR_SPEED with no input; robot on a moving platform stays on it across a full period (still grounded, same offset ±1 px); active laser overlap → EV_FAIL in `world_step`, inactive → no fail; checkpoint restore restores `env_ticks` (platform back where it was at the checkpoint).
- [ ] **Step 2: Run the host tests.** Expected: FAIL.
- [ ] **Step 3: Implement** `env.c` and wire it into `world_step`.
- [ ] **Step 4: Run the host tests.** Expected: `ALL HOST TESTS PASSED`.
- [ ] **Step 5: Commit** `feat: conveyors, moving platforms and laser gates`.

### Task 6: Input debounce and sound sequencer

**Files:**
- Create: `components/courier_core/include/input.h`, `src/input.c`, `include/sound.h`, `src/sound.c`, `tests/test_input.c`, `tests/test_sound.c`

**Interfaces:**
- Produces:
  - `typedef struct { uint8_t stable, prev_stable, candidate, count, armed; } input_t;` `void input_init(input_t*)`; `void input_update(input_t *in, uint8_t raw);` (a bit becomes stable after `DEBOUNCE_TICKS 3` identical samples); `uint8_t input_held(const input_t*)`; `uint8_t input_pressed(const input_t*)` (stable rising edge this tick, only for bits released since the last `input_rearm`); `void input_rearm(input_t *in);` (buttons held at rearm don't count as pressed until they've been released).
  - `typedef enum { SFX_NONE, SFX_FLIP, SFX_GRAB, SFX_DROP, SFX_FAIL, SFX_CLICK, SFX_DELIVER, SFX_STAR, SFX_CHECKPOINT, SFX_BOOT, SFX_COUNT } sfx_t;`
  - `typedef void (*tone_fn)(void *ctx, uint16_t freq_hz);` (0 = silence.)
  - `typedef struct { const struct note *seq; uint8_t idx; uint16_t left; uint8_t muted; uint16_t cur_freq; } sound_t;`
  - `void sound_init(sound_t*)`, `void sound_play(sound_t*, sfx_t)` (replaces whatever is playing), `void sound_tick(sound_t*, tone_fn, void *ctx)` (call at 60 Hz; calls `tone_fn` only when the frequency changes), `void sound_set_muted(sound_t*, int)`.
  - `uint8_t sound_events_to_sfx(uint16_t world_events);` maps events to the most important sfx (priority: DELIVERED > FAIL > CRATE/STAR > CHECKPOINT > FLIP > GRAB > DROP).

- [ ] **Step 1: Write the failing tests:**
  - Input: a bouncy press (1,0,1,1,1) becomes held only after 3 stable samples; `input_pressed` is true for exactly one tick.
  - **Review Focus 4:** hold A, call `input_rearm`, keep holding for 10 ticks → never pressed; release, then press → pressed once.
  - Sound: `SFX_FLIP` produces a tone callback, then 0 (silence) after its total length; the callback isn't called on ticks where the frequency is unchanged; muted → only 0 is ever sent; a new sfx interrupts the old one; event priority mapping.
- [ ] **Step 2: Run the host tests.** Expected: FAIL.
- [ ] **Step 3: Implement** both modules. Notes are a static table of `{freq_hz, ticks}` per sfx; the builder picks the melodies.
- [ ] **Step 4: Run the host tests.** Expected: PASS.
- [ ] **Step 5: Commit** `feat: button debounce and non-blocking sound sequencer`.

### Task 7: Save data

**Files:**
- Create: `components/courier_core/include/save.h`, `src/save.c`, `tests/test_save.c`

**Interfaces:**
- Produces:
  - `#define SAVE_MAX_LEVELS 32`, `#define SAVE_VERSION 1`, `#define SAVE_BYTES` (fixed size).
  - `typedef struct { uint8_t stars[SAVE_MAX_LEVELS]; uint32_t best_ticks[SAVE_MAX_LEVELS]; uint8_t sound_on; uint8_t brightness; } save_t;` (brightness 0–4; best_ticks 0 = none.)
  - `void save_defaults(save_t*)` (sound on, brightness 3, everything else 0).
  - `void save_encode(const save_t*, uint8_t out[SAVE_BYTES]);` writes magic `"GCSV"`, version u16, fields little-endian, and CRC32 (IEEE) over everything before it.
  - `int save_decode(const uint8_t *buf, size_t len, save_t *out);` returns 1 on success; on any problem fills defaults and returns 0.
  - `void save_record(save_t*, int level, int stars, uint32_t ticks);` keeps the best stars and best (lowest non-zero) time.
- [ ] **Step 1: Write the failing tests:** encode then decode round-trips equal; one flipped byte → 0 and defaults; **Review Focus 5:** len 0, all-0xFF buffer of SAVE_BYTES, and version 2 → 0 and defaults, without crashing; `save_record` never lowers stars and keeps the lower time; an encoded buffer is byte-identical across two encodes.
- [ ] **Step 2: Run the host tests.** Expected: FAIL.
- [ ] **Step 3: Implement** `save.c`.
- [ ] **Step 4: Run the host tests.** Expected: PASS.
- [ ] **Step 5: Commit** `feat: versioned save data with CRC`.

### Task 8: Drawing: palette, sprites, font, strip blitter

**Files:**
- Create: `tools/spritec.py`, `tools/test_spritec.py`, `sprites/palette.txt`, `sprites/*.txt` (robot frames, package, heavy package, hatch, crate, checkpoint, spike, conveyor frames, wall tiles per zone, laser, platform, star, logo), `sprites/font.txt` (5×7, ASCII 32–126), `components/courier_assets/include/sprites.h`, `components/courier_assets/sprites_gen.c` (generated), `components/courier_core/include/draw.h`, `src/draw.c`, `tests/test_draw.c`

**Interfaces:**
- Produces:
  - `sprites.h`: `typedef struct { uint8_t w, h; const uint8_t *px; } sprite_t;` (px = palette indices, 0 = transparent); `extern const uint16_t g_palette[16];` (RGB565); one `extern const sprite_t SPR_<NAME>;` per file and frame (e.g. `SPR_ROBOT_WALK0..3`); `extern const uint8_t g_font5x7[95][7];`.
  - Sprite file format: first line `name: ROBOT_WALK0`, then rows of palette chars from `palette.txt` (`.` = transparent); several sprites per file separated by `---`. `spritec.py sprites/ components/courier_assets/sprites_gen.c [--check]`.
  - `draw.h`: `typedef struct { uint16_t *px; int y0, h; } strip_t;` (240 wide, covering screen rows y0..y0+h-1); `void draw_fill(strip_t*, int x, int y, int w, int h, uint16_t c);` `void draw_sprite(strip_t*, const sprite_t*, int x, int y, int flip_v, int flip_h);` `void draw_text(strip_t*, int x, int y, const char *s, uint16_t c, int scale);` All take **screen** coordinates and clip to the strip and the screen.
  - `uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b);`
- [ ] **Step 1: Write the failing tests:** spritec parses a 2×2 sprite into indices, rejects unknown chars and ragged rows, and `--check` detects stale output; `draw_fill` into strip y0=24,h=24 only touches rows 24–47; a sprite at y=20 drawn into strip y0=24 draws only its lower rows at the right offsets; flip_v reverses rows; transparent pixels are left untouched; text "A" at scale 1 sets exactly the font's bits; drawing at x=-5 or x=236 clips without writing outside the buffer (use a guard band around the buffer and check it's untouched).
- [ ] **Step 2: Run the Python and host tests.** Expected: FAIL.
- [ ] **Step 3: Implement** spritec, the art files (original pixel art, 16 colours), generate, and `draw.c`.
- [ ] **Step 4: Run the Python and host tests.** Expected: PASS.
- [ ] **Step 5: Commit** `feat: sprite compiler, original pixel art and strip blitter`.

### Task 9: Game screens and state machine

**Files:**
- Create: `components/courier_core/include/game.h`, `src/game.c`, `src/game_menus.c`, `tests/test_game.c`

**Interfaces:**
- Consumes: Tasks 4–8, `levels.h`.
- Produces:
  - `typedef enum { SCR_BOOT, SCR_TITLE, SCR_LEVELS, SCR_PLAY, SCR_PAUSE, SCR_RESULTS, SCR_SETTINGS } screen_t;`
  - `typedef struct { screen_t scr; uint16_t scr_ticks; int8_t cursor; int8_t level; world_t world; input_t input; sound_t sound; save_t save; uint8_t save_dirty; uint8_t last_stars; } game_t;`
  - `void game_init(game_t *g, const save_t *loaded);`
  - `void game_tick(game_t *g, uint8_t raw_buttons, tone_fn tone, void *ctx);` (one 60 Hz tick: input, then screen logic, then sound.) Every screen change calls `input_rearm`.
  - `int game_level_unlocked(const game_t*, int level);` (level 0, or the previous level has ≥ 1 star.)
  - `uint8_t game_brightness_pct(const game_t*);` maps 0–4 to 20/40/60/80/100.
  - Flow: BOOT (120 ticks or any press) → TITLE (Play = first level without 3 stars that's unlocked, Levels, Settings) → LEVELS (4×3 grid, locked ones can't be picked) → PLAY (START → PAUSE: Resume / Restart / Quit) → on delivery, RESULTS (sets `save_dirty` after `save_record`; Next / Retry / Levels). SETTINGS: sound toggle (applies `sound_set_muted`), brightness. Leaving settings sets `save_dirty` if anything changed. B = back everywhere except PLAY.
- [ ] **Step 1: Write the failing tests:** boot auto-advances at tick 120 and on a press; title → Play starts level 0 on a fresh save; a locked level can't be entered from LEVELS; START in PLAY → PAUSE, Restart resets `timer_ticks` and `crate_found`; delivering (the test sets `g->world.delivered = 1` during PLAY, so it doesn't depend on any level's layout) → RESULTS with `save.stars[0] ≥ 1` and `save_dirty`; **Review Focus 4 end-to-end:** holding A through RESULTS → Next doesn't flip at level start (robot grav stays +1 for 30 ticks while held); settings sound toggle mutes (tone callback gets only 0 during an SFX).
- [ ] **Step 2: Run the host tests.** Expected: FAIL.
- [ ] **Step 3: Implement** `game.c` (flow, play) and `game_menus.c` (menu screens).
- [ ] **Step 4: Run the host tests.** Expected: PASS.
- [ ] **Step 5: Commit** `feat: game screens and state machine`.

### Task 10: Scene rendering

**Files:**
- Create: `components/courier_core/include/render.h`, `src/render.c`, `src/render_menus.c`, `tests/test_render.c`, `tests/golden.txt`

**Interfaces:**
- Consumes: Tasks 8 and 9.
- Produces:
  - `void render_strip(const game_t *g, int y0, int h, uint16_t *out);` writes 240×h RGB565 pixels for screen rows y0..y0+h-1. Pixels are in **native byte order**; the ESP32 platform swaps bytes for the panel.
  - `int render_camera_x(const world_t *w);` keeps the robot centred and clamps to [0, width*16-240] (0 if the level is narrower than the screen).
  - `uint32_t render_frame_hash(const game_t *g);` is FNV-1a over a full-frame render; used for goldens and determinism.
  - Play screen: HUD (timer mm:ss.t, package icon filled when carried, stars earned so far), tiles, hazards, platforms, lasers (blinking telegraph 20 ticks before switching on), checkpoint (lit when active), crate, hatch, package, robot (flipped vertically when grav = -1, 4-frame walk). Menus: title with logo, level grid with stars and locks, pause overlay, results, settings. Boot: logo animation over 120 ticks.
- [ ] **Step 1: Write the failing tests:** **strip equivalence:** for 6 scenes (boot at tick 60, title, levels, play start, play mid-level flipped, results), rendering with strip heights 1, 7, 24 and 240 gives identical frames; camera clamps at both level ends and centres in the middle; **golden hashes:** each of the 6 scenes matches `tests/golden.txt` (written by `tests/bin/test_render --update-golden`); **determinism:** the same scripted inputs twice give the same hash sequence over 300 ticks.
- [ ] **Step 2: Run the host tests.** Expected: FAIL.
- [ ] **Step 3: Implement** `render.c` (play) and `render_menus.c`. Generate the first goldens now. Task 11 regenerates them after the scenes have been checked visually as PNGs.
- [ ] **Step 4: Run the host tests.** Expected: PASS.
- [ ] **Step 5: Commit** `feat: strip renderer for game and menus`.

### Task 11: Laptop player, 12 levels, solution proofs, previews

**Files:**
- Create: `host/Makefile`, `host/main.c`, `host/script.c`, `host/script.h`, `host/png.c`, `host/png.h`, `host/gif.c` (own LZW encoder, about 150 lines; no vendoring needed), `host/gif.h`, `levels/01_*.txt` … `levels/12_*.txt` (delete `00_test.txt`), `levels/solutions/01.txt` … `12.txt`, `tests/test_solutions.c`, `tests/test_script.c`
- Modify: `components/courier_assets/levels_gen.c` (regenerate), `tests/Makefile` (add the new tests; `test_solutions` links `host/script.c` and the assets)

**Interfaces:**
- Produces:
  - Input script format: one step per line, `<ticks> <buttons>`, where buttons is any of `U D L R A B S` or `-` for none; `#` comments. Example: `40 R`, `1 RA`, `20 -`.
  - `typedef struct { uint16_t ticks; uint8_t buttons; } step_t;` `int script_parse(const char *text, step_t *out, int max);` (returns the count, -1 with a line number on error via `script_error_line()`).
  - CLI: `host/courier --level N --script FILE [--gif out.gif] [--png-every K --out DIR] [--hash]`. With `--level` it starts directly in PLAY on level N, otherwise from BOOT. Exit code 0 if delivered, 2 if not.
  - `png.c`: `int png_write(const char *path, const uint16_t *rgb565, int w, int h);` (stored deflate blocks, CRC32 + Adler32, no zlib). `gif.c`: `gif_begin/gif_frame/gif_end` (256-colour global palette from `g_palette` plus a few UI colours, 2 ticks per frame for 30 fps).
- [ ] **Step 1: Write the failing tests:** `test_script.c` covers parsing, the error line, and `-` meaning no buttons. `test_solutions.c` runs each `levels/solutions/NN.txt` against level NN through `world_step` (raw buttons fed through `input_t` exactly like the game) and asserts `delivered`; it also asserts `g_level_count == 12` and that zones are 0,0,0,0,1,1,1,1,2,2,2,2.
- [ ] **Step 2: Run the host tests.** Expected: FAIL.
- [ ] **Step 3: Implement** the host player, PNG and GIF. Design levels 1–12, bringing in mechanics in this order: walk + flip (1–2), spikes and checkpoints (3), heavy package (4), conveyors (5–6), moving platforms (7–8), lasers (9–10), everything (11–12). Write each solution, using `--gif` to watch it and adjust.
- [ ] **Step 4: Regenerate the render goldens** (`tests/bin/test_render --update-golden`), since the real levels change the play scenes. Look at the PNGs of the 6 scenes before accepting them. Then run the host tests and the Python `--check` for both generators. Expected: PASS; check exits 0.
- [ ] **Step 5: Produce previews:** a GIF per level in `host/out/` (git-ignored) and a showcase GIF in `docs/media/gravity-courier.gif` (under 2 MB).
- [ ] **Step 6: Commit** `feat: laptop player, 12 levels with solution proofs, previews`.

### Task 12: ESP32 platform layer

**Files:**
- Create: `main/Kconfig.projbuild`, `main/display.c/.h`, `main/buttons.c/.h`, `main/buzzer.c/.h`, `main/storage.c/.h`, `sdkconfig.defaults`
- Modify: `main/main.c`, `main/CMakeLists.txt`, `components/courier_core/CMakeLists.txt`, `components/courier_assets/CMakeLists.txt`

**Interfaces:**
- Consumes: `game_init`, `game_tick`, `render_strip`, `game_brightness_pct`, `save_encode/decode`, `SAVE_BYTES`.
- Produces (menuconfig "Gravity Courier", defaults from the design's wiring table): `GC_PIN_SCLK 18`, `GC_PIN_MOSI 23`, `GC_PIN_RST 17`, `GC_PIN_DC 16`, `GC_PIN_CS 5` (-1 = no CS), `GC_PIN_BL 4`, `GC_PIN_TE -1`, buttons `32 33 25 26 27 14 13`, `GC_PIN_BUZZER 22`, `GC_SPI_MHZ 40` (choice of 20/40/80), `GC_SPI_MODE` (0 or 3, default 3 when CS = -1), `GC_INVERT_COLORS y`, `GC_X_GAP 0`, `GC_Y_GAP 0`, `GC_STRIP_LINES 24`, `GC_TARGET_FPS 30`, `GC_PANEL_REFRESH` (ST7789 FRCTRL2 value, default 0x0F = 60 Hz, sent with `esp_lcd_panel_io_tx_param` after init).
  - `display_init()`, `display_set_brightness(uint8_t pct)` (LEDC), `display_draw_frame(const game_t*)` (ping-pongs two `heap_caps_malloc(MALLOC_CAP_DMA)` strip buffers: renders strip k+1 while strip k is sent with `esp_lcd_panel_draw_bitmap`, and waits on the `on_color_trans_done` semaphore; byte-swaps to big-endian RGB565 before sending; if TE is set, waits for a TE GPIO interrupt before the first strip).
  - `buttons_init()`, `uint8_t buttons_read(void)` (active-low with pull-ups, mapped to `BTN_*`).
  - `buzzer_init()`, `void buzzer_tone(void *ctx, uint16_t hz)` (a `tone_fn`; LEDC 50% duty, 0 = off).
  - `storage_load(save_t*)`, `storage_save(const save_t*)` (NVS namespace `gcourier`, blob key `save`).
  - `main.c`: one task pinned to core 1: a fixed 60 Hz tick loop (`esp_timer_get_time`, catches up to 4 ticks at most), renders every other tick (30 fps), saves to NVS when `save_dirty` (then clears it), and logs `fps / draw ms / spi wait ms` every 5 s.
- [ ] **Step 1: Build the firmware** with the local command from Global Constraints. Expected: `Project build complete`, and grep of the build log finds no `warning:`.
- [ ] **Step 2: Check the size:** `idf.py size` (via the wrapper) shows the app fits the 1 MB default app partition, and DRAM use leaves at least 60 KB free for the strip buffers.
- [ ] **Step 3: Confirm the core stays pure:** `grep -rE "esp_|freertos" components/courier_core` finds nothing.
- [ ] **Step 4: Commit** `feat: ESP32 platform with ST7789 DMA strips, buttons, buzzer and NVS`.

### Task 13: Docs, CI, final checks

**Files:**
- Create: `README.md`, `HARDWARE_AND_RUN_GUIDE.md`, `VERIFY_ON_HARDWARE.md`, `.github/workflows/ci.yml`, `CONTRIBUTING.md`
- Modify: `LEVELS.md` (how to design, compile and prove a level), `docs/design.md` (only if something changed during the build, recorded as "changed during build")

**Interfaces:**
- CI jobs (mirroring sub3): `host-tests` (`make -C tests`, `python3 -m unittest discover -s tools`, `levelc.py --check`, `spritec.py --check`, `make -C host` and the level-01 replay exits 0); `firmware` (`espressif/esp-idf-ci-action@v1`, `esp_idf_version: v5.4.4`, `target: esp32`, uploads the bins and `flash_args`).
- README: showcase GIF, what it is, parts list with approximate prices, the wiring table, quick start (flash with the ESP-IDF 5.4 PowerShell shortcut), how to play, and links to the guides. HARDWARE guide: wiring table and ASCII diagram, module variants (no CS → mode 3; inversion; gaps; TE), flashing, troubleshooting (white or black screen, wrong colours, shifted image, tearing). VERIFY_ON_HARDWARE: checkbox list covering colour inversion, gaps, SPI mode and CS, trying 80 MHz, fps from the UART log, tear visibility, every button, buzzer type and volume, brightness steps, save surviving power-off, current draw.
- [ ] **Step 1: Run everything:** host tests, Python tests, both `--check` runs, the host build and all 12 replays, and the firmware build. Expected: all pass, no warnings.
- [ ] **Step 2: Check the workflow** structure by eye against sub3's ci.yml (no YAML linter is available with stdlib only).
- [ ] **Step 3: Commit** `docs: README, hardware guide, verification checklist and CI`.
- [ ] **Step 4: Final review:** a fresh reviewer goes over the whole repo against `docs/design.md`; fix what they find; commit `fix: review findings`.
