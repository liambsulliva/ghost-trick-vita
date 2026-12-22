import collections
import os
import re
import struct
import sys

import core_labels
import ds_rom
import effect_movies
import frame_layout
import pack_files
import languages
import remaster_scripts
import resource_list
import timeline_file

ASSET_TOOLS_FOLDER = os.path.dirname(os.path.abspath(__file__))
sys.path.append(os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(ASSET_TOOLS_FOLDER))), "tools"))

import line_renderer
import lmg_decode
import lz
import message_cues
import message_file
import message_sounds
import nds_unpack
import one_screen_scripts
import own_labels

ROM_SUFFIX = ".lz"
MOTION_LABEL_SUFFIX = ".mtbl.xml"
TEX_SUFFIX = "_iml4.tex.691230823"
ARM9_OFFSET_FIELD = 0x20
ARM9_SIZE_FIELD = 0x2c
ARM9_LOAD_ADDRESS = 0x02000000
ROOM_TABLE_ADDRESS = 0x02083328
ROOM_ROW_SIZE = 8
ROOM_ROW_END = 0xffff
ROOM_BAND_FROM_ROOM_HEIGHT = 0xfffd
ROOM_BAND_FROM_KEY = 0xfffe
ROOM_ROW_TAGS_FROM = 0xfffa
ROOM_ID_LIMIT = 256
TILE_PIXELS = 16
SOUND_TABLE_ADDRESS = 0x02080e84
SOUND_ROW_SIZE = 8
SOUND_ROW_COUNT = 518
SOUND_GROUP_NAMES = {0: "sys", 1: "gim"}
SOUND_SOURCE = "natives/android/streaming/sound/se_resource/%s/%s.asrc.31"
MUSIC_SOURCE = "natives/android/streaming/sound/bgm_new/bgm%02d_new.asrc.31"
MUSIC_NAME = "bgm%02d_new"
NATIVE_SOUND_KINDS = (1, 2, 3, 4, 5, 6, 7, 11, 12, 13, 14, 15, 16, 17, 18, 19, 26, 28, 31, 82, 491)
NATIVE_MUSIC_IDS = (9,)
FACE_TABLE_ADDRESS = 0x02085724
CORE_INFO_TABLE_ADDRESS = 0x0209c448
CORE_INFO_ROW_SIZE = 8
CORE_INFO_ACTION_FIELD = 2
CORE_INFO_NO_ACTIONS = (0, 0x8000)
CORE_INFO_OP = 0x9f
FACE_ROW_SIZE = 14
FACE_ROW_COUNT = 320
FIRST_FACE_RESOURCE = 204
NO_FACE_RESOURCE = 0x8000
FACE_LIST_NAME = "cmntexturedatalist"
FACE_FOLDER_MARK = "08_face"
HEAD_FACE_MARK = "cmn_do_"
HEAD_FACE_SIZE = 256
FACE_WIDTH = 360
FACE_HEIGHT = 540
MESSAGE_FOLDER = "natives/android/gamedesign/text/%s/%s_%04d.msg.22"
PER_SCRIPT_TEXT_WORD = "{script}"
SET_WIDE_ENTRIES = "set"
EXPAND_SUFFIX = "_Expand"
MESSAGE_FILE_NUMBER_LIMIT = 10000
TABLE_VARIANT_PATTERN = re.compile(r"^(st\d\d_.+_\d{3})_(\d{2,3}[a-z]?)$")
WAIT_TABLE_SUFFIX = "_wait"
LIT_ART_SUFFIX = "_light"
EMPTY_ART = "dummy"
LETTERED_VARIANT_PATTERN = re.compile(r"^(st\d\d_.+)_\d{2}[a-z]$")
NARRATION_OP = 0x5d
WORDED_BALLOON_OP = 0x51
PAGE_COUNT_ATTRIBUTE = "MesChain"
WORDLESS_BALLOON_OP = 0x52
THORN_BALLOON_KIND = 2
THORN_BALLOON_KINDS = (2, 3, 4)
TALK_OPS = (0x37, 0x5c, 0xdb)
CHOICE_TEXT_LABEL_WORDS = {0x3c: (0, 2), 0x3d: (1, 3), 0x40: (0,), 0x41: (1,)}
SOUL_BALLOON_TALK_OP = 0x4c
TAP_BALLOON_TALK_OP = 0x45
BALLOON_LABEL_OPS = (WORDED_BALLOON_OP,)
EFFECT_SPAWN_OP = 0xb0
STAFF_ROLL_START_OP = 0xf8
STAFF_ROLL_WAIT_OP = 0xf9
FADE_IN_OP = 0xb
FADE_OUT_OP = 0xc
FADE_WAIT_OP = 0xa
TICKS_WAIT_OP = 0x2f
CALL_OP = 0x2d
MUSIC_START_OPS = (0x106, 0x107)
STAFF_SCREEN_SOURCE = "natives/android/charfiles/3d/06_id/13_ending/staff_%02d_%02d_iml4.tex.691230823"
STAFF_SCREEN_TEXTURE = "staff_%02d_%02d"
STAFF_SCREEN_WIDTH = 720
STAFF_SCREEN_HEIGHT = 540
EFFECT_KIND_TABLE_ADDRESS = 0x02086624
EFFECT_FACTORY_TABLE_ADDRESS = 0x020ac194
FIRST_CLASS_EFFECT_KIND = 0x8000
FIRST_EFFECT_KIND_LISTED_ONE_LATER = 0x86
EFFECT_LIST_KIND = "effect"
COMMON_EFFECT_LIST = "cmn"
EFFECT_MOVIE_FOLDER_PATTERN = re.compile(r"05_effect/([^/]+)/23_[^/]+\.user$")
ROOM_OP = 0xc1
MOTION_OP = 0x117
FREE_UNIT_OP = 0x82
# class id: animation name, DS sprite resource and remaster folder, from func_020559a8 and func_020559f8
PASSING_LIGHTS = {
    0x18a69a8c: ("neon_a", 7006, "st13_objeffect_neona_000"),
    0x64b0a457: ("neon_b", 7007, "st13_objeffect_neonb_000"),
}
SCRIPT_CHANGE_OP = 0x24
SOUND_OPS = (0x10b, 0x10c, 0x10d)
MUSIC_OPS = (0x106, 0x107, 0x10a)
TAG_BEGIN = -3
TAG_SOUND = -9
TAG_EFFECT = -8
TAG_CORE_VALUE = -10
CORE_VALUE_INFO_MASK = 0xfff
PRELOADED_TABLES_PER_SCRIPT = 32
PORTRAIT_SYMBOL_PREFIX = "iCutin::"
FACE_SYMBOL_PREFIXES = (PORTRAIT_SYMBOL_PREFIX, "iFacePanel::")


class ChapterBakeError(ValueError):
    pass


