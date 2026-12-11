"""Tests for levelc.py (run: python3 -m unittest discover -s tools)."""
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(__file__))
import levelc  # noqa: E402

GRID = [
    "##########",
    "#........#",
    "#........#",
    "#........#",
    "#........#",
    "#.....C..#",
    "#........#",
    "#........#",
    "#........#",
    "#...K....#",
    "#........#",
    "#........#",
    "#S.P..^.H#",
    "###<>#####",
]


def make(header=None, grid=None):
    if header is None:
        header = ["name: Test Level", "zone: 0", "par: 25", "heavy: no"]
    if grid is None:
        grid = GRID
    return "\n".join(header + ["---"] + grid) + "\n"


class ParseTests(unittest.TestCase):
    def test_minimal_level(self):
        lv = levelc.parse_level(make(), "t.txt")
        self.assertEqual(lv["name"], "Test Level")
        self.assertEqual(lv["width"], 10)
        self.assertEqual(lv["start"], (1, 12))
        self.assertEqual(lv["package"], (3, 12))
        self.assertEqual(lv["hatch"], (8, 12))
        self.assertEqual(lv["crate"], (6, 5))
        self.assertEqual(lv["checkpoints"], [(4, 9)])
        self.assertEqual(lv["par_ticks"], 1500)
        self.assertFalse(lv["heavy"])
        self.assertEqual(lv["tiles"][13 * 10 + 3], levelc.TILE_CONV_L)
        self.assertEqual(lv["tiles"][12 * 10 + 6], levelc.TILE_SPIKE)
        self.assertEqual(lv["tiles"][12 * 10 + 1], levelc.TILE_EMPTY)

    def test_comments_in_header(self):
        hdr = ["name: A  # the name", "zone: 1", "par: 10 # seconds", "heavy: yes"]
        lv = levelc.parse_level(make(hdr), "t.txt")
        self.assertEqual(lv["name"], "A")
        self.assertEqual(lv["par_ticks"], 600)
        self.assertTrue(lv["heavy"])

    def test_platform_and_laser(self):
        hdr = ["name: A", "zone: 0", "par: 10",
               "platform: 2,6 -> 5,6 w=2 period=180",
               "laser: 7,1 len=10 vertical on=90 off=60 phase=30",
               "laser: 1,4 len=3 horizontal on=30 off=30 phase=0"]
        lv = levelc.parse_level(make(hdr), "t.txt")
        self.assertEqual(lv["platforms"], [((2, 6), (5, 6), 2, 180)])
        self.assertEqual(lv["lasers"][0], ((7, 1), 10, True, 90, 60, 30))
        self.assertEqual(lv["lasers"][1], ((1, 4), 3, False, 30, 30, 0))


class ErrorTests(unittest.TestCase):
    def assertLevelError(self, text, keyword):
        with self.assertRaises(levelc.LevelError) as ctx:
            levelc.parse_level(text, "bad.txt")
        self.assertIn(keyword, str(ctx.exception))
        self.assertIn("bad.txt", str(ctx.exception))

    def test_row_count(self):
        self.assertLevelError(make(grid=GRID[:13]), "14 rows")

    def test_uneven_width(self):
        grid = list(GRID)
        grid[3] = grid[3] + "."
        self.assertLevelError(make(grid=grid), "width")

    def test_too_wide(self):
        grid = [row + "." * 250 for row in GRID]
        self.assertLevelError(make(grid=grid), "width")

    def test_two_starts(self):
        grid = list(GRID)
        grid[1] = "#S.......#"
        self.assertLevelError(make(grid=grid), "exactly one S")

    def test_missing_package(self):
        grid = list(GRID)
        grid[12] = "#S....^.H#"
        self.assertLevelError(make(grid=grid), "exactly one P")

    def test_unknown_char(self):
        grid = list(GRID)
        grid[2] = "#..x.....#"
        self.assertLevelError(make(grid=grid), "unknown char")

    def test_too_many_platforms(self):
        hdr = ["name: A", "zone: 0", "par: 10"] + \
              ["platform: 1,1 -> 2,1 w=1 period=60"] * 9
        self.assertLevelError(make(hdr), "platforms")

    def test_platform_outside(self):
        hdr = ["name: A", "zone: 0", "par: 10", "platform: 1,1 -> 40,1 w=1 period=60"]
        self.assertLevelError(make(hdr), "outside")

    def test_laser_outside(self):
        hdr = ["name: A", "zone: 0", "par: 10",
               "laser: 1,10 len=9 vertical on=1 off=1 phase=0"]
        self.assertLevelError(make(hdr), "outside")

    def test_bad_zone(self):
        hdr = ["name: A", "zone: 3", "par: 10"]
        self.assertLevelError(make(hdr), "zone")

    def test_missing_name(self):
        self.assertLevelError(make(["zone: 0", "par: 10"]), "name")

    def test_missing_par(self):
        self.assertLevelError(make(["name: A", "zone: 0"]), "par")


class GenerateTests(unittest.TestCase):
    def test_generate_count_and_name(self):
        lv = levelc.parse_level(make(), "t.txt")
        c = levelc.generate_c([lv])
        self.assertIn("GENERATED", c)
        self.assertIn("const int g_level_count = 1;", c)
        self.assertIn('"Test Level"', c)

    def test_deterministic(self):
        lv = levelc.parse_level(make(), "t.txt")
        self.assertEqual(levelc.generate_c([lv]), levelc.generate_c([lv]))

    def test_check_mode(self):
        with tempfile.TemporaryDirectory() as d:
            src = os.path.join(d, "levels")
            os.mkdir(src)
            with open(os.path.join(src, "01_a.txt"), "w") as f:
                f.write(make())
            out = os.path.join(d, "levels_gen.c")
            with open(out, "w") as f:
                f.write("stale\n")
            self.assertEqual(levelc.main([src, out, "--check"]), 1)
            self.assertEqual(levelc.main([src, out]), 0)
            self.assertEqual(levelc.main([src, out, "--check"]), 0)

    def test_main_reports_errors(self):
        with tempfile.TemporaryDirectory() as d:
            src = os.path.join(d, "levels")
            os.mkdir(src)
            with open(os.path.join(src, "01_a.txt"), "w") as f:
                f.write(make(grid=GRID[:5]))
            self.assertEqual(levelc.main([src, os.path.join(d, "o.c")]), 1)


if __name__ == "__main__":
    unittest.main()
