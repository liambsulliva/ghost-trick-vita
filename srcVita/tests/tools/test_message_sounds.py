import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools", "assets"))

import ds_set_text
import message_file
import message_sounds
import talk_assets
from test_ds_set_text import FakeBook, FakeScript, chars, control, message

NUMBERS = {"SE_SYS_023": 23, "SE_GIM_100S": 134, "SE_SYS_010": 10, "BGM_017": 17}
#* every sound and music tag in the game's messages, with the cue row it must become at the third glyph
TAGS = {
    '<TRCK mes_se_play no="SE_SYS_023" />': "cue 2 0 3 23 0 0",
    '<TRCK mes_se_play no = "SE_SYS_023"/>': "cue 2 0 3 23 0 0",
    '<TRCK mes_se_stop no="SE_GIM_100S" />': "cue 2 0 4 134 0 0",
    '<TRCK mes_bgm_play no="BGM_017" />': "cue 2 0 5 17 256 0",
    '<TRCK mes_bgm_play_vol no="BGM_017" vol="128" time="120" />': "cue 2 0 5 17 128 120",
    '<TRCK mes_bgm_change_vol vol="256" time="100" />': "cue 2 0 6 0 256 100",
    '<TRCK mes_bgm_stop time="60" />': "cue 2 0 7 0 0 60",
    '<TRCK pf_se_play no="SE_SYS_010" />': "cue 2 0 8 10 0 0",
}
CODES = {
    (0x0d, 23): "cue 2 0 3 23 0 0",
    (0x0e, 134): "cue 2 0 4 134 0 0",
    (0x1c, 17): "cue 2 0 5 17 256 0",
    (0x1d, 17, 128, 120): "cue 2 0 5 17 128 120",
    (0x28, 256, 100): "cue 2 0 6 0 256 100",
    (0x1e, 60): "cue 2 0 7 0 0 60",
    (0x2b, 10): "cue 2 0 8 10 0 0",
}


class MessageSoundTests(unittest.TestCase):
    def test_every_sound_and_music_tag_becomes_a_cue_where_it_stands(self):
        for tag, row in TAGS.items():
            with self.subTest(tag):
                section = talk_assets.parse_page("ab" + tag + "cd")[0]
                self.assertEqual(talk_assets.cue_rows(section, NUMBERS), [row])
                self.assertEqual(len(section["lines"][0]), 4)

    def test_every_ds_sound_and_music_code_becomes_the_same_cue(self):
        for code, row in CODES.items():
            with self.subTest(code):
                fields = ds_set_text.talk_page_fields(chars(1, 2) + [control(*code)] + chars(1, 2))
                self.assertEqual(talk_assets.cue_rows(fields), [row])

    def test_the_tables_name_no_tag_or_code_the_tests_leave_out(self):
        self.assertEqual(set(message_sounds.CUE_OF_TAG), {tag.split()[1] for tag in TAGS})
        self.assertEqual(set(message_sounds.CUE_OF_CODE), {code[0] for code in CODES})

    def test_a_sound_tag_that_cannot_be_read_stops_the_bake(self):
        for tag in ("<TRCK mes_se_play />", '<TRCK mes_bgm_stop time="soon" />', '<TRCK mes_se_play no=SE_SYS_023 />', '<TRCK mes_se_start no="SE_SYS_023" />'):
            with self.subTest(tag), self.assertRaises(message_file.UnreadTagError):
                talk_assets.parse_page(tag + "word")
        self.assertFalse(issubclass(message_file.UnreadTagError, message_file.MessageFileError))

    def test_a_sound_with_no_number_stops_the_bake(self):
        section = talk_assets.parse_page('<TRCK mes_se_play no="SE_NEW" />word')[0]
        with self.assertRaises(ValueError):
            talk_assets.cue_rows(section, NUMBERS)

    def test_a_flash_after_a_sound_still_flashes_as_the_page_opens(self):
        section = talk_assets.parse_page('<TRCK mes_se_play no="SE_SYS_023" /><TRCK mesflash />word')[0]
        self.assertEqual(section["flashes"], 1)
        self.assertEqual(len(section["cues"]), 1)

    def test_sounds_and_tracks_of_the_messages_need_rows(self):
        cues = [[3, 23, 0, 0], [3, 33, 0, 0], [5, 17, 256, 0], [6, 0, 256, 100]]
        self.assertEqual(message_sounds.sounds_and_tracks(cues), ({23}, {17}))
        message_sounds.check_every_sound_has_a_row(cues, {"23": "sys_023"}, {"17": "bgm17_new"})
        with self.assertRaises(ValueError):
            message_sounds.check_every_sound_has_a_row(cues, {}, {"17": "bgm17_new"})
        with self.assertRaises(ValueError):
            message_sounds.check_every_sound_has_a_row(cues, {"23": "sys_023"}, {})

    def test_a_balloon_keeps_the_last_sound_its_text_names(self):
        self.assertEqual(message_sounds.balloon_sound([[3, 21, 0, 0], [3, 23, 0, 0], [5, 17, 256, 0]]), 23)
        self.assertIsNone(message_sounds.balloon_sound([[3, 33, 0, 0]]))

    def test_the_ds_set_reads_talk_and_balloon_sounds_and_leaves_out_narration(self):
        scripts = {"st01/st01_game000.xml": FakeScript(["m01_0000"], ["m01_0090"], [("m01_0100", 60)])}
        book = FakeBook({
            "m01_0000": message([control(0x0d, 21)] + chars(1)),
            "m01_0090": message([control(0x1c, 17)] + chars(1) + [control(0x0d, 22)]),
            "m01_0100": message([control(0x0d, 24)] + chars(1)),
        })
        self.assertEqual(message_sounds.sounds_and_tracks(ds_set_text.cues_of_messages(book, scripts)), ({22, 24}, {17}))
        self.assertEqual(message_sounds.balloon_sound_rows(ds_set_text.balloon_sounds(book, scripts)), ["balloon_sound m01_0100 24"])


if __name__ == "__main__":
    unittest.main()
