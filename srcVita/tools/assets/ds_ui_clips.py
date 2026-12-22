import numpy

import asset_writers
import bake_record
import ds_effect_movies
import ui_clips

CODE_FILES = ["ds_ui_clips.py", "ds_ui_pack.py", "ui_clips.py", "ds_textures.py", "ds_effects.py", "ds_effect_movies.py", "asset_writers.py"]
TEXTURE_FOLDER = "textures"
TEXTURE_NAME = "ds_clip_%d_%d"
GLASS_NAME = "ds_clip_glass_%d"
VITA_PIXELS_PER_DS_PIXEL = 2.8125
VITA_HEIGHT = 544.0
DS_SCREEN = (256.0, 192.0)
WIPE_EFFECT = 286
WIPE_GLASS_BITMAP = 1
#* uSandGlassSwf puts texture 0xc6 plus the level where the wipe's own glass stands, func_02057d5c
FIRST_WIPE_GLASS = 200
WIPES = {"TIME_%d" % (index + 1): {"effect": WIPE_EFFECT, "glass": FIRST_WIPE_GLASS + index} for index in range(3)}
#* five languages to a digit
COUNTDOWNS = {"DEATH_COUNT_%d" % digit: {"effect": 221 + 5 * digit} for digit in range(4)}
MOVIE_CLIPS = dict(WIPES, **COUNTDOWNS)
WHOLE_COLOR = 1.0 / 62.0
#* just over half a DS pixel, and half of one of the DS's 31 alpha steps
PLACE_SLACK = 0.51 * VITA_PIXELS_PER_DS_PIXEL
ALPHA_SLACK = 1.0 / 62.0
#* pGameEyeCatch starts its movie two ticks after the command, func_020318c4
BANNER_STARTS = 2
BANNER_FRAMES = 114
#* footage, the DS stops this long while it loads play again, and "Fate Averted!" and "Fate Changed!" go on to a scene
PLAY_LOADS = {"TRICK": 11, "BANGO": 11}
#* the words' picture is 256 by 80, and game.json's ds_textures cuts 60 rows of it from row 12 onto canvases this wide, with the middle this far left of the canvas's own
WORDS_PICTURE = (256.0, 80.0)
WORDS_ROWS = 60.0
WORDS_LOWER = 2.0
WORDS_CANVASES = {"TRICK": (273.0, 0.5), "BANGO": (264.0, 0.0), "KANRYO": (278.0, 0.0), "KOSHIN": (276.0, 0.0)}
CHANGED_NAME = "KOSHIN"
#* func_02031924 counts from the hourglass
CHANGED_WORDS_AFTER = 0x1b
CHANGED_RING_AFTER = 0x3c
CHANGED_RING_EFFECT = 43
METER_CLIP = "FATE_METER"
METER_EFFECT = 46
CARD_NAME = "CARD_BEFORE_DEATH"
CARD_DISC = "card_disc"
CARD_DISC_SIZE = 329.0
CARD_CLOCK_SCALE = 0.615
#* effect 202, the watch
WATCH_SIZE = [(1, 623.0 / 128.0), (31, 115.0 / 128.0), (32, 141.0 / 128.0), (33, 1.0)]
WATCH_ALPHA = [(0, 0.0), (31, 1.0), (59, 1.0), (89, 0.0)]
#* func_0204791c draws a hand 16 by 80 with its pin 16 from the end, at 112 parts of the watch's 128
HAND_SCALE = 0.875 * VITA_PIXELS_PER_DS_PIXEL
HAND_ROW = 80.0 / 72.0
#* the canvas's width and rows, and how far its middle stands from the pin
HANDS = {"card_hand_hour": (26.0, 72.0, 24.0), "card_hand_minute": (16.0, 76.0, 76.0 * HAND_ROW / 2.0 - 16.0)}
WAVE_SIZE = [(32, 1.0), (45, 247.0 / 128.0)]
WAVE_ALPHA = [(31, 0.0), (32, 1.0), (45, 0.07), (46, 0.0)]
#* effect 281, the words and the band, which func_02048224 starts 24 ticks into the watch
CARD_WORDS_START = 23
WORDS_SIZE = [(1, 375.0 / 128.0), (29, 1.0)]
WORDS_ALPHA = [(0, 0.0), (29, 1.0)]
CARD_FLASH = [(28, 0.0), (31, 1.0), (37, 0.0)]
#* footage, where the words go at once just before the cut to black and the time and place stay for it
CARD_CLOSES = 171
#* func_02048224 closes 150 ticks after the words start, which is the cut
CARD_LINE_CLOSES = CARD_WORDS_START + 150
CARD_FRAMES = CARD_LINE_CLOSES + 1
#* DS pixels
SHORT_OF_AN_EDGE = 2.0


