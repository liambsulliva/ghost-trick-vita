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


def sheet(keeps_stage_scale, scale):
    return {"keeps_stage_scale": keeps_stage_scale, "scale": scale}


class SheetScaleTest(unittest.TestCase):
    def test_a_sheet_that_keeps_the_stage_scale_draws_two_texels_a_pixel_about_the_stage_middle(self):
        self.assertEqual(effect_file.texels_and_middle(sheet(1, 0.0)), (2.0, (256.0, 192.0)))

    def test_a_scale_of_a_half_draws_four_texels_a_pixel_about_the_middle_of_a_larger_canvas(self):
        self.assertEqual(effect_file.texels_and_middle(sheet(1, 0.5)), (4.0, (512.0, 384.0)))

    def test_a_sheet_that_drops_the_stage_scale_draws_four_texels_a_pixel_about_the_same_middle(self):
        self.assertEqual(effect_file.texels_and_middle(sheet(0, 0.0)), (4.0, (256.0, 192.0)))


if __name__ == "__main__":
    unittest.main()
