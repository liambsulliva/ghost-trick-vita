import json
import warnings

import numpy

import asset_writers
import bake_record
import ds_textures

TEXTURE_FOLDER = "textures"
CODE_FILES = ["ds_ui.py", "ds_ui_pack.py", "ds_textures.py", "ds_sprites.py", "ds_effects.py", "ds_effect_movies.py", "asset_writers.py"]
RGBA_BYTES = 4
FULL_ALPHA = 255
PLATE_MARGIN = 2
PLATE_GRAIN = 16
RED_INK_LEAD = 60
OUTLINE_FADE = 0.4
RIM_SPECK_PIXELS = 4


class DsUiError(ValueError):
    pass


def cropped(image, crop):
    width, height, rgba = image
    left, top, crop_width, crop_height = crop
    if left < 0 or top < 0 or crop_width <= 0 or crop_height <= 0 or left + crop_width > width or top + crop_height > height:
        raise DsUiError("a crop of %s does not fit a %dx%d DS texture" % (crop, width, height))
    rows = [rgba[((top + row) * width + left) * RGBA_BYTES:((top + row) * width + left + crop_width) * RGBA_BYTES] for row in range(crop_height)]
    return crop_width, crop_height, b"".join(rows)


def scaled(image, width, height, flip_x=False, flip_y=False):
    source_width, source_height, rgba = image
    columns = [(column * source_width) // width for column in range(width)]
    if flip_x:
        columns.reverse()
    rows = []
    known = {}
    for row in range(height):
        source_row = (row * source_height) // height
        if flip_y:
            source_row = source_height - 1 - source_row
        if source_row not in known:
            start = source_row * source_width * RGBA_BYTES
            known[source_row] = b"".join(rgba[start + column * RGBA_BYTES:start + (column + 1) * RGBA_BYTES] for column in columns)
        rows.append(known[source_row])
    return width, height, b"".join(rows)


def paste(canvas, canvas_width, canvas_height, image, x, y):
    width, height, rgba = image
    if x < 0 or y < 0 or x + width > canvas_width or y + height > canvas_height:
        raise DsUiError("a %dx%d part at %d,%d does not fit its %dx%d texture" % (width, height, x, y, canvas_width, canvas_height))
    for row in range(height):
        start = ((y + row) * canvas_width + x) * RGBA_BYTES
        canvas[start:start + width * RGBA_BYTES] = rgba[row * width * RGBA_BYTES:(row + 1) * width * RGBA_BYTES]


def trimmed(image):
    width, height, rgba = image
    columns = [column for column in range(width) if any(rgba[(row * width + column) * RGBA_BYTES + 3] for row in range(height))]
    rows = [row for row in range(height) if any(rgba[(row * width + column) * RGBA_BYTES + 3] for column in range(width))]
    if not columns:
        raise DsUiError("a DS texture to trim is wholly clear")
    return cropped(image, [columns[0], rows[0], columns[-1] - columns[0] + 1, rows[-1] - rows[0] + 1])


def neighbors_of(place, width, height):
    row, column = divmod(place, width)
    return [near_row * width + near_column for near_row in range(max(row - 1, 0), min(row + 2, height)) for near_column in range(max(column - 1, 0), min(column + 2, width))]


#* the rim holds the lettering's black outline blended into the red backdrop, so the more red a pixel has, the clearer it gets, but a red letter's own edge stays
def rim_pixel(rgba, place, ink, width, height, rule):
    red, green, blue = rgba[place * RGBA_BYTES:place * RGBA_BYTES + 3]
    shade = max(green, blue)
    if red - shade <= rule["rim_red_least"]:
        return None
    for near in neighbors_of(place, width, height):
        near_red, near_green, near_blue = rgba[near * RGBA_BYTES:near * RGBA_BYTES + 3]
        if ink[near] and near_red > rule["red_above"] and max(near_green, near_blue) <= rule["other_channels_above"]:
            return None
    alpha = max(FULL_ALPHA * (rule["rim_red_full"] - (red - shade)) // (rule["rim_red_full"] - rule["rim_red_least"]), 0)
    return bytes((shade, shade, shade, alpha)) if alpha else bytes(RGBA_BYTES)


def cut_out(image, rule):
    width, height, rgba = image
    other_limit = rule["other_channels_above"]
    red_limit = rule["red_above"]
    kept = [rgba[place + 1] > other_limit or rgba[place + 2] > other_limit or rgba[place] > red_limit for place in range(0, width * height * RGBA_BYTES, RGBA_BYTES)]
    ink = kept
    for _ in range(rule.get("grow", 0)):
        wider = list(kept)
        for place, keep in enumerate(kept):
            if keep:
                for near in neighbors_of(place, width, height):
                    wider[near] = True
        kept = wider
    result = bytearray(rgba)
    for place, keep in enumerate(kept):
        if not keep:
            result[place * RGBA_BYTES:(place + 1) * RGBA_BYTES] = bytes(RGBA_BYTES)
        elif "rim_red_least" in rule and not ink[place]:
            result[place * RGBA_BYTES:(place + 1) * RGBA_BYTES] = rim_pixel(rgba, place, ink, width, height, rule) or rgba[place * RGBA_BYTES:(place + 1) * RGBA_BYTES]
    return width, height, bytes(result)


def clear_from_the_edge(image, panel_colors):
    width, height, rgba = image
    panel = set(bytes(color) for color in panel_colors)
    result = bytearray(rgba)
    waiting = [(x, y) for y in range(height) for x in range(width) if x in (0, width - 1) or y in (0, height - 1)]
    seen = set(waiting)
    while waiting:
        x, y = waiting.pop()
        place = (y * width + x) * RGBA_BYTES
        if rgba[place + 3] and rgba[place:place + 3] not in panel:
            continue
        result[place:place + RGBA_BYTES] = bytes(RGBA_BYTES)
        for near in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)):
            if 0 <= near[0] < width and 0 <= near[1] < height and near not in seen:
                seen.add(near)
                waiting.append(near)
    return width, height, bytes(result)


