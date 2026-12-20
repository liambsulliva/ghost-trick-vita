import argparse
import collections
import concurrent.futures
import json
import os
import shutil
import signal
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import asset_writers
import audio_file
import bake_record
import bubble_art
import cartridge_effects
import class_movies
import ds_backdrops
import ds_effect_movies
import ds_movies
import ds_music
import ds_rom
import ds_languages
import ds_rooms
import ds_set
import ds_sounds
import effect_movies
import effect_pieces
import frame_layout
import hud_art
import languages
import message_file
import narration
import pack_files
import page_tiles
import output_folders
import pause_art
import read_ahead
import remaster_scripts
import remaster_tables
import route_pacing
import script_assets
import script_pack
import chapter_assets
import death_card
import talk_assets
import texture_encoder
import timeline_file

MOVIE_CODE_FILES = ["convert_assets.py", "texture_encoder.py"]
DS_PLATE_CODE_FILES = ["asset_writers.py", "ds_rooms.py", "texture_encoder.py"]
DS_SET_TEXTURE_FOLDER = "textures"
DS_SET_MUSIC_FOLDER = ds_music.MUSIC_FOLDER
ASSET_TOOLS_FOLDER = os.path.dirname(os.path.abspath(__file__))
SRC_VITA_FOLDER = os.path.dirname(os.path.dirname(ASSET_TOOLS_FOLDER))
REPOSITORY_FOLDER = os.path.dirname(SRC_VITA_FOLDER)
ENCODER_CHANNELS = 2
REMASTERED_ART = "remastered"
ABSENT_TEXTURES_FILE = "absent_textures.txt"
DS_ART = "ds"
DEFAULT_APK_FOLDER = os.path.join(REPOSITORY_FOLDER, "extracted", "remaster_apk")
DEFAULT_DS_ROM_PATH = os.path.join(REPOSITORY_FOLDER, "extracted", "ds_rom", "game.nds")
TEXTURE_TOOL_PATH = os.path.join(SRC_VITA_FOLDER, "build", "tools", "texture_tool")
FORMAT_NAMES = {asset_writers.FORMAT_RGBA8888: "RGBA8888", asset_writers.FORMAT_DXT5: "DXT5", asset_writers.FORMAT_DXT1: "DXT1"}
OUTPUT_FOLDER_NAMES = output_folders.NAMES
ANIMATION_FOLDER_NAME = "animations"
TEXTURE_CODE_FILES = ["asset_writers.py", "astc_decode.c", "astc_decode.h", "etc_decode.c", "etc_decode.h", "texture_encoder.py", "texture_tool.c"]
COMPOSED_CODE_FILES = TEXTURE_CODE_FILES + ["bubble_art.py"]
TEXT_CODE_FILES = ["asset_writers.py", "chapter_assets.py", "font_file.py", "line_renderer.py", "message_cues.py", "message_file.py", "message_sounds.py", "narration.py", "own_labels.py", "talk_assets.py", "texture_encoder.py"]
WORK_FOLDER_PREFIX = "ghost_trick_convert_"
OLD_WORK_FOLDER_SECONDS = 3600
EXIT_CODE_BASE_FOR_SIGNALS = 128
STOP_SIGNALS = (signal.SIGINT, signal.SIGTERM, signal.SIGHUP)

stop_signal_number = None


class ConversionFailed(ValueError):
    def __init__(self, failures):
        super().__init__("; ".join(name + ": " + reason for name, reason in failures))
        self.failures = failures


def load_set_description(set_name):
    path = set_name if os.path.isfile(set_name) else os.path.join(ASSET_TOOLS_FOLDER, set_name + ".json")
    with open(path, "r", encoding="ascii") as source:
        return json.load(source)


def load_timelines(packs, animations):
    timelines = {}
    for animation in animations:
        path = animation["timeline"]
        if path not in timelines:
            timelines[path] = timeline_file.decode_timeline(packs.read(path))
    without_art = sorted(os.path.basename(path).split(".")[0] for path, timeline in timelines.items() if timeline["records_without_art"])
    if without_art:
        print("timelines with records on no art page: %d (%s)" % (len(without_art), ", ".join(without_art)))
    return timelines


def add_atlas_page_jobs(jobs, animations, timelines, played_by_tables=()):
    crops = {}
    for animation in animations:
        timeline = timelines[animation["timeline"]]
        ds_frames = None if animation["name"] in played_by_tables else animation.get("ds_frames")
        frame_layout.add_used_cells_to_crops(crops, timeline, ds_frames)
        for record in frame_layout.select_records(timeline, ds_frames):
            if frame_layout.record_draws_art(timeline, record):
                logical_path = timeline["pages"][record["page"]]
                name = frame_layout.texture_name_for(logical_path)
                jobs[name] = {"name": name, "source": frame_layout.pack_path_for(logical_path), "may_tile": True}
    for name, crop in crops.items():
        jobs[name]["crop"] = list(crop)
    return crops


def add_plate_jobs(jobs, plates, soul_ramp, ghost_ramps=None):
    for plate in plates:
        jobs[plate["name"]] = {"name": plate["name"], "source": plate["source"]}
        if "soul_plate" in plate:
            jobs[plate["soul_plate"]] = {"name": plate["soul_plate"], "source": plate["source"], "soul_ramp": soul_ramp}
        for ghost, name in plate.get("ghost_plates", {}).items():
            ramp = {key: value for key, value in (ghost_ramps or {})[ghost].items() if key != "commands"}
            jobs[name] = {"name": name, "source": plate["source"], "soul_ramp": ramp}


