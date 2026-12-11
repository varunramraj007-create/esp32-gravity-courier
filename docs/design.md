# Gravity Courier: design

*Pocket game console project (project6), 2026-12-11.*

## 1. Intent and why

A small handheld game console built from an **ESP32 DevKit V1**, a **240×240 ST7789 colour
screen**, push buttons and a buzzer, running an **original game, Gravity Courier**, on a
small game engine written for this project.

Why:

- **It's fun.** The owner wants a screen and a real game this time, something they can
  pick up and play.
- **It's a portfolio piece.** It continues their embedded series (Blue Pill and ESP32
  projects, ESP-IDF sub1 to sub3). It should show real-time graphics engineering on a
  microcontroller: DMA, strip rendering, fixed-timestep game loop, data-driven levels,
  and testable code.
- **It's built remotely, without hardware.** The owner is away from the boards and does
  the hardware testing later. Everything except the physical wiring must be checked on
  the laptop, and hardware risk must be kept as low as possible.

## 2. The game

You are a small delivery robot in a side-scrolling factory. **You can't jump. Pressing A
flips gravity**, so you fall to the ceiling and walk upside down. Pick up the package,
get it to the delivery hatch, and don't get crushed, cut or fall out of the factory.

### Controls (7 buttons)

| Button | In game | In menus |
|---|---|---|
| Left / Right | walk | move selection |
| Up / Down | (unused in game) | move selection |
| A | flip gravity (only while standing on a surface) | confirm |
| B | grab / drop package | back |
| START | pause | confirm |

