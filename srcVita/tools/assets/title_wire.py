import os

import numpy

import asset_writers
import bake_record
import ds_rooms
import frame_layout
import texture_encoder

CODE_FILES = ["title_wire.py"]
WIRE_NAME = "title_room_lines"
HD_PLATE_NAME = "st01-01"
DS_PLATE_ID = 9
#* left, top, width and height of the part of the room behind the title, which title_menu.c places by the same numbers
HD_CROP = (853, 584, 724, 412)
DS_CROP = (304, 208, 256, 146)
HD_PIXELS_PER_DS_PIXEL = 2.8125
#* the faintest and the full edge, where whole DS pixels need a higher bar than smooth art
DS_EDGES = (0.13, 0.5)
HD_EDGES = (0.08, 0.4)
GLOW_CENTRE = (0.5, 0.62)


def blurred(values, sigma):
    reach = int(3 * sigma + 1)
    weights = numpy.exp(-(numpy.arange(-reach, reach + 1) / sigma) ** 2 / 2)
    weights /= weights.sum()
    for axis in (0, 1):
        padded = numpy.pad(values, [(reach, reach) if index == axis else (0, 0) for index in range(values.ndim)], "edge")
        length = values.shape[axis]
        values = sum(weight * numpy.take(padded, range(at, at + length), axis) for at, weight in enumerate(weights))
    return values


def edges_of(colors, scale):
    padded = numpy.pad(colors, [(1, 1), (1, 1), (0, 0)], "edge")
    middle = padded[1:-1, 1:-1]
    across = numpy.abs((middle if scale == 1 else padded[1:-1, 2:]) - padded[1:-1, :-2]).max(2)
    down = numpy.abs((middle if scale == 1 else padded[2:, 1:-1]) - padded[:-2, 1:-1]).max(2)
    faintest, full = DS_EDGES if scale == 1 else HD_EDGES
    return numpy.clip((numpy.maximum(across, down) - faintest) / (full - faintest), 0, 1)


#* the look of the cartridge's own pressed title picture, resource 0x6a: bright red lines, dim red faces and a glow behind the body
def wireframe(width, height, rgba, scale=1):
    colors = numpy.frombuffer(rgba, numpy.uint8).reshape(height, width, 4)[..., :3].astype(float) / 255
    colors = colors / numpy.maximum(blurred(colors.max(2), 14 * scale)[..., None], 0.12) * 0.5
    if scale > 1:
        colors = blurred(colors, scale * 0.45)
    edges = edges_of(colors, scale)
    rows, columns = numpy.mgrid[0:height, 0:width]
    glow = numpy.clip(1.2 - 1.5 * numpy.hypot(columns / width - GLOW_CENTRE[0], (rows / height - GLOW_CENTRE[1]) * 0.9), 0.12, 1)
    faces = (95 + 170 * numpy.clip(blurred(colors, 0.8 * scale) @ [0.3, 0.59, 0.11], 0, 1)) * glow
    red = numpy.clip(faces + (255 - faces) * edges * numpy.clip(0.45 + 0.75 * glow, 0, 1), 0, 255)
    pixels = numpy.zeros((height, width, 4), numpy.uint8)
    pixels[..., 0] = red
    pixels[..., 3] = 255
    return pixels.tobytes()


def bake(record, source_bytes, crop, read_crop, encode, scale):
    path = "textures/" + WIRE_NAME + ".gtex"
    key = record.key_for(bake_record.code_fingerprint(CODE_FILES), {"crop": crop}, source_bytes)
    data = record.read_if_current(path, key)
    if data is None:
        data = encode(wireframe(crop[2], crop[3], read_crop(), scale))
        record.store(path, key, data)
    return path, data


def bake_ds(pack_bytes, record):
    plate_bytes = ds_rooms.read_plate_entries(pack_bytes).get(DS_PLATE_ID)
    if plate_bytes is None:
        return [], {}
    left, top, width, height = DS_CROP

    def read_crop():
        plate_width, _, rgba = ds_rooms.decode_plate(plate_bytes)
        return b"".join(rgba[((top + row) * plate_width + left) * 4:((top + row) * plate_width + left + width) * 4] for row in range(height))

    path, _ = bake(record, plate_bytes, DS_CROP, read_crop, lambda pixels: asset_writers.gtex_bytes(width, height, asset_writers.FORMAT_RGBA8888, pixels), 1)
    return [path], {WIRE_NAME: (width, height)}


def bake_hd(packs, plates, tool_path, work_folder, record):
    source = next((plate["source"] for plate in plates if plate["name"] == HD_PLATE_NAME), None)
    if source is None:
        return []
    tex_bytes = packs.read(source)
    width, height = HD_CROP[2:]
    source_width, _ = texture_encoder.read_tex_size(tex_bytes)
    baked_width, _ = frame_layout.target_size(*texture_encoder.read_tex_size(tex_bytes))
    source_crop = tuple(round(value * source_width / baked_width) for value in HD_CROP)

    def read_crop():
        paths = [os.path.join(work_folder, WIRE_NAME + end) for end in (".tex", ".rgba")]
        with open(paths[0], "wb") as output:
            output.write(tex_bytes)
        texture_encoder.run_texture_tool(tool_path, paths[0], paths[1], width, height, source_crop)
        with open(paths[1], "rb") as pixels:
            return pixels.read()

    def encode(pixels):
        return asset_writers.gtex_bytes(width, height, asset_writers.FORMAT_DXT1, texture_encoder.encode_rgba(work_folder, WIRE_NAME, width, height, pixels, "dxt1"))

    return [bake_record.result_of_own_size(WIRE_NAME, bake(record, tex_bytes, HD_CROP, read_crop, encode, HD_PIXELS_PER_DS_PIXEL)[1])]
