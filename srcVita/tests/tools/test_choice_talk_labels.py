import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools", "assets"))
import bubble_art
import chapter_assets
import message_file


class ScriptWithStrings(chapter_assets.Script):
    def __init__(self, operations, strings):
        self.operations = operations
        self.strings = strings


class ChoicePanelTalkLabelsTest(unittest.TestCase):
    def test_a_talk_panel_and_a_turned_talk_panel_name_their_captions_and_talks(self):
        strings = {10: "caption_one", 20: "talk_one", 30: "caption_two", 40: "talk_two"}
        operations = [
            (0, "op", 0x3c, [10, 0, 20, 0, 5, 0]),
            (14, "op", 0x3d, [2, 30, 0, 40, 0, 6, 0]),
        ]
        script = ScriptWithStrings(operations, strings)
        self.assertEqual(script.talk_labels_of_choice_panels(), ["caption_one", "talk_one", "caption_two", "talk_two"])

    def test_event_panels_name_only_their_captions(self):
        strings = {10: "caption_one", 30: "caption_two", 50: "game", 60: "EVENT"}
        operations = [
            (0, "op", 0x40, [10, 0, 5, 0, 50, 60, 70]),
            (14, "op", 0x41, [1, 30, 0, 6, 0, 50, 60, 70]),
        ]
        script = ScriptWithStrings(operations, strings)
        self.assertEqual(script.talk_labels_of_choice_panels(), ["caption_one", "caption_two"])

    def test_every_panel_op_the_machine_reads_a_caption_from_is_baked(self):
        self.assertEqual(set(chapter_assets.CHOICE_TEXT_LABEL_WORDS), {0x3c, 0x3d, 0x40, 0x41})
        for op, words in chapter_assets.CHOICE_TEXT_LABEL_WORDS.items():
            self.assertEqual(words[0], 1 if op in (0x3d, 0x41) else 0)


