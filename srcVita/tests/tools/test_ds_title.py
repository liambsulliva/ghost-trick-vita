import os
import re
import struct
import unittest
from unittest import mock

import ds_rooms
import ds_set
import ds_sprites
import ds_title

DS_ROM = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "extracted", "ds_rom", "game.nds")
TITLE_HEADER = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "include", "title_menu.h")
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
    def test_the_logo_is_baked_as_a_whole_screen(self):
        self.assertEqual(ds_title.bake(FakeSprites(), FakeRecord()), (["textures/capcom_logo.gtex"], {"capcom_logo": (256, 192)}))

    def test_a_broken_logo_is_left_out(self):
        self.assertEqual(ds_title.bake(FakeSprites(bytes(64)), FakeRecord()), ([], {}))


def title_name(constant):
    with open(TITLE_HEADER) as header:
        return re.search(r'#define %s "([^"]+)"' % constant, header.read()).group(1)


class TitleRoomTests(unittest.TestCase):
    def test_the_title_asks_for_art_by_the_names_the_set_gives_it(self):
        number = int(title_name("TITLE_DS_JUNKYARD_NAME").rsplit("_", 1)[1])
        self.assertEqual(title_name("TITLE_DS_JUNKYARD_NAME"), ds_set.PLATE_NAME % number)
        self.assertEqual(title_name("TITLE_DS_GHOST_JUNKYARD_NAME"), ds_set.PLATE_NAME % number + "-soul")
        self.assertEqual(title_name("TITLE_DS_BODY_NAME"), ds_set.page_name(0xfb, 0))

    @unittest.skipUnless(os.path.exists(DS_ROM), "needs the DS ROM")
    def test_the_cartridge_has_the_room_at_the_size_the_title_cuts_it_from(self):
        entries = ds_rooms.read_plate_entries(ds_set.Cartridge(DS_ROM).pack_bytes)
        self.assertEqual(ds_rooms.plate_size(entries[int(title_name("TITLE_DS_JUNKYARD_NAME").rsplit("_", 1)[1])]), (1024, 384))


class SetWiringTests(unittest.TestCase):
    def test_the_ds_set_lists_the_title_pictures(self):
        cartridge = mock.Mock()
        baked = {"talk_files": {}, "texture_paths": [], "texture_sizes": {}, "narration_lines": [], "talk_textures": {}}
        with mock.patch.object(ds_set.ds_set_text, "bake_text", return_value=baked), \
                mock.patch.object(ds_set.ds_ui, "bake", return_value=([], {})), \
                mock.patch.object(ds_set.ds_balloons, "bake", return_value=([], [], {})), \
                mock.patch.object(ds_set.ds_phone_book, "bake", return_value=({}, [], {})), \
                mock.patch.object(ds_set.title_wire, "bake_ds", return_value=(["textures/title_room_lines.gtex"], {"title_room_lines": (256, 146)})), \
                mock.patch.object(ds_set.ds_title, "bake", return_value=(["textures/capcom_logo.gtex"], {"capcom_logo": (256, 192)})) as title:
            art = ds_set.bake_text_and_menus({"texture_paths": [], "texture_sizes": {}, "animation_texts": {}}, {"scripts": {"language": "fr"}}, {}, b"arm9", cartridge, "rom", "record", "work")
        title.assert_called_once_with(cartridge.sprites, "record")
        self.assertIn("textures/capcom_logo.gtex", art["texture_paths"])
        self.assertIn("textures/title_room_lines.gtex", art["texture_paths"])
        self.assertEqual(art["texture_sizes"]["capcom_logo"], (256, 192))


if __name__ == "__main__":
    unittest.main()
