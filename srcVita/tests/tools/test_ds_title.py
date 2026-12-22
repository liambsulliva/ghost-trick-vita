import os
import struct
import unittest
from unittest import mock

import ds_set
import ds_sprites
import ds_title

DS_ROM = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "extracted", "ds_rom", "game.nds")
BLACK = bytes((0, 0, 0, 255))
RED = bytes((255, 0, 0, 255))
PALETTE = struct.pack("<256H", 0, 0x1f, *([0] * 254))
TILES = bytes(64) + bytes((1,)) + bytes(63)


def logo_map(entries):
    return struct.pack("<%dH" % ds_title.MAP_ENTRIES, *entries, *([0] * (ds_title.MAP_ENTRIES - len(entries))))


def pixel(pixels, x, y):
    at = (y * ds_title.SCREEN_WIDTH + x) * 4
    return pixels[at:at + 4]


class FakeRecord:
    def __init__(self):
        self.stored = {}

    def key_for(self, *parts):
        return repr(parts)

    def read_if_current(self, path, key):
        return self.stored.get((path, key))

    def store(self, path, key, data):
        self.stored[(path, key)] = data


BODY = (2, 2, RED + bytes(4) + bytes(4) + RED, 0, 0)


class FakeSprites:
    def __init__(self, logo_tiles=TILES):
        self.entries = {(0, 1): PALETTE, (2, 1): logo_tiles, (2, 2): logo_map([1])}

    def entry(self, block, index, language=1):
        return self.entries[(block, index)]


class LogoTests(unittest.TestCase):
    def test_the_logo_places_eight_bit_tiles_and_honors_both_flips(self):
        pixels = ds_title.logo_pixels(PALETTE, TILES, logo_map([1, 1 | ds_title.FLIP_ACROSS, 1 | ds_title.FLIP_DOWN]))
        self.assertEqual(len(pixels), 256 * 192 * 4)
        self.assertEqual([pixel(pixels, *at) for at in ((0, 0), (15, 0), (16, 7))], [RED] * 3)
        self.assertEqual(sum(pixels[at:at + 4] == RED for at in range(0, len(pixels), 4)), 3)

    def test_a_short_map_and_a_tile_past_the_end_are_refused(self):
        with self.assertRaises(ds_title.TitleRefused):
            ds_title.logo_pixels(PALETTE, TILES, bytes(8))
        with self.assertRaises(ds_title.TitleRefused):
            ds_title.logo_pixels(PALETTE, TILES, logo_map([2]))


class BakeTests(unittest.TestCase):
    def bake(self, frame, sprites=None, body=BODY):
        resolved = []
        with mock.patch.object(ds_sprites, "resolve", lambda _arm9, resource, _language: resolved.append(resource)), \
                mock.patch.object(ds_sprites, "resource_parts", lambda *_: (b"body" if resolved[-1] == ds_title.BODY_RESOURCE else b"room",)), \
                mock.patch.object(ds_sprites, "frames_of_parts", lambda part: [body if part == b"body" else frame]):
            paths, sizes = ds_title.bake(b"", sprites or FakeSprites(), 1, FakeRecord())
        return paths, sizes, resolved

    def test_both_junkyards_and_the_logo_are_baked_as_whole_screens(self):
        paths, sizes, resolved = self.bake((256, 192, bytes(256 * 192 * 4), -128, -96))
        self.assertEqual(paths, ["textures/capcom_logo.gtex", "textures/title_junkyard.gtex", "textures/title_junkyard_ghost.gtex"])
        self.assertEqual(set(sizes.values()), {(256, 192)})
        self.assertEqual(resolved, [0x69, 0xfb, 0x6a])

    def test_clear_pixels_turn_black(self):
        with mock.patch.object(ds_sprites, "frames_of_parts", lambda *_: [(256, 192, RED + bytes(256 * 192 * 4 - 4), 0, 0)]):
            pixels = ds_title.junkyard_pixels(b"")
        self.assertEqual(pixels[:8], RED + BLACK)

    def test_the_body_lies_in_the_living_junkyard_and_its_clear_pixels_show_the_room(self):
        with mock.patch.object(ds_sprites, "frames_of_parts", lambda *_: [BODY]):
            pixels = ds_title.add_body(BLACK * (256 * 192), b"")
        left, top = ds_title.BODY_LEFT, ds_title.BODY_TOP
        self.assertEqual([pixel(pixels, left, top), pixel(pixels, left + 1, top), pixel(pixels, left + 1, top + 1)], [RED, BLACK, RED])
        self.assertEqual(sum(pixels[at:at + 4] == RED for at in range(0, len(pixels), 4)), 2)

    def test_a_body_that_leaves_the_picture_is_refused(self):
        whole = (256, 192, bytes(256 * 192 * 4), 0, 0)
        self.assertEqual(self.bake(whole, body=(200, 8, bytes(200 * 8 * 4), 0, 0))[0], ["textures/capcom_logo.gtex", "textures/title_junkyard_ghost.gtex"])

    def test_a_picture_that_does_not_fit_is_left_out_and_the_rest_stay(self):
        self.assertEqual(self.bake((8, 8, bytes(256), 0, 0))[0], ["textures/capcom_logo.gtex"])
        whole = (256, 192, bytes(256 * 192 * 4), 0, 0)
        self.assertEqual(self.bake(whole, FakeSprites(bytes(64)))[0], ["textures/title_junkyard.gtex", "textures/title_junkyard_ghost.gtex"])


