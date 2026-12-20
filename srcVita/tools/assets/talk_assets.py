import math
import os
import re
import subprocess
import unicodedata

import asset_writers
import bake_record
import chapter_assets
import line_renderer
import message_cues
import message_file
import message_sounds
import narration
import own_labels
import texture_encoder

TALK_FILE = "scripts/talk.txt"
FONT_TEXTURE = "talk_font"
PIXELS_PER_EM = 30
LARGE_PIXELS_PER_EM = 49
LARGE_MARK = "\x1f"
LINE_PITCH = 36
BOTTOM_BOX_TOP = 412
BOTTOM_BOX_HEIGHT = 132
BOTTOM_TEXT_LEFT = 40
TOP_BOX_TOP = 3
TOP_BOX_HEIGHT = 144
TOP_TEXT_LEFT = 212
ATLAS_WIDTH = 1024
ATLAS_WIDTHS = (1024, 2048, 4096)
ATLAS_HEIGHT_LIMIT = 2048
ATLAS_CELL_GAP = 4
COLOR_BLACK = 0
COLOR_SYSTEM_GREEN = 3
COLOR_OF_TAG = {"c1": 1, "c2": 2, "c3": COLOR_SYSTEM_GREEN}
COLOR_SHIFT = 13
COLOR_AS_IS = 4
LARGE_TEXT = 8
SLIDING_FACE_VERB = "cutin"
FADING_FACE_VERB = "cutin_fadein"
FACE_VERBS = (SLIDING_FACE_VERB, FADING_FACE_VERB)
PAUSE_ENDING_VERBS = ("auto_end", "auto_pf")
MESSAGE_VERBS = ("TRCK", "TRCKEND")
NARRATION_VERBS = ("mono_pos_set", "mono_type_set", "paragraph_end")
SIZE_VERBS = ("double", "double_end")
PICTURE_VERB = "double_panel"
NO_DELAY_VERB = "s0"
TEXT_TYPES = 0
TEXT_IS_A_PICTURE = 1
TEXT_HAS_NO_DELAY = 2
QUAKE_LEVEL_OF_TYPE = {"iQuake::LEVEL_M": 1, "iQuake::LEVEL_L": 2}
QUAKE_LEVEL_UNLESS_NAMED = 1
QUAKE_FRAMES_UNLESS_NAMED = 40
FADE_TICKS_OF_NAME = {"MES_FADE_FAST": 30}
CUE_FLASHES = 1
CUE_FADES_THE_TEXT_AWAY = 2
WAIT_TICKS_OF_NAME = {"MES_PF_WAIT_NORMAL": 140, "MES_PF_WAIT_SHORT": 100}
ALIGNED_LEFT = "line"
ALIGNED_CENTER = "center"
ALIGNED_RIGHT = "right"
ALIGNMENT_OF_TAG = {"center": ALIGNED_CENTER, "right": ALIGNED_RIGHT}
LINE_ROWS = (ALIGNED_LEFT, ALIGNED_CENTER, ALIGNED_RIGHT)
BOX_IS_HIDDEN_THROUGHOUT = -1
ATTRIBUTE_PATTERN = re.compile(r"(\w+)\s*=\s*\"([^\"]*)\"")
NEW_PAGE_CODE = 0x02
FACE_CODE = 0x08
POSE_CODE = 0x19
HEAD_CODE = 0x1b
FACE_ATTRIBUTE = "CutInOrFace"
FADE_ATTRIBUTE = "CutInFade"
FADE_WITH_A_SOUND = 0xffff
FADE_WITH_A_SOUND_TICKS = 15
NO_SOUND = 0
NAMED_SOUND_PATTERN = re.compile(r"\s*<TRCK\s+mes_se_play\b")
CUTIN_SYMBOL_PREFIX = "iCutin::"
HEAD_SYMBOL_PREFIX = "iFacePanel::"
BOX_BOTTOM = 0
BOX_TOP_ALONE = 1
BOX_TOP_WITH_HEAD = 2
TOP_WITH_HEAD_TEXT_LEFT = 282
BOX_LEFT = {BOX_BOTTOM: 0.0, BOX_TOP_ALONE: 188.0, BOX_TOP_WITH_HEAD: 255.5}
BOX_TOP_EDGE = {BOX_BOTTOM: BOTTOM_BOX_TOP, BOX_TOP_ALONE: TOP_BOX_TOP, BOX_TOP_WITH_HEAD: TOP_BOX_TOP}
BOX_HEIGHT_OF = {BOX_BOTTOM: BOTTOM_BOX_HEIGHT, BOX_TOP_ALONE: TOP_BOX_HEIGHT, BOX_TOP_WITH_HEAD: TOP_BOX_HEIGHT}
BOX_WIDTH_OF = {BOX_BOTTOM: 960.0, BOX_TOP_ALONE: 584.0, BOX_TOP_WITH_HEAD: 584.0}
LEAST_LEFT_MARGIN = 16
LEAST_RIGHT_MARGIN = 12
LEAST_MARGIN_ABOVE = 6
ENDING_PRESS = 0
ENDING_PAUSE_THEN_NEXT = 1
ENDING_PAUSE_THEN_CLOSE = 2
ENDING_HOLD_THEN_CLOSE = 3
ENDING_BY_ITSELF = 4
ENDING_PAUSE_THEN_PRESS = 5
ENDINGS_WITH_A_PAUSE = (ENDING_PAUSE_THEN_NEXT, ENDING_PAUSE_THEN_CLOSE, ENDING_PAUSE_THEN_PRESS)
TAG_PATTERN = re.compile(r"<\s*(\w+)\s+(\w+)((?:\s+\w+\s*=\s*\"[^\"]*\")*)\s*/?\s*>")
ICON_TAG_PATTERN = re.compile(r"<ICON (\w+)>")
ICON_CROSS = "\ue000"
ICON_L = "\ue001"
ICON_R = "\ue002"
ICON_SELECT = "\ue003"
ICON_TRIANGLE = "\ue004"
BUTTON_OF_ICON = {"TRICK": "CROSS", "GHOST": "L", "BACK": "L", "RESTART": "R", "SAVE": "SELECT", "COMEHERE": "TRIANGLE", "SWITCH1": "TRIANGLE", "SWITCH2": "TRIANGLE"}
CHARACTER_OF_BUTTON = {"CROSS": ICON_CROSS, "L": ICON_L, "R": ICON_R, "SELECT": ICON_SELECT, "TRIANGLE": ICON_TRIANGLE}
CHARACTER_OF_ICON = {icon: CHARACTER_OF_BUTTON[button] for icon, button in BUTTON_OF_ICON.items()}
ICON_SIZE = 26
ICON_WIDE_SIZE = 66
ICON_GAP = 4
ICON_TOP_ABOVE_BASELINE = 23
ANY_TAG_PATTERN = re.compile(r"<[^>]*>")
ORIGIN_PATTERN = re.compile(r"origin: (-?[0-9.]+),")
NO_FACE = "-"
GLYPH_ROW_ADVANCE = 6
SUPERSAMPLE = line_renderer.SUPERSAMPLE


