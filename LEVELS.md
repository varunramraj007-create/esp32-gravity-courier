# Designing levels

Every level is a plain text file in `levels/`. You can edit them in Notepad.
Files are loaded in filename order, so `01_first.txt` comes before `02_next.txt`.

## File format

```
name: First Delivery
zone: 0                 # 0 Loading Dock, 1 Assembly Line, 2 Furnace
par: 25                 # par time in seconds (beat it for a star)
heavy: no               # yes = the package is heavy and slows you down
platform: 10,6 -> 10,2 w=3 period=180
laser: 20,1 len=12 vertical on=90 off=60 phase=0
---
##############################
#............................#
   ... exactly 14 rows ...
#S..P.......K.............H..#
##############################
```

- The header (above `---`) holds `key: value` lines. `#` starts a comment, but only in the header.
- The grid holds **exactly 14 rows**, all the same width, at most **256** columns. The game
  scrolls sideways; the screen shows 15 columns at a time.
- Coordinates are `x,y` in tiles, with `0,0` at the top-left.

### Tiles

| Char | Meaning |
|---|---|
| `.` | empty |
| `#` | wall (solid) |
| `^` | spikes (touching them is a fail) |
| `<` `>` | conveyor belt, pushes the robot left / right (solid) |
| `S` | robot start (exactly one) |
| `P` | package (exactly one) |
| `H` | delivery hatch (exactly one) |
| `C` | hidden crate (exactly one), worth a star |
| `K` | checkpoint (up to 8) |

The top and bottom edges are **open**. If a column has no wall at row 0 or row 13, the robot
(or the package) can fall out of the factory, which counts as a fail. The left and right edges
act as walls.

### Moving parts

- `platform: X,Y -> X2,Y2 w=W period=T`: a platform `W` tiles wide that slides from `X,Y`
  to `X2,Y2` and back every `T` ticks (60 ticks = 1 second). Up to 8 per level.
- `laser: X,Y len=N vertical|horizontal on=A off=B phase=P`: a laser beam `N` tiles long
  that's on for `A` ticks, then off for `B` ticks. `phase` shifts the timing so several
  lasers can take turns. It blinks just before switching on. Up to 8 per level.

## Building your level into the game

```
python3 tools/levelc.py levels/ components/courier_core/assets/levels_gen.c
```

The tool checks your file and tells you the file, the line and what's wrong if something
doesn't fit the rules above. CI runs it with `--check` to make sure the generated file is
up to date.

## Proving your level can be finished

Every level ships with a **solution**: a button script in `levels/solutions/NN.txt` (the
number is the level's position, `01` for the first file). The tests replay each one and fail
if the level can't be delivered, so a level can never be impossible by accident.

```
# Example (not a real solution)
20 R      # hold Right for 20 ticks (60 ticks = 1 second)
4 RB      # Right + B together: grab the package
6 -       # let go of everything (stop)
4 A       # flip
45 -      # wait while the robot falls
```

Each line is `ticks buttons`, where buttons are any of `U D L R A B S` (S = START) or `-` for
none. `#` starts a comment. The game starts straight in the level.

Try your script with the laptop player (Ubuntu or WSL):

```
make -C host
cd host
./courier --level 3 --script ../levels/solutions/03.txt --trace --gif out/03.gif
```

`--trace` prints the robot's position, tile, gravity, package state, checkpoint and crate
after every script line, which makes it easy to see where a run goes wrong. The exit code
is 0 when the package is delivered. Then run `make -C tests`: it lists the stars each
solution earns.

Tips from building the 12 levels:

- **Stop before you flip.** A only works while standing, and after you let go of a direction
  the robot keeps walking for about 3 ticks (button debounce), so use `6 -` then `4 A`.
  A flip across a full room takes about 41 ticks; wait `45 -`.
- **Keep platform paths clear.** A platform moving into the robot from the side isn't
  pushed away specially: the robot is stuck until the platform moves on. Design paths so
  the robot can't stand in them except to ride.
- **Mid-air crates are fine.** The crate is collected the moment the robot overlaps it,
  even while falling, so a crate in the middle of a shaft rewards a well-timed flip.
- **Lasers follow the level clock:** a laser is on when `(ticks + phase) % (on + off) < on`,
  counting from 0 when the level starts. Leave windows of at least 30 ticks.
- **Checkpoints only save a safe moment:** the flag activates while the robot is standing
  and the package is carried or resting off a belt. Touching it mid-fall, or while a loose
  package rides a belt, does nothing until that's true, so a retry can't start already lost.
- `make -C host previews` writes a GIF of every solution into `host/out/`.
