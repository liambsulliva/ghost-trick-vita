import json
import os
import subprocess

import numpy

import asset_writers
import bake_record
import chapter_assets
import class_movies
import ds_effect_movies
import ds_effects
import ds_rom
import ds_textures
import effect_file
import effect_movies
import frame_layout
import texture_encoder

MOVIE_NAME = "cartridge_%03d"
VIDEO_NAME = "video_%s"
TEXELS_PER_DS_PIXEL = 8
SMOOTHING = 2
STAGE_SCALE = frame_layout.SCREEN_PIXELS_PER_DS_PIXEL
BLEED_PIXELS = 4
VIDEO_PAGE_COLUMNS = 2
VIDEO_PAGE_ROWS = 5
VIDEO_PAGE_FRAMES = VIDEO_PAGE_COLUMNS * VIDEO_PAGE_ROWS
MOVIE_MEMORY_MOST = 16 * 1024 * 1024
CODE_FILES = ["cartridge_effects.py", "texture_encoder.py"] + ds_effect_movies.CODE_FILES


def resized(image, width, height):
    rows, columns = image.shape[:2]
    weighted = numpy.concatenate([image[..., :3] * image[..., 3:4], image[..., 3:4]], axis=2)
    total = numpy.zeros((height, width, ds_effect_movies.RGBA_BYTES), dtype=numpy.float64)
    for part_y in (0.25, 0.75):
        for part_x in (0.25, 0.75):
            y = numpy.clip((numpy.arange(height) + part_y) * rows / height - 0.5, 0, rows - 1)
            x = numpy.clip((numpy.arange(width) + part_x) * columns / width - 0.5, 0, columns - 1)
            top, left = numpy.floor(y).astype(int), numpy.floor(x).astype(int)
            bottom, right = numpy.minimum(top + 1, rows - 1), numpy.minimum(left + 1, columns - 1)
            down, across = (y - top)[:, None, None], (x - left)[None, :, None]
            upper = weighted[top][:, left] * (1 - across) + weighted[top][:, right] * across
            lower = weighted[bottom][:, left] * (1 - across) + weighted[bottom][:, right] * across
            total += upper * (1 - down) + lower * down
    total /= 4
    alpha = total[..., 3:4]
    return numpy.concatenate([numpy.where(alpha > 0, total[..., :3] / numpy.maximum(alpha, 1e-6), 0), alpha], axis=2).astype(numpy.float32)


def ink_of(image):
    left, top, right, bottom = ds_effect_movies.ink_bounds(image)
    return image[top:bottom, left:right]


def picture_in_place_of(ds_picture, picture):
    left, top, right, bottom = ds_effect_movies.ink_bounds(ds_picture)
    rows, columns = ds_picture.shape[:2]
    enlarged = numpy.zeros((rows * TEXELS_PER_DS_PIXEL, columns * TEXELS_PER_DS_PIXEL, ds_effect_movies.RGBA_BYTES), dtype=numpy.float32)
    placed = resized(ink_of(picture), (right - left) * TEXELS_PER_DS_PIXEL, (bottom - top) * TEXELS_PER_DS_PIXEL)
    enlarged[top * TEXELS_PER_DS_PIXEL:bottom * TEXELS_PER_DS_PIXEL, left * TEXELS_PER_DS_PIXEL:right * TEXELS_PER_DS_PIXEL] = placed
    return enlarged


def enlarged_pictures(ds_pictures, pictures):
    enlarged = {}
    for bitmap, ds_picture in ds_pictures.items():
        if str(bitmap) in pictures:
            enlarged[bitmap] = picture_in_place_of(ds_picture, pictures[str(bitmap)])
        else:
            rows, columns = ds_picture.shape[:2]
            enlarged[bitmap] = resized(ds_picture, columns * TEXELS_PER_DS_PIXEL, rows * TEXELS_PER_DS_PIXEL)
    return enlarged


def with_edge_colors(page):
    colors = page.astype(numpy.float32)
    known = colors[..., 3] > 0
    for _ in range(BLEED_PIXELS):
        total = numpy.zeros_like(colors[..., :3])
        count = numpy.zeros(known.shape, dtype=numpy.float32)
        for step, axis in ((1, 0), (-1, 0), (1, 1), (-1, 1)):
            total += numpy.roll(colors[..., :3] * known[..., None], step, axis)
            count += numpy.roll(known, step, axis)
        found = ~known & (count > 0)
        colors[found, :3] = total[found] / count[found][:, None]
        known = known | found
    return numpy.clip(colors + 0.5, 0, 255).astype(numpy.uint8)


