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


def app_value(keys, frame):
    if frame <= keys[0][0]:
        return keys[0][1]
    return ui_clips.value_at(keys, frame)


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

    def shown(self, clip, texture, frame):
        """The size and opacity of a clip's picture, the way the app reads its tracks."""
        tracks = next(item["tracks"] for item in clip["elements"] if item["texture"] == texture)
        return tuple(app_value(tracks[name], frame) for name in ("w", "alpha"))

    def test_the_ds_card_runs_its_watch_and_its_words_on_native_s_two_clocks(self):
        card = ds_ui_clips.ds_card()
        textures = [item["texture"] for item in card["elements"]]
        self.assertEqual(textures.count("card_wave"), 1)
        self.assertNotIn("card_hand_seconds", textures)
        self.assertNotIn("hud_disc", textures)
        self.assertLess(textures.index("card_hand_minute"), textures.index(ds_ui_clips.CARD_DISC))
        clock = 500.0 * 0.615
        for frame, size, alpha in ((1, 623.0, 1 / 31), (31, 115.0, 1.0), (32, 141.0, 1.0), (33, 128.0, 1.0), (59, 128.0, 1.0), (89, 128.0, 0.0)):
            width, opacity = self.shown(card, "card_clock", frame)
            self.assertAlmostEqual(width, clock * size / 128.0, places=3)
            self.assertAlmostEqual(opacity, alpha, places=3)
        for frame, size, alpha in ((23, 375.0, 0.0), (24, 375.0, 1 / 29), (52, 128.0, 1.0), (170, 128.0, 1.0), (171, 128.0, 0.0)):
            width, opacity = self.shown(card, "card_top_text", frame)
            self.assertAlmostEqual(width, 273.0 * size / 128.0, places=3)
            self.assertAlmostEqual(opacity, alpha, places=3)
        for frame in (24, 40, 171):
            self.assertEqual(self.shown(card, "place", frame)[0], 480.0)
        self.assertEqual([self.shown(card, "place", frame)[1] for frame in (171, 172, 173)], [1.0, 1.0, 0.0])
        self.assertLess(textures.index("card_wave"), textures.index("card_clock"))
        self.assertEqual(self.shown(card, ds_ui_clips.CARD_DISC, 171), (329.0, 0.0))
        flash = card["elements"][-1]["tracks"]["alpha"]
        self.assertEqual([round(app_value(flash, frame), 2) for frame in range(51, 61)], [0.0, 0.33, 0.67, 1.0, 0.83, 0.67, 0.5, 0.33, 0.17, 0.0])

    def test_the_ds_banners_start_two_ticks_in_and_fate_changed_s_words_27_after_its_glass(self):
        for name, starts in (("TRICK", 2), ("BANGO", 2), ("KANRYO", 2), ("KOSHIN", 2 + 27)):
            banner = ds_ui_clips.ds_banner(name)
            meters = [item for item in banner["elements"] if item["kind"] == "fate_meter"]
            self.assertEqual([item["tracks"]["window"] for item in meters], [[(0.0, 2)]] if name == "KOSHIN" else [])
            _, _, line, band, words = [item["tracks"] for item in banner["elements"] if item["kind"] != "fate_meter"]
            self.assertEqual(banner["frames"], starts + 114 + (11 if name in ("TRICK", "BANGO") else 0))
            self.assertEqual([app_value(line["w"], starts + index) for index in (0, 9)], [0.0, 960.0])
            self.assertEqual([app_value(band["alpha"], starts + index) for index in (7, 8, 93, 99)], [0.0, 1.0, 1.0, 0.0])
            for index, alpha in ((23, 0.0), (24, 0.09), (29, 0.55), (34, 1.0), (93, 1.0), (94, 0.83), (96, 0.5), (98, 0.17), (99, 0.0)):
                self.assertAlmostEqual(app_value(words["alpha"], starts + index), alpha, places=2)
            #* the canvas holds 60 of the picture's 80 rows, two rows low
            for index, height in ((24, 222.3), (34, 84.0), (93, 192.0), (96, 105.0)):
                self.assertAlmostEqual(app_value(words["h"], starts + index), 0.75 * height * 2.8125, places=3)
                self.assertAlmostEqual(app_value(words["y"], starts + index), 272.0 + 0.025 * height * 2.8125, places=3)
            star = next(item["tracks"] for item in banner["elements"] if item["texture"] == "banner_star")
            self.assertAlmostEqual(app_value(star["w"], starts + 99), 225.0, places=3)

    def test_the_words_are_placed_by_the_canvas_the_set_cuts_them_onto(self):
        with open(GAME_DESCRIPTION, encoding="utf-8") as source:
            cut = {entry["name"]: entry for entry in json.load(source)["ds_textures"]}
        wide, tall = ds_ui_clips.WORDS_PICTURE
        for name, (canvas, left) in ds_ui_clips.WORDS_CANVASES.items():
            entry = cut[ui_clips.BANNER_KINDS[name]["texture"]]
            part = entry["parts"][0]
            self.assertEqual((entry["width"], entry["height"], part["crop"][2]), (canvas, ds_ui_clips.WORDS_ROWS, wide), name)
            self.assertEqual(part["crop"][1] + entry["height"] / 2.0 - tall / 2.0, ds_ui_clips.WORDS_LOWER, name)
            self.assertEqual(canvas / 2.0 - part["x"] - wide / 2.0, left, name)
        for name, (width, rows, reach) in ds_ui_clips.HANDS.items():
            entry = cut[name]
            above = entry["parts"][0].get("y", 0)
            self.assertEqual((entry["width"], entry["height"]), (width, rows), name)
            self.assertAlmostEqual((above + 72.0 - rows / 2.0) * 80.0 / 72.0 - 16.0, reach, places=6)

    def test_the_card_s_hands_grow_with_the_watch_and_leave_their_turn_to_the_clock(self):
        hands = [item for item in ds_ui_clips.ds_card()["elements"] if item["kind"] == "card_hand"]
        self.assertEqual([item["texture"] for item in hands], ["card_hand_hour", "card_hand_minute"])
        for item in hands:
            self.assertNotIn("rot", item["tracks"])
            pin = app_value(item["tracks"]["window"], 40) + 16.0 * 0.875 * 2.8125
            width = 16.0 if item["texture"] == "card_hand_minute" else 26.0
            self.assertAlmostEqual(app_value(item["tracks"]["w"], 40), width * 0.875 * 2.8125, places=3)
            self.assertAlmostEqual(app_value(item["tracks"]["window"], 1) / app_value(item["tracks"]["window"], 40), 623.0 / 128.0, places=3)
            self.assertAlmostEqual(pin, app_value(item["tracks"]["h"], 40) / 2.0, places=3)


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
            self.assertEqual([clip["name"] for clip in clips], [clip["name"] for clip in ui_clips.all_clips()] + [ds_ui_clips.METER_CLIP])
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
            ring, glass, _, _ = [item["tracks"] for item in clip["elements"][1:]]
            self.assertGreater(app_value(ring["w"], 20), app_value(glass["w"], 20))
        #* the movie draws the digit under the words
        digits = {clip_named(clips, "DEATH_COUNT_%d" % digit)["elements"][-2]["texture"] for digit in range(4)}
        self.assertEqual(len(digits), 4)
        self.assertLessEqual(digits, set(stored))

    def test_fate_changed_opens_a_ring_and_a_white_sheet_over_the_hourglass(self):
        clips, _ = self.built[1]
        elements = clip_named(clips, "KOSHIN")["elements"]
        kinds = [item["kind"] for item in elements]
        self.assertEqual(kinds[:3], ["fate_meter", "rect", "sprite"])
        sheet, ring = elements[1]["tracks"], elements[2]["tracks"]
        self.assertEqual([round(app_value(sheet["alpha"], frame)) for frame in (74, 75, 76)], [0, 1, 0])
        self.assertEqual(app_value(ring["alpha"], 2 + 60 + 7), 0.0)
        self.assertEqual([app_value(item["tracks"]["alpha"], 2 + 60 + 21) for item in elements[1:3]], [0.0, 0.0])
        self.assertGreater(app_value(ring["w"], 2 + 60 + 20), 400.0 * ds_ui_clips.VITA_PIXELS_PER_DS_PIXEL)

    def test_the_hourglass_movie_keeps_its_stream_under_the_sand_and_its_last_level_in_the_glass(self):
        clips, _ = self.built[1]
        meter = clip_named(clips, ds_ui_clips.METER_CLIP)
        self.assertEqual(meter["frames"], 100)
        for frame in range(100):
            shown = [item for item in meter["elements"] if app_value(item["tracks"]["alpha"], frame) > 0.5]
            self.assertEqual(len(shown), 6, frame)
            sizes = [(round(app_value(item["tracks"]["w"], frame) / ds_ui_clips.VITA_PIXELS_PER_DS_PIXEL), app_value(item["tracks"]["h"], frame) / ds_ui_clips.VITA_PIXELS_PER_DS_PIXEL) for item in shown]
            self.assertEqual([width for width, _ in sizes], [64, 16, 40, 40, 40, 40], frame)
            self.assertLess(sum(height for _, height in sizes[2:]), 110.0, frame)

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
