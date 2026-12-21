"""Draws the tiled DS effect movies through the app beside the same movies stored whole, at every place a script spawns one."""
import concurrent.futures
import json
import os
import subprocess
import sys
import tempfile

SRC_VITA = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path[:0] = [os.path.join(SRC_VITA, "tools", "assets"), os.path.join(SRC_VITA, "tests", "tools")]

import chapter_assets
import ds_effect_movies
import ds_effects
import ds_rom
import ds_textures
from test_ds_effect_movies import GAME_DESCRIPTION, ROM_PATH

DRAWING_TEST = os.path.join(SRC_VITA, "build", "tests", "unit", "test_tiled_effects_match_whole")
FIXED_ONE = 4096.0
DEGREES_PER_UNIT = 360.0 / 65536.0
NOTHING = 0xFFFF
WHOLE_LIMIT = 1 << 40
JOBS = 6


def signed_long(words, at):
    value = words[at] | words[at + 1] << 16
    return value - (1 << 32) if value >= 1 << 31 else value


def spawns_of(scripts, ids):
    """Each different way op 0xb0 places one of these effects, and the scripts that do it."""
    found = {}
    for path, script in scripts.items():
        for _, _, op, words in script.operations:
            if op == chapter_assets.EFFECT_SPAWN_OP and words and words[0] in ids:
                scale = (signed_long(words, 5) / FIXED_ONE, signed_long(words, 7) / FIXED_ONE)
                if words[10] != NOTHING or words[13] or scale != (1.0, 1.0):
                    raise SystemExit("effect %d in %s is held, mirrored or scaled, which this check doesn't draw" % (words[0], path))
                place = (words[0], signed_long(words, 1) / FIXED_ONE, signed_long(words, 3) / FIXED_ONE, -words[12] * DEGREES_PER_UNIT)
                found.setdefault(place, set()).add(os.path.basename(path))
        for _, _, records in script.tables:
            if any(tag == chapter_assets.TAG_EFFECT and words and words[0] in ids for _, tag, words in records):
                raise SystemExit("a motion table in %s spawns a tiled effect, which this check doesn't draw" % path)
    return found


def write_movie(folder, name, effect_id, lines, pages):
    row = "effect %d movie %s 0 1 0 0" % (effect_id, name)
    with open(os.path.join(folder, name + ".txt"), "w", encoding="utf-8") as text:
        text.write("\n".join(lines + [row]) + "\n")
    for index, page in enumerate(pages):
        with open(os.path.join(folder, "%s_%02d.gtex" % (name, index)), "wb") as stored:
            stored.write(page)


def bake_both(folder, effect_id, effect_bytes):
    """Writes the movie tiled and whole, or nothing when the converter stores it whole anyway."""
    tiled = ds_effect_movies.bake_movie({"effect": "tiled"}, effect_bytes, 1)
    limit = ds_effect_movies.MOVIE_MEMORY_MOST
    ds_effect_movies.MOVIE_MEMORY_MOST = WHOLE_LIMIT
    try:
        whole = ds_effect_movies.bake_movie({"effect": "whole"}, effect_bytes, 1)
    finally:
        ds_effect_movies.MOVIE_MEMORY_MOST = limit
    if whole[0][1:] == tiled[0][1:]:
        return False
    write_movie(folder, "tiled", effect_id, *tiled)
    write_movie(folder, "whole", effect_id, *whole)
    return True


def main():
    with open(GAME_DESCRIPTION, encoding="utf-8") as source:
        description = json.load(source)
    _, scripts, arm9, _, _ = chapter_assets.read_chain(description, ROM_PATH)
    with ds_rom.DsRom(ROM_PATH) as rom:
        effects = ds_effects.EffectPack(ds_textures.TexturePack(rom.read_file(ds_textures.PACK_PATH)).pack)
    with tempfile.TemporaryDirectory() as folder:
        tiled = {}
        for row in ds_effect_movies.movie_rows(description, scripts, arm9):
            if "id" in row:
                own_folder = os.path.join(folder, str(row["id"]))
                os.mkdir(own_folder)
                if bake_both(own_folder, row["id"], effects.effect_bytes(row["kind"])):
                    tiled[row["id"]] = own_folder
        spawns = spawns_of(scripts, tiled)
        print("tiled effects: %s" % ", ".join(map(str, sorted(tiled))))

        def draw(place):
            command = [DRAWING_TEST, tiled[place[0]]] + ["%d" % place[0]] + ["%.6f" % value for value in place[1:]]
            return place, subprocess.run(command, capture_output=True, text=True)

        with concurrent.futures.ThreadPoolExecutor(JOBS) as pool:
            results = list(pool.map(draw, sorted(spawns)))
    for place, result in results:
        print("%s at %.4f, %.4f turned %.1f, scale 1, not mirrored (%s)" % (result.stdout.strip() + result.stderr[-400:], *place[1:], ", ".join(sorted(spawns[place]))))
    return 1 if not results or any(result.returncode for _, result in results) else 0


if __name__ == "__main__":
    sys.exit(main())