GHOST_HUE_TURNS = {"missile": 120, "boss": 240}


def add_screen_texture_jobs(jobs, screen_textures):
    for texture in screen_textures:
        job = {key: value for key, value in texture.items() if key != "ghost_variants"}
        jobs[texture["name"]] = job
        if texture.get("ghost_variants"):
            for ghost, degrees in GHOST_HUE_TURNS.items():
                name = texture["name"] + "-" + ghost
                jobs[name] = dict(job, name=name, hue_turn=degrees)


def bake_movie_frames(packs, record, movie):
    with tempfile.TemporaryDirectory() as work_folder:
        return bake_movie_frames_in(packs, work_folder, record, movie)


def bake_movie_frames_in(packs, work_folder, record, movie):
    source = packs.read(class_movies.movie_path(movie["file"]))
    source_path = os.path.join(work_folder, movie["name"] + ".mov")
    with open(source_path, "wb") as output:
        output.write(source)
    width = movie["width"]
    height = movie["height"]
    frames = subprocess.run(["ffmpeg", "-v", "error", "-i", source_path, "-vf", "fps=%d,scale=%d:%d:in_color_matrix=bt709" % (movie["fps"], width, height), "-f", "rawvideo", "-pix_fmt", "rgba", "-"], capture_output=True, check=True).stdout
    os.remove(source_path)
    code = bake_record.code_fingerprint(MOVIE_CODE_FILES)
    frame_size = width * height * 4
    results = []
    for index in range(len(frames) // frame_size):
        name = "movie_%s_%03d" % (movie["name"], index)
        relative_path = "textures/" + name + ".gtex"
        pixels = frames[index * frame_size:(index + 1) * frame_size]
        key = record.key_for(code, {"width": width, "height": height}, pixels)
        gtex_bytes = record.read_if_current(relative_path, key)
        if gtex_bytes is None:
            blocks = texture_encoder.encode_rgba(work_folder, name, width, height, pixels, "dxt1")
            gtex_bytes = asset_writers.gtex_bytes(width, height, asset_writers.FORMAT_DXT1, blocks)
            record.store(relative_path, key, gtex_bytes)
        results.append(bake_record.result_of_own_size(name, gtex_bytes))
    movie["frames"] = len(results)
    return results


def code_fingerprint_with_magick(file_names):
    magick_version = subprocess.run(["magick", "-version"], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL).stdout
    return bake_record.code_fingerprint(file_names, magick_version.decode("utf-8", "replace"))


def texture_code_fingerprint():
    return code_fingerprint_with_magick(TEXTURE_CODE_FILES)


def effect_code_fingerprint():
    return code_fingerprint_with_magick(TEXTURE_CODE_FILES + ["effect_pieces.py"])


def encode_effect_page(work_folder, name, tex_bytes, width, height):
    return texture_encoder.convert_tex_to_gtex(TEXTURE_TOOL_PATH, work_folder, name, tex_bytes, width, height)[0]


def composed_code_fingerprint():
    return code_fingerprint_with_magick(COMPOSED_CODE_FILES)


def text_code_fingerprint():
    return code_fingerprint_with_magick(TEXT_CODE_FILES)


def size_for_job(job, source_size):
    if "width" in job:
        return job["width"], job["height"]
    if "crop" in job:
        return frame_layout.target_size(job["crop"][2], job["crop"][3])
    return frame_layout.target_size(source_size[0], source_size[1])


def convert_one_texture(packs, work_folder, job, record, code):
    tex_bytes = packs.read(job["source"])
    source_size = texture_encoder.read_tex_size(tex_bytes)
    width, height = size_for_job(job, source_size)
    relative_path = "textures/" + job["name"] + ".gtex"
    settings = {"width": width, "height": height, "crop": job.get("crop")}
    if "soul_ramp" in job:
        settings["soul_ramp"] = job["soul_ramp"]
    if "flat_color" in job:
        settings["flat_color"] = job["flat_color"]
    if "hue_turn" in job:
        settings["hue_turn"] = job["hue_turn"]
    key = record.key_for(code, settings, tex_bytes)
    if job.get("may_tile") and page_tiles.needs_tiles(width, height):
        return convert_tiled_page(work_folder, job, record, key, tex_bytes, source_size, width, height)
    gtex_bytes = record.read_if_current(relative_path, key)
    if gtex_bytes is None:
        gtex_bytes, _ = texture_encoder.convert_tex_to_gtex(TEXTURE_TOOL_PATH, work_folder, job["name"], tex_bytes, width, height, job.get("crop"), job.get("soul_ramp"), flat_color=job.get("flat_color"), hue_turn=job.get("hue_turn"))
        record.store(relative_path, key, gtex_bytes)
    return [bake_record.texture_result(job["name"], source_size, gtex_bytes)]


def convert_tiled_page(work_folder, job, record, key, tex_bytes, source_size, width, height):
    tiles = page_tiles.tile_layout(job["name"], width, height)
    stored = [record.read_if_current("textures/" + tile["name"] + ".gtex", key) for tile in tiles]
    if any(data is None for data in stored):
        page_gtex, _ = texture_encoder.convert_tex_to_gtex(TEXTURE_TOOL_PATH, work_folder, job["name"], tex_bytes, width, height, job.get("crop"), job.get("soul_ramp"), flat_color=job.get("flat_color"))
        stored = []
        for tile in tiles:
            tile_gtex = page_tiles.cut_gtex(page_gtex, tile["left"], tile["top"], tile["right"], tile["bottom"])
            record.store("textures/" + tile["name"] + ".gtex", key, tile_gtex)
            stored.append(tile_gtex)
    results = []
    for tile, data in zip(tiles, stored):
        result = bake_record.texture_result(tile["name"], source_size, data)
        result["page"] = {"name": job["name"], "width": width, "height": height, "left": tile["left"], "top": tile["top"], "draw": tile["draw"]}
        results.append(result)
    return results


def convert_all_textures(packs, jobs, work_folder, record):
    code = texture_code_fingerprint()
    results = []
    failures = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=os.cpu_count()) as pool:
        futures = {job["name"]: pool.submit(convert_one_texture, packs, work_folder, job, record, code) for job in jobs.values()}
        try:
            for name, future in futures.items():
                try:
                    outcome = future.result()
                    results.extend(outcome if isinstance(outcome, list) else [outcome])
                except Exception as error:
                    failures.append((name, str(error)))
        except BaseException:
            for future in futures.values():
                future.cancel()
            raise
    return results, failures


