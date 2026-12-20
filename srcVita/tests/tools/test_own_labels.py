import operator
import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools", "assets"))
import synthetic_files
import chapter_assets
import ds_set_text
import message_file
import own_labels
import remaster_scripts
import script_assets

CHAPTER_2 = "st06/st06_game001_Expand.xml"
CHAPTER_3 = "st06/st06_game002_Expand.xml"


class ScriptWithLabels(chapter_assets.Script):
    def __init__(self, op, labels):
        self.strings = dict(enumerate(labels))
        self.operations = [(0, "op", op, [index, 0, 0, 60]) for index in self.strings]


class FakePacks:
    def __init__(self, files):
        self.files = files

    def read(self, path):
        return self.files[path]


class RowNameTests(unittest.TestCase):
    def test_a_script_with_its_own_words_gets_its_own_row(self):
        names = own_labels.RowNames(operator.eq)
        self.assertEqual(names.name_for("monologue", CHAPTER_2, "Still no peace"), "monologue")
        self.assertEqual(names.name_for("monologue", CHAPTER_3, "Lynne is in danger"), "monologue-st06_game002")
        self.assertEqual(names.name_for("monologue", "st06/st06_game003_Expand.xml", "Still no peace"), "monologue")
        self.assertEqual(own_labels.label_of("monologue-st06_game002"), "monologue")

    def test_a_label_the_row_name_cannot_hold_is_refused(self):
        for label in ("a-b", "a" * 20):
            with self.assertRaises(own_labels.OwnLabelError):
                own_labels.own_row_name(label, CHAPTER_2)

    def test_the_check_fails_on_a_script_that_would_print_another_script_s_words(self):
        wanted = [("monologue", CHAPTER_2, "Still no peace"), ("monologue", CHAPTER_3, "Lynne is in danger")]
        rows = {"monologue": "Still no peace"}
        with self.assertRaisesRegex(own_labels.OwnLabelError, "monologue in st06_game002"):
            own_labels.check_every_script_finds_its_text(rows, wanted, operator.eq)
        rows["monologue-st06_game002"] = "Lynne is in danger"
        own_labels.check_every_script_finds_its_text(rows, wanted, operator.eq)


class RemasterTextTests(unittest.TestCase):
    def packs(self):
        def pages(english, other):
            return synthetic_files.message_file_bytes([("a_mes", [other, english])])
        return FakePacks({"one": pages("Hush!", "Chut !"), "same": pages("Hush!", "Chut !"), "abroad": pages("Hush!", "Silence !")})

    def test_the_same_words_in_every_language_share_one_row(self):
        texts = chapter_assets.RemasterTexts(self.packs(), synthetic_files.FAKE_TEXT_KEY)
        self.assertTrue(texts.are_the_same([("one", "a_mes")], [("same", "a_mes")]))

    def test_words_that_differ_in_one_language_only_still_differ(self):
        texts = chapter_assets.RemasterTexts(self.packs(), synthetic_files.FAKE_TEXT_KEY)
        self.assertFalse(texts.are_the_same([("one", "a_mes")], [("abroad", "a_mes")]))

    def test_a_label_in_two_files_comes_from_the_file_that_holds_the_script_s_other_labels(self):
        pages = {"both": {"7500": {(0, ""): "x"}, "7900": {(0, ""): "y"}}, "wall": {"7500": {(0, ""): "w"}}, "talk": {"7900": {(0, ""): "t"}}}
        self.assertEqual(chapter_assets.entries_of_a_script(pages, ["both", "wall"])["both"], [("7500", "x")])
        self.assertEqual(chapter_assets.entries_of_a_script(pages, ["both", "talk"])["both"], [("7900", "y")])
        self.assertEqual(chapter_assets.entries_of_a_script(pages)["both"], [("7500", "x")])


class PageNameTests(unittest.TestCase):
    def test_pages_added_between_two_others_are_kept_in_the_file_s_order(self):
        names = ["st02_0000_m02_0110_00a", "st02_0000_m02_0110_00", "st02_0000_m02_0110_01", "st02_0000_m02_0110_01a", "st02_0000_m02_0110_01_2"]
        packs = FakePacks({"st02_0000.msg.22": synthetic_files.message_file_bytes([(name, ["", name]) for name in names])})
        entries = chapter_assets.entries_of_a_script(chapter_assets.files_by_label(packs, synthetic_files.FAKE_TEXT_KEY, ["st02_0000.msg.22"]))
        self.assertEqual([name[-5:] for _, name in entries["m02_0110"]], ["0_00a", "10_00", "10_01", "0_01a", "_01_2"])
        self.assertEqual(list(entries), ["m02_0110"])

    def test_the_android_scripts_read_the_same_names(self):
        self.assertEqual(remaster_scripts.label_of_entry("st02_0000.msg.22", "st02_0000_m02_0110_01a"), "m02_0110")

    def test_a_talk_shorter_than_its_page_count_stops_the_bake(self):
        counts = {"a_00": {"MesChain": 3}, "a_01": {"MesChain": -1}, "a_01a": {"MesChain": -1}, "b_00": {"MesChain": -1}}
        chapter_assets.check_every_page_is_there("file", {"a": ["a_00", "a_01", "a_01a"], "b": ["b_00"]}, counts)
        with self.assertRaisesRegex(chapter_assets.ChapterBakeError, "a has 2 of 3"):
            chapter_assets.check_every_page_is_there("file", {"a": ["a_00", "a_01"], "b": ["b_00"]}, counts)


class GroupCountTests(unittest.TestCase):
    def test_a_script_s_groups_are_checked_against_its_own_row(self):
        lines = {"monologue": {"paragraphs": [[], []]}, "monologue-st06_game002": {"paragraphs": [[]]}}
        cues = "message monologue\npage 0 0 1\n"
        script_assets.check_group_counts(cues, lines, CHAPTER_3)
        with self.assertRaises(script_assets.ScriptBakeError):
            script_assets.check_group_counts(cues, lines, CHAPTER_2)


if __name__ == "__main__":
    unittest.main()
