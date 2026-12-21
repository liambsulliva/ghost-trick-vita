import json
import os
import struct
import unittest

import ds_set_text
import ds_text
import talk_assets

SET_PATH = os.path.join(os.path.dirname(os.path.abspath(talk_assets.__file__)), "game.json")
# the icon column of data_02099cb0, with 0xffff left out
NATIVE_HEAD_TEXTURES = {1: 310, 2: 315, 3: 312, 4: 314, 7: 317, 8: 311, 9: 313, 10: 316, 11: 318, 12: 319, 13: 320}
NATIVE_HEADS = range(1, 15)
REMASTER_FILES_IN_LIST_ORDER = ("01", "02", "03", "04", "06", "07", "08", "09", "10", "11", "12")
FIRST_HEAD_TEXTURE = 310


def talk_section():
    with open(SET_PATH) as source:
        return json.load(source)["talk"]


class HeadFaceTests(unittest.TestCase):
    def test_every_head_has_the_picture_native_gives_it(self):
        heads = talk_section()["head_faces"]
        expected = {str(value): "CharFiles/3D/08_Face/cmn_do_10_%s.user" % REMASTER_FILES_IN_LIST_ORDER[texture - FIRST_HEAD_TEXTURE] for value, texture in NATIVE_HEAD_TEXTURES.items()}
        self.assertEqual(heads, expected)

    def test_every_native_head_is_in_one_of_the_two_lists(self):
        section = talk_section()
        pictured = {int(value) for value in section["head_faces"]}
        plain = set(section["heads_without_a_picture"])
        self.assertEqual(pictured & plain, set())
        self.assertEqual(pictured | plain, {0} | set(NATIVE_HEADS))

    def test_every_head_that_shows_has_a_sound(self):
        section = talk_section()
        self.assertEqual(set(section["head_sounds"]), set(section["head_faces"]) | {"14"})
        self.assertEqual({value for value, sound in section["head_sounds"].items() if sound == 7}, {"3", "14"})

    def test_both_sets_take_the_sound_from_the_same_row_as_the_head(self):
        section = talk_section()
        arm9 = bytearray(0x02099cac - ds_text.ARM9_LOAD_ADDRESS + 15 * 6)
        for head, icon in NATIVE_HEAD_TEXTURES.items():
            struct.pack_into("<HH", arm9, 0x02099cac - ds_text.ARM9_LOAD_ADDRESS + head * 6, icon, 7 if head == 3 else 6)
        faces = ds_set_text.Faces({}, ds_set_text.read_head_textures(arm9), ds_set_text.read_head_sounds(arm9))
        for head, icon in NATIVE_HEAD_TEXTURES.items():
            with self.subTest(head=head):
                entry = {"code": talk_assets.HEAD_CODE, "value": head, "frames": 0, "sound_follows": False}
                self.assertEqual(faces.of_layout(entry)[0], "ds_face_%d" % icon)
                actual = talk_assets.layout_of_entry(section, entry, "test")
                self.assertEqual(faces.fade_and_sound(entry), (0, actual["sound"]))
                self.assertEqual(actual["sound"], 7 if head == 3 else 6)

    def test_an_unknown_head_stops_the_bake(self):
        section = {"head_faces": {"1": "a.user"}, "heads_without_a_picture": [5]}
        layouts = {"m": [{"code": talk_assets.HEAD_CODE, "value": value} for value in (1, 5, 99)]}
        self.assertEqual(talk_assets.layout_of_page(section, layouts, "m", 0)["face"], "a.user")
        self.assertEqual(talk_assets.layout_of_page(section, layouts, "m", 1)["box"], talk_assets.BOX_TOP_ALONE)
        with self.assertRaises(talk_assets.UnknownHeadError):
            talk_assets.layout_of_page(section, layouts, "m", 2)


if __name__ == "__main__":
    unittest.main()
