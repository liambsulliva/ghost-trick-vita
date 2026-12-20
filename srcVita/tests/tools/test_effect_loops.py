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


if __name__ == "__main__":
    unittest.main()
