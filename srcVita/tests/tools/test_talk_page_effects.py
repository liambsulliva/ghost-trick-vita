import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools", "assets"))

import message_file
import talk_assets


class TalkPageEffectTests(unittest.TestCase):
    def test_a_flash_tag_marks_its_section(self):
        section = talk_assets.parse_page("<TRCK mesflash />word")[0]
        self.assertEqual((section["flashes"], section["quake_level"], section["quake_frames"]), (1, 0, 0))

    def test_a_plain_page_has_no_effects(self):
        section = talk_assets.parse_page("word")[0]
        self.assertEqual((section["flashes"], section["quake_level"], section["quake_frames"]), (0, 0, 0))

    def test_a_bare_quake_tag_takes_the_handheld_s_level_and_frames(self):
        section = talk_assets.parse_page("<TRCK mesquake />word")[0]
        self.assertEqual((section["quake_level"], section["quake_frames"]), (1, 40))

    def test_a_named_quake_takes_its_level_and_frames(self):
        section = talk_assets.parse_page('<TRCK mesquake type="iQuake::LEVEL_L" frame="30"/>word')[0]
        self.assertEqual((section["quake_level"], section["quake_frames"]), (2, 30))
        section = talk_assets.parse_page('<TRCK mesquake type="iQuake::LEVEL_M" frame="40" />word')[0]
        self.assertEqual((section["quake_level"], section["quake_frames"]), (1, 40))

    def test_a_window_quake_shakes_the_box_and_the_picture(self):
        section = talk_assets.parse_page("<TRCK mesquake_win />word")[0]
        self.assertEqual((section["quake_level"], section["quake_frames"], section["quake_moves_the_window"]), (1, 40, 1))
        self.assertEqual(talk_assets.window_effect_fields(section), " 1 0")

    def test_a_plain_quake_leaves_the_box_still_and_the_row_short(self):
        section = talk_assets.parse_page("<TRCK mesquake />word")[0]
        self.assertEqual(talk_assets.window_effect_fields(section), "")

    def test_the_bang_page_fades_from_white_and_fades_its_text_away(self):
        section = talk_assets.parse_page('<TRCK mes_nakata_fade frame="120" />bang<TRCK mes_wait_set time="120" /><TRCK mes_white_out time="MES_FADE_FAST" /><TRCK auto_end />')[0]
        self.assertEqual(talk_assets.window_effect_fields(section), " 0 120")
        self.assertEqual(talk_assets.cue_rows(section), ["cue 4 120 0", "cue 4 30 2"])

    def test_a_shout_in_double_width_keeps_its_page(self):
        section = talk_assets.parse_page('<TRCK double_panel id="iDoublePanel::PANEL_EN_20" /><TRCK double>What?!<TRCK double_end>')[0]
        self.assertEqual("".join(character for character, _ in section["lines"][0]), "What?!")

    def test_a_tag_the_tool_does_not_know_stops_the_page(self):
        with self.assertRaises(message_file.UnreadTagError):
            talk_assets.parse_page("<TRCK mes_something_new />word")

    def test_a_quake_level_the_tool_does_not_know_stops_the_page(self):
        with self.assertRaises(message_file.UnreadTagError):
            talk_assets.parse_page('<TRCK mesquake type="iQuake::LEVEL_X" frame="30"/>word')

    def test_an_effect_after_an_automatic_page_break_marks_the_later_section(self):
        sections = talk_assets.parse_page("one<TRCK auto_pf /><TRCK mesflash />two")
        self.assertEqual([section["flashes"] for section in sections], [0, 1])


if __name__ == "__main__":
    unittest.main()
