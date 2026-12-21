import glob
import json
import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools", "assets"))

import chapter_assets

SETS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools", "assets", "*.json")
EXTRACTED = os.path.join(os.path.dirname(SETS), "..", "..", "..", "extracted")
ROM_PATH = os.path.join(EXTRACTED, "ds_rom", "game.nds")
if not os.path.isfile(ROM_PATH):
    ROM_PATH = os.path.join(EXTRACTED, "rebuilt.nds")


class ClosingCardTests(unittest.TestCase):
    @unittest.skipUnless(os.path.isfile(ROM_PATH), "needs the cartridge")
    def test_every_chapter_effect_draws_its_own_localized_cartridge_card(self):
        import ds_set
        import ds_textures
        import ds_ui
        with open(os.path.join(os.path.dirname(SETS), "game.json")) as file:
            game = json.load(file)
        _, scripts, arm9, _, _ = chapter_assets.read_chain(game, ROM_PATH)
        ds_set.add_chapter_cards(game, scripts, arm9)
        rows = [row for row in game["effects"] if row["kind"] == "card"]
        self.assertEqual([row["id"] for row in rows], list(range(66, 84)))
        textures = {item["name"]: item for item in game["ds_textures"]}
        pack = ds_set.Cartridge(ROM_PATH).textures
        for index, row in enumerate(rows):
            name = row["texture"]
            self.assertEqual(name, "chapter_card_%02d" % index)
            self.assertNotIn(name, game["ds_absent_textures"])
            self.assertEqual(textures[name]["parts"], [{"texture": 0x417 + index * 5, "opaque": True}])
            for language in ds_textures.LANGUAGE_NUMBERS.values():
                image = ds_ui.compose(textures[name], lambda number, opaque: pack.texture(number, language, not opaque))
                self.assertEqual(image[:2], (256, 192))
                self.assertEqual(min(image[2][3::4]), 255)

    def test_a_set_that_plays_the_game_s_own_cards_cannot_close_on_a_next_chapter_card(self):
        description = {"chapter": "st06", "chapter_cards": {}, "scripts": {"next_chapter_card_texture": "next_chapter_card"}}
        with self.assertRaises(chapter_assets.ChapterBakeError):
            chapter_assets.refuse_a_closing_card_beside_the_game_s_own_cards(description)

    def test_a_single_chapter_set_may_close_on_the_next_chapter_s_card(self):
        description = {"chapter": "st01", "scripts": {"next_chapter_card_texture": "next_chapter_card"}}
        chapter_assets.refuse_a_closing_card_beside_the_game_s_own_cards(description)

    def test_every_shipped_set_passes(self):
        paths = sorted(glob.glob(SETS))
        self.assertTrue(paths)
        for path in paths:
            with open(path) as file:
                description = json.load(file)
            if isinstance(description, dict):
                chapter_assets.refuse_a_closing_card_beside_the_game_s_own_cards(description)


if __name__ == "__main__":
    unittest.main()
