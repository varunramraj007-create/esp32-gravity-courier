"""Tests for spritec.py (run: python3 -m unittest discover -s tools)."""
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(__file__))
import spritec  # noqa: E402

PALETTE = """\
. 000000 transparent
k 101010 outline
w ffffff white
r ff0000 red
"""


class PaletteTests(unittest.TestCase):
    def test_parse_palette(self):
        pal = spritec.parse_palette(PALETTE, "palette.txt")
        self.assertEqual(pal["chars"], {".": 0, "k": 1, "w": 2, "r": 3})
        self.assertEqual(pal["rgb565"][3], 0xF800)
        self.assertEqual(pal["rgb565"][2], 0xFFFF)

    def test_palette_needs_transparent_first(self):
        with self.assertRaises(spritec.SpriteError):
            spritec.parse_palette("k 101010 outline\n", "palette.txt")


class SpriteTests(unittest.TestCase):
    def setUp(self):
        self.pal = spritec.parse_palette(PALETTE, "palette.txt")

    def test_parse_two_sprites(self):
        text = "name: DOT\nkw\nr.\n---\nname: BAR\nrrr\n"
        sprites = spritec.parse_sprites(text, "s.txt", self.pal)
        self.assertEqual(sprites[0]["name"], "DOT")
        self.assertEqual((sprites[0]["w"], sprites[0]["h"]), (2, 2))
        self.assertEqual(sprites[0]["px"], [1, 2, 3, 0])
        self.assertEqual(sprites[1]["px"], [3, 3, 3])

    def test_unknown_char(self):
        with self.assertRaises(spritec.SpriteError) as ctx:
            spritec.parse_sprites("name: A\nkz\n", "s.txt", self.pal)
        self.assertIn("unknown", str(ctx.exception))

    def test_ragged_rows(self):
        with self.assertRaises(spritec.SpriteError) as ctx:
            spritec.parse_sprites("name: A\nkk\nk\n", "s.txt", self.pal)
        self.assertIn("width", str(ctx.exception))

    def test_bad_name(self):
        with self.assertRaises(spritec.SpriteError):
            spritec.parse_sprites("name: bad name\nk\n", "s.txt", self.pal)


class FontTests(unittest.TestCase):
    def test_parse_glyph(self):
        font = spritec.parse_font(
            "65: .###. #...# #...# ##### #...# #...# #...#\n", "font.txt")
        self.assertEqual(font[65][0], 0b01110)
        self.assertEqual(font[65][3], 0b11111)

    def test_bad_glyph(self):
        with self.assertRaises(spritec.SpriteError):
            spritec.parse_font("65: .###. #...#\n", "font.txt")


class GenerateTests(unittest.TestCase):
    def make_dir(self, d):
        src = os.path.join(d, "sprites")
        os.mkdir(src)
        with open(os.path.join(src, "palette.txt"), "w") as f:
            f.write(PALETTE)
        with open(os.path.join(src, "a.txt"), "w") as f:
            f.write("name: DOT\nkw\nr.\n")
        with open(os.path.join(src, "font.txt"), "w") as f:
            f.write("65: .###. #...# #...# ##### #...# #...# #...#\n")
        return src

    def test_check_mode(self):
        with tempfile.TemporaryDirectory() as d:
            src = self.make_dir(d)
            c, h = os.path.join(d, "s.c"), os.path.join(d, "s.h")
            self.assertEqual(spritec.main([src, c, h, "--check"]), 1)
            self.assertEqual(spritec.main([src, c, h]), 0)
            self.assertEqual(spritec.main([src, c, h, "--check"]), 0)
            with open(h) as f:
                header = f.read()
            self.assertIn("extern const sprite_t SPR_DOT;", header)
            with open(c) as f:
                self.assertIn("GENERATED", f.read())


if __name__ == "__main__":
    unittest.main()
