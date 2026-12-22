import argparse
import collections
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import bake_record
import chapter_assets
import packed_file
import script_pack

AHEAD_EXTENSION = ".ahead"
BUNDLE_EXTENSION = ".anims"
MOTIONS_EXTENSION = ".motions"
SCRIPT_EXTENSION = ".lmg"
ART_PLAN_NAME = "art_plan.txt"
ACT_RUNS_MOST = 3


class ReadAheadError(ValueError):
    pass


def read_lines(path):
    with open(path) as source:
        return [line.rstrip("\n") for line in source]


def art_plan_text(timeline_paths):
    """One timeline for the whole game: what each scene draws and plays, and the scenes and acts a player passes on the way.

    An act that runs often in a scene says nothing about how far the player is, so only rare acts stay."""
    visits = []
    for path in timeline_paths:
        for line in read_lines(path):
            tick, _, text = line.partition("\t")
            fields = text.split()
            if len(fields) == 3 and fields[0] == "mark" and fields[1] == "script_begun":
                visits.append([(int(tick), "scene", fields[2])])
            elif len(fields) == 3 and fields[0] == "mark" and visits:
                visits[-1].append((int(tick), "act", fields[2]))
            elif len(fields) == 2 and fields[0] in ("art", "sound", "music") and visits:
                visits[-1].append((int(tick), fields[0], fields[1]))
    lines = []
    for visit in visits:
        runs = collections.Counter(name for _, kind, name in visit if kind == "act")
        lines.extend("%s %d %s\n" % (kind, tick, name) for tick, kind, name in visit if kind != "act" or runs[name] <= ACT_RUNS_MOST)
    return "".join(lines)


def light_names(scripts_folder, script_name):
    """The lights a script makes have no motion table, so no motion row names them."""
    path = os.path.join(scripts_folder, script_name + SCRIPT_EXTENSION)
    if not os.path.exists(path):
        return []
    with open(path, "rb") as source:
        script = chapter_assets.Script(script_name, source.read())
    return [name for name, _, _ in chapter_assets.passing_lights_used(script)]


def shown_animations(scripts_folder, script_name):
    path = os.path.join(scripts_folder, script_name + MOTIONS_EXTENSION)
    rows = [line.split() for line in read_lines(path)] if os.path.exists(path) else []
    names = [fields[2] for fields in rows if len(fields) > 2 and fields[0] == "motion"]
    return list(dict.fromkeys(names + light_names(scripts_folder, script_name)))


def bundle_text(scripts_folder, animation_folder, script_name):
    parts = []
    missing = []
    if not os.path.exists(os.path.join(scripts_folder, script_name + MOTIONS_EXTENSION)):
        return ""
    for name in shown_animations(scripts_folder, script_name):
        animation_path = os.path.join(animation_folder, name + ".anim")
        if not os.path.exists(animation_path):
            missing.append(name)
            continue
        with open(animation_path) as source:
            text = source.read()
        parts.append(text if text.endswith("\n") else text + "\n")
    if missing:
        raise ReadAheadError("%s shows animations this set has not baked: %s. Convert the set again before make read-ahead" % (script_name, ", ".join(missing)))
    return "".join(parts)


def write_bundle(scripts_folder, animation_folder, script_name):
    bundle = bundle_text(scripts_folder, animation_folder, script_name)
    bake_record.write_if_different(os.path.join(scripts_folder, script_name + BUNDLE_EXTENSION), packed_file.packed(bundle.encode("ascii")))
    return bundle


def write_every_bundle(scripts_folder, animation_folder):
    if not os.path.isdir(scripts_folder):
        return []
    names = sorted(path[:-len(MOTIONS_EXTENSION)] for path in os.listdir(scripts_folder) if path.endswith(MOTIONS_EXTENSION))
    for script_name in names:
        write_bundle(scripts_folder, animation_folder, script_name)
    return names


def bundle_problem(scripts_folder, animation_folder, script_name):
    shown = shown_animations(scripts_folder, script_name)
    path = os.path.join(scripts_folder, script_name + BUNDLE_EXTENSION)
    if not os.path.exists(path):
        return "%s has no bundle for %s" % (script_name, ", ".join(shown)) if shown else None
    with open(path, "rb") as source:
        text = packed_file.unpacked(source.read()).decode("ascii")
    held = {line.split()[1] for line in text.splitlines() if line.startswith("animation ")}
    left_out = [name for name in shown if name not in held]
    if left_out:
        return "%s's bundle leaves out %s" % (script_name, ", ".join(left_out))
    try:
        fresh = bundle_text(scripts_folder, animation_folder, script_name)
    except ReadAheadError as error:
        return str(error)
    return None if text == fresh else "%s's bundle differs from the set's animations" % script_name


