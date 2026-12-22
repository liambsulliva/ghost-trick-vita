import json
import os
import unittest

import numpy

import ds_sprites
import ds_textures
import ds_ui
import ds_ui_clips
import ds_ui_pack
import test_ds_effect_movies
import ui_clips

GAME_DESCRIPTION = test_ds_effect_movies.GAME_DESCRIPTION
UI_CLIPS_HEADER = os.path.join(test_ds_effect_movies.SRC_VITA, "include", "ui_clips.h")
UI_CLIPS_SOURCE = os.path.join(test_ds_effect_movies.SRC_VITA, "src", "app", "ui_clips.c")
LANGUAGES = range(1, 6)
GLASS_WIDTH = 56
SAND_CELLS = range(1, 7)


def number_defined(path, name):
    with open(path, encoding="utf-8") as source:
        return next(int(line.split()[2]) for line in source if line.startswith("#define %s " % name))


def ds_entry(name):
    with open(GAME_DESCRIPTION, encoding="utf-8") as source:
        return next(entry for entry in json.load(source)["ds_textures"] if entry["name"] == name)


def clip_named(clips, name):
    return next(clip for clip in clips if clip["name"] == name)


class LanguageTests(unittest.TestCase):
    def test_a_language_switch_reads_the_clips_again(self):
        with open(os.path.join(test_ds_effect_movies.SRC_VITA, "src", "app", "script_player.c"), encoding="utf-8") as source:
            body = source.read().split("void script_player_use_language(void)\n{", 1)[1].split("\n}", 1)[0]
        self.assertIn('read_text_table("ui_clips"', body)


class TrackTests(unittest.TestCase):
    def test_a_key_goes_only_when_the_line_between_its_neighbours_passes_near_it(self):
        self.assertEqual(ds_ui_clips.without_middles([(0, 0.0), (1, 1.0), (2, 2.0), (3, 0.0)], 0.01), [(0, 0.0), (2, 2.0), (3, 0.0)])
        self.assertEqual(ds_ui_clips.without_middles([(0, 0.0), (1, 1.2), (2, 2.0)], 0.01), [(0, 0.0), (1, 1.2), (2, 2.0)])

    def test_a_track_longer_than_the_app_reads_is_refused(self):
        self.assertEqual(ui_clips.LINE_BYTES_MOST, number_defined(UI_CLIPS_SOURCE, "UI_LINE_MAX") - 1)
        long_track = ui_clips.element("sprite", "a", ui_clips.WHITE, x=[(frame, 0.123) for frame in range(200)])
        with self.assertRaises(ValueError):
            ui_clips.clips_text([{"name": "LONG", "frames": 200, "elements": [long_track]}])

    def test_the_ds_card_has_one_disc_two_hands_and_a_watch_that_fades(self):
        card = clip_named(ds_ui_clips.clips_with_set_art(), ds_ui_clips.CARD_NAME)
        textures = [item["texture"] for item in card["elements"]]
        self.assertEqual(textures.count(ds_ui_clips.CARD_DISC), 1)
        self.assertNotIn("card_hand_seconds", textures)
        self.assertNotIn("hud_disc", textures)
        for name in ("card_clock", "card_hand_hour", "card_hand_minute"):
            tracks = [item["tracks"] for item in card["elements"] if item["texture"] == name]
            self.assertTrue(tracks)
            self.assertTrue(all(each["alpha"][-1] == (90, 0.0) for each in tracks), name)


