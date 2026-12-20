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

    def test_a_shout_is_large_centred_and_shown_at_once(self):
        section = talk_assets.parse_page('<TRCK double_panel id="iDoublePanel::PANEL_EN_20" /><TRCK double>What?!<TRCK double_end>')[0]
        self.assertEqual(section["lines"][0], [(character, talk_assets.LARGE_TEXT) for character in "What?!"])
        self.assertEqual(section["alignments"], [talk_assets.ALIGNED_CENTER])
        self.assertEqual(talk_assets.window_effect_fields(section), " 0 0 %d" % talk_assets.TEXT_IS_A_PICTURE)

    def test_a_colored_word_inside_a_shout_stays_large(self):
        section = talk_assets.parse_page("<TRCK double>a<TRCK c1 />b<TRCKEND c1 />c<TRCK double_end>")[0]
        self.assertEqual([color for _, color in section["lines"][0]], [talk_assets.LARGE_TEXT, talk_assets.LARGE_TEXT | 1, talk_assets.LARGE_TEXT])
        self.assertEqual(talk_assets.glyph_names(section["lines"][0]), [talk_assets.LARGE_MARK + character for character in "abc"])

    def test_words_after_an_empty_shout_keep_the_usual_size_and_side(self):
        section = talk_assets.parse_page("<TRCK double><TRCK double_end />word")[0]
        self.assertEqual((section["lines"][0][0], section["alignments"]), (("w", 0), [talk_assets.ALIGNED_LEFT]))
        self.assertEqual(talk_assets.window_effect_fields(section), "")

    def test_a_speed_tag_takes_the_delay_from_its_own_page_only(self):
        sections = talk_assets.parse_page("<TRCK s0 />one<TRCK auto_pf />two")
        self.assertEqual([section["pace"] for section in sections], [talk_assets.TEXT_HAS_NO_DELAY, talk_assets.TEXT_TYPES])

    def test_two_sizes_on_one_page_stop_the_bake(self):
        self.assertEqual(talk_assets.pixels_per_em_of("a", [[("a", talk_assets.LARGE_TEXT), (" ", 0)]]), talk_assets.LARGE_PIXELS_PER_EM)
        with self.assertRaises(message_file.UnreadTagError):
            talk_assets.pixels_per_em_of("a", [[("a", talk_assets.LARGE_TEXT), ("b", 0)]])

    def test_a_large_line_stands_in_the_middle_of_its_box(self):
        for size in (talk_assets.PIXELS_PER_EM, talk_assets.LARGE_PIXELS_PER_EM):
            baseline_row, _ = talk_assets.line_renderer.line_box(size)
            top = talk_assets.line_tops(1, 412, 132, size)[0]
            ink_top = top + baseline_row - size * talk_assets.narration.TALLEST_INK_ABOVE_BASELINE_EM
            self.assertLessEqual(abs(ink_top + size / 2 - (412 + 66)), 1, size)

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
