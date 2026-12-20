import math
import os

import asset_writers
import bake_record
import narration
import texture_encoder

RGBA_BYTES = 4
TRANSPARENT_WHITE = bytes([255, 255, 255, 0])
OVAL_TEMPLATE_NAME = "oval_bubble"
OVAL_KIND_TAIL_LEFT = 0
OVAL_WIDTH_WITHOUT_TEXT = 92.5
OVAL_WIDTH_PER_COLUMN = 15
OVAL_LEAST_SIDE_MARGIN = 20
OVAL_WIDTH_STEP = 4
OVAL_MORE_LINES_TALLER = 36
OVAL_MORE_LINES = (2, 3)
OVAL_MORE_LINES_LIFT = -2.0
OVAL_TAIL_OVERLAP = 1
OVAL_TAIL_OFFSET_FROM_CENTER = 12


def read_part_pixels(tool_path, work_folder, tex_path, name, part):
    rgba_path = os.path.join(work_folder, name + "_part.rgba")
    read_width = part["height"] if part.get("rotate_left") else part["width"]
    read_height = part["width"] if part.get("rotate_left") else part["height"]
    texture_encoder.run_texture_tool(tool_path, tex_path, rgba_path, read_width, read_height, part["crop"])
    with open(rgba_path, "rb") as source:
        pixels = source.read()
    os.remove(rgba_path)
    return pixels


def part_pixel_offset(part, x, y):
    if part.get("rotate_left"):
        return (x * part["height"] + part["height"] - 1 - y) * RGBA_BYTES
    source_x = part["width"] - 1 - x if part.get("flip_x") else x
    source_y = part["height"] - 1 - y if part.get("flip_y") else y
    return (source_y * part["width"] + source_x) * RGBA_BYTES


def blend_pixel_over(canvas, canvas_offset, part_pixels, part_offset):
    top_alpha = part_pixels[part_offset + 3]
    bottom_alpha = canvas[canvas_offset + 3]
    remaining = bottom_alpha * (255 - top_alpha) // 255
    result_alpha = top_alpha + remaining
    if result_alpha == 0:
        return
    for channel in range(3):
        canvas[canvas_offset + channel] = (part_pixels[part_offset + channel] * top_alpha + canvas[canvas_offset + channel] * remaining) // result_alpha
    canvas[canvas_offset + 3] = result_alpha


def paste_part(canvas, canvas_width, canvas_height, part, part_pixels):
    for y in range(part["height"]):
        for x in range(part["width"]):
            canvas_x = part["x"] + x
            canvas_y = part["y"] + y
            if 0 <= canvas_x < canvas_width and 0 <= canvas_y < canvas_height:
                blend_pixel_over(canvas, (canvas_y * canvas_width + canvas_x) * RGBA_BYTES, part_pixels, part_pixel_offset(part, x, y))


def compose_gtex(tool_path, work_folder, description, tex_bytes):
    name = description["name"]
    width = description["width"]
    height = description["height"]
    tex_path = os.path.join(work_folder, name + "_source.tex")
    with open(tex_path, "wb") as output:
        output.write(tex_bytes)
    canvas = bytearray(TRANSPARENT_WHITE * (width * height))
    for part in description["parts"]:
        paste_part(canvas, width, height, part, read_part_pixels(tool_path, work_folder, tex_path, name, part))
    os.remove(tex_path)
    blocks = texture_encoder.encode_rgba(work_folder, name, width, height, bytes(canvas), "dxt5")
    return asset_writers.gtex_bytes(width, height, asset_writers.FORMAT_DXT5, blocks)