class Arm9Tables:
    def __init__(self, arm9):
        self.arm9 = arm9

    def room(self, room):
        width, height, rows_address = struct.unpack_from("<HHI", self.arm9, ROOM_TABLE_ADDRESS - ARM9_LOAD_ADDRESS + ROOM_ROW_SIZE * room)
        rows = []
        position = rows_address - ARM9_LOAD_ADDRESS
        while 0 <= position < len(self.arm9) - 8:
            rows.append(struct.unpack_from("<4H", self.arm9, position))
            position = position + 8
            if rows[-1][0] == ROOM_ROW_END:
                break
        return width, height, rows

    def is_trickless(self, info):
        fields = struct.unpack_from("<4H", self.arm9, CORE_INFO_TABLE_ADDRESS - ARM9_LOAD_ADDRESS + CORE_INFO_ROW_SIZE * info)
        return fields[CORE_INFO_ACTION_FIELD] in CORE_INFO_NO_ACTIONS

    def sound_row(self, kind):
        if kind >= SOUND_ROW_COUNT:
            return None
        index, group, _, _ = struct.unpack_from("<hhHH", self.arm9, SOUND_TABLE_ADDRESS - ARM9_LOAD_ADDRESS + SOUND_ROW_SIZE * kind)
        return index, group

    def effect_kind(self, effect_id):
        return effect_kind_of(self.arm9, effect_id)

    def effect_factory(self, kind):
        return effect_factory_of(self.arm9, kind)

    def face_rows(self, packs):
        paths = face_paths(packs)
        rows = {}
        for face_id in range(1, FACE_ROW_COUNT):
            resource, sound, flip, _, _, _, _ = struct.unpack_from("<7H", self.arm9, FACE_TABLE_ADDRESS - ARM9_LOAD_ADDRESS + FACE_ROW_SIZE * face_id)
            rows[face_id] = (face_texture_of(paths, resource), flip, sound)
        return rows


class RemasterTables:
    def __init__(self, tables):
        self.tables = tables

    def room(self, room):
        entry = self.tables["rooms"].get(str(room))
        if entry is None:
            raise ChapterBakeError("the Android package's tables have no room %d" % room)
        return entry["size"][0], entry["size"][1], [tuple(row) for row in entry["rows"]]

    def is_trickless(self, info):
        rows = self.tables["core_infos"]
        return info < len(rows) and rows[info] is not None and rows[info][CORE_INFO_ACTION_FIELD] == self.tables["no_action_label"]

    def sound_row(self, kind):
        rows = self.tables["sound_rows"]
        return tuple(rows[kind]) if kind < len(rows) and rows[kind] is not None else None

    def effect_kind(self, effect_id):
        return self.tables["effect_kinds"][effect_id]

    def effect_list_row(self, effect_id):
        kind = self.effect_kind(effect_id)
        return None if kind >= FIRST_CLASS_EFFECT_KIND else kind

    def effect_factory(self, kind):
        return self.tables["class_factories"][kind - FIRST_CLASS_EFFECT_KIND]

    def face_rows(self, packs):
        listed = dict(resource_list.read_list(packs, "texture", FACE_LIST_NAME))
        return {face_id: (listed.get(row[0]), row[2], row[1]) for face_id, row in enumerate(self.tables["face_rows"]) if face_id}


class RemasterEffectRows:
    def __init__(self, load_tables):
        self.load_tables = load_tables
        self.tables = None

    def every_table(self):
        if self.tables is None:
            self.tables = self.load_tables()
        return self.tables

    def effect_list_row(self, effect_id):
        return self.every_table().effect_list_row(effect_id)


def scripts_of(source):
    return RomScripts(source) if hasattr(source, "file_id_of") else source


def tables_of(source):
    return Arm9Tables(source) if isinstance(source, (bytes, bytearray)) else source


class RomScripts:
    def __init__(self, rom):
        self.rom = rom

    def has(self, path):
        return self.rom.file_id_of(path + ROM_SUFFIX) is not None

    def script(self, path):
        return read_script(self.rom, path)


class RemasterScripts:
    def __init__(self, packs, symbols, messages, shared_tables, log):
        self.packs = packs
        self.symbols = symbols
        self.messages = messages
        self.shared_tables = shared_tables
        self.log = log
        self.classes, self.by_type = remaster_scripts.load_classes()

    def has(self, path):
        return path_exists(self.packs, remaster_scripts.script_pack_path(path))

    def script(self, path):
        data = self.packs.read(remaster_scripts.script_pack_path(path))
        plain = remaster_scripts.compile_script(path, data, self.classes, self.by_type, self.symbols, self.messages, remaster_scripts.table_names(self.packs, path, self.shared_tables), self.log)
        return script_on_one_screen(path, plain)


class Script:
    def __init__(self, path, plain):
        self.path = path
        self.plain = plain
        _, strings, labels, items, _ = lmg_decode.decode(plain)
        self.strings = strings
        self.labels = labels
        self.items = items
        self.operations = [item for item in items if item[1] == "op"]
        self.tables = [item for item in items if item[1] == "motion"]

    def list_name(self):
        return os.path.basename(self.path)[:-len(".xml")].lower()

    def text_of(self, word):
        return self.strings.get(word)

    def strings_of_ops(self, ops):
        found = []
        for _, _, op, operands in self.operations:
            if op in ops and operands and self.text_of(operands[0]) is not None:
                found.append(self.text_of(operands[0]))
        return list(dict.fromkeys(found))

    def talk_labels_of_choice_panels(self):
        found = []
        for _, _, op, operands in self.operations:
            for word in CHOICE_TEXT_LABEL_WORDS.get(op, ()):
                if len(operands) > word and self.text_of(operands[word]) is not None:
                    found.append(self.text_of(operands[word]))
        return list(dict.fromkeys(found))

    def thorn_balloon_labels(self):
        return set(self.text_of(operands[0]) for _, _, op, operands in self.operations if op == WORDED_BALLOON_OP and len(operands) > 2 and operands[2] in THORN_BALLOON_KINDS)

    def worded_balloons(self):
        found = []
        for _, _, op, operands in self.operations:
            if op == WORDED_BALLOON_OP and len(operands) > 2 and self.text_of(operands[0]) is not None:
                found.append((self.text_of(operands[0]), operands[2]))
        return list(dict.fromkeys(found))

    def table_name_at(self, offset):
        for name in self.labels.get(offset, []):
            if name.endswith(MOTION_LABEL_SUFFIX):
                return name[:-len(MOTION_LABEL_SUFFIX)]
        return None


def read_script(rom, path):
    plain = lz.try_decompress(rom.read_file(path + ROM_SUFFIX))
    if plain is None:
        raise ChapterBakeError(path + " could not be decompressed")
    return script_on_one_screen(path, plain)


def script_on_one_screen(path, plain):
    try:
        return Script(path, one_screen_scripts.one_screen_script(path, plain))
    except one_screen_scripts.OneScreenScriptError as error:
        raise ChapterBakeError(str(error)) from None


def refuse_the_second_screen(script):
    if any(op in one_screen_scripts.SECOND_SCREEN_OPS for _, _, op, _ in script.operations):
        raise ChapterBakeError(script.path + " reached the set without its one-screen version")


def discover_chain(source, entry, stages, follow=(), stop_before=()):
    source = scripts_of(source)
    prefixes = tuple(stage + "/" for stage in stages)
    scripts = collections.OrderedDict()
    waiting = collections.deque([entry])
    while waiting:
        path = waiting.popleft()
        if path in scripts or path in stop_before or not source.has(path):
            continue
        scripts[path] = source.script(path)
        refuse_the_second_screen(scripts[path])
        for target in scripts[path].strings_of_ops((SCRIPT_CHANGE_OP,)):
            if target.startswith(prefixes) or target in follow:
                waiting.append(target)
    return scripts


def talk_labels_of(script):
    return script.strings_of_ops(TALK_OPS) + script.talk_labels_of_choice_panels() + script.strings_of_ops((SOUL_BALLOON_TALK_OP, TAP_BALLOON_TALK_OP))