def convert_composed_textures(packs, descriptions, work_folder, record):
    code = composed_code_fingerprint() if descriptions else None
    results = []
    failures = []
    for description in descriptions:
        try:
            results.append(bubble_art.bake_composed_texture(packs, TEXTURE_TOOL_PATH, work_folder, description, record, code))
        except Exception as error:
            failures.append((description["name"], str(error)))
    return results, failures


def convert_hud_sheet(packs, set_description, work_folder, record):
    hud = set_description.get("hud")
    if hud is None:
        return []
    fonts = narration.TextFonts(packs, work_folder)
    code = code_fingerprint_with_magick(TEXT_CODE_FILES + ["hud_art.py"])
    return [hud_art.bake_hud_sheet(fonts, work_folder, record, code, hud["label_font"], hud["key_font"], hud.get("words")), hud_art.bake_hud_disc(work_folder, record, code)]


def convert_pause_art(packs, set_description, record, table_texts, timelines, crops, text_key):
    pause = set_description.get("pause")
    if pause is None:
        return {}, []
    code = code_fingerprint_with_magick(TEXT_CODE_FILES + ["pause_art.py", "pause_people.py", "pause_clock.py", "frame_layout.py", "hud_art.py"])
    work_folder = tempfile.mkdtemp(prefix=WORK_FOLDER_PREFIX)
    try:
        return pause_art.bake_pause_art(packs, TEXTURE_TOOL_PATH, work_folder, record, code, pause, set_description.get("animations", []), table_texts, timelines, crops, text_key)
    finally:
        delete_work_folder(work_folder)


def convert_text_textures(packs, set_description, messages, work_folder, record):
    code = text_code_fingerprint() if narration.set_uses_text(set_description) else None
    return narration.bake_text_textures(packs, set_description, messages, work_folder, record, code)


def language_art_jobs(base_set, localized):
    base_sources = {texture["name"]: texture.get("source") for texture in base_set.get("screen_textures", [])}
    jobs = {}
    add_screen_texture_jobs(jobs, [texture for texture in localized.get("screen_textures", []) if texture.get("source") != base_sources.get(texture["name"])])
    return jobs


def convert_death_card_line(packs, set_description, text_key, work_folder, record):
    card = set_description.get("death_card")
    if card is None or text_key is None:
        return []
    code = code_fingerprint_with_magick(TEXT_CODE_FILES + ["death_card.py", "ui_clips.py"])
    return death_card.bake_card_line(packs, narration.TextFonts(packs, work_folder), work_folder, record, code, card, text_key)


