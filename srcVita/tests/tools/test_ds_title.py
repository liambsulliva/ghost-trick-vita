import json
import os
import re
import unittest
from unittest import mock

import ds_rooms
import ds_set

HERE = os.path.dirname(os.path.abspath(__file__))
DS_ROM = os.path.join(HERE, "..", "..", "..", "extracted", "ds_rom", "game.nds")
TITLE_HEADER = os.path.join(HERE, "..", "..", "include", "title_menu.h")
GAME_DESCRIPTION = os.path.join(HERE, "..", "..", "tools", "assets", "game.json")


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


class CompanyLogoTests(unittest.TestCase):
    #* a company logo on the way in would look like that company put the port out
    def test_the_remastered_set_takes_no_company_logo(self):
        with open(GAME_DESCRIPTION, encoding="utf-8") as source:
            entries = json.load(source)["screen_textures"]
        self.assertFalse([entry["name"] for entry in entries if "caplogo" in entry["source"] or "capcom" in entry["name"]])


class SetWiringTests(unittest.TestCase):
    def test_the_ds_set_lists_the_title_pictures(self):
        cartridge = mock.Mock()
        baked = {"talk_files": {}, "texture_paths": [], "texture_sizes": {}, "narration_lines": [], "talk_textures": {}}
        with mock.patch.object(ds_set.ds_set_text, "bake_text", return_value=baked), \
                mock.patch.object(ds_set.ds_ui, "bake", return_value=([], {})), \
                mock.patch.object(ds_set.ds_balloons, "bake", return_value=([], [], {})), \
                mock.patch.object(ds_set.ds_phone_book, "bake", return_value=({}, [], {})), \
                mock.patch.object(ds_set.title_wire, "bake_ds", return_value=(["textures/title_room_lines.gtex"], {"title_room_lines": (256, 146)})):
            art = ds_set.bake_text_and_menus({"texture_paths": [], "texture_sizes": {}, "animation_texts": {}}, {"scripts": {"language": "fr"}}, {}, b"arm9", cartridge, "rom", "record", "work")
        self.assertIn("textures/title_room_lines.gtex", art["texture_paths"])
        self.assertEqual(art["texture_sizes"], {"title_room_lines": (256, 146)})
        self.assertFalse([path for path in art["texture_paths"] if "capcom" in path])


if __name__ == "__main__":
    unittest.main()
