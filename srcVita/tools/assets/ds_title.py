import struct

import asset_writers
import bake_record
import ds_sprites

CODE_FILES = ["ds_title.py", "ds_sprites.py", "asset_writers.py"]
SCREEN_WIDTH = 256
SCREEN_HEIGHT = 192
JUNKYARD_RESOURCES = {"title_junkyard": 0x69, "title_junkyard_ghost": 0x6a}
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
BLACK = bytes((0, 0, 0, 255))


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


def junkyard_pixels(*parts):
    width, height, rgba, _left, _top = ds_sprites.frames_of_parts(*parts)[0]
    if (width, height) != (SCREEN_WIDTH, SCREEN_HEIGHT):
        raise TitleRefused("a title picture is %dx%d, not a whole screen" % (width, height))
    return b"".join(rgba[at:at + RGBA_BYTES] if rgba[at + 3] else BLACK for at in range(0, len(rgba), RGBA_BYTES))


def picture_sources(arm9, sprites, language):
    sources = {name: (junkyard_pixels, lambda resource=resource: ds_sprites.resource_parts(sprites, ds_sprites.resolve(arm9, resource, language), language)) for name, resource in JUNKYARD_RESOURCES.items()}
    sources[LOGO_NAME] = (logo_pixels, lambda: (sprites.entry(ds_sprites.PALETTE_BLOCK, LOGO_PALETTE_ENTRY), sprites.entry(PICTURE_BLOCK, LOGO_TILES_ENTRY), sprites.entry(PICTURE_BLOCK, LOGO_MAP_ENTRY)))
    return sources


def bake(arm9, sprites, language, record):
    code = bake_record.code_fingerprint(CODE_FILES)
    paths = []
    sizes = {}
    for name, (draw, read_parts) in sorted(picture_sources(arm9, sprites, language).items()):
        path = "textures/" + name + ".gtex"
        try:
            parts = read_parts()
            key = record.key_for(code, {"picture": name, "language": language}, b"".join(struct.pack("<I", len(part)) + part for part in parts))
            if record.read_if_current(path, key) is None:
                record.store(path, key, asset_writers.gtex_bytes(SCREEN_WIDTH, SCREEN_HEIGHT, asset_writers.FORMAT_RGBA8888, draw(*parts)))
        except (ds_sprites.SpriteRefused, TitleRefused) as error:
            print("ds title picture %s left out: %s" % (name, error))
            continue
        paths.append(path)
        sizes[name] = (SCREEN_WIDTH, SCREEN_HEIGHT)
    return paths, sizes
