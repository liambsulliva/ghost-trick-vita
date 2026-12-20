import os
import re
import unittest

import talk_assets

SCRIPT_VIEW_SOURCE = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "src", "app", "script_view.c")
GLYPHS = ["glyph 0 0 10 20 0 5 12", "glyph 0 0 0 0 0 0 8"]


def page(box, lines):
    return ["page - 0 %d 0 0 %d 0 0 0 0 0" % (box, len(lines))] + ["line %d %d 2 0 1" % (x, y) for x, y in lines]


class TalkMarginTests(unittest.TestCase):
    def test_the_left_margin_matches_the_top_and_bottom_margin_of_a_full_page(self):
        top = talk_assets.BOTTOM_BOX_TOP
        rows = ["font f"] + GLYPHS + ["talk a"] + page(talk_assets.BOX_BOTTOM, [(120, top + 5), (120, top + 45), (120, top + 85)]) + ["talk b"] + page(talk_assets.BOX_BOTTOM, [(130, top + 45)])
        moved, margins = talk_assets.even_left_margins(rows)
        expected = ((10) + (talk_assets.BOTTOM_BOX_HEIGHT - 110)) / 2.0
        self.assertEqual(margins[talk_assets.BOX_BOTTOM], expected)
        self.assertEqual(int(moved[5].split()[1]), int(round(expected)))
        self.assertEqual(int(moved[10].split()[1]), int(round(expected)))
        self.assertEqual([row.split()[2] for row in moved if row.startswith("line")], [row.split()[2] for row in rows if row.startswith("line")])

    def test_a_rounder_box_corner_moves_the_text_that_much_further_right(self):
        top = talk_assets.BOTTOM_BOX_TOP
        rows = ["font f"] + GLYPHS + ["talk a"] + page(talk_assets.BOX_BOTTOM, [(120, top + 5), (120, top + 45), (120, top + 85)])
        square, margins = talk_assets.even_left_margins(rows)
        rounded, _ = talk_assets.even_left_margins(rows, corner=20)
        self.assertEqual(int(rounded[5].split()[1]) - int(square[5].split()[1]), 20)
        self.assertEqual(int(rounded[5].split()[1]), int(round(margins[talk_assets.BOX_BOTTOM] + 20)))

    def test_a_top_box_page_keeps_its_margin_from_its_own_left_edge_and_fixed_talks_stay(self):
        top = talk_assets.TOP_BOX_TOP
        rows = ["font f"] + GLYPHS + ["talk a"] + page(talk_assets.BOX_TOP_WITH_HEAD, [(400, top + 10), (400, top + 50)]) + ["talk sys"] + page(talk_assets.BOX_BOTTOM, [(333, talk_assets.BOTTOM_BOX_TOP + 40)])
        moved, margins = talk_assets.even_left_margins(rows, ["sys"])
        self.assertEqual(int(moved[5].split()[1]), int(round(talk_assets.BOX_LEFT[talk_assets.BOX_TOP_WITH_HEAD] + margins[talk_assets.BOX_TOP_WITH_HEAD])))
        self.assertEqual(moved[-1], rows[-1])

    def test_a_page_spilling_out_of_its_box_does_not_set_the_margin(self):
        top = talk_assets.BOTTOM_BOX_TOP
        rows = ["font f"] + GLYPHS + ["talk a"] + page(talk_assets.BOX_BOTTOM, [(50, top + 5 + step * 40) for step in range(6)]) + ["talk b"] + page(talk_assets.BOX_BOTTOM, [(50, top + 20), (50, top + 60)])
        _, margins = talk_assets.even_left_margins(rows)
        self.assertGreater(margins[talk_assets.BOX_BOTTOM], 0)

    def test_the_box_edges_are_the_ones_the_app_draws(self):
        with open(SCRIPT_VIEW_SOURCE, encoding="utf-8") as source:
            edges = {name: float(value) for name, value in re.findall(r"#define (BOX_\w+) ([0-9.]+)f", source.read())}
        self.assertEqual(talk_assets.BOX_LEFT[talk_assets.BOX_BOTTOM], edges["BOX_BOTTOM_X"])
        self.assertEqual(talk_assets.BOX_LEFT[talk_assets.BOX_TOP_ALONE], edges["BOX_TOP_ALONE_X"])
        self.assertEqual(talk_assets.BOX_LEFT[talk_assets.BOX_TOP_WITH_HEAD], edges["BOX_TOP_WITH_HEAD_X"])
        self.assertEqual(talk_assets.BOTTOM_BOX_TOP, edges["BOX_BOTTOM_Y"])
        self.assertEqual(talk_assets.BOTTOM_BOX_HEIGHT, edges["BOX_HEIGHT"])
        self.assertEqual(talk_assets.TOP_BOX_TOP, edges["BOX_TOP_Y"])
        self.assertEqual(talk_assets.TOP_BOX_HEIGHT, edges["BOX_TOP_HEIGHT"])

    def test_lines_outside_their_box_catches_top_box_overflow_and_wrap_fixes_it(self):
        top = talk_assets.TOP_BOX_TOP
        long_codes = " ".join(["0"] * 50)
        rows = ["font f"] + GLYPHS + ["talk over", "page - 0 %d 0 0 1 0 0 0 0 0" % talk_assets.BOX_TOP_WITH_HEAD, "line %d %d 50 %s" % (talk_assets.TOP_WITH_HEAD_TEXT_LEFT, top + 20, long_codes)]
        outside = talk_assets.lines_outside_their_box(rows)
        self.assertEqual([label for label, _ in outside], ["over"])
        section = talk_assets.parse_page("Tap and hold the screen and then\r\ndrag in any direction you want.")[0]
        talk_assets.wrap_to_box(section, 250, lambda line: len(line) * 10)
        self.assertTrue(all(len(line) * 10 <= 250 for line in section["lines"]))

    def test_meswin_off_waits_and_auto_end_parse_into_hidden_cues_and_self_ending(self):
        sections = talk_assets.parse_page('<TRCK meswin disp="off" /><TRCK mes_wait_set time="40" /><TRCK meswin disp="on" />Hi<TRCK auto_end />')
        self.assertEqual(len(sections), 1)
        self.assertEqual(sections[0]["hidden_cues"], 1)
        self.assertEqual(sections[0]["cues"], [[0, 40, 0]])
        self.assertEqual(sections[0]["ending"], talk_assets.ENDING_BY_ITSELF)
        hidden = talk_assets.parse_page('<TRCK meswin disp="off" /><TRCK mes_wait_set time="40" /><TRCK auto_end />')[0]
        self.assertEqual(hidden["hidden_cues"], talk_assets.BOX_IS_HIDDEN_THROUGHOUT)


if __name__ == "__main__":
    unittest.main()
