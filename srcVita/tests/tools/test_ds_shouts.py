import unittest

import ds_set_text
import ds_shouts
import ds_text
import ds_textures
import talk_assets
import test_ds_set_text

BLACK = (0, 0, 0, 255)
GREY = (98, 98, 98, 255)
RED = (246, 16, 16, 255)
CLEAR = (0, 0, 0, 0)
WIDTH, HEIGHT = ds_shouts.PICTURE_SIZE


def picture(columns):
    rgba = bytearray(bytes(CLEAR) * (WIDTH * HEIGHT))
    for (x, y), color in columns.items():
        rgba[(y * WIDTH + x) * 4:(y * WIDTH + x) * 4 + 4] = bytes(color)
    return bytes(rgba)


WORDS = {(100, 10): BLACK, (101, 11): GREY, (104, 10): BLACK, (105, 11): GREY, (110, 10): RED}


class FakeTextures:
    def __init__(self):
        self.asked = []

    def texture(self, index, language):
        self.asked.append((index, language))
        return WIDTH, HEIGHT, picture(WORDS)


def shout(value, letters, *before):
    items = list(before) + [("control", ds_shouts.PICTURE_CODE, (value,)), ("control", ds_text.DOUBLE_WIDTH_TOGGLE, ())] + [("char", 1)] * letters + [("control", ds_text.DOUBLE_WIDTH_TOGGLE, ())]
    return {"items": items, "pages": ds_text.pages_of_items(items)}


def rows_of(message, shouts):
    glyphs = ds_set_text.TalkGlyphs({1: 0, 2: 127, 3: 255}, True, None, shouts)
    return ds_set_text.talk_message_rows(test_ds_set_text.font(), glyphs, test_ds_set_text.windows(), "a", message), glyphs


class TextureTests(unittest.TestCase):
    def test_each_language_s_first_picture_is_the_same_texture(self):
        for language, first in ((1, 0x29), (2, 0x58), (3, 0x88), (4, 0xb8), (5, 0xe8)):
            self.assertEqual(ds_shouts.texture_of(first, language), 0x2e1)
            self.assertEqual(ds_shouts.texture_of(first + 3, language), 0x2e1 + 15)

    def test_the_shared_picture_takes_no_place_in_the_row(self):
        for language, shared in ((2, 0x78), (3, 0xa8), (4, 0xd8), (5, 0x108)):
            self.assertEqual(ds_shouts.texture_of(shared, language), 0x408)
            self.assertEqual(ds_shouts.texture_of(shared + 1, language), ds_shouts.texture_of(shared - 1, language) + 5)

    def test_a_value_before_the_first_picture_is_refused(self):
        with self.assertRaises(ds_textures.TextureRefused):
            ds_shouts.texture_of(0x28, 1)

    def test_every_value_the_messages_name_is_read_once_in_their_language(self):
        textures = FakeTextures()
        shouts = ds_shouts.read_shouts(textures, 2, [shout(0x59, 3), shout(0x58, 3), shout(0x59, 2)])
        self.assertEqual((sorted(shouts), textures.asked), ([0x58, 0x59], [(0x2e1, 2), (0x2e6, 2)]))


class PieceTests(unittest.TestCase):
    def setUp(self):
        self.pieces = ds_shouts.pieces_of_picture(WIDTH, HEIGHT, picture(WORDS))

    def test_letters_part_at_empty_columns_and_keep_their_place_ink_and_color(self):
        self.assertEqual([(piece["x"], piece["advance"], piece["tint"]) for piece in self.pieces], [(100, 4, 0), (104, 6, 0), (110, 1, 1)])
        self.assertEqual(self.pieces[0]["pixels"], ((0, 10, 255), (1, 11, 157)))
        self.assertEqual(self.pieces[2]["pixels"], ((0, 10, 239),))

    def test_the_row_counts_as_many_glyphs_as_the_hidden_letters(self):
        for letters in (1, 2, 3, 7):
            pieces = ds_shouts.as_many_as_letters(self.pieces, letters)
            self.assertEqual(len(pieces), letters)
            ink = {(piece["x"] + x, y) for piece in pieces for x, y, _ in piece["pixels"]}
            self.assertEqual(ink, set(WORDS))


class ShoutPageTests(unittest.TestCase):
    def setUp(self):
        self.shouts = ds_shouts.read_shouts(FakeTextures(), 1, [shout(0x29, 1)])

    def test_a_shout_draws_its_picture_where_the_ds_stands_it(self):
        for before, corner in (((), (0, 150)), ((("control", talk_assets.HEAD_CODE, (6,)),), (24, 6))):
            rows, glyphs = rows_of(shout(0x29, 5, *before), self.shouts)
            page, line = rows[1].split(), rows[2].split()
            self.assertEqual((page[6], page[-1]), ("1", str(talk_assets.TEXT_IS_A_PICTURE)))
            self.assertEqual(line[:4], [talk_assets.ALIGNED_CENTER, str(ds_set_text.screen_x_of(corner[0] + 100)), str(ds_set_text.screen_y_of(corner[1])), "5"])
            codes = [int(code) for code in line[4:]]
            self.assertEqual([code >> talk_assets.COLOR_SHIFT for code in codes], [0, 0, 1, 0, 0])
            cell = glyphs.cells()[codes[0]]
            self.assertEqual(max(cell["pixels"][3::4]), 255)

    def test_a_shout_with_no_picture_stops_the_bake(self):
        with self.assertRaises(ds_set_text.DsSetTextError):
            rows_of(shout(0x30, 5), self.shouts)