def refuse_a_wordless_balloon_with_no_row(scripts, rows):
    known = {row["kind"] for row in rows}
    missing = sorted({(operands[0], path) for path, script in scripts.items() for _, _, op, operands in script.operations if op == WORDLESS_BALLOON_OP and operands[0] not in known})
    if missing:
        raise ChapterBakeError("balloons with no words and no row: " + ", ".join("kind %d in %s" % item for item in missing))


def text_labels_of(script):
    return list(dict.fromkeys(script.strings_of_ops((NARRATION_OP,)) + talk_labels_of(script) + [label for label, _ in script.worded_balloons()]))


def stages_of(set_description):
    return set_description.get("stages", [set_description["chapter"]])


def read_arm9(rom):
    header = rom.read_range(0, 0x40)
    offset = struct.unpack_from("<I", header, ARM9_OFFSET_FIELD)[0]
    size = struct.unpack_from("<I", header, ARM9_SIZE_FIELD)[0]
    return nds_unpack.blz_decompress(rom.read_range(offset, size))


def signed(value):
    return value - 0x10000 if value >= 0x8000 else value


def read_room_bands(tables, room):
    _, height, rows = tables_of(tables).room(room)
    bands = []
    for tag, key, amount, _ in rows:
        if tag == ROOM_ROW_END:
            break
        if tag == ROOM_BAND_FROM_ROOM_HEIGHT or tag == ROOM_BAND_FROM_KEY:
            band_key = height if signed(key) == -1 else signed(key)
            base = height if tag == ROOM_BAND_FROM_ROOM_HEIGHT else band_key
            bands.append((band_key, base - signed(amount)))
    return bands


def read_room(tables, room):
    width, height, rows = tables_of(tables).room(room)
    plates = []
    for plate_id, x, y, _ in rows:
        if plate_id == ROOM_ROW_END:
            break
        if plate_id >= ROOM_ROW_TAGS_FROM:
            continue
        plates.append((plate_id & 0x7fff, signed(x) * TILE_PIXELS, signed(y) * TILE_PIXELS))
    return width, height, plates


def rooms_used(scripts):
    rooms = []
    for script in scripts.values():
        for _, _, op, operands in script.operations:
            if op == ROOM_OP and operands[0] < ROOM_ID_LIMIT:
                rooms.append(operands[0])
    return sorted(set(rooms))


def plate_source(logical_path):
    return pack_files_path_stem(logical_path) + TEX_SUFFIX


def pack_files_path_stem(logical_path):
    stem = logical_path[:-len(".user")] if logical_path.endswith(".user") else logical_path
    return resource_list.PACK_PREFIX + stem.lower()


def read_list_or_nothing(packs, kind, name):
    try:
        return resource_list.read_list(packs, kind, name)
    except KeyError:
        return []


def rooms_of_scripts_naming(scripts, words):
    rooms = set()
    for path, script in scripts.items():
        if words & set(script.strings.values()):
            rooms.update(rooms_used({path: script}))
    return rooms


def plates_and_rooms(packs, scripts, tables, soul_ramp, ghost_ramps=None):
    plate_paths = {}
    for script in scripts.values():
        for plate_id, path in read_list_or_nothing(packs, "bg", script.list_name()):
            plate_paths.setdefault(plate_id, path)

    def remaster_plate(plate_id):
        if plate_id not in plate_paths:
            return None
        return {"name": os.path.basename(plate_paths[plate_id])[:-len(".user")].lower(), "source": plate_source(plate_paths[plate_id])}

    return room_rows(scripts, tables, soul_ramp, ghost_ramps, remaster_plate)


def strip_table_variant(stem):
    match = TABLE_VARIANT_PATTERN.match(stem)
    return match.group(1) if match else None


def begin_id_of(records):
    for record in records:
        if record[1] == TAG_BEGIN:
            return record[2][0] & 0xffff
    return None


def frames_of(records):
    return [record[2][0] for record in records if record[1] == "frame"]


def folder_of_stem(stem, folders):
    lowered = stem.lower()
    if lowered in folders:
        return lowered
    if lowered.startswith("sr") and "st" + lowered[2:] in folders:
        return "st" + lowered[2:]
    variant = strip_table_variant(lowered)
    if variant in folders:
        return variant
    lettered = LETTERED_VARIANT_PATTERN.match(lowered)
    if lettered and lettered.group(1) + "_000" in folders:
        return lettered.group(1) + "_000"
    if lowered + "_000" in folders:
        return lowered + "_000"
    if lowered.endswith(WAIT_TABLE_SUFFIX):
        base = lowered[:-len(WAIT_TABLE_SUFFIX)]
        if base in folders:
            return base
        if base + "_000" in folders:
            return base + "_000"
        compact = base.replace("_", "")
        wanted = re.compile(r"^st\d\d_" + re.escape(base) + r"(_\d{3})?$")
        matches = sorted(name for name in folders if wanted.match(name))
        if matches:
            return matches[0]
        wanted_compact = re.compile(r"^st\d\d_" + re.escape(compact) + r"(_\d{3})?$")
        matches = sorted(name for name in folders if wanted_compact.match(name))
        if matches:
            return matches[0]
    return None


def art_name(folder, path, paths_by_folder):
    """Two folders of the package can share a name, and only one of them may have art."""
    name = folder
    if paths_by_folder.get(name, path) != path:
        name = "%s_in_%s" % (folder, path.split("/")[-3].lower())
    paths_by_folder[name] = path
    return name


def folders_named_by_one_begin(scripts, folders_by_script):
    """The art each DS resource is called by, for the resources that every script gives the same name."""
    whole_names = collections.defaultdict(set)
    variant_names = collections.defaultdict(set)
    for script_path, script in scripts.items():
        for table in script.tables:
            stem = script.table_name_at(table[0])
            begin = begin_id_of(table[2])
            if stem is None or begin is None:
                continue
            for name, names in ((stem.lower(), whole_names), (strip_table_variant(stem.lower()), variant_names)):
                if name in folders_by_script[script_path]:
                    names[begin].add(name)
    return {begin: next(iter(found)) for begin, found in {**variant_names, **whole_names}.items() if len(found) == 1}


def lit_copy_of(names, folders):
    """A script set in a lit room lists its own copy of the art, named after the plain one."""
    plain_names = [strip_table_variant(name) or name for name in names if name is not None]
    return next((name + LIT_ART_SUFFIX for name in plain_names if name + LIT_ART_SUFFIX in folders), None)


