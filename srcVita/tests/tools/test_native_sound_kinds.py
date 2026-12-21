import glob
import json
import os
import re
import sys
import unittest
from types import SimpleNamespace
from unittest.mock import patch

SRC_VITA_FOLDER = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
sys.path.insert(0, os.path.join(SRC_VITA_FOLDER, "tools", "assets"))

import chapter_assets
import ds_music

SOUND_DEFINE = re.compile(r"^#define\s+(\w*SOUND\w*)\s+(\d+)\s*$", re.MULTILINE)
KINDS_NATIVE_PLAYS_AS_SILENCE = (0, 0x21)


def sound_kinds_the_app_plays():
    kinds = {}
    for path in glob.glob(os.path.join(SRC_VITA_FOLDER, "src", "app", "*.c")):
        with open(path, encoding="utf-8") as source:
            for name, value in SOUND_DEFINE.findall(source.read()):
                kind = int(value)
                if kind not in KINDS_NATIVE_PLAYS_AS_SILENCE and kind < chapter_assets.SOUND_ROW_COUNT:
                    kinds[name] = kind
    return kinds


class NativeSoundKindsTest(unittest.TestCase):
    def music_rows(self, op, tracks):
        with open(os.path.join(SRC_VITA_FOLDER, "tools", "assets", "game.json"), encoding="utf-8") as source:
            sources = json.load(source)["scripts"]["arranged_music_sources"]
        packs = SimpleNamespace(entries={chapter_assets.pack_files.path_hash_key(chapter_assets.MUSIC_SOURCE % track) for track in tracks})
        script = SimpleNamespace(operations=[(0, 0, op, [track]) for track in (17, 28, 36)], tables=[])
        tables = SimpleNamespace(sound_row=lambda kind: None)
        return chapter_assets.audio_rows(packs, {"memory": script}, tables, arranged_sources=sources)[:2]

    def test_arranged_tracks_can_share_a_source_without_changing_cartridge_sequences(self):
        sequences = {"SEQ_GHOST_BGM044": 28, "SEQ_GHOST_BGM044_B": 36}
        for op in (0x106, 0x107, 0x10a):
            with self.subTest(op=op):
                rows, ids = self.music_rows(op, (17, 28))
                self.assertEqual(ids, {"17": "bgm17_new", "28": "bgm28_new", "36": "bgm36_new"})
                self.assertEqual({row["name"]: row["source"] for row in rows}, {
                    "bgm17_new": chapter_assets.MUSIC_SOURCE % 17,
                    "bgm28_new": chapter_assets.MUSIC_SOURCE % 28,
                    "bgm36_new": chapter_assets.MUSIC_SOURCE % 28,
                })
                with patch.object(ds_music.sseq_render, "read_archive"), patch.object(ds_music.sseq_render, "named_sequences", return_value=sequences):
                    self.assertEqual(ds_music.sequence_of_music_id(b"", ids), {"bgm28_new": "SEQ_GHOST_BGM044", "bgm36_new": "SEQ_GHOST_BGM044_B"})

    def test_missing_arranged_source_stops_the_bake(self):
        with self.assertRaisesRegex(ValueError, "track 36.*bgm28_new"):
            self.music_rows(0x106, (17,))

    def test_the_scan_finds_the_soul_sounds(self):
        kinds = sound_kinds_the_app_plays()
        self.assertEqual(kinds.get("SOUL_JUMP_SOUND_KIND"), 16)
        self.assertEqual(kinds.get("CHARACTER_SWITCH_SOUND_KIND"), 31)

    def test_every_sound_kind_the_app_plays_is_baked(self):
        missing = {name: kind for name, kind in sound_kinds_the_app_plays().items() if kind not in chapter_assets.NATIVE_SOUND_KINDS}
        self.assertEqual(missing, {})

    def test_only_the_clock_movies_have_a_sound_and_each_one_is_baked(self):
        with open(os.path.join(SRC_VITA_FOLDER, "tools", "assets", "game.json"), encoding="utf-8") as source:
            kinds = {movie["name"]: movie["sound"] for movie in json.load(source)["movies"] if "sound" in movie}
        self.assertEqual(kinds, {"time_jump": 82, "short_jump": 82, "long_jump": 82, "missile_jump": 82, "time_jump_b": 82, "final_jump": 491})
        self.assertEqual(set(kinds.values()) - set(chapter_assets.NATIVE_SOUND_KINDS), set())


if __name__ == "__main__":
    unittest.main()