def read_picture(packs, picture, work_folder, texture_tool_path, name):
    tex_path = os.path.join(work_folder, name + ".tex")
    rgba_path = os.path.join(work_folder, name + ".rgba")
    with open(tex_path, "wb") as output:
        output.write(packs.read(picture["source"]))
    width, height = picture["crop"][2:]
    texture_encoder.run_texture_tool(texture_tool_path, tex_path, rgba_path, width, height, picture["crop"])
    pixels = numpy.fromfile(rgba_path, dtype=numpy.uint8).reshape(height, width, ds_effect_movies.RGBA_BYTES)
    return pixels.astype(numpy.float32) / 255.0


def movie_of(effect_bytes, pictures, language):
    start, end = ds_effects.item_offsets(effect_bytes)[ds_effects.SCRIPT_ITEM]
    movie = ds_effect_movies.read_movie(effect_bytes[start + ds_effects.ITEM_HEADER_SIZE:end])
    playback = ds_effect_movies.playback_of_movie(movie)
    enlarged = enlarged_pictures(ds_effect_movies.movie_textures(effect_bytes, movie["bitmap_ids"], language), pictures)
    cells, frames = ds_effect_movies.frames_of(movie, enlarged, playback["vertices"], playback["frame_count"], TEXELS_PER_DS_PIXEL, STAGE_SCALE, SMOOTHING)
    if not cells:
        raise ds_effect_movies.EffectMovieRefused("a cartridge effect draws nothing")
    places, pages = ds_effect_movies.pack_cells(cells)
    ticks = effect_file.TICKS_PER_SECOND / movie["fps"]
    return playback, ticks, cells, places, [with_edge_colors(page) for page in pages], frames


def encoded(work_folder, name, page, compression, texture_format):
    height, width = page.shape[:2]
    return asset_writers.gtex_bytes(width, height, texture_format, texture_encoder.encode_rgba(work_folder, name, width, height, page.tobytes(), compression))


def kept_or_baked(record, name, key, bake_it):
    kept = ds_effect_movies.stored_bake(record, name, key)
    if kept is not None:
        return kept[0], [record.read_if_current(ds_effect_movies.page_path(name, page), key) for page in range(kept[1])]
    lines, pages = bake_it()
    memory = sum(asset_writers.memory_bytes(*asset_writers.read_gtex_header(data)) for data in pages)
    if memory > MOVIE_MEMORY_MOST:
        raise ds_effect_movies.EffectMovieRefused("%s keeps %d bytes of pages loaded, more than %d" % (name, memory, MOVIE_MEMORY_MOST))
    for page, data in enumerate(pages):
        record.store(ds_effect_movies.page_path(name, page), key, data, {"key": key, "pages": len(pages), "lines": lines} if page == 0 else None)
    return lines, pages


def bake_movie(row, effect_bytes, pictures, language, work_folder):
    playback, ticks, cells, places, pages, frames = movie_of(effect_bytes, pictures, language)
    lines = ds_effect_movies.movie_lines(row, playback, ticks, cells, places, pages, frames)
    return lines, [encoded(work_folder, "%s_%02d" % (row["effect"], index), page, "dxt5", asset_writers.FORMAT_DXT5) for index, page in enumerate(pages)]


def video_lines(name, frame_count, fps, page_count):
    half_width, half_height = effect_file.STAGE_ORIGIN
    effect = {"ticks_per_frame": effect_file.TICKS_PER_SECOND / fps, "after_last": "loop", "loop_start": 0, "page_paths": range(page_count), "jumps": [], "statuses": {}, "finish": None}
    lines = effect_movies.header_rows({"effect": name}, effect)
    for index in range(frame_count):
        page, place = divmod(index, VIDEO_PAGE_FRAMES)
        down, across = divmod(place, VIDEO_PAGE_COLUMNS)
        lines.append("fxpiece %d %s 0 0 1 1" % (page, " ".join(ds_effect_movies.number(value) for value in (across / VIDEO_PAGE_COLUMNS, down / VIDEO_PAGE_ROWS, (across + 1) / VIDEO_PAGE_COLUMNS, (down + 1) / VIDEO_PAGE_ROWS))))
    corners = " ".join(asset_writers.format_number(value) for corner in effect_file.corners_of_rect(-half_width, -half_height, 2 * half_width, 2 * half_height) for value in corner)
    lines.extend("fxframe %d 1 %s" % (index, corners) for index in range(frame_count))
    return lines