def round_up(value, step):
    return ((value + step - 1) // step) * step


def oval_description(template, name, width, body_height, tail_on_left):
    corner_part = template["parts"][0]
    fill_part = template["parts"][4]
    tail_part = template["parts"][5]
    corner = corner_part["width"]
    tail_width = tail_part["width"]
    tail_height = tail_part["height"]
    height = body_height + tail_height - OVAL_TAIL_OVERLAP
    parts = [
        {"crop": corner_part["crop"], "x": width - corner, "y": 0, "width": corner, "height": corner},
        {"crop": corner_part["crop"], "x": 0, "y": 0, "width": corner, "height": corner, "flip_x": True},
        {"crop": corner_part["crop"], "x": width - corner, "y": body_height - corner, "width": corner, "height": corner, "flip_y": True},
        {"crop": corner_part["crop"], "x": 0, "y": body_height - corner, "width": corner, "height": corner, "flip_x": True, "flip_y": True},
        {"crop": fill_part["crop"], "x": corner, "y": 0, "width": width - 2 * corner, "height": body_height},
    ]
    if body_height > 2 * corner:
        side_height = body_height - 2 * corner
        parts.append({"crop": fill_part["crop"], "x": 0, "y": corner, "width": corner, "height": side_height})
        parts.append({"crop": fill_part["crop"], "x": width - corner, "y": corner, "width": corner, "height": side_height})
    right_tail_x = max(corner, min(width - corner - tail_width, width // 2 - OVAL_TAIL_OFFSET_FROM_CENTER))
    tail_x = width - right_tail_x - tail_width if tail_on_left else right_tail_x
    tail = {"crop": tail_part["crop"], "x": tail_x, "y": body_height - OVAL_TAIL_OVERLAP, "width": tail_width, "height": tail_height}
    if tail_on_left:
        tail["flip_x"] = True
    parts.append(tail)
    return {"name": name, "source": template["source"], "width": width, "height": height, "parts": parts}


def oval_width(lines, text_width):
    columns = max(narration.width_in_columns(line) for line in lines)
    wanted = max(OVAL_WIDTH_WITHOUT_TEXT + OVAL_WIDTH_PER_COLUMN * columns, text_width + 2 * OVAL_LEAST_SIDE_MARGIN)
    return round_up(int(math.ceil(wanted)), OVAL_WIDTH_STEP)


def sized_oval_descriptions(set_description, text_sizes, text_lines):
    template = next((entry for entry in set_description.get("composed_textures", []) if entry.get("name") == OVAL_TEMPLATE_NAME), None)
    balloons = set_description.get("script_balloons", [])
    if template is None or len(template.get("parts", [])) < 6:
        return [], balloons
    corner = template["parts"][0]["width"]
    tail_width = template["parts"][5]["width"]
    tail_height = template["parts"][5]["height"]
    least_width = round_up(2 * corner + tail_width, OVAL_WIDTH_STEP)
    least_body = 2 * corner
    descriptions = {}
    updated_balloons = []
    for balloon in balloons:
        updated_parts = []
        is_tall = False
        for part in balloon.get("parts", []):
            if part.get("texture") != OVAL_TEMPLATE_NAME or "thorn_sizes" in part or part.get("fits") not in text_sizes:
                updated_parts.append(part)
                continue
            lines = text_lines[part["fits"]]
            text_width, text_height = text_sizes[part["fits"]]
            width = max(least_width, oval_width(lines, text_width))
            is_tall = len(lines) > 1
            body_height = least_body + (OVAL_MORE_LINES_TALLER if is_tall else 0)
            if len(lines) > max(OVAL_MORE_LINES):
                body_height = max(body_height, round_up(text_height, OVAL_WIDTH_STEP))
            height = body_height + tail_height - OVAL_TAIL_OVERLAP
            tail_on_left = balloon.get("kind") == OVAL_KIND_TAIL_LEFT
            name = "%s_%s_%dx%d" % (OVAL_TEMPLATE_NAME, "l" if tail_on_left else "r", width, height)
            if name not in descriptions:
                descriptions[name] = oval_description(template, name, width, body_height, tail_on_left)
            new_part = {key: value for key, value in part.items() if key != "fits"}
            new_part["texture"] = name
            updated_parts.append(new_part)
        if is_tall:
            updated_parts = [dict(part, dy=part["dy"] + OVAL_MORE_LINES_LIFT) for part in updated_parts]
        updated_balloons.append(dict(balloon, parts=updated_parts))
    return list(descriptions.values()), updated_balloons


def bake_composed_texture(packs, tool_path, work_folder, description, record, code):
    name = description["name"]
    tex_bytes = packs.read(description["source"])
    relative_path = "textures/" + name + ".gtex"
    key = record.key_for(code, description, tex_bytes)
    gtex_bytes = record.read_if_current(relative_path, key)
    if gtex_bytes is None:
        gtex_bytes = compose_gtex(tool_path, work_folder, description, tex_bytes)
        record.store(relative_path, key, gtex_bytes)
    return bake_record.result_of_own_size(name, gtex_bytes)
