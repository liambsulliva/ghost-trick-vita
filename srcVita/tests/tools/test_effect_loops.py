import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools", "assets"))

import effect_file


def playback(frame_count, loop_start, after_last="loop", jumps=()):
    return {"frame_count": frame_count, "loop_start": loop_start, "after_last": after_last, "jumps": list(jumps)}


class EffectLoopTest(unittest.TestCase):
    def test_a_loop_that_ends_before_the_last_frame_jumps_back(self):
        self.assertEqual(effect_file.loop_jump_rows(playback(293, 5), 349), [{"frame": 292, "condition": effect_file.JUMP_ALWAYS, "value": 0, "target": 5}])

    def test_a_loop_over_the_whole_movie_needs_no_jump(self):
        self.assertEqual(effect_file.loop_jump_rows(playback(349, 5), 349), [])

    def test_a_loop_to_a_later_frame_stays_a_plain_loop(self):
        self.assertEqual(effect_file.loop_jump_rows(playback(166, 194), 200), [])

    def test_a_movie_that_ends_gets_no_jump(self):
        self.assertEqual(effect_file.loop_jump_rows(playback(20, None, "end"), 30), [])

    def test_the_jumps_a_movie_describes_are_kept(self):
        jumps = [{"frame": 3, "condition": effect_file.JUMP_ONE_TIME_IN, "value": 2, "target": 1}]
        self.assertEqual(effect_file.loop_jump_rows(playback(10, 0, "loop", jumps), 30), jumps)


IDENTITY = (1.0, 1.0, 0.0, 0.0, 0.0, 0.0)


def item(character, matrix=IDENTITY, kind="shape", alpha=1.0):
    return {"character": character, "character_kind": kind, "matrix": matrix, "rgba": (1.0, 1.0, 1.0, alpha)}


def movie_frames(labels, length, items=()):
    return [{"label": labels.get(index, ""), "items": list(items)} for index in range(length)]


def main_sprite(labels, length, scripts=(), items=()):
    return {"sprite_id": 0, "fps": 60, "frames": movie_frames(labels, length, items), "scripts": [{"frame": frame, "calls": [{"name": name, "args": []}], "rows": []} for frame, name in scripts]}


class EffectFinishTest(unittest.TestCase):
    def test_a_finish_runs_to_the_end_or_to_where_the_movie_removes_itself(self):
        labels = {"finish": 4}
        self.assertEqual(effect_file.finish_span(main_sprite({2: "finish"}, 6), labels, 2.0, 12), (4, 11))
        self.assertEqual(effect_file.finish_span(main_sprite({2: "finish"}, 6, [(1, "stop"), (3, "removeMovieClip")]), labels, 2.0, 12), (4, 7))
        self.assertIsNone(effect_file.finish_span(main_sprite({}, 6), {}, 2.0, 12))

    def test_a_sheet_that_stops_before_the_finish_is_held_through_it(self):
        self.assertEqual(effect_file.frames_the_movie_reaches(main_sprite({2: "finish"}, 60), 2), 60)
        self.assertEqual(effect_file.frames_the_movie_reaches(main_sprite({1: "finish"}, 60), 2), 2)
        self.assertEqual(effect_file.frames_the_movie_reaches(main_sprite({}, 60), 2), 2)


class SheetLongerThanItsMovieTest(unittest.TestCase):
    def played(self, cells, movie_length, offsets=((224.0, 168.0), (0.0, 0.0))):
        return effect_file.cells_the_movie_plays({"frame_cells": cells, "offsets": offsets}, movie_length)

    def test_blank_cells_after_the_last_movie_frame_are_not_played(self):
        self.assertEqual(self.played([0] * 210 + [1] * 2, 210), [0] * 210)
        self.assertEqual(self.played([0] * 122 + [1] * 92, 61), [0] * 122)

    def test_part_of_one_more_step_is_not_played(self):
        self.assertEqual(self.played([0] * 19, 18), [0] * 18)
        self.assertEqual(self.played([0] * 132, 65), [0] * 130)

    def test_a_sheet_that_fits_its_movie_keeps_its_blank_end(self):
        self.assertEqual(self.played([0] * 3 + [1], 4), [0] * 3 + [1])
        self.assertEqual(self.played([0] * 6 + [1] * 2, 4), [0] * 6 + [1] * 2)

    def test_a_sheet_that_follows_no_step_of_its_movie_is_left_alone(self):
        self.assertEqual(self.played([0] * 69 + [1], 27), [0] * 69 + [1])
        self.assertEqual(self.played([0] * 10 + [1], 20), [0] * 10 + [1])

    def test_a_sheet_with_no_offsets_has_no_blank_cells(self):
        self.assertEqual(self.played([0] * 5, 3, ((0.0, 0.0),)), [0] * 5)


