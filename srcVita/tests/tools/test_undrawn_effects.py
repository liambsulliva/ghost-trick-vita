import os
import sys
import unittest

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


if __name__ == "__main__":
    unittest.main()