def convert_language(packs, base_set, base_language, language, text_key, ds_rom_path, output_folder, record, base, tables):
    localized = languages.localized_set(base_set, base_language, language)
    chapter_assets.use_language_text(localized, ds_rom_path, base_language["ds"], language.get("system_lines", {}))
    key = languages.language_key(text_key, language)
    language_record = languages.LanguageRecord(record, language)
    messages = narration.read_text_messages(packs, localized, key)
    work_folder = tempfile.mkdtemp(prefix=WORK_FOLDER_PREFIX)
    try:
        narration_lines, text_results, failures = convert_text_textures(packs, localized, messages, work_folder, language_record)
        all_oval_descriptions, localized_balloons = bubble_art.sized_oval_descriptions(localized, {result["name"]: (result["width"], result["height"]) for result in text_results}, narration.lines_of_bubbles(localized, messages))
        oval_descriptions = [entry for entry in all_oval_descriptions if entry["name"] not in base["texture_sizes"]]
        oval_results, oval_failures = convert_composed_textures(packs, oval_descriptions, work_folder, language_record)
        talk_files, talk_results, talk_failures, _ = talk_assets.bake_talk(packs, localized, key, work_folder, language_record, text_code_fingerprint(), talk_assets.FONT_TEXTURE + "_" + language["code"])
        hud_results = convert_hud_sheet(packs, localized, work_folder, language_record) + convert_death_card_line(packs, localized, key, work_folder, language_record)
        art_results, art_failures = convert_all_textures(packs, language_art_jobs(base_set, localized), work_folder, language_record)
    finally:
        delete_work_folder(work_folder)
    failures = [(language["code"] + " " + name, reason) for name, reason in failures + oval_failures + talk_failures + art_failures]
    pause_files, pause_results = convert_pause_art(packs, localized, language_record, tables["table_texts"], tables["timelines"], tables["crops"], key)
    if ds_rom_path is None:
        script_assets.bake_remaster_language_cues(localized, packs, key, language_record)
    elif language["ds"] != base_language["ds"]:
        script_assets.bake_language_cues(localized, ds_rom_path, language_record)
    results = text_results + oval_results + talk_results + hud_results + art_results + pause_results
    texture_sizes = dict(base["texture_sizes"])
    texture_sizes.update({result["name"]: (result["width"], result["height"]) for result in results})
    files = dict(talk_files)
    files.update(pause_files)
    files.update(script_assets.table_files(dict(localized, script_balloons=localized_balloons), output_folder, tables["motion_lines"], narration_lines, texture_sizes, base["plate_sizes"], list(tables["table_texts"]), talk_assets.talk_texture_names(talk_files)))
    overlay = languages.overlay_files(language, files, base["files"])
    overlay_paths = set(overlay) | language_record.overlay_paths
    overlay[languages.names_path(language)] = languages.names_text(overlay_paths, language).encode("utf-8")
    print("language %s: %d files differ from English" % (language["code"], len(overlay_paths)))
    return overlay, overlay_paths | {languages.names_path(language)} | language_record.same_paths, failures


def convert_other_languages(packs, set_description, text_key, ds_rom_path, output_folder, record, base, tables):
    if not set_description.get("languages") or not narration.set_uses_text(set_description) or text_key is None:
        english_only = languages.list_files(languages.load_languages()[:1])
        return english_only, set(english_only)
    every_language = languages.load_languages(os.path.join(ASSET_TOOLS_FOLDER, set_description["languages"]))
    files = languages.list_files(every_language)
    paths = set(files)
    failures = []
    for language in languages.other_languages(every_language):
        language_files, language_paths, language_failures = convert_language(packs, set_description, every_language[0], language, text_key, ds_rom_path, output_folder, record, base, tables)
        files.update(language_files)
        paths |= language_paths
        failures.extend(language_failures)
    if failures:
        raise ConversionFailed(failures)
    return files, paths


def plate_size_lookup(texture_results, plates):
    plate_names = set(plate["name"] for plate in plates)
    sizes = {}
    for result in texture_results:
        if result["name"] in plate_names:
            sizes[result["name"]] = (result["source_size"][0] / frame_layout.ART_PER_DS_PIXEL, result["source_size"][1] / frame_layout.ART_PER_DS_PIXEL)
    return sizes


def check_texture_names_differ(names):
    seen = set()
    repeated = []
    for name in names:
        if name.lower() in seen:
            repeated.append((name, "another texture has this name"))
        seen.add(name.lower())
    if repeated:
        raise ConversionFailed(repeated)


def ogg_at_playback_rate(stream):
    if stream["rate"] == audio_file.PLAYBACK_RATE:
        return stream["ogg"]
    return subprocess.run(["ffmpeg", "-v", "error", "-f", "ogg", "-i", "-", "-ar", str(audio_file.PLAYBACK_RATE), "-ac", str(ENCODER_CHANNELS), "-c:a", "vorbis", "-strict", "-2", "-q:a", ds_music.ENCODER_QUALITY, "-fflags", "+bitexact", "-flags:a", "+bitexact", "-map_metadata", "-1", "-f", "ogg", "-"], input=stream["ogg"], capture_output=True, check=True).stdout


def read_audio_streams(packs, entries):
    results = []
    for entry in entries:
        asset_writers.check_name(entry["name"])
        stream = audio_file.read_stream(packs.read(entry["source"]), entry["source"])
        results.append({"name": entry["name"], "ogg": ogg_at_playback_rate(stream), "loop_points": audio_file.loop_points_at_playback_rate(stream["loop_points"], stream["rate"])})
    return results


def audio_output_files(music_results, sound_results):
    files = {}
    for result in music_results:
        files["music/" + result["name"] + ".ogg"] = result["ogg"]
        if result["loop_points"] is not None:
            files["music/" + result["name"] + ".loop"] = audio_file.loop_text(result["loop_points"], result["ogg"]).encode("ascii")
    for result in sound_results:
        files["sounds/" + result["name"] + ".ogg"] = result["ogg"]
        if result["loop_points"] is not None:
            files["sounds/" + result["name"] + ".loop"] = audio_file.loop_text(result["loop_points"], result["ogg"]).encode("ascii")
    return files


def ds_music_output_files(set_description, rom_path, music_results, record):
    section = set_description.get("ds_music")
    if section is None:
        return {}
    if rom_path is None:
        print("DS music left out: an Android-only build has no DS cartridge to read it from")
        return {}
    with ds_rom.DsRom(rom_path) as rom:
        sdat = rom.read_file(section["archive"])
    return ds_music.music_files(section, sdat, music_results, record, set_description.get("scripts", {}).get("music_ids", {}))


def art_sets_of(set_description):
    sets = []
    if set_description.get("plates"):
        sets.append(REMASTERED_ART)
    return sets


