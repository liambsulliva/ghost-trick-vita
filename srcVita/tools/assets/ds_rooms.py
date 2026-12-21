import os
import struct
import sys

ASSET_TOOLS_FOLDER = os.path.dirname(os.path.abspath(__file__))
sys.path.append(os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(ASSET_TOOLS_FOLDER))), "tools"))

import asset_writers
import cpac_unpack
import lz

PACK_PATH = "cpac_2d.bin"
DS_TEXTURE_FOLDER = "textures"
PLATE_BLOCK = 4
PALETTE_OFFSET = 512
PALETTE_COLORS = 256
PIXELS_OFFSET = 1024
TILE_SIZE = 8
METATILE_SIZE = 16
TRANSPARENT_INDEX = 0
GHOST_CHANNELS = {"cicel": 0, "missile": 1, "boss": 2}


class PlateRefused(ValueError):
    pass


def read_plate_entries(pack_bytes):
    blocks = cpac_unpack.find_blocks(pack_bytes)
    if len(blocks) <= PLATE_BLOCK:
        raise PlateRefused("cpac_2d.bin has no room plate block")
    entries = {}
    for index, start, size, compressed, _localized, _key_size in cpac_unpack.read_entries(pack_bytes, blocks[PLATE_BLOCK], len(pack_bytes)):
        stored = pack_bytes[start:start + size]
        entries[index] = lz.try_decompress(stored) if compressed else stored
    return entries


def plate_size(plate_bytes):
    if len(plate_bytes) < PIXELS_OFFSET:
        raise PlateRefused("a room plate is shorter than its header")
    width, height = struct.unpack_from("<HH", plate_bytes, 0)
    if width == 0 or height == 0 or width % METATILE_SIZE or height % METATILE_SIZE or len(plate_bytes) != PIXELS_OFFSET + width * height:
        raise PlateRefused("a room plate's size does not match its bytes")
    return width, height


#* native func_0200ef08 gives the room one filter a ghost, func_0200d27c, func_0200d354 or func_0200d41c, which write the grey to one channel
def seen_by(ghost, red, green, blue):
    grey = min((red * 8 * 306 + green * 8 * 601 + blue * 8 * 117) >> 13, 31)
    return tuple(grey if channel == GHOST_CHANNELS[ghost] else 0 for channel in range(3))


def palette_rgba(plate_bytes, ghost=None):
    colors = []
    for index in range(PALETTE_COLORS):
        value = struct.unpack_from("<H", plate_bytes, PALETTE_OFFSET + index * 2)[0]
        color = (value & 0x1f, (value >> 5) & 0x1f, (value >> 10) & 0x1f)
        if ghost is not None:
            color = seen_by(ghost, *color)
        alpha = 0 if index == TRANSPARENT_INDEX else 255
        colors.append(bytes([part * 255 // 31 for part in color] + [alpha]))
    return colors


def decode_plate(plate_bytes, ghost=None):
    width, height = plate_size(plate_bytes)
    colors = palette_rgba(plate_bytes, ghost)
    pixels = plate_bytes[PIXELS_OFFSET:]
    rgba = bytearray(width * height * 4)
    tiles_per_metatile = METATILE_SIZE // TILE_SIZE
    tile = 0
    for metatile_y in range(0, height, METATILE_SIZE):
        for metatile_x in range(0, width, METATILE_SIZE):
            for tile_row in range(tiles_per_metatile):
                for tile_column in range(tiles_per_metatile):
                    source = tile * TILE_SIZE * TILE_SIZE
                    left = metatile_x + tile_column * TILE_SIZE
                    top = metatile_y + tile_row * TILE_SIZE
                    for y in range(TILE_SIZE):
                        row_start = ((top + y) * width + left) * 4
                        row = pixels[source + y * TILE_SIZE:source + (y + 1) * TILE_SIZE]
                        rgba[row_start:row_start + TILE_SIZE * 4] = b"".join(colors[value] for value in row)
                    tile = tile + 1
    return width, height, bytes(rgba)


def variants_of(plate):
    variants = [(plate["name"], None)]
    if "soul_plate" in plate:
        variants.append((plate["soul_plate"], "cicel"))
    return variants + [(name, ghost) for ghost, name in plate.get("ghost_plates", {}).items()]


def bake_variant(record, code, plate_bytes, name, ghost, folder=DS_TEXTURE_FOLDER):
    relative_path = folder + "/" + name + ".gtex"
    key = record.key_for(code, {"ghost": ghost}, plate_bytes)
    if record.read_if_current(relative_path, key) is not None:
        return relative_path
    width, height, rgba = decode_plate(plate_bytes, ghost)
    record.store(relative_path, key, asset_writers.gtex_bytes(width, height, asset_writers.FORMAT_RGBA8888, rgba))
    return relative_path


def bake_plates(plates, pack_bytes, record, code, remaster_sizes=None, folder=DS_TEXTURE_FOLDER):
    entries = read_plate_entries(pack_bytes)
    paths = []
    names = []
    missing = []
    for plate in plates:
        plate_bytes = entries.get(plate.get("ds_plate"))
        if plate_bytes is None or (remaster_sizes is not None and tuple(remaster_sizes.get(plate["name"], ())) != plate_size(plate_bytes)):
            missing.append(plate["name"])
            continue
        for name, ghost in variants_of(plate):
            paths.append(bake_variant(record, code, plate_bytes, name, ghost, folder))
            names.append(name)
    return paths, names, missing
