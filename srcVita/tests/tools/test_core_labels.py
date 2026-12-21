import contextlib
import io
import unittest

import core_labels
import pack_files
import script_assets
import synthetic_files

KEY = synthetic_files.FAKE_TEXT_KEY
STYLE = {"font": "font", "pixels_per_em": 20, "color": [255, 255, 255]}
TABLE = {
    "names": {"a0": "???", "a1": "Cot", "a2": "Guitar", "a3": "Guitar", "a4": "Soul", "a5": "Lamp"},
    "actions": {"b1": "Unfold", "b2": "Fold", "b3": "Open"},
    "rows": [["a0", "8001"], ["a1", "b1"], ["a1", "b2"], ["a1", "8000"], ["a2", "8000"], ["a3", "b3"], ["a4", "8000"], ["a5", "b3"]],
    "package_rows": ["DUMMY"] * 8,
}


def id_path(folder, prefix):
    return core_labels.ID_FILE % (folder, prefix)


class FakePacks:
    def __init__(self, files):
        self.files = files
        self.entries = {pack_files.path_hash_key(path): None for path in files}

    def read(self, path):
        return self.files[path]


def packs():
    def entries(pairs):
        return synthetic_files.message_file_bytes([(name, ["ja", text]) for name, text in pairs], key=KEY)
    return FakePacks({
        id_path("st01", "st01"): entries([("st01_id_st01a_gn_03", "Cot"), ("st01_id_st01a_gn_04", "Guitar"), ("st01_id_st01a_gn_05", "Guitar"),
                                          ("st01_id_st01a_acn_03_0", ""), ("st01_id_st01a_acn_03_1", "Unfold"), ("st01_id_st01a_acn_03_2", "Fold"),
                                          ("st01_id_st01a_acn_04_0", "Open"), ("st01_id_st01a_acn_05_0", "open")]),
        id_path("st02", "st02"): entries([("st02_id_st02a_gn_00", "Cot"), ("st02_id_st02a_acn_00_0", "Unfold")]),
        id_path("cmn", "cmn"): entries([("cmn_id_spirit", "Soul")]),
    })


def labels(infos_by_script, table=TABLE):
    printed = io.StringIO()
    with contextlib.redirect_stdout(printed):
        rows, requests = core_labels.message_labels(packs(), KEY, STYLE, infos_by_script, table)
    return {info: (name, action) for info, name, action in rows}, {request["name"]: request for request in requests}, printed.getvalue()