#* top screen lettering is baked onto its dark plate, so its shade over the plate becomes its opacity and a thin dark outline takes the plate's place
def letters_off_a_plate(image, rule):
    width, height = image[0] + 2 * PLATE_MARGIN, image[1] + 2 * PLATE_MARGIN
    pixels = numpy.zeros((height, width, RGBA_BYTES), numpy.float32)
    pixels[PLATE_MARGIN:-PLATE_MARGIN, PLATE_MARGIN:-PLATE_MARGIN] = numpy.frombuffer(image[2], numpy.uint8).reshape(image[1], image[0], RGBA_BYTES)
    plate = float(rule["plate"])
    brightest = pixels[..., :3].max(axis=-1)
    ink = numpy.clip((brightest - plate) / (FULL_ALPHA - plate), 0, 1)
    ink[brightest <= plate + PLATE_GRAIN] = 0
    ink[:PLATE_MARGIN + rule["rim"]] = 0
    ink[height - PLATE_MARGIN - rule["rim"]:] = 0
    outside = numpy.pad(open_from_the_right(pixels[PLATE_MARGIN:-PLATE_MARGIN, PLATE_MARGIN:-PLATE_MARGIN, 3] == 0), PLATE_MARGIN)
    ink[grown(outside[None], rule["rim"])[0]] = 0
    ink = without_rim_specks(ink, grown(outside[None], rule["rim"] + 2)[0])
    outline = numpy.maximum(spread(ink), spread(spread(ink)) * OUTLINE_FADE)
    opacity = ink + (1 - ink) * outline
    is_red = pixels[..., 0] - pixels[..., 1:3].max(axis=-1) > RED_INK_LEAD
    letters = numpy.where(is_red[..., None], (FULL_ALPHA, 0, 0), (FULL_ALPHA, FULL_ALPHA, FULL_ALPHA))
    colors = (letters * ink[..., None] + plate * ((1 - ink) * outline)[..., None]) / numpy.maximum(opacity, 1 / FULL_ALPHA)[..., None]
    result = numpy.concatenate([colors, opacity[..., None] * FULL_ALPHA], axis=-1)
    result[result[..., 3] < 1] = 0
    return width, height, numpy.rint(result).astype(numpy.uint8).tobytes()


def without_rim_specks(ink, beside_the_rim):
    left = ink.copy()
    for row, column in numpy.argwhere((ink > 0) & beside_the_rim):
        piece = set()
        waiting = [(row, column)]
        while waiting:
            place = waiting.pop()
            if place in piece or ink[place] == 0:
                continue
            piece.add(place)
            waiting.extend((place[0] + down, place[1] + across) for down in (-1, 0, 1) for across in (-1, 0, 1))
        if len(piece) <= RIM_SPECK_PIXELS:
            for place in piece:
                left[place] = 0
    return left


