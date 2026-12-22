import glob
import os
import sys

SRC_VITA = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(SRC_VITA, "tools", "assets"))

import chapter_assets

DRAWN_FROM_THE_CARTRIDGE = {5, 6, 8, 9, 42, 43, 61, 62, 207}
CLASS_EFFECTS_NOT_PORTED = {50, 54, 56, 57, 59, 64, 65, 99, 100, 101, 102, 118, 119, 146, 147, 148, 149, 150, 151, 165, 166, 167, 168, 191, 192, 193, 227, 228, 229, 242, 243, 270}

#* the Android scripts give these tables the resource that means no art, or a file with no picture
TABLES_WITH_NO_ART = {
    "dool_wait", "onlycore_000", "st02_03lamp", "st02_toy_001", "st03_guit_018", "st03_rock_007", "st03_rock_018", "st03_bottle_000", "st03_isur_007",
    "st03_juwaki_007", "st03_kan_000", "st11_noise_001", "st14_01cupsel_003", "st14_v01switch_001", "st14_v01telephone_000", "winebottle_wait",
}
TABLES_WITH_NO_ART_IN_ONE_SCRIPT = {("st04-st04_game004_Expand", "st04_nabe_000"), ("st04-st04_game005_Expand", "st04_nabe_000"), ("st15-st15_demo010_Expand", "st04_nabe_000")} | {
    ("st01-st01_game020_Expand", name) for name in ("st01_bed_001", "st01_bicycle_006_00b", "st01_bicycle_009", "st01_cable_000_00a", "st01_flag_001", "st01_rope_001")}
#* the Android scripts give these no art, and other stages have art for tables of the same name
TABLES_WITH_NO_ART_IN_ONE_STAGE = {("st02", "lighter_wait"), ("st14", "table_wait")}


def tables_without_art(scripts_folder):
    missing = {}
    for path in sorted(glob.glob(os.path.join(scripts_folder, "*.lmg"))):
        with open(path, "rb") as source:
            script = chapter_assets.Script(path, source.read())
        name = os.path.basename(path)[:-len(".lmg")]
        drawn = set()
        if os.path.exists(os.path.join(scripts_folder, name + ".motions")):
            with open(os.path.join(scripts_folder, name + ".motions")) as rows:
                drawn = {int(line.split()[1], 16) for line in rows if line.startswith("motion ")}
        for table in script.tables:
            table_name = script.table_name_at(table[0])
            if table_name is not None and table[0] not in drawn:
                missing.setdefault((name, table_name.lower()), table[0])
    return sorted(missing)


def table_problems(missing):
    return ["table %s in %s has no art, though the Android scripts give it some" % (table_name, script_name) for script_name, table_name in missing
            if table_name not in TABLES_WITH_NO_ART and (script_name, table_name) not in TABLES_WITH_NO_ART_IN_ONE_SCRIPT
            and (script_name.split("-")[0], table_name) not in TABLES_WITH_NO_ART_IN_ONE_STAGE]


def ids_with_rows(scripts_folder):
    with open(os.path.join(scripts_folder, "effects.txt")) as rows:
        return {int(line.split()[1]) for line in rows if line.startswith("effect ")}


def spawned_ids(scripts_folder):
    spawned = {}
    for path in sorted(glob.glob(os.path.join(scripts_folder, "*.lmg"))):
        with open(path, "rb") as source:
            script = chapter_assets.Script(path, source.read())
        for effect_id in chapter_assets.spawned_effect_ids(script):
            spawned.setdefault(effect_id, os.path.basename(path))
    return spawned


def problems(spawned, with_rows, known, from_the_cartridge):
    undrawn = set(spawned) - with_rows
    found = []
    if from_the_cartridge & with_rows:
        for effect_id in sorted(from_the_cartridge & undrawn):
            found.append("effect %d (first in %s) has no row, though other effects from the cartridge do" % (effect_id, spawned[effect_id]))
    undrawn = undrawn - from_the_cartridge
    for effect_id in sorted(undrawn - known):
        found.append("effect %d (first in %s) has no row and is not in the README's list of effects that are not drawn" % (effect_id, spawned[effect_id]))
    for effect_id in sorted(known & with_rows):
        found.append("effect %d has a row now, so take it out of this check and the README" % effect_id)
    return found


def main():
    if len(sys.argv) != 2:
        print("usage: check_undrawn_effects.py <set scripts folder>")
        return 2
    found = problems(spawned_ids(sys.argv[1]), ids_with_rows(sys.argv[1]), CLASS_EFFECTS_NOT_PORTED, DRAWN_FROM_THE_CARTRIDGE) + table_problems(tables_without_art(sys.argv[1]))
    for line in found:
        print(line)
    if found:
        return 1
    print("every spawned effect without a row is named: %d ids" % len(CLASS_EFFECTS_NOT_PORTED))
    print("every table without art is one the Android package leaves out: %d names" % len(TABLES_WITH_NO_ART))
    return 0


if __name__ == "__main__":
    sys.exit(main())