*(The earlier chat said 6 buttons. START is added so pause doesn't need a button combo.
It's one more cheap tactile switch. This is a builder call that the owner can veto.)*

### Rules

- The robot walks left/right. Gravity points down or up. **A flips it only when the robot is
  standing on floor or ceiling**, so there's no flipping in mid-air and no flying.
- Fall speed has a maximum. Leaving the level vertically (a gap in both floor and
  ceiling) or touching a hazard is a **fail**: the robot restarts from the last checkpoint.
- **Packages:** B picks up a package the robot is touching; B again drops it. Each level
  has one package. **Heavy** packages (drawn differently) slow walking while carried.
  Touching the **delivery hatch** while carrying the package completes the level.
- **Mechanics, introduced gradually:** spikes and saws (hazards), checkpoints, conveyor
  belts (push the robot), moving platforms (carry the robot), laser gates (switch on and
  off on a timer), heavy packages, and a hidden crate in each level.
- **Stars (max 3 per level):** ★ delivered, ★ under the level's par time, ★ found the
  hidden crate in the same run.

### Gravity, losing the package, and checkpoints *(builder calls, owner can veto)*

- **Gravity is global.** A flip affects the robot **and any package lying loose**, so
  dropped packages fall to the new "down". That lets puzzles use it: drop the package,
  flip, and the package falls to a ledge you can't reach. A carried package moves with the
  robot. The hidden crate is a fixed pickup and isn't affected by gravity.
- **A lost package counts as a fail**, whether it falls out of the level or into a hazard.
  It's handled the same as the robot dying.
- **On a fail**, the robot and package go back to how they were at the **last checkpoint**.
  This is a snapshot taken when the checkpoint is touched, covering robot, package, gravity
  direction, platform and laser phases. **Kept across a fail:** the level timer (so par time
  includes fails) and the hidden crate if it was already found. **Restart** from the pause
  menu resets everything, including the timer and the crate. "Same run" means from level
  start or Restart to delivery.

### Levels

- **12 levels in 3 zones** (Loading Dock, Assembly Line, Furnace), each zone adding
  mechanics. Levels are hand-designed **text files** (one character per tile) that a tool
  turns into C data at build time. The owner can design new levels in Notepad. The
  count of 12 is a builder call and may change.
- The play area is **14 tiles tall** (16 px tiles, 224 px), under a 16 px HUD bar, and up to
  **256 tiles wide**. It scrolls **horizontally only**, with the camera following the robot.

### Screens

Boot animation (about 2 s, any button skips) → **title** (Play / Levels / Settings) →
**level select** (grid with stars, locked levels shown) → **game** (HUD: timer, package
icon, stars) → **pause** (Resume / Restart / Quit) → **results** (time, stars, next).
**Settings:** sound on/off, brightness (5 steps). Progress and settings are saved on the
board and survive power-off.

### Look and sound

- **Original pixel art** (no copied sprites, names or levels), with a fixed 16-colour palette.
  Sprites are written as small text-art grids in source files and converted by the
  same tool as the levels.
- **Sound** comes from a passive buzzer: short effects (flip, grab, drop, fail, menu click,
  delivery jingle, star chime) from a sequencer that never blocks. There's no background music.

## 3. Goals, non-goals, anti-goals

**Goals**
1. Gravity Courier fully playable on the ESP32 + ST7789 + buttons + buzzer, all 12 levels.
2. **Smooth:** a steady **30 fps** on the device, with game logic on a fixed **60 Hz** tick that
   doesn't depend on frame rate.
3. **The same game code runs on the laptop.** The laptop build plays scripted inputs
   and writes **PNG screenshots and GIF replays**, which are used for tests and to show
   progress on the owner's phone. They're sent straight to the phone from the Claude session,
   so this doesn't depend on GitHub. Generated output goes in a git-ignored `host/out/`. Only one
   small showcase GIF for the README is committed, in `docs/media/`.
4. **Every shipped level is proven completable** by an automated host test.
5. Builds cleanly with ESP-IDF 5.4.4, with host tests and firmware build in CI, matching
   sub3.
6. Beginner-friendly docs: README, wiring and flashing guide, level-design guide,
   and a **VERIFY_ON_HARDWARE** checklist.

**Non-goals (this round)**
- No Wi-Fi, BLE or online features.
- No interactive laptop window (an SDL build can be added later at home), no level editor
  on the device, and no background music.
- No battery or charging circuit. The console is powered over USB.
- No SD card or downloadable levels.

**Anti-goals (a failure even if it technically works)**
- Copying an existing game's name, art, characters or levels.
- Visible flicker, a frame rate that changes with what's on screen, or tearing that's
  bad enough to bother you. (A faint tear line while scrolling may be unavoidable on modules
  without a TE pin; see section 6, "Tearing".)
- Code that only works on the laptop, or **any claim that something was verified on hardware
  when it wasn't.**
- Unreadable "clever" code. The owner must be able to debug it at the bench.

## 4. Constraints

- **ESP-IDF 5.4.4** (owner's Windows install at `D:\Installers\Espressif`; CI uses
  `espressif/esp-idf-ci-action` v5.4.4). Target `esp32`.
- **ESP32 DevKit V1** (ESP32-WROOM-32, 4 MB flash, **no PSRAM**, about 300 KB usable internal RAM).
- **ST7789 240×240 modules (1.3"/1.54")** vary: **many have no CS pin and need SPI mode 3**,
  most need **colour inversion on**, and some need an **x/y offset**. All of these must be
  settings in `menuconfig`, not hard-coded.
- **Same repo layout and style as sub3:** pure-C logic in `components/<name>_core` with no
  ESP-IDF headers; `main/` holds only platform code; host tests in `tests/` with
  `Makefile` + `test_util.h` (the same `CHECK`/`CHECK_INT` style); C11; `-Wall -Wextra
  -Werror`; files under 800 lines; functions under about 50 lines.
- Host tests and the laptop renderer build with gcc + make (WSL Ubuntu 24.04 locally,
  ubuntu-24.04 in CI). No dependencies beyond libc. Any third-party code (for example a GIF
  encoder) is vendored as a single file with its licence.
- MIT licence, like the earlier projects.

## 5. Approaches considered

1. **⭐ Chosen: ESP-IDF + our own engine, strip rendering, Espressif's `esp_lcd` ST7789
   driver.** The renderer draws a horizontal **strip** (for example 24 lines) into one of two
   small DMA buffers while the previous strip is being sent over SPI. It's low on RAM
   (about 23 KB), keeps the CPU and SPI busy at the same time, and is the standard technique.
   (On its own it does **not** prevent tearing; see "Tearing" in section 6.)
   Using the official `esp_lcd` panel driver (setup, DMA transfer) instead of a hand-written
   one cuts the biggest risk on hardware we can't test.
2. **Full 115 KB framebuffer.** Simpler drawing code, but it takes a third of usable RAM,
   tears unless it's double-buffered (which needs 230 KB, too much without PSRAM), and doesn't
   let drawing and sending overlap.
3. **Arduino + TFT_eSPI.** Quickest to get a first picture, but it breaks from the ESP-IDF series, is
   harder to test on the host, and is less impressive.

Option 1 was chosen by the builder. The owner handed over the technical choices ("you
pick") and was told about all three.

## 6. Architecture (decided parts)

```
components/courier_core/      pure C, builds on ESP32 and laptop, fully unit-tested
   fixed-point physics (integers, 1/16 px), collision vs tile map
   entities: robot, package, platforms, lasers, conveyors, checkpoints, crate, hatch
   game state machine: boot, title, level select, play, pause, results, settings
   input: per-tick button bitmask + debounce/edge detection
   sound: game emits sound events -> tone sequencer -> "set tone(freq, ms)" callbacks
   render: render_strip(y0, height, uint16_t *rgb565_out)   <- shared by both platforms
   save data: versioned struct + CRC, storage via callbacks
components/courier_assets/    generated C from levels/*.txt and sprites/*.txt (committed)
main/                         ESP32 platform only
   display.c   esp_lcd SPI + ST7789, two DMA strip buffers, backlight PWM (LEDC)
   buttons.c   GPIO pull-ups, sampled each tick
   buzzer.c    LEDC PWM tones
   storage.c   NVS
   main.c      fixed-timestep loop task, frame pacing, perf log over UART
host/                         laptop platform: scripted inputs -> PNG/GIF + frame hashes
tools/                        Python: level/sprite compiler + validator
levels/  sprites/             source text files (the owner edits these)
tests/                        host unit tests (sub3 style)
```

- **Integer fixed-point physics** (not float) so the laptop and the ESP32 produce **exactly the
  same** results. That's what lets laptop tests and replays stand in for the device.
- **One renderer for both platforms.** The only difference is where the strips go: SPI
  DMA on the ESP32, a PNG/GIF frame buffer on the laptop.
- **Generated asset files are committed**, and CI fails if they're stale.

### Proposed wiring (all pins also set in `menuconfig`)

| Part | Pin | ESP32 GPIO |
|---|---|---|
| ST7789 | SCL / SCK | 18 |
| | SDA / MOSI | 23 |
| | RES | 17 |
| | DC | 16 |
| | CS (if the module has it) | 5 |
| | BLK (backlight) | 4 |
| | TE (only if the module has it; optional) | 19 |
| | VCC / GND | 3V3 / GND |
| Buttons (other leg to GND, internal pull-ups) | Up / Down / Left / Right | 32 / 33 / 25 / 26 |
| | A / B / START | 27 / 14 / 13 |
| Passive buzzer | + | 22 (piezo: through 100 Ω; magnetic type: through an NPN transistor) |

These pins avoid strapping pins (0, 2, 12, 15), flash pins (6 to 11) and input-only pins (34 to 39).

### Performance budget

- SPI at **40 MHz** by default (safe for unknown modules), 80 MHz selectable. A full frame
  is 921,600 bits, about **23 ms at 40 MHz**, so about 40 fps is the transfer ceiling and 30 fps fits
  with DMA overlap.
- Two strip buffers of 240×24×2 B = **11.5 KB each**, from DMA-capable internal RAM.
### Tearing *(builder call, owner can veto)*

The ST7789 refreshes its own glass at about 60 Hz (16.7 ms) whatever we send. A frame takes
about 23 ms to send at 40 MHz, so while the world scrolls the panel's refresh can overtake our
writes and show a faint diagonal tear line. Fixing it properly needs the panel's **TE
(tearing-effect) pin**, which most cheap 240×240 modules don't break out.

- **Plan:** use the common, cheap module (no TE). Support TE as an **optional** menuconfig
  setting: if a TE GPIO is set, frames start on the TE signal. Frame rate, panel refresh
  rate (FRCTRL2) and SPI speed are all settings so they can be tuned at the bench. The
  checklist tells the owner to **try 80 MHz first**, because a faster transfer makes any tear
  smaller and less often.
- **What we promise:** no flicker and a steady frame rate. Tearing is kept as small as possible and
  judged at the bench; it's not guaranteed to be zero without TE.

### Strip timing

- Drawing one strip must take less time than sending one. The device logs frame time,
  draw time and SPI wait over UART so this can be confirmed at the bench.

## 7. How it's proven without hardware

- **Host unit tests:** physics and collision, flip rules, conveyors, platforms, lasers,
  packages, stars and par time, menu state machine, debounce, save data (CRC, version
  upgrade, corrupt data → defaults), sound sequencer, level validator.
- **Rendering tests:** strip rendering at several strip heights gives **byte-for-byte the same
  frame** as a full-frame render, which catches strip-boundary bugs. Key scenes are compared against
  stored checksums (regenerated by a command when art changes on purpose).
- **Determinism:** the same inputs always give the same frame hashes.
- **Level completability:** every shipped level has an automated proof that it can be
  completed (a recorded solution input replayed by a test, or a solver). The builder
  chooses which.
- **Firmware build** must succeed locally and in CI. A GIF of each level's solution replay is
  produced as a preview.
- **VERIFY_ON_HARDWARE.md** lists what only the bench can confirm: colour inversion and
  offsets, SPI mode / CS, the real frame rate, button wiring and bounce, buzzer volume and
  type, backlight PWM, and power draw.

## 8. Left to the builder

Physics constants and "feel", the exact level layouts and art, the GIF encoder (written or
vendored), solver vs. recorded solutions, strip height, file split within the layout above,
and the wording of the docs.

## 9. Repo and delivery

- Local repo: `D:\Linux\project6\gravity-courier` (`main` branch). Proposed GitHub name:
  `esp32-gravity-courier`, created and pushed **only with the owner's OK**. If that can't
  happen remotely, it waits until they're home.
- Commit style: Conventional Commits, like the earlier repos.

## 10. Changed during build

- **Saws were dropped.** Spikes and timed laser gates cover the hazard role; a third hazard
  added art and rules without new puzzles.
- **Laptop player is a script replayer** (GIF and PNG output, `--trace` for designing
  solutions), not an interactive laptop game. The GIF uses the game's own 16-colour palette.
- **Platform files:** the button driver is `main/keypad.c` (the core already owns
  `buttons.h`); generated assets live in `components/courier_core/assets/`, so there's no
  separate assets component.
- **Checkpoints only save a safe moment** (robot standing; package carried or at rest off
  a belt), so a snapshot can't capture a fall or a doomed package and loop fails forever.
- **The screen uses SPI3 (VSPI)**, whose IO_MUX pins are the default 18/23/5, so 80 MHz is
  within the ESP32's spec on those pins. SPI mode is "Auto" (3 without CS, 0 with CS).
- **Extra NVS safety:** if the NVS partition is full or from another version it is erased at
  boot, so a damaged partition loses saves instead of stopping the game.
