import struct

import asset_writers
import bake_record
import chapter_assets
import core_labels
import ds_sprites
import frame_layout

TEXTURE_FOLDER = "textures"
CODE_FILES = ["ds_core_labels.py", "ds_sprites.py", "asset_writers.py"]
RGBA_BYTES = 4


def ink_rows(frame):
    width, height, rgba, _, top = frame
    inked = [row for row in range(height) if any(rgba[row * width * RGBA_BYTES + 3:(row + 1) * width * RGBA_BYTES:RGBA_BYTES])]
    return (top + inked[0], top + inked[-1] + 1) if inked else None


def cut_to_rows(frame, first, last):
    width, height, rgba, _, top = frame
    columns = [column for column in range(width) if any(rgba[column * RGBA_BYTES + 3::width * RGBA_BYTES])]
    left, right = columns[0], columns[-1] + 1
    blank = bytes((right - left) * RGBA_BYTES)
    rows = []
    for row in range(first - top, last - top):
        start = row * width * RGBA_BYTES
        rows.append(bytes(rgba[start + left * RGBA_BYTES:start + right * RGBA_BYTES]) if 0 <= row < height else blank)
    return right - left, last - first, b"".join(rows)


def decode(arm9, sprites, resources, language):
    parts = {}
    for resource in resources:
        try:
            parts[resource] = ds_sprites.resource_parts(sprites, ds_sprites.resolve(arm9, resource, language), language)
        except ds_sprites.SpriteRefused as error:
            print("ds core label %#x left out: %s" % (resource, error))
    return parts


def bake_kind(arm9, sprites, resources, language, record, paths, sizes):
    parts = decode(arm9, sprites, resources, language)
    frames = {resource: ds_sprites.frames_of_parts(*part)[0] for resource, part in parts.items()}
    spans = {resource: ink_rows(frame) for resource, frame in frames.items() if frame[0]}
    spans = {resource: span for resource, span in spans.items() if span is not None}
    if not spans:
        return
    first = min(span[0] for span in spans.values())
    last = max(span[1] for span in spans.values())
    code = bake_record.code_fingerprint(CODE_FILES)
    for resource in spans:
        name = texture_name(resource)
        relative_path = TEXTURE_FOLDER + "/" + name + ".gtex"
        source = b"".join(struct.pack("<I", len(part)) + part for part in parts[resource])
        key = record.key_for(code, {"language": language, "resource": resource, "rows": [first, last]}, source)
        gtex = record.read_if_current(relative_path, key)
        if gtex is None:
            width, height, rgba = cut_to_rows(frames[resource], first, last)
            gtex = asset_writers.gtex_bytes(width, height, asset_writers.FORMAT_RGBA8888, rgba)
            record.store(relative_path, key, gtex)
        paths.append(relative_path)
        sizes[name] = asset_writers.read_gtex_header(gtex)[:2]


def texture_name(resource):
    return "core_label_%04x" % resource


def bake(set_description, scripts, arm9, sprites, language, record):
    table = core_labels.load_table()
    infos = [info for info in core_labels.stages_by_info(chapter_assets.core_infos_by_script(scripts)) if info < len(table["rows"])]
    rows = [(info, int(table["rows"][info][0], 16), int(table["rows"][info][1], 16) if table["rows"][info][1] in table["actions"] else None) for info in infos]
    paths = []
    sizes = {}
    bake_kind(arm9, sprites, sorted({name for _, name, _ in rows}), language, record, paths, sizes)
    bake_kind(arm9, sprites, sorted({action for _, _, action in rows if action is not None}), language, record, paths, sizes)
    set_description["core_labels"] = {"screen_scale": frame_layout.SCREEN_PIXELS_PER_DS_PIXEL, "rows": [[info, texture_name(name), None if action is None else texture_name(action)] for info, name, action in rows]}
    return paths, sizes