def new_section(window_is_off=False):
    return {"reveal_is_fade": 0, "ending": ENDING_PRESS, "flashes": 0, "quake_level": 0, "quake_frames": 0, "quake_moves_the_window": 0, "white_to_black_frames": 0, "pace": TEXT_TYPES, "more_pauses_after": 0, "pauses_so_far": 0, "face": None, "cues": [], "hidden_cues": 0, "window_is_off": window_is_off, "characters": [], "alignments": {}}


def has_text(section):
    return any(not character.isspace() for character, _ in section["characters"])


#* a page holds what stands before a pause on screen until the script forwards it, func_020181c8
def begin_again_after_a_pause(sections):
    if not has_text(sections[-1]) and sections[-1]["pauses_so_far"] > 0:
        sections[-1]["ending"] = ENDING_PAUSE_THEN_NEXT
        sections.append(new_section(sections[-1]["window_is_off"]))


def show_face(sections, verb, attribute_text):
    if sections[-1]["face"] is not None:
        turn_page_by_itself(sections[-1], len(sections[-1]["characters"]), 0)
        sections.append(new_section(sections[-1]["window_is_off"]))
    attributes = dict(ATTRIBUTE_PATTERN.findall(attribute_text))
    sections[-1]["face"] = {"symbol": attributes["id"], "code": POSE_CODE if verb == FADING_FACE_VERB else FACE_CODE, "frames": int(attributes.get("frame", 0)), "sound_follows": False}


def add_wait(section, position, ticks):
    if ticks > 0:
        section["cues"].append([position, ticks, 0])
        if section["window_is_off"]:
            section["hidden_cues"] = len(section["cues"])


def add_flash(section, position):
    cues = section["cues"]
    if position == 0 and not any(cue[1] or cue[2] == CUE_FLASHES for cue in cues):
        section["flashes"] = 1
    elif cues and cues[-1][0] == position and not cues[-1][2]:
        cues[-1][2] = CUE_FLASHES
    else:
        cues.append([position, 0, CUE_FLASHES])


def fade_the_text_away(section, position, ticks):
    section["cues"].append([position, ticks, CUE_FADES_THE_TEXT_AWAY])


def add_sound(section, position, cue):
    section["cues"].append([position, 0] + cue)


def window_effect_fields(section):
    if section["pace"] != TEXT_TYPES:
        return " %d %d %d" % (section["quake_moves_the_window"], section["white_to_black_frames"], section["pace"])
    if not section["quake_moves_the_window"] and not section["white_to_black_frames"]:
        return ""
    return " %d %d" % (section["quake_moves_the_window"], section["white_to_black_frames"])


def pause_for_the_script(section):
    section["ending"] = ENDING_PAUSE_THEN_NEXT if section["ending"] == ENDING_BY_ITSELF else ENDING_PAUSE_THEN_PRESS


def turn_page_by_itself(section, position, ticks):
    if section["ending"] == ENDING_PRESS:
        add_wait(section, position, ticks)
        section["ending"] = ENDING_BY_ITSELF
    elif section["ending"] == ENDING_PAUSE_THEN_PRESS:
        section["ending"] = ENDING_PAUSE_THEN_NEXT


def end_message_by_itself(section):
    section["ending"] = ENDING_BY_ITSELF if section["ending"] in (ENDING_PRESS, ENDING_BY_ITSELF) else ENDING_PAUSE_THEN_CLOSE


def finish_window(section):
    if section.pop("window_is_off"):
        section["hidden_cues"] = BOX_IS_HIDDEN_THROUGHOUT


def cue_rows(section, numbers=None):
    return ["cue " + " ".join(str(value) for value in cue[:2] + message_sounds.with_numbers(cue[2:], numbers or {})) if len(cue) > 3 else "cue %d %d %d" % tuple(cue) for cue in section["cues"]]


def add_plain_text(section, text, color, alignment=ALIGNED_LEFT):
    if color & LARGE_TEXT:
        alignment = ALIGNED_CENTER
    for character in text.replace("\r", ""):
        if character != "\n" and not character.isspace():
            section["alignments"].setdefault(sum(1 for other, _ in section["characters"] if other == "\n"), alignment)
        section["characters"].append((character, color))


def ticks_of_tag(verb, attribute_text, names=WAIT_TICKS_OF_NAME):
    value = dict(ATTRIBUTE_PATTERN.findall(attribute_text)).get("time", "0")
    if value in names:
        return names[value]
    if not value.isdigit():
        raise message_file.UnreadTagError("%s waits for a time this tool does not know: %s" % (verb, value))
    return int(value)


def set_quake(section, attribute_text):
    attributes = dict(ATTRIBUTE_PATTERN.findall(attribute_text))
    kind = attributes.get("type")
    if kind is not None and kind not in QUAKE_LEVEL_OF_TYPE:
        raise message_file.UnreadTagError("a talk page shakes at a level this tool does not know: " + kind)
    section["quake_level"] = QUAKE_LEVEL_OF_TYPE[kind] if kind is not None else QUAKE_LEVEL_UNLESS_NAMED
    section["quake_frames"] = int(attributes.get("frame", QUAKE_FRAMES_UNLESS_NAMED))


