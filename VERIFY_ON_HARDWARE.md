# Verify on hardware

Everything that can be tested without a board already is (577 host checks, 12 level
replays, a clean firmware build). These are the things only the real parts can show. Tick
them off at the bench and note the values that worked.

## Screen

- [ ] Boot animation shows: the logo drops in, then "GRAVITY COURIER" types out.
- [ ] **Colours** are right (title text cyan and yellow on dark navy). If they're inverted, flip
      *Invert colours*. Value that worked: ______
- [ ] **No offset:** the HUD bar is flush at the top and the floor at the bottom, with no noise
      stripe. X/Y offset that worked: ______
- [ ] **CS / SPI mode:** module has CS? yes / no. CS pin = ______, SPI mode = ______
- [ ] **80 MHz** (default pins 18/23/5 only): set the SPI clock to 80 MHz. Is the picture still clean? yes / no
- [ ] **Frame rate** from the monitor log (`fps … frame … draw … spi wait … stack free …`):
      at 40 MHz ______ fps, at 80 MHz ______ fps. Target is 30. Stack free: ______ bytes.
- [ ] **Tearing** while the robot walks and the level scrolls: none / faint / obvious.
      Panel refresh value tried: ______
- [ ] TE pin (only if the module has one) wired and set: tearing gone? yes / no

## Buttons

- [ ] Up, Down, Left and Right move the menu cursor and level grid.
- [ ] Left / Right walk, **A** flips gravity (only when standing), **B** grabs and drops.
- [ ] **START** pauses; Resume / Restart / Quit work.
- [ ] One press = one action: no double moves in menus (debounce works).
- [ ] Holding A from the results screen into the next level does **not** flip at the start.

## Sound

- [ ] Buzzer type: piezo / passive module / coil + transistor
- [ ] Flip, grab, drop, fail, menu click, delivery jingle and star chime are audible and
      different from each other.
- [ ] Volume is comfortable (if it's too loud, a bigger series resistor helps: 220–470 Ω).
- [ ] Settings → Sound off silences everything; on brings it back.

## Brightness and save

- [ ] Settings → Brightness: 5 visibly different steps, none fully dark.
- [ ] Finish level 1, then **unplug the board**, plug it back in: stars and unlocked level 2
      are still there.
- [ ] Sound and brightness settings also survive a power cycle.
- [ ] After `idf.py erase-flash` and reflashing, the game starts clean with no crash
      (the log says `no save yet: using defaults`).

## Play

- [ ] Play level 1 to the end and get 3 stars (deliver, under par, crate found).
- [ ] Fail on purpose on level 3: touch the checkpoint flag, then walk into spikes. The
      robot restarts at the flag and the timer keeps running.
- [ ] A moving platform (level 7) carries the robot smoothly.

## Power

- [ ] Current draw from USB (USB meter): menus ______ mA, playing ______ mA,
      brightness lowest ______ mA. Expect roughly 100–160 mA.
- [ ] Runs for 10 minutes without a reset or watchdog message in the log.
