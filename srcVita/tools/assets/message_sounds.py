import re

import message_file

CUE_SOUND = 3
CUE_SOUND_STOP = 4
CUE_MUSIC = 5
CUE_MUSIC_VOLUME = 6
CUE_MUSIC_STOP = 7
CUE_PAGE_SOUND = 8
SOUND_CUES = (CUE_SOUND, CUE_SOUND_STOP, CUE_PAGE_SOUND)
FULL_VOLUME = 256
SILENT_KINDS = (0, 33)
CUE_OF_TAG = {"mes_se_play": CUE_SOUND, "mes_se_stop": CUE_SOUND_STOP, "mes_bgm_play": CUE_MUSIC, "mes_bgm_play_vol": CUE_MUSIC, "mes_bgm_change_vol": CUE_MUSIC_VOLUME, "mes_bgm_stop": CUE_MUSIC_STOP, "pf_se_play": CUE_PAGE_SOUND}
#* func_0201824c, func_02018288, func_020182bc, func_020182e4, func_0201831c, func_02018188 and func_0201833c
CUE_OF_CODE = {0x0d: CUE_SOUND, 0x0e: CUE_SOUND_STOP, 0x1c: CUE_MUSIC, 0x1d: CUE_MUSIC, 0x1e: CUE_MUSIC_STOP, 0x2b: CUE_PAGE_SOUND, 0x28: CUE_MUSIC_VOLUME}
NUMBER_NAME_PREFIXES = ("SE_", "BGM_")
ATTRIBUTE_PATTERN = re.compile(r"(\w+)\s*=\s*\"([^\"]*)\"")


def whole_number(verb, attributes, name, otherwise=None):
    value = attributes.get(name, otherwise)
    if value is None or not str(value).isdigit():
        raise message_file.UnreadTagError("%s has no number in %s" % (verb, name))
    return int(value)


def cue_of_tag(verb, attribute_text):
    attributes = dict(ATTRIBUTE_PATTERN.findall(attribute_text))
    effect = CUE_OF_TAG[verb]
    name = attributes.get("no")
    if effect in SOUND_CUES + (CUE_MUSIC,) and not name:
        raise message_file.UnreadTagError(verb + " names no sound")
    if effect == CUE_MUSIC_VOLUME:
        return [effect, 0, whole_number(verb, attributes, "vol"), whole_number(verb, attributes, "time")]
    if effect == CUE_MUSIC_STOP:
        return [effect, 0, 0, whole_number(verb, attributes, "time")]
    if effect == CUE_MUSIC:
        return [effect, name, whole_number(verb, attributes, "vol", FULL_VOLUME), whole_number(verb, attributes, "time", 0)]
    return [effect, name, 0, 0]


def cue_of_code(code, parameters):
    effect = CUE_OF_CODE[code]
    if effect == CUE_MUSIC_VOLUME:
        return [effect, 0, parameters[0], parameters[1]]
    if effect == CUE_MUSIC_STOP:
        return [effect, 0, 0, parameters[0]]
    if effect == CUE_MUSIC:
        volume, ticks = parameters[1:3] if len(parameters) > 1 else (FULL_VOLUME, 0)
        return [effect, parameters[0], volume, ticks]
    return [effect, parameters[0], 0, 0]


def cues_of_text(raw_text):
    cues = []
    for tag in re.findall(r"<TRCK\s[^>]*>", raw_text):
        verb, _, attribute_text = tag[len("<TRCK"):].strip().rstrip("/>").partition(" ")
        if verb in CUE_OF_TAG:
            cues.append(cue_of_tag(verb, attribute_text))
    return cues


def cues_of_items(items):
    return [cue_of_code(item[1], item[2]) for item in items if item[0] == "control" and item[1] in CUE_OF_CODE]


def with_numbers(cue, numbers):
    if isinstance(cue[1], str):
        if cue[1] not in numbers:
            raise ValueError("a message names a sound with no number: " + cue[1])
        return [cue[0], numbers[cue[1]]] + list(cue[2:])
    return list(cue)


def numbers_of_symbols(symbols):
    return {name: value for name, value in symbols.items() if name.startswith(NUMBER_NAME_PREFIXES)}


def sounds_and_tracks(cues):
    sounds = {cue[1] for cue in cues if cue[0] in SOUND_CUES} - set(SILENT_KINDS)
    tracks = {cue[1] for cue in cues if cue[0] == CUE_MUSIC}
    return sounds, tracks


#* a balloon keeps the last sound its text names and plays it as it grows, func_0201a1f4 and func_02044800
def balloon_sound(cues):
    kinds = [cue[1] for cue in cues if cue[0] == CUE_SOUND]
    return kinds[-1] if kinds and kinds[-1] not in SILENT_KINDS else None


def balloon_sound_rows(sounds):
    return ["balloon_sound %s %d" % (label, kind) for label, kind in sounds.items()]


def check_every_sound_has_a_row(cues, sound_kinds, music_ids):
    sounds, tracks = sounds_and_tracks(cues)
    missing = ["sound %d" % kind for kind in sorted(sounds) if str(kind) not in sound_kinds] + ["music %d" % track for track in sorted(tracks) if str(track) not in music_ids]
    if missing:
        raise ValueError("messages ask for sounds the set doesn't have: " + ", ".join(missing))
