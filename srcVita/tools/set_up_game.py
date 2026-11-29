import argparse
import importlib.util
import os
import shutil
import subprocess
import sys
import threading
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "assets"))

import android_package

TOOLS_FOLDER = os.path.dirname(os.path.abspath(__file__))
SRC_VITA_FOLDER = os.path.dirname(TOOLS_FOLDER)
REPOSITORY_FOLDER = os.path.dirname(SRC_VITA_FOLDER)
APK_FOLDER = os.path.join(REPOSITORY_FOLDER, "extracted", "remaster_apk")
DEFAULT_DS_ROM = os.path.join(REPOSITORY_FOLDER, "extracted", "ds_rom", "game.nds")
SET_NAME = "game"
DS_SET_NAME = "game_ds"
OUTPUT_FOLDER = os.path.join(REPOSITORY_FOLDER, "extracted", "vita_assets", SET_NAME)
DS_OUTPUT_FOLDER = os.path.join(REPOSITORY_FOLDER, "extracted", "vita_assets", DS_SET_NAME)
DEVICE_FOLDERS = {SET_NAME: "ux0:data/ghosttrick/assets/", DS_SET_NAME: "ux0:data/ghosttrick/assets_ds/"}
TEXT_KEY_PATH = os.path.join(APK_FOLDER, "text_key.bin")
TABLES_PATH = os.path.join(APK_FOLDER, "remaster_tables.json")
LIBRARY_PATH = os.path.join(APK_FOLDER, "libruntime.so")
DEFAULT_VITASDK = "/usr/local/vitasdk"
PACK_NAMES = ("re_chunk_000.pak", "data01", "data02")
LIBRARY_MEMBER = "lib/arm64-v8a/libruntime.so"
COPY_CHUNK_BYTES = 4 * 1024 * 1024
BAR_WIDTH = 30
REDRAW_SECONDS = 0.2
TAIL_LINES_ON_FAILURE = 20
STATUS_WIDTH = 100
STAGES = (
    "Check the tools",
    "Copy the game files out of the Android package",
    "Find the text key and, with no cartridge, the game tables",
    "Build the converter",
    "Convert the cartridge's art, the remaster's, or both",
    "Plan the loading",
    "Build the package",
    "Copy everything to the Vita",
)


class SetupFailed(Exception):
    pass


def is_terminal():
    return sys.stdout.isatty()


def show(text, end="\n"):
    sys.stdout.write(text + end)
    sys.stdout.flush()


def show_status(text):
    if is_terminal():
        show("\r\033[K" + text[:STATUS_WIDTH], end="")


def finish_status(text):
    if is_terminal():
        show("\r\033[K" + text)
    else:
        show(text)


def stage_header(number, detail=""):
    show("")
    show("[%d/%d] %s%s" % (number, len(STAGES), STAGES[number - 1], (" - " + detail) if detail else ""))


def size_text(byte_count):
    for unit, size in (("GB", 1 << 30), ("MB", 1 << 20), ("KB", 1 << 10)):
        if byte_count >= size:
            return "%.1f %s" % (byte_count / size, unit)
    return "%d B" % byte_count


def bar_text(done, total, started):
    share = done / total if total else 1.0
    filled = int(BAR_WIDTH * share)
    elapsed = time.time() - started
    rate = done / elapsed if elapsed > 0 else 0
    return "  [%s%s] %3d%%  %s of %s  %s/s" % ("#" * filled, "." * (BAR_WIDTH - filled), int(share * 100), size_text(done), size_text(total), size_text(int(rate)))


COMMANDS = ("make", "clang", "magick", "ffmpeg")


def check_tools():
    missing = [name for name in COMMANDS if shutil.which(name) is None]
    if importlib.util.find_spec("numpy") is None:
        missing.append("Python's numpy")
    if missing:
        raise SetupFailed("install these first: " + ", ".join(missing))
    formats = subprocess.run(["magick", "-list", "format"], capture_output=True, text=True).stdout
    if "OTF" not in formats:
        raise SetupFailed("ImageMagick has no FreeType support: magick -list format shows no OTF line")
    show("  make, clang, ffmpeg, numpy and magick with FreeType are installed")