class SoulBalloonTalkLabelsTest(unittest.TestCase):
    def test_the_soul_s_talking_balloon_names_a_talk_and_no_bubble(self):
        strings = {10: "talk_behind_the_balloon", 50: "game", 60: "EVENT", 70: "tapped"}
        operations = [
            (0, "op", 0x4c, [10, 0, 0xffff, 0, 5300, 0]),
            (14, "op", 0x4e, [0xffff, 0, 50, 60, 70, 5299, 0]),
        ]
        script = ScriptWithStrings(operations, strings)
        self.assertEqual(script.strings_of_ops((chapter_assets.SOUL_BALLOON_TALK_OP,)), ["talk_behind_the_balloon"])
        self.assertEqual(script.strings_of_ops(chapter_assets.BALLOON_LABEL_OPS), [])

    def test_op_45_names_a_talk_and_worded_balloons_keep_their_kind(self):
        strings = {10: "tap_talk", 20: "said_left", 30: "said_right"}
        operations = [
            (0, "op", 0x45, [10, 0, 120, 0, 0, 0]),
            (14, "op", 0x51, [20, 0, 0, 60]),
            (24, "op", 0x51, [30, 0, 1, 60]),
        ]
        script = ScriptWithStrings(operations, strings)
        self.assertEqual(script.strings_of_ops((chapter_assets.TAP_BALLOON_TALK_OP,)), ["tap_talk"])
        self.assertEqual(script.worded_balloons(), [("said_left", 0), ("said_right", 1)])
        self.assertNotIn(0x45, chapter_assets.BALLOON_LABEL_OPS)

    def test_a_wordless_balloon_with_no_row_stops_the_bake(self):
        script = ScriptWithStrings([(0, "op", 0x52, [5, 30]), (6, "op", 0x52, [2, 60])], {})
        chapter_assets.refuse_a_wordless_balloon_with_no_row({"one": script}, [{"kind": 5}, {"kind": 2}])
        with self.assertRaisesRegex(chapter_assets.ChapterBakeError, "kind 2 in one"):
            chapter_assets.refuse_a_wordless_balloon_with_no_row({"one": script}, [{"kind": 5}])

    def test_sized_oval_descriptions_orient_the_tail_and_keep_the_template_untouched(self):
        template = {
            "name": "oval_bubble",
            "source": "src.tex",
            "width": 332,
            "height": 108,
            "parts": [
                {"crop": [0, 0, 96, 96], "x": 287, "y": 0, "width": 45, "height": 45},
                {"crop": [0, 0, 96, 96], "x": 0, "y": 0, "width": 45, "height": 45, "flip_x": True},
                {"crop": [0, 0, 96, 96], "x": 287, "y": 45, "width": 45, "height": 45, "flip_y": True},
                {"crop": [0, 0, 96, 96], "x": 0, "y": 45, "width": 45, "height": 45, "flip_x": True, "flip_y": True},
                {"crop": [8, 440, 16, 16], "x": 45, "y": 0, "width": 242, "height": 90},
                {"crop": [4, 466, 138, 44], "x": 154, "y": 89, "width": 57, "height": 19},
            ],
        }
        set_desc = {
            "composed_textures": [template],
            "script_balloons": [
                {"kind": 0, "label": "a", "delay": 0, "parts": [{"texture": "oval_bubble", "fits": "bubble_a", "dx": 0, "dy": 0, "after": 0, "grow": 6}]},
                {"kind": 1, "label": "b", "delay": 0, "parts": [{"texture": "oval_bubble", "fits": "bubble_b", "dx": 0, "dy": 0, "after": 0, "grow": 6}]},
            ],
        }
        descriptions, updated = bubble_art.sized_oval_descriptions(set_desc, {"bubble_a": (120, 40), "bubble_b": (120, 80)}, {"bubble_a": ["So long, sister."], "bubble_b": ["That's because", "I put it up."]})
        self.assertEqual(len(descriptions), 2)
        short, _ = bubble_art.sized_oval_descriptions(set_desc, {"bubble_a": (20, 40), "bubble_b": (20, 40)}, {"bubble_a": ["!"], "bubble_b": ["..."]})
        self.assertTrue(all(entry["width"] % 4 == 0 and entry["height"] % 4 == 0 for entry in descriptions + short))
        self.assertTrue(descriptions[0]["parts"][-1].get("flip_x"))
        self.assertFalse(descriptions[1]["parts"][-1].get("flip_x"))
        self.assertAlmostEqual(descriptions[0]["width"], 332.5, delta=bubble_art.OVAL_WIDTH_STEP)
        self.assertEqual([entry["height"] for entry in descriptions], [108, 144])
        self.assertEqual([balloon["parts"][0]["dy"] for balloon in updated], [0, bubble_art.OVAL_MORE_LINES_LIFT])
        self.assertTrue(all(part["width"] == 45 for entry in descriptions for part in entry["parts"][:4]))
        self.assertEqual(set_desc["script_balloons"][0]["parts"][0]["texture"], "oval_bubble")
        self.assertNotIn("fits", updated[0]["parts"][0])

    def test_an_oval_is_as_wide_as_the_walkthrough_draws_it_and_never_narrower_than_its_text(self):
        for words, measured in (("It's done.", 243), ("I'm on my way.", 302), ("So long, sister.", 333), ("You hear something?", 378)):
            self.assertAlmostEqual(bubble_art.oval_width([words], 100), measured, delta=bubble_art.OVAL_WIDTH_STEP)
        self.assertGreaterEqual(bubble_art.oval_width(["WWWWWWWW"], 400), 400 + 2 * bubble_art.OVAL_LEAST_SIDE_MARGIN)

    def test_split_at_automatic_pages_splits_mid_entry_auto_pf(self):
        raw = 'First.<TRCK paragraph_end />\r\n<TRCK auto_pf time="100" />\r\nSecond.<TRCK paragraph_end />'
        self.assertEqual(message_file.split_at_automatic_pages(raw), ['First.<TRCK paragraph_end />\r\n<TRCK auto_pf time="100" />', 'Second.<TRCK paragraph_end />'])


if __name__ == "__main__":
    unittest.main()