def apply_verb(sections, verb, color, attribute_text=""):
    if verb not in PAUSE_ENDING_VERBS:
        begin_again_after_a_pause(sections)
    section = sections[-1]
    position = len(section["characters"])
    if verb in COLOR_OF_TAG:
        return COLOR_OF_TAG[verb] | color & LARGE_TEXT
    if verb in SIZE_VERBS + (PICTURE_VERB, NO_DELAY_VERB):
        return set_the_words_apart(section, verb, color)
    if verb == "mes_white_in":
        section["reveal_is_fade"] = 1
    elif verb == "mes_pause":
        pause_for_the_script(section)
        section["pauses_so_far"] += 1
    elif verb == "mes_wait_set":
        add_wait(section, position, ticks_of_tag(verb, attribute_text))
    elif verb == "meswin":
        if not has_text(section):
            section["window_is_off"] = "off" in ATTRIBUTE_PATTERN.findall(attribute_text)[0]
    elif verb == "auto_pf":
        turn_page_by_itself(section, position, ticks_of_tag(verb, attribute_text))
        sections.append(new_section(section["window_is_off"]))
    elif verb == "auto_end":
        end_message_by_itself(section)
    elif verb == "mesflash":
        add_flash(section, position)
    elif verb == "mesquake":
        set_quake(section, attribute_text)
        section["quake_moves_the_window"] = 0
    elif verb == "mesquake_win":
        set_quake(section, attribute_text)
        section["quake_moves_the_window"] = 1
    elif verb == "mes_nakata_fade":
        section["white_to_black_frames"] = int(dict(ATTRIBUTE_PATTERN.findall(attribute_text))["frame"])
    elif verb == "mes_white_out":
        fade_the_text_away(section, position, ticks_of_tag(verb, attribute_text, FADE_TICKS_OF_NAME))
    elif verb in FACE_VERBS:
        show_face(sections, verb, attribute_text)
    elif verb in message_sounds.CUE_OF_TAG:
        add_sound(section, position, message_sounds.cue_of_tag(verb, attribute_text))
    elif verb not in NARRATION_VERBS:
        raise message_file.UnreadTagError("a talk page has a tag this tool does not know: " + verb)
    return color


#* func_0201721c doubles the letters, func_02018684 shows them at once as one centred picture, and func_020183d4 sets the delay after each letter
def set_the_words_apart(section, verb, color):
    if verb == PICTURE_VERB:
        section["pace"] = TEXT_IS_A_PICTURE
    elif verb == NO_DELAY_VERB:
        section["pace"] = TEXT_HAS_NO_DELAY
    return color | LARGE_TEXT if verb == "double" else color & ~LARGE_TEXT if verb == "double_end" else color


def names_a_sound(raw_text, position=0):
    return NAMED_SOUND_PATTERN.match(raw_text, position) is not None


def parse_page(raw_text):
    sections = [new_section()]
    color = COLOR_BLACK
    alignment = ALIGNED_LEFT
    position = 0
    for match in ANY_TAG_PATTERN.finditer(raw_text):
        if raw_text[position:match.start()].strip():
            begin_again_after_a_pause(sections)
        add_plain_text(sections[-1], raw_text[position:match.start()], color, alignment)
        position = match.end()
        icon = ICON_TAG_PATTERN.fullmatch(match.group(0))
        if icon is not None:
            if icon.group(1) not in CHARACTER_OF_ICON:
                raise line_renderer.LineRenderError("a talk shows an icon with no button: " + icon.group(1))
            begin_again_after_a_pause(sections)
            sections[-1]["characters"].append((CHARACTER_OF_ICON[icon.group(1)], color))
            continue
        parts = TAG_PATTERN.fullmatch(match.group(0))
        if parts is None:
            if match.group(0).startswith("<TRCK"):
                raise message_file.UnreadTagError("a talk page has a tag this tool cannot read: " + match.group(0))
            continue
        if parts.group(1) not in MESSAGE_VERBS:
            continue
        verb = parts.group(2)
        if verb in ALIGNMENT_OF_TAG:
            alignment = ALIGNMENT_OF_TAG[verb] if parts.group(1) != "TRCKEND" else ALIGNED_LEFT
        elif parts.group(1) != "TRCKEND":
            color = apply_verb(sections, verb, color, parts.group(3))
            if verb in FACE_VERBS:
                sections[-1]["face"]["sound_follows"] = names_a_sound(raw_text, position)
        elif verb in COLOR_OF_TAG:
            color = COLOR_BLACK | color & LARGE_TEXT
    if raw_text[position:].strip():
        begin_again_after_a_pause(sections)
    add_plain_text(sections[-1], raw_text[position:], color, alignment)
    return [section_lines(section) for section in sections]


def section_lines(section):
    finish_window(section)
    lines = [[]]
    glyphs_before = []
    for character, color in section["characters"]:
        glyphs_before.append((len(lines) - 1, len(lines[-1])))
        if character == "\n":
            lines.append([])
        else:
            lines[-1].append((character, color))
    glyphs_before.append((len(lines) - 1, len(lines[-1])))
    is_kept = ["".join(character for character, _ in line).strip() != "" for line in lines]
    first_glyph = [sum(len(lines[index]) for index in range(number) if is_kept[index]) for number in range(len(lines))]
    for cue in section["cues"]:
        number, column = glyphs_before[cue[0]]
        cue[0] = first_glyph[number] + (column if is_kept[number] else 0)
    section["alignments"] = [section["alignments"].get(number, ALIGNED_LEFT) for number in range(len(lines)) if is_kept[number]]
    section["lines"] = [line for line, kept in zip(lines, is_kept) if kept]
    del section["characters"]
    del section["pauses_so_far"]
    return section


def is_break_before(line, column):
    character = line[column][0]
    previous = line[column - 1][0]
    if previous.isspace():
        return not character.isspace()
    return (narration.is_wide_character(character) or narration.is_wide_character(previous)) and not unicodedata.category(character).startswith("P") and not character.isspace()


def break_column(line, widest, width_of):
    best = None
    for column in range(1, len(line)):
        kept = line[:column]
        while kept and kept[-1][0].isspace():
            kept = kept[:-1]
        if is_break_before(line, column) and width_of(kept) <= widest:
            best = column
    return best