def manifest_bytes(set_description, animation_texts):
    background_names = [plate["name"] for plate in set_description.get("plates", [])]
    for texture in set_description.get("screen_textures", []):
        if texture.get("list_as_background"):
            background_names.append(texture["name"])
    return asset_writers.manifest_text([], background_names, list(animation_texts.keys()), art_sets_of(set_description)).encode("ascii")


def make_output_folders(output_folder):
    for folder_name in OUTPUT_FOLDER_NAMES:
        os.makedirs(os.path.join(output_folder, folder_name), exist_ok=True)


def outputs_of_the_read_ahead_step(output_folder):
    scripts_folder = os.path.join(output_folder, script_assets.SCRIPTS_FOLDER)
    if not os.path.isdir(scripts_folder):
        return set()
    return set(script_assets.SCRIPTS_FOLDER + "/" + name for name in os.listdir(scripts_folder) if name.endswith((read_ahead.AHEAD_EXTENSION, read_ahead.BUNDLE_EXTENSION)) or name in (read_ahead.ART_PLAN_NAME, route_pacing.PACING_FILE_NAME, route_pacing.CHAPTER_STARTS_FILE_NAME))


def write_outputs(output_folder, record, texture_results, files, manifest, script_paths, language_paths=()):
    for relative_path, data in files.items():
        bake_record.write_if_different(bake_record.disk_path(output_folder, relative_path), data)
    wanted_paths = set(files) | set("textures/" + result["name"] + ".gtex" for result in texture_results) | set(script_paths) | outputs_of_the_read_ahead_step(output_folder) | {script_assets.SCRIPTS_FOLDER + "/" + script_pack.PACK_FILE_NAME} | set(language_paths)
    bake_record.remove_files_not_listed(output_folder, OUTPUT_FOLDER_NAMES, wanted_paths)
    languages.remove_overlay_files_not_listed(output_folder, wanted_paths)
    read_ahead.write_every_bundle(os.path.join(output_folder, script_assets.SCRIPTS_FOLDER), os.path.join(output_folder, ANIMATION_FOLDER_NAME))
    script_pack.write_pack(os.path.join(output_folder, script_assets.SCRIPTS_FOLDER))
    record.forget_all_except(wanted_paths)
    bake_record.write_if_different(os.path.join(output_folder, "manifest.txt"), manifest)
    bake_record.remove_leftover_temporary_file(os.path.join(output_folder, "manifest.txt"))


def print_summary(record, texture_results, animation_texts, music_results, sound_results):
    totals = {}
    for result in texture_results:
        format_name = FORMAT_NAMES[result["format"]]
        count, total_bytes = totals.get(format_name, (0, 0))
        totals[format_name] = (count + 1, total_bytes + result["byte_count"])
    print("textures: %d, %d baked, %d unchanged" % (len(texture_results), record.baked_in("textures"), record.reused_in("textures")))
    for format_name in sorted(totals):
        print("  %s: %d files, %d bytes" % (format_name, totals[format_name][0], totals[format_name][1]))
    print("  total: %d bytes" % sum(result["byte_count"] for result in texture_results))
    print("  memory on the Vita: %d bytes" % sum(asset_writers.memory_bytes(result["width"], result["height"], result["format"]) for result in texture_results))
    print("largest textures:")
    largest_first = sorted(texture_results, key=lambda result: result["byte_count"], reverse=True)
    for result in largest_first[:8]:
        print("  %s: %dx%d %s, %d bytes" % (result["name"], result["width"], result["height"], FORMAT_NAMES[result["format"]], result["byte_count"]))
    animation_bytes = sum(len(text) for text in animation_texts.values())
    frame_count = sum(text.count("\nframe ") for text in animation_texts.values())
    print("animations: %d files, %d frames, %d bytes" % (len(animation_texts), frame_count, animation_bytes))
    print("music: %d files, %d bytes" % (len(music_results), sum(len(result["ogg"]) for result in music_results)))
    print("sounds: %d files, %d bytes" % (len(sound_results), sum(len(result["ogg"]) for result in sound_results)))
    if record.baked_in("scripts") + record.reused_in("scripts") > 0:
        print("scripts: %d baked" % record.baked_in("scripts"))


def animation_texts_for(set_description, timelines, crops):
    texts = {}
    for animation in set_description.get("animations", []):
        if animation.get("table_only"):
            continue
        timeline = timelines[animation["timeline"]]
        frames = frame_layout.frames_for_animation(timeline, animation.get("ds_frames"), crops)
        texts[animation["name"]] = asset_writers.anim_text(animation["name"], animation.get("loops", 0), frames)
    return texts


def work_folder_is_old(path, oldest_kept_time):
    try:
        return os.path.getmtime(path) < oldest_kept_time
    except OSError:
        return False


def remove_old_work_folders():
    temp_folder = tempfile.gettempdir()
    oldest_kept_time = time.time() - OLD_WORK_FOLDER_SECONDS
    for name in os.listdir(temp_folder):
        path = os.path.join(temp_folder, name)
        if name.startswith(WORK_FOLDER_PREFIX) and work_folder_is_old(path, oldest_kept_time):
            shutil.rmtree(path, ignore_errors=True)


def delete_work_folder(work_folder):
    try:
        shutil.rmtree(work_folder, ignore_errors=True)
    except SystemExit:
        shutil.rmtree(work_folder, ignore_errors=True)
        raise


