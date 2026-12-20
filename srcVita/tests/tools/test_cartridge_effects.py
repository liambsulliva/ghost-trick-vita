import json
import os
import unittest
from unittest import mock

import numpy

import cartridge_effects
import ds_effect_movies
import ds_effects
import ds_textures
import test_ds_effect_movies as synthetic

GAME_DESCRIPTION = synthetic.GAME_DESCRIPTION
ROM_PATH = synthetic.ROM_PATH


def picture(width, height, rgb, ink):
    pixels = numpy.zeros((height, width, 4), dtype=numpy.float32)
    left, top, right, bottom = ink
    pixels[top:bottom, left:right] = list(rgb) + [1]
    return pixels


def one_shape_effect(frames=1):
    each = [synthetic.frame([synthetic.item(0, 2, 1, (1, 1, 0, 0, 128 + index, 96), (31, 31, 31), 100)]) for index in range(frames)]
    root = synthetic.sprite_with_scripts(0, each, [])
    return synthetic.effect(synthetic.movie([synthetic.shape(2, (0, 8, 0, 4), 1, synthetic.IDENTITY)], [root]), [synthetic.texture(8, 4, (255, 0, 0))])


class CartridgeEffectTests(unittest.TestCase):
    def test_the_crisp_picture_fills_the_ink_of_the_cartridges_picture(self):
        ds_picture = picture(8, 8, (1, 0, 0), (2, 1, 6, 5))
        placed = cartridge_effects.picture_in_place_of(ds_picture, picture(40, 30, (0, 0, 1), (10, 5, 30, 25)))
        self.assertEqual(placed.shape, (64, 64, 4))
        self.assertEqual(ds_effect_movies.ink_bounds(placed), (16, 8, 48, 40))
        self.assertEqual(tuple(placed[20, 30]), (0, 0, 1, 1))

    def test_only_a_named_bitmap_takes_a_crisp_picture(self):
        shown = {1: picture(8, 8, (1, 0, 0), (0, 0, 8, 8)), 3: picture(8, 8, (0, 1, 0), (0, 0, 8, 8))}
        enlarged = cartridge_effects.enlarged_pictures(shown, {"3": picture(9, 9, (0, 0, 1), (0, 0, 9, 9))})
        self.assertEqual(tuple(enlarged[1][32, 32]), (1, 0, 0, 1))
        self.assertEqual(tuple(enlarged[3][32, 32]), (0, 0, 1, 1))

    def test_the_movie_keeps_the_cartridges_places_and_timing(self):
        data = one_shape_effect(3)
        plain, _ = ds_effect_movies.bake_movie({"effect": "test"}, data, 1)
        with mock.patch.object(cartridge_effects, "encoded", lambda *given: b""):
            crisp, pages = cartridge_effects.bake_movie({"effect": "test"}, data, {}, 1, None)
        self.assertEqual(plain[0], crisp[0])
        self.assertEqual(len(pages), 1)
        for old, new in zip([line for line in plain if line.startswith("fxframe")], [line for line in crisp if line.startswith("fxframe")], strict=True):
            self.assertEqual(old.split()[2], new.split()[2])
            for before, after in zip(old.split()[3:], new.split()[3:], strict=True):
                self.assertLess(abs(float(before) - float(after)), 0.75)

    def test_edges_take_the_color_beside_them_and_stay_clear(self):
        page = numpy.zeros((8, 8, 4), dtype=numpy.uint8)
        page[4, 4] = (200, 100, 50, 255)
        spread = cartridge_effects.with_edge_colors(page)
        self.assertEqual(tuple(spread[4, 5]), (200, 100, 50, 0))
        self.assertEqual(tuple(spread[4, 4]), (200, 100, 50, 255))

    def test_a_video_fills_the_ds_screen_at_its_own_rate_and_loops(self):
        lines = cartridge_effects.video_lines("video_test", 12, 12, 2)
        self.assertEqual(lines[0], "fxmovie video_test 5 1 0 -1 2")
        pieces = [line for line in lines if line.startswith("fxpiece")]
        frames = [line for line in lines if line.startswith("fxframe")]
        self.assertEqual(len(frames), 12)
        self.assertEqual(pieces[0], "fxpiece 0 0 0 0.5 0.2 0 0 1 1")
        self.assertEqual(pieces[3], "fxpiece 0 0.5 0.2 1 0.4 0 0 1 1")
        self.assertEqual(pieces[10], "fxpiece 1 0 0 0.5 0.2 0 0 1 1")
        self.assertEqual(frames[11], "fxframe 11 1 -128 -96 128 -96 128 96 -128 96")

    def test_every_picture_an_effect_names_is_described(self):
        with open(GAME_DESCRIPTION) as source:
            art = json.load(source)["cartridge_effects"]
        self.assertEqual({name for named in art["effects"].values() for name in named.values()}, set(art["pictures"]))

    def test_without_a_cartridge_nothing_is_drawn_from_it(self):
        results, rows, text = cartridge_effects.bake({"cartridge_effects": {}, "cartridge_effect_ids": [6, 62]}, None, None, None, None, None)
        self.assertEqual((results, rows, text), ([], [], ""))

    @unittest.skipUnless(os.path.exists(ROM_PATH), "needs the cartridge dump")
    def test_every_named_bitmap_is_in_its_cartridge_movie(self):
        import chapter_assets
        import ds_rom

        with open(GAME_DESCRIPTION) as source:
            art = json.load(source)["cartridge_effects"]
        with ds_rom.DsRom(ROM_PATH) as rom:
            arm9 = chapter_assets.read_arm9(rom)
            pack = ds_effects.EffectPack(ds_textures.TexturePack(rom.read_file(ds_textures.PACK_PATH)).pack)
        for effect_id, named in art["effects"].items():
            data = pack.effect_bytes(chapter_assets.effect_kind_of(arm9, int(effect_id)), 1)
            start, end = ds_effects.item_offsets(data)[ds_effects.SCRIPT_ITEM]
            movie = ds_effect_movies.read_movie(data[start + ds_effects.ITEM_HEADER_SIZE:end])
            self.assertLessEqual({int(bitmap) for bitmap in named}, set(movie["bitmap_ids"]), effect_id)


if __name__ == "__main__":
    unittest.main()
