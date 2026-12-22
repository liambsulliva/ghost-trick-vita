import collections
import functools
import json
import os
import unittest
from unittest import mock

import chapter_assets
import pack_files
from test_ds_effect_movies import GAME_DESCRIPTION, ROM_PATH, SRC_VITA

APK_FOLDER = os.path.join(os.path.dirname(SRC_VITA), "extracted", "remaster_apk")
MOVING_CRATE = 3760
SETTLED_CRATE = 3761


class FakeScript:
    def __init__(self, name, rows):
        self.name = name
        self.stems = {offset: stem for offset, (stem, _, _) in enumerate(rows)}
        self.tables = [(offset, 0, [(0, chapter_assets.TAG_BEGIN, [begin, 1]), (6, "frame", [frame, 4])]) for offset, (_, begin, frame) in enumerate(rows)]

    def list_name(self):
        return self.name

    def table_name_at(self, offset):
        return self.stems[offset]


def tables_of(folders_by_script, rows_by_script):
    packs = mock.Mock()
    packs.read = lambda path: path
    lists = {name: [(1, "charfiles/2D/%s/%s.user" % (folder, folder)) for folder in folders] for name, folders in folders_by_script.items()}
    with mock.patch.object(chapter_assets, "read_list_or_nothing", side_effect=lambda _, kind, name: lists[name]), \
            mock.patch.object(chapter_assets.resource_list, "pack_path_of", side_effect=lambda path: path), \
            mock.patch.object(chapter_assets.timeline_file, "has_frames", side_effect=lambda path: "dummy" not in path):
        return chapter_assets.resolve_tables(packs, {name: FakeScript(name, rows) for name, rows in rows_by_script.items()})[1]


@functools.lru_cache(maxsize=None)
def game_tables():
    with open(GAME_DESCRIPTION, encoding="utf-8") as file:
        scripts = chapter_assets.read_chain(json.load(file), ROM_PATH)[1]
    packs = pack_files.PackSet(APK_FOLDER)
    return packs, scripts, chapter_assets.resolve_tables(packs, scripts)[1]


class TableArtTest(unittest.TestCase):
    def test_a_wait_table_leaves_the_art_of_another_resource_alone(self):
        rows = [("container_wait", SETTLED_CRATE, 0), ("st01_container_000", MOVING_CRATE, 60), ("st01_container_000_00a", MOVING_CRATE, 0)]
        tables = tables_of({"yard": ["st01_container_000", "st01_container_010"]}, {"yard": rows})
        self.assertEqual(tables["yard"], {"container_wait": "st01_container_010", "st01_container_000": "st01_container_000", "st01_container_000_00a": "st01_container_000"})

    def test_a_wait_table_takes_the_name_another_script_gives_its_resource(self):
        folders = {"kitchen": ["st02_ball_000", "st02_ball_001", "st02_ball_003"], "hall": ["st02_ball_003"]}
        tables = tables_of(folders, {"kitchen": [("ball_wait", 3879, 0), ("st02_ball_000_00c", 3876, 0)], "hall": [("st02_ball_003", 3879, 5)]})
        self.assertEqual(tables["kitchen"], {"ball_wait": "st02_ball_003", "st02_ball_000_00c": "st02_ball_000"})

    def test_a_wait_table_still_finds_the_only_art_there_is(self):
        tables = tables_of({"roof": ["st01_kasa_000"]}, {"roof": [("kasa_wait", 4260, 0), ("st01_kasa_000", 3801, 0)]})
        self.assertEqual(tables["roof"]["kasa_wait"], "st01_kasa_000")

    def test_a_wait_table_takes_no_art_that_only_another_script_lists(self):
        folders = {"cell": ["st02_stove_000"], "bar": ["st05_lighter_000"]}
        tables = tables_of(folders, {"cell": [("lighter_wait", 3911, 0)], "bar": [("st05_lighter_000", 4202, 0), ("lighter_wait", 4202, 0)]})
        self.assertEqual(tables, {"cell": {}, "bar": {"st05_lighter_000": "st05_lighter_000", "lighter_wait": "st05_lighter_000"}})

    def test_a_table_that_names_its_art_takes_it_from_another_scripts_list(self):
        tables = tables_of({"cell": ["st03_desk_000"], "hall": ["st03_tunnel_000"]}, {"cell": [("st03_tunnel_000", 7032, 0)], "hall": []})
        self.assertEqual(tables["cell"], {"st03_tunnel_000": "st03_tunnel_000"})

    def test_a_script_takes_the_lit_copy_that_its_list_names(self):
        folders = {"night": ["st01_shadanki_000", "st01_topa_000"], "lit": ["st01_shadanki_000_light", "st01_topa_000_light"]}
        rows = [("shadanki_wait", 3816, 0), ("st01_topA_000_00a", 3773, 0)]
        tables = tables_of(folders, {"night": rows + [("st01_shadanki_000", 3816, 0)], "lit": rows})
        self.assertEqual(tables["night"], {"shadanki_wait": "st01_shadanki_000", "st01_topA_000_00a": "st01_topa_000", "st01_shadanki_000": "st01_shadanki_000"})
        self.assertEqual(tables["lit"], {"shadanki_wait": "st01_shadanki_000_light", "st01_topA_000_00a": "st01_topa_000_light"})

    def test_a_list_with_the_empty_art_draws_nothing_for_art_it_does_not_name(self):
        folders = {"night": ["st01_bed_001"], "lit": ["dummy", "st01_kasa_000"]}
        rows = [("st01_bed_001", 3750, 0)]
        tables = tables_of(folders, {"night": rows, "lit": rows + [("st01_kasa_000", 3801, 0)]})
        self.assertEqual(tables, {"night": {"st01_bed_001": "st01_bed_001"}, "lit": {"st01_kasa_000": "st01_kasa_000"}})

    @unittest.skipUnless(os.path.isfile(ROM_PATH) and os.path.isdir(APK_FOLDER), "needs the ROM and the Android package")
    def test_every_table_of_the_game_gets_art_that_no_other_resource_uses(self):
        _, scripts, tables = game_tables()
        resources = collections.defaultdict(set)
        for path, script in scripts.items():
            for table in script.tables:
                stem = script.table_name_at(table[0])
                if stem in tables[path]:
                    resources[tables[path][stem]].add(chapter_assets.begin_id_of(table[2]))
        self.assertEqual({art: sorted(found) for art, found in resources.items() if len(found) > 1}, {})

    @unittest.skipUnless(os.path.isfile(ROM_PATH) and os.path.isdir(APK_FOLDER), "needs the ROM and the Android package")
    def test_a_list_with_the_empty_art_lends_its_script_nothing_from_another(self):
        packs, scripts, tables = game_tables()
        checked = 0
        for path, script in scripts.items():
            listed = {os.path.basename(row)[:-len(".user")].lower() for _, row in chapter_assets.read_list_or_nothing(packs, "chara", script.list_name())}
            if chapter_assets.EMPTY_ART in listed:
                checked += 1
                self.assertEqual({stem: art for stem, art in tables[path].items() if art not in listed}, {}, path)
        self.assertGreater(checked, 0)


if __name__ == "__main__":
    unittest.main()
