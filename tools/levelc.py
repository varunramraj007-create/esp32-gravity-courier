#!/usr/bin/env python3
"""levelc.py - compile Gravity Courier level text files into C.

Usage:
    python3 tools/levelc.py levels/ components/courier_core/assets/levels_gen.c
    python3 tools/levelc.py levels/ components/courier_core/assets/levels_gen.c --check

File format (see LEVELS.md):
    name: First Delivery
    zone: 0                 # 0 Loading Dock, 1 Assembly Line, 2 Furnace
    par: 25                 # seconds
    heavy: no
    platform: 10,6 -> 10,2 w=3 period=180
    laser: 20,1 len=12 vertical on=90 off=60 phase=0
    ---
    <exactly 14 rows of tiles>

Only the Python standard library is used.
"""
import os
import re
import sys

LEVEL_H = 14
LEVEL_MAX_W = 256
MAX_PLATFORMS = 8
MAX_LASERS = 8
MAX_CHECKPOINTS = 8
TICKS_PER_SECOND = 60
MAX_PAR_SECONDS = 65535 // TICKS_PER_SECOND

TILE_EMPTY, TILE_WALL, TILE_SPIKE, TILE_CONV_L, TILE_CONV_R = range(5)
TILE_CHARS = {".": TILE_EMPTY, "#": TILE_WALL, "^": TILE_SPIKE,
              "<": TILE_CONV_L, ">": TILE_CONV_R}
MARKERS = {"S": "start", "P": "package", "H": "hatch", "C": "crate"}

PLATFORM_RE = re.compile(
    r"^(\d+),(\d+)\s*->\s*(\d+),(\d+)\s+w=(\d+)\s+period=(\d+)$")
LASER_RE = re.compile(
    r"^(\d+),(\d+)\s+len=(\d+)\s+(vertical|horizontal)"
    r"\s+on=(\d+)\s+off=(\d+)\s+phase=(\d+)$")


class LevelError(Exception):
    def __init__(self, filename, line, message):
        super().__init__(f"{filename}:{line}: {message}")


def _split(text, filename):
    lines = text.splitlines()
    for i, line in enumerate(lines):
        if line.strip() == "---":
            return lines[:i], lines[i + 1:], i + 2
    raise LevelError(filename, 1, "missing '---' line between header and tiles")


def _header(lines, filename):
    out = {"platforms": [], "lasers": []}
    for n, raw in enumerate(lines, start=1):
        line = raw.split("#", 1)[0].strip()
        if not line:
            continue
        if ":" not in line:
            raise LevelError(filename, n, f"expected 'key: value', got {raw!r}")
        key, value = (part.strip() for part in line.split(":", 1))
        if key == "platform":
            m = PLATFORM_RE.match(value)
            if not m:
                raise LevelError(filename, n, "bad platform, expected "
                                 "'x,y -> x,y w=N period=N'")
            v = [int(g) for g in m.groups()]
            out["platforms"].append(((v[0], v[1]), (v[2], v[3]), v[4], v[5], n))
        elif key == "laser":
            m = LASER_RE.match(value)
            if not m:
                raise LevelError(filename, n, "bad laser, expected 'x,y len=N "
                                 "vertical|horizontal on=N off=N phase=N'")
            g = m.groups()
            out["lasers"].append(((int(g[0]), int(g[1])), int(g[2]),
                                  g[3] == "vertical", int(g[4]), int(g[5]),
                                  int(g[6]), n))
        elif key in ("name", "zone", "par", "heavy"):
            out[key] = (value, n)
        else:
            raise LevelError(filename, n, f"unknown key {key!r}")
    return out


def _int_field(hdr, key, filename, lo, hi):
    if key not in hdr:
        raise LevelError(filename, 1, f"missing '{key}:' line")
    value, n = hdr[key]
    if not value.isdigit() or not lo <= int(value) <= hi:
        raise LevelError(filename, n, f"{key} must be a number from {lo} to {hi}")
    return int(value)