def wrap_to_box(section, widest, width_of):
    if all(width_of(line) <= widest for line in section["lines"]):
        return
    glyph_count = sum(len(line) for line in section["lines"])
    waiting = [list(line) for line in section["lines"]]
    alignments = list(section["alignments"])
    wrapped = []
    wrapped_alignments = []
    while waiting:
        line = waiting.pop(0)
        alignment = alignments.pop(0)
        column = None if width_of(line) <= widest else break_column(line, widest, width_of)
        wrapped.append(line if column is None else line[:column])
        wrapped_alignments.append(alignment)
        if column is None:
            continue
        rest = line[column:]
        if waiting:
            glue = [] if narration.is_wide_character(rest[-1][0]) or rest[-1][0].isspace() else [(" ", rest[-1][1])]
            waiting[0] = rest + glue + waiting[0]
        else:
            waiting.append(rest)
            alignments.append(alignment)
    section["lines"] = wrapped
    section["alignments"] = wrapped_alignments
    wrapped_count = sum(len(line) for line in wrapped)
    for cue in section["cues"]:
        if cue[0] == glyph_count:
            cue[0] = wrapped_count


def measure_advance(font_path, work_folder, character, pixels_per_em=PIXELS_PER_EM):
    path = os.path.join(work_folder, "advance.txt")
    with open(path, "w", encoding="utf-8") as output:
        output.write(character)
    result = subprocess.run(["magick", "-size", "16x16", "xc:none", "-font", font_path, "-pointsize", "%g" % (pixels_per_em * SUPERSAMPLE), "-debug", "annotate", "-annotate", "+0+0", "@" + path, "null:"], stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    os.remove(path)
    origins = [float(value) for value in ORIGIN_PATTERN.findall(result.stderr.decode("utf-8", "replace"))]
    if result.returncode != 0 or not origins:
        raise line_renderer.LineRenderError("magick did not measure a glyph")
    return origins[-1] / SUPERSAMPLE


def icon_shape_arguments(character, font_path, size):
    middle = size // 2
    if character == ICON_CROSS:
        reach = size * 22 // 100
        return ["-fill", "white", "-stroke", "none", "-draw", "circle %d,%d %d,%d" % (middle, middle, middle, size - 2), "-fill", "none", "-stroke", "black", "-strokewidth", str(size // 9), "-draw", "line %d,%d %d,%d" % (middle - reach, middle - reach, middle + reach, middle + reach), "-draw", "line %d,%d %d,%d" % (middle - reach, middle + reach, middle + reach, middle - reach)]
    if character == ICON_TRIANGLE:
        half_width = size * 25 // 100
        top = size * 22 // 100
        bottom = size * 65 // 100
        return ["-fill", "white", "-stroke", "none", "-draw", "circle %d,%d %d,%d" % (middle, middle, middle, size - 2), "-fill", "none", "-stroke", "black", "-strokewidth", str(size // 10), "-draw", "polygon %d,%d %d,%d %d,%d" % (middle, top, middle + half_width, bottom, middle - half_width, bottom)]
    word = {ICON_L: "L", ICON_R: "R", ICON_SELECT: "SELECT"}[character]
    wide = ICON_WIDE_SIZE * SUPERSAMPLE if character == ICON_SELECT else size
    return ["-fill", "white", "-stroke", "none", "-draw", "roundrectangle 0,%d %d,%d %d,%d" % (size // 10, wide - 1, size - size // 10, size // 5, size // 5), "-font", font_path, "-pointsize", str(size * 45 // 100 if character == ICON_SELECT else size * 7 // 10), "-gravity", "center", "-fill", "black", "-annotate", "+0+0", word]


def white_pixels_with_alpha(alpha_values):
    pixels = bytearray(b"\xff\xff\xff\xff" * len(alpha_values))
    pixels[3::4] = alpha_values
    return pixels


def render_icon_glyph(font_path, work_folder, character):
    baseline_row, _ = line_renderer.line_box(PIXELS_PER_EM)
    width = ICON_WIDE_SIZE if character == ICON_SELECT else ICON_SIZE
    gray_path = os.path.join(work_folder, "icon.gray")
    size = ICON_SIZE * SUPERSAMPLE
    arguments = ["magick", "-size", "%dx%d" % (width * SUPERSAMPLE, size), "xc:black"] + icon_shape_arguments(character, font_path, size) + ["-colorspace", "gray", "-filter", "Box", "-resize", "%dx%d!" % (width, ICON_SIZE), "-depth", "8", "gray:" + gray_path]
    line_renderer.run_magick(arguments)
    with open(gray_path, "rb") as source:
        pixels = white_pixels_with_alpha(source.read())
    os.remove(gray_path)
    return {"advance": width + ICON_GAP, "width": width, "height": ICON_SIZE, "left": 0, "top": baseline_row - ICON_TOP_ABOVE_BASELINE, "pixels": bytes(pixels)}


def render_glyph(font_path, work_folder, glyph_name):
    character = glyph_name.lstrip(LARGE_MARK)
    pixels_per_em = LARGE_PIXELS_PER_EM if glyph_name != character else PIXELS_PER_EM
    if character in CHARACTER_OF_ICON.values():
        return render_icon_glyph(font_path, work_folder, character)
    baseline_row, line_height = line_renderer.line_box(pixels_per_em)
    canvas_width = pixels_per_em * 4 * SUPERSAMPLE
    canvas_height = line_height * 2 * SUPERSAMPLE
    origin_x = pixels_per_em * SUPERSAMPLE
    path = os.path.join(work_folder, "glyph.txt")
    rgba_path = os.path.join(work_folder, "glyph.rgba")
    with open(path, "w", encoding="utf-8") as output:
        output.write(character)
    arguments = ["magick", "-size", "%dx%d" % (canvas_width, canvas_height), "xc:none", "-font", font_path, "-pointsize", "%g" % (pixels_per_em * SUPERSAMPLE), "-fill", "white", "-annotate", "+%d+%d" % (origin_x, baseline_row * SUPERSAMPLE), "@" + path]
    advance = measure_advance(font_path, work_folder, character, pixels_per_em)
    glyph = {"advance": int(round(advance)), "width": 0, "height": 0, "left": 0, "top": 0, "pixels": b""}
    if character.strip():
        left, top, width, height = line_renderer.read_ink_box(arguments)
        if width > 0 and height > 0:
            cell_left = left // SUPERSAMPLE
            cell_top = top // SUPERSAMPLE
            cell_width = (left + width + SUPERSAMPLE - 1) // SUPERSAMPLE - cell_left
            cell_height = (top + height + SUPERSAMPLE - 1) // SUPERSAMPLE - cell_top
            line_renderer.run_magick(arguments + ["-crop", "%dx%d+%d+%d" % (cell_width * SUPERSAMPLE, cell_height * SUPERSAMPLE, cell_left * SUPERSAMPLE, cell_top * SUPERSAMPLE), "+repage", "-filter", "Box", "-resize", "%dx%d!" % (cell_width, cell_height), "-depth", "8", "rgba:" + rgba_path])
            with open(rgba_path, "rb") as source:
                pixels = bytearray(source.read())
            os.remove(rgba_path)
            line_renderer.set_every_color(pixels, (255, 255, 255))
            glyph.update({"width": cell_width, "height": cell_height, "left": cell_left - origin_x // SUPERSAMPLE, "top": cell_top, "pixels": bytes(pixels)})
    os.remove(path)
    return glyph


def packed_places(glyphs, width):
    x = ATLAS_CELL_GAP
    y = ATLAS_CELL_GAP
    row_height = 0
    placed = []
    for glyph in glyphs:
        if x + glyph["width"] + ATLAS_CELL_GAP > width:
            x = ATLAS_CELL_GAP
            y = y + row_height + ATLAS_CELL_GAP
            row_height = 0
        placed.append((x, y))
        x = x + ((glyph["width"] + 3) // 4 * 4) + ATLAS_CELL_GAP
        row_height = max(row_height, (glyph["height"] + 3) // 4 * 4)
    height = 4
    while height < y + row_height + ATLAS_CELL_GAP:
        height = height * 2
    return placed, height


def atlas_width_for(glyphs):
    for width in ATLAS_WIDTHS:
        if packed_places(glyphs, width)[1] <= ATLAS_HEIGHT_LIMIT:
            return width
    return ATLAS_WIDTHS[-1]


def build_atlas(glyphs):
    width = atlas_width_for(glyphs)
    placed, height = packed_places(glyphs, width)
    pixels = bytearray(b"\xff\xff\xff\x00" * (width * height))
    for glyph, (cell_x, cell_y) in zip(glyphs, placed):
        for row in range(glyph["height"]):
            start = (cell_y + row) * width * 4 + cell_x * 4
            pixels[start:start + glyph["width"] * 4] = glyph["pixels"][row * glyph["width"] * 4:(row + 1) * glyph["width"] * 4]
    return bytes(pixels), width, height, placed


def bake_font_atlas(fonts, work_folder, record, code, font_path, characters, font_texture=FONT_TEXTURE):
    settings = {"font": bake_record.sha256_of_bytes(fonts.pack_bytes(font_path)), "pixels_per_em": PIXELS_PER_EM, "large_pixels_per_em": LARGE_PIXELS_PER_EM}
    if fonts.fallbacks.get(font_path):
        settings["fallbacks"] = [bake_record.sha256_of_bytes(fonts.pack_bytes(path)) for path in fonts.fallbacks[font_path]]
    relative_path = "textures/" + font_texture + ".gtex"
    key = record.key_for(code, settings, "".join(characters).encode("utf-8"))
    details = record.details_of(relative_path)
    current = record.read_if_current(relative_path, key) if "glyph_rows" in details else None
    if current is not None:
        return bake_record.result_of_own_size(font_texture, current), details["glyph_rows"]
    fonts.require(font_path, "".join(character.lstrip(LARGE_MARK) for character in characters if character not in CHARACTER_OF_ICON.values()), may_fall_back=True)
    decoded_font = fonts.decoded_path(font_path)
    glyphs = [render_glyph(decoded_font if character in CHARACTER_OF_ICON.values() else fonts.decoded_path(fonts.font_for(font_path, character.lstrip(LARGE_MARK))), work_folder, character) for character in characters]
    pixels, width, height, placed = build_atlas(glyphs)
    blocks = texture_encoder.encode_rgba(work_folder, font_texture, width, height, pixels, "dxt5")
    gtex_bytes = asset_writers.gtex_bytes(width, height, asset_writers.FORMAT_DXT5, blocks)
    rows = [[cell_x, cell_y, glyph["width"], glyph["height"], glyph["left"], glyph["top"], glyph["advance"]] for glyph, (cell_x, cell_y) in zip(glyphs, placed)]
    record.store(relative_path, key, gtex_bytes, {"glyph_rows": rows})
    return bake_record.result_of_own_size(font_texture, gtex_bytes), rows


def layouts_by_ds_page(language_plain, offset):
    layouts = [None]
    for code, parameters in message_cues.control_codes(language_plain, offset):
        if code == FACE_CODE or code == POSE_CODE:
            layouts[-1] = {"code": code, "value": parameters[0], "frames": parameters[1] if code == POSE_CODE else 0}
        elif code == HEAD_CODE:
            layouts[-1] = {"code": code, "value": parameters[0]}
        elif code == NEW_PAGE_CODE:
            layouts.append(None)
    return layouts


def pauses_of_ds_message(language_plain, offset):
    import ds_set_text
    import ds_text

    fields = [ds_set_text.fields_of_step(step) for page in ds_set_text.page_items(ds_text.message_items(language_plain, offset)) for step in ds_set_text.steps_of_page(page)]
    return sum(pauses_of_page(one_page) for one_page in fields)


def pauses_of_page(page):
    return 1 if page["ending"] in ENDINGS_WITH_A_PAUSE else 0


def add_the_pauses_the_script_waits_for(label, sections, ds_pauses):
    missing = ds_pauses - sum(pauses_of_page(section) for section in sections)
    if missing == 0:
        return
    paused = [section for section in sections if section["ending"] in ENDINGS_WITH_A_PAUSE]
    if missing < 0 or not paused:
        raise message_file.MessageFileError("talk %s pauses %d times where the DS script waits for %d" % (label, ds_pauses - missing, ds_pauses))
    paused[-1]["more_pauses_after"] = missing


def read_from_ds_messages(section, read):
    import lmg_decode

    targets_by_plain = {}
    found = {}
    for label, plain in section["language_files"].items():
        if plain is None:
            continue
        identity = id(plain)
        if identity not in targets_by_plain:
            targets_by_plain[identity] = message_cues.label_targets(lmg_decode.read_labels(plain, lmg_decode.read_header(plain)))
        target = targets_by_plain[identity].get(own_labels.label_of(label))
        if target is not None:
            try:
                found[label] = read(plain, target)
            except message_cues.CueError:
                pass
    return found


def read_ds_faces(section):
    return read_from_ds_messages(section, layouts_by_ds_page)


def layout_of_attributes(attributes, symbols):
    value = attributes.get(FACE_ATTRIBUTE, "")
    if value.startswith(CUTIN_SYMBOL_PREFIX) and value in symbols:
        return {"code": POSE_CODE if attributes.get(FADE_ATTRIBUTE) else FACE_CODE, "value": symbols[value], "frames": FADE_WITH_A_SOUND}
    if value.startswith(HEAD_SYMBOL_PREFIX) and value in symbols:
        return {"code": HEAD_CODE, "value": symbols[value]}
    return None


def read_remaster_faces(packs, section, text_key):
    attributes = {}
    for path in sorted({path for pages in section["entries"].values() for path, _ in pages}):
        attributes.update(message_file.read_attributes(packs.read(path), text_key))
    return {label: [layout_of_attributes(attributes.get(name, {}), section["face_symbols"]) for _, name in pages] for label, pages in section["entries"].items()}


def faces_of(packs, section, text_key):
    return read_remaster_faces(packs, section, text_key) if "face_symbols" in section else read_ds_faces(section)


def system_line_section(text, line):
    words = text.split(" ")
    wrapped = text if "\n" in text else " ".join(words[:line["words_on_first_row"]]) + "\n" + " ".join(words[line["words_on_first_row"]:])
    section = new_section()
    section["ending"] = ENDING_HOLD_THEN_CLOSE
    section["center_x"] = line["center_x"]
    add_plain_text(section, wrapped, COLOR_SYSTEM_GREEN)
    return section_lines(section)


def centered_left(line, center_x, glyph_rows, glyph_of):
    width = sum(glyph_rows[glyph_of[character]][GLYPH_ROW_ADVANCE] for character, _ in line)
    return int(round(center_x - width / 2))


class UnknownHeadError(Exception):
    pass


def head_of(section, value, label):
    head = section.get("head_faces", {}).get(str(value))
    if head is None and value not in section.get("heads_without_a_picture", []):
        raise UnknownHeadError("%s shows head %d, which is neither in head_faces nor in heads_without_a_picture" % (label, value))
    return head


#* func_020542c0 swaps a face in place and fades it in, or slides it, and func_02018078 leaves its sound out when the message names one next
def fade_and_sound(code, frames, sound, sound_follows):
    named = NO_SOUND if sound_follows else sound
    if code != POSE_CODE:
        return 0, named
    if frames == FADE_WITH_A_SOUND:
        return FADE_WITH_A_SOUND_TICKS, named
    return max(frames, 1), NO_SOUND


def layout_of_page(section, layouts, label, page_index, sound_follows=False):
    entries = layouts.get(label, [])
    entry = entries[page_index] if page_index < len(entries) else None
    is_inherited = entry is None
    if is_inherited and page_index > 0:
        entry = next((value for value in reversed(entries[:page_index]) if value is not None), None)
    return layout_of_entry(section, entry, label, is_inherited, sound_follows)


def layout_of_entry(section, entry, label, is_inherited=False, sound_follows=False):
    layout = {"face": None, "flip": 0, "box": BOX_BOTTOM, "fade_ticks": 0, "sound": NO_SOUND}
    if entry is None:
        return layout
    if entry["code"] == HEAD_CODE:
        head = head_of(section, entry["value"], label)
        sound = section.get("head_sounds", {}).get(str(entry["value"]), NO_SOUND)
        return dict(layout, face=head, box=BOX_TOP_WITH_HEAD if head is not None else BOX_TOP_ALONE, sound=NO_SOUND if sound_follows else sound)
    if entry["value"] not in section["face_rows"]:
        return layout
    path, flip, sound = section["face_rows"][entry["value"]]
    fade_ticks, sound = fade_and_sound(FACE_CODE if is_inherited else entry["code"], entry.get("frames", 0), sound, sound_follows)
    return dict(layout, face=path, flip=flip, fade_ticks=fade_ticks, sound=sound)


#* a page whose text places its portraits starts with the portrait already on screen
def forget_the_page_layout(layouts, label, page_index):
    entries = layouts.setdefault(label, [])
    entries.extend([None] * (page_index + 1 - len(entries)))
    entries[page_index] = None


def layouts_of_sections(section, sections, page_layout, label):
    layouts = []
    layout = page_layout
    last_entry = None
    for one_section in sections:
        face = one_section.pop("face")
        if face is not None:
            if face["symbol"] not in section["portrait_symbols"]:
                raise message_file.UnreadTagError("%s shows a portrait this tool does not know: %s" % (label, face["symbol"]))
            last_entry = {"code": face["code"], "value": section["portrait_symbols"][face["symbol"]], "frames": face["frames"]}
            layout = layout_of_entry(section, last_entry, label, sound_follows=face["sound_follows"])
        layouts.append(layout)
        layout = dict(layout, fade_ticks=0)
    return layouts, last_entry


def glyph_shapes_of_rows(rows):
    return [tuple(int(value) for value in row.split()[1:]) for row in rows if row.startswith("glyph ")]


def ink_of_line(fields, shapes):
    x, y = int(fields[1]), int(fields[2])
    inked = [shapes[int(code) & ((1 << COLOR_SHIFT) - 1)] for code in fields[4:]]
    inked = [shape for shape in inked if shape[2] * shape[3] > 0]
    if not inked:
        return None
    return x + inked[0][4], y + min(shape[5] for shape in inked), y + max(shape[5] + shape[3] for shape in inked)


def ink_right_of_line(fields, shapes):
    x = int(fields[1])
    right = None
    for code in fields[4:]:
        shape = shapes[int(code) & ((1 << COLOR_SHIFT) - 1)]
        if shape[2] * shape[3] > 0:
            right = x + shape[4] + shape[2]
        x = x + shape[6]
    return right


def pages_of_rows(rows, fixed_talks):
    pages = []
    label = None
    for index, row in enumerate(rows):
        fields = row.split()
        if not fields:
            continue
        if fields[0] == "talk":
            label = fields[1]
        elif fields[0] == "page":
            pages.append({"box": int(fields[3]), "fixed": label in fixed_talks, "lines": []})
        elif fields[0] in LINE_ROWS and pages:
            pages[-1]["lines"].append(index)
    return pages


def shifted_row(row, shift):
    fields = row.split(" ")
    fields[0] = ALIGNED_LEFT
    fields[1] = str(int(fields[1]) + int(round(shift)))
    return " ".join(fields)


def place_page_lines(result, page, shapes, left_margin):
    box_left = BOX_LEFT[page["box"]]
    box_right = box_left + BOX_WIDTH_OF[page["box"]]
    flush = []
    for index in page["lines"]:
        fields = result[index].split()
        ink = ink_of_line(fields, shapes)
        if ink is None or fields[0] == ALIGNED_LEFT:
            flush.append((index, ink[0] if ink is not None else None, ink_right_of_line(fields, shapes)))
            continue
        right = ink_right_of_line(fields, shapes)
        wanted = box_right - left_margin if fields[0] == ALIGNED_RIGHT else (box_left + box_right + right - ink[0]) / 2.0
        result[index] = shifted_row(result[index], wanted - right)
    lefts = [left for _, left, _ in flush if left is not None]
    if not lefts:
        return
    shift = int(round(box_left + left_margin - min(lefts)))
    past = max(right for _, _, right in flush if right is not None) + shift - (box_right - LEAST_RIGHT_MARGIN)
    if past > 0:
        shift = shift - int(math.ceil(min(past, left_margin - LEAST_LEFT_MARGIN)))
    for index, _, _ in flush:
        result[index] = shifted_row(result[index], shift)


def even_left_margins(rows, fixed_talks=(), corner=0):
    shapes = glyph_shapes_of_rows(rows)
    pages = pages_of_rows(rows, set(fixed_talks))
    for page in pages:
        inks = [ink_of_line(rows[index].split(), shapes) for index in page["lines"]]
        inks = [ink for ink in inks if ink is not None]
        page["ink"] = (min(ink[0] for ink in inks), min(ink[1] for ink in inks), max(ink[2] for ink in inks)) if inks else None
    margins = {}
    for box in BOX_LEFT:
        movable = [page for page in pages if page["box"] == box and not page["fixed"] and page["ink"] is not None and page["ink"][1] >= BOX_TOP_EDGE[box] and page["ink"][2] <= BOX_TOP_EDGE[box] + BOX_HEIGHT_OF[box]]
        if not movable:
            continue
        most = max(len(page["lines"]) for page in movable)
        full = [page for page in movable if len(page["lines"]) == most]
        gaps = [((page["ink"][1] - BOX_TOP_EDGE[box]) + (BOX_TOP_EDGE[box] + BOX_HEIGHT_OF[box] - page["ink"][2])) / 2.0 for page in full]
        margins[box] = sorted(gaps)[len(gaps) // 2]
    result = list(rows)
    for page in pages:
        if page["fixed"] or page["ink"] is None or page["box"] not in margins:
            continue
        place_page_lines(result, page, shapes, margins[page["box"]] + corner)
    return result, margins


def lines_outside_their_box(rows):
    shapes = glyph_shapes_of_rows(rows)
    outside = []
    label = None
    box = BOX_BOTTOM
    for row in rows:
        fields = row.split()
        if fields[:1] == ["talk"]:
            label = fields[1]
        elif fields[:1] == ["page"]:
            box = int(fields[3])
        elif fields[:1] == [ALIGNED_LEFT]:
            ink = ink_of_line(fields, shapes)
            if ink is None:
                continue
            past = max(BOX_LEFT[box] - ink[0], ink_right_of_line(fields, shapes) - BOX_LEFT[box] - BOX_WIDTH_OF[box], BOX_TOP_EDGE[box] - ink[1], ink[2] - BOX_TOP_EDGE[box] - BOX_HEIGHT_OF[box])
            if past > 0:
                outside.append((label, "a line is %g px past the edge of its box" % past))
    return outside


def glyph_name(character, color):
    return LARGE_MARK + character if color & LARGE_TEXT else character


def glyph_names(line):
    return [glyph_name(character, color) for character, color in line]


def pixels_per_em_of(label, lines):
    sizes = {LARGE_PIXELS_PER_EM if color & LARGE_TEXT else PIXELS_PER_EM for line in lines for character, color in line if not character.isspace()}
    if len(sizes) > 1:
        raise message_file.UnreadTagError(label + " has words of two sizes on one page, which this tool cannot place")
    return sizes.pop() if sizes else PIXELS_PER_EM


def line_tops(line_count, box_top, box_height, pixels_per_em=PIXELS_PER_EM):
    baseline_row, _ = line_renderer.line_box(pixels_per_em)
    pitch = min(LINE_PITCH * pixels_per_em / PIXELS_PER_EM, (box_height - 2 * LEAST_MARGIN_ABOVE - pixels_per_em) / max(line_count - 1, 1))
    block_height = (line_count - 1) * pitch + pixels_per_em
    first_ink_top = box_top + (box_height - block_height) / 2
    first_top = first_ink_top - (baseline_row - pixels_per_em * narration.TALLEST_INK_ABOVE_BASELINE_EM)
    return [int(round(first_top + index * pitch)) for index in range(line_count)]


def read_all_pages(packs, section, text_key):
    entries = section["entries"]
    by_file = {}
    for label, pages in entries.items():
        for path, name in pages:
            by_file.setdefault(path, []).append(name)
    texts = {}
    for path, names in by_file.items():
        texts[path] = message_file.read_entries(packs.read(path), names, text_key)
    return {label: [texts[path][name] for path, name in pages] for label, pages in entries.items()}


def faces_the_set_will_use(packs, set_description, text_key):
    section = set_description.get("talk")
    if section is None or "entries" not in section:
        return []
    return parse_all_pages(packs, section, text_key)[2]


def parse_all_pages(packs, section, text_key):
    raw_pages = read_all_pages(packs, section, text_key)
    faces = faces_of(packs, section, text_key)
    left_out = set(section.get("pages_left_out", []))
    every_name = {name for pages in section["entries"].values() for _, name in pages}
    if left_out - every_name:
        raise message_file.MissingEntryError("pages_left_out names no talk page: " + ", ".join(sorted(left_out - every_name)))
    parsed = {}
    characters = set()
    used_faces = []
    skipped = 0
    for label, pages in raw_pages.items():
        parsed[label] = []
        for page_index, raw_text in enumerate(pages):
            if section["entries"][label][page_index][1] in left_out:
                continue
            try:
                sections = parse_page(raw_text)
            except message_file.MessageFileError:
                skipped = skipped + 1
                continue
            if any(one_section["face"] is not None for one_section in sections):
                forget_the_page_layout(faces, label, page_index)
            page_layout = layout_of_page(section, faces, label, page_index, names_a_sound(raw_text))
            layouts, tagged_entry = layouts_of_sections(section, sections, page_layout, label)
            if tagged_entry is not None:
                faces[label][page_index] = tagged_entry
            parsed[label].append((sections, layouts))
            for one_section, layout in zip(sections, layouts):
                if layout["face"] is not None and layout["face"] not in used_faces:
                    used_faces.append(layout["face"])
                for line in one_section["lines"]:
                    characters.update(glyph_names(line))
    for label, ds_pauses in read_from_ds_messages(section, pauses_of_ds_message).items():
        add_the_pauses_the_script_waits_for(label, [one_section for page in parsed.get(label, []) for one_section in page[0]], ds_pauses)
    if skipped:
        print("talk pages skipped: %d" % skipped)
    for label, line in section.get("system_lines", {}).items():
        one_section = system_line_section(section["system_line_texts"][label], line)
        parsed[label] = [([one_section], [layout_of_entry(section, None, label)])]
        for one_line in one_section["lines"]:
            characters.update(character for character, _ in one_line)
    return parsed, characters, used_faces


def bake_talk(packs, set_description, text_key, work_folder, record, code, font_texture=FONT_TEXTURE):
    section = set_description.get("talk")
    if section is None or "entries" not in section:
        return {}, [], [], []
    parsed, characters, used_faces = parse_all_pages(packs, section, text_key)
    ordered_characters = sorted(characters)
    fonts = narration.TextFonts(packs, work_folder, set_description.get("font_fallbacks"))
    result, glyph_rows = bake_font_atlas(fonts, work_folder, record, code, section["font"], ordered_characters, font_texture)
    glyph_of = {character: index for index, character in enumerate(ordered_characters)}

    def width_of(line):
        return sum(glyph_rows[glyph_of[name]][GLYPH_ROW_ADVANCE] for name in glyph_names(line))

    rows = ["font " + font_texture]
    rows.extend("glyph " + " ".join(str(value) for value in row) for row in glyph_rows)
    rows.extend(message_sounds.balloon_sound_rows(section.get("balloon_sounds", {})))
    for label, pages in parsed.items():
        rows.append("talk " + label)
        for sections, layouts in pages:
            for one_section, layout in zip(sections, layouts):
                box_kind = layout["box"]
                face_name = chapter_assets.face_texture_name(layout["face"]) if layout["face"] is not None else NO_FACE
                box_top = TOP_BOX_TOP if box_kind != BOX_BOTTOM else BOTTOM_BOX_TOP
                box_height = TOP_BOX_HEIGHT if box_kind != BOX_BOTTOM else BOTTOM_BOX_HEIGHT
                text_left = {BOX_BOTTOM: BOTTOM_TEXT_LEFT, BOX_TOP_ALONE: TOP_TEXT_LEFT, BOX_TOP_WITH_HEAD: TOP_WITH_HEAD_TEXT_LEFT}[box_kind]
                wrap_to_box(one_section, BOX_WIDTH_OF[box_kind] - LEAST_LEFT_MARGIN - LEAST_RIGHT_MARGIN, width_of)
                rows.append("page %s %d %d %d %d %d %d %d %d %d %d %d %d" % (face_name, layout["flip"], box_kind, one_section["reveal_is_fade"], one_section["ending"], len(one_section["lines"]), layout["fade_ticks"], one_section["flashes"], one_section["quake_level"], one_section["quake_frames"], layout["sound"], one_section["more_pauses_after"], one_section["hidden_cues"]) + window_effect_fields(one_section))
                rows.extend(cue_rows(one_section, section.get("sound_numbers")))
                tops = line_tops(len(one_section["lines"]), box_top, box_height, pixels_per_em_of(label, one_section["lines"]))
                for line, alignment, top in zip(one_section["lines"], one_section["alignments"], tops):
                    codes = " ".join(str(glyph_of[glyph_name(character, color)] | ((color & ~LARGE_TEXT) << COLOR_SHIFT)) for character, color in line)
                    line_left = centered_left(line, one_section["center_x"], glyph_rows, glyph_of) if "center_x" in one_section else text_left
                    rows.append("%s %d %d %d %s" % (alignment, line_left, top, len(line), codes))
    rows, _ = even_left_margins(rows, list(section.get("system_lines", {})), section.get("box_corner", 0))
    return {TALK_FILE: ("\n".join(rows) + "\n").encode("ascii")}, [result], lines_outside_their_box(rows), used_faces


def talk_texture_names(talk_files):
    names = []
    for text in talk_files.values():
        first_row = text.split(b"\n", 1)[0].decode("ascii").split()
        names.append(first_row[1] if len(first_row) == 2 and first_row[0] == "font" else FONT_TEXTURE)
    return names


def print_talk_summary(talk_files):
    for text in talk_files.values():
        rows = text.decode("ascii").split("\n")
        print("talk: %d glyphs, %d messages, %d pages, %d lines" % (sum(row.startswith("glyph ") for row in rows), sum(row.startswith("talk ") for row in rows), sum(row.startswith("page ") for row in rows), sum(row.startswith("line ") for row in rows)))