class DsUiClipRefused(ValueError):
    pass


def ds_card():
    """The DS watch and the words over it are two movies that start apart, func_02048188 and func_02048224."""
    clock_scale = ui_clips.scaled(WATCH_SIZE, CARD_CLOCK_SCALE)
    words_scale = ui_clips.shifted(WORDS_SIZE, CARD_WORDS_START)
    words_alpha = ui_clips.shifted(WORDS_ALPHA, CARD_WORDS_START) + [(CARD_CLOSES - 1, 1.0), (CARD_CLOSES, 0.0)]
    line_alpha = ui_clips.shifted(WORDS_ALPHA, CARD_WORDS_START) + [(CARD_LINE_CLOSES - 1, 1.0), (CARD_LINE_CLOSES, 0.0)]
    center = {"x": ui_clips.constant(ui_clips.VITA_CENTER_X), "y": ui_clips.constant(ui_clips.VITA_CENTER_Y)}
    still = [(0, 1.0)]

    def sized(kind, texture, color, width, height, scale, alpha):
        return ui_clips.element(kind, texture, color, **center, w=ui_clips.scaled(scale, width), h=ui_clips.scaled(scale, height), alpha=alpha)

    def bar(color, height, alpha):
        return sized("rect", "-", color, ui_clips.VITA_WIDTH, height, still, alpha)

    def words(texture, right, down, width, height):
        placed = sized("sprite", texture, ui_clips.WHITE, width, height, words_scale, words_alpha)
        placed["tracks"].update(x=ui_clips.constant(ui_clips.VITA_CENTER_X + right), y=[(frame, ui_clips.VITA_CENTER_Y + down * scale) for frame, scale in words_scale])
        return placed

    def hand(texture):
        width, rows, reach = HANDS[texture]
        sizes = {"w": width, "h": rows * HAND_ROW, "window": reach}
        return ui_clips.element("card_hand", texture, ui_clips.WHITE, **center, alpha=WATCH_ALPHA, **{name: ui_clips.scaled(WATCH_SIZE, size * HAND_SCALE) for name, size in sizes.items()})

    return {"name": CARD_NAME, "frames": CARD_FRAMES, "elements": [
        sized("sprite", "card_wave", ui_clips.WHITE, 405.0, 360.0, WAVE_SIZE, WAVE_ALPHA),
        sized("sprite", "card_clock", ui_clips.WHITE, ui_clips.CARD_CLOCK_SIZE, ui_clips.CARD_CLOCK_SIZE, clock_scale, WATCH_ALPHA),
        hand("card_hand_hour"),
        hand("card_hand_minute"),
        sized("sprite", CARD_DISC, ui_clips.WHITE, CARD_DISC_SIZE, CARD_DISC_SIZE, still, words_alpha),
        bar(ui_clips.CARD_OUTER_RED, 147.0, words_alpha),
        bar(ui_clips.CARD_BLACK, 132.0, words_alpha),
        bar(ui_clips.CARD_RED, 87.0, line_alpha),
    ] + [ui_clips.card_line_part(kind, texture, size, right_of_center, still, line_alpha) for kind, texture, size, right_of_center in ui_clips.CARD_LINE] + [
        words("card_top_text", 1.0, -86.0, 273.0, 81.0),
        words("card_bottom_text", 0.5, 92.5, 356.0, 79.0),
        bar(ui_clips.WHITE, VITA_HEIGHT, ui_clips.shifted(CARD_FLASH, CARD_WORDS_START)),
    ]}