def resolve_tables(packs, scripts):
    motion_tables = {}
    frames_by_folder = collections.defaultdict(set)
    paths_by_folder = {}
    unresolved = []
    folders_by_script = {}
    all_folders = {}
    for script_path, script in scripts.items():
        folders = {}
        for _, path in read_list_or_nothing(packs, "chara", script.list_name()):
            name = os.path.basename(path)[:-len(".user")].lower()
            folders[name] = path
            all_folders.setdefault(name, path)
        folders_by_script[script_path] = folders
    folder_of_begin = folders_named_by_one_begin(scripts, folders_by_script)
    for script_path, script in scripts.items():
        script_tables = motion_tables.setdefault(script_path, {})
        folders = folders_by_script[script_path]
        stems_by_begin = collections.defaultdict(list)
        table_rows = []
        for table in script.tables:
            stem = script.table_name_at(table[0])
            if stem is None:
                continue
            begin = begin_id_of(table[2])
            stems_by_begin[begin].append(stem)
            table_rows.append((stem, begin, frames_of(table[2])))
        #! art that another table names outright belongs to that table's resource, so a guess leaves it alone
        claimed_folders = {stem.lower() for stem, _, _ in table_rows}
        unclaimed_folders = {name: path for name, path in folders.items() if name not in claimed_folders}
        for stem, begin, frames in table_rows:
            folder = next((peer.lower() for peer in stems_by_begin[begin] if peer.lower() in folders), None)
            source_folders = folders
            if folder is None:
                folder = lit_copy_of([peer.lower() for peer in stems_by_begin[begin]] + [folder_of_begin.get(begin)], folders)
            if folder is None and begin in folder_of_begin:
                folder = folder_of_begin[begin]
                #! a list that names the empty art gives it to the resources it has no other art for
                if folder not in folders and EMPTY_ART in folders:
                    folder = EMPTY_ART
                source_folders = folders if folder in folders else all_folders
            if folder is None:
                folder = folder_of_stem(stem, unclaimed_folders) or folder_of_stem(stem, folders)
            if folder is None:
                for peer in stems_by_begin[begin]:
                    folder = folder_of_stem(peer, folders)
                    if folder is not None:
                        break
            #! a wait table doesn't name its art, so another stage's art of the same name is another object
            if folder is None and not stem.lower().endswith(WAIT_TABLE_SUFFIX):
                folder = folder_of_stem(stem, all_folders)
                source_folders = all_folders
            if folder is None:
                unresolved.append(stem)
                continue
            name = art_name(folder, source_folders[folder], paths_by_folder)
            script_tables[stem] = name
            frames_by_folder[name].update(frames)
    frameless = {folder for folder, path in paths_by_folder.items() if not timeline_file.has_frames(packs.read(resource_list.pack_path_of(path)))}
    for script_tables in motion_tables.values():
        for stem in [stem for stem, folder in script_tables.items() if folder in frameless]:
            unresolved.append(stem)
            del script_tables[stem]
    animations = []
    for folder, path in paths_by_folder.items():
        if folder in frameless:
            continue
        animations.append({"name": folder, "timeline": resource_list.pack_path_of(path), "ds_frames": frame_layout.WholeFrames(sorted(frames_by_folder[folder])), "table_only": True})
    return animations, motion_tables, sorted(set(unresolved))


def passing_lights_used(script):
    classes = set(operands[0] | operands[1] << 16 for _, _, op, operands in script.operations if op == FREE_UNIT_OP)
    return [PASSING_LIGHTS[class_id] for class_id in sorted(classes) if class_id in PASSING_LIGHTS]


def passing_light_rows(packs, scripts):
    rows = {}
    for script in scripts.values():
        lights = passing_lights_used(script)
        if not lights:
            continue
        folders = {os.path.basename(path)[:-len(".user")].lower(): path for _, path in read_list_or_nothing(packs, "chara", script.list_name())}
        for name, _, folder in lights:
            if folder not in folders:
                raise ChapterBakeError("the set has no art for %s" % folder)
            rows[name] = {"name": name, "timeline": resource_list.pack_path_of(folders[folder])}
    return [rows[name] for name in sorted(rows)]


def sound_kinds_used(scripts):
    kinds = set(NATIVE_SOUND_KINDS)
    for script in scripts.values():
        for _, _, op, operands in script.operations:
            if op in SOUND_OPS:
                kinds.add(operands[0])
        for table in script.tables:
            for record in table[2]:
                if record[1] == TAG_SOUND:
                    kinds.add(record[2][0] & 0xffff)
    return sorted(kinds)


def core_infos_used(scripts):
    infos = set()
    for script in scripts.values():
        for _, _, op, operands in script.operations:
            if op == CORE_INFO_OP:
                infos.add(operands[1])
        for table in script.tables:
            for record in table[2]:
                if record[1] == TAG_CORE_VALUE:
                    infos.add(record[2][0] & CORE_VALUE_INFO_MASK)
    return sorted(infos)


def core_infos_by_script(scripts):
    return {path: core_infos_used({path: script}) for path, script in scripts.items()}


def trickless_core_infos(tables, scripts):
    return [info for info in core_infos_used(scripts) if tables_of(tables).is_trickless(info)]


def music_ids_used(scripts):
    ids = set(NATIVE_MUSIC_IDS)
    for script in scripts.values():
        for _, _, op, operands in script.operations:
            if op in MUSIC_OPS:
                ids.add(operands[0])
    return sorted(ids)


def path_exists(packs, path):
    return pack_files.path_hash_key(path) in packs.entries


def audio_rows(packs, scripts, tables, message_cues_of_set=(), arranged_sources=None):
    message_kinds, message_tracks = message_sounds.sounds_and_tracks(message_cues_of_set)
    sounds = {}
    sound_kinds = {}
    for kind in sorted(set(sound_kinds_used(scripts)) | message_kinds):
        row = tables_of(tables).sound_row(kind)
        if row is None:
            continue
        index, group = row
        if group not in SOUND_GROUP_NAMES:
            continue
        name = "%s_%03d" % (SOUND_GROUP_NAMES[group], index)
        source = SOUND_SOURCE % (SOUND_GROUP_NAMES[group], name)
        if path_exists(packs, source):
            sounds[name] = {"name": name, "source": source}
            sound_kinds[str(kind)] = name
    music = {}
    music_ids = {}
    arranged_sources = arranged_sources or {}
    for music_id in sorted(set(music_ids_used(scripts)) | message_tracks):
        source = MUSIC_SOURCE % arranged_sources.get(str(music_id), music_id)
        if path_exists(packs, source):
            name = MUSIC_NAME % music_id
            music[name] = {"name": name, "source": source}
            music_ids[str(music_id)] = name
        elif str(music_id) in arranged_sources:
            raise ValueError("missing Arranged source for track %d: %s" % (music_id, source))
    message_sounds.check_every_sound_has_a_row(message_cues_of_set, sound_kinds, music_ids)
    return list(music.values()), music_ids, list(sounds.values()), sound_kinds


def effect_kind_of(arm9, effect_id):
    return struct.unpack_from("<H", arm9, EFFECT_KIND_TABLE_ADDRESS - ARM9_LOAD_ADDRESS + 2 * effect_id)[0]


def effect_factory_of(arm9, kind):
    return struct.unpack_from("<I", arm9, EFFECT_FACTORY_TABLE_ADDRESS - ARM9_LOAD_ADDRESS + 4 * (kind - FIRST_CLASS_EFFECT_KIND))[0]


def chapter_card_effects(scripts, tables, cards):
    tables = tables_of(tables)
    first_kind = tables.effect_kind(cards["first_effect_id"])
    factory = tables.effect_factory(first_kind)
    effect_ids = {cards["first_effect_id"]}
    for script in scripts.values():
        effect_ids.update(spawned_effect_ids(script))
    for effect_id in sorted(effect_ids):
        kind = tables.effect_kind(effect_id)
        if kind < FIRST_CLASS_EFFECT_KIND or tables.effect_factory(kind) != factory:
            continue
        chapter_index = kind - first_kind
        name = cards["texture"] % chapter_index
        yield chapter_index, {"id": effect_id, "kind": "card", "texture": name, "ticks": 0, "end_zoom": 1, "width": 0, "height": 0}


def chapter_card_rows(packs, scripts, tables, cards):
    textures = []
    effects = []
    for chapter_index, effect in chapter_card_effects(scripts, tables, cards):
        source = cards["source"] % chapter_index
        if not path_exists(packs, source):
            continue
        textures.append({"name": effect["texture"], "source": source, "width": cards["width"], "height": cards["height"], "list_as_background": True})
        effects.append(effect)
    return textures, effects