def remaster_source(apk_folder):
    logged = collections.Counter()
    return {"apk_folder": apk_folder, "tables": chapter_assets.RemasterTables(remaster_tables.load_tables(apk_folder)), "log": lambda kind, detail: logged.update([kind]), "logged": logged}


def remaster_effect_rows(apk_folder):
    return chapter_assets.RemasterEffectRows(lambda: chapter_assets.RemasterTables(remaster_tables.load_tables(apk_folder)))


def print_remaster_log(remaster):
    if remaster is not None and remaster["logged"]:
        print("left out of the Android scripts: " + ", ".join("%s %d" % item for item in sorted(remaster["logged"].items())))


def convert_set_description(set_description, output_folder, apk_folder, text_key, ds_rom_path=DEFAULT_DS_ROM_PATH):
    remove_old_work_folders()
    packs = pack_files.PackSet(apk_folder)
    remaster = remaster_source(apk_folder) if ds_rom_path is None and "chapter" in set_description else None
    set_description = chapter_assets.expand_set(set_description, packs, ds_rom_path, text_key, remaster, remaster_effect_rows(apk_folder))
    print_remaster_log(remaster)
    set_description = effect_movies.add_to_set(set_description, packs)
    set_description = class_movies.add_to_set(set_description)
    animations = set_description.get("animations", [])
    plates = set_description.get("plates", [])
    timelines = load_timelines(packs, animations)
    jobs = {}
    crops = add_atlas_page_jobs(jobs, animations, timelines, script_assets.folders_played_by_tables(set_description.get("scripts", {}).get("motion_tables", {})))
    atlas_page_names = list(jobs)
    add_plate_jobs(jobs, plates, set_description.get("soul_view", {}).get("ramp"), set_description.get("soul_view", {}).get("ghost_ramps"))
    used_faces = talk_assets.faces_the_set_will_use(packs, set_description, text_key)
    chapter_assets.add_face_textures(set_description, used_faces) if used_faces else None
    add_screen_texture_jobs(jobs, set_description.get("screen_textures", []))
    animation_texts = animation_texts_for(set_description, timelines, crops)
    music_results = read_audio_streams(packs, set_description.get("music", []))
    sound_results = read_audio_streams(packs, set_description.get("sounds", []))
    messages = narration.read_text_messages(packs, set_description, text_key)
    check_texture_names_differ(atlas_page_names + [entry["name"] for entry in plates + set_description.get("screen_textures", []) + set_description.get("composed_textures", [])] + narration.text_texture_names(set_description, messages))
    make_output_folders(output_folder)
    record = bake_record.BakeRecord(output_folder)
    try:
        if remaster is not None:
            script_paths = script_assets.bake_remaster_scripts(set_description, packs, text_key, record)
        else:
            script_paths = script_assets.bake_or_keep_scripts(set_description, ds_rom_path, output_folder, record)
        class_movies.check_every_class_has_a_movie(set_description, output_folder, script_paths)
        work_folder = tempfile.mkdtemp(prefix=WORK_FOLDER_PREFIX)
        try:
            texture_results, failures = convert_all_textures(packs, jobs, work_folder, record)
            effect_results, set_description["effect_movie_text"] = effect_pieces.bake_all(packs, set_description.get("effect_movies_to_bake", []), work_folder, record, effect_code_fingerprint(), encode_effect_page)
            texture_results = texture_results + effect_results
            cartridge_results, cartridge_rows, cartridge_text = cartridge_effects.bake(set_description, packs, ds_rom_path, work_folder, record, TEXTURE_TOOL_PATH)
            set_description = dict(set_description, effects=set_description.get("effects", []) + cartridge_rows, effect_movie_text=set_description["effect_movie_text"] + cartridge_text)
            texture_results = texture_results + cartridge_results
            narration_lines, text_results, text_failures = convert_text_textures(packs, set_description, messages, work_folder, record)
            oval_descriptions, base_balloons = bubble_art.sized_oval_descriptions(set_description, {result["name"]: (result["width"], result["height"]) for result in text_results}, narration.lines_of_bubbles(set_description, messages))
            composed_results, composed_failures = convert_composed_textures(packs, set_description.get("composed_textures", []) + oval_descriptions, work_folder, record)
            talk_files, talk_results, talk_failures, _ = talk_assets.bake_talk(packs, set_description, text_key, work_folder, record, text_code_fingerprint())
            talk_results = talk_results + convert_hud_sheet(packs, set_description, work_folder, record) + convert_death_card_line(packs, set_description, text_key, work_folder, record)
        finally:
            delete_work_folder(work_folder)
        failures = failures + text_failures + composed_failures + talk_failures
        if failures:
            raise ConversionFailed(failures)
        for movie in set_description.get("movies", []):
            talk_results = talk_results + bake_movie_frames(packs, record, movie)
        texture_results = sorted(texture_results + text_results + composed_results + talk_results, key=lambda result: result["name"])
        files = audio_output_files(music_results, sound_results)
        files.update(ds_music_output_files(set_description, ds_rom_path, music_results, record))
        files.update({"animations/" + name + ".anim": text.encode("ascii") for name, text in animation_texts.items()})
        table_texts, motion_lines = script_assets.table_animations(set_description, output_folder, timelines, crops)
        files.update({"animations/" + name + ".anim": text.encode("ascii") for name, text in table_texts.items()})
        pause_files, pause_results = convert_pause_art(packs, set_description, record, table_texts, timelines, crops, text_key)
        files.update(pause_files)
        texture_results = sorted(texture_results + pause_results, key=lambda result: result["name"])
        texture_sizes = {result["name"]: (result["width"], result["height"]) for result in texture_results}
        files.update(talk_files)
        files.update(script_assets.table_files(dict(set_description, script_balloons=base_balloons), output_folder, motion_lines, narration_lines, texture_sizes, plate_size_lookup(texture_results, plates), list(table_texts), talk_assets.talk_texture_names(talk_files)))
        tile_table = page_tiles.table_text(texture_results)
        if tile_table:
            files[page_tiles.TABLE_PATH] = tile_table.encode("ascii")
        base = {"files": dict(files), "texture_sizes": texture_sizes, "plate_sizes": plate_size_lookup(texture_results, plates)}
        tables = {"table_texts": table_texts, "motion_lines": motion_lines, "timelines": timelines, "crops": crops}
        language_files, language_paths = convert_other_languages(packs, set_description, text_key, ds_rom_path, output_folder, record, base, tables)
        files.update(language_files)
        write_outputs(output_folder, record, texture_results, files, manifest_bytes(set_description, animation_texts), list(script_paths), language_paths)
    finally:
        record.save()
    print_summary(record, texture_results, animation_texts, music_results, sound_results)
    narration.print_narration_summary(narration_lines)
    talk_assets.print_talk_summary(talk_files)