def ds_banner(name):
    """Effects 326, 331, 241 and 211 share these keys, in DS pixels, and the band and the line reach across the wider screen."""
    texture = ui_clips.BANNER_KINDS[name]["texture"]
    canvas, left = WORDS_CANVASES[name]
    starts = BANNER_STARTS + (CHANGED_WORDS_AFTER if name == CHANGED_NAME else 0)
    across, middle = ui_clips.constant(ui_clips.VITA_CENTER_X), ui_clips.constant(ui_clips.VITA_CENTER_Y)

    def timed(keys, size=1.0):
        return ui_clips.shifted(ui_clips.scaled(keys, size), starts)

    def ds(keys):
        return timed(keys, VITA_PIXELS_PER_DS_PIXEL)

    def words(widths, heights, alpha):
        wide, tall = WORDS_PICTURE
        placed = {
            "x": [(frame, ui_clips.VITA_CENTER_X + shift) for frame, shift in ds(ui_clips.scaled(widths, left / wide))],
            "y": [(frame, ui_clips.VITA_CENTER_Y + shift) for frame, shift in ds(ui_clips.scaled(heights, WORDS_LOWER / tall))],
            "w": ds(ui_clips.scaled(widths, canvas / wide)), "h": ds(ui_clips.scaled(heights, WORDS_ROWS / tall)),
        }
        return ui_clips.element("sprite", texture, ui_clips.WHITE, alpha=timed(alpha), **placed)

    elements = [
        words([(34, 256.0), (43, 571.0)], [(34, 80.0), (43, 211.5)], [(33, 0.0), (34, 1.0), (44, 0.0)]),
        ui_clips.element("sprite", "banner_star", ui_clips.WHITE, x=across, y=middle, w=ds([(99, 80.0), (108, 154.3)]), h=ds([(99, 80.0), (108, 149.2)]), rot=timed([(99, 0.0), (108, 40.4)]), alpha=timed([(98, 0.0), (99, 1.0), (103, 1.0), (109, 0.0)])),
        ui_clips.element("rect", "-", ui_clips.BANNER_RED, x=timed([(0, 0.0), (9, 1.0)], ui_clips.VITA_CENTER_X), y=ui_clips.constant(ui_clips.VITA_CENTER_Y + VITA_PIXELS_PER_DS_PIXEL), w=timed([(0, 0.0), (9, 1.0)], ui_clips.VITA_WIDTH), h=ds([(99, 8.0), (113, 1.0)]), alpha=timed([(9, 1.0), (11, 0.0), (98, 0.0), (99, 1.0), (113, 0.0)])),
        ui_clips.element("band", "-", ui_clips.BANNER_RED, h=timed([(8, 0.1), (24, 1.0), (90, 1.0), (93, 2.4), (98, 0.475)]), alpha=timed([(7, 0.0), (8, 1.0), (93, 1.0), (99, 0.0)])),
        words([(24, 507.0), (34, 256.0), (93, 256.0), (98, 495.0)], [(24, 222.3), (34, 84.0), (90, 84.0), (93, 192.0), (98, 47.0)], [(23, 0.0), (34, 1.0), (93, 1.0), (99, 0.0)]),
    ]
    if name == CHANGED_NAME:
        elements.insert(0, ui_clips.element("fate_meter", METER_CLIP, ui_clips.WHITE, window=ui_clips.constant(BANNER_STARTS)))
    return {"name": name, "frames": starts + BANNER_FRAMES + PLAY_LOADS.get(name, 0), "elements": elements}


def clips_with_set_art():
    """The clips the DS set draws from its named textures; the rest come whole from the cartridge's movies."""
    return [ds_banner(name) for name in ui_clips.BANNER_KINDS] + [ds_card()]


def with_the_ring(banner, ring):
    """func_02031924 puts effect 43 over the hourglass and under the words."""
    later = []
    for item in ring["elements"]:
        #* the movie is taken away after its last frame, and a track keeps its last value
        tracks = dict(item["tracks"], alpha=item["tracks"]["alpha"] + [(ring["frames"], 0.0)])
        later.append(dict(item, tracks={name: ui_clips.shifted(keys, BANNER_STARTS + CHANGED_RING_AFTER) for name, keys in tracks.items()}))
    after_the_meter = next(index for index, item in enumerate(banner["elements"]) if item["kind"] == "fate_meter") + 1
    return dict(banner, elements=banner["elements"][:after_the_meter] + later + banner["elements"][after_the_meter:])


