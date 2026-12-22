import struct
import unittest

import ds_ghost_looks
import ds_sprites
import script_assets


class PaletteBook:
    def __init__(self, colors):
        self.colors = colors

    def entry(self, block_number, index, language=1):
        assert block_number == ds_sprites.PALETTE_BLOCK
        return struct.pack("<H", 0x7c1f) + struct.pack("<H", self.colors[index]) * 15


def color(red, green, blue):
    return red | green << 5 | blue << 10


COLORS = {0x83: color(19, 22, 31), 0x84: color(3, 10, 16), 0x85: color(25, 2, 1), 0x86: color(8, 5, 31), 0x88: color(31, 31, 31)}


class DsGhostLooksTest(unittest.TestCase):
    def lines(self):
        soul_view = dict({"owner": "a", "classes": {"789c5740": [0.85, 0.12, 0.07, 1, 0, True]}}, **ds_ghost_looks.looks(PaletteBook(COLORS)))
        return {tuple(line.split()[:2]): line.split()[2:] for line in script_assets.soul_text(soul_view).splitlines()[1:]}

    def test_each_look_takes_the_color_of_its_palette(self):
        lines = self.lines()
        wanted = {"active": 0x83, "linked": 0x88, "dead": 0x86, "phone_view": 0x85}
        for name, palette in wanted.items():
            red, green, blue, alpha, paint, turns = [float(value) for value in lines[("object", name)]]
            self.assertEqual([round(value * 31) for value in (red, green, blue)], [COLORS[palette] >> shift & 31 for shift in (0, 5, 10)])
            self.assertEqual((alpha, paint, turns), (1, 1, 0), name)
        self.assertEqual([round(float(value) * 31) for value in lines[("class", "4080f0cd")][:3]], [3, 10, 16])
        self.assertEqual(lines[("class", "019fc802")], lines[("class", "4080f0cd")])

    def test_an_object_with_no_core_is_its_brightness_in_red_and_turns_with_the_ghost(self):
        self.assertEqual(self.lines()[("object", "coreless")], ["1", "0", "0", "1", "2", "1"])

    def test_the_looks_of_the_pc_are_gone(self):
        self.assertNotIn(("class", "789c5740"), self.lines())

    def test_a_human_is_orange_over_half_of_the_room(self):
        human = self.lines()[("class", "5a390072")]
        self.assertEqual([round(float(value) * 31) for value in human[:3]], [31, 20, 3])
        self.assertEqual(round(float(human[3]) * 32), 17)

    def test_a_palette_of_many_colors_is_refused(self):
        book = PaletteBook(COLORS)
        book.entry = lambda block_number, index: struct.pack("<4H", 0, 1, 2, 3)
        with self.assertRaises(ds_sprites.SpriteRefused):
            ds_ghost_looks.looks(book)


if __name__ == "__main__":
    unittest.main()