def bake_video(name, video, source, work_folder):
    source_path = os.path.join(work_folder, name + ".mov")
    with open(source_path, "wb") as output:
        output.write(source)
    width, height = video["width"], video["height"]
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", source_path, "-vf", "fps=%d,scale=%d:%d:in_color_matrix=bt709" % (video["fps"], width, height), "-f", "rawvideo", "-pix_fmt", "rgba", "-"], capture_output=True, check=True).stdout
    os.remove(source_path)
    frames = numpy.frombuffer(raw, dtype=numpy.uint8).reshape(-1, height, width, ds_effect_movies.RGBA_BYTES)
    pages = []
    for first in range(0, len(frames), VIDEO_PAGE_FRAMES):
        page = numpy.zeros((height * VIDEO_PAGE_ROWS, width * VIDEO_PAGE_COLUMNS, ds_effect_movies.RGBA_BYTES), dtype=numpy.uint8)
        page[..., 3] = 255
        for place, frame in enumerate(frames[first:first + VIDEO_PAGE_FRAMES]):
            down, across = divmod(place, VIDEO_PAGE_COLUMNS)
            page[down * height:(down + 1) * height, across * width:(across + 1) * width] = frame
        pages.append(encoded(work_folder, "%s_%02d" % (name, len(pages)), page, "dxt1", asset_writers.FORMAT_DXT1))
    return video_lines(name, len(frames), video["fps"], len(pages)), pages


def effect_row(effect_id, name):
    return {"id": effect_id, "kind": "movie", "texture": name, "ticks": 0, "end_zoom": 1, "width": 0, "height": 0}


def bake(set_description, packs, rom_path, work_folder, record, texture_tool_path):
    art = set_description.get("cartridge_effects", {})
    wanted = set_description.get("cartridge_effect_ids", [])
    language = ds_textures.LANGUAGE_NUMBERS.get(set_description.get("scripts", {}).get("language", "en"), 1)
    code = bake_record.code_fingerprint(CODE_FILES)
    rows = []
    texts = []
    results = []

    def add(effect_ids, name, kept):
        rows.extend(effect_row(effect_id, name) for effect_id in effect_ids)
        texts.extend(kept[0])
        results.extend(bake_record.result_of_own_size(ds_effect_movies.effect_pieces_page_name(name, page), data) for page, data in enumerate(kept[1]))

    in_a_video = set()
    for video in art.get("videos", []):
        in_a_video.update([video["id"]] + video["also_shows"])
        if video["id"] not in wanted:
            continue
        name = VIDEO_NAME % video["name"]
        source = packs.read(class_movies.movie_path(video["file"]))
        add([video["id"]], name, kept_or_baked(record, name, record.key_for(code, video, source), lambda: bake_video(name, video, source, work_folder)))
        blank = name + "_under"
        texts.extend(effect_movies.header_rows({"effect": blank}, {"ticks_per_frame": 1, "after_last": "hold", "loop_start": None, "page_paths": [], "jumps": [], "statuses": {}, "finish": None}) + ["fxframe 0 0 0 0 0 0 0 0 0 0"])
        rows.extend(effect_row(effect_id, blank) for effect_id in video["also_shows"])
    from_the_cartridge = [effect_id for effect_id in wanted if effect_id not in in_a_video]
    if rom_path is None or not from_the_cartridge:
        if from_the_cartridge:
            print("effects with no art in the Android package: %s" % ", ".join(str(effect_id) for effect_id in from_the_cartridge))
        return results, rows, "".join(line + "\n" for line in texts)
    with ds_rom.DsRom(rom_path) as rom:
        arm9 = chapter_assets.read_arm9(rom)
        pack = ds_effects.EffectPack(ds_textures.TexturePack(rom.read_file(ds_textures.PACK_PATH)).pack)
    pictures = {name: read_picture(packs, picture, work_folder, texture_tool_path, "cartridge_picture_" + name) for name, picture in art.get("pictures", {}).items()}
    for effect_id in from_the_cartridge:
        kind = chapter_assets.effect_kind_of(arm9, effect_id)
        row = {"effect": MOVIE_NAME % kind}
        named = art.get("effects", {}).get(str(effect_id), {})
        own = {bitmap: pictures[name] for bitmap, name in named.items()}
        try:
            effect_bytes = pack.effect_bytes(kind, language)
            key = record.key_for(code, {"art": json.dumps([named, {name: art["pictures"][name] for name in named.values()}], sort_keys=True), "language": language}, effect_bytes)
            kept = kept_or_baked(record, row["effect"], key, lambda: bake_movie(row, effect_bytes, own, language, work_folder))
        except (ds_effect_movies.EffectMovieRefused, ds_effects.EffectRefused, effect_file.EffectFormatError) as error:
            print("effect %d has no art in the Android package, and the cartridge's could not be read: %s" % (effect_id, error))
            continue
        add([effect_id], row["effect"], kept)
    return results, rows, "".join(line + "\n" for line in texts)
