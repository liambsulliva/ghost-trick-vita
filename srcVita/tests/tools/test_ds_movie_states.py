import os
import random
import struct
import unittest

import chapter_assets
import ds_effect_movies
import ds_effects
import ds_movie_states
import ds_textures
import effect_file
import test_ds_effect_movies as synthetic

SRC_VITA = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
DENKI = 170
BATIBATI = 216
STEPS_WALKED = 3000
NAMES = (b"go", b"child", b"loop", b"loopStart", b"Status", b"Flag")
GO, CHILD, LOOP, LOOP_START, STATUS, FLAG = range(6)
WHITE = (31, 31, 31)


def own(index):
    return (4, 6, index)


def number(value):
    return (1, 0, value)


def op(code, *args):
    return bytes([code, 0, len(args), 0]) + b"".join(struct.pack("<BBHi", kind, table, 0, value) for kind, table, value in args)


def set_variable(name, value):
    return op(effect_file.OP_PUSH, own(name), number(value)) + op(effect_file.OP_SET_VARIABLE)


def script(frame, actions, name=-1, flags=1):
    return struct.pack("<iii", frame, name, flags) + actions + bytes(4)


def item(slot, character, name=-1):
    record = bytearray(synthetic.item(slot, character, 1, synthetic.IDENTITY, WHITE, 100))
    struct.pack_into("<h", record, 6, name)
    return bytes(record)


def looping_movie(loop_actions):
    drawn = [item(0, 2)]
    child = synthetic.sprite_with_scripts(3, [synthetic.frame([]), synthetic.frame(drawn, GO), synthetic.frame([])], [
        script(0, set_variable(FLAG, 0) + op(effect_file.OP_STOP)), script(1, set_variable(FLAG, 1)), script(2, set_variable(FLAG, 0) + op(effect_file.OP_STOP))])
    call = op(effect_file.OP_PUSH, number(0), own(LOOP)) + op(effect_file.OP_CALL_FUNCTION) + op(effect_file.OP_POP)
    root = synthetic.sprite_with_scripts(0, [synthetic.frame([item(0, 3, CHILD)]), synthetic.frame([item(0, 3, CHILD)], LOOP_START), synthetic.frame([item(0, 3, CHILD)])], [
        script(0, set_variable(STATUS, 0)), script(0, loop_actions, LOOP, 4), script(1, call), script(2, call + op(effect_file.OP_GOTO_LABEL, number(LOOP_START)) + op(effect_file.OP_PLAY))])
    data = synthetic.movie([synthetic.shape(2, (0, 8, 0, 4), 1, synthetic.IDENTITY)], [root, child], NAMES)
    return synthetic.effect(data, [synthetic.texture(8, 4, (255, 255, 255))])


START_CHILD = op(effect_file.OP_PUSH, own(GO), number(1), (4, 4, CHILD)) + op(effect_file.OP_GET_VARIABLE) + op(effect_file.OP_PUSH, (4, 5, 0x8000)) + op(effect_file.OP_CALL_METHOD) + op(effect_file.OP_POP)
CHILD_IS_RESTING = op(effect_file.OP_PUSH, (4, 4, CHILD)) + op(effect_file.OP_GET_VARIABLE) + op(effect_file.OP_PUSH, own(FLAG)) + op(ds_movie_states.OP_GET_MEMBER) + op(effect_file.OP_PUSH, number(0)) + op(effect_file.OP_EQUALS)
REMOVE_ITSELF = op(effect_file.OP_PUSH, number(0), number(0), (4, 5, 0x8005)) + op(effect_file.OP_CALL_METHOD) + op(effect_file.OP_POP)


def unless(condition, skipped):
    return condition + op(effect_file.OP_NOT) + op(effect_file.OP_IF, number(skipped))


def rolls_zero(sides):
    return op(effect_file.OP_PUSH, number(sides)) + op(effect_file.OP_RANDOM) + op(effect_file.OP_PUSH, number(0)) + op(effect_file.OP_EQUALS)


def baked(data):
    lines, _ = ds_effect_movies.bake_movie({"effect": "test"}, data, 1)
    jumps = [tuple(map(int, line.split()[1:])) for line in lines if line.startswith("fxjump")]
    shown = [line.split()[2] == "1" for line in lines if line.startswith("fxframe")]
    return lines[0].split(), jumps, shown


