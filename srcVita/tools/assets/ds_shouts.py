import ds_text
import ds_textures

PICTURE_CODE = 0x2e
FIRST_VALUES = (0xe8, 0xb8, 0x88, 0x58, 0x29)
FIRST_TEXTURE = 0x2e1
LANGUAGE_COUNT = 5
SHARED_TEXTURE = 0x408
SHARED_VALUES = {0x78: 2, 0xa8: 3, 0xd8: 4, 0x108: 5}
MIDDLE = (128, 170)
MIDDLE_UNDER_A_HEAD = (152, 26)
PICTURE_SIZE = (256, 40)
CORNER = (MIDDLE[0] - PICTURE_SIZE[0] // 2, MIDDLE[1] - PICTURE_SIZE[1] // 2)
CORNER_UNDER_A_HEAD = (MIDDLE_UNDER_A_HEAD[0] - PICTURE_SIZE[0] // 2, MIDDLE_UNDER_A_HEAD[1] - PICTURE_SIZE[1] // 2)
OWN_ALPHAS = range(256)
RED_IS_STRONGER_BY = 64
TINT_BLACK = 0
TINT_RED = 1
RGBA_BYTES = 4


#* func_0201c150 finds the language's first picture and func_0201c1c8 the texture, and each language but English has one value for a texture they share
def texture_of(value, language):
    first = next((first for first in FIRST_VALUES if value >= first), None)
    if first is None:
        raise ds_textures.TextureRefused("shout %d is from before the first picture" % value)
    if value in SHARED_VALUES:
        return SHARED_TEXTURE
    place = value - first
    if any(value > shared and language == of_language for shared, of_language in SHARED_VALUES.items()):
        place = place - 1
    return FIRST_TEXTURE + LANGUAGE_COUNT * place


def ink_of_color(color):
    return 255 - min(color[:3]) if color[3] else 0


#* one piece for each run of columns with ink, so letters that look alike share a place in the atlas
def pieces_of_picture(width, height, rgba):
    colors = [[rgba[(y * width + x) * RGBA_BYTES:(y * width + x + 1) * RGBA_BYTES] for y in range(height)] for x in range(width)]
    inks = [[ink_of_color(color) for color in column] for column in colors]
    starts = [x for x in range(width) if any(inks[x]) and (x == 0 or not any(inks[x - 1]))]
    pieces = []
    for start in starts:
        end = next((x for x in range(start, width) if not any(inks[x])), width)
        pixels = tuple((x - start, y, inks[x][y]) for x in range(start, end) for y in range(height) if inks[x][y])
        is_red = any(color[3] and color[0] > color[1] + RED_IS_STRONGER_BY for column in colors[start:end] for color in column)
        pieces.append({"x": start, "end": end, "pixels": pixels, "tint": TINT_RED if is_red else TINT_BLACK, "is_a_shout": True})
    return with_advances(pieces)


def with_advances(pieces):
    for piece, following in zip(pieces, pieces[1:] + [{"x": pieces[-1]["end"]}] if pieces else []):
        piece["advance"] = following["x"] - piece["x"]
    return pieces


def joined(first, second):
    shift = second["x"] - first["x"]
    return dict(first, end=second["end"], pixels=first["pixels"] + tuple((x + shift, y, ink) for x, y, ink in second["pixels"]), tint=max(first["tint"], second["tint"]))


#* the hidden letters still take their time, so the picture's pieces count as many as the letters do
def as_many_as_letters(pieces, letter_count):
    kept = list(pieces)
    while len(kept) > max(letter_count, 1):
        last = kept.pop()
        kept[-1] = joined(kept[-1], last)
    kept = with_advances([dict(piece) for piece in kept])
    end = kept[-1]["end"]
    return kept + [{"x": end, "pixels": (), "tint": TINT_BLACK, "advance": 0}] * (letter_count - len(kept))


def shout_values(messages):
    return sorted({item[2][0] for message in messages for item in message["items"] if item[0] == "control" and item[1] == PICTURE_CODE})


def read_shouts(textures, language, messages):
    shouts = {}
    for value in shout_values(messages):
        width, height, rgba = textures.texture(texture_of(value, language), language)
        if (width, height) != PICTURE_SIZE:
            raise ds_text.DsTextError("shout %d is %dx%d, not the size the DS centres" % (value, width, height))
        shouts[value] = pieces_of_picture(width, height, rgba)
    return shouts
