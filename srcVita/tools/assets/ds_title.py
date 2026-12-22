import struct

import asset_writers
import bake_record
import ds_sprites

CODE_FILES = ["ds_title.py", "ds_sprites.py", "asset_writers.py"]
SCREEN_WIDTH = 256
SCREEN_HEIGHT = 192
LOGO_NAME = "capcom_logo"
PICTURE_BLOCK = 2
LOGO_PALETTE_ENTRY = 1
LOGO_TILES_ENTRY = 1
LOGO_MAP_ENTRY = 2
TILE_SIZE = 8
TILE_BYTES = 64
TILES_ACROSS = SCREEN_WIDTH // TILE_SIZE
MAP_ENTRIES = TILES_ACROSS * (SCREEN_HEIGHT // TILE_SIZE)
TILE_INDEX_MASK = 0x3ff
FLIP_ACROSS = 0x400
FLIP_DOWN = 0x800
RGBA_BYTES = 4


class TitleRefused(ValueError):
    pass


def logo_pixels(palette, tiles, tile_map):
    colors = ds_sprites.palette_rgba(palette)
    if len(tile_map) < MAP_ENTRIES * 2:
        raise TitleRefused("the boot logo's map is %d bytes, not %d" % (len(tile_map), MAP_ENTRIES * 2))
    pixels = bytearray(SCREEN_WIDTH * SCREEN_HEIGHT * RGBA_BYTES)
    for index, entry in enumerate(struct.unpack_from("<%dH" % MAP_ENTRIES, tile_map)):
        start = (entry & TILE_INDEX_MASK) * TILE_BYTES
        if start + TILE_BYTES > len(tiles):
            raise TitleRefused("the boot logo's map names a tile past its %d" % (len(tiles) // TILE_BYTES))
        for y in range(TILE_SIZE):
            source_y = TILE_SIZE - 1 - y if entry & FLIP_DOWN else y
            for x in range(TILE_SIZE):
                source_x = TILE_SIZE - 1 - x if entry & FLIP_ACROSS else x
                color = tiles[start + source_y * TILE_SIZE + source_x]
                if color >= len(colors):
                    raise TitleRefused("the boot logo names a color past its palette")
                at = ((index // TILES_ACROSS * TILE_SIZE + y) * SCREEN_WIDTH + index % TILES_ACROSS * TILE_SIZE + x) * RGBA_BYTES
                pixels[at:at + RGBA_BYTES] = colors[color]
    return bytes(pixels)


def logo_parts(sprites):
    return sprites.entry(ds_sprites.PALETTE_BLOCK, LOGO_PALETTE_ENTRY), sprites.entry(PICTURE_BLOCK, LOGO_TILES_ENTRY), sprites.entry(PICTURE_BLOCK, LOGO_MAP_ENTRY)


def bake(sprites, record):
    path = "textures/" + LOGO_NAME + ".gtex"
    try:
        parts = logo_parts(sprites)
        key = record.key_for(bake_record.code_fingerprint(CODE_FILES), {"picture": LOGO_NAME}, b"".join(struct.pack("<I", len(part)) + part for part in parts))
        if record.read_if_current(path, key) is None:
            record.store(path, key, asset_writers.gtex_bytes(SCREEN_WIDTH, SCREEN_HEIGHT, asset_writers.FORMAT_RGBA8888, logo_pixels(*parts)))
    except (ds_sprites.SpriteRefused, TitleRefused) as error:
        print("ds title picture %s left out: %s" % (LOGO_NAME, error))
        return [], {}
    return [path], {LOGO_NAME: (SCREEN_WIDTH, SCREEN_HEIGHT)}