def open_from_the_right(clear):
    reached = numpy.zeros_like(clear)
    reached[:, -1] = clear[:, -1]
    while True:
        wider = grown(reached[None], 1)[0] & clear
        if (wider == reached).all():
            return reached
        reached = wider


def spread(ink):
    padded = numpy.pad(ink, 1)
    return numpy.max([padded[1 + row:padded.shape[0] - 1 + row, 1 + column:padded.shape[1] - 1 + column] for row in (-1, 0, 1) for column in (-1, 0, 1)], axis=0)


def main_color(image):
    width, height, rgba = image
    counts = {}
    for place in range(0, width * height * RGBA_BYTES, RGBA_BYTES):
        if rgba[place + 3] == FULL_ALPHA:
            color = rgba[place:place + 3]
            counts[color] = counts.get(color, 0) + 1
    if not counts:
        raise DsUiError("a DS texture to take a colour from has no opaque pixel")
    return max(counts, key=lambda color: (counts[color], color))


def flat_colored(image, color):
    width, height, rgba = image
    result = bytearray(rgba)
    for place in range(0, width * height * RGBA_BYTES, RGBA_BYTES):
        result[place:place + 3] = color
    return width, height, bytes(result)


def grown(mask, steps):
    for _ in range(steps):
        wider = mask.copy()
        wider[..., 1:, :] |= mask[..., :-1, :]
        wider[..., :-1, :] |= mask[..., 1:, :]
        wider[..., :, 1:] |= mask[..., :, :-1]
        wider[..., :, :-1] |= mask[..., :, 1:]
        mask = wider
    return mask


def text_free(images, rule):
    size = images[0][:2]
    kept = [image for image in images if image[:2] == size]
    if len(kept) < 2:
        raise DsUiError("a text-free texture needs at least two same-sized DS textures")
    width, height = size
    colors = numpy.stack([numpy.frombuffer(image[2], numpy.uint8).reshape(height, width, RGBA_BYTES)[..., :3] for image in kept]).astype(numpy.float32)
    lettering = colors[..., 1] > rule["text_green_above"]
    covered = grown(lettering, rule["grow"])
    with warnings.catch_warnings():
        warnings.simplefilter("ignore", RuntimeWarning)
        for _ in range(rule["rounds"]):
            estimate = numpy.nanmedian(numpy.where(covered[..., None], numpy.nan, colors), axis=0)
            with numpy.errstate(invalid="ignore"):
                differs = numpy.abs(colors - estimate[None]).sum(axis=-1) > rule["differ_above"]
            covered = grown(differs | lettering, 1)
        estimate = numpy.nanmedian(numpy.where(covered[..., None], numpy.nan, colors), axis=0)
    hole = numpy.isnan(estimate).any(axis=-1)
    mirrored = estimate[:, ::-1]
    from_mirror = hole & ~hole[:, ::-1]
    estimate[from_mirror] = mirrored[from_mirror]
    hole &= ~from_mirror
    estimate = numpy.nan_to_num(estimate)
    while hole.any():
        total = numpy.zeros_like(estimate)
        count = numpy.zeros(hole.shape, numpy.float32)
        for shift in ((-1, 0), (1, 0), (0, -1), (0, 1)):
            neighbor_hole = numpy.roll(hole, shift, (0, 1))
            total += numpy.where(neighbor_hole[..., None], 0, numpy.roll(estimate, shift, (0, 1)))
            count += ~neighbor_hole
        filled = hole & (count > 0)
        estimate[filled] = total[filled] / count[filled][:, None]
        hole &= ~filled
    rgba = numpy.concatenate([numpy.clip(numpy.rint(estimate), 0, 255).astype(numpy.uint8), numpy.full((height, width, 1), FULL_ALPHA, numpy.uint8)], axis=-1)
    return width, height, rgba.tobytes()


def part_sources(part):
    if "text_free_of" in part:
        first, last = part["text_free_of"]
        return list(range(first, last + 1))
    return [part["texture"]] + ([part["flat_color_of"]] if "flat_color_of" in part else [])


def part_image(part, texture_of):
    if "text_free_of" in part:
        images = []
        for index in part_sources(part):
            try:
                images.append(texture_of(index, True))
            except ds_textures.TextureRefused:
                continue
        if not images:
            raise DsUiError("no DS texture in %s decodes" % part["text_free_of"])
        return text_free(images, part["text_rule"])
    return texture_of(part["texture"], part.get("opaque", False))