class ApkReadRefused(RuntimeError):
    pass


refused_apk_folders = []
AUDITED_FILE_EVENTS = ("open", "os.listdir", "os.scandir")


def path_of_audited_event(args):
    if not args or isinstance(args[0], int) or args[0] is None:
        return None
    return os.path.realpath(os.fsdecode(args[0]))


def refuse_apk_reads_hook(event, args):
    if not refused_apk_folders or event not in AUDITED_FILE_EVENTS:
        return
    path = path_of_audited_event(args)
    if path is None:
        return
    for folder in refused_apk_folders:
        if path == folder or path.startswith(folder + os.sep):
            raise ApkReadRefused("the DS set must read nothing from the APK, but it opened " + path)


def refuse_apk_reads_from(folders):
    if not refused_apk_folders and refuse_apk_reads_hook not in hooks_added:
        sys.addaudithook(refuse_apk_reads_hook)
        hooks_added.append(refuse_apk_reads_hook)
    refused_apk_folders[:] = sorted(set(os.path.realpath(folder) for folder in folders))


def allow_apk_reads():
    refused_apk_folders[:] = []


hooks_added = []


class RomReadRefused(RuntimeError):
    pass


refused_rom_paths = []
ROM_SUFFIX = ".nds"


def refuse_rom_reads_hook(event, args):
    if not refused_rom_paths or event not in AUDITED_FILE_EVENTS:
        return
    path = path_of_audited_event(args)
    if path is not None and (path in refused_rom_paths or path.lower().endswith(ROM_SUFFIX)):
        raise RomReadRefused("the Android-only build must read nothing from the DS cartridge, but it opened " + path)


def refuse_rom_reads(paths):
    if refuse_rom_reads_hook not in hooks_added:
        sys.addaudithook(refuse_rom_reads_hook)
        hooks_added.append(refuse_rom_reads_hook)
    refused_rom_paths[:] = sorted(set(os.path.realpath(path) for path in paths))


def allow_rom_reads():
    refused_rom_paths[:] = []


def convert_ds_set_description(set_description, output_folder, ds_rom_path=DEFAULT_DS_ROM_PATH):
    remove_old_work_folders()
    cartridge = ds_set.Cartridge(ds_rom_path)
    set_description, scripts, arm9, plate_entries, languages, system_line_texts = ds_set.expand(set_description, ds_rom_path, cartridge)
    make_output_folders(output_folder)
    record = bake_record.BakeRecord(output_folder)
    try:
        script_paths = script_assets.bake_or_keep_scripts(set_description, ds_rom_path, output_folder, record)
        soul_view = set_description.get("soul_view", {})
        work_folder = tempfile.mkdtemp(prefix=WORK_FOLDER_PREFIX)
        try:
            plate_paths, plate_names, _ = ds_rooms.bake_plates(set_description["plates"], cartridge.pack_bytes, soul_view.get("ramp"), soul_view.get("ghost_ramps"), work_folder, record, code_fingerprint_with_magick(DS_PLATE_CODE_FILES), None, DS_SET_TEXTURE_FOLDER)
            art = ds_set.bake_art(set_description, scripts, arm9, cartridge, ds_rom_path, record, work_folder)
            set_description, effect_paths = ds_effect_movies.add_to_set(set_description, scripts, arm9, cartridge, record)
            art["texture_paths"] = art["texture_paths"] + effect_paths
            set_description, backdrop_paths = ds_backdrops.add_to_set(set_description, cartridge, record)
            art["texture_paths"] = art["texture_paths"] + backdrop_paths
            set_description, movie_paths = ds_movies.add_to_set(set_description, scripts, arm9, ds_rom_path, record, work_folder)
            art["texture_paths"] = art["texture_paths"] + movie_paths
        finally:
            delete_work_folder(work_folder)
        texture_sizes = dict(ds_set.plate_sizes(set_description["plates"], plate_entries), **art["texture_sizes"])
        files = ds_sounds.sound_files(cartridge.sdat, set_description["sounds"], record)
        music_files, missing_music = ds_music.cartridge_music_files(set_description.get("ds_music", {}), cartridge.sdat, set_description["scripts"]["music_ids"], record, DS_SET_MUSIC_FOLDER)
        if missing_music:
            print("music with no DS sequence: %d (%s)" % (len(missing_music), ", ".join(missing_music[:12])))
        files.update(music_files)
        files.update({"animations/" + name + ".anim": text.encode("ascii") for name, text in art["animation_texts"].items()})
        files.update(art["files"])
        files.update(script_assets.table_files(set_description, output_folder, art["motion_lines"], art["narration_lines"], texture_sizes, texture_sizes, list(art["animation_texts"]), art["talk_textures"]))
        base = {"files": dict(files), "texture_sizes": texture_sizes, "animation_texts": art["animation_texts"], "motion_lines": art["motion_lines"]}
        work_folder = tempfile.mkdtemp(prefix=WORK_FOLDER_PREFIX)
        try:
            language_files, language_paths = ds_languages.bake_overlays(set_description, scripts, arm9, cartridge, ds_rom_path, output_folder, record, work_folder, base)
        finally:
            delete_work_folder(work_folder)
        files.update(language_files)
        files[ABSENT_TEXTURES_FILE] = absent_textures_text(set_description).encode("ascii")
        manifest = asset_writers.manifest_text([], plate_names, [], [DS_ART]).encode("ascii")
        write_outputs(output_folder, record, [], files, manifest, list(script_paths) + plate_paths + art["texture_paths"], language_paths)
    finally:
        record.save()
    print("ds set: %d plates, %d textures, %d animations, %d sounds, %d music tracks" % (len(plate_names), len(art["texture_paths"]), len(art["animation_texts"]), len(set_description["sounds"]), len(music_files) - sum(1 for name in music_files if name.endswith(".loop"))))


