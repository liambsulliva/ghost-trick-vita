import os
import struct
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools", "assets"))

import chapter_assets
import read_ahead
import synthetic_files


def write(folder, name, text):
    with open(os.path.join(folder, name), "w") as output:
        output.write(text)


class ReadAheadTest(unittest.TestCase):
    def test_art_plan_joins_parts_and_keeps_only_rare_acts_per_visit(self):
        with tempfile.TemporaryDirectory() as folder:
            part0 = os.path.join(folder, "part_00.txt")
            part1 = os.path.join(folder, "part_01.txt")
            write(folder, "part_00.txt", "\n".join([
                "5\tmark script_begun first",
                "10\tmark act_begun rare_act",
                "12\tart ball_00",
                "20\tmark act_begun loop_act",
                "21\tmark act_begun loop_act",
                "22\tmark act_begun loop_act",
                "23\tmark act_begun loop_act",
            ]) + "\n")
            write(folder, "part_01.txt", "\n".join([
                "30\tart hand_00",
                "100\tmark script_begun second",
                "105\tmark act_begun loop_act",
                "110\tart cup_00",
                "112\tsound gim_046",
                "113\tmusic bgm32_new",
            ]) + "\n")
            plan = read_ahead.art_plan_text([part0, part1])
        self.assertEqual(plan, "\n".join([
            "scene 5 first",
            "act 10 rare_act",
            "art 12 ball_00",
            "art 30 hand_00",
            "scene 100 second",
            "act 105 loop_act",
            "art 110 cup_00",
            "sound 112 gim_046",
            "music 113 bgm32_new",
        ]) + "\n")

    def test_each_script_and_each_root_names_the_next_script_with_animations_the_replay_played(self):
        with tempfile.TemporaryDirectory() as folder:
            for name in ("first", "second"):
                write(folder, name + ".motions", "motion 1a2b t_ball 1\n")
            write(folder, "cues.tsv", "\n".join([
                "0\tmark script_begun route",
                "5\tmark script_begun st01-st01_root",
                "10\tmark script_begun first",
                "50\tmark script_begun first",
                "90\tmark script_begun st01-st01_root",
                "92\tmark script_begun chapter",
                "95\tmark script_begun second",
                "150\tmark script_begun phone",
                "200\tmark script_begun first",
            ]) + "\n")
            nexts = read_ahead.next_scripts_from_cues(os.path.join(folder, "cues.tsv"), folder)
        self.assertEqual(nexts, {"first": "second", "second": "first", "route": "first", "st01-st01_root": "first", "chapter": "second", "phone": "first"})

    def test_each_root_names_the_first_scene_for_the_chapter_mark_it_began_at(self):
        with tempfile.TemporaryDirectory() as folder:
            for name in ("first", "second"):
                write(folder, name + ".motions", "motion 1a2b t_ball 1\n")
            write(folder, "cues.tsv", "\n".join([
                "0\tchapter_mark 0",
                "0\tmark script_begun route",
                "5\tchapter_mark 0",
                "5\tmark script_begun st05_root",
                "10\tchapter_mark 0",
                "10\tmark script_begun first",
                "90\tchapter_mark 1",
                "90\tmark script_begun st05_root",
                "95\tchapter_mark 1",
                "95\tmark script_begun second",
                "150\tchapter_mark 1",
                "150\tmark script_begun st05_root",
                "155\tchapter_mark 1",
                "155\tmark script_begun first",
            ]) + "\n")
            nexts = read_ahead.next_scripts_by_chapter_mark(os.path.join(folder, "cues.tsv"), folder)
        self.assertEqual(nexts, {"route": {0: "first"}, "st05_root": {0: "first", 1: "second"}})
        self.assertEqual(read_ahead.ahead_text("first", nexts["st05_root"]), "next first\nnext_for 0 first\nnext_for 1 second\n")

    def test_the_plan_names_the_next_script(self):
        self.assertEqual(read_ahead.ahead_text("second"), "next second\n")
        self.assertEqual(read_ahead.ahead_text(), "")

    def test_a_bundle_holds_each_motion_animation_once_in_order(self):
        with tempfile.TemporaryDirectory() as folder:
            scripts = os.path.join(folder, "scripts")
            animations = os.path.join(folder, "animations")
            os.makedirs(scripts)
            os.makedirs(animations)
            write(scripts, "scene.motions", "motion 1a2b t_ball 1\nmotion 3c4d t_hand 1\nmotion 5e6f t_ball 2\n")
            write(animations, "t_ball.anim", "animation t_ball\nloops 1\n")
            write(animations, "t_hand.anim", "animation t_hand\nloops 0")
            self.assertEqual(read_ahead.bundle_text(scripts, animations, "scene"), "animation t_ball\nloops 1\nanimation t_hand\nloops 0\n")

    def test_a_bundle_holds_the_lights_its_script_makes(self):
        class_id, (light, _, _) = next(iter(chapter_assets.PASSING_LIGHTS.items()))
        words = [chapter_assets.FREE_UNIT_OP, class_id & 0xffff, class_id >> 16, 0, 0]
        code = struct.pack("<%dH" % len(words), *words)
        header = synthetic_files.SCRIPT_ID + struct.pack("<IIII", 0, len(code), 2, 4)
        with tempfile.TemporaryDirectory() as folder:
            write(folder, "scene.motions", "motion 1a2b t_ball 1\n")
            write(folder, "t_ball.anim", "animation t_ball\n")
            write(folder, light + ".anim", "animation %s\n" % light)
            with open(os.path.join(folder, "scene.lmg"), "wb") as output:
                output.write(header.ljust(synthetic_files.SCRIPT_CODE_START, b"\0") + code + b"\0" * 6)
            self.assertEqual(read_ahead.bundle_text(folder, folder, "scene"), "animation t_ball\nanimation %s\n" % light)


if __name__ == "__main__":
    unittest.main()
