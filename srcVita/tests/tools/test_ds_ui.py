import collections
import json
import os
import re
import shutil
import tempfile
import unittest

import asset_writers
import bake_record
import ds_rom
import ds_sprites
import ds_textures
import ds_ui
import ds_ui_pack
import test_ds_effect_movies

RED = bytes((255, 0, 0, 255))
BLUE = bytes((0, 0, 255, 255))
CLEAR = bytes(4)
GAME_DESCRIPTION = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "tools", "assets", "game.json")
TEXTURES_THE_APP_DRAWS_WITH_NO_PARTS_OF_ITS_OWN = ["talk_box_top", "talk_box_bottom", "ui_choice_buttons", "ui_select_button", "ui_tap_balloon", "ds_tap_balloons", "rewind_rocks_far", "rewind_rocks_mid", "rewind_rocks_near", "soul_spokes", "hud_pills", "pause_backdrop", "title_logo", "soul_glow", "soul_orb", "soul_blob", "soul_beam"]


def image(width, height, pixels):
    return width, height, b"".join(pixels)


class FakePack:
    def __init__(self, images):
        self.images = images
        self.asked = []

    def texture_bytes(self, index, language=1):
        if index not in self.images:
            raise ds_textures.TextureRefused("no texture %d" % index)
        return repr((index, language)).encode("ascii")

    def texture(self, index, language=1, first_color_is_clear=True):
        self.asked.append((index, language, first_color_is_clear))
        return self.images[index]


def pixel(rgba, width, x, y):
    return rgba[(y * width + x) * 4:(y * width + x) * 4 + 4]