def ops_from(script, index):
    operations = script.operations
    if index < len(operations) and operations[index][2] == CALL_OP:
        target = operations[index][3][0]
        index = next((place for place, operation in enumerate(operations) if operation[0] == target), len(operations))
    return [(op, operands) for _, _, op, operands in operations[index:]]


def staff_page_pace(script, index):
    ops = ops_from(script, index + 1)
    pace = []
    for wanted in (FADE_IN_OP, FADE_WAIT_OP, STAFF_ROLL_WAIT_OP, TICKS_WAIT_OP, FADE_OUT_OP):
        if ops and ops[0][0] == wanted:
            pace.append(ops[0][1][0] if ops[0][1] else 0)
            ops = ops[1:]
        elif wanted in (FADE_WAIT_OP, TICKS_WAIT_OP):
            pace.append(0)
        else:
            raise ValueError("%s: the staff page at op %d is not followed by a fade in, the page's wait and a fade out" % (script.path, index))
    return pace[0], pace[3], pace[4]


def staff_music_before(script, index):
    for _, _, op, operands in reversed(script.operations[:index]):
        if op in MUSIC_START_OPS and operands:
            return MUSIC_NAME % operands[0]
    return None


def staff_roll_paces(scripts):
    paces = {}
    music_of_page = {}
    for script in scripts.values():
        for index, (_, _, op, operands) in enumerate(script.operations):
            if op != STAFF_ROLL_START_OP or not operands:
                continue
            pace = staff_page_pace(script, index)
            if paces.setdefault(operands[0], pace) != pace:
                raise ValueError("staff roll page %d is started twice with different fades" % operands[0])
            music_of_page.setdefault(operands[0], staff_music_before(script, index))
    return paces, music_of_page


def staff_roll_text(paces, music_of_page, screen_counts):
    lines = []
    for page in sorted(paces):
        if screen_counts.get(page, 0) == 0:
            raise ValueError("staff roll page %d is started by a script but has no screens" % page)
        lines.append("staffpage %d %d %d %d %d" % ((page, screen_counts[page]) + paces[page]))
    if paces and music_of_page[min(paces)] is not None:
        lines.append("staffmusic %s" % music_of_page[min(paces)])
    return "".join(line + "\n" for line in lines)


def staff_roll_rows(packs, scripts):
    paces, music_of_page = staff_roll_paces(scripts)
    textures = []
    screen_counts = {}
    for page in sorted(paces):
        screen_count = 0
        while path_exists(packs, STAFF_SCREEN_SOURCE % (page, screen_count + 1)):
            screen_count += 1
            textures.append({"name": STAFF_SCREEN_TEXTURE % (page, screen_count), "source": STAFF_SCREEN_SOURCE % (page, screen_count), "width": STAFF_SCREEN_WIDTH, "height": STAFF_SCREEN_HEIGHT})
        if screen_count == 0:
            raise ValueError("staff roll page %d is started by a script but has no screens in the packs" % page)
        screen_counts[page] = screen_count
    return textures, staff_roll_text(paces, music_of_page, screen_counts)


def effect_list_row_of_kind(kind):
    return kind + 1 if kind >= FIRST_EFFECT_KIND_LISTED_ONE_LATER else kind


def effect_movie_names_by_row(packs, list_name, lists_read):
    if list_name not in lists_read:
        rows = {}
        if path_exists(packs, resource_list.LIST_FOLDER + EFFECT_LIST_KIND + "/" + list_name + ".user.2"):
            for row, path in resource_list.read_list(packs, EFFECT_LIST_KIND, list_name):
                found = EFFECT_MOVIE_FOLDER_PATTERN.search(path.lower())
                if found:
                    rows[row] = found.group(1)
        lists_read[list_name] = rows
    return lists_read[list_name]


def effect_ids_with_rows(set_description):
    return set(row["id"] for row in set_description.get("effects", [])) | set(row["id"] for row in set_description.get("effect_movies", []) if "id" in row)


def spawned_effect_ids(script):
    for _, _, op, operands in script.operations:
        if op == EFFECT_SPAWN_OP and operands:
            yield operands[0]
    for _, _, records in script.tables:
        for _, tag, arguments in records:
            if tag == TAG_EFFECT and arguments:
                yield arguments[0]


def spawned_effect_movies(packs, scripts, tables, ids_with_rows):
    movies = collections.OrderedDict()
    differing = set()
    lists_read = {}
    for script in scripts.values():
        for effect_id in spawned_effect_ids(script):
            if effect_id in ids_with_rows:
                continue
            row = tables_of(tables).effect_list_row(effect_id)
            if row is None:
                continue
            name = effect_movie_names_by_row(packs, script.list_name(), lists_read).get(row) or effect_movie_names_by_row(packs, COMMON_EFFECT_LIST, lists_read).get(row)
            if name is None or not path_exists(packs, effect_movies.USER_PATH % (name, name)):
                continue
            if effect_id in movies and movies[effect_id] != name:
                differing.add(effect_id)
                continue
            movies[effect_id] = name
    if differing:
        print("effect ids whose art differs by stage, first kept: %s" % ", ".join(str(effect_id) for effect_id in sorted(differing)))
    return [{"id": effect_id, "effect": name, "found_in_scripts": True} for effect_id, name in movies.items()]


def effects_with_no_remaster_row(scripts, tables, ids_with_rows):
    spawned = set(effect_id for script in scripts.values() for effect_id in spawned_effect_ids(script))
    return [effect_id for effect_id in sorted(spawned - set(ids_with_rows) - {0}) if tables_of(tables).effect_list_row(effect_id) is not None]


def numbered_message_files(packs, pattern):
    paths = []
    for number in range(MESSAGE_FILE_NUMBER_LIMIT):
        path = pattern % number
        if path_exists(packs, path):
            paths.append(path)
    return paths


def script_text_name(path):
    name = os.path.basename(path)
    if name.endswith(".xml"):
        name = name[:-len(".xml")]
    if name.endswith(EXPAND_SUFFIX):
        name = name[:-len(EXPAND_SUFFIX)]
    return name


def message_files_for_pattern(packs, pattern, path, cache):
    if PER_SCRIPT_TEXT_WORD in pattern:
        own = pattern.replace(PER_SCRIPT_TEXT_WORD, script_text_name(path))
        return (own,) if path_exists(packs, own) else ()
    if "%" in pattern:
        if pattern not in cache:
            cache[pattern] = tuple(numbered_message_files(packs, pattern))
        return cache[pattern]
    return (pattern,) if path_exists(packs, pattern) else ()


def message_files_for_script(packs, set_description, path, cache):
    stage = path.split("/", 1)[0] if "/" in path else set_description["chapter"]
    configured = set_description.get("talk", {}).get("message_files", {}).get(stage, MESSAGE_FOLDER.replace("%s", stage, 2))
    patterns = (configured,) if isinstance(configured, str) else configured
    files = []
    for pattern in patterns:
        for file_path in message_files_for_pattern(packs, pattern, path, cache):
            if file_path not in files:
                files.append(file_path)
    return tuple(files)


def message_files_of_the_set(packs, set_description, script_paths, cache):
    files = []
    for path in script_paths:
        for file_path in message_files_for_script(packs, set_description, path, cache):
            if file_path not in files:
                files.append(file_path)
    return files