def rect_in_stage(draw, textures):
    """A picture fills its shape, unless it stops well short of an edge as the fullest hourglass's sand does."""
    shape = upright(ds_effect_movies.corners_in_stage(draw, textures))
    if draw["rect"] is None:
        return shape
    unclipped = dict(draw, rect=None, shape_to_stage=draw["shape_to_stage"] @ draw["bitmap_to_shape"])
    corners = ds_effect_movies.corners_in_stage(unclipped, textures)
    #* a picture can lie mirrored in its shape
    picture = tuple(corners.min(axis=0)) + tuple(corners.max(axis=0))
    inward = (1.0, 1.0, -1.0, -1.0)
    return tuple(float(own) if (own - edge) * side > SHORT_OF_AN_EDGE else edge for edge, own, side in zip(shape, picture, inward))


def upright(corners):
    left, top = corners[0]
    right, bottom = corners[2]
    square = numpy.array([[left, top], [right, top], [right, bottom], [left, bottom]])
    if numpy.abs(corners - square).max() > 0.01:
        raise DsUiClipRefused("a DS interface movie turns a piece, and a clip only keeps upright ones")
    return float(left), float(top), float(right), float(bottom)


def pieces_of(movie, textures, frame_count):
    root = next(sprite for sprite in movie["sprites"] if sprite["sprite_id"] == ds_effect_movies.ROOT_SPRITE)
    state = {}
    pieces = {}
    order = []
    for time in range(frame_count):
        frame = ds_effect_movies.root_frame_at(root, time, frame_count)
        entered = time == 0 or ds_effect_movies.root_frame_at(root, time - 1, frame_count) != frame
        behind = -1
        for draw in ds_effect_movies.draws_of_frame(movie, root, frame, entered, (), numpy.identity(3), (1.0, 1.0, 1.0, 1.0), state):
            key = (draw["path"], draw["bitmap"])
            if key not in pieces:
                #* a piece that joins later still goes over the ones it is drawn over
                order.insert(behind + 1, key)
                pieces[key] = {"bitmap": draw["bitmap"], "frames": {}}
            behind = order.index(key)
            if max(abs(1.0 - level) for level in draw["rgba"][:3]) > WHOLE_COLOR:
                raise DsUiClipRefused("a DS interface movie colours a piece, and a clip keeps one colour")
            pieces[key]["frames"][time] = (rect_in_stage(draw, textures), draw["rgba"][3])
    return [pieces[key] for key in order]


def without_middles(keys, slack):
    kept = []
    for index, (frame, value) in enumerate(keys):
        if kept and index + 1 < len(keys):
            (last_frame, last_value), (next_frame, next_value) = kept[-1], keys[index + 1]
            skipped = [key for key in keys if last_frame < key[0] < next_frame]
            if all(abs(last_value + (next_value - last_value) * (at - last_frame) / (next_frame - last_frame) - here) < slack for at, here in skipped):
                continue
        kept.append((frame, value))
    return kept


def tracks_of(piece, frame_count):
    """Before, between and after its frames a piece stands still and clear."""
    shown = piece["frames"]
    first = min(shown)
    tracks = {"x": [], "y": [], "w": [], "h": [], "alpha": []}
    held = shown[first][0]
    origin_x, origin_y = DS_SCREEN[0] / 2.0, DS_SCREEN[1] / 2.0
    for time in range(frame_count):
        rect, alpha = shown.get(time, (held, 0.0))
        held = rect
        left, top, right, bottom = rect
        tracks["x"].append((time, ui_clips.VITA_CENTER_X + ((left + right) / 2.0 - origin_x) * VITA_PIXELS_PER_DS_PIXEL))
        tracks["y"].append((time, ui_clips.VITA_CENTER_Y + ((top + bottom) / 2.0 - origin_y) * VITA_PIXELS_PER_DS_PIXEL))
        tracks["w"].append((time, (right - left) * VITA_PIXELS_PER_DS_PIXEL))
        tracks["h"].append((time, (bottom - top) * VITA_PIXELS_PER_DS_PIXEL))
        tracks["alpha"].append((time, alpha))
    return {name: without_middles(keys, ALPHA_SLACK if name == "alpha" else PLACE_SLACK) for name, keys in tracks.items()}


