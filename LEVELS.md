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
