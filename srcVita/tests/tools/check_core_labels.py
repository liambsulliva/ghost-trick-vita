import argparse
import collections
import json
import os
import shutil
import struct
import sys

SRC_VITA = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(SRC_VITA, "tools", "assets"))
sys.path.insert(0, os.path.join(SRC_VITA, "..", "tools"))

import bake_record
import chapter_assets
import core_labels
import ds_core_labels
import ds_rom
import ds_set
import ds_sprites
import ds_textures
import pack_files
import script_assets

REPOSITORY = os.path.dirname(SRC_VITA)
DEFAULT_ROM = os.path.join(REPOSITORY, "extracted", "ds_rom", "game.nds")
SET_FILE = os.path.join(SRC_VITA, "tools", "assets", "game.json")


def check_rows(table, arm9):
    base = chapter_assets.CORE_INFO_TABLE_ADDRESS - chapter_assets.ARM9_LOAD_ADDRESS
    failures = []
    for info, (name, action) in enumerate(table["rows"]):
        native = struct.unpack_from("<4H", arm9, base + chapter_assets.CORE_INFO_ROW_SIZE * info)
        if (int(name, 16), int(action, 16)) != native[1:3]:
            failures.append("row %d names %s %s, the cartridge %04x %04x" % (info, name, action, native[1], native[2]))
    return failures


def check_art(table, arm9, sprites):
    failures = []
    for kind in ("names", "actions"):
        words_of_art = collections.defaultdict(set)
        for resource, words in table[kind].items():
            width, height, rgba, _, _ = ds_sprites.frames_of_resource(sprites, arm9, int(resource, 16), 1)[0]
            words_of_art[width, height, bytes(rgba)].add(words)
        failures.extend("one picture is transcribed as %s" % sorted(words) for words in words_of_art.values() if len(words) > 1)
    return failures


def bake_language(rom_path, set_description, scripts, arm9, cartridge, language, folder):
    shutil.rmtree(folder, ignore_errors=True)
    os.makedirs(folder)
    localized = dict(set_description)
    record = bake_record.BakeRecord(folder)
    _, sizes = ds_core_labels.bake(localized, scripts, arm9, cartridge.sprites, ds_textures.LANGUAGE_NUMBERS[language], record)
    return script_assets.core_labels_text(localized["core_labels"], sizes)


def main():
    parser = argparse.ArgumentParser(description="Checks core_labels.json against the DS cartridge and bakes the DS labels of every stage into a scratch folder.")
    parser.add_argument("--ds-rom", default=DEFAULT_ROM)
    parser.add_argument("--apk-folder", help="also bakes the remastered label rows, which needs text_key.bin")
    parser.add_argument("--output", required=True)
    arguments = parser.parse_args()
    with open(SET_FILE, encoding="utf-8") as source:
        set_description = json.load(source)
    table = core_labels.load_table()
    cartridge = ds_set.Cartridge(arguments.ds_rom)
    _, scripts, arm9, _, _ = chapter_assets.read_chain(set_description, arguments.ds_rom)
    failures = check_rows(table, arm9) + check_art(table, arm9, cartridge.sprites)
    infos = chapter_assets.core_infos_by_script(scripts)
    stages = core_labels.stages_by_info(infos)
    failures.extend("info %d (%s) has no row" % (info, stages[info]) for info in stages if info >= len(table["rows"]))
    for language in sorted(ds_textures.LANGUAGE_NUMBERS):
        text = bake_language(arguments.ds_rom, set_description, scripts, arm9, cartridge, language, os.path.join(arguments.output, language))
        labelled = set(int(line.split()[1]) for line in text.splitlines())
        failures.extend("info %d has no %s label" % (info, language) for info in stages if info not in labelled)
        with open(os.path.join(arguments.output, language, "core_labels.txt"), "w", encoding="ascii") as output:
            output.write(text)
    counts = collections.Counter(stage for own in stages.values() for stage in own)
    print("core infos by stage: " + ", ".join("%s %d" % item for item in sorted(counts.items())))
    if arguments.apk_folder:
        with open(os.path.join(arguments.apk_folder, "text_key.bin"), "rb") as source:
            text_key = source.read()
        rows, _ = core_labels.message_labels(pack_files.PackSet(arguments.apk_folder), text_key, set_description["core_labels"], infos, table)
        with_text = {info for info, _, _ in rows}
        failures.extend("info %d (%s) has no message entry" % (info, table["names"][table["rows"][info][0]]) for info in stages if info not in with_text)
    for failure in failures:
        print("FAIL " + failure)
    print("core labels: %d rows, %d infos in use, %d failures" % (len(table["rows"]), len(stages), len(failures)))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