def _grid(rows, filename, first_line):
    rows = [r.rstrip() for r in rows if r.strip()]
    if len(rows) != LEVEL_H:
        raise LevelError(filename, first_line,
                         f"need exactly {LEVEL_H} rows of tiles, got {len(rows)}")
    width = len(rows[0])
    if not 1 <= width <= LEVEL_MAX_W:
        raise LevelError(filename, first_line,
                         f"width must be 1..{LEVEL_MAX_W} tiles, got {width}")
    tiles, marks, checkpoints = [], {k: [] for k in MARKERS}, []
    for y, row in enumerate(rows):
        if len(row) != width:
            raise LevelError(filename, first_line + y,
                             f"row width {len(row)} differs from first row width {width}")
        for x, ch in enumerate(row):
            if ch in TILE_CHARS:
                tiles.append(TILE_CHARS[ch])
                continue
            if ch in MARKERS:
                marks[ch].append((x, y))
            elif ch == "K":
                checkpoints.append((x, y))
            else:
                raise LevelError(filename, first_line + y,
                                 f"unknown char {ch!r} at column {x}")
            tiles.append(TILE_EMPTY)
    return width, tiles, marks, checkpoints


def _check_inside(filename, n, what, x, y, width):
    if not (0 <= x < width and 0 <= y < LEVEL_H):
        raise LevelError(filename, n, f"{what} at {x},{y} is outside the level")


def _validate_parts(hdr, width, checkpoints, filename):
    for what, items, limit in (("platforms", hdr["platforms"], MAX_PLATFORMS),
                               ("lasers", hdr["lasers"], MAX_LASERS),
                               ("checkpoints", checkpoints, MAX_CHECKPOINTS)):
        if len(items) > limit:
            raise LevelError(filename, 1, f"at most {limit} {what}, got {len(items)}")
    for a, b, w, period, n in hdr["platforms"]:
        if w < 1 or period < 2:
            raise LevelError(filename, n, "platform needs w>=1 and period>=2")
        for x, y in (a, (a[0] + w - 1, a[1]), b, (b[0] + w - 1, b[1])):
            _check_inside(filename, n, "platform", x, y, width)
    for at, length, vertical, on, off, phase, n in hdr["lasers"]:
        if length < 1 or on + off < 1:
            raise LevelError(filename, n, "laser needs len>=1 and on+off>=1")
        end = (at[0], at[1] + length - 1) if vertical else (at[0] + length - 1, at[1])
        for x, y in (at, end):
            _check_inside(filename, n, "laser", x, y, width)


def parse_level(text, filename):
    """Parse and validate one level file. Raises LevelError."""
    head, rows, first_line = _split(text, filename)
    hdr = _header(head, filename)
    if "name" not in hdr or not hdr["name"][0]:
        raise LevelError(filename, 1, "missing 'name:' line")
    zone = _int_field(hdr, "zone", filename, 0, 2)
    par = _int_field(hdr, "par", filename, 1, MAX_PAR_SECONDS)
    heavy = hdr.get("heavy", ("no", 0))[0].lower()
    if heavy not in ("yes", "no"):
        raise LevelError(filename, hdr["heavy"][1], "heavy must be yes or no")
    width, tiles, marks, checkpoints = _grid(rows, filename, first_line)
    for ch, positions in marks.items():
        if len(positions) != 1:
            raise LevelError(filename, first_line,
                             f"need exactly one {ch} ({MARKERS[ch]}), found {len(positions)}")
    _validate_parts(hdr, width, checkpoints, filename)
    return {
        "name": hdr["name"][0], "zone": zone, "width": width, "tiles": tiles,
        "start": marks["S"][0], "package": marks["P"][0], "hatch": marks["H"][0],
        "crate": marks["C"][0], "checkpoints": checkpoints,
        "heavy": heavy == "yes", "par_ticks": par * TICKS_PER_SECOND,
        "platforms": [p[:4] for p in hdr["platforms"]],
        "lasers": [laser[:6] for laser in hdr["lasers"]],
    }


