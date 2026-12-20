import os
import sys
import unittest
from unittest import mock

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools", "assets"))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import chapter_assets
import message_cues
import own_labels
import talk_assets
from test_ds_text import control, labelled_lmg

SPEAKS = labelled_lmg(control(talk_assets.HEAD_CODE, *[5] * message_cues.PARAMETER_COUNTS[talk_assets.HEAD_CODE]) + [1, message_cues.END_OF_MESSAGE], [("m14_3130", 0)])
OTHER = labelled_lmg([1, message_cues.END_OF_MESSAGE], [("m14_9000", 0)])
FIRST, SECOND, LAST = "st14/st14_game030.xml", "st14/st14_game031.xml", "st14/st14_demo031.xml"


class TalkDsFileTests(unittest.TestCase):
    def test_a_message_comes_from_a_script_whose_file_has_it(self):
        plains = {FIRST: SPEAKS, SECOND: SPEAKS, LAST: OTHER}
        self.assertEqual(chapter_assets.scripts_that_hold_their_messages({"m14_3130": [FIRST, SECOND, LAST]}, plains), {"m14_3130": SECOND})

    def test_a_row_of_its_own_is_found_by_its_label(self):
        name = own_labels.own_row_name("m14_3130", FIRST)
        self.assertEqual(chapter_assets.scripts_that_hold_their_messages({name: [FIRST, LAST]}, {FIRST: SPEAKS, LAST: OTHER}), {name: FIRST})

    def test_a_message_only_another_script_has_stops_the_bake(self):
        with self.assertRaisesRegex(chapter_assets.ChapterBakeError, "m14_3130"):
            chapter_assets.scripts_that_hold_their_messages({"m14_3130": [LAST]}, {FIRST: SPEAKS, LAST: OTHER})

    def test_a_message_the_ds_never_had_keeps_the_last_script(self):
        self.assertEqual(chapter_assets.scripts_that_hold_their_messages({"new": [FIRST, LAST]}, {FIRST: SPEAKS, LAST: None}), {"new": LAST})

    def test_the_chosen_file_gives_the_message_its_speakers(self):
        path = chapter_assets.scripts_that_hold_their_messages({"m14_3130": [FIRST, LAST]}, {FIRST: SPEAKS, LAST: OTHER})["m14_3130"]
        faces = talk_assets.read_ds_faces({"language_files": {"m14_3130": {FIRST: SPEAKS, LAST: OTHER}[path]}})
        self.assertEqual(faces, {"m14_3130": [{"code": talk_assets.HEAD_CODE, "value": 5}]})

    def test_another_language_chooses_among_its_own_files(self):
        french = {FIRST: SPEAKS, LAST: OTHER}
        localized = {"talk": {"scripts_by_label": {"m14_3130": [FIRST, LAST]}, "language_files": {"m14_3130": None}}, "scripts": {"language": "fr", "files": [FIRST, LAST]}}
        with mock.patch.object(chapter_assets.ds_rom, "DsRom"), mock.patch.object(chapter_assets, "read_language_files", return_value=french):
            chapter_assets.use_language_text(localized, "rom", "en", {})
        self.assertIs(localized["talk"]["language_files"]["m14_3130"], SPEAKS)


if __name__ == "__main__":
    unittest.main()
