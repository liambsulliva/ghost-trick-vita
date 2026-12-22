import json
import os
import re
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools", "assets"))
import chapter_assets
import convert_assets
import ds_ghost_looks
import script_assets
import texture_encoder

SRC_VITA = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
GAME_DESCRIPTION = os.path.join(SRC_VITA, "tools", "assets", "game.json")
SOUL_TRANSITION = os.path.join(SRC_VITA, "src", "app", "soul_transition.c")
#* the brightness of the room's art against the PC's main channel there, PC 3:11:33, 6:55:58, 8:58:18 and 8:40:28
PC_ROOM_LEVELS = {
    "red": [(0, 25), (40, 50), (60, 75), (100, 113), (160, 159), (200, 198), (240, 234)],
    "green": [(20, 34), (40, 43), (80, 75), (140, 122), (180, 149), (240, 188)],
    "blue": [(0, 23), (40, 52), (80, 94), (140, 137), (160, 166), (200, 188)],
}


def ramped(pixels, ramp):
    with tempfile.TemporaryDirectory() as folder:
        path = os.path.join(folder, "room.rgba")
        with open(path, "wb") as output:
            output.write(b"".join(bytes(pixel) + b"\xff" for pixel in pixels))
        texture_encoder.apply_soul_ramp(path, len(pixels), 1, ramp)
        with open(path, "rb") as source:
            stored = source.read()
    return [tuple(stored[place:place + 3]) for place in range(0, len(stored), 4)]


class ScriptWithRoomsAndStrings(chapter_assets.Script):
    def __init__(self, rooms, strings):
        self.operations = [(index * 4, "op", chapter_assets.ROOM_OP, [room]) for index, room in enumerate(rooms)]
        self.strings = dict(enumerate(strings))


class GhostPlatesTest(unittest.TestCase):
    def test_only_rooms_of_scripts_naming_a_ghost_get_its_plates(self):
        scripts = {
            "a": ScriptWithRoomsAndStrings([3, 4], ["GameApp", "Exception", "Missile:On"]),
            "b": ScriptWithRoomsAndStrings([5], ["GameApp", "Exception", "Boss:On"]),
            "c": ScriptWithRoomsAndStrings([6], ["GameApp", "Button", "Trick:On"]),
        }
        self.assertEqual(chapter_assets.rooms_of_scripts_naming(scripts, {"Missile:On"}), {3, 4})
        self.assertEqual(chapter_assets.rooms_of_scripts_naming(scripts, {"Boss:On"}), {5})

    def test_each_plate_line_names_the_ghost_variants_or_nothing(self):
        section = {"room_plates": {"3": [["bg_a", 0, 0]], "6": [["bg_b", 0, 0]]}}
        sizes = {"bg_a": (256, 192), "bg_b": (256, 192)}
        soul = {"bg_a": "bg_a-soul", "bg_b": "bg_b-soul"}
        ghosts = {"bg_a": {"missile": "bg_a-soul-missile", "boss": "bg_a-soul-boss"}, "bg_b": {}}
        lines = [line.split() for line in script_assets.rooms_text(section, sizes, soul, ghosts).splitlines() if line.startswith("plate ")]
        self.assertEqual(lines[0][7:], ["bg_a-soul", "bg_a-soul-missile", "bg_a-soul-boss"])
        self.assertEqual(lines[1][7:], ["bg_b-soul", "-", "-"])


