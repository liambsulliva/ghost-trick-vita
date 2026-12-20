import os
import re
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools", "assets"))
import bake_record
import chapter_assets
import ds_set

SOURCE_PATH = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "src", "app", "script_classes.c")
HEADER_PATH = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "include", "script_classes.h")
NEON_A = 0x18a69a8c
PHONE_LINE = 0x19062b66


def words_of(class_id):
    return [class_id & 0xffff, class_id >> 16]


class FakeScript:
    tables = []

    def __init__(self, class_ids):
        self.operations = [(0, "op", chapter_assets.FREE_UNIT_OP, words_of(class_id)) for class_id in class_ids]

    def list_name(self):
        return "st13_demo000_expand"


class PassingLightsTest(unittest.TestCase):
    def test_a_script_that_makes_a_light_brings_its_art_into_the_remastered_set(self):
        listed = [(4572, "charfiles/2D/06_ScrObj/st13/neonA/st13_objeffect_neonA_000/st13_objeffect_neonA_000.user")]
        with mock.patch.object(chapter_assets, "read_list_or_nothing", return_value=listed):
            rows = chapter_assets.passing_light_rows(None, {"a": FakeScript([NEON_A, PHONE_LINE]), "b": FakeScript([NEON_A])})
        self.assertEqual([row["name"] for row in rows], ["neon_a"])
        self.assertIn("st13_objeffect_neona_000", rows[0]["timeline"].lower())
        self.assertNotIn("table_only", rows[0])

    def test_a_light_with_no_art_stops_the_bake(self):
        with mock.patch.object(chapter_assets, "read_list_or_nothing", return_value=[]):
            with self.assertRaises(chapter_assets.ChapterBakeError):
                chapter_assets.passing_light_rows(None, {"a": FakeScript([NEON_A])})

    def test_the_ds_set_bakes_the_native_sprite_under_the_same_name(self):
        frames = [(2, 1, bytes(8), -1, -2)]
        with tempfile.TemporaryDirectory() as folder, \
                mock.patch.object(ds_set.ds_sprites, "resolve", return_value={}) as resolve, \
                mock.patch.object(ds_set.ds_sprites, "resource_parts", return_value=(b"p", b"g", b"c", b"a")), \
                mock.patch.object(ds_set.ds_sprites, "frames_of_parts", return_value=frames):
            art = ds_set.bake_motion_tables({"scripts": {"motion_tables": {}}}, {"a": FakeScript([NEON_A])}, b"", mock.Mock(), bake_record.BakeRecord(folder))
        self.assertEqual(resolve.call_args[0][1], 7006)
        self.assertEqual(list(art["animation_texts"]), ["neon_a"])
        self.assertIn("ds_sprite_7006", art["animation_texts"]["neon_a"])

    def test_the_game_asks_for_the_names_the_converter_bakes(self):
        with open(HEADER_PATH) as header, open(SOURCE_PATH) as source:
            ids = {name: int(value, 16) for name, value in re.findall(r"#define (SCRIPT_CLASS_EFFECT_\w+) (0x[0-9a-f]+)u", header.read())}
            played = {ids[name]: animation for name, animation in re.findall(r'\{ (SCRIPT_CLASS_EFFECT_\w+), "(\w+)"', source.read())}
        self.assertEqual(played, {class_id: light[0] for class_id, light in chapter_assets.PASSING_LIGHTS.items()})


if __name__ == "__main__":
    unittest.main()
