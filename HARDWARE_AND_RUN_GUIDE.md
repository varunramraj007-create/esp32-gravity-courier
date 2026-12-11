# Hardware and run guide

Everything here can be changed in `idf.py menuconfig` → **Gravity Courier**, so you never
have to edit code for a different pin or screen module.

## Parts

See the [parts list in the README](README.md#1-parts-and-prices): an ESP32 DevKit V1, a
**240×240** ST7789 IPS screen, 7 tactile buttons, a **passive** buzzer, and a breadboard.

## Wiring

| Part | Pin | ESP32 GPIO | Notes |
|---|---|---|---|
| ST7789 | GND | GND | |
| | VCC | 3V3 | **not** 5V unless your module has a regulator and says 5V |
| | SCL / SCK | 18 | SPI clock |
| | SDA / MOSI | 23 | SPI data |
| | RES / RST | 17 | reset |
| | DC | 16 | data / command |
| | CS | 5 | only if the module has it, otherwise set CS to `-1` |
| | BLK / BL | 4 | backlight (brightness setting), or `-1` to leave it on |
| | TE | 19 | only if the module has it (rare), otherwise not connected |
| Buttons | Up / Down / Left / Right | 32 / 33 / 25 / 26 | other leg to GND |
| | A / B / START | 27 / 14 / 13 | other leg to GND |
| Buzzer | + | 22 | see below |
| | − | GND | |

The pins avoid strapping pins 0, 2, 12 and 15, flash pins 6 to 11, and input-only pins 34 to 39.

### Wiring diagram

```
            ESP32 DevKit V1                       ST7789 240x240
        ┌──────────────────────┐               ┌───────────────┐
        │ 3V3 ─────────────────┼───────────────┤ VCC           │
        │ GND ─────────────────┼───────────────┤ GND           │
        │ G18 ─────────────────┼───────────────┤ SCL           │
        │ G23 ─────────────────┼───────────────┤ SDA           │
        │ G17 ─────────────────┼───────────────┤ RES           │
        │ G16 ─────────────────┼───────────────┤ DC            │
        │ G5  ─────────────────┼───────────────┤ CS  (if any)  │
        │ G4  ─────────────────┼───────────────┤ BLK           │
        │                      │               └───────────────┘
        │ G32 ──[UP]────┐      │
        │ G33 ──[DOWN]──┤      │      buttons: one leg to the GPIO,
        │ G25 ──[LEFT]──┤      │      the other leg to GND.
        │ G26 ──[RIGHT]─┤      │      No resistors (internal pull-ups).
        │ G27 ──[A]─────┤      │
        │ G14 ──[B]─────┤      │
        │ G13 ──[START]─┤      │
        │ GND ──────────┘      │
        │                      │
        │ G22 ──[100 Ω]──(+ buzzer −)── GND
        └──────────────────────┘
```

### The buzzer

It must be a **passive** buzzer: the game plays notes at different pitches. An active
buzzer only beeps at one pitch, and will just click or whine.

- **Bare piezo disc or small passive piezo:** GPIO 22 → 100 Ω → buzzer + ; buzzer − → GND.
- **Passive buzzer module** (3 pins: VCC, I/O, GND): I/O → GPIO 22, VCC → 3V3, GND → GND.
  It has its own transistor, so no resistor is needed.
- **Magnetic (coil) passive buzzer:** it draws too much current for a GPIO. Drive it with an
  NPN transistor (BC547 or 2N2222): GPIO 22 → 1 kΩ → base; emitter → GND; buzzer between
  3V3 and the collector, with a diode (1N4148) across the buzzer.

## Screen module variants

| Your module | Set in menuconfig |
|---|---|
| **7 pins, no CS** (the common cheap one) | CS pin = `-1`. SPI mode "Auto" (the default) then uses mode 3 |
| 8 pins with CS | defaults are fine (CS 5, SPI mode Auto → mode 0) |
| colours look like a photo negative | turn **Invert colours** off (or on) |
| picture shifted, garbage stripe at one edge | set **X/Y offset**, try `0` and `80` |
| has a TE pin | wire it to GPIO 19 and set TE pin = `19` |

## Flashing

1. Install the **CP210x** or **CH340** USB driver if Windows doesn't show a COM port when
   the board is plugged in (Device Manager → Ports).
2. Open the **ESP-IDF 5.4 PowerShell** shortcut from the desktop.
3. Get the code and go into it:

```powershell
git clone https://github.com/varunramraj007-create/esp32-gravity-courier.git
```

```powershell
cd esp32-gravity-courier
```

4. Set your screen variant (optional; the defaults suit an 8-pin module):

```powershell
idf.py menuconfig
```

5. Build, flash and watch the log (replace COM5 with your port):

```powershell
idf.py -p COM5 flash monitor
```

If flashing stalls at `Connecting....`, hold the board's **BOOT** button until it starts
writing. Leave the monitor with `Ctrl+]`.

The log shows the screen settings once, then the frame rate every 5 seconds. It looks like
this (your numbers will differ). `spi wait` is time spent waiting for the bus: if it's
most of `frame`, a faster SPI clock is what raises the frame rate. `stack free` (bytes)
should stay above about 1000:

```
I (412) display: ST7789 ready: SPI 40 MHz mode 0, 24-line strips, TE off
I (5420) courier: fps 30  frame 24.8 ms  draw 6.1 ms  spi wait 17.9 ms  stack free 5100
```

## Troubleshooting

| You see | Try |
|---|---|
| **White screen**, backlight on | reset or DC wire wrong or loose. On a no-CS module, set CS to `-1` with SPI mode Auto (or force mode 3) |
| **Black screen** | check VCC/GND and BLK. Set BLK to `-1` and wire BLK to 3V3 to rule out the backlight |
| **Wrong colours** (blue sky is orange, etc.) | flip **Invert colours** |
| **Image shifted**, noise along one edge | set **X/Y offset** (0 or 80 on most 240×240 panels) |
| **Diagonal tear** while scrolling | set SPI clock to 80 MHz. If it's still visible, try panel refresh `0x0B` or `0x13`, or wire TE if your module has it |
| Garbled picture at 80 MHz | 80 MHz needs SCK/MOSI/CS on the default pins 18/23/5. Then shorten long jumpers, or go back to 40 MHz |
| A button does nothing / triggers by itself | check it goes to the right GPIO and **GND** (not 3V3). Test the switch's legs: 12 mm switches connect in pairs |
| Silent buzzer | it may be an active buzzer, or the sound setting is off. A coil buzzer needs the transistor circuit above |
| Board resets when the screen turns on | weak USB port or cable: use a powered hub or a different cable |
| Progress lost after power-off | the log says `save missing or damaged`. Send that log line in an issue |

To start over with fresh saves: `idf.py -p COM5 erase-flash`, then flash again.
