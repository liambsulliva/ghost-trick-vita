import os
import struct
import sys
import unittest
import zlib
from unittest import mock

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools", "assets"))
import chapter_assets
import convert_assets
import one_screen_scripts
import script_assets

lmg_decode = one_screen_scripts.lmg_decode


def script_of(words, strings):
    code = struct.pack("<%dH" % len(words), *words)
    text = b"\0".join(name.encode() for name in strings) + b"\0"
    text = text + b"\0" * (len(text) % 2)
    labels = struct.pack("<I", 0)
    header = b"1LMG" + struct.pack("<IIII", 0, len(code), len(text), len(labels))
    return header + b"\0" * (lmg_decode.CODE_START - len(header)) + code + text + labels


TWO_SCREENS = script_of([0x08, 0xc1, 193, 0, 0, 0xc5, 190, 0, 0, 0x09, 0x113, 0], ["*", "neko"])
START = lmg_decode.CODE_START


def row_for(plain, ops):
    return {"a.xml": {"crc32": zlib.crc32(plain), "spans": [{"from": START, "until": START + 20, "ops": ops}]}}


class OneScreenScriptsTest(unittest.TestCase):
    def test_a_span_is_replaced_and_the_rest_stays(self):
        ops = [["0x22", {"at": "later"}], {"mark": "later"}, ["0x83", "neko"], ["0x2f", 300]]
        plain = one_screen_scripts.one_screen_script("a.xml", TWO_SCREENS, row_for(TWO_SCREENS, ops))
        _, _, _, items, errors = lmg_decode.decode(plain)
        self.assertEqual(errors, [])
        found = [(op, operands) for _, _, op, operands in items if op]
        self.assertEqual(found, [(0x22, [START + 6, 0]), (0x83, [2]), (0x2f, [300]), (0x113, [])])
        self.assertEqual(len(plain), len(TWO_SCREENS))

    def test_a_script_that_still_uses_the_second_screen_is_refused(self):
        with self.assertRaisesRegex(one_screen_scripts.OneScreenScriptError, "second screen"):
            one_screen_scripts.one_screen_script("b.xml", TWO_SCREENS, {})

    def test_another_version_of_the_script_is_refused(self):
        table = row_for(TWO_SCREENS, [["0x0a"]])
        table["a.xml"]["crc32"] += 1
        with self.assertRaisesRegex(one_screen_scripts.OneScreenScriptError, "not the script"):
            one_screen_scripts.one_screen_script("a.xml", TWO_SCREENS, table)

    def test_ops_that_do_not_fit_or_have_the_wrong_length_are_refused(self):
        with self.assertRaisesRegex(one_screen_scripts.OneScreenScriptError, "needs"):
            one_screen_scripts.one_screen_script("a.xml", TWO_SCREENS, row_for(TWO_SCREENS, [["0x2f", 1]] * 6))
        with self.assertRaisesRegex(one_screen_scripts.OneScreenScriptError, "holds"):
            one_screen_scripts.one_screen_script("a.xml", TWO_SCREENS, row_for(TWO_SCREENS, [["0x2f"]]))

    def test_the_ending_shows_the_painting_before_the_family(self):
        spans = one_screen_scripts.load_table()["st15/st15_demo110_Expand.xml"]["spans"]
        rooms = [op[1] for span in spans for op in span["ops"] if isinstance(op, list) and op[0] == "0xc1"]
        self.assertEqual(rooms, [191, 192])