def fills_the_screen(piece):
    return all(right - left >= DS_SCREEN[0] and bottom - top >= DS_SCREEN[1] for (left, top, right, bottom), _ in piece["frames"].values())


def flat_color(image):
    first = image[0, 0]
    return tuple(float(level) for level in first[:3]) if (image == first).all() and first[3] == 1.0 else None


def clip_of(name, movie, textures, frame_count, texture_name):
    elements = []
    for piece in pieces_of(movie, textures, frame_count):
        tracks = tracks_of(piece, frame_count)
        color = flat_color(textures[piece["bitmap"]])
        if color is not None and fills_the_screen(piece):
            whole = dict(tracks, x=ui_clips.constant(ui_clips.VITA_CENTER_X), y=ui_clips.constant(ui_clips.VITA_CENTER_Y), w=ui_clips.constant(ui_clips.VITA_WIDTH), h=ui_clips.constant(VITA_HEIGHT))
            # a clip's first element is the backdrop the app keeps under the film strips
            elements.insert(0, ui_clips.element("rect", "-", color, **whole))
        else:
            elements.append(ui_clips.element("sprite", texture_name(piece["bitmap"]), ui_clips.WHITE, **tracks))
    return {"name": name, "frames": frame_count, "elements": elements}


def gtex_of(image):
    rgba = (numpy.clip(image, 0.0, 1.0) * 255.0 + 0.5).astype(numpy.uint8)
    return asset_writers.gtex_bytes(rgba.shape[1], rgba.shape[0], asset_writers.FORMAT_RGBA8888, rgba.tobytes())


def build(pack, language):
    """Returns the DS set's clips and the pictures only they use."""
    stored = {}
    made = {}
    for name, source in dict(MOVIE_CLIPS, RING={"effect": CHANGED_RING_EFFECT}, **{METER_CLIP: {"effect": METER_EFFECT}}).items():
        movie, textures, playback = ds_effect_movies.open_movie(pack.movie_bytes(source["effect"], language), language)
        names = {}

        def texture_name(bitmap):
            if "glass" in source and bitmap == WIPE_GLASS_BITMAP:
                picked = GLASS_NAME % source["glass"]
                width, height, rgba = pack.texture(source["glass"], language)
                stored[picked] = asset_writers.gtex_bytes(width, height, asset_writers.FORMAT_RGBA8888, rgba)
                return picked
            if bitmap not in names:
                data = gtex_of(textures[bitmap])
                same = [known for known, kept in stored.items() if kept == data]
                names[bitmap] = same[0] if same else TEXTURE_NAME % (source["effect"], bitmap)
                stored[names[bitmap]] = data
            return names[bitmap]

        made[name] = clip_of(name, movie, textures, playback["frame_count"], texture_name)
    made.update((clip["name"], clip) for clip in clips_with_set_art())
    made[CHANGED_NAME] = with_the_ring(made[CHANGED_NAME], made.pop("RING"))
    return [made[clip["name"]] for clip in ui_clips.all_clips()] + [made[METER_CLIP]], stored


def bake(pack, language, record):
    clips, stored = build(pack, language)
    code = bake_record.code_fingerprint(CODE_FILES)
    paths = []
    sizes = {}
    for name, data in stored.items():
        asset_writers.check_name(name)
        path = texture_path(name)
        record.store(path, record.key_for(code, {"name": name, "language": language}, data), data)
        paths.append(path)
        sizes[name] = asset_writers.read_gtex_header(data)[:2]
    return ui_clips.clips_text(clips), paths, sizes


def texture_path(name):
    return TEXTURE_FOLDER + "/" + name + ".gtex"