def absent_textures_text(set_description):
    names = sorted(set_description.get("ds_absent_textures", {}))
    for name in names:
        asset_writers.check_name(name.rstrip("*"))
    return "".join(name + "\n" for name in names)


def exit_so_the_work_folder_is_deleted(signal_number, _frame):
    global stop_signal_number
    for stop_signal in STOP_SIGNALS:
        signal.signal(stop_signal, signal.SIG_IGN)
    stop_signal_number = signal_number
    sys.exit(EXIT_CODE_BASE_FOR_SIGNALS + signal_number)


def convert_and_report(set_description, arguments):
    try:
        if arguments.art == DS_ART:
            subprocess.run(["make", "-C", ASSET_TOOLS_FOLDER], check=True)
            refuse_apk_reads_from([arguments.apk_folder, DEFAULT_APK_FOLDER])
            try:
                convert_ds_set_description(set_description, arguments.output, arguments.ds_rom)
            finally:
                allow_apk_reads()
            return 0
        text_key = narration.load_text_key(set_description, arguments.apk_folder)
        subprocess.run(["make", "-C", ASSET_TOOLS_FOLDER], check=True)
        if arguments.apk_only:
            refuse_rom_reads([arguments.ds_rom, DEFAULT_DS_ROM_PATH])
            try:
                convert_set_description(set_description, arguments.output, arguments.apk_folder, text_key, None)
            finally:
                allow_rom_reads()
            return 0
        convert_set_description(set_description, arguments.output, arguments.apk_folder, text_key, arguments.ds_rom)
    except (narration.NarrationError, ds_rom.RomRefused, script_assets.ScriptBakeError, ApkReadRefused, RomReadRefused, chapter_assets.ChapterBakeError, remaster_tables.TablesError, remaster_scripts.RemasterScriptError, ds_languages.DsLanguageError) as error:
        print("error: " + str(error), file=sys.stderr)
        return 1
    except ConversionFailed as failed:
        for name, reason in failed.failures:
            print("failed: " + name + ": " + reason, file=sys.stderr)
        return 1
    return 0


def main():
    for stop_signal in STOP_SIGNALS:
        signal.signal(stop_signal, exit_so_the_work_folder_is_deleted)
    parser = argparse.ArgumentParser(description="Converts the remaster's files named by a set description into Vita assets.")
    parser.add_argument("--set", required=True, help="a set description: its name in tools/assets without .json, or a path to a JSON file")
    parser.add_argument("--output", required=True, help="folder to write manifest.txt, textures, animations, scenes, music, sounds and scripts into")
    parser.add_argument("--apk-folder", default=DEFAULT_APK_FOLDER, help="folder holding the remaster's pack files")
    parser.add_argument("--art", choices=[REMASTERED_ART, DS_ART], default=REMASTERED_ART, help="which art set to build: the remaster's, from the APK, or the DS cartridge's alone, which reads nothing from the APK")
    parser.add_argument("--ds-rom", default=DEFAULT_DS_ROM_PATH, help="your own USA DS ROM, read only for a set with a scripts section")
    parser.add_argument("--apk-only", action="store_true", help="build the remaster's art set from the Android package alone: scripts are compiled from the APK and the DS ROM is never opened")
    arguments = parser.parse_args()
    set_description = load_set_description(arguments.set)
    exit_code = convert_and_report(set_description, arguments)
    if stop_signal_number is not None:
        return EXIT_CODE_BASE_FOR_SIGNALS + stop_signal_number
    return exit_code


if __name__ == "__main__":
    sys.exit(main())