@unittest.skipUnless(os.path.isfile(test_ds_effect_movies.ROM_PATH), "needs the cartridge")
class CartridgeClipTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import ds_rom
        with ds_rom.DsRom(test_ds_effect_movies.ROM_PATH) as rom:
            textures = ds_textures.TexturePack(rom.read_file(ds_textures.PACK_PATH))
            sprites, arm9 = ds_sprites.read_rom(rom)
        cls.pack = ds_ui_pack.UiPack(textures, ds_sprites.SpritePack(sprites), arm9)
        cls.built = {language: ds_ui_clips.build(cls.pack, language) for language in LANGUAGES}

    def composed(self, name, language=1):
        width, height, rgba = ds_ui.compose(ds_entry(name), lambda index, opaque: self.pack.texture(index, language, not opaque))
        return numpy.frombuffer(rgba, numpy.uint8).reshape(height, width, 4)

    def test_every_language_s_clips_fit_the_app_and_name_only_pictures_the_set_has(self):
        with open(GAME_DESCRIPTION, encoding="utf-8") as source:
            named = {entry["name"] for entry in json.load(source)["ds_textures"]}
        for language, (clips, stored) in self.built.items():
            ui_clips.clips_text(clips)
            self.assertEqual([clip["name"] for clip in clips], [clip["name"] for clip in ui_clips.all_clips()])
            self.assertLessEqual(len(clips), number_defined(UI_CLIPS_HEADER, "UI_CLIP_MAX"))
            self.assertLessEqual(sum(len(clip["elements"]) for clip in clips), number_defined(UI_CLIPS_HEADER, "UI_ELEMENT_MAX"))
            self.assertLessEqual(sum(len(keys) for clip in clips for item in clip["elements"] for keys in item["tracks"].values()), number_defined(UI_CLIPS_HEADER, "UI_KEY_MAX"))
            asked = {texture for clip in clips for item in clip["elements"] for texture in ui_clips.textures_of(item)} - {"-"}
            self.assertEqual(asked - named - set(stored), set(), language)

    def test_the_countdown_flashes_white_and_shows_the_glass_ring_words_and_digit(self):
        clips, stored = self.built[1]
        for digit in range(4):
            clip = clip_named(clips, "DEATH_COUNT_%d" % digit)
            self.assertEqual([item["kind"] for item in clip["elements"]], ["rect"] + ["sprite"] * 4)
            self.assertEqual(clip["elements"][0]["color"], (1.0, 1.0, 1.0))
        digits = {clip_named(clips, "DEATH_COUNT_%d" % digit)["elements"][-1]["texture"] for digit in range(4)}
        self.assertEqual(len(digits), 4)
        self.assertLessEqual(digits, set(stored))

    def test_each_time_passing_wipe_carries_the_glass_of_its_own_level(self):
        clips, _ = self.built[1]
        for index in range(3):
            textures = [item["texture"] for item in clip_named(clips, "TIME_%d" % (index + 1))["elements"]]
            self.assertIn("ds_clip_glass_%d" % (200 + index), textures)
            self.assertGreater(len(textures), 5)

    def test_every_level_has_its_own_sand_and_the_glass_stands_on_no_panel(self):
        atlas = self.composed("ds_hourglass")
        glass = atlas[:192, :GLASS_WIDTH]
        self.assertEqual([int(glass[y, x, 3]) for y, x in ((0, 0), (191, 0), (0, 55), (96, 4), (191, 55))], [0] * 5)
        self.assertGreater(int((glass[:, :, 3] > 0).sum()), 5000)
        tops = [atlas[:96, cell * GLASS_WIDTH:(cell + 1) * GLASS_WIDTH, 3].astype(bool).sum() for cell in SAND_CELLS]
        self.assertEqual(tops, sorted(tops))
        self.assertEqual(tops[0], 0)
        self.assertEqual(len(set(tops)), 6)
        self.assertEqual(len({atlas[192:, x:x + 16].tobytes() for x in range(0, 128, 16)}), 8)

    def test_the_film_label_and_mark_draw_something_in_every_language(self):
        for language in LANGUAGES:
            for name in ("film_strip", "film_corner", "side_label", "ui_mark", "narration_arrow", "card_disc"):
                self.assertGreater(int((self.composed(name, language)[:, :, 3] > 0).sum()), 20, name)


if __name__ == "__main__":
    unittest.main()
