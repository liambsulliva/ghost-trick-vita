import json
import os
import unittest

SRC_VITA = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
GAME_DESCRIPTION = os.path.join(SRC_VITA, "tools", "assets", "game.json")
CORNER_CROP = [0, 0, 48, 48]
ART_PIXELS_PER_DS_PIXEL = 1080 / 192
VITA_PIXELS_PER_DS_PIXEL = 2.8125
FLIPS_OF_EVERY_CORNER = {(False, False), (True, False), (False, True), (True, True)}


def box(name):
    with open(GAME_DESCRIPTION, encoding="utf-8") as source:
        return next(entry for entry in json.load(source)["composed_textures"] if entry["name"] == name)


def corners(entry):
    return [part for part in entry["parts"] if part["crop"] == CORNER_CROP]


class RemasteredTalkBoxArtTests(unittest.TestCase):
    def test_every_corner_and_edge_keeps_the_scale_of_the_art(self):
        scale = VITA_PIXELS_PER_DS_PIXEL / ART_PIXELS_PER_DS_PIXEL
        for name in ("talk_box_top", "talk_box_bottom"):
            for part in box(name)["parts"]:
                left, top, width, height = part["crop"]
                if left == 0:
                    self.assertEqual(part["width"], width * scale, name)
                if top == 0:
                    self.assertEqual(part["height"], height * scale, name)

    def test_all_four_corners_are_round(self):
        for name in ("talk_box_top", "talk_box_bottom"):
            flips = {(part.get("flip_x", False), part.get("flip_y", False)) for part in corners(box(name))}
            self.assertEqual(flips, FLIPS_OF_EVERY_CORNER, name)

    def test_the_parts_cover_the_box_once(self):
        for name in ("talk_box_top", "talk_box_bottom"):
            entry = box(name)
            covered = [0] * (entry["width"] * entry["height"])
            for part in entry["parts"]:
                for y in range(part["y"], min(part["y"] + part["height"], entry["height"])):
                    for x in range(part["x"], part["x"] + part["width"]):
                        covered[y * entry["width"] + x] += 1
            self.assertEqual(set(covered), {1}, name)


if __name__ == "__main__":
    unittest.main()