def packs_already_copied():
    return all(os.path.exists(os.path.join(APK_FOLDER, name)) for name in PACK_NAMES)


def copy_packs(apk_paths):
    """Copies the three packs and the game's library out of every file given, so later stages need only extracted/."""
    wanted = [name for name in PACK_NAMES if not os.path.exists(os.path.join(APK_FOLDER, name))]
    if not os.path.exists(LIBRARY_PATH):
        wanted.append(LIBRARY_MEMBER)
    try:
        with android_package.open_packages(apk_paths, APK_FOLDER) as packages:
            members = android_package.find_members(packages, wanted)
            copy_members(members)
    except android_package.PackageError as error:
        raise SetupFailed(str(error)) from None


def copy_members(members):
    total = sum(info.file_size for _, info in members.values())
    done = 0
    started = time.time()
    last_redraw = 0.0
    os.makedirs(APK_FOLDER, exist_ok=True)
    for member, (package, info) in members.items():
        target = LIBRARY_PATH if member == LIBRARY_MEMBER else os.path.join(APK_FOLDER, member)
        partial = target + ".part"
        with package.archive.open(info) as source, open(partial, "wb") as output:
            while True:
                chunk = source.read(COPY_CHUNK_BYTES)
                if not chunk:
                    break
                output.write(chunk)
                done = done + len(chunk)
                if time.time() - last_redraw >= REDRAW_SECONDS:
                    show_status(bar_text(done, total, started) + "  " + os.path.basename(target))
                    last_redraw = time.time()
        os.replace(partial, target)
    finish_status(bar_text(total, total, started))