def bundle_problems(scripts_folder, animation_folder):
    names = sorted({os.path.splitext(name)[0] for name in os.listdir(scripts_folder) if name.endswith((MOTIONS_EXTENSION, SCRIPT_EXTENSION))})
    problems = [bundle_problem(scripts_folder, animation_folder, name) for name in names]
    return len(names), [problem for problem in problems if problem]


def next_scripts_from_cues(cues_path, scripts_folder):
    nexts = {}
    script_name = None
    waiting_for_a_scene = []
    for line in read_lines(cues_path):
        _, _, text = line.partition("\t")
        fields = text.split()
        if len(fields) <= 2 or fields[0] != "mark" or fields[1] != "script_begun":
            continue
        if not os.path.exists(os.path.join(scripts_folder, fields[2] + MOTIONS_EXTENSION)):
            if fields[2] not in waiting_for_a_scene:
                waiting_for_a_scene.append(fields[2])
            continue
        for waiting in waiting_for_a_scene:
            nexts.setdefault(waiting, fields[2])
        waiting_for_a_scene = []
        if script_name is not None and fields[2] != script_name:
            nexts.setdefault(script_name, fields[2])
        script_name = fields[2]
    return nexts


def next_scripts_by_chapter_mark(cues_path, scripts_folder):
    nexts = {}
    chapter_mark = None
    waiting_for_a_scene = []
    for line in read_lines(cues_path):
        _, _, text = line.partition("\t")
        fields = text.split()
        if len(fields) == 2 and fields[0] == "chapter_mark":
            chapter_mark = int(fields[1])
            continue
        if len(fields) <= 2 or fields[0] != "mark" or fields[1] != "script_begun":
            continue
        if not os.path.exists(os.path.join(scripts_folder, fields[2] + MOTIONS_EXTENSION)):
            if chapter_mark is not None:
                waiting_for_a_scene.append((fields[2], chapter_mark))
            continue
        for waiting, mark in waiting_for_a_scene:
            nexts.setdefault(waiting, {}).setdefault(mark, fields[2])
        waiting_for_a_scene = []
    return nexts


def ahead_text(next_script=None, next_by_mark=None):
    lines = ["next %s\n" % next_script] if next_script else []
    lines.extend("next_for %d %s\n" % (mark, scene) for mark, scene in sorted((next_by_mark or {}).items()))
    return "".join(lines)


def main():
    parser = argparse.ArgumentParser(description="Writes the animation bundles, each script's next scene and the whole game's art plan.")
    parser.add_argument("cues", help="cues file from script_replay --auto-paced --cues")
    parser.add_argument("scripts_folder", help="baked scripts folder")
    parser.add_argument("animation_folder", help="baked animations folder")
    parser.add_argument("timelines", nargs="*", help="art_timeline --record outputs, in game order; without them the art plan stays as it is")
    arguments = parser.parse_args()
    nexts = next_scripts_from_cues(arguments.cues, arguments.scripts_folder)
    nexts_by_mark = next_scripts_by_chapter_mark(arguments.cues, arguments.scripts_folder)
    scenes = set(path[:-len(MOTIONS_EXTENSION)] for path in os.listdir(arguments.scripts_folder) if path.endswith(MOTIONS_EXTENSION))
    for script_name in sorted(scenes | set(nexts)):
        marks = None if script_name in scenes else nexts_by_mark.get(script_name)
        bake_record.write_if_different(os.path.join(arguments.scripts_folder, script_name + AHEAD_EXTENSION), ahead_text(nexts.get(script_name), marks).encode("ascii"))
        if script_name in scenes:
            bundle = write_bundle(arguments.scripts_folder, arguments.animation_folder, script_name)
            print("bundle %s: %d animations" % (script_name, bundle.count("animation ")))
    if arguments.timelines:
        plan = art_plan_text(arguments.timelines)
        bake_record.write_if_different(os.path.join(arguments.scripts_folder, ART_PLAN_NAME), plan.encode("ascii"))
        print("art plan: %d scenes, %d acts, %d textures, %d sounds, %d songs" % tuple(sum(line.startswith(kind) for line in plan.splitlines()) for kind in ("scene ", "act ", "art ", "sound ", "music ")))
    script_pack.write_pack(arguments.scripts_folder)
    return 0


if __name__ == "__main__":
    sys.exit(main())
