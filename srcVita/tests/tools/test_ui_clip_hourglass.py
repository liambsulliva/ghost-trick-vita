import os
import re
import unittest

import ui_clips

SRC_VITA = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
UI_VIEW = os.path.join(SRC_VITA, "src", "app", "script_ui_view.c")
OUTLINE = re.compile(r"outline_cells\[\] = \{(.*?)\n\};", re.DOTALL)
SCREEN_HEIGHT = 544.0


def glass_height():
    with open(UI_VIEW, encoding="utf-8") as source:
        body = OUTLINE.search(source.read()).group(1)
    cells = [[float(number) for number in re.findall(r"-?[0-9]+\.[0-9]+", line)] for line in body.strip().splitlines()]
    return max(cell[6] + cell[5] for cell in cells) - min(cell[6] for cell in cells)


def hourglasses():
    return [(clip["name"], item["tracks"]) for clip in ui_clips.all_clips() for item in clip["elements"] if item["kind"] == "hourglass"]


class UiClipHourglassTest(unittest.TestCase):
    def test_every_clip_hourglass_grows_to_almost_the_whole_screen(self):
        self.assertTrue(hourglasses())
        for name, tracks in hourglasses():
            height = tracks["w"][-1][1] * glass_height()
            self.assertGreater(height, 0.9 * SCREEN_HEIGHT, name)
            self.assertLess(height, SCREEN_HEIGHT, name)

    def test_a_wiping_hourglass_starts_and_ends_just_above_the_screen(self):
        wipes = [(name, tracks) for name, tracks in hourglasses() if name.startswith("TIME_")]
        self.assertEqual(len(wipes), 3)
        for name, tracks in wipes:
            for place in (tracks["y"][0][1], tracks["y"][-1][1]):
                bottom = place + tracks["w"][-1][1] * glass_height() / 2.0
                self.assertLess(bottom, 0.0, name)
                self.assertGreater(bottom, -0.05 * SCREEN_HEIGHT, name)


if __name__ == "__main__":
    unittest.main()
