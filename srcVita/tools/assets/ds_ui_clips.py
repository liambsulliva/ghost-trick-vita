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
CARD_NAME = "CARD_BEFORE_DEATH"
CARD_DISC = "card_disc"
#* the app stacks this one itself, func_02041220
WHOLE_GLASS = "ds_hourglass"
CARD_DISC_SIZE = 329.0
#* the watch is gone 90 ticks in and the telop's disc stays, effects 202 and 281
WATCH_FADE = [(0, 0.0), (30, 1.0), (60, 1.0), (90, 0.0)]


class DsUiClipRefused(ValueError):
    pass


def ds_card(card):
    """The DS watch has two hands and the disc behind its words is one picture, func_0204791c and func_02048224."""
    elements = []
    for item in card["elements"]:
        if item["texture"] == "hud_disc":
            if not any(each["texture"] == CARD_DISC for each in elements):
                tracks = dict(item["tracks"], w=ui_clips.constant(CARD_DISC_SIZE), h=ui_clips.constant(CARD_DISC_SIZE))
                elements.append(ui_clips.element("sprite", CARD_DISC, ui_clips.WHITE, **tracks))
        elif item["texture"] == "card_hand_seconds":
            continue
        elif item["texture"] in ("card_clock", "card_hand_hour", "card_hand_minute"):
            elements.append(dict(item, tracks=dict(item["tracks"], alpha=WATCH_FADE)))
        else:
            elements.append(item)
    return dict(card, elements=elements)


def with_whole_glass(clip):
    return dict(clip, elements=[dict(item, texture=WHOLE_GLASS) if item["kind"] == "hourglass" else item for item in clip["elements"]])


def clips_with_set_art():
    """The clips the DS set draws from its named textures; the rest come whole from the cartridge's movies."""
    return [with_whole_glass(ds_card(clip) if clip["name"] == CARD_NAME else clip) for clip in ui_clips.all_clips() if clip["name"] not in MOVIE_CLIPS]


def rect_in_stage(draw, textures):
    corners = ds_effect_movies.corners_in_stage(draw, textures)
    left, top = corners[0]
    right, bottom = corners[2]
    square = numpy.array([[left, top], [right, top], [right, bottom], [left, bottom]])
    if numpy.abs(corners - square).max() > 0.01:
        raise DsUiClipRefused("a DS interface movie turns a piece, and a clip only keeps upright ones")
    return float(left), float(top), float(right), float(bottom)


def pieces_of(movie, textures, frame_count):
    root = next(sprite for sprite in movie["sprites"] if sprite["sprite_id"] == ds_effect_movies.ROOT_SPRITE)
    state = {}
    pieces = []
    order = {}
    for time in range(frame_count):
        frame = ds_effect_movies.root_frame_at(root, time, frame_count)
        entered = time == 0 or ds_effect_movies.root_frame_at(root, time - 1, frame_count) != frame
        for draw in ds_effect_movies.draws_of_frame(movie, root, frame, entered, (), numpy.identity(3), (1.0, 1.0, 1.0, 1.0), state):
            key = (draw["path"], draw["bitmap"])
            if key not in order:
                order[key] = len(pieces)
                pieces.append({"bitmap": draw["bitmap"], "frames": {}})
            if max(abs(1.0 - level) for level in draw["rgba"][:3]) > WHOLE_COLOR:
                raise DsUiClipRefused("a DS interface movie colours a piece, and a clip keeps one colour")
            pieces[order[key]]["frames"][time] = (rect_in_stage(draw, textures), draw["rgba"][3])
    return pieces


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
    for name, source in MOVIE_CLIPS.items():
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
    set_art = {clip["name"]: clip for clip in clips_with_set_art()}
    return [made.get(clip["name"]) or set_art[clip["name"]] for clip in ui_clips.all_clips()], stored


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