def _c_string(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def _pos(p):
    return "{%d, %d}" % p


def _platform_c(p):
    return "{%s, %s, %d, %d}" % (_pos(p[0]), _pos(p[1]), p[2], p[3])


def _laser_c(laser):
    at, length, vertical, on, off, phase = laser
    return "{%s, %d, %d, %d, %d, %d}" % (_pos(at), length, int(vertical), on, off, phase)


def _level_c(i, lv):
    out = [f"/* {i:02d}: {lv['name']} */",
           f"static const uint8_t L{i}_tiles[{lv['width'] * LEVEL_H}] = {{"]
    t = lv["tiles"]
    for y in range(LEVEL_H):
        row = t[y * lv["width"]:(y + 1) * lv["width"]]
        out.append("    " + ",".join(str(v) for v in row) + ",")
    out.append("};")
    refs = {}
    for key, ctype, fmt in (("platforms", "platform_def_t", _platform_c),
                            ("lasers", "laser_def_t", _laser_c),
                            ("checkpoints", "tpos_t", _pos)):
        items = lv[key]
        if items:
            out.append(f"static const {ctype} L{i}_{key}[] = {{ " +
                       ", ".join(fmt(x) for x in items) + " };")
            refs[key] = f"L{i}_{key}"
        else:
            refs[key] = "0"
    out += [
        f"static const level_t L{i} = {{",
        f"    .name = {_c_string(lv['name'])}, .zone = {lv['zone']}, "
        f".width = {lv['width']}, .tiles = L{i}_tiles,",
        f"    .start = {_pos(lv['start'])}, .package = {_pos(lv['package'])}, "
        f".hatch = {_pos(lv['hatch'])}, .crate = {_pos(lv['crate'])},",
        f"    .heavy = {int(lv['heavy'])}, .par_ticks = {lv['par_ticks']},",
        f"    .n_platforms = {len(lv['platforms'])}, .platforms = {refs['platforms']},",
        f"    .n_lasers = {len(lv['lasers'])}, .lasers = {refs['lasers']},",
        f"    .n_checkpoints = {len(lv['checkpoints'])}, "
        f".checkpoints = {refs['checkpoints']},",
        "};", ""]
    return out


def generate_c(levels):
    """Return the C source for a list of parsed levels (deterministic)."""
    out = ["/* GENERATED by tools/levelc.py from levels/ - do not edit. */",
           '#include "levels.h"', ""]
    for i, lv in enumerate(levels):
        out += _level_c(i, lv)
    out.append("const level_t *const g_levels[] = {")
    out += [f"    &L{i}," for i in range(len(levels))]
    out += ["};", f"const int g_level_count = {len(levels)};", ""]
    return "\n".join(out)


def load_dir(src):
    names = sorted(n for n in os.listdir(src) if n.endswith(".txt"))
    levels = []
    for name in names:
        with open(os.path.join(src, name), encoding="utf-8") as f:
            levels.append(parse_level(f.read(), name))
    return levels


def main(argv):
    args = [a for a in argv if not a.startswith("--")]
    check = "--check" in argv
    if len(args) != 2:
        print(__doc__, file=sys.stderr)
        return 2
    src, out_path = args
    try:
        code = generate_c(load_dir(src))
    except LevelError as e:
        print(f"levelc: error: {e}", file=sys.stderr)
        return 1
    if check:
        try:
            with open(out_path, encoding="utf-8", newline="") as f:
                current = f.read()
        except FileNotFoundError:
            current = None
        if current != code:
            print(f"levelc: {out_path} is out of date; run levelc.py", file=sys.stderr)
            return 1
        return 0
    with open(out_path, "w", encoding="utf-8", newline="\n") as f:
        f.write(code)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