class SheetWithoutOffsetsTest(unittest.TestCase):
    def rect_of(self, shape, items, cell, sprites=()):
        main = main_sprite({}, 1, items=items)
        timeline = {"sprites": [main] + list(sprites), "shapes": {2: {"rect": shape}}}
        return effect_file.rect_on_placed_shapes(timeline, main, cell)

    def test_art_is_centred_on_the_shapes_the_timeline_places(self):
        mirrored = (1.0, -1.0, 0.0, 0.0, 0.0, 112.0)
        self.assertEqual(self.rect_of((-2, 126, -82, -2), [item(2, (1.0, 1.0, 0.0, 0.0, 0.0, 80.0)), item(2, mirrored)], (257, 393)), (-130.25, -98.25, 128.5, 196.5))

    def test_art_too_wide_for_its_shapes_was_drawn_at_four_texels(self):
        self.assertEqual(self.rect_of((64, 192, 80, 112), [item(2)], (431, 58)), (-53.875, -7.25, 107.75, 14.5))

    def test_a_shape_inside_a_sprite_uses_both_matrices(self):
        inner = dict(main_sprite({}, 1, items=[item(2)]), sprite_id=3)
        self.assertEqual(self.rect_of((-4, 4, -4, 4), [item(3, (2.0, 2.0, 0.0, 0.0, 28.0, 96.0), "sprite")], (32, 32), [inner]), (-108.0, -8.0, 16.0, 16.0))

    def test_a_cell_the_size_of_the_stage_covers_it(self):
        self.assertEqual(self.rect_of((0, 128, 0, 192), [item(2)], (512, 384)), (-128.0, -96.0, 256.0, 192.0))



class BranchesToTheLastFrameTest(unittest.TestCase):
    def script(self, frame, rows):
        return {"frame": frame, "calls": [], "rows": rows}

    def test_a_pick_the_converter_cannot_read_falls_through_to_the_first_branch(self):
        scripts = [self.script(0, effect_file.UNRESOLVED), self.script(10, [(effect_file.JUMP_ALWAYS, 0, ("goto", "end"))]), self.script(24, [(effect_file.JUMP_ALWAYS, 0, ("goto", "end"))])]
        rows = effect_file.movie_jumps(scripts, {"end": 194}, 2.0, 196)
        self.assertEqual([(row["frame"], row["target"]) for row in rows], [(21, 194), (49, 194)])

    def test_a_movie_that_sends_every_branch_to_its_last_frame_has_ended(self):
        jumps = [{"frame": 21, "condition": effect_file.JUMP_ALWAYS, "value": 0, "target": 194}, {"frame": 49, "condition": effect_file.JUMP_ALWAYS, "value": 0, "target": 194}]
        self.assertTrue(effect_file.jumps_only_reach_the_last_frame(jumps, 194))
        self.assertFalse(effect_file.jumps_only_reach_the_last_frame(jumps + [{"frame": 60, "condition": effect_file.JUMP_ALWAYS, "value": 0, "target": 2}], 194))
        self.assertFalse(effect_file.jumps_only_reach_the_last_frame([{"frame": 3, "condition": effect_file.JUMP_ALWAYS, "value": 0, "target": effect_file.FALL_THROUGH}], 194))


if __name__ == "__main__":
    unittest.main()
