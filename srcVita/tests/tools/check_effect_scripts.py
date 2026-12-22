import os
import re
import struct
import sys

SRC_VITA = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(SRC_VITA, "tools", "assets"))

import effect_file
import effect_movies
import pack_files

APK = os.path.join(SRC_VITA, "..", "extracted", "remaster_apk")
RESOURCE_LIST = os.path.join(APK, "GTPD_ANDROID_Release.list")
#* the core swap's sheet is drawn at one cell a tick and its movie is not
SHEETS_THAT_KEEP_THEIR_OWN_TIME = ("coreactionexchangecore",)
TABLES_HEADER = os.path.join(SRC_VITA, "include", "script_tables.h")
MOVIE_PATH = re.compile(r"charfiles/3d/05_effect/([^/]+)/23_\1\.user\.2$")


def limit_in_header(name):
    with open(TABLES_HEADER) as header:
        return int(re.search(r"#define %s (\d+)" % name, header.read()).group(1))


def movie_names():
    with open(RESOURCE_LIST, errors="replace") as paths:
        return sorted(set(found.group(1) for found in (MOVIE_PATH.search(line.strip().lower()) for line in paths) if found))


def main():
    packs = pack_files.PackSet(APK)
    jump_limit = limit_in_header("SCRIPT_FX_JUMP_MAX")
    status_limit = limit_in_header("SCRIPT_FX_STATUS_MAX")
    failures = []
    unreadable = 0
    with_jumps = []
    jump_rows = 0
    names = movie_names()
    for name in names:
        try:
            user_bytes = packs.read(effect_movies.USER_PATH % (name, name))
            effect = effect_file.read_effect(user_bytes)
            timeline = effect_file.read_timeline(user_bytes)
        except (ValueError, LookupError, StopIteration, struct.error):
            unreadable += 1
            continue
        main_sprite = next(sprite for sprite in timeline["sprites"] if sprite["sprite_id"] == 0)
        frame_count = len(effect["frames"])
        frames_not_described = [script["frame"] for script in main_sprite["scripts"] if script["rows"] is effect_file.UNRESOLVED]
        if frames_not_described:
            failures.append("%s: the scripts on movie frames %r branch in a way the converter cannot describe" % (name, frames_not_described))
        for script in main_sprite["scripts"]:
            rows = script["rows"]
            if rows and rows != effect_file.UNRESOLVED and rows[0][0] == effect_file.JUMP_ROLL_AND_SIDE:
                targets = {row["target"] for row in effect["jumps"] if row["condition"] == effect_file.JUMP_ROLL_AND_SIDE}
                if len(targets) != len(rows) or effect["after_last"] != "end":
                    failures.append("%s lost a burst or loops after its last burst" % name)
        movie_length = len(main_sprite["frames"])
        if frame_count > movie_length and frame_count % movie_length and name not in SHEETS_THAT_KEEP_THEIR_OWN_TIME:
            failures.append("%s: %d baked frames do not divide over its %d movie frames, so it plays at the wrong speed" % (name, frame_count, movie_length))
        for jump in effect["jumps"]:
            if not 0 <= jump["frame"] < frame_count or not (jump["target"] == effect_file.FALL_THROUGH or 0 <= jump["target"] < frame_count):
                failures.append("%s: jump %r points outside its %d frames" % (name, jump, frame_count))
        for status, frame in effect["statuses"].items():
            if not 0 <= frame < frame_count:
                failures.append("%s: status %d starts at frame %d of %d" % (name, status, frame, frame_count))
            if status >= status_limit:
                failures.append("%s: status %d does not fit SCRIPT_FX_STATUS_MAX %d" % (name, status, status_limit))
        if not any(frame["quads"] for frame in effect["frames"]):
            failures.append("%s: every one of its %d frames is blank" % (name, frame_count))
        if effect["finish"] is not None and not 0 <= effect["finish"][0] <= effect["finish"][1] < frame_count:
            failures.append("%s: finishes on frames %r of %d" % (name, effect["finish"], frame_count))
        loop_end = effect["frame_count"]
        loops_early = effect["after_last"] == "loop" and effect["loop_start"] is not None and effect["loop_start"] < loop_end < frame_count
        if loops_early and not effect["jumps"]:
            failures.append("%s: loops at frame %d of %d with no jump, so frames after the loop play" % (name, loop_end, frame_count))
        if effect["after_last"] == "loop" and effect["loop_start"] is not None and not any(frame["quads"] for frame in effect["frames"][effect["loop_start"]:loop_end]):
            failures.append("%s: loops on frames %d to %d, which draw nothing, so it never ends" % (name, effect["loop_start"], loop_end - 1))
        if effect["jumps"]:
            with_jumps.append("%s(%d)" % (name, len(effect["jumps"])))
            jump_rows += len(effect["jumps"])
    if jump_rows > jump_limit:
        failures.append("%d jump rows across all movies do not fit SCRIPT_FX_JUMP_MAX %d" % (jump_rows, jump_limit))
    if not with_jumps:
        failures.append("no movie has jump rows, so the script reader found nothing")
    print("movies", len(names), "unreadable", unreadable, "jump rows", jump_rows)
    print("movies with jumps:", " ".join(with_jumps))
    for failure in failures:
        print("FAIL", failure)
    print("ok" if not failures else "failed")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