class CoreLabelTests(unittest.TestCase):
    def test_every_state_of_a_core_gets_its_own_action(self):
        rows, requests, _ = labels({"st01/a.xml": [1, 2, 3]})
        self.assertEqual(rows[1], ("core_st01_id_st01a_gn_03", "core_st01_id_st01a_acn_03_1"))
        self.assertEqual(rows[2], ("core_st01_id_st01a_gn_03", "core_st01_id_st01a_acn_03_2"))
        self.assertEqual(rows[3], ("core_st01_id_st01a_gn_03", None))
        self.assertEqual(requests["core_st01_id_st01a_gn_03"]["file"], id_path("st01", "st01"))

    def test_a_label_comes_from_the_stage_that_uses_it(self):
        rows, _, _ = labels({"st02/a.xml": [1]})
        self.assertEqual(rows[1], ("core_st02_id_st02a_gn_00", "core_st02_id_st02a_acn_00_0"))

    def test_two_cores_with_the_same_words_keep_their_own_entries(self):
        rows, _, _ = labels({"st01/a.xml": [4, 5]})
        self.assertEqual(rows[4], ("core_st01_id_st01a_gn_04", None))
        self.assertEqual(rows[5], ("core_st01_id_st01a_gn_05", "core_st01_id_st01a_acn_05_0"))

    def test_the_package_row_picks_between_entries_with_the_same_words(self):
        table = dict(TABLE, package_rows=["DUMMY"] * 4 + ["ST01A_05_CMN_05", "ST01A_04_04_0_04", "DUMMY", "DUMMY"])
        rows, _, _ = labels({"st01/a.xml": [4, 5]}, table)
        self.assertEqual(rows[4], ("core_st01_id_st01a_gn_05", None))
        self.assertEqual(rows[5], ("core_st01_id_st01a_gn_04", "core_st01_id_st01a_acn_04_0"))

    def test_a_package_row_whose_entry_has_other_words_falls_back_to_the_words(self):
        table = dict(TABLE, package_rows=["DUMMY", "ST01A_04_04_0_04"] + ["DUMMY"] * 6)
        rows, _, _ = labels({"st01/a.xml": [1]}, table)
        self.assertEqual(rows[1], ("core_st01_id_st01a_gn_03", "core_st01_id_st01a_acn_03_1"))

    def test_package_row_names(self):
        self.assertEqual(core_labels.entries_of_package_row("ST01A_0E_0E_2_0E"), ("st01", "st01_id_st01a_gn_0e", "st01_id_st01a_acn_0e_2"))
        self.assertEqual(core_labels.entries_of_package_row("ST06_01_CMN_01"), ("st06", "st06_id_st06_gn_01", None))
        self.assertEqual(core_labels.entries_of_package_row("ST01A_00_CMN_CMN"), (None, None, None))

    def test_shared_and_unknown_names(self):
        rows, requests, _ = labels({"st01/a.xml": [6]})
        self.assertEqual(rows[6], ("core_cmn_id_spirit", None))
        self.assertEqual(requests["core_cmn_id_spirit"]["file"], id_path("cmn", "cmn"))
        self.assertEqual(rows[core_labels.NEW_CORE_INFO], (core_labels.UNKNOWN_TEXTURE, None))
        self.assertEqual(requests[core_labels.UNKNOWN_TEXTURE]["literal"], "???")

    def test_a_name_with_no_entry_is_reported_and_left_out(self):
        rows, _, printed = labels({"st01/a.xml": [7]})
        self.assertNotIn(7, rows)
        self.assertIn("Lamp", printed)

    def test_curly_marks_and_line_breaks_still_match(self):
        self.assertEqual(core_labels.plain_words("Chef\u2019s\n Hat"), "chef's hat")

    def test_the_file_is_keyed_by_the_info_row_and_scaled_to_the_screen(self):
        text = script_assets.core_labels_text({"rows": [[463, "name", "fold"], [465, "name", None], [470, "unbaked", None]], "screen_scale": 2.5}, {"name": (60, 10), "fold": (20, 12)})
        self.assertEqual(text, "label 463 name 150 25 fold 50 30 11\nlabel 465 name 150 25 - 0 0 11\n")

    def test_the_longer_line_counts_spaces_and_punctuation(self):
        table = core_labels.load_table()
        rows = [[info, "name", "action"] for info in range(len(table["rows"]))]
        text = script_assets.core_labels_text({"rows": rows}, {"name": (40, 10), "action": (40, 10)})
        self.assertEqual(len(text.splitlines()), len(rows))
        for line, (name, action) in zip(text.splitlines(), table["rows"]):
            words = [table["names"][name], table["actions"].get(action, "")]
            self.assertEqual(int(line.split()[-1]), len(max(words, key=len)))

    def test_the_whole_table_is_words_the_rows_can_reach(self):
        table = core_labels.load_table()
        self.assertEqual(len(table["rows"]), 526)
        entries_of = {}
        for (name, action), package_row in zip(table["rows"], table["package_rows"]):
            stage, name_entry, action_entry = core_labels.entries_of_package_row(package_row)
            if stage is not None:
                self.assertEqual(entries_of.setdefault(name, name_entry), name_entry)
                self.assertEqual(action_entry is None, action == "8000")
                self.assertEqual(entries_of.setdefault(action, action_entry), action_entry)
        self.assertEqual({name for name, _ in table["rows"]}, set(table["names"]))
        self.assertEqual({action for _, action in table["rows"]} - set(table["actions"]), {"8000", "8001"})


if __name__ == "__main__":
    unittest.main()
