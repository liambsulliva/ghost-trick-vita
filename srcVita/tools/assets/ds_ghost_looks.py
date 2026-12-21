import struct

import ds_sprites

# func_02058fbc, func_02034ac4, func_02053010 and func_02059d20 set these for an object in the ghost view
ACTIVE_PALETTE = 0x83
PLAIN_PALETTE = 0x84
SCRIPTED_VIEW_PALETTE = 0x85
DEAD_PALETTE = 0x86
LINKED_PALETTE = 0x88
# func_0205c7b8 draws every human's silhouette in this color at this alpha
HUMAN_COLOR = 0x0e9f
HUMAN_ALPHA = 16
CHANNEL_FULL = 31
ALPHA_STEPS = 32

# the numbers scene_stage.h reads
PAINT_FLAT = 1
PAINT_BRIGHTNESS = 2

HUMAN_CLASSES = ("5a390072", "4da5dd31", "2940cb39")
# uGmkCommonForceBlue, then the parts uGmkGlobeJungle and uGmkCommonColorSharedMaster color
CLASSES_THAT_STAY_PLAIN = ("4080f0cd", "019fc802", "79aa254c")


def channels(color):
    return [round((color >> shift & CHANNEL_FULL) / CHANNEL_FULL, 4) for shift in (0, 5, 10)]


def flat_look(sprites, palette_number):
    palette = sprites.entry(ds_sprites.PALETTE_BLOCK, palette_number)
    colors = set(struct.unpack("<%dH" % (len(palette) // 2), palette)[1:])
    if len(colors) != 1:
        raise ds_sprites.SpriteRefused("palette 0x%x has more than one color" % palette_number)
    return channels(colors.pop()) + [1, PAINT_FLAT, False]


def looks(sprites):
    plain = flat_look(sprites, PLAIN_PALETTE)
    human = channels(HUMAN_COLOR) + [round((HUMAN_ALPHA + 1) / ALPHA_STEPS, 4), PAINT_FLAT, False]
    return {
        "classes": dict([(name, human) for name in HUMAN_CLASSES] + [(name, plain) for name in CLASSES_THAT_STAY_PLAIN]),
        "objects": {
            "active": flat_look(sprites, ACTIVE_PALETTE),
            "linked": flat_look(sprites, LINKED_PALETTE),
            "dead": flat_look(sprites, DEAD_PALETTE),
            "phone_view": flat_look(sprites, SCRIPTED_VIEW_PALETTE),
            # func_0200d27c keeps an object's brightness in red alone, and func_0200d354 and func_0200d41c do it in green and blue
            "coreless": [1, 0, 0, 1, PAINT_BRIGHTNESS, True],
        },
    }