class ComposeTests(unittest.TestCase):
    def test_a_part_is_cropped_scaled_to_the_nearest_pixel_and_placed(self):
        source = image(2, 1, [RED, BLUE])
        _, _, rgba = ds_ui.compose({"width": 6, "height": 3, "parts": [{"texture": 1, "crop": [0, 0, 2, 1], "x": 1, "y": 1, "width": 4, "height": 2}]}, lambda index, opaque: source)
        self.assertEqual([pixel(rgba, 6, x, 1) for x in range(6)], [CLEAR, RED, RED, BLUE, BLUE, CLEAR])
        self.assertEqual(pixel(rgba, 6, 2, 2), RED)
        self.assertEqual(pixel(rgba, 6, 2, 0), CLEAR)

    def test_a_cut_out_keeps_what_is_not_the_red_backdrop_and_a_rim_around_it(self):
        dark = bytes((120, 8, 8, 255))
        white = bytes((250, 250, 250, 255))
        bright = bytes((230, 0, 0, 255))
        source = image(7, 1, [dark, dark, dark, white, dark, dark, bright])
        _, _, rgba = ds_ui.compose({"width": 7, "height": 1, "parts": [{"texture": 1, "cut_out": {"other_channels_above": 40, "red_above": 180, "grow": 1}}]}, lambda index, opaque: source)
        self.assertEqual([pixel(rgba, 7, x, 0) for x in range(7)], [CLEAR, CLEAR, dark, white, dark, dark, bright])

    def test_a_rim_with_a_red_limit_drops_the_backdrop_and_keeps_the_outline_and_a_red_letters_edge(self):
        dark = bytes((120, 8, 8, 255))
        outline = bytes((24, 16, 16, 255))
        white = bytes((250, 250, 250, 255))
        bright = bytes((230, 0, 0, 255))
        rule = {"other_channels_above": 40, "red_above": 180, "grow": 2, "rim_red_least": 16, "rim_red_full": 100}
        for source, wanted in (([dark, dark, outline, white, dark, outline, dark], [CLEAR, CLEAR, outline, white, CLEAR, outline, CLEAR]), ([dark, outline, dark, bright, dark, outline, dark], [CLEAR, outline, dark, bright, dark, outline, CLEAR])):
            _, _, rgba = ds_ui.compose({"width": 7, "height": 1, "parts": [{"texture": 1, "cut_out": rule}]}, lambda index, opaque: image(7, 1, source))
            self.assertEqual([pixel(rgba, 7, x, 0) for x in range(7)], wanted)

    def test_a_rim_pixel_half_way_to_the_backdrop_turns_half_clear_and_loses_its_red(self):
        rule = {"other_channels_above": 40, "red_above": 180, "grow": 1, "rim_red_least": 16, "rim_red_full": 100}
        source = image(2, 1, [bytes((250, 250, 250, 255)), bytes((70, 12, 12, 255))])
        _, _, rgba = ds_ui.compose({"width": 2, "height": 1, "parts": [{"texture": 1, "cut_out": rule}]}, lambda index, opaque: source)
        self.assertEqual(pixel(rgba, 2, 1, 0), bytes((12, 12, 12, 127)))

    def test_letters_leave_their_plate_and_rim_and_keep_a_thin_dark_outline(self):
        plate, rim, white, half, red, hole = (bytes((8, 8, 8, 255)), bytes((115, 115, 115, 255)), bytes((255, 255, 255, 255)), bytes((131, 131, 131, 255)), bytes((255, 0, 0, 255)), CLEAR)
        rows = [[plate] * 15 + [rim, rim, CLEAR] for _ in range(13)]
        for row in (0, 1, 11, 12):
            rows[row] = [rim] * 17 + [CLEAR]
        rows[10][14] = rim
        rows[6][0], rows[6][8], rows[6][9], rows[6][7] = red, white, hole, half
        source = image(18, 13, [color for row in rows for color in row])
        width, height, rgba = ds_ui.letters_off_a_plate(source, {"plate": 8, "rim": 2})
        self.assertEqual((width, height), (22, 17))
        at = lambda x, y: pixel(rgba, width, x + 2, y + 2)
        self.assertEqual([at(0, 6), at(8, 6)], [red, white])
        self.assertEqual([at(9, 6), at(8, 5), at(-1, 5)], [plate] * 3)
        self.assertEqual(at(7, 6), half)
        self.assertEqual(at(8, 4), bytes((8, 8, 8, 102)))
        self.assertEqual([at(8, 3), at(0, 3), at(16, 6), at(15, 9), at(14, 10), at(13, 9), at(3, 12), at(17, 6)], [CLEAR] * 8)

    def test_the_title_logo_leaves_the_backdrop_out_of_its_rim(self):
        with open(os.path.join(os.path.dirname(ds_ui.__file__), "game.json")) as source:
            logo = next(entry for entry in json.load(source)["ds_textures"] if entry["name"] == "title_logo")
        self.assertIn("rim_red_least", logo["parts"][0]["cut_out"])

    def test_a_panel_clears_only_where_it_reaches_the_edge(self):
        panel = bytes((32, 32, 32, 255))
        source = image(5, 3, [panel, RED, RED, RED, panel, panel, RED, panel, RED, panel, panel, RED, RED, RED, CLEAR])
        _, _, rgba = ds_ui.compose({"width": 5, "height": 3, "parts": [{"texture": 1, "clear_from_the_edge": [[32, 32, 32]]}]}, lambda index, opaque: source)
        self.assertEqual([pixel(rgba, 5, x, 1) for x in range(5)], [CLEAR, RED, panel, RED, CLEAR])
        self.assertEqual(pixel(rgba, 5, 0, 0), CLEAR)

    def test_a_fill_colors_the_whole_texture_with_no_part(self):
        _, _, rgba = ds_ui.compose({"width": 2, "height": 2, "fill": [123, 8, 8], "parts": []}, lambda index, opaque: None)
        self.assertEqual(rgba, bytes((123, 8, 8, 255)) * 4)

    def test_a_flipped_part_mirrors_its_columns(self):
        source = image(2, 1, [RED, BLUE])
        _, _, rgba = ds_ui.compose({"width": 2, "height": 1, "parts": [{"texture": 1, "flip_x": True}]}, lambda index, opaque: source)
        self.assertEqual([pixel(rgba, 2, 0, 0), pixel(rgba, 2, 1, 0)], [BLUE, RED])

    def test_nine_slices_keep_the_corners_and_stretch_the_middle(self):
        source = image(3, 3, [RED, BLUE, RED, BLUE, CLEAR, BLUE, RED, BLUE, RED])
        _, _, rgba = ds_ui.compose({"width": 6, "height": 6, "parts": [{"texture": 1, "crop": [0, 0, 3, 3], "corner": 1, "x": 0, "y": 0, "width": 6, "height": 6, "target_corner": 2}]}, lambda index, opaque: source)
        self.assertEqual([pixel(rgba, 6, x, 0) for x in range(6)], [RED, RED, BLUE, BLUE, RED, RED])
        self.assertEqual(pixel(rgba, 6, 3, 3), CLEAR)
        self.assertEqual(pixel(rgba, 6, 5, 5), RED)

    def test_a_cell_part_is_trimmed_to_its_ink_and_set_against_the_side_its_alignment_names(self):
        source = image(3, 2, [CLEAR, RED, CLEAR, CLEAR, CLEAR, CLEAR])
        _, _, rgba = ds_ui.compose({"width": 8, "height": 2, "parts": [{"texture": 1, "cell": [0, 0, 4, 2], "align": [1, 1]}, {"texture": 1, "cell": [4, 0, 4, 2], "align": [0, 0]}]}, lambda index, opaque: source)
        self.assertEqual([pixel(rgba, 8, x, 1) for x in range(4)], [CLEAR, CLEAR, CLEAR, RED])
        self.assertEqual([pixel(rgba, 8, x, 0) for x in range(4, 8)], [RED, CLEAR, CLEAR, CLEAR])
        with self.assertRaises(ds_ui.DsUiError):
            ds_ui.compose({"width": 8, "height": 2, "parts": [{"texture": 1, "cell": [0, 0, 4, 2]}]}, lambda index, opaque: image(1, 1, [CLEAR]))
        with self.assertRaises(ds_ui.DsUiError):
            ds_ui.compose({"width": 8, "height": 2, "parts": [{"texture": 1, "cell": [0, 0, 1, 1]}]}, lambda index, opaque: image(2, 1, [RED, RED]))

    def test_a_part_outside_its_texture_or_a_crop_outside_its_source_is_refused(self):
        source = image(2, 1, [RED, BLUE])
        with self.assertRaises(ds_ui.DsUiError):
            ds_ui.compose({"width": 2, "height": 1, "parts": [{"texture": 1, "x": 1}]}, lambda index, opaque: source)
        with self.assertRaises(ds_ui.DsUiError):
            ds_ui.compose({"width": 2, "height": 1, "parts": [{"texture": 1, "crop": [1, 0, 2, 1]}]}, lambda index, opaque: source)