def check_every_page_is_there(path, pages_by_label, attributes):
    wrong = []
    for label, pages in pages_by_label.items():
        listed = attributes[pages[0]].get(PAGE_COUNT_ATTRIBUTE, len(pages))
        if max(listed, 1) != len(pages):
            wrong.append("%s has %d of %d" % (label, len(pages), listed))
    if wrong:
        raise ChapterBakeError("talks with pages missing in %s: %s" % (path, ", ".join(wrong[:12])))


def files_by_label(packs, text_key, paths, wanted=None):
    pages_by_file = collections.defaultdict(lambda: collections.defaultdict(dict))
    for path in paths:
        prefix = os.path.basename(path).split(".")[0] + "_"
        attributes = message_file.read_attributes(packs.read(path), text_key)
        for name in attributes:
            if not name.startswith(prefix):
                continue
            label, page = message_file.label_and_page(name[len(prefix):])
            if wanted is not None and label not in wanted:
                continue
            pages_by_file[label][path][page] = name
        check_every_page_is_there(path, {label: list(files[path].values()) for label, files in pages_by_file.items() if path in files}, attributes)
    return pages_by_file


def entries_of_a_script(pages_by_file, script_labels=()):
    labels_held = collections.Counter(path for label in script_labels for path in pages_by_file.get(label, ()))
    entries = {}
    for label, files in pages_by_file.items():
        path = max([path for path, pages in files.items() if message_file.FIRST_PAGE in pages] or list(files)[:1], key=lambda path: labels_held[path])
        entries[label] = [(path, name) for name in files[path].values()]
    return entries


class RemasterTexts:
    def __init__(self, packs, text_key):
        self.packs = packs
        self.text_key = text_key
        self.files = {}

    def of_page(self, path, name):
        if path not in self.files:
            data = self.packs.read(path)
            self.files[path] = (message_file.read_every_language(data, self.text_key), message_file.read_attributes(data, self.text_key))
        texts, attributes = self.files[path]
        return texts[name], attributes.get(name)

    def are_the_same(self, pages, other_pages):
        return pages == other_pages or [self.of_page(*page) for page in pages] == [self.of_page(*page) for page in other_pages]


def message_cues_of_pages(packs, text_key, pages, numbers):
    names_of_file = collections.defaultdict(set)
    for path, name in pages:
        names_of_file[path].add(name)
    texts = {(path, name): text for path, names in names_of_file.items() for name, text in message_file.read_entries(packs.read(path), names, text_key).items()}
    return {page: [message_sounds.with_numbers(cue, numbers) for cue in message_sounds.cues_of_text(texts[page])] for page in pages}


def read_system_line_texts(rom, system_lines):
    texts = {}
    for label, line in system_lines.items():
        plain = lz.try_decompress(rom.read_file(line["file"]))
        targets = message_cues.label_targets(lmg_decode.read_labels(plain, lmg_decode.read_header(plain)))
        texts[label] = message_cues.text_of_character_codes(message_cues.character_codes(plain, targets[label]))
    return texts


def face_paths(packs):
    paths = [path for _, path in resource_list.read_list(packs, "texture", FACE_LIST_NAME) if FACE_FOLDER_MARK in path.lower()]
    return sorted(paths, key=lambda path: path.lower())


def face_texture_of(paths, resource):
    index = resource - FIRST_FACE_RESOURCE
    if resource == NO_FACE_RESOURCE or index < 0 or index >= len(paths):
        return None
    return paths[index]


def language_path_of(path, language):
    return path[:-len(".xml")] + ".%s.xml.lz" % language


def read_language_files(rom, paths, language):
    plains = {}
    for path in sorted(set(paths)):
        language_path = language_path_of(path, language)
        if rom.file_id_of(language_path) is not None:
            plains[path] = lz.try_decompress(rom.read_file(language_path))
    return plains


def ds_labels_of(plain):
    return set(message_cues.label_targets(lmg_decode.read_labels(plain, lmg_decode.read_header(plain)))) if plain is not None else set()


def scripts_that_hold_their_messages(scripts_by_label, language_plains):
    """Scripts share a label, but the DS gives its message to only some of their language files."""
    held = {path: ds_labels_of(plain) for path, plain in language_plains.items()}
    chosen = {}
    strays = []
    for name, paths in scripts_by_label.items():
        label = own_labels.label_of(name)
        holding = [path for path in paths if label in held.get(path, ())]
        chosen[name] = (holding or paths)[-1]
        if not holding and any(label in labels for labels in held.values()):
            strays.append(name)
    if strays:
        raise ChapterBakeError("the DS has these talk messages, but not in the language file of a script that shows them: " + ", ".join(sorted(strays)))
    return chosen


def use_language_text(set_description, rom_path, base_ds, literal_system_lines):
    talk = set_description.get("talk")
    if talk is None:
        return
    language = set_description.get("scripts", {}).get("language", base_ds)
    if rom_path is None:
        missing = sorted(label for label in talk.get("system_lines", {}) if label not in literal_system_lines)
        if missing:
            raise ChapterBakeError("an Android-only build takes system lines from the languages file, which has no text for " + ", ".join(missing))
        talk["system_line_texts"] = dict(talk.get("system_line_texts", {}), **literal_system_lines)
        return
    if language == base_ds and not literal_system_lines:
        return
    with ds_rom.DsRom(rom_path) as rom:
        if language != base_ds and "scripts_by_label" in talk:
            plains = read_language_files(rom, set_description["scripts"]["files"], language)
            paths = scripts_that_hold_their_messages(talk["scripts_by_label"], plains)
            talk["language_files"] = dict(talk["language_files"], **{label: plains.get(path, talk["language_files"].get(label)) for label, path in paths.items()})
        system_lines = {label: line for label, line in talk.get("system_lines", {}).items() if label not in literal_system_lines}
        if language != base_ds and system_lines:
            talk["system_line_texts"] = dict(talk.get("system_line_texts", {}), **read_system_line_texts(rom, system_lines))
    if literal_system_lines:
        talk["system_line_texts"] = dict(talk.get("system_line_texts", {}), **literal_system_lines)


def refuse_a_closing_card_beside_the_game_s_own_cards(set_description):
    closing_card = set_description.get("scripts", {}).get("next_chapter_card_texture")
    if closing_card and "chapter_cards" in set_description:
        raise ChapterBakeError("the set plays the game's own chapter cards, so it cannot also close on " + closing_card)


def read_chain(set_description, rom_path):
    section = dict(set_description["scripts"])
    with ds_rom.DsRom(rom_path) as rom:
        scripts = discover_chain(rom, section["entry"], stages_of(set_description), section.get("follow", ()), section.get("stop_before", ()))
        arm9 = read_arm9(rom)
        languages = {}
        for path in scripts:
            language_path = language_path_of(path, section.get("language", "en"))
            if rom.file_id_of(language_path) is not None:
                languages[path] = lz.try_decompress(rom.read_file(language_path))
        system_line_texts = read_system_line_texts(rom, set_description.get("talk", {}).get("system_lines", {}))
    section["files"] = list(scripts)
    return section, scripts, arm9, languages, system_line_texts


def read_remaster_chain(set_description, packs, text_key, tables, log):
    section = dict(set_description["scripts"])
    symbols = tables.tables["symbols"]

    def chain_of(source):
        return discover_chain(source, section["entry"], stages_of(set_description), section.get("follow", ()), section.get("stop_before", ()))

    reached = list(chain_of(RemasterScripts(packs, symbols, {}, {}, lambda kind, detail: None)))
    messages = remaster_scripts.message_labels(packs, text_key, remaster_scripts.message_paths(packs, reached), log)
    shared = remaster_scripts.shared_table_names(packs, remaster_scripts.chara_list_names(reached))
    scripts = chain_of(RemasterScripts(packs, symbols, messages, shared, log))
    section["files"] = list(scripts)
    return section, scripts, tables, {}, literal_system_line_texts(set_description)