def place_in_cell(image, cell, align):
    cell_x, cell_y, cell_width, cell_height = cell
    if image[0] > cell_width or image[1] > cell_height:
        raise DsUiError("a %dx%d part does not fit its %dx%d cell" % (image[0], image[1], cell_width, cell_height))
    return cell_x + int((cell_width - image[0]) * align[0]), cell_y + int((cell_height - image[1]) * align[1])


def nine_slices(part):
    left, top, width, height = part["crop"]
    corner = part["corner"]
    target_corner = part["target_corner"]
    source_columns = [(left, corner), (left + corner, width - 2 * corner), (left + width - corner, corner)]
    source_rows = [(top, corner), (top + corner, height - 2 * corner), (top + height - corner, corner)]
    target_columns = [(part["x"], target_corner), (part["x"] + target_corner, part["width"] - 2 * target_corner), (part["x"] + part["width"] - target_corner, target_corner)]
    target_rows = [(part["y"], target_corner), (part["y"] + target_corner, part["height"] - 2 * target_corner), (part["y"] + part["height"] - target_corner, target_corner)]
    slices = []
    for (source_y, source_height), (target_y, target_height) in zip(source_rows, target_rows):
        for (source_x, source_width), (target_x, target_width) in zip(source_columns, target_columns):
            slices.append(dict(part, crop=[source_x, source_y, source_width, source_height], x=target_x, y=target_y, width=target_width, height=target_height, corner=None))
    return slices


def plain_parts(parts):
    plain = []
    for part in parts:
        if part.get("corner"):
            plain.extend(nine_slices(part))
        else:
            plain.append(part)
    return plain


def compose(description, texture_of):
    parts = plain_parts(description["parts"])
    width = description["width"]
    height = description["height"]
    canvas = bytearray(width * height * RGBA_BYTES)
    if "fill" in description:
        canvas = bytearray(bytes(description["fill"]) + bytes((FULL_ALPHA,))) * (width * height)
    for part in parts:
        image = part_image(part, texture_of)
        if "crop" in part:
            image = cropped(image, part["crop"])
        if "clear_from_the_edge" in part:
            image = clear_from_the_edge(image, part["clear_from_the_edge"])
        if "off_a_plate" in part:
            image = letters_off_a_plate(image, part["off_a_plate"])
        if "cut_out" in part:
            image = cut_out(image, part["cut_out"])
        if "flat_color_of" in part:
            image = flat_colored(image, main_color(texture_of(part["flat_color_of"], False)))
        if "cell" in part:
            image = trimmed(image)
            x, y = place_in_cell(image, part["cell"], part.get("align", [0.5, 0.5]))
            paste(canvas, width, height, image, x, y)
            continue
        target_width = part.get("width", image[0])
        target_height = part.get("height", image[1])
        if (target_width, target_height) != image[:2] or part.get("flip_x") or part.get("flip_y"):
            image = scaled(image, target_width, target_height, part.get("flip_x", False), part.get("flip_y", False))
        paste(canvas, width, height, image, part.get("x", 0), part.get("y", 0))
    return width, height, bytes(canvas)


def source_of(description, pack, language):
    sources = []
    for part in description["parts"]:
        for index in part_sources(part):
            try:
                stored = pack.texture_bytes(index, language)
            except ds_textures.TextureRefused:
                if "text_free_of" not in part:
                    raise
                stored = b""
            sources.append(len(stored).to_bytes(4, "little") + stored)
    return b"".join(sources)


def bake(descriptions, pack, language, record):
    code = bake_record.code_fingerprint(CODE_FILES)
    paths = []
    sizes = {}
    refused = []
    for description in descriptions:
        name = description["name"]
        asset_writers.check_name(name)
        relative_path = TEXTURE_FOLDER + "/" + name + ".gtex"
        try:
            key = record.key_for(code, {"description": json.dumps(description, sort_keys=True), "language": language}, source_of(description, pack, language))
            gtex_bytes = record.read_if_current(relative_path, key)
            if gtex_bytes is None:
                width, height, rgba = compose(description, lambda index, opaque: pack.texture(index, language, not opaque))
                gtex_bytes = asset_writers.gtex_bytes(width, height, asset_writers.FORMAT_RGBA8888, rgba)
                record.store(relative_path, key, gtex_bytes)
        except (ds_textures.TextureRefused, DsUiError) as error:
            refused.append("%s (%s)" % (name, error))
            continue
        paths.append(relative_path)
        sizes[name] = asset_writers.read_gtex_header(gtex_bytes)[:2]
    if refused:
        print("ds interface textures left out: %d (%s)" % (len(refused), ", ".join(refused[:12])))
    return paths, sizes