class EveryScriptPathTest(unittest.TestCase):
    def package_scripts(self):
        source = chapter_assets.RemasterScripts(mock.Mock(), {}, {}, {}, None)
        source.has = lambda path: path == "a.xml"
        return source

    def chain_of(self, plain, table):
        with mock.patch.object(chapter_assets.remaster_scripts, "compile_script", return_value=plain), \
                mock.patch.object(chapter_assets.remaster_scripts, "table_names", return_value={}), \
                mock.patch.object(chapter_assets.remaster_scripts, "script_pack_path", return_value="a"), \
                mock.patch.object(one_screen_scripts, "load_table", return_value=table):
            return chapter_assets.discover_chain(self.package_scripts(), "a.xml", ())

    def test_a_package_script_takes_the_rewrite(self):
        table = row_for(TWO_SCREENS, [["0x83", "neko"]])
        script = self.chain_of(TWO_SCREENS, table)["a.xml"]
        self.assertFalse(one_screen_scripts.uses_the_second_screen(script.plain))
        self.assertEqual([operands for _, _, op, operands in script.operations if op == 0x83], [[2]])

    def test_a_package_script_still_on_two_screens_stops_the_bake(self):
        with self.assertRaisesRegex(chapter_assets.ChapterBakeError, "second screen"):
            self.chain_of(TWO_SCREENS, {})

    def test_a_package_script_already_on_one_screen_keeps_its_own_words(self):
        one_screen = script_of([0x83, 2, 0x113, 0], ["*", "neko"])
        table = row_for(TWO_SCREENS, [["0x0a"]])
        self.assertEqual(self.chain_of(one_screen, table)["a.xml"].plain, one_screen)

    def test_no_source_of_scripts_can_skip_the_check(self):
        class Source:
            def has(self, path):
                return True

            def script(self, path):
                return chapter_assets.Script(path, TWO_SCREENS)

        with self.assertRaisesRegex(chapter_assets.ChapterBakeError, "one-screen version"):
            chapter_assets.discover_chain(Source(), "a.xml", ())

    def test_the_trade_show_demo_only_the_package_has_stays_out_of_the_set(self):
        section = convert_assets.load_set_description("game")["scripts"]

        class Source:
            def has(self, path):
                return True

            def script(self, path):
                names = ["*", "st01/tgs_root.xml", "st01/st01_root.xml"] if path == section["entry"] else ["*"]
                words = [chapter_assets.SCRIPT_CHANGE_OP, 2, chapter_assets.SCRIPT_CHANGE_OP, 20, 0] if path == section["entry"] else [0x113, 0]
                return chapter_assets.Script(path, script_of(words, names))

        found = chapter_assets.discover_chain(Source(), section["entry"], ("st01",), section["follow"], section["stop_before"])
        self.assertEqual(list(found), [section["entry"], "st01/st01_root.xml"])


class RoomArtTest(unittest.TestCase):
    def rooms(self, plates, sizes):
        section = {"room_sizes": {"5": [256, 192]}, "room_plates": {"5": plates}}
        text = script_assets.rooms_text(section, sizes, {})
        return [line.split()[5:7] for line in text.splitlines() if line.startswith("plate ")]

    def test_a_picture_larger_than_its_room_is_drawn_at_the_rooms_size(self):
        self.assertEqual(self.rooms([["a", 0, 0]], {"a": (320, 240)}), [["256", "192"]])

    def test_other_plates_keep_their_size(self):
        self.assertEqual(self.rooms([["a", 0, 0]], {"a": (256, 192)}), [["256", "192"]])
        self.assertEqual(self.rooms([["a", 0, 0]], {"a": (341, 192)}), [["341", "192"]])
        self.assertEqual(self.rooms([["a", 16, 0]], {"a": (320, 240)}), [["320", "240"]])
        self.assertEqual(self.rooms([["a", 0, 0], ["b", 0, 0]], {"a": (320, 240), "b": (32, 32)}), [["320", "240"], ["32", "32"]])

    def test_a_room_whose_art_the_set_lacks_stops_the_bake(self):
        class Tables:
            def room(self, room):
                return 256, 192, [(152, 0, 0, 0), (chapter_assets.ROOM_ROW_END, 0, 0, 0)]

        class RoomScript:
            operations = [(0, "op", chapter_assets.ROOM_OP, [193, 0, 0])]
            strings = {}

        with self.assertRaisesRegex(chapter_assets.ChapterBakeError, "room 193 plate 152"):
            chapter_assets.room_rows({"a": RoomScript()}, Tables(), None, None, lambda plate_id: None)


if __name__ == "__main__":
    unittest.main()