def literal_system_line_texts(set_description):
    wanted = set_description.get("talk", {}).get("system_lines", {})
    if not wanted:
        return {}
    every_language = languages.load_languages(os.path.join(ASSET_TOOLS_FOLDER, set_description["languages"])) if "languages" in set_description else []
    literals = every_language[0].get("system_lines", {}) if every_language else {}
    missing = sorted(label for label in wanted if label not in literals)
    if missing:
        raise ChapterBakeError("an Android-only build takes system lines from the languages file, which has no text for " + ", ".join(missing))
    return {label: literals[label] for label in wanted}


def remaster_cue_pages(scripts, entries_for):
    cue_pages = {}
    for path, script in scripts.items():
        entries = entries_for(path)
        labels = {label: [list(page) for page in entries[label]] for label in script.strings_of_ops((NARRATION_OP,)) if label in entries}
        if labels:
            cue_pages[path] = labels
    return cue_pages


def remaster_cue_texts(packs, cue_pages, text_key):
    names_of_file = collections.defaultdict(set)
    for labels in cue_pages.values():
        for pages in labels.values():
            for file_path, name in pages:
                names_of_file[file_path].add(name)
    texts = {}
    for file_path, names in names_of_file.items():
        found = message_file.read_entries(packs.read(file_path), names, text_key)
        texts.update({(file_path, name): text for name, text in found.items()})
    return {path: message_cues.remaster_cue_text({label: [texts[(file_path, name)] for file_path, name in pages] for label, pages in labels.items()}) for path, labels in cue_pages.items()}


def room_rows(scripts, tables, soul_ramp, ghost_ramps, name_of_plate):
    ghost_rooms = {ghost: rooms_of_scripts_naming(scripts, set(ramp["commands"])) for ghost, ramp in (ghost_ramps or {}).items()}
    plates = collections.OrderedDict()
    room_plates = {}
    room_sizes = {}
    missing = []
    for room in rooms_used(scripts):
        width, height, rows = read_room(tables, room)
        room_sizes[str(room)] = [width, height]
        placed = []
        for plate_id, x, y in rows:
            plate = name_of_plate(plate_id)
            if plate is None:
                missing.append("room %d plate %d" % (room, plate_id))
                continue
            name = plate["name"]
            if name not in plates:
                plates[name] = dict(plate, ds_plate=plate_id)
                if soul_ramp is not None:
                    plates[name]["soul_plate"] = name + "-soul"
            for ghost, rooms in ghost_rooms.items():
                if room in rooms and soul_ramp is not None:
                    plates[name].setdefault("ghost_plates", {})[ghost] = name + "-soul-" + ghost
            placed.append([name, x, y])
        if placed:
            room_plates[str(room)] = placed
    if missing:
        raise ChapterBakeError("the set has no art for " + ", ".join(missing))
    return list(plates.values()), room_plates, room_sizes