class GhostTurnTest(unittest.TestCase):
    def test_a_room_under_the_fine_lines_matches_the_pc_in_every_ghosts_view(self):
        with open(GAME_DESCRIPTION) as source:
            soul_view = json.load(source)["soul_view"]
        with open(SOUL_TRANSITION) as source:
            fine_lines = dict(re.findall(r"#define FINE_LINE_(\w+) (\d+)\n", source.read()))
        share = int(fine_lines["ALPHA"]) / 255.0
        #* half of the rows are bright
        line = int(fine_lines["BRIGHT_CHANNEL"]) / 2.0
        ramps = {"red": soul_view["ramp"], "green": soul_view["ghost_ramps"]["missile"], "blue": soul_view["ghost_ramps"]["boss"]}
        for channel, (color, ramp) in enumerate(ramps.items()):
            grays = [gray for gray, _ in PC_ROOM_LEVELS[color]]
            for (gray, pc), pixel in zip(PC_ROOM_LEVELS[color], ramped([(gray, gray, gray) for gray in grays], ramp)):
                self.assertAlmostEqual(pixel[channel] * (1.0 - share) + line * share, pc, delta=10, msg=(color, gray))
            self.assertEqual(ramped([(0, 0, 0)], ramp), [(0, 0, 0)])

    def test_a_rooms_brightness_weighs_the_colors_as_native_does(self):
        whole = {"white_percent": 100, "dark": "#000000", "bright": "#ffffff"}
        for pixel, weight in zip(ramped([(255, 0, 0), (0, 255, 0), (0, 0, 255)], whole), (306, 601, 117)):
            self.assertAlmostEqual(pixel[0], 255 * weight / 1024.0, delta=1)

    def test_only_soul_red_classes_turn_with_the_ghost(self):
        soul_view = {"owner": "a", "classes": {"0000000a": [0.85, 0.12, 0.07, 1, 0], "0000000b": [0.7, 0.38, 0.03, 1, 1], "0000000c": [0.17, 0.41, 0.66, 1, 1]}}
        flags = {line.split()[1]: line.split()[-1] for line in script_assets.soul_text(soul_view).splitlines() if line.startswith("class ")}
        self.assertEqual(flags, {"0000000a": "1", "0000000b": "0", "0000000c": "0"})

    def test_every_red_class_of_the_game_turns_and_no_other(self):
        game_path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools", "assets", "game.json")
        with open(game_path) as source:
            soul_view = json.load(source)["soul_view"]
        lines = [line.split() for line in script_assets.soul_text(soul_view).splitlines() if line.startswith("class ")]
        self.assertTrue(lines)
        for line in lines:
            red, green, blue = (float(value) for value in line[2:5])
            self.assertEqual(line[-1] == "1", red >= 2 * max(green, blue), line[1])

    def test_classes_native_draws_alike_have_the_same_look(self):
        with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools", "assets", "game.json")) as source:
            classes = json.load(source)["soul_view"]["classes"]
        for part in ("019fc802", "79aa254c"):
            self.assertEqual(classes[part], classes["4080f0cd"])

    def test_a_plain_object_is_painted_by_its_brightness_in_both_sets(self):
        with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools", "assets", "game.json")) as source:
            soul_view = json.load(source)["soul_view"]
        #! native paints every other gimmick with no core by its brightness, so a row for one would hide that look
        native_exceptions = {*ds_ghost_looks.HUMAN_CLASSES, *ds_ghost_looks.CLASSES_THAT_STAY_PLAIN}
        self.assertEqual(sorted(set(soul_view["classes"]) - native_exceptions), [])
        coreless = [line.split() for line in script_assets.soul_text(soul_view).splitlines() if line.startswith("object coreless ")][0]
        self.assertEqual(coreless[6:], ["2", "1"])
        self.assertGreaterEqual(float(coreless[2]), 0.95)
        self.assertLessEqual(max(float(value) for value in coreless[3:5]), 0.12)

    def test_every_named_silhouette_of_the_game_is_flat_and_red_ones_turn(self):
        game_path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools", "assets", "game.json")
        with open(game_path) as source:
            soul_view = json.load(source)["soul_view"]
        self.assertIn("phone_view", soul_view["objects"])
        lines = [line.split() for line in script_assets.soul_text(soul_view).splitlines() if line.startswith("object ")]
        self.assertEqual(len(lines), len(soul_view["objects"]))
        for line in lines:
            red, green, blue = (float(value) for value in line[2:5])
            self.assertEqual(line[6], "2" if line[1] == "coreless" else "1", line[1])
            self.assertEqual(line[7] == "1", red >= 2 * max(green, blue), line[1])

    def test_a_texture_with_ghost_variants_bakes_a_turned_copy_for_each_ghost(self):
        jobs = {}
        convert_assets.add_screen_texture_jobs(jobs, [{"name": "beam", "source": "s", "width": 8, "height": 4, "ghost_variants": True}, {"name": "plain", "source": "p", "width": 8, "height": 4}])
        self.assertEqual(sorted(jobs), ["beam", "beam-boss", "beam-missile", "plain"])
        self.assertNotIn("ghost_variants", jobs["beam"])
        self.assertNotIn("hue_turn", jobs["beam"])
        self.assertEqual(jobs["beam-missile"]["hue_turn"], 120)
        self.assertEqual(jobs["beam-boss"]["hue_turn"], 240)
        self.assertEqual(jobs["beam-boss"]["source"], "s")


if __name__ == "__main__":
    unittest.main()
