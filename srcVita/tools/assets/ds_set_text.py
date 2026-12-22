import hashlib
import operator
import struct

import asset_writers
import bake_record
import chapter_assets
import ds_one_screen
import ds_rom
import ds_shouts
import ds_sprites
import ds_talk_icons
import ds_text
import ds_textures
import lz
import message_sounds
import narration
import own_labels
import talk_assets
import texture_encoder

TEXTURE_FOLDER = "textures"
CODE_FILES = ["ds_set_text.py", "ds_text.py", "ds_talk_icons.py", "ds_shouts.py", "texture_encoder.py", "ds_one_screen.py", "ds_one_screen.json"]
DS_STEP = 16
SCREEN_STEP = 45
CAMERA_LEFT_ON_SCREEN = 120
CAMERA_TOP_ON_SCREEN = 2
SCREEN_CENTER_X = 480
SCREEN_HEIGHT = 544
RGBA_BYTES = 4
PACK_PATH = "cpac_2d.bin"
TEXT_PALETTE_BLOCK = 0
TEXT_PALETTE_ENTRY = 5
PALETTE_COLORS = 16
NARRATION_COLOR = 3
TALK_COLOR = 15
COLOR_GROUP_SIZE = 3
WINDOW_TABLE_ADDRESS = 0x02084a8c
WINDOW_ROW_SIZE = 18
NARRATION_ROW = 3
BOTTOM_ROW = 0
TOP_ROW = 4
NARRATION_WIDTH = 0x100
WINDOW_LIFT_OFFSET = -1
SMALL_KIND_LIFT = -1
LARGE_KIND_LIFT = -7
SMALL_KIND_LIMIT = 2
POS_Y_CODE = 0x20
MONO_TYPE_CODE = 0x22
FLASH_CODE = 0x0f
SHAKE_CODE = 0x10
SHAKE_WITH_WINDOW_CODE = 0x27
WHITE_OUT_CODE = 0x25
WHITE_TO_BLACK_CODE = 0x2c
PAUSE_CODE = 0x21
AUTO_END_CODE = 0x23
CENTER_CODE = 0x03
RIGHT_CODE = 0x2f
WINDOW_ON_CODE = 0x06
WINDOW_OFF_CODE = 0x07
WAIT_CODE = 0x0c
SOUND_CODE = 0x0d
DELAY_CODE = 0x04
MARK_AS_READ_CODE = 0x2d
LAYOUT_CODES = (talk_assets.FACE_CODE, talk_assets.POSE_CODE, talk_assets.HEAD_CODE)
ALIGNMENT_OF_CODE = {CENTER_CODE: talk_assets.ALIGNED_CENTER, RIGHT_CODE: talk_assets.ALIGNED_RIGHT}
WHITE_IN_CODE = 0x24
CODES_READ_ELSEWHERE = LAYOUT_CODES + tuple(ALIGNMENT_OF_CODE) + (ds_text.NEW_LINE, ds_text.NEW_GROUP, ds_text.COLOR, ds_text.DOUBLE_WIDTH_TOGGLE, MARK_AS_READ_CODE)
TINT_OF_DS_COLOR = {15: 0, 6: 1, 9: 2, 12: 3, 3: 0}
SYSTEM_LINE_TINT = talk_assets.COLOR_SYSTEM_GREEN
FULL_ALPHA = 255
WHITE = b"\xff\xff\xff"
CLEAR = b"\x00\x00\x00\x00"
LETTER_LIMIT = 512
GLYPH_LIMIT = 4096
HEAD_TABLE_ADDRESS = 0x02099cb0
HEAD_ROW_SIZE = 6
HEAD_ICON_OFFSET = 2
HEAD_SOUND_OFFSET = 4
HEAD_ROW_COUNT = 14
NO_HEAD_TEXTURE = 0xffff
FACE_NAME = "ds_face_%d"
FACE_CODE_FILES = ["ds_set_text.py", "ds_textures.py"]


class DsSetTextError(ValueError):
    pass