def expand_set(set_description, packs, rom_path, text_key, remaster=None, effect_rows=None):
    if "chapter" not in set_description:
        return set_description
    refuse_a_closing_card_beside_the_game_s_own_cards(set_description)
    expanded = dict(set_description)
    chapter = set_description["chapter"]
    soul_ramp = set_description.get("soul_view", {}).get("ramp")
    if remaster is None:
        section, scripts, arm9, languages, system_line_texts = read_chain(set_description, rom_path)
    else:
        section, scripts, arm9, languages, system_line_texts = read_remaster_chain(set_description, packs, text_key, remaster["tables"], remaster["log"])
    plates, room_plates, room_sizes = plates_and_rooms(packs, scripts, arm9, soul_ramp, set_description.get("soul_view", {}).get("ghost_ramps"))
    expanded["plates"] = plates
    section["room_plates"] = room_plates
    section["room_sizes"] = room_sizes
    section["room_bands"] = {str(room): read_room_bands(arm9, room) for room in rooms_used(scripts)}
    if "soul_view" in set_description:
        expanded["soul_view"] = dict(set_description["soul_view"], trickless_core_infos=trickless_core_infos(arm9, scripts))
    animations, motion_tables, unresolved = resolve_tables(packs, scripts)
    expanded["animations"] = animations + passing_light_rows(packs, scripts)
    section["motion_tables"] = motion_tables
    if unresolved:
        print("tables with no art: %d (%s)" % (len(unresolved), ", ".join(unresolved[:12])))
    if "chapter_cards" in set_description:
        card_textures, card_effects = chapter_card_rows(packs, scripts, arm9, set_description["chapter_cards"])
        expanded["screen_textures"] = list(set_description.get("screen_textures", [])) + card_textures
        expanded["effects"] = list(set_description.get("effects", [])) + card_effects
    staff_textures, expanded["staff_roll_text"] = staff_roll_rows(packs, scripts)
    expanded["screen_textures"] = list(expanded.get("screen_textures", [])) + staff_textures
    expanded["effect_movies"] = list(set_description.get("effect_movies", [])) + spawned_effect_movies(packs, scripts, remaster["tables"] if remaster is not None else effect_rows, effect_ids_with_rows(expanded))
    expanded["cartridge_effect_ids"] = effects_with_no_remaster_row(scripts, remaster["tables"] if remaster is not None else effect_rows, effect_ids_with_rows(expanded))
    file_cache = {}
    files_cache = {}
    entries_cache = {}
    texts = RemasterTexts(packs, text_key)
    row_names = own_labels.RowNames(texts.are_the_same)
    rows_by_kind = collections.defaultdict(dict)
    wanted_by_kind = collections.defaultdict(list)
    labels_with_no_text = set()

    def entries_of_the_set():
        if SET_WIDE_ENTRIES not in entries_cache:
            entries_cache[SET_WIDE_ENTRIES] = entries_of_a_script(files_by_label(packs, text_key, message_files_of_the_set(packs, set_description, scripts, file_cache)))
        return entries_cache[SET_WIDE_ENTRIES]

    def entries_for(path):
        if path not in entries_cache:
            files = message_files_for_script(packs, set_description, path, file_cache)
            if files not in files_cache:
                files_cache[files] = files_by_label(packs, text_key, files)
            entries_cache[path] = collections.ChainMap(entries_of_a_script(files_cache[files], text_labels_of(scripts[path])), entries_of_the_set())
        return entries_cache[path]

    def row_name(kind, label, path):
        pages = entries_for(path)[label]
        name = row_names.name_for(label, path, pages)
        rows_by_kind[kind].setdefault(name, pages)
        wanted_by_kind[kind].append((label, path, pages))
        return name

    narration_rows = []
    talk_labels = collections.OrderedDict()
    bubble_rows = []
    balloon_rows = list(set_description.get("balloon_kinds", {}).get("no_label", []))
    balloon_style = set_description.get("balloon_kinds", {}).get("with_label")
    if balloon_style is not None:
        refuse_a_wordless_balloon_with_no_row(scripts, balloon_rows)
    for path, script in scripts.items():
        entries = entries_for(path)
        for label in script.strings_of_ops((NARRATION_OP,)):
            if label not in entries:
                continue
            name = row_name("narration", label, path)
            if all(row["name"] != name for row in narration_rows):
                narration_rows.append({"name": name, "file": entries[label][0][0], "entry": entries[label][0][1], "later_entries": [entry for _, entry in entries[label][1:]]})
        for label in talk_labels_of(script):
            if label in entries:
                talk_labels.setdefault(row_name("talk", label, path), []).append(path)
            else:
                labels_with_no_text.add(label)
        if balloon_style is not None:
            for label, kind in script.worded_balloons():
                if label not in entries:
                    labels_with_no_text.add(label)
                    continue
                is_thorn = kind in THORN_BALLOON_KINDS and "thorn_sizes" in balloon_style
                name = row_name("balloon %d" % kind, label, path)
                bubble_name = ("thorn_" if is_thorn else "") + "bubble_" + name
                if all(row["name"] != bubble_name for row in bubble_rows):
                    text_style = dict(balloon_style["text"], pixels_per_em=balloon_style.get("thorn_pixels_per_em", balloon_style["text"]["pixels_per_em"])) if is_thorn else balloon_style["text"]
                    bubble_rows.append(dict(text_style, joins_lines=True, name=bubble_name, file=entries[label][0][0], entry=entries[label][0][1]))
                if any(row.get("label") == name and row.get("kind") == kind for row in balloon_rows):
                    continue
                text_style = dict(balloon_style["text"], pixels_per_em=balloon_style.get("thorn_pixels_per_em", balloon_style["text"]["pixels_per_em"])) if is_thorn else balloon_style["text"]
                art = dict(balloon_style["art"], fits=bubble_name, room_per_text=balloon_style.get("room_pixels_per_em", text_style["pixels_per_em"]) / text_style["pixels_per_em"])
                if is_thorn:
                    art = dict(art, thorn_sizes=balloon_style["thorn_sizes"], texture=balloon_style["thorn_sizes"][0]["texture"], least_text_scale=balloon_style["text"]["pixels_per_em"] / text_style["pixels_per_em"], text_line_height=line_renderer.line_box(text_style["pixels_per_em"])[1])
                balloon_rows.append({"kind": kind, "label": name, "delay": balloon_style["delay"], "parts": [art, dict(balloon_style["text_part"], texture=bubble_name)]})
    if labels_with_no_text:
        print("talk and balloon labels with no text: %d (%s)" % (len(labels_with_no_text), ", ".join(sorted(labels_with_no_text)[:12])))
    own_rows = {name for rows in rows_by_kind.values() for name in rows if own_labels.label_of(name) != name}
    if own_rows:
        print("labels whose text depends on the script: %d rows of their own (%s)" % (len(own_rows), ", ".join(sorted(own_rows)[:12])))
    for kind, rows in rows_by_kind.items():
        own_labels.check_every_script_finds_its_text(rows, wanted_by_kind[kind], texts.are_the_same)
    if "core_labels" in set_description:
        label_rows, label_requests = core_labels.message_labels(packs, text_key, set_description["core_labels"], core_infos_by_script(scripts), core_labels.load_table())
        expanded["core_labels"] = dict(set_description["core_labels"], rows=label_rows)
        bubble_rows.extend(label_requests)
    expanded["narration"] = narration_rows
    expanded["bubble_text"] = bubble_rows
    expanded["script_balloons"] = balloon_rows
    symbols = (remaster["tables"] if remaster is not None else effect_rows.every_table()).tables["symbols"]
    numbers = message_sounds.numbers_of_symbols(symbols)
    balloon_pages = {name: pages for kind, rows in rows_by_kind.items() if str(kind).startswith("balloon") for name, pages in rows.items()}
    talk_pages = {page for name, paths in talk_labels.items() for page in entries_for(paths[-1])[own_labels.label_of(name)]}
    cues_of_page = message_cues_of_pages(packs, text_key, sorted(talk_pages | {page for pages in balloon_pages.values() for page in pages}), numbers)
    balloon_sounds = {name: message_sounds.balloon_sound([cue for page in pages for cue in cues_of_page[page]]) for name, pages in balloon_pages.items()}
    balloon_sounds = {name: kind for name, kind in balloon_sounds.items() if kind is not None}
    cues_of_the_set = [cue for page in sorted(talk_pages) for cue in cues_of_page[page]] + [[message_sounds.CUE_SOUND, kind, 0, 0] for kind in balloon_sounds.values()]
    expanded["music"], section["music_ids"], expanded["sounds"], section["sound_kinds"] = audio_rows(
        packs, scripts, arm9, cues_of_the_set, section.get("arranged_music_sources"))
    face_rows = tables_of(arm9).face_rows(packs)
    talk = dict(set_description.get("talk", {}))
    talk["entries"] = {name: entries_for(paths[-1])[own_labels.label_of(name)] for name, paths in talk_labels.items()}
    talk["entries"].update(system_talk_entries(packs, text_key, talk.get("system_talks", {})))
    talk["language_files"] = {label: languages.get(path) for label, path in scripts_that_hold_their_messages(talk_labels, languages).items()}
    if remaster is None:
        talk["language_files"].update(system_talk_files(rom_path, talk.get("system_talks", {})))
    talk["scripts_by_label"] = dict(talk_labels)
    talk["system_line_texts"] = system_line_texts
    talk["face_rows"] = face_rows
    talk["sound_numbers"] = numbers
    talk["portrait_symbols"] = {name: value for name, value in symbols.items() if name.startswith(PORTRAIT_SYMBOL_PREFIX)}
    talk["balloon_sounds"] = balloon_sounds
    if remaster is not None:
        talk["face_symbols"] = {name: value for name, value in symbols.items() if name.startswith(FACE_SYMBOL_PREFIXES)}
    expanded["talk"] = talk
    if remaster is not None:
        expanded["remaster_scripts"] = {"plains": {path: script.plain for path, script in scripts.items()}, "cue_pages": remaster_cue_pages(scripts, entries_for)}
    expanded["scripts"] = section
    expanded["script_table_names"] = {path: [script.table_name_at(operands[0] | (operands[1] << 16)) for _, _, op, operands in script.operations if op == MOTION_OP] for path, script in scripts.items()}
    return expanded


#* messages the game opens itself, such as the phone book's refusal, so no script names them
def system_talk_entries(packs, text_key, system_talks):
    entries = {}
    for label, talk in system_talks.items():
        held = entries_of_a_script(files_by_label(packs, text_key, [talk["remaster_file"]], (label,)))
        if label not in held:
            raise ChapterBakeError("%s has no message named %s" % (talk["remaster_file"], label))
        entries[label] = held[label]
    return entries


#* the cartridge's copy of the message names its portrait
def system_talk_files(rom_path, system_talks):
    if not system_talks:
        return {}
    with ds_rom.DsRom(rom_path) as rom:
        return {label: lz.try_decompress(rom.read_file(talk["file"])) for label, talk in system_talks.items()}


def add_face_textures(expanded, face_logical_paths):
    textures = list(expanded.get("screen_textures", []))
    known = set(texture["name"] for texture in textures)
    for path in face_logical_paths:
        name = face_texture_name(path)
        if name not in known:
            known.add(name)
            is_head = HEAD_FACE_MARK in path.lower()
            textures.append({"name": name, "source": pack_files_path_stem(path) + TEX_SUFFIX, "width": HEAD_FACE_SIZE if is_head else FACE_WIDTH, "height": HEAD_FACE_SIZE if is_head else FACE_HEIGHT})
    expanded["screen_textures"] = textures


def face_texture_name(logical_path):
    return "face_" + os.path.basename(logical_path)[:-len(".user")].lower()
