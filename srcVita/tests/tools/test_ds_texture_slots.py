import glob
import json
import os
import re
import unittest

import ds_ui_clips
import ui_clips

SRC_VITA = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
GAME_DESCRIPTION = os.path.join(SRC_VITA, "tools", "assets", "game.json")
APP_SOURCES = os.path.join(SRC_VITA, "src", "app", "*.c")
SLOT_DEFINE = re.compile(r'#define \w*TEXTURE "([a-z_0-9]+)"')
APP_HEADERS = os.path.join(SRC_VITA, "include", "*.h")
FLIPBOOK_DEFINE = re.compile(r'#define \w*FLIPBOOK "([a-z_0-9]+)"')
NO_TEXTURE = "-"
NATIVE_CODE = os.path.join(os.path.dirname(SRC_VITA), "src")
NATIVE_FUNCTION = re.compile(r"func_(?:ov[0-9]+_)?[0-9a-f]{8}")
UNTRACED = re.compile(r"not (found|traced|decoded)|untraced|unknown", re.IGNORECASE)


def absent_textures():
    with open(GAME_DESCRIPTION, encoding="utf-8") as source:
        return json.load(source)["ds_absent_textures"]


def absent_slots():
    return {name for name in absent_textures() if not name.endswith("*")}


def slots_the_app_asks_for():
    names = set()
    for path in glob.glob(APP_SOURCES):
        with open(path, encoding="utf-8") as source:
            names.update(SLOT_DEFINE.findall(source.read()))
    names.update(texture for clip in ds_ui_clips.clips_with_set_art() for element in clip["elements"] for texture in ui_clips.textures_of(element) if texture != NO_TEXTURE)
    return names


def flipbooks_the_app_asks_for():
    names = set()
    for path in glob.glob(APP_SOURCES) + glob.glob(APP_HEADERS):
        with open(path, encoding="utf-8") as source:
            names.update(FLIPBOOK_DEFINE.findall(source.read()))
    return names


def ds_flipbook_names():
    with open(GAME_DESCRIPTION, encoding="utf-8") as source:
        return {entry["name"] for entry in json.load(source).get("ds_backdrops", [])}


def ds_texture_names():
    with open(GAME_DESCRIPTION, encoding="utf-8") as source:
        return {entry["name"] for entry in json.load(source)["ds_textures"]}


class DsTextureSlotTests(unittest.TestCase):
    def test_every_texture_slot_the_app_draws_has_a_ds_entry_or_a_known_gap(self):
        asked = slots_the_app_asks_for()
        self.assertTrue({"soul_blob", "soul_glow", "soul_orb", "soul_beam", "banner_trick", "card_clock", "card_digit_7", "card_place_9", "card_disc", "ds_hourglass", "film_strip", "film_corner", "side_label", "ui_mark"} <= asked)
        self.assertEqual(asked - ds_texture_names(), absent_slots() & asked)
        self.assertTrue(asked - ds_texture_names() <= absent_slots())

    def test_every_flipbook_the_app_draws_by_name_has_a_ds_source(self):
        asked = flipbooks_the_app_asks_for()
        self.assertIn("swirl_waves", asked)
        self.assertEqual(asked - ds_flipbook_names(), set())

    def test_no_absent_texture_has_a_ds_entry(self):
        self.assertFalse(absent_slots() & ds_texture_names())

    def test_the_converter_writes_every_absent_texture_into_the_set(self):
        import convert_assets
        with open(GAME_DESCRIPTION, encoding="utf-8") as source:
            text = convert_assets.absent_textures_text(json.load(source))
        self.assertEqual(text.splitlines(), sorted(absent_textures()))

    def test_every_absent_texture_names_the_native_code_that_draws_without_it(self):
        named = {name: NATIVE_FUNCTION.findall(reason) for name, reason in absent_textures().items()}
        for name, reason in absent_textures().items():
            self.assertTrue(named[name], name)
            self.assertIsNone(UNTRACED.search(reason), name)
        wanted = {function for functions in named.values() for function in functions}
        kept = set()
        for path in glob.glob(os.path.join(NATIVE_CODE, "**", "*.c*"), recursive=True):
            with open(path, encoding="utf-8", errors="replace") as source:
                kept.update(wanted.intersection(NATIVE_FUNCTION.findall(source.read())))
        self.assertEqual(wanted - kept, set())


if __name__ == "__main__":
    unittest.main()