class BakeTests(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.mkdtemp()

    def tearDown(self):
        shutil.rmtree(self.folder)

    def test_textures_bake_once_in_the_set_s_language_and_a_missing_source_is_left_out(self):
        descriptions = [{"name": "talk_box_top", "width": 2, "height": 1, "parts": [{"texture": 7, "opaque": True}]}, {"name": "gone", "width": 2, "height": 1, "parts": [{"texture": 8}]}]
        pack = FakePack({7: image(2, 1, [RED, BLUE])})
        record = bake_record.BakeRecord(self.folder)
        paths, sizes = ds_ui.bake(descriptions, pack, 3, record)
        self.assertEqual(paths, ["textures/talk_box_top.gtex"])
        self.assertEqual(sizes, {"talk_box_top": (2, 1)})
        self.assertEqual(pack.asked, [(7, 3, False)])
        ds_ui.bake(descriptions, pack, 3, record)
        self.assertEqual(len(pack.asked), 1)
        ds_ui.bake(descriptions, pack, 2, record)
        self.assertEqual(pack.asked[-1], (7, 2, False))


class BackingTests(unittest.TestCase):
    FLAT_SHARE_MOST = 0.5
    FLAT_ON_PURPOSE = {
        "phone_strip": "the edge of a split phone view",
        "film_strip": "the edge of a film",
        "talk_box_top": "a talk box",
        "talk_box_bottom": "a talk box",
        "rewind_button": "a button",
        "swirl_particle": "a flat dot",
        "ui_tap_balloon": "a balloon",
        "soul_blob": "the core's flat disc",
    }

    @unittest.skipUnless(os.path.exists(test_ds_effect_movies.ROM_PATH), "needs the cartridge")
    def test_no_ds_picture_drawn_over_a_room_keeps_the_plate_it_had_on_the_top_screen(self):
        with ds_rom.DsRom(test_ds_effect_movies.ROM_PATH) as rom:
            textures = ds_textures.TexturePack(rom.read_file(ds_textures.PACK_PATH))
            sprites, arm9 = ds_sprites.read_rom(rom)
        pack = ds_ui_pack.UiPack(textures, ds_sprites.SpritePack(sprites), arm9)
        with open(GAME_DESCRIPTION, encoding="utf-8") as source:
            descriptions = json.load(source)["ds_textures"]
        for description in descriptions:
            if description["name"] in self.FLAT_ON_PURPOSE:
                continue
            for language in sorted(ds_textures.LANGUAGE_NUMBERS.values()):
                width, _, rgba = ds_ui.trimmed(ds_ui.compose(description, lambda index, opaque: pack.texture(index, language, not opaque)))
                colors = collections.Counter(rgba[place:place + 3] for place in range(0, len(rgba), 4) if rgba[place + 3] == 255)
                share = max(colors.values(), default=0) * 4 / len(rgba)
                self.assertLess(share, self.FLAT_SHARE_MOST, "%s in language %d" % (description["name"], language))


class DescriptionTests(unittest.TestCase):
    def test_every_interface_texture_the_ds_set_names_has_parts_that_fit_it(self):
        with open(GAME_DESCRIPTION, encoding="utf-8") as source:
            descriptions = json.load(source)["ds_textures"]
        names = [description["name"] for description in descriptions]
        self.assertEqual(len(names), len(set(names)))
        for name in TEXTURES_THE_APP_DRAWS_WITH_NO_PARTS_OF_ITS_OWN:
            self.assertIn(name, names)
        for description in descriptions:
            asset_writers.check_name(description["name"])
            for part in ds_ui.plain_parts(description["parts"]):
                if "cell" in part:
                    self.assertLessEqual(part["cell"][0] + part["cell"][2], description["width"], description["name"])
                    self.assertLessEqual(part["cell"][1] + part["cell"][3], description["height"], description["name"])
                if "width" in part:
                    self.assertGreater(part["width"], 0, description["name"])
                    self.assertGreater(part["height"], 0, description["name"])
                    self.assertLessEqual(part.get("x", 0) + part["width"], description["width"], description["name"])
                    self.assertLessEqual(part.get("y", 0) + part["height"], description["height"], description["name"])


class TapBalloonTests(unittest.TestCase):
    def test_the_sheet_holds_native_s_four_textures_at_their_own_size_in_the_column_the_app_reads(self):
        with open(GAME_DESCRIPTION, encoding="utf-8") as source:
            sheet = [description for description in json.load(source)["ds_textures"] if description["name"] == "ds_tap_balloons"][0]
        self.assertEqual((sheet["width"], sheet["height"]), (256, 384))
        self.assertEqual([part["texture"] for part in sheet["parts"]], [120, 121, 122, 123])
        self.assertEqual([part["x"] for part in sheet["parts"]], [0, 64, 128, 192])
        self.assertFalse([part for part in sheet["parts"] if "width" in part or "crop" in part])


class PillSheetTests(unittest.TestCase):
    def test_the_pill_sheet_has_a_resting_and_a_pressed_cell_for_every_pill_of_each_ghost(self):
        with open(GAME_DESCRIPTION, encoding="utf-8") as source:
            sheet = [description for description in json.load(source)["ds_textures"] if description["name"] == "hud_pills"][0]
        with open(os.path.join(os.path.dirname(GAME_DESCRIPTION), "..", "..", "include", "script_outputs.h"), encoding="utf-8") as header:
            text = header.read()
        pills = text[text.index("enum script_pill_id {"):text.index("SCRIPT_PILL_COUNT")].count("SCRIPT_PILL_")
        cells = sorted(tuple(part["cell"]) for part in sheet["parts"])
        self.assertEqual(len(cells), pills * 4)
        cell_width = sheet["width"] // 4
        cell_height = sheet["height"] // pills
        self.assertEqual(cells, sorted((column * cell_width, row * cell_height, cell_width, cell_height) for row in range(pills) for column in range(4)))
        for pill in ("GHOST", "BACK", "NOTEBOOK", "HOURGLASS"):
            row = re.findall(r"SCRIPT_PILL_(\w+)", text[text.index("enum script_pill_id {"):]).index(pill)
            art = [part["texture"] for column in range(4) for part in sheet["parts"] if part["cell"][:2] == [column * cell_width, row * cell_height]]
            self.assertEqual(len(set(art)), 4, pill)

    def test_a_part_can_take_the_main_colour_of_another_texture(self):
        pack = FakePack({1: image(2, 1, [RED, CLEAR]), 2: image(3, 1, [BLUE, BLUE, RED])})
        width, height, rgba = ds_ui.compose({"name": "t", "width": 2, "height": 1, "parts": [{"texture": 1, "flat_color_of": 2}]}, lambda index, opaque: pack.texture(index))
        self.assertEqual(pixel(rgba, width, 0, 0), BLUE)
        self.assertEqual(pixel(rgba, width, 1, 0)[3], 0)
        self.assertNotEqual(ds_ui.source_of({"parts": [{"texture": 1, "flat_color_of": 2}]}, pack, 1), ds_ui.source_of({"parts": [{"texture": 1}]}, pack, 1))

    def test_the_ds_soul_blob_keeps_the_disc_share_the_app_draws_it_by(self):
        with open(GAME_DESCRIPTION, encoding="utf-8") as source:
            blob = next(entry for entry in json.load(source)["ds_textures"] if entry["name"] == "soul_blob")
        with open(os.path.join(os.path.dirname(GAME_DESCRIPTION), "..", "..", "src", "app", "script_view.c"), encoding="utf-8") as source:
            share = float(re.search(r"#define SOUL_BLOB_DISC_FRACTION ([0-9.]+)f", source.read()).group(1))
        part = blob["parts"][0]
        self.assertEqual(part["x"], part["y"])
        self.assertAlmostEqual((blob["width"] - 2 * part["x"]) / blob["width"], share, delta=0.01)


    def test_a_text_free_part_takes_each_pixel_from_the_textures_whose_words_miss_it(self):
        dark = bytes((90, 0, 0, 255))
        white = bytes((255, 255, 255, 255))
        backdrop = [dark] * 12
        cards = {}
        for index, word in enumerate([0, 5, 11]):
            pixels = list(backdrop)
            pixels[word] = white
            cards[10 + index] = image(4, 3, pixels)
        rule = {"text_green_above": 70, "grow": 0, "differ_above": 30, "rounds": 2}
        width, height, rgba = ds_ui.compose({"name": "t", "width": 4, "height": 3, "parts": [{"text_free_of": [10, 12], "text_rule": rule}]}, lambda index, opaque: FakePack(cards).texture(index))
        self.assertEqual(rgba, b"".join(backdrop))

    def test_the_ds_backdrop_is_cartridge_art_with_its_words_taken_out(self):
        with open(GAME_DESCRIPTION, encoding="utf-8") as source:
            backdrop = next(entry for entry in json.load(source)["ds_textures"] if entry["name"] == "pause_backdrop")
        self.assertNotIn("fill", backdrop)
        self.assertEqual([("text_free_of" in part) for part in backdrop["parts"]], [True])
        self.assertAlmostEqual(backdrop["width"] / backdrop["height"], 16 / 9, delta=0.01)


if __name__ == "__main__":
    unittest.main()