@unittest.skipUnless(os.path.exists(DS_ROM), "needs the DS ROM")
class CartridgeTests(unittest.TestCase):
    def test_the_body_covers_the_ghost_that_takes_its_place(self):
        import chapter_assets
        import ds_rom
        sprites = ds_set.Cartridge(DS_ROM).sprites
        with ds_rom.DsRom(DS_ROM) as rom:
            arm9 = chapter_assets.read_arm9(rom)
        pictures = {name: draw(*parts()) for name, (draw, parts) in ds_title.picture_sources(arm9, sprites, 1).items()}
        empty = ds_title.junkyard_pixels(*ds_sprites.resource_parts(sprites, ds_sprites.resolve(arm9, 0x69, 1), 1))
        ghost = pictures["title_junkyard_ghost"]
        spots = range(0, len(empty), 4)
        body = {at for at in spots if pictures["title_junkyard"][at:at + 4] != empty[at:at + 4]}
        glow = {at for at in spots if ghost[at + 2] > 120 and ghost[at + 2] > ghost[at]}
        self.assertGreater(len(body & glow) / len(body | glow), 0.8)


class SetWiringTests(unittest.TestCase):
    def test_the_ds_set_lists_the_title_pictures(self):
        cartridge = mock.Mock()
        baked = {"talk_files": {}, "texture_paths": [], "texture_sizes": {}, "narration_lines": [], "talk_textures": {}}
        with mock.patch.object(ds_set.ds_set_text, "bake_text", return_value=baked), \
                mock.patch.object(ds_set.ds_ui, "bake", return_value=([], {})), \
                mock.patch.object(ds_set.ds_balloons, "bake", return_value=([], [], {})), \
                mock.patch.object(ds_set.ds_phone_book, "bake", return_value=({}, [], {})), \
                mock.patch.object(ds_set.ds_title, "bake", return_value=(["textures/title_junkyard.gtex"], {"title_junkyard": (256, 192)})) as title:
            art = ds_set.bake_text_and_menus({"texture_paths": [], "texture_sizes": {}, "animation_texts": {}}, {"scripts": {"language": "fr"}}, {}, b"arm9", cartridge, "rom", "record", "work")
        title.assert_called_once_with(b"arm9", cartridge.sprites, ds_set.ds_textures.LANGUAGE_NUMBERS["fr"], "record")
        self.assertIn("textures/title_junkyard.gtex", art["texture_paths"])
        self.assertEqual(art["texture_sizes"]["title_junkyard"], (256, 192))


if __name__ == "__main__":
    unittest.main()
