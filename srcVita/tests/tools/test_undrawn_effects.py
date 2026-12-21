import os
import sys
import unittest
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check_undrawn_effects


class UndrawnEffectsTest(unittest.TestCase):
    def test_a_spawned_effect_with_no_row_and_not_named_fails(self):
        found = check_undrawn_effects.problems({4: "a.lmg", 6: "b.lmg", 300: "c.lmg"}, {4}, {6}, set())
        self.assertEqual(len(found), 1)
        self.assertIn("effect 300", found[0])

    def test_a_named_effect_that_gained_a_row_fails_so_the_list_stays_true(self):
        found = check_undrawn_effects.problems({4: "a.lmg", 6: "b.lmg"}, {4, 6}, {6}, set())
        self.assertEqual(len(found), 1)
        self.assertIn("has a row now", found[0])

    def test_every_spawned_effect_drawn_or_named_passes(self):
        self.assertEqual(check_undrawn_effects.problems({4: "a.lmg", 6: "b.lmg"}, {4}, {6}, set()), [])

    def test_a_set_made_without_the_cartridge_passes_and_a_half_drawn_one_fails(self):
        spawned = {4: "a.lmg", 6: "b.lmg", 9: "c.lmg"}
        self.assertEqual(check_undrawn_effects.problems(spawned, {4}, set(), {6, 9}), [])
        self.assertEqual(check_undrawn_effects.problems(spawned, {4, 6, 9}, set(), {6, 9}), [])
        found = check_undrawn_effects.problems(spawned, {4, 6}, set(), {6, 9})
        self.assertEqual(len(found), 1)
        self.assertIn("effect 9", found[0])

    def test_the_two_lists_do_not_overlap(self):
        self.assertFalse(check_undrawn_effects.DRAWN_FROM_THE_CARTRIDGE & check_undrawn_effects.CLASS_EFFECTS_NOT_PORTED)

    def test_a_table_without_art_fails_unless_the_package_leaves_it_out(self):
        missing = [("st03-a", "onlycore_000"), ("st04-st04_game003_Expand", "st04_nabe_000"), ("st04-st04_game004_Expand", "st04_nabe_000"), ("st14-b", "st14_levlamp_00a")]
        found = check_undrawn_effects.table_problems(missing)
        self.assertEqual(len(found), 2)
        self.assertIn("st04_nabe_000 in st04-st04_game003_Expand", found[0])
        self.assertIn("st14_levlamp_00a", found[1])

    def test_folder_of_stem_handles_wait_and_stage_prefix_variants(self):
        import chapter_assets

        folders = {
            "st04_bigniku_000": "a",
            "st04_tsyatsu": "b",
            "st05_tendoor_000": "c",
            "st06_sofa_000": "d",
            "st14_02lamp_000": "e",
        }
        self.assertEqual(chapter_assets.folder_of_stem("BIG_niku_wait", folders), "st04_bigniku_000")
        self.assertEqual(chapter_assets.folder_of_stem("Tsyatsu_wait", folders), "st04_tsyatsu")
        self.assertEqual(chapter_assets.folder_of_stem("st05_tendoor_wait", folders), "st05_tendoor_000")
        self.assertEqual(chapter_assets.folder_of_stem("st06_sofa", folders), "st06_sofa_000")
        self.assertEqual(chapter_assets.folder_of_stem("sr14_02lamp_000", folders), "st14_02lamp_000")
        self.assertEqual(chapter_assets.folder_of_stem("st06_Sofa_00b", folders), "st06_sofa_000")
        self.assertIsNone(chapter_assets.folder_of_stem("st06_sofa_001", folders))

    def test_two_folders_with_one_name_keep_their_own_art(self):
        import chapter_assets

        lists = {"with_art": "charfiles/2D/st04/nabe/st04_nabe_000/st04_nabe_000.user", "empty": "charfiles/2D/st04/2d/st04_nabe_000/st04_nabe_000.user"}

        class FakeScript:
            tables = [(16, 24, [(16, chapter_assets.TAG_BEGIN, [4038, 0]), (22, "frame", [3, 4])])]

            def __init__(self, name):
                self.name = name

            def list_name(self):
                return self.name

            def table_name_at(self, offset):
                return "st04_nabe_000"

        packs = mock.Mock()
        packs.read = lambda path: path
        for order in (("with_art", "empty"), ("empty", "with_art")):
            with mock.patch.object(chapter_assets, "read_list_or_nothing", side_effect=lambda _, kind, name: [(1, lists[name])]), \
                    mock.patch.object(chapter_assets.resource_list, "pack_path_of", side_effect=lambda path: path), \
                    mock.patch.object(chapter_assets.timeline_file, "has_frames", side_effect=lambda data: "/nabe/" in data):
                animations, tables, unresolved = chapter_assets.resolve_tables(packs, {name: FakeScript(name) for name in order})
            self.assertEqual([row["timeline"] for row in animations], [lists["with_art"]])
            self.assertEqual(tables["with_art"], {"st04_nabe_000": animations[0]["name"]})
            self.assertEqual(tables["empty"], {})
            self.assertEqual(unresolved, ["st04_nabe_000"])


if __name__ == "__main__":
    unittest.main()
