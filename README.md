# Gravity Courier: a pocket game console on an ESP32

![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)
![ESP32](https://img.shields.io/badge/board-ESP32%20DevKit%20V1-E7352C)
![ESP-IDF](https://img.shields.io/badge/ESP--IDF-v5.4-blue)
![Screen](https://img.shields.io/badge/screen-ST7789%20240%C3%97240-0A7E8C)
![Tests](https://img.shields.io/badge/host%20tests-577%20checks-brightgreen)
[![CI](https://github.com/varunramraj007-create/esp32-gravity-courier/actions/workflows/ci.yml/badge.svg)](https://github.com/varunramraj007-create/esp32-gravity-courier/actions/workflows/ci.yml)

![Gravity Courier, level 11 "Meltdown", played by its solution script](docs/media/gravity-courier.gif)

*Level 11, "Meltdown", played by its recorded solution. The GIF comes from the laptop
renderer, which runs the same code the ESP32 draws with.*

**You are a little delivery robot in a factory. You can't jump: A flips gravity.** Fall to
the ceiling, walk upside down, carry the package past spikes, conveyor belts, moving
platforms and laser gates, and drop it into the hatch. There are 12 levels in 3 zones,
with 3 stars per level for delivering, beating par time, and finding the hidden crate.

It's an original game written for this console: original rules, pixel art, levels and
sounds. It targets 60 Hz logic and 30 fps on a cheap 240×240 IPS screen, with 7 buttons
and a buzzer. Progress and settings are saved on the board.

> **Status:** builds without warnings on ESP-IDF 5.4.4 (with and without the optional TE
> pin). All 577 host-test checks and 28 Python tool tests pass, and **every level is proven
> finishable** with 3 stars by a recorded solution that CI replays. Not yet tried on a real
> board and screen: [VERIFY_ON_HARDWARE.md](VERIFY_ON_HARDWARE.md) lists what to check.

---

## Contents

1. [Parts and prices](#1-parts-and-prices)
2. [Wiring](#2-wiring)
3. [Quick start](#3-quick-start)
4. [How to play](#4-how-to-play)
5. [How it works](#5-how-it-works)
6. [Project layout](#6-project-layout)
7. [Try it on the laptop (no board)](#7-try-it-on-the-laptop-no-board)
8. [Tests and CI](#8-tests-and-ci)
9. [Limits](#9-limits)
10. [More guides](#10-more-guides)

---

## 1. Parts and prices

Typical Indian online prices (late 2026); they vary by seller.

| Part | Search for | Approx. price |
|---|---|---|
| ESP32 board | "ESP32 DevKit V1 38-pin" (ESP32-WROOM-32) | ₹350–500 |
| Screen | "1.3 inch 240×240 IPS ST7789 SPI" (1.54" 240×240 ST7789 also works) | ₹250–400 |
| 7 push buttons | "12×12 mm tactile switch with caps" | ₹50–100 |
| Passive buzzer | "passive buzzer" or a piezo disc (**passive**, not active) | ₹20–40 |
| 100 Ω resistor | for a bare piezo | ₹1–5 |
| Breadboard + jumpers | 830-point breadboard, male-male wires | ₹150–250 |

**Total:** about ₹800–1,300 from nothing, or ₹350–550 if you already have an ESP32 and
a breadboard. Power comes from the USB cable or a USB power bank.

**Buy a 240×240 screen.** 240×320 and 135×240 ST7789 screens are different sizes and
won't fit the game's screen. The cheap 7-pin version has **no CS pin**. That's fine:
set CS to `-1` in `menuconfig` (see [the hardware guide](HARDWARE_AND_RUN_GUIDE.md)).

## 2. Wiring

| Part | Pin | ESP32 GPIO |
|---|---|---|
| ST7789 | SCL / SCK | 18 |
| | SDA / MOSI | 23 |
| | RES | 17 |
| | DC | 16 |
| | CS (if your module has it) | 5 |
| | BLK (backlight) | 4 |
| | VCC / GND | 3V3 / GND |
| Buttons (other leg to GND) | Up / Down / Left / Right | 32 / 33 / 25 / 26 |
| | A / B / START | 27 / 14 / 13 |
| Passive buzzer | + | 22 (through 100 Ω for a piezo) |

Every pin can be changed in `idf.py menuconfig` → **Gravity Courier**. The buttons need no
resistors (the ESP32's internal pull-ups are used). There's a diagram in the
[hardware guide](HARDWARE_AND_RUN_GUIDE.md#wiring-diagram).

## 3. Quick start

Open the **ESP-IDF 5.4 PowerShell** shortcut from the desktop, then get the code:

```powershell
git clone https://github.com/varunramraj007-create/esp32-gravity-courier.git
```

```powershell
cd esp32-gravity-courier
```

```powershell
idf.py menuconfig
```

Under **Gravity Courier → Screen**, set CS to `-1` if your screen has no CS pin, then save
with `S` and quit with `Q`. With the board plugged in (check the COM port in Device
Manager):

```powershell
idf.py -p COM5 flash monitor
```

The boot animation plays, then the title screen. The monitor prints the frame rate every 5
seconds. Leave it with `Ctrl+]`. If the screen is white, black, the wrong colours or
shifted, see [troubleshooting](HARDWARE_AND_RUN_GUIDE.md#troubleshooting).

## 4. How to play

| Button | In game | In menus |
|---|---|---|
| Left / Right | walk | move |
| Up / Down | — | move |
| A | flip gravity (only while standing) | confirm |
| B | grab / drop the package | back |
| START | pause | confirm |

- **Deliver** the package by touching the hatch while carrying it.
- **Fail** by touching spikes or a laser, falling out of the factory, or losing the package.
  You restart at the last checkpoint flag. The timer keeps running.
- **Gravity is global:** a flip also drops any package lying loose to the new "down".
- **Heavy packages** slow you down while you carry them.
- **Stars:** ★ delivered, ★ under par time, ★ found the hidden crate in the same run.
  Each level unlocks when the one before it has at least one star.
- **Settings:** sound on/off, and brightness in 5 steps. Everything is saved to flash.

| Zone | Levels | Introduces |
|---|---|---|
| Loading Dock | 1–4 | flipping, spikes, checkpoints, heavy packages |
| Assembly Line | 5–8 | conveyor belts, moving platforms |
| Furnace | 9–12 | laser gates, then everything together |

## 5. How it works

```
 buttons ─► keypad.c ─► game_tick()  60 Hz ─► world, menus, sound ─► buzzer.c
                             │
                             ▼
                  render_strip(y, 24 lines) ─► DMA buffer A ─► SPI ─► ST7789
                  render_strip(next strip)  ─► DMA buffer B ─┘   (drawn while A sends)
```

- **A pure C core** (`components/courier_core`, no ESP-IDF headers) holds the physics,
  levels, menus, sound sequencer, save format and renderer. The same code builds on the
  laptop for tests and GIFs, so what CI checks is what the board runs.
- **No frame buffer.** A full 240×240 frame would need 115 KB. The renderer instead draws
  24-line strips into two 11.5 KB DMA buffers, drawing one while the other is sent over SPI.
- **Fixed-step logic.** The game always steps at 60 Hz with fixed-point maths, so it plays
  the same at any frame rate, and recorded button scripts replay exactly.
- **Levels and sprites are text files.** `tools/levelc.py` and `tools/spritec.py` turn
  them into C arrays at build time, and CI checks that the generated files are up to date.
- **Saves are checked.** The save has a magic number, a version and a CRC32. Blank, foreign or
  damaged flash loads as defaults instead of crashing.

## 6. Project layout

```
components/courier_core/   pure C game: world, physics, env, input, sound, save,
  include/ src/ assets/      game (menus), draw, render; generated levels + sprites
main/                      ESP32 layer: display (ST7789 DMA), keypad, buzzer,
                             storage (NVS), main loop, Kconfig.projbuild
levels/                    12 level files + solutions/ (button scripts that finish them)
sprites/                   palette, robot, items, tiles, font as text art
tools/                     levelc.py, spritec.py (+ their tests)
host/                      laptop player: replays scripts, writes GIF / PNG
tests/                     host unit tests, golden frame hashes
docs/                      design, plan, showcase GIF
```

## 7. Try it on the laptop (no board)

On Ubuntu or WSL:

```powershell
wsl make -C host
```

```powershell
wsl -e bash -c "cd host && ./courier --level 3 --script ../levels/solutions/03.txt --gif out/03.gif"
```

The laptop player replays a button script and writes an animated GIF. It isn't interactive.
`make -C host previews` writes a GIF for every level into `host/out/`. Other options:
`--png-every K` / `--png-at T` with `--out DIR` for still frames, `--trace` for the robot's
state after each script step, and `--hash` for a frame checksum.

## 8. Tests and CI

```powershell
wsl make -C tests
```

The command runs 12 test programs (577 checks) covering:
- the level loader and physics, including max-speed falls never passing through a 1-tile floor
- conveyors, platforms and lasers; input debounce and fresh-press logic
- the sound sequencer and save encoding (blank, foreign and bad-CRC data)
- drawing and clipping, and the menu state machine
- rendering: strip heights give identical frames, plus golden hashes
- the script parser, and **replays of all 12 solutions** with their stars

`python3 -m unittest discover -s tools` runs the tool tests.

GitHub Actions ([ci.yml](.github/workflows/ci.yml)) runs all of that, checks the generated
files are fresh, replays level 1 through the player, and builds the firmware with ESP-IDF
v5.4.4 (the `.bin` files are uploaded as an artifact).

## 9. Limits

- **Not yet run on hardware.** Colours, screen offsets, SPI speed, button feel and buzzer
  volume need a bench check ([VERIFY_ON_HARDWARE.md](VERIFY_ON_HARDWARE.md)).
- **Tearing:** without the screen's TE pin (most cheap modules don't have one), a faint
  diagonal tear can show while scrolling. 80 MHz SPI makes it smaller; TE is supported if
  your module has it.
- **No background music**, only sound effects (one passive buzzer plays one note at a time).
- The laptop player replays scripts. It isn't a playable laptop version.

## 10. More guides

- [HARDWARE_AND_RUN_GUIDE.md](HARDWARE_AND_RUN_GUIDE.md): wiring diagram, screen variants,
  flashing, troubleshooting.
- [VERIFY_ON_HARDWARE.md](VERIFY_ON_HARDWARE.md): the bench checklist.
- [LEVELS.md](LEVELS.md): design your own levels in Notepad and prove they can be finished.
- [CONTRIBUTING.md](CONTRIBUTING.md) and [docs/design.md](docs/design.md).

MIT licensed. See [LICENSE](LICENSE).