class OwnLoopTests(unittest.TestCase):
    def test_a_movie_that_waits_on_a_roll_loops_on_a_blank_frame(self):
        header, jumps, shown = baked(looping_movie(unless(CHILD_IS_RESTING, 13) + unless(rolls_zero(5), 5) + START_CHILD))
        self.assertEqual(shown, [False, True])
        self.assertEqual(jumps, [(0, 1, 2, 5), (0, 0, 0, 0), (1, 0, 0, 0)])
        self.assertEqual(header[3], "1")

    def test_a_movie_that_removes_itself_ends(self):
        status_is_zero = op(effect_file.OP_PUSH, own(STATUS)) + op(effect_file.OP_GET_VARIABLE) + op(effect_file.OP_PUSH, number(0)) + op(effect_file.OP_EQUALS)
        starts_once = unless(status_is_zero, 8) + START_CHILD + set_variable(STATUS, 1) + op(effect_file.OP_JUMP, number(11))
        header, jumps, shown = baked(looping_movie(starts_once + unless(CHILD_IS_RESTING, 3) + REMOVE_ITSELF))
        self.assertEqual(shown, [False, True, False, False])
        self.assertEqual(jumps, [])
        self.assertEqual(header[3], "0")

    def test_a_script_the_converter_cannot_follow_is_refused(self):
        with self.assertRaises(ds_effect_movies.EffectMovieRefused):
            baked(looping_movie(op(0x0A)))

    def test_a_roll_with_three_ways_on_is_refused(self):
        with self.assertRaises(ds_movie_states.MovieScriptRefused):
            ds_movie_states.usual_and_rare(["a", "a", "b", "c"])


@unittest.skipUnless(os.path.isfile(synthetic.ROM_PATH), "needs the cartridge")
class CartridgeLoopTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import ds_rom
        with ds_rom.DsRom(synthetic.ROM_PATH) as rom:
            cls.effects = ds_effects.EffectPack(ds_textures.TexturePack(rom.read_file(ds_textures.PACK_PATH)).pack)
            cls.arm9 = chapter_assets.read_arm9(rom)

    def movie(self, effect_id):
        data = self.effects.effect_bytes(chapter_assets.effect_kind_of(self.arm9, effect_id))
        start, end = ds_effects.item_offsets(data)[ds_effects.SCRIPT_ITEM]
        return ds_effect_movies.read_movie(data[start + ds_effects.ITEM_HEADER_SIZE:end])

    def test_the_frames_and_jumps_play_what_the_scripts_play(self):
        for effect_id in (DENKI, BATIBATI):
            movie = self.movie(effect_id)
            sprites = {sprite["sprite_id"]: sprite for sprite in movie["sprites"]}
            root = sprites[ds_effect_movies.ROOT_SPRITE]
            named = {item["name"]: sprites[item["character"]] for item in root["frames"][0]["items"]}
            frames, jumps, after_last = ds_movie_states.expand(root, sprites)
            self.assertEqual(after_last, "loop" if effect_id == DENKI else "end")
            pictures = [tuple(sorted((item["name"], item["play_frame"]) for item in frame["items"] if named[item["name"]]["frames"][item["play_frame"]]["items"])) for frame in frames]
            dice = random.Random(effect_id)
            state = ((0, False, ()), tuple((name, (0, False, ())) for name in sorted(named)))
            place = None
            seen = set()
            for _ in range(STEPS_WALKED):
                roll = dice.randrange(60)
                shown, state, sides = ds_movie_states.step_from(root, named, state, roll)
                if place is None:
                    place = 0
                else:
                    rows = [jump for jump in jumps if jump["frame"] == place]
                    taken = next((jump for jump in rows if jump["condition"] == effect_file.JUMP_ALWAYS or (sides == jump["value"] and roll % sides == 0)), None)
                    place = taken["target"] if taken else place + 1
                if state is None:
                    self.assertEqual(place, len(frames) - 1)
                    break
                self.assertEqual(pictures[place], ds_movie_states.visible(shown, named), (effect_id, place))
                seen.add(place)
            self.assertGreaterEqual(len(seen), len(frames) - 1, effect_id)

    def test_batibati_plays_its_three_bursts_in_order_and_ends(self):
        lines, pages = ds_effect_movies.bake_movie({"effect": "test"}, self.effects.effect_bytes(chapter_assets.effect_kind_of(self.arm9, BATIBATI)), 1)
        drawn = "".join("#" if line.split()[2] == "1" else "." for line in lines if line.startswith("fxframe"))
        self.assertEqual(drawn, ".####.##." + "#" * 15 + "..")
        self.assertEqual(len(pages), 1)


if __name__ == "__main__":
    unittest.main()