def screen_of(ds_pixel):
    return -((-ds_pixel * SCREEN_STEP) // DS_STEP)


def ds_of(screen_pixel):
    return (screen_pixel * DS_STEP) // SCREEN_STEP


def screen_x_of(ds_x):
    return CAMERA_LEFT_ON_SCREEN + screen_of(ds_x)


def screen_y_of(ds_y):
    return CAMERA_TOP_ON_SCREEN + screen_of(ds_y)


def read_window_rows(arm9):
    rows = {}
    for row in (BOTTOM_ROW, NARRATION_ROW, TOP_ROW):
        x, y, width, height, lift, left, *tops = struct.unpack_from("<9h", arm9, WINDOW_TABLE_ADDRESS - ds_text.ARM9_LOAD_ADDRESS + WINDOW_ROW_SIZE * row)
        rows[row] = {"x": x, "y": y, "width": width, "height": height, "lift": lift, "left": left, "tops": tops}
    return rows


def top_of_kind(window, kind):
    if kind == 1:
        return window["tops"][0]
    if kind == 2:
        return window["tops"][1]
    return window["tops"][2]


def lift_of_kind(kind):
    return SMALL_KIND_LIFT if kind <= SMALL_KIND_LIMIT else LARGE_KIND_LIFT


def text_palette(palette_bytes):
    words = struct.unpack_from("<%dH" % PALETTE_COLORS, palette_bytes)
    return [bytes(color) for color in ds_text.palette_of_bgr555(words)]


def read_text_palette(pack_bytes):
    return text_palette(ds_sprites.SpritePack(pack_bytes).entry(TEXT_PALETTE_BLOCK, TEXT_PALETTE_ENTRY))


def ink_alphas(palette, color):
    alphas = {}
    for nibble in range(1, COLOR_GROUP_SIZE + 1):
        red, green, blue, _ = palette[nibble + color - COLOR_GROUP_SIZE]
        alphas[nibble] = FULL_ALPHA - (red + green + blue + 1) // 3
    return alphas


def first_parameter(items, code):
    for item in items:
        if item[0] == "control" and item[1] == code and item[2]:
            return item[2][0]
    return None


def has_glyphs(line):
    return any(item[0] == "char" for item in line["items"])


def font_digest(font):
    digest = hashlib.sha256()
    for part in (font.glyphs, font.widths, font.profiles, repr(font.shape).encode("ascii"), repr(sorted(font.icon_widths.items())).encode("ascii")):
        digest.update(part)
    return digest.hexdigest()


def scaled_rgba(ds_pixels, left, top, width, height):
    rows = {}
    for x, y, color in ds_pixels:
        rows.setdefault(y, {})[x] = color
    column_sources = [ds_of(left + column - CAMERA_LEFT_ON_SCREEN) for column in range(width)]
    rgba = bytearray()
    for row in range(height):
        source = rows.get(ds_of(top + row - CAMERA_TOP_ON_SCREEN), {})
        rgba.extend(b"".join(source.get(column, CLEAR) for column in column_sources))
    return bytes(rgba)


def narration_line_image(font, palette, items, color, window, ds_top):
    pixels, _, _, color = ds_text.draw_items(font, items, color)
    width = ds_text.measured_width(font, items)
    ds_left = window["x"] + max((NARRATION_WIDTH - width) // 2, 0)
    if not pixels:
        return None, color
    placed = [(ds_left + x, ds_top + y, palette[index]) for x, y, index in pixels]
    left = screen_x_of(min(x for x, _, _ in placed))
    right = screen_x_of(max(x for x, _, _ in placed) + 1)
    top = screen_y_of(min(y for _, y, _ in placed))
    bottom = screen_y_of(max(y for _, y, _ in placed) + 1)
    half = max(SCREEN_CENTER_X - left, right - SCREEN_CENTER_X)
    texture_left = SCREEN_CENTER_X - half
    image = {"width": 2 * half, "height": bottom - top, "top": top, "ink_width": right - left}
    image["rgba"] = scaled_rgba(placed, texture_left, top, image["width"], image["height"])
    return image, color


def narration_pitch(font, window):
    return font.shape["line_height"] + window["lift"] + WINDOW_LIFT_OFFSET


def narration_group_gap(font, window):
    return 2 * narration_pitch(font, window) - font.shape["line_height"]


def narration_tops(font, page, pos_y, window):
    pitch = narration_pitch(font, window)
    group_top = pos_y
    tops = []
    for group_index, paragraph in enumerate(page):
        if group_index > 0:
            group_top = group_top + font.shape["line_height"] + (len(page[group_index - 1]) - 1) * pitch + narration_group_gap(font, window)
        tops.append([group_top + row * pitch for row in range(len(paragraph))])
    return tops


def items_of_page(page):
    return [item for paragraph in page for line in paragraph for item in line["items"]]


#* native starts each page at the default height, a page's own tag moves only that page, func_02019964 and func_02019b18
def pos_y_of_page(page):
    pos_y = first_parameter(items_of_page(page), POS_Y_CODE)
    return narration.DEFAULT_POS_Y if pos_y is None else pos_y


class Baker:
    def __init__(self, record, font, palette, windows):
        self.record = record
        self.windows = windows
        self.font = font
        self.palette = palette
        self.code = bake_record.code_fingerprint(CODE_FILES)
        self.settings = {"font": font_digest(font), "palette": b"".join(palette).hex()}
        self.texture_paths = []
        self.texture_sizes = {}

    def keep(self, name, relative_path, gtex_bytes):
        width, height, _ = asset_writers.read_gtex_header(gtex_bytes)
        self.texture_paths.append(relative_path)
        self.texture_sizes[name] = (width, height)

    def narration_line(self, name, items, color, ds_top):
        relative_path = TEXTURE_FOLDER + "/" + name + ".gtex"
        key = self.record.key_for(self.code, dict(self.settings, top=ds_top, color=color), repr(items).encode("ascii"))
        details = self.record.details_of(relative_path)
        current = self.record.read_if_current(relative_path, key) if "top_y" in details else None
        if current is not None:
            self.keep(name, relative_path, current)
            return details, details["end_color"]
        image, end_color = narration_line_image(self.font, self.palette, items, color, self.windows[NARRATION_ROW], ds_top)
        if image is None:
            return None, end_color
        if image["top"] + image["height"] > SCREEN_HEIGHT:
            raise DsSetTextError("DS narration runs off the bottom of the screen: " + name)
        gtex_bytes = asset_writers.gtex_bytes(image["width"], image["height"], asset_writers.FORMAT_RGBA8888, image["rgba"])
        details = {"top_y": image["top"], "natural_width": image["ink_width"], "end_color": end_color}
        self.record.store(relative_path, key, gtex_bytes, details)
        self.keep(name, relative_path, gtex_bytes)
        return details, end_color

    def narration_message(self, label, message):
        color = NARRATION_COLOR
        paragraphs = []
        line_index = 0
        for page in message["pages"]:
            for paragraph, tops in zip(page, narration_tops(self.font, page, pos_y_of_page(page), self.windows[NARRATION_ROW])):
                lines = []
                for line, ds_top in zip(paragraph, tops):
                    if not has_glyphs(line):
                        continue
                    name = narration.line_texture_name(label, line_index)
                    details, color = self.narration_line(name, line["items"], color, ds_top)
                    if details is None:
                        continue
                    line_index = line_index + 1
                    lines.append({"id": line_index, "texture": name, "top_y": details["top_y"], "natural_width": details["natural_width"]})
                paragraphs.append(lines)
        ends = [item[2][0] for item in message["items"] if item[0] == "control" and item[1] == ds_text.AUTO_PAGE and item[2]]
        return {"paragraphs": paragraphs, "pos_y": pos_y_of_page(message["pages"][0]), "mono_type": first_parameter(message["items"], MONO_TYPE_CODE), "auto_pf": ends[0] if ends else None}


class GlyphShapes:
    def __init__(self, font):
        self.font = font
        self.gaps = {}
        self.shapes = {}
        self.shape = font.shape

    def needs_gap(self, code, previous):
        if (code, previous) not in self.gaps:
            self.gaps[(code, previous)] = self.font.needs_gap(code, previous)
        return self.gaps[(code, previous)]

    def glyph_of(self, code):
        if code not in self.shapes:
            bearing, _ = self.font.width_pair(code)
            shift_x = -bearing if bearing != 0 else 0
            shift_y = self.font.raise_of(code) + (self.font.descent(code) if bearing != 0 else 0)
            pixels = []
            for row, values in enumerate(self.font.glyph(code, COLOR_GROUP_SIZE)):
                for column, value in enumerate(values):
                    if value != 0:
                        pixels.append((shift_x + column, shift_y + row, value))
            self.shapes[code] = (self.font.advance(code), tuple(pixels))
        return self.shapes[code]


def shapes_of(font):
    return font if isinstance(font, GlyphShapes) else GlyphShapes(font)


def placed_glyphs(font, items, color):
    shapes = shapes_of(font)
    cursor = 0
    previous = ds_text.NO_CODE
    placed = []
    for item in items:
        if item[0] == "control":
            if item[1] == ds_text.COLOR and item[2]:
                color = item[2][0]
            previous = ds_text.CONTROL_CODE_BASE + item[1]
            continue
        code = item[1]
        if code in shapes.font.icon_widths:
            placed.append({"x": cursor, "pixels": (), "color": color, "icon": code})
            cursor = cursor + shapes.font.icon_widths[code] + 2 * ds_text.LETTER_GAP
            previous = code
            continue
        advance, pixels = shapes.glyph_of(code)
        x = cursor
        if shapes.needs_gap(code, previous):
            x = x + ds_text.LETTER_GAP
            advance = advance + ds_text.LETTER_GAP
        placed.append({"x": x, "pixels": pixels, "color": color})
        cursor = cursor + advance
        previous = code
    for glyph, following in zip(placed, placed[1:] + [{"x": cursor}]):
        glyph["advance"] = following["x"] - glyph["x"]
    return placed, color


def glyph_cell(pixels, phase_y, alphas):
    screen_pixels = []
    for x, y, nibble in pixels:
        for column in range(screen_of(x), screen_of(x + 1)):
            for row in range(screen_of(phase_y + y), screen_of(phase_y + y + 1)):
                screen_pixels.append((column, row - screen_of(phase_y), nibble))
    if not screen_pixels:
        return {"width": 0, "height": 0, "left": 0, "top": 0, "pixels": b""}
    left = min(column for column, _, _ in screen_pixels)
    top = min(row for _, row, _ in screen_pixels)
    width = max(column for column, _, _ in screen_pixels) + 1 - left
    height = max(row for _, row, _ in screen_pixels) + 1 - top
    rgba = bytearray(WHITE + b"\x00") * (width * height)
    for column, row, nibble in screen_pixels:
        rgba[((row - top) * width + column - left) * RGBA_BYTES + 3] = alphas[nibble]
    return {"width": width, "height": height, "left": left, "top": top, "pixels": bytes(rgba)}


class TalkGlyphs:
    def __init__(self, alphas, keeps_row_phase=True, icons=None, shouts=None):
        self.alphas = alphas
        self.shouts = shouts or {}
        self.keeps_row_phase = keeps_row_phase
        self.icons = icons or {}
        self.keys = {}

    def id_of(self, glyph, ds_x, ds_y):
        art = self.icons.get(glyph.get("icon"))
        phase_y = ds_y % DS_STEP if (glyph["pixels"] or art is not None) and self.keeps_row_phase else 0
        shape = ("icon", glyph["icon"]) if art is not None else ("shout", glyph["pixels"]) if glyph.get("is_a_shout") else glyph["pixels"]
        key = (shape, phase_y, screen_of(ds_x + glyph["advance"]) - screen_of(ds_x))
        if key not in self.keys:
            self.keys[key] = len(self.keys)
        return self.keys[key]

    def cells(self):
        cells = []
        for pixels, phase_y, advance in self.keys:
            if pixels[:1] == ("icon",):
                cell = ds_talk_icons.icon_cell(self.icons[pixels[1]], phase_y, screen_of)
            elif pixels[:1] == ("shout",):
                cell = glyph_cell(pixels[1], phase_y, ds_shouts.OWN_ALPHAS)
            else:
                cell = glyph_cell(pixels, phase_y, self.alphas)
            cell["advance"] = advance
            cells.append(cell)
        return cells


def page_line_count(items):
    return 1 + sum(1 for item in items if item[0] == "control" and item[1] == ds_text.NEW_LINE)


def is_control(item, *codes):
    return item[0] == "control" and item[1] in codes


def talk_layout(items):
    entry = None
    for position, item in enumerate(items):
        if is_control(item, *LAYOUT_CODES):
            entry = {"code": item[1], "value": item[2][0] if item[2] else 0, "frames": item[2][1] if item[1] == talk_assets.POSE_CODE else 0, "sound_follows": any(is_control(following, SOUND_CODE) for following in items[position + 1:position + 2])}
    return entry


#* a page holds what stands before a pause on screen until the script forwards it, func_020181c8
def steps_of_page(items):
    steps = [{"items": [], "ending": None}]
    paused = False
    has_face = False
    has_text = False
    for item in items:
        ending = None
        if not has_text and paused and (is_visible_char(item) or item[0] == "control" and item[1] not in (AUTO_END_CODE, ds_text.AUTO_PAGE)):
            ending = talk_assets.ENDING_PAUSE_THEN_NEXT
        elif not has_text and has_face and is_control(item, *LAYOUT_CODES):
            ending = talk_assets.ENDING_BY_ITSELF
        if ending is not None:
            steps[-1]["ending"] = ending
            steps.append({"items": [], "ending": None})
            has_face = False
        paused = is_control(item, PAUSE_CODE) or paused and ending is None
        has_face = has_face or is_control(item, *LAYOUT_CODES)
        has_text = has_text or is_visible_char(item)
        steps[-1]["items"].append(item)
    return steps


class Faces:
    def __init__(self, face_rows=None, head_textures=None, head_sounds=None):
        self.face_rows = face_rows or {}
        self.head_sounds = head_sounds or {}
        self.head_textures = {int(value): texture for value, texture in (head_textures or {}).items()}
        self.used = []

    def name_of(self, texture):
        if texture not in self.used:
            self.used.append(texture)
        return FACE_NAME % texture

    def of_layout(self, layout):
        if layout is None:
            return talk_assets.NO_FACE, 0, talk_assets.BOX_BOTTOM
        code, value = layout["code"], layout["value"]
        if code == talk_assets.HEAD_CODE:
            if value in self.head_textures:
                return self.name_of(self.head_textures[value]), 0, talk_assets.BOX_TOP_WITH_HEAD
            return talk_assets.NO_FACE, 0, talk_assets.BOX_TOP_WITH_HEAD if not self.head_textures else talk_assets.BOX_TOP_ALONE
        if value not in self.face_rows:
            return talk_assets.NO_FACE, 0, talk_assets.BOX_BOTTOM
        texture, flip, _ = self.face_rows[value]
        return self.name_of(texture), flip, talk_assets.BOX_BOTTOM

    def fade_and_sound(self, layout):
        if layout is None:
            return 0, talk_assets.NO_SOUND
        if layout["code"] == talk_assets.HEAD_CODE:
            sound = self.head_sounds.get(layout["value"], talk_assets.NO_SOUND)
        else:
            sound = self.face_rows.get(layout["value"], (None, 0, talk_assets.NO_SOUND))[2]
        return talk_assets.fade_and_sound(layout["code"], layout["frames"], sound, layout["sound_follows"])


def read_face_rows(arm9):
    rows = {}
    for face_id in range(1, chapter_assets.FACE_ROW_COUNT):
        texture, sound, flip, _, _, _, _ = struct.unpack_from("<7H", arm9, chapter_assets.FACE_TABLE_ADDRESS - chapter_assets.ARM9_LOAD_ADDRESS + chapter_assets.FACE_ROW_SIZE * face_id)
        if texture != chapter_assets.NO_FACE_RESOURCE and texture >= chapter_assets.FIRST_FACE_RESOURCE:
            rows[face_id] = (texture, flip, sound)
    return rows


def read_head_textures(arm9):
    textures = {}
    for value in range(1, HEAD_ROW_COUNT + 1):
        texture, = struct.unpack_from("<H", arm9, HEAD_TABLE_ADDRESS - ds_text.ARM9_LOAD_ADDRESS + HEAD_ROW_SIZE * (value - 1) + HEAD_ICON_OFFSET)
        if texture != NO_HEAD_TEXTURE:
            textures[value] = texture
    return textures


def read_head_sounds(arm9):
    base = HEAD_TABLE_ADDRESS - ds_text.ARM9_LOAD_ADDRESS + HEAD_SOUND_OFFSET
    return {value: struct.unpack_from("<H", arm9, base + HEAD_ROW_SIZE * (value - 1))[0] for value in range(1, HEAD_ROW_COUNT + 1)}


def bake_face_textures(record, textures, faces):
    code = bake_record.code_fingerprint(FACE_CODE_FILES)
    paths = []
    sizes = {}
    refused = []
    for texture in faces.used:
        name = FACE_NAME % texture
        relative_path = TEXTURE_FOLDER + "/" + name + ".gtex"
        try:
            source = textures.texture_bytes(texture)
            key = record.key_for(code, {"texture": texture}, source)
            gtex_bytes = record.read_if_current(relative_path, key)
            if gtex_bytes is None:
                width, height, rgba = ds_textures.decode(source)
                gtex_bytes = asset_writers.gtex_bytes(width, height, asset_writers.FORMAT_RGBA8888, rgba)
                record.store(relative_path, key, gtex_bytes)
        except ds_textures.TextureRefused as error:
            refused.append("%d (%s)" % (texture, error))
            continue
        width, height, _ = asset_writers.read_gtex_header(gtex_bytes)
        paths.append(relative_path)
        sizes[name] = (width, height)
    if refused:
        print("ds faces with no decoded texture: %d (%s)" % (len(refused), ", ".join(refused[:12])))
    return paths, sizes


def page_items(items):
    pages = [[]]
    for item in items:
        if item[0] == "control" and item[1] in ds_text.PAGE_ENDS:
            if item[1] == ds_text.AUTO_PAGE:
                pages[-1].append(item)
            pages.append([])
        else:
            pages[-1].append(item)
    return pages


def is_visible_char(item):
    return item[0] == "char" and item[1] != ds_text.SPACE_CODE


def talk_page_fields(page, window_is_off=False):
    fields = {"reveal_is_fade": 0, "ending": talk_assets.ENDING_PRESS, "flashes": 0, "quake_level": 0, "quake_frames": 0, "quake_moves_the_window": 0, "white_to_black_frames": 0, "pace": talk_assets.TEXT_TYPES, "cues": [], "hidden_cues": 0, "window_is_off": window_is_off}
    glyph_count = 0
    has_text = False
    for item in page:
        if item[0] == "char":
            if is_visible_char(item):
                has_text = True
            glyph_count = glyph_count + 1
            continue
        if item[0] != "control":
            continue
        if item[1] == WHITE_IN_CODE:
            fields["reveal_is_fade"] = 1
        elif item[1] == PAUSE_CODE:
            talk_assets.pause_for_the_script(fields)
        elif item[1] == WAIT_CODE:
            talk_assets.add_wait(fields, glyph_count, item[2][0])
        elif item[1] in (WINDOW_ON_CODE, WINDOW_OFF_CODE):
            if not has_text:
                fields["window_is_off"] = item[1] == WINDOW_OFF_CODE
        elif item[1] == ds_text.AUTO_PAGE:
            talk_assets.turn_page_by_itself(fields, glyph_count, item[2][0] if item[2] else 0)
        elif item[1] == AUTO_END_CODE:
            talk_assets.end_message_by_itself(fields)
        elif item[1] == FLASH_CODE:
            talk_assets.add_flash(fields, glyph_count)
        elif item[1] in (SHAKE_CODE, SHAKE_WITH_WINDOW_CODE) and len(item[2]) == 2:
            fields["quake_level"], fields["quake_frames"] = item[2]
            fields["quake_moves_the_window"] = int(item[1] == SHAKE_WITH_WINDOW_CODE)
        elif item[1] in message_sounds.CUE_OF_CODE:
            talk_assets.add_sound(fields, glyph_count, message_sounds.cue_of_code(item[1], item[2]))
        elif item[1] == WHITE_TO_BLACK_CODE:
            fields["white_to_black_frames"] = item[2][0]
        elif item[1] == WHITE_OUT_CODE:
            talk_assets.fade_the_text_away(fields, glyph_count, item[2][0])
        elif item[1] == ds_shouts.PICTURE_CODE:
            fields["pace"] = talk_assets.TEXT_IS_A_PICTURE
        elif item[1] == DELAY_CODE and item[2] == (0,):
            fields["pace"] = talk_assets.TEXT_HAS_NO_DELAY
        elif item[1] not in CODES_READ_ELSEWHERE:
            raise DsSetTextError("a talk page has a code this tool does not know: 0x%x %r" % (item[1], item[2]))
    return fields


def fields_of_step(step, window_is_off=False):
    fields = talk_page_fields(step["items"], window_is_off)
    if step["ending"] is not None:
        fields["ending"] = step["ending"]
    return fields


def talk_page_rows(step, layout, line_count, faces, window_is_off):
    face, flip, box_kind = faces.of_layout(layout)
    fade_ticks, sound = faces.fade_and_sound(layout)
    fields = fields_of_step(step, window_is_off)
    still_off = fields["window_is_off"]
    talk_assets.finish_window(fields)
    row = "page %s %d %d %d %d %d %d %d %d %d %d 0 %d" % (face, flip, box_kind, fields["reveal_is_fade"], fields["ending"], line_count, fade_ticks, fields["flashes"], fields["quake_level"], fields["quake_frames"], sound, fields["hidden_cues"]) + talk_assets.window_effect_fields(fields)
    return [row] + talk_assets.cue_rows(fields), still_off


def alignment_of_line(line):
    return next((ALIGNMENT_OF_CODE[item[1]] for item in line["items"] if item[0] == "control" and item[1] in ALIGNMENT_OF_CODE), talk_assets.ALIGNED_LEFT)


def talk_line_rows(font, glyphs, lines, window, kind, color, center_x=None, tint=None):
    rows = []
    pitch = font.shape["line_height"] + lift_of_kind(kind)
    for row_index, line in enumerate(lines):
        placed, color = placed_glyphs(font, line["items"], color)
        if not any(item[0] == "char" for item in line["items"]):
            continue
        ds_x = window["x"] + window["left"]
        if center_x is not None:
            ds_x = int(round((center_x - CAMERA_LEFT_ON_SCREEN) * DS_STEP / SCREEN_STEP - ds_text.measured_width(shapes_of(font).font, line["items"]) / 2))
        ds_y = window["y"] + top_of_kind(window, kind) + row_index * pitch
        codes = []
        for glyph in placed:
            glyph_tint = tint if tint is not None else TINT_OF_DS_COLOR.get(glyph["color"], 0)
            if glyph.get("icon") is not None:
                glyph_tint = talk_assets.COLOR_AS_IS
            codes.append(str(glyphs.id_of(glyph, ds_x + glyph["x"], ds_y) | (glyph_tint << talk_assets.COLOR_SHIFT)))
        rows.append("%s %d %d %d %s" % (talk_assets.ALIGNED_LEFT if center_x is not None else alignment_of_line(line), screen_x_of(ds_x + placed[0]["x"]), screen_y_of(ds_y), len(codes), " ".join(codes)))
    return rows, color


#* func_02018684 stands the picture's middle at (128, 170), or at (152, 26) under a head
def shout_row(glyphs, value, letter_count, is_under_a_head):
    if value not in glyphs.shouts:
        raise DsSetTextError("a talk page shows shout %d, which has no picture" % value)
    ds_x, ds_y = ds_shouts.CORNER_UNDER_A_HEAD if is_under_a_head else ds_shouts.CORNER
    codes = [str(glyphs.id_of(piece, ds_x + piece["x"], ds_y) | (piece["tint"] << talk_assets.COLOR_SHIFT)) for piece in ds_shouts.as_many_as_letters(glyphs.shouts[value], letter_count)]
    return "%s %d %d %d %s" % (talk_assets.ALIGNED_CENTER, screen_x_of(ds_x + glyphs.shouts[value][0]["x"]), screen_y_of(ds_y), len(codes), " ".join(codes))


def layout_after(layout, items):
    own_layout = talk_layout(items)
    if own_layout is not None or layout is None:
        return own_layout
    return dict(layout, code=talk_assets.FACE_CODE if layout["code"] == talk_assets.POSE_CODE else layout["code"])


def talk_message_rows(font, glyphs, windows, label, message, faces=None):
    faces = faces or Faces()
    rows = ["talk " + label]
    color = TALK_COLOR
    layout = None
    window_is_off = False
    raw_pages = page_items(message["items"])
    for page_index, page in enumerate(message["pages"]):
        raw = raw_pages[page_index] if page_index < len(raw_pages) else []
        steps = steps_of_page(raw)
        for step in steps[:-1]:
            layout = layout_after(layout, step["items"])
            page_rows, window_is_off = talk_page_rows(step, layout, 0, faces, window_is_off)
            rows.extend(page_rows)
        layout = layout_after(layout, steps[-1]["items"])
        is_under_a_head = layout is not None and layout["code"] == talk_assets.HEAD_CODE
        window = windows[TOP_ROW if is_under_a_head else BOTTOM_ROW]
        lines = [line for paragraph in page for line in paragraph]
        line_rows, color = talk_line_rows(font, glyphs, lines, window, page_line_count(raw), color)
        shout = first_parameter(raw, ds_shouts.PICTURE_CODE)
        if shout is not None:
            line_rows = [shout_row(glyphs, shout, sum(1 for item in raw if item[0] == "char"), is_under_a_head)]
        page_rows, window_is_off = talk_page_rows(steps[-1], layout, len(line_rows), faces, window_is_off)
        rows.extend(page_rows)
        rows.extend(line_rows)
    return rows


def system_line_rows(font, glyphs, windows, label, message, line):
    lines = [one for page in message["pages"] for paragraph in page for one in paragraph if has_glyphs(one)]
    line_rows, _ = talk_line_rows(font, glyphs, lines, windows[BOTTOM_ROW], max(len(lines), 1), TALK_COLOR, line.get("center_x"), SYSTEM_LINE_TINT)
    page = "page %s 0 %d 0 %d %d 0 0 0 0 0" % (talk_assets.NO_FACE, talk_assets.BOX_BOTTOM, talk_assets.ENDING_HOLD_THEN_CLOSE, len(line_rows))
    return ["talk " + label, page] + line_rows


def talk_rows_with(glyphs, font, windows, talk_messages, system_lines, system_messages, faces=None):
    rows = []
    for label, message in talk_messages:
        rows.extend(talk_message_rows(font, glyphs, windows, label, message, faces))
    for label, line in system_lines.items():
        if label in system_messages:
            rows.extend(system_line_rows(font, glyphs, windows, label, system_messages[label], line))
    return rows


def talk_rows(font, palette, windows, talk_messages, system_lines, system_messages, faces=None, icons=None, shouts=None):
    for keeps_row_phase in (True, False):
        glyphs = TalkGlyphs(ink_alphas(palette, TALK_COLOR), keeps_row_phase, icons, shouts)
        rows = talk_rows_with(glyphs, font, windows, talk_messages, system_lines, system_messages, faces)
        letters = sum(1 for shape, _, _ in glyphs.keys if shape[:1] != ("shout",))
        if letters <= LETTER_LIMIT and len(glyphs.keys) <= GLYPH_LIMIT:
            return glyphs, rows
    raise DsSetTextError("the DS talk text needs %d glyph cells, %d of them letters, more than the %d and %d the talk book has room for" % (len(glyphs.keys), letters, GLYPH_LIMIT, LETTER_LIMIT))


#* the shouts hold the atlas at four times its size, so it keeps its letters in DXT5 as the remaster's does
def bake_talk_atlas(baker, glyphs, work_folder):
    cells = glyphs.cells()
    pixels, width, height, placed = talk_assets.build_atlas(cells)
    relative_path = TEXTURE_FOLDER + "/" + talk_assets.FONT_TEXTURE + ".gtex"
    key = baker.record.key_for(baker.code, dict(baker.settings, atlas="dxt5"), pixels)
    gtex_bytes = baker.record.read_if_current(relative_path, key)
    if gtex_bytes is None:
        blocks = texture_encoder.encode_rgba(work_folder, talk_assets.FONT_TEXTURE, width, height, pixels, "dxt5")
        gtex_bytes = asset_writers.gtex_bytes(width, height, asset_writers.FORMAT_DXT5, blocks)
        baker.record.store(relative_path, key, gtex_bytes)
    baker.keep(talk_assets.FONT_TEXTURE, relative_path, gtex_bytes)
    return ["glyph %d %d %d %d %d %d %d" % (cell_x, cell_y, cell["width"], cell["height"], cell["left"], cell["top"], cell["advance"]) for cell, (cell_x, cell_y) in zip(cells, placed)]


def labels_of_scripts(scripts):
    narration_labels = []
    talk_labels = []
    for path, script in scripts.items():
        for label in script.strings_of_ops((chapter_assets.NARRATION_OP,)):
            narration_labels.append((label, path))
        for label in chapter_assets.talk_labels_of(script):
            talk_labels.append((label, path))
    return list(dict.fromkeys(narration_labels)), list(dict.fromkeys(talk_labels))


class MessageBook:
    def __init__(self, rom, scripts, language):
        self.by_script = {}
        self.anywhere = {}
        self.one_screen = ds_one_screen.OneScreen(language)
        for path in scripts:
            message_path = ds_text.script_message_path(path, language)
            if rom.file_id_of(message_path) is None:
                continue
            self.by_script[path] = self.one_screen.messages(ds_text.read_rom_message_file(rom, message_path))
            for label, message in self.by_script[path].items():
                self.anywhere.setdefault(label, message)

    def find(self, label, path):
        return self.by_script.get(path, {}).get(label, self.anywhere.get(label))

    def every_message(self):
        return [message for messages in self.by_script.values() for message in messages.values()]


def cues_of_messages(book, scripts):
    _, talk_labels = labels_of_scripts(scripts)
    found = [book.find(label, path) for label, path in talk_labels]
    talk_cues = [cue for message in found if message is not None for cue in message_sounds.cues_of_items(message["items"])]
    return talk_cues + [[message_sounds.CUE_SOUND, kind, 0, 0] for kind in balloon_sounds(book, scripts).values()]


def balloon_sounds(book, scripts):
    names = own_labels.RowNames(operator.eq)
    sounds = {}
    for path, script in scripts.items():
        for label, _ in script.worded_balloons():
            message = book.find(label, path)
            if message is None:
                continue
            name = names.name_for(label, path, message)
            kind = message_sounds.balloon_sound(message_sounds.cues_of_items(message["items"]))
            if kind is not None:
                sounds[name] = kind
    return sounds


def read_message_cues(rom_path, scripts, language):
    with ds_rom.DsRom(rom_path) as rom:
        return cues_of_messages(MessageBook(rom, scripts, language), scripts)


def read_system_messages(rom, system_lines, language):
    one_screen = ds_one_screen.OneScreen(language)
    messages = {}
    for label, line in system_lines.items():
        plain = lz.try_decompress(rom.read_file(line["file"]))
        if plain is None:
            raise DsSetTextError(line["file"] + " in the DS ROM could not be decompressed")
        found = ds_text.read_message_file(plain).get(label)
        if found is not None:
            messages[label] = one_screen.message(label, found)
    return messages


def bake_text(set_description, scripts, rom_path, record, work_folder):
    language = set_description.get("scripts", {}).get("language", "en")
    system_lines = set_description.get("talk", {}).get("system_lines", {})
    with ds_rom.DsRom(rom_path) as rom:
        arm9 = chapter_assets.read_arm9(rom)
        font = ds_text.font_from_rom(rom, ds_text.MAIN_FONT, arm9)
        palette = read_text_palette(rom.read_file(PACK_PATH))
        book = MessageBook(rom, scripts, language)
        system_messages = read_system_messages(rom, system_lines, language)
        system_talks = read_system_messages(rom, set_description.get("talk", {}).get("system_talks", {}), language)
        textures = ds_textures.TexturePack(rom.read_file(ds_textures.PACK_PATH))
    faces = Faces(read_face_rows(arm9), read_head_textures(arm9), read_head_sounds(arm9))
    icons = ds_talk_icons.read_icon_art(textures, ds_talk_icons.read_icon_rows(arm9), ds_textures.LANGUAGE_NUMBERS.get(language, 1))
    shouts = ds_shouts.read_shouts(textures, ds_textures.LANGUAGE_NUMBERS.get(language, 1), book.every_message())
    return bake_from_messages(record, font, palette, read_window_rows(arm9), book, scripts, system_lines, system_messages, faces, textures, icons, set_description.get("talk", {}).get("ds_box_corner", 0), shouts, work_folder, system_talks)


def bake_from_messages(record, font, palette, windows, book, scripts, system_lines=None, system_messages=None, faces=None, textures=None, icons=None, corner=0, shouts=None, work_folder=None, system_talks=None):
    faces = faces or Faces()
    baker = Baker(record, font, palette, windows)
    narration_labels, talk_labels = labels_of_scripts(scripts)
    row_names = own_labels.RowNames(operator.eq)
    narration_texts = {}
    talk_messages = {}
    narration_lines = {}
    missing = []
    for label, path in narration_labels:
        message = book.find(label, path)
        if message is None:
            missing.append(label)
            continue
        name = row_names.name_for(label, path, message)
        if name not in narration_lines:
            narration_texts[name] = message
            narration_lines[name] = baker.narration_message(name, message)
    for label, path in talk_labels:
        message = book.find(label, path)
        if message is None:
            missing.append(label)
        else:
            talk_messages.setdefault(row_names.name_for(label, path, message), message)
    for rows, labels in ((narration_texts, narration_labels), (talk_messages, talk_labels)):
        own_labels.check_every_script_finds_its_text(rows, [(label, path, book.find(label, path)) for label, path in labels if label not in missing], operator.eq)
    glyphs, message_rows = talk_rows(GlyphShapes(font), palette, windows, list(talk_messages.items()) + list((system_talks or {}).items()), system_lines or {}, system_messages or {}, faces, icons, shouts)
    talk_files = {}
    if message_rows:
        glyph_rows = bake_talk_atlas(baker, glyphs, work_folder)
        all_rows, _ = talk_assets.even_left_margins(["font " + talk_assets.FONT_TEXTURE] + glyph_rows + message_sounds.balloon_sound_rows(balloon_sounds(book, scripts)) + message_rows, list(system_lines or {}), corner)
        outside = [item for item in talk_assets.lines_outside_their_box(all_rows) if item[0] not in narration_lines]
        if outside:
            raise DsSetTextError("DS talk lines run out of their box: " + ", ".join("%s (%s)" % line for line in outside[:12]))
        talk_files[talk_assets.TALK_FILE] = ("\n".join(all_rows) + "\n").encode("ascii")
    if missing:
        print("ds text labels with no DS message: %d (%s)" % (len(set(missing)), ", ".join(sorted(set(missing))[:12])))
    face_paths, face_sizes = bake_face_textures(record, textures, faces) if textures is not None else ([], {})
    return {"narration_lines": narration_lines, "talk_files": talk_files, "talk_textures": talk_assets.talk_texture_names(talk_files), "bubble_rows": [],
            "texture_paths": baker.texture_paths + face_paths, "texture_sizes": dict(baker.texture_sizes, **face_sizes)}
