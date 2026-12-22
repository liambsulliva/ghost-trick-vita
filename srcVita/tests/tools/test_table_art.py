import collections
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
#! the scripts that wait on the first number of each pair list no art of their own for it
BORROWED_ART = {"st05_lighter_000": [3911, 4202], "st04_table_098": [1871, 4789]}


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
            mock.patch.object(chapter_assets.timeline_file, "has_frames", return_value=True):
        return chapter_assets.resolve_tables(packs, {name: FakeScript(name, rows) for name, rows in rows_by_script.items()})[1]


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

    @unittest.skipUnless(os.path.isfile(ROM_PATH) and os.path.isdir(APK_FOLDER), "needs the ROM and the Android package")
    def test_every_table_of_the_game_gets_art_that_no_other_resource_uses(self):
        with open(GAME_DESCRIPTION, encoding="utf-8") as file:
            scripts = chapter_assets.read_chain(json.load(file), ROM_PATH)[1]
        tables = chapter_assets.resolve_tables(pack_files.PackSet(APK_FOLDER), scripts)[1]
        resources = collections.defaultdict(set)
        for path, script in scripts.items():
            for table in script.tables:
                stem = script.table_name_at(table[0])
                if stem in tables[path]:
                    resources[tables[path][stem]].add(chapter_assets.begin_id_of(table[2]))
        self.assertEqual({art: sorted(found) for art, found in resources.items() if len(found) > 1}, BORROWED_ART)


if __name__ == "__main__":
    unittest.main()
