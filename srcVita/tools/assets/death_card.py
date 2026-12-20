import os
import subprocess

import asset_writers
import bake_record
import line_renderer
import message_file
import texture_encoder
import ui_clips

SUPERSAMPLE = line_renderer.SUPERSAMPLE
BASELINE_BELOW_MIDDLE = 11
OUTLINE_WIDTH = 1.5
SIDE_MARGIN = 4
PLACE_WIDEST_INK = 440
PLACE_COUNT = 10
WIDE_DIGITS = "\uff10\uff11\uff12\uff13\uff14\uff15\uff16\uff17\uff18\uff19"
PLACE_ENTRY = "rb_id_cmn_ch_10_%02d"
CLOCK_ENTRIES = {"card_colon": "rb_id_cmn_ch_09_10", "card_am": "rb_id_cmn_ch_09_11", "card_pm": "rb_id_cmn_ch_09_12"}


def words_of_the_card(packs, message_path, text_key):
    entries = {"card_place_%d" % label: PLACE_ENTRY % label for label in range(PLACE_COUNT)}
    entries.update(CLOCK_ENTRIES)
    texts = message_file.read_entries(packs.read(message_path), list(entries.values()), text_key)
    words = {name: message_file.TAG_PATTERN.sub("", texts[entry]).strip() for name, entry in entries.items()}
    words.update({"card_digit_%d" % digit: character for digit, character in enumerate(WIDE_DIGITS)})
    return words


def size_of_cell(name):
    if name.startswith("card_place"):
        return ui_clips.CARD_LINE_PLACE_SIZE
    return ui_clips.CARD_LINE_MERIDIEM_SIZE if name in ("card_am", "card_pm") else ui_clips.CARD_LINE_TEXT_SIZE


def draw_arguments(font_path, text_path, points, width, height, x):
    outline = 2 * OUTLINE_WIDTH * SUPERSAMPLE
    place = "%+d%+d" % (x, (height // 2 + BASELINE_BELOW_MIDDLE) * SUPERSAMPLE)
    arguments = ["magick", "-size", "%dx%d" % (width * SUPERSAMPLE, height * SUPERSAMPLE), "xc:none", "-font", font_path, "-pointsize", "%g" % (points * SUPERSAMPLE)]
    arguments += ["-fill", "black", "-stroke", "black", "-strokewidth", "%g" % outline, "-annotate", place, "@" + text_path]
    return arguments + ["-fill", "white", "-stroke", "none", "-annotate", place, "@" + text_path]


def card_text_pixels(work_folder, font_path, text, points, width, height):
    text_path = os.path.join(work_folder, "card_text.txt")
    with open(text_path, "w", encoding="utf-8") as output:
        output.write(text)
    spare = SUPERSAMPLE * width
    wide = 4 * width
    left, _, ink_width, _ = line_renderer.read_ink_box(draw_arguments(font_path, text_path, points, wide, height, spare))
    widest = min(width - 2 * SIDE_MARGIN, PLACE_WIDEST_INK) * SUPERSAMPLE
    source_width = round(width * SUPERSAMPLE * max(1.0, ink_width / widest))
    source_left = left + ink_width // 2 - source_width // 2
    command = draw_arguments(font_path, text_path, points, wide, height, spare) + ["-crop", "%dx%d%+d+0!" % (source_width, height * SUPERSAMPLE, source_left), "+repage", "-filter", "Box", "-resize", "%dx%d!" % (width, height), "-depth", "8", "rgba:-"]
    pixels = subprocess.run(command, check=True, capture_output=True).stdout
    os.remove(text_path)
    if len(pixels) != width * height * line_renderer.RGBA_BYTES:
        raise line_renderer.LineRenderError("magick wrote the wrong image size for a card text")
    return pixels


def bake_card_line(packs, fonts, work_folder, record, code, card, text_key):
    results = []
    for name, text in sorted(words_of_the_card(packs, card["message_file"], text_key).items()):
        is_place = name.startswith("card_place")
        font = card["place_font"] if is_place else card["clock_font"]
        points = card["place_points"] if is_place else card["clock_points"]
        width, height = (int(side) for side in size_of_cell(name))
        relative_path = "textures/" + name + ".gtex"
        settings = {"font": bake_record.sha256_of_bytes(fonts.pack_bytes(font)), "points": points, "width": width, "height": height}
        key = record.key_for(code, settings, text.encode("utf-8"))
        gtex_bytes = record.read_if_current(relative_path, key)
        if gtex_bytes is None:
            fonts.require(font, text)
            pixels = card_text_pixels(work_folder, fonts.decoded_path(font), text, points, width, height)
            gtex_bytes = asset_writers.gtex_bytes(width, height, asset_writers.FORMAT_DXT5, texture_encoder.encode_rgba(work_folder, name, width, height, pixels, "dxt5"))
            record.store(relative_path, key, gtex_bytes)
        results.append(bake_record.result_of_own_size(name, gtex_bytes))
    return results
