import os
import struct
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools", "assets"))

import message_file
import talk_assets


PRESS = talk_assets.ENDING_PRESS
NEXT = talk_assets.ENDING_PAUSE_THEN_NEXT


def steps(raw_text):
    return [("".join(character for line in section["lines"] for character, _ in line), section["hidden_cues"], section["ending"]) for section in talk_assets.parse_page(raw_text)]


def endings(raw_text):
    return [section["ending"] for section in talk_assets.parse_page(raw_text)]


class TalkPagePauseTests(unittest.TestCase):
    def test_a_page_still_wants_a_press_after_its_pause(self):
        self.assertEqual(endings("word<TRCK mes_pause />"), [talk_assets.ENDING_PAUSE_THEN_PRESS])

    def test_a_page_that_ends_by_itself_wants_no_press_after_its_pause(self):
        self.assertEqual(endings("word<TRCK mes_pause /><TRCK auto_end/>"), [talk_assets.ENDING_PAUSE_THEN_CLOSE])
        self.assertEqual(endings("<TRCK auto_end />word<TRCK mes_pause />"), [NEXT])

    def test_a_pause_before_the_text_is_a_step_with_the_box_still_hidden(self):
        self.assertEqual(steps('<TRCK meswin disp="off" /><TRCK mes_pause /><TRCK meswin disp="on" />word'), [("", talk_assets.BOX_IS_HIDDEN_THROUGHOUT, NEXT), ("word", 0, PRESS)])

    def test_two_pauses_before_the_text_are_both_kept(self):
        self.assertEqual(endings('<TRCK mes_pause /><TRCK cutin_fadein id="x" frame="1" /><TRCK mes_pause /><TRCK mesflash />word'), [NEXT, NEXT, PRESS])

    def test_a_pause_on_each_side_of_the_text_keeps_both(self):
        self.assertEqual(endings("<TRCK mes_pause />word<TRCK mes_pause />"), [NEXT, talk_assets.ENDING_PAUSE_THEN_PRESS])

    def test_a_page_with_a_pause_and_no_text_ends_on_it(self):
        self.assertEqual(endings('<TRCK meswin disp="off" /><TRCK mes_pause /><TRCK auto_end/>'), [talk_assets.ENDING_PAUSE_THEN_CLOSE])

    def test_a_pause_before_an_icon_counts_as_before_the_text(self):
        self.assertEqual(endings("<TRCK mes_pause /><ICON GHOST>"), [NEXT, PRESS])

    def test_each_section_of_an_automatic_page_break_counts_its_own_pauses(self):
        self.assertEqual(endings('one<TRCK mes_pause /><TRCK auto_pf time="0"/><TRCK mes_pause />two'), [NEXT, NEXT, PRESS])

    def test_a_merged_page_gets_the_pauses_the_ds_script_waits_for(self):
        sections = talk_assets.parse_page("tap<TRCK mes_pause />") + talk_assets.parse_page("next")
        talk_assets.add_the_pauses_the_script_waits_for("m01_0730", sections, 2)
        self.assertEqual([section["more_pauses_after"] for section in sections], [1, 0])

    def test_equal_pauses_add_none(self):
        sections = talk_assets.parse_page("<TRCK mes_pause />tap<TRCK mes_pause />")
        talk_assets.add_the_pauses_the_script_waits_for("a", sections, 2)
        self.assertEqual(sections[0]["more_pauses_after"], 0)

    def test_pauses_that_cannot_be_placed_stop_the_bake(self):
        for text, ds_pauses in (("tap", 1), ("tap<TRCK mes_pause />", 0)):
            with self.assertRaises(message_file.MessageFileError):
                talk_assets.add_the_pauses_the_script_waits_for("a", talk_assets.parse_page(text), ds_pauses)

    def test_the_pauses_of_a_ds_message_are_counted_page_by_page(self):
        pause, next_page, end = 0xff21, 0xff02, 0xfffe
        words = [pause, 10, next_page, 11, pause, next_page, 12, pause, next_page, 13, end]
        self.assertEqual(talk_assets.pauses_of_ds_message(struct.pack("<%dH" % len(words), *words), 0), 3)


if __name__ == "__main__":
    unittest.main()