def run_with_progress(command, label, environment=None):
    lines = []
    process = subprocess.Popen(command, cwd=REPOSITORY_FOLDER, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace", env=environment)

    def read_output():
        for line in process.stdout:
            lines.append(line.rstrip("\n"))

    reader = threading.Thread(target=read_output, daemon=True)
    reader.start()
    started = time.time()
    spinner = "|/-\\"
    turn = 0
    while process.poll() is None:
        latest = lines[-1].strip() if lines else ""
        show_status("  %s %s  %ds  %s" % (spinner[turn % len(spinner)], label, int(time.time() - started), latest))
        turn = turn + 1
        time.sleep(REDRAW_SECONDS)
    reader.join()
    seconds = time.time() - started
    if process.returncode != 0:
        finish_status("  %s failed after %ds" % (label, int(seconds)))
        for line in lines[-TAIL_LINES_ON_FAILURE:]:
            show("    " + line)
        raise SetupFailed(label + " failed")
    finish_status("  %s done in %ds" % (label, int(seconds)))
    return lines


def find_text_key():
    run_with_progress([sys.executable, "-I", os.path.join(TOOLS_FOLDER, "assets", "extract_text_key.py"), LIBRARY_PATH], "searching the package")


def read_tables():
    run_with_progress([sys.executable, "-I", os.path.join(TOOLS_FOLDER, "assets", "remaster_tables.py"), "--package", LIBRARY_PATH, "--apk-folder", APK_FOLDER], "reading the game tables")


def convert(ds_rom):
    source = ["--ds-rom", ds_rom] if ds_rom is not None else ["--apk-only"]
    lines = run_with_progress([sys.executable, "-I", os.path.join(TOOLS_FOLDER, "assets", "convert_assets.py"), "--set", SET_NAME, "--output", OUTPUT_FOLDER] + source, "converting the remaster's art")
    show_summary(lines)


def convert_ds_set(ds_rom):
    lines = run_with_progress([sys.executable, "-I", os.path.join(TOOLS_FOLDER, "assets", "convert_assets.py"), "--set", SET_NAME, "--art", "ds", "--output", DS_OUTPUT_FOLDER, "--ds-rom", ds_rom], "converting the cartridge's art")
    show_summary(lines)


def show_summary(lines):
    for line in lines:
        if line.startswith(("textures:", "music:", "sounds:", "scripts:", "talk:", "ds set:")):
            show("    " + line)


def vitasdk_folder():
    folder = os.environ.get("VITASDK", DEFAULT_VITASDK)
    return folder if os.path.isdir(os.path.join(folder, "bin")) else None


def build_package(folder):
    environment = dict(os.environ)
    environment["VITASDK"] = folder
    environment["PATH"] = os.path.join(folder, "bin") + os.pathsep + environment.get("PATH", "")
    run_with_progress(["make", "-C", "srcVita", "-j8"], "building", environment)
    show("  package: srcVita/build/ghosttrick.vpk")


def apk_is_available(arguments):
    return arguments.apk is not None or (packs_already_copied() and os.path.exists(TEXT_KEY_PATH))


def run_stages(arguments):
    stage_header(1)
    check_tools()

    with_apk = apk_is_available(arguments)
    with_rom = os.path.exists(arguments.ds_rom)
    if not with_rom and not with_apk:
        raise SetupFailed("no DS ROM at %s and no Android package; name your own USA cartridge dump with --ds-rom, your Android package with --apk, or both" % arguments.ds_rom)
    if not with_apk:
        stage_header(2, "no Android package given, so only the cartridge's own art is built")
        stage_header(3, "no Android package given, skipped")
    else:
        needs_library = not os.path.exists(TEXT_KEY_PATH) or not os.path.exists(TABLES_PATH)
        if packs_already_copied() and (os.path.exists(LIBRARY_PATH) or not needs_library):
            stage_header(2, "already in extracted/remaster_apk, skipped")
        elif arguments.apk is None:
            raise SetupFailed("the game's library was never copied out of the Android package; name it again with --apk")
        else:
            stage_header(2)
            copy_packs(arguments.apk)
        if os.path.exists(TEXT_KEY_PATH):
            stage_header(3, "already found, skipped")
        else:
            stage_header(3)
            find_text_key()
        if not os.path.exists(TABLES_PATH):
            read_tables()

    stage_header(4)
    run_with_progress(["make", "-C", "srcVita/tools/assets"], "building the converter")

    stage_header(5, "" if with_rom else "no DS ROM, so the remaster's scripts are compiled from the Android package")
    sets = []
    if with_rom:
        convert_ds_set(arguments.ds_rom)
        sets.append(DS_SET_NAME)
    if with_apk:
        convert(arguments.ds_rom if with_rom else None)
        sets.append(SET_NAME)

    stage_header(6)
    for set_name in sets:
        run_with_progress(["make", "-C", "srcVita", "read-ahead", "PLAN_SET=" + set_name, "PLAN_DESCRIPTION=" + SET_NAME], "replaying the game for " + set_name)

    folder = vitasdk_folder()
    if folder is None:
        stage_header(7, "VitaSDK not found, skipped")
    else:
        stage_header(7)
        build_package(folder)

    stage_header(8)
    show("  install srcVita/build/ghosttrick.vpk with VitaShell")
    for set_name in sets:
        show("  copy what is inside extracted/vita_assets/%s to %s" % (set_name, DEVICE_FOLDERS[set_name]))


def main():
    parser = argparse.ArgumentParser(description="Prepares everything the Vita app needs from your own copies of the game, in one go.")
    parser.add_argument("--apk", action="append", help="your copy of the remaster's Android package, for the remastered art: an APK, a .xapk, .apks or .apkm bundle, or a folder of split APKs; give it more than once for several split APKs. Without it only the cartridge's own art is built")
    parser.add_argument("--ds-rom", default=DEFAULT_DS_ROM, help="your own dump of the USA DS cartridge (game code BGTE); without it the remaster's art is built from the Android package alone")
    arguments = parser.parse_args()
    started = time.time()
    try:
        run_stages(arguments)
    except SetupFailed as failure:
        show("")
        show("Stopped: " + str(failure))
        return 1
    except KeyboardInterrupt:
        show("")
        show("Stopped by you. Running it again carries on from where it stopped.")
        return 130
    show("")
    show("Finished in %ds." % int(time.time() - started))
    return 0


if __name__ == "__main__":
    sys.exit(main())
