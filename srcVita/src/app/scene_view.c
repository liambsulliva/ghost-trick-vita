#include <limits.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "ghost_tint.h"
#include "page_tiles.h"
#include "iris_pattern.h"
#include "memory.h"
#include "run_log.h"
#include "scene_view.h"
#include "spotlight_mask.h"
#include "texture_cache.h"

#define ALARM_FILTER_GREEN_AND_BLUE 0.6f
#define CAMERA_TONE_RED 0.56f
#define CAMERA_TONE_GREEN 0.92f
#define COPIES_TO_THE_LEFT 2
#define OFF_SCREEN_MARGIN_DS_PIXELS 120.0f
#define READ_AHEAD_TICKS 120u
#define LOWER_THAN_ANY_LAYER INT_MIN
#define HIGHER_THAN_ANY_LAYER INT_MAX
#define IRIS_TEXTURE_SIZE 256
#define IRIS_TILE_PX 16.0f
#define IRIS_COVER_RECT_MAX 1100
#define WHITE_WIPE_TEXTURE_SIZE 128
#define MASK_RECT_COUNT_WORTH_LOGGING 600
#define MISSING_TEXT_MARKER_WIDTH 400.0f
#define MISSING_TEXT_MARKER_HEIGHT 52.0f

struct world_rect {
    float left;
    float top;
    float right;
    float bottom;
};

struct screen_view {
    float left;
    float top;
    float moved_x;
    float moved_y;
    struct world_rect art;
};

static const struct renderer_color white = { 1.0f, 1.0f, 1.0f, 1.0f };
static const struct renderer_color black = { 0.0f, 0.0f, 0.0f, 1.0f };
static const struct renderer_color missing_texture_color = { 1.0f, 0.0f, 1.0f, 0.6f };
static const struct renderer_color ghost_copy_lavender = { 16.0f / 31.0f, 16.0f / 31.0f, 1.0f, 1.0f };

static renderer_texture iris_texture;
static renderer_texture white_wipe_texture;
static int largest_logged_mask_rect_count;

static struct renderer_rect whole_texture_area(void)
{
    struct renderer_rect area;

    area.x = 0.0f;
    area.y = 0.0f;
    area.width = 1.0f;
    area.height = 1.0f;
    return area;
}

static struct renderer_rect whole_screen_area(void)
{
    struct renderer_rect area;

    area.x = 0.0f;
    area.y = 0.0f;
    area.width = RENDERER_WIDTH;
    area.height = RENDERER_HEIGHT;
    return area;
}

static int area_is_on_screen(struct renderer_rect area)
{
    float left;
    float right;

    left = area.width < 0.0f ? area.x + area.width : area.x;
    right = area.width < 0.0f ? area.x : area.x + area.width;
    return right > 0.0f && left < (float)RENDERER_WIDTH && area.y + area.height > 0.0f && area.y < (float)RENDERER_HEIGHT;
}

static int plate_overlaps_camera(const struct scene_stage *stage, const struct scene_plate *plate)
{
    return plate->x < stage->camera_x + SCENE_VIEW_DS_SCREEN_WIDTH
        && plate->x + plate->width > stage->camera_x
        && plate->y < stage->camera_y + SCENE_VIEW_DS_SCREEN_HEIGHT
        && plate->y + plate->height > stage->camera_y;
}

static void grow_rect_to_include_plate(struct world_rect *rect, const struct scene_plate *plate)
{
    if (plate->x < rect->left) {
        rect->left = plate->x;
    }
    if (plate->y < rect->top) {
        rect->top = plate->y;
    }
    if (plate->x + plate->width > rect->right) {
        rect->right = plate->x + plate->width;
    }
    if (plate->y + plate->height > rect->bottom) {
        rect->bottom = plate->y + plate->height;
    }
}

static struct world_rect rect_of_plate(const struct scene_plate *plate)
{
    struct world_rect rect;

    rect.left = plate->x;
    rect.top = plate->y;
    rect.right = plate->x + plate->width;
    rect.bottom = plate->y + plate->height;
    return rect;
}

static struct world_rect rect_of_camera(const struct scene_stage *stage)
{
    struct world_rect rect;

    rect.left = stage->camera_x;
    rect.top = stage->camera_y;
    rect.right = stage->camera_x + SCENE_VIEW_DS_SCREEN_WIDTH;
    rect.bottom = stage->camera_y + SCENE_VIEW_DS_SCREEN_HEIGHT;
    return rect;
}

//* art smaller than the DS screen keeps its place on it, like the one picture on the right half of room 152
static void widen_to_the_ds_screen(struct world_rect *art, const struct scene_stage *stage)
{
    struct world_rect camera;

    camera = rect_of_camera(stage);
    if (art->right - art->left < SCENE_VIEW_DS_SCREEN_WIDTH) {
        art->left = fminf(art->left, camera.left);
        art->right = fmaxf(art->right, camera.right);
    }
    if (art->bottom - art->top < SCENE_VIEW_DS_SCREEN_HEIGHT) {
        art->top = fminf(art->top, camera.top);
        art->bottom = fmaxf(art->bottom, camera.bottom);
    }
}

static struct world_rect art_around_camera(const struct scene_stage *stage)
{
    struct world_rect art;
    int found_plate;
    int index;

    art = rect_of_camera(stage);
    found_plate = 0;
    for (index = 0; index < stage->plate_count; index++) {
        if (!plate_overlaps_camera(stage, &stage->plates[index])) {
            continue;
        }
        if (found_plate) {
            grow_rect_to_include_plate(&art, &stage->plates[index]);
        } else {
            art = rect_of_plate(&stage->plates[index]);
            found_plate = 1;
        }
    }
    widen_to_the_ds_screen(&art, stage);
    return art;
}

static float view_start_centred_on_camera(float camera_start, float camera_length, float view_length)
{
    return camera_start - (view_length - camera_length) / 2.0f;
}

static float view_start_along_axis(float camera_start, float camera_length, float view_length, float art_start, float art_end)
{
    float start;

    if (art_end - art_start <= view_length) {
        return art_start - (view_length - (art_end - art_start)) / 2.0f;
    }
    start = view_start_centred_on_camera(camera_start, camera_length, view_length);
    if (start < art_start) {
        return art_start;
    }
    if (start + view_length > art_end) {
        return art_end - view_length;
    }
    return start;
}

static int only_beams_can_be_seen(const struct scene_effects *effects)
{
    return effects->mask_is_on && !scene_effects_any_iris(effects) && !effects->mask_uses_cover_alpha;
}

static struct screen_view view_of_stage(const struct scene_stage *stage)
{
    struct screen_view view;
    float centred_left;
    float centred_top;
    float lowest_row;

    view.art = art_around_camera(stage);
    centred_left = view_start_centred_on_camera(stage->camera_x, SCENE_VIEW_DS_SCREEN_WIDTH, SCENE_VIEW_WIDTH_IN_DS_PIXELS);
    centred_top = view_start_centred_on_camera(stage->camera_y, SCENE_VIEW_DS_SCREEN_HEIGHT, SCENE_VIEW_HEIGHT_IN_DS_PIXELS);
    //* a script may place the camera below the art, like room 223, and the rows there stay black
    lowest_row = stage->camera_y + SCENE_VIEW_DS_SCREEN_HEIGHT > view.art.bottom ? centred_top + SCENE_VIEW_HEIGHT_IN_DS_PIXELS : view.art.bottom;
    if (only_beams_can_be_seen(&stage->effects)) {
        view.left = centred_left;
        view.top = centred_top;
    } else {
        view.left = view_start_along_axis(stage->camera_x, SCENE_VIEW_DS_SCREEN_WIDTH, SCENE_VIEW_WIDTH_IN_DS_PIXELS, view.art.left, view.art.right);
        view.top = view_start_along_axis(stage->camera_y, SCENE_VIEW_DS_SCREEN_HEIGHT, SCENE_VIEW_HEIGHT_IN_DS_PIXELS, view.art.top, lowest_row);
    }
    if (stage->background_loops) {
        view.left = centred_left;
        view.art.left = view.left;
        view.art.right = view.left + SCENE_VIEW_WIDTH_IN_DS_PIXELS;
    }
    view.moved_x = centred_left - view.left;
    view.moved_y = centred_top - view.top;
    //* native func_0200f384 shakes the camera after its limits, so the picture may pass the edge of the art
    view.left = view.left + stage->shake_x;
    view.top = view.top + stage->shake_y;
    return view;
}

static struct screen_view view_for_objects(const struct scene_stage *stage, const struct screen_view *view)
{
    struct screen_view objects;

    objects = *view;
    objects.left = view->left - stage->object_origin_x;
    objects.top = view->top - stage->object_origin_y;
    return objects;
}

static struct renderer_rect world_area_to_screen(const struct screen_view *view, float x, float y, float width, float height)
{
    struct renderer_rect area;

    area.x = (x - view->left) * VITA_PIXELS_PER_DS_PIXEL;
    area.y = (y - view->top) * VITA_PIXELS_PER_DS_PIXEL;
    area.width = width * VITA_PIXELS_PER_DS_PIXEL;
    area.height = height * VITA_PIXELS_PER_DS_PIXEL;
    return area;
}

static void draw_page_area(const char *texture_name, const struct cached_texture *texture, struct renderer_rect screen_area, struct renderer_rect texture_area, struct renderer_color color, int is_flat)
{
    const struct page_tile_set *tiles;
    struct page_tile_part parts[PAGE_TILE_MOST];
    int part_count;
    int part;

    tiles = page_tiles_find(texture_name);
    if (tiles == NULL) {
        if (is_flat) {
            renderer_draw_flat_sprite(texture->texture, screen_area, texture_area, color);
        } else {
            renderer_draw_sprite(texture->texture, screen_area, texture_area, color);
        }
        return;
    }
    part_count = page_tiles_cut(tiles, screen_area, texture_area, parts);
    for (part = 0; part < part_count; part++) {
        const struct cached_texture *tile_texture;

        tile_texture = texture_cache_use_or_start_loading(parts[part].tile->name);
        if (tile_texture == NULL || tile_texture->state != CACHED_TEXTURE_READY) {
            continue;
        }
        if (is_flat) {
            renderer_draw_flat_sprite(tile_texture->texture, parts[part].screen_area, parts[part].texture_area, color);
        } else {
            renderer_draw_sprite(tile_texture->texture, parts[part].screen_area, parts[part].texture_area, color);
        }
    }
}

static void draw_texture_or_placeholder(const char *texture_name, struct renderer_rect screen_area, struct renderer_rect texture_area)
{
    const struct cached_texture *texture;

    texture = texture_cache_use_or_start_loading(texture_name);
    if (texture == NULL) {
        return;
    }
    if (texture->state == CACHED_TEXTURE_MISSING) {
        renderer_draw_filled_rect(screen_area, missing_texture_color);
        return;
    }
    if (texture->state == CACHED_TEXTURE_READY) {
        draw_page_area(texture_name, texture, screen_area, texture_area, scene_view_color_of_art(texture_name, white), 0);
    }
}

#define POSE_WAIT_FRAMES_WORTH_LOGGING 2

struct held_pose {
    char object_name[ASSET_NAME_MAX];
    char animation_name[ASSET_NAME_MAX];
    char texture_name[ASSET_NAME_MAX];
    float world_left;
    float world_top;
    float width;
    float height;
    struct renderer_rect texture_area;
    int frames_waiting;
    int frames_absent;
};

//* the slopes of native func_0200d3a0 with its small offsets averaged in, for a security camera's picture
struct renderer_color scene_view_color_of_art(const char *texture_name, struct renderer_color color)
{
    if (scene_stage_view()->camera_tone_is_on && !scene_stage_view()->soul_mode_is_on && texture_cache_name_asks_for_grayscale(texture_name)) {
        color.red = color.red * CAMERA_TONE_RED;
        color.green = color.green * CAMERA_TONE_GREEN;
    }
    if (texture_cache_grayscale_level_of(texture_name) > SCENE_COLOR_LEVEL_NORMAL) {
        color.red = fminf(color.red, 1.0f);
        color.green = fminf(color.green, 1.0f);
        color.blue = fminf(color.blue, 1.0f);
    }
    return color;
}

//* native func_0200d46c, which stops each channel at full, as the renderer does with a tint above 1
struct renderer_color scene_view_color_at_level(int level)
{
    struct renderer_color color;
    float shade;

    shade = level <= 0 ? 0.0f : (float)level / (float)SCENE_COLOR_LEVEL_NORMAL;
    color = white;
    color.red = shade;
    color.green = shade;
    color.blue = shade;
    return color;
}

//* set while the objects over the fades are drawn, which come after the black beside the room
static const struct renderer_rect *objects_stop_at;

static int cut_at_the_room_edges(struct renderer_rect *area, struct renderer_rect *part)
{
    float left;
    float right;

    if (objects_stop_at == NULL) {
        return 1;
    }
    left = fmaxf(area->x, objects_stop_at->x);
    right = fminf(area->x + area->width, objects_stop_at->x + objects_stop_at->width);
    if (right <= left) {
        return 0;
    }
    part->x += part->width * (left - area->x) / area->width;
    part->width *= (right - left) / area->width;
    area->x = left;
    area->width = right - left;
    return 1;
}

static int draw_when_ready(const char *texture_name, struct renderer_rect screen_area, struct renderer_rect texture_area, struct renderer_color color, int is_flat)
{
    const struct cached_texture *texture;

    texture = texture_cache_use_or_start_loading(texture_name);
    if (texture == NULL) {
        return 0;
    }
    if (texture->state == CACHED_TEXTURE_MISSING) {
        renderer_draw_filled_rect(screen_area, missing_texture_color);
        return 1;
    }
    if (texture->state != CACHED_TEXTURE_READY) {
        return 0;
    }
    if (!cut_at_the_room_edges(&screen_area, &texture_area)) {
        return 1;
    }
    draw_page_area(texture_name, texture, screen_area, texture_area, is_flat ? color : scene_view_color_of_art(texture_name, color), is_flat);
    return 1;
}

static int ghost_copy_alpha_level(const struct scene_stage *stage, int level)
{
    return stage->soul_mode_is_on ? level >> 1 : (level * 3) >> 2;
}

static int object_is_hidden(const struct scene_stage *stage, const struct scene_object *object)
{
    if (object->ghost_copy_level != SCENE_NO_GHOST_COPY) {
        return ghost_copy_alpha_level(stage, object->ghost_copy_level) <= 0;
    }
    return stage->soul_mode_is_on ? object->hides_in_soul_view : object->hides_in_living_view;
}

static struct renderer_color object_paint(const struct scene_stage *stage, const struct scene_object *object, int *is_flat)
{
    struct renderer_color color;

    *is_flat = 0;
    if (object->ghost_copy_level != SCENE_NO_GHOST_COPY) {
        color = ghost_copy_lavender;
        color.alpha = (float)ghost_copy_alpha_level(stage, object->ghost_copy_level) / (float)SCENE_GHOST_COPY_LEVEL_FULL;
        *is_flat = 1;
        return color;
    }
    if (stage->soul_mode_is_on && object->has_soul_tint) {
        color.red = object->soul_red;
        color.green = object->soul_green;
        color.blue = object->soul_blue;
        color.alpha = object->soul_alpha;
        if (object->soul_turns_with_ghost) {
            color = ghost_tint_turned(color, scene_stage_soul_ghost());
        }
        *is_flat = object->soul_paint == SCENE_SOUL_PAINT_FLAT;
        return color;
    }
    color = scene_view_color_at_level(stage->soul_mode_is_on ? SCENE_COLOR_LEVEL_NORMAL : object->color_level);
    if (!stage->soul_mode_is_on && object->color_filter == SCENE_COLOR_FILTER_ALARM) {
        color.green = color.green * ALARM_FILTER_GREEN_AND_BLUE;
        color.blue = color.blue * ALARM_FILTER_GREEN_AND_BLUE;
    }
    return color;
}

static const char *name_of_the_grey_art(const char *texture_name, char *grayscale_name)
{
    texture_cache_name_the_grey_art(texture_name, SCENE_COLOR_LEVEL_NORMAL, grayscale_name);
    return grayscale_name;
}

static int the_room_is_grey(const struct scene_stage *stage)
{
    return stage->mono_mode_is_on && !stage->soul_mode_is_on && stage->effects.grey_level.value >= 1.0f;
}

static const char *art_under_the_screen_filter(const struct scene_stage *stage, const char *texture_name, char *grayscale_name)
{
    if (!the_room_is_grey(stage)) {
        return texture_name;
    }
    return name_of_the_grey_art(texture_name, grayscale_name);
}

static int the_grey_is_coming_in(const struct scene_stage *stage)
{
    return stage->mono_mode_is_on && !stage->soul_mode_is_on && stage->effects.grey_level.value < 1.0f;
}

static void draw_the_grey_coming_in(const struct scene_stage *stage, const char *texture_name, struct renderer_rect screen_area, struct renderer_rect texture_area, struct renderer_color color)
{
    char grayscale_name[ASSET_NAME_MAX];

    if (!the_grey_is_coming_in(stage)) {
        return;
    }
    color.alpha = color.alpha * stage->effects.grey_level.value;
    draw_when_ready(name_of_the_grey_art(texture_name, grayscale_name), screen_area, texture_area, color, 0);
}

static int is_painted_by_its_brightness(const struct scene_stage *stage, const struct scene_object *object)
{
    return stage->soul_mode_is_on && object->has_soul_tint && object->soul_paint == SCENE_SOUL_PAINT_BRIGHTNESS && object->ghost_copy_level == SCENE_NO_GHOST_COPY;
}

static const char *object_art_name(const struct scene_stage *stage, const struct scene_object *object, const char *texture_name, char *grayscale_name)
{
    if (is_painted_by_its_brightness(stage, object)) {
        return name_of_the_grey_art(texture_name, grayscale_name);
    }
    if (object->keeps_its_colors || !the_room_is_grey(stage)) {
        return texture_name;
    }
    texture_cache_name_the_grey_art(texture_name, object->color_level, grayscale_name);
    return grayscale_name;
}

static const char *plate_art_name(const struct scene_stage *stage, const struct scene_plate *plate, char *grayscale_name)
{
    if (stage->soul_mode_is_on && stage->soul_ghost == SCENE_GHOST_MISSILE && plate->missile_texture_name[0] != '\0') {
        return plate->missile_texture_name;
    }
    if (stage->soul_mode_is_on && stage->soul_ghost == SCENE_GHOST_BOSS && plate->boss_texture_name[0] != '\0') {
        return plate->boss_texture_name;
    }
    if (stage->soul_mode_is_on && plate->soul_texture_name[0] != '\0') {
        return plate->soul_texture_name;
    }
    return art_under_the_screen_filter(stage, plate->texture_name, grayscale_name);
}

static void draw_plates(const struct scene_stage *stage, const struct screen_view *view)
{
    const struct scene_plate *plate;
    int index;

    for (index = 0; index < stage->plate_count; index++) {
        char grayscale_name[ASSET_NAME_MAX];
        const char *wanted;
        const char *other;
        struct renderer_rect screen_area;
        struct renderer_rect texture_area;

        plate = &stage->plates[index];
        wanted = plate_art_name(stage, plate, grayscale_name);
        other = wanted == plate->texture_name ? plate->soul_texture_name : plate->texture_name;
        screen_area = world_area_to_screen(view, plate->x, plate->y, plate->width, plate->height);
        texture_area.x = 0.0f;
        texture_area.y = 0.0f;
        texture_area.width = 1.0f;
        texture_area.height = 1.0f;
        if (other[0] != '\0') {
            texture_cache_use_or_start_loading(other);
        }
        if (draw_when_ready(wanted, screen_area, texture_area, scene_view_color_at_level(stage->soul_mode_is_on ? SCENE_COLOR_LEVEL_NORMAL : stage->background_color_level), 0) || other[0] == '\0') {
            draw_the_grey_coming_in(stage, plate->texture_name, screen_area, texture_area, scene_view_color_at_level(stage->background_color_level));
            continue;
        }
        draw_when_ready(other, screen_area, texture_area, scene_view_color_at_level(stage->soul_mode_is_on ? SCENE_COLOR_LEVEL_NORMAL : stage->background_color_level), 0);
    }
}

static float width_of_the_room(const struct scene_stage *stage)
{
    struct world_rect room;
    int index;

    room = rect_of_plate(&stage->plates[0]);
    for (index = 1; index < stage->plate_count; index++) {
        grow_rect_to_include_plate(&room, &stage->plates[index]);
    }
    return room.right - room.left;
}

static void draw_background(const struct scene_stage *stage, const struct screen_view *view)
{
    struct screen_view moved;
    int copy;

    if (!stage->background_loops || stage->plate_count == 0) {
        draw_plates(stage, view);
        return;
    }
    moved = *view;
    for (copy = -1; copy <= 1; copy++) {
        moved.left = view->left + stage->background_loop_position - (float)copy * width_of_the_room(stage);
        draw_plates(stage, &moved);
    }
}

static struct held_pose held_poses[SCENE_OBJECT_MAX];

static void read_art_ahead(const struct scene_stage *stage, const struct scene_object *object)
{
    const struct animation *animation;
    const char *last_name;
    char grayscale_name[ASSET_NAME_MAX];
    unsigned int ticks;
    unsigned int step;

    animation = object->player.animation;
    if (animation == NULL) {
        return;
    }
    ticks = 0;
    last_name = animation->frames[object->player.frame_index].texture_name;
    for (step = 1; step < animation->frame_count && ticks < READ_AHEAD_TICKS; step++) {
        const struct animation_frame *ahead;

        ahead = &animation->frames[(object->player.frame_index + step) % animation->frame_count];
        ticks = ticks + ahead->ticks;
        if (!animation_frame_is_blank(ahead) && strcmp(last_name, ahead->texture_name) != 0) {
            texture_cache_keep_or_start_reading_ahead(object_art_name(stage, object, ahead->texture_name, grayscale_name));
            if (!object->keeps_its_colors && the_grey_is_coming_in(stage)) {
                texture_cache_keep_or_start_reading_ahead(name_of_the_grey_art(ahead->texture_name, grayscale_name));
            }
            last_name = ahead->texture_name;
        }
    }
}

//* native func_0200bdcc draws the picture twice more behind itself in one flat color, a DS pixel up and to the left and a DS pixel down and to the right
static void draw_the_outline(const struct scene_object *object, const char *texture_name, struct renderer_rect screen_area, struct renderer_rect texture_area)
{
    struct renderer_color color;
    int side;

    color = (struct renderer_color){ object->outline_red, object->outline_green, object->outline_blue, 1.0f };
    for (side = -1; side <= 1; side = side + 2) {
        struct renderer_rect moved;

        moved = screen_area;
        moved.x = moved.x + (float)side * VITA_PIXELS_PER_DS_PIXEL;
        moved.y = moved.y + (float)side * VITA_PIXELS_PER_DS_PIXEL;
        draw_when_ready(texture_name, moved, texture_area, color, 1);
    }
}

static void draw_object_once(const struct scene_stage *stage, const struct screen_view *view, const struct scene_object *object)
{
    const struct animation_frame *frame;
    struct held_pose *held;
    struct renderer_color paint;
    int paint_is_flat;
    struct renderer_rect texture_area;
    char grayscale_name[ASSET_NAME_MAX];
    const char *wanted;
    float left;

    if (object_is_hidden(stage, object)) {
        return;
    }
    frame = animation_player_current_frame(&object->player);
    if (frame == NULL || animation_frame_is_blank(frame)) {
        return;
    }
    held = &held_poses[object - stage->objects];
    if (strcmp(held->object_name, object->name) == 0 && strcmp(held->animation_name, object->player.animation->name) != 0) {
        held->object_name[0] = '\0';
        held->frames_waiting = 0;
    }
    paint = object_paint(stage, object, &paint_is_flat);
    texture_area.x = frame->u;
    texture_area.y = frame->v;
    texture_area.width = frame->u_size;
    texture_area.height = frame->v_size;
    left = object->x + frame->x;
    if (object->is_flipped) {
        left = object->x - frame->x - frame->width;
        texture_area.x = frame->u + frame->u_size;
        texture_area.width = -frame->u_size;
    }
    if (!area_is_on_screen(world_area_to_screen(view, left - OFF_SCREEN_MARGIN_DS_PIXELS, object->y + frame->y - OFF_SCREEN_MARGIN_DS_PIXELS, frame->width + OFF_SCREEN_MARGIN_DS_PIXELS * 2.0f, frame->height + OFF_SCREEN_MARGIN_DS_PIXELS * 2.0f))) {
        return;
    }
    read_art_ahead(stage, object);
    wanted = object_art_name(stage, object, frame->texture_name, grayscale_name);
    if (is_painted_by_its_brightness(stage, object)) {
        texture_cache_keep_or_start_reading_ahead(frame->texture_name);
    }
    if (object->is_outlined && stage->soul_mode_is_on) {
        draw_the_outline(object, wanted, world_area_to_screen(view, left, object->y + frame->y, frame->width, frame->height), texture_area);
    }
    if (draw_when_ready(wanted, world_area_to_screen(view, left, object->y + frame->y, frame->width, frame->height), texture_area, paint, paint_is_flat)) {
        if (!paint_is_flat && !object->keeps_its_colors) {
            draw_the_grey_coming_in(stage, frame->texture_name, world_area_to_screen(view, left, object->y + frame->y, frame->width, frame->height), texture_area, paint);
        }
        if (object->flash_alpha > 0.0f && !stage->soul_mode_is_on && object->ghost_copy_level == SCENE_NO_GHOST_COPY) {
            paint = white;
            paint.alpha = object->flash_alpha;
            draw_when_ready(wanted, world_area_to_screen(view, left, object->y + frame->y, frame->width, frame->height), texture_area, paint, 1);
        }
        if (held->frames_waiting >= POSE_WAIT_FRAMES_WORTH_LOGGING && strcmp(held->object_name, object->name) == 0) {
            run_log_write("pose held object=%s frames=%d waited_for=%s", object->name, held->frames_waiting, wanted);
        }
        if (held->frames_absent >= POSE_WAIT_FRAMES_WORTH_LOGGING) {
            run_log_write("pose absent object=%s frames=%d waited_for=%s", object->name, held->frames_absent, wanted);
        }
        held->frames_waiting = 0;
        held->frames_absent = 0;
        snprintf(held->object_name, sizeof(held->object_name), "%s", object->name);
        snprintf(held->animation_name, sizeof(held->animation_name), "%s", object->player.animation->name);
        snprintf(held->texture_name, sizeof(held->texture_name), "%s", wanted);
        held->world_left = left;
        held->world_top = object->y + frame->y;
        held->width = frame->width;
        held->height = frame->height;
        held->texture_area = texture_area;
        return;
    }
    if (is_painted_by_its_brightness(stage, object) && draw_when_ready(frame->texture_name, world_area_to_screen(view, left, object->y + frame->y, frame->width, frame->height), texture_area, paint, 0)) {
        return;
    }
    if (strcmp(held->object_name, object->name) == 0) {
        held->frames_waiting = held->frames_waiting + 1;
        draw_when_ready(held->texture_name, world_area_to_screen(view, held->world_left, held->world_top, held->width, held->height), held->texture_area, paint, paint_is_flat);
        return;
    }
    held->frames_absent = held->frames_absent + 1;
}

static void draw_object(const struct scene_stage *stage, const struct screen_view *view, const struct scene_object *object)
{
    struct screen_view moved;
    int copy;

    if (object->repeat_width <= 0.0f) {
        draw_object_once(stage, view, object);
        return;
    }
    moved = *view;
    for (copy = -COPIES_TO_THE_LEFT; copy <= 1; copy++) {
        moved.left = view->left - (float)copy * object->repeat_width;
        draw_object_once(stage, &moved, object);
    }
}

static int find_lowest_layer_above(const struct scene_stage *stage, int layer, int *found_layer)
{
    int index;
    int found;

    found = 0;
    for (index = 0; index < SCENE_OBJECT_MAX; index++) {
        if (!stage->objects[index].in_use || stage->objects[index].layer <= layer) {
            continue;
        }
        if (!found || stage->objects[index].layer < *found_layer) {
            *found_layer = stage->objects[index].layer;
            found = 1;
        }
    }
    return found;
}

static int is_a_see_through_look(const struct scene_stage *stage, const struct scene_object *object)
{
    return object->in_use && object->has_soul_tint && object->ghost_copy_level == SCENE_NO_GHOST_COPY && object->soul_alpha < 1.0f && !object_is_hidden(stage, object);
}

//* native func_0205c7b8 gives every person polygon id 0x31, and the ds never blends two see-through polygons of one id on a pixel
static int people_share_one_layer_of_color(const struct scene_stage *stage)
{
    int count;
    int index;

    if (!stage->soul_mode_is_on || !texture_cache_sharp_art_is_on()) {
        return 0;
    }
    count = 0;
    for (index = 0; index < SCENE_OBJECT_MAX; index++) {
        count = count + is_a_see_through_look(stage, &stage->objects[index]);
    }
    return count > 1;
}

//* on the DS people in the ghost view are see-through 3D shapes in one layer with the sheets that darken the room
static int ghost_view_needs_the_glass(const struct scene_stage *stage)
{
    return stage->soul_mode_is_on && texture_cache_sharp_art_is_on() && scene_effects_see_through_sheet_count(&stage->effects) > 0;
}

static void draw_objects_in_layer_order(const struct scene_stage *stage, const struct screen_view *view, int above_layer, int last_layer)
{
    int layer;
    int next_layer;
    int index;
    int people_share;
    int needs_the_glass;

    people_share = people_share_one_layer_of_color(stage);
    needs_the_glass = ghost_view_needs_the_glass(stage);
    layer = above_layer;
    while (find_lowest_layer_above(stage, layer, &next_layer) && next_layer <= last_layer) {
        layer = next_layer;
        for (index = 0; index < SCENE_OBJECT_MAX; index++) {
            if (stage->objects[index].in_use && stage->objects[index].layer == layer) {
                if (needs_the_glass && is_a_see_through_look(stage, &stage->objects[index])) {
                    renderer_glass_begin();
                }
                if (people_share) {
                    renderer_set_overlap(is_a_see_through_look(stage, &stage->objects[index]) ? RENDERER_OVERLAP_PAINTS_ONCE : RENDERER_OVERLAP_IS_COVERED);
                }
                draw_object(stage, view, &stage->objects[index]);
            }
        }
    }
    renderer_set_overlap(RENDERER_OVERLAP_BLENDS);
}

static void fill_black_when_visible(float x, float y, float width, float height)
{
    struct renderer_rect area;

    if (width <= 0.0f || height <= 0.0f) {
        return;
    }
    area.x = x;
    area.y = y;
    area.width = width;
    area.height = height;
    renderer_draw_filled_rect(area, black);
}

static struct renderer_rect art_on_screen(const struct screen_view *view)
{
    return world_area_to_screen(view, view->art.left, view->art.top, view->art.right - view->art.left, view->art.bottom - view->art.top);
}

struct renderer_rect scene_view_art_on_screen(const struct scene_stage *stage)
{
    struct screen_view view;

    view = view_of_stage(stage);
    return art_on_screen(&view);
}

static void draw_black_around_art(const struct screen_view *view)
{
    struct renderer_rect art;
    float art_screen_right;
    float art_screen_bottom;

    art = art_on_screen(view);
    art_screen_right = art.x + art.width;
    art_screen_bottom = art.y + art.height;
    fill_black_when_visible(0.0f, 0.0f, RENDERER_WIDTH, art.y);
    fill_black_when_visible(0.0f, art_screen_bottom, RENDERER_WIDTH, RENDERER_HEIGHT - art_screen_bottom);
    fill_black_when_visible(0.0f, art.y, art.x, art.height);
    fill_black_when_visible(art_screen_right, art.y, RENDERER_WIDTH - art_screen_right, art.height);
}

//* only the sides, because the DS lets objects and effects run past the top and bottom of the art
void scene_view_draw_black_beside_art(const struct scene_stage *stage)
{
    struct renderer_rect art;

    if (stage->world_is_covered || stage->plate_count == 0) {
        return;
    }
    art = scene_view_art_on_screen(stage);
    fill_black_when_visible(0.0f, 0.0f, art.x, RENDERER_HEIGHT);
    fill_black_when_visible(art.x + art.width, 0.0f, RENDERER_WIDTH - art.x - art.width, RENDERER_HEIGHT);
}

static void draw_card(const char *texture_name)
{
    struct renderer_rect area;

    renderer_draw_filled_rect(whole_screen_area(), black);
    area.x = (RENDERER_WIDTH - SCENE_VIEW_CARD_WIDTH) / 2.0f;
    area.y = (RENDERER_HEIGHT - SCENE_VIEW_CARD_HEIGHT) / 2.0f;
    area.width = SCENE_VIEW_CARD_WIDTH;
    area.height = SCENE_VIEW_CARD_HEIGHT;
    draw_texture_or_placeholder(texture_name, area, whole_texture_area());
}

static float world_x_to_screen(const struct screen_view *view, float x)
{
    return (x - view->left) * VITA_PIXELS_PER_DS_PIXEL;
}

static float world_y_to_screen(const struct screen_view *view, float y)
{
    return (y - view->top) * VITA_PIXELS_PER_DS_PIXEL;
}

//* a light pinned to the screen moves with the art when the wide view can't centre the camera
static float ds_x_to_screen(const struct screen_view *view, float x)
{
    return (float)RENDERER_WIDTH / 2.0f + (x + view->moved_x - SCENE_VIEW_DS_SCREEN_WIDTH / 2.0f) * VITA_PIXELS_PER_DS_PIXEL;
}

static float ds_y_to_screen(const struct screen_view *view, float y)
{
    return (float)RENDERER_HEIGHT / 2.0f + (y + view->moved_y - SCENE_VIEW_DS_SCREEN_HEIGHT / 2.0f) * VITA_PIXELS_PER_DS_PIXEL;
}

static float beam_x_to_screen(const struct scene_beam *beam, const struct screen_view *view, float x)
{
    return beam->is_on_the_screen ? ds_x_to_screen(view, x) : world_x_to_screen(view, x);
}

static float beam_y_to_screen(const struct scene_beam *beam, const struct screen_view *view, float y)
{
    return beam->is_on_the_screen ? ds_y_to_screen(view, y) : world_y_to_screen(view, y);
}

static int find_beam_triangles_on_screen(const struct scene_effects *effects, const struct screen_view *view, struct spotlight_triangle *triangles)
{
    const struct scene_beam *beam;
    int count;
    int index;

    count = 0;
    for (index = 0; index < SCENE_BEAM_MAX; index++) {
        beam = &effects->beams[index];
        if (scene_effects_beam_is_open(beam)) {
            triangles[count].apex_x = beam_x_to_screen(beam, view, beam->apex_x.value);
            triangles[count].apex_y = beam_y_to_screen(beam, view, beam->apex_y.value);
            triangles[count].base_x = beam_x_to_screen(beam, view, beam->base_x.value);
            triangles[count].base_y = beam_y_to_screen(beam, view, beam->base_y.value);
            triangles[count].half_width = beam->half_width.value * VITA_PIXELS_PER_DS_PIXEL;
            count = count + 1;
        }
    }
    return count;
}

static void log_mask_rect_count_when_large(int rect_count)
{
    if (rect_count > MASK_RECT_COUNT_WORTH_LOGGING && rect_count > largest_logged_mask_rect_count) {
        largest_logged_mask_rect_count = rect_count;
        run_log_write("scene mask_rects count=%d", rect_count);
    }
}

static struct renderer_color scripted_cover_color(const struct scene_effects *effects)
{
    struct renderer_color cover;

    cover = effects->mask_fade_is_white ? white : black;
    cover.alpha = effects->mask_fade_alpha;
    return cover;
}

static void draw_mask(const struct scene_effects *effects, const struct screen_view *view)
{
    static struct renderer_rect rects[SPOTLIGHT_MASK_RECT_MAX];
    struct spotlight_triangle triangles[SCENE_BEAM_MAX];
    int triangle_count;
    int rect_count;

    triangle_count = find_beam_triangles_on_screen(effects, view, triangles);
    rect_count = spotlight_mask_black_rects(triangles, triangle_count, rects);
    log_mask_rect_count_when_large(rect_count);
    if (!effects->mask_uses_cover_alpha || effects->mask_is_opaque) {
        renderer_draw_filled_rects(rects, rect_count, black);
    } else {
        struct renderer_color cover;

        cover = black;
        cover.alpha = scene_effects_strongest_beam_cover(effects);
        if (cover.alpha > 0.0f) {
            renderer_draw_filled_rects(rects, rect_count, cover);
        }
    }
}

void scene_view_draw_scripted_cover(const struct scene_effects *effects)
{
    if (effects->mask_is_on && effects->mask_uses_cover_alpha && effects->mask_fade_alpha > 0.0f) {
        renderer_draw_filled_rect(whole_screen_area(), scripted_cover_color(effects));
    }
}

static int point_is_within_clear_part_of_iris(float x, float y, float center_x, float center_y, float clear_radius)
{
    float from_center_x;
    float from_center_y;

    from_center_x = x - center_x;
    from_center_y = y - center_y;
    return from_center_x * from_center_x + from_center_y * from_center_y <= clear_radius * clear_radius;
}

static int iris_clears_whole_screen(float center_x, float center_y, float radius)
{
    float clear_radius;

    clear_radius = radius * IRIS_PATTERN_CLEAR_SHARE_OF_RADIUS;
    return point_is_within_clear_part_of_iris(0.0f, 0.0f, center_x, center_y, clear_radius)
        && point_is_within_clear_part_of_iris(RENDERER_WIDTH, 0.0f, center_x, center_y, clear_radius)
        && point_is_within_clear_part_of_iris(0.0f, RENDERER_HEIGHT, center_x, center_y, clear_radius)
        && point_is_within_clear_part_of_iris(RENDERER_WIDTH, RENDERER_HEIGHT, center_x, center_y, clear_radius);
}

struct iris_on_screen {
    struct renderer_rect square;
    float center_x;
    float center_y;
    float radius;
    float alpha;
};

static int irises_on_screen(const struct scene_effects *effects, const struct screen_view *view, struct iris_on_screen *circles)
{
    int count;
    int index;

    count = 0;
    for (index = 0; index < SCENE_IRIS_MAX; index++) {
        const struct scene_iris *iris;
        struct iris_on_screen *circle;

        iris = &effects->irises[index];
        if (!scene_effects_iris_is_drawn(effects, iris) || iris->alpha.value <= 0.0f) {
            continue;
        }
        circle = &circles[count];
        if (iris->is_on_the_screen) {
            circle->center_x = ds_x_to_screen(view, iris->x.value);
            circle->center_y = ds_y_to_screen(view, iris->y.value);
        } else {
            circle->center_x = world_x_to_screen(view, iris->x.value);
            circle->center_y = world_y_to_screen(view, iris->y.value);
        }
        circle->radius = scene_effects_iris_radius(iris) * VITA_PIXELS_PER_DS_PIXEL;
        circle->alpha = iris->alpha.value;
        circle->square.x = circle->center_x - circle->radius;
        circle->square.y = circle->center_y - circle->radius;
        circle->square.width = circle->radius * 2.0f;
        circle->square.height = circle->radius * 2.0f;
        count = count + 1;
    }
    return count;
}

static struct renderer_rect overlap_of(struct renderer_rect one, struct renderer_rect other)
{
    struct renderer_rect both;

    both.x = fmaxf(one.x, other.x);
    both.y = fmaxf(one.y, other.y);
    both.width = fmaxf(fminf(one.x + one.width, other.x + other.width) - both.x, 0.0f);
    both.height = fmaxf(fminf(one.y + one.height, other.y + other.height) - both.y, 0.0f);
    return both;
}

static int has_area(struct renderer_rect rect)
{
    return rect.width > 0.0f && rect.height > 0.0f;
}

static int circle_shares_its_square(const struct iris_on_screen *circles, int count, int mine)
{
    int index;

    for (index = 0; index < count; index++) {
        if (index != mine && has_area(overlap_of(circles[index].square, circles[mine].square))) {
            return 1;
        }
    }
    return 0;
}

static int next_circle_edge(const struct iris_on_screen *circles, int count, int is_across, float after, float most, float *edge)
{
    float nearest;
    int index;

    nearest = fminf((floorf(after / IRIS_TILE_PX) + 1.0f) * IRIS_TILE_PX, most);
    for (index = 0; index < count; index++) {
        float first;
        float last;

        first = is_across ? circles[index].square.x : circles[index].square.y;
        last = first + circles[index].radius * 2.0f;
        nearest = first > after && first < nearest ? first : nearest;
        nearest = last > after && last < nearest ? last : nearest;
    }
    *edge = nearest;
    return nearest > after;
}

static int circle_that_owns(const struct iris_on_screen *circles, int count, float x, float y)
{
    float nearest;
    int owner;
    int index;

    owner = -1;
    nearest = 0.0f;
    for (index = 0; index < count; index++) {
        float away;

        if (fabsf(x - circles[index].center_x) >= circles[index].radius || fabsf(y - circles[index].center_y) >= circles[index].radius) {
            continue;
        }
        away = hypotf(x - circles[index].center_x, y - circles[index].center_y) / circles[index].radius;
        if (owner < 0 || away < nearest) {
            owner = index;
            nearest = away;
        }
    }
    return owner;
}

static void draw_circle_part(const struct iris_on_screen *circle, struct renderer_rect part)
{
    struct renderer_rect texture_area;
    struct renderer_color edge;

    edge = white;
    edge.alpha = circle->alpha;
    texture_area.x = (part.x - circle->square.x) / circle->square.width;
    texture_area.y = (part.y - circle->square.y) / circle->square.height;
    texture_area.width = part.width / circle->square.width;
    texture_area.height = part.height / circle->square.height;
    renderer_draw_sprite(iris_texture, part, texture_area, edge);
}

//* squares that share ground are cut into tiles, so one circle's black corner cannot cover another circle
static void draw_circles_that_share_ground(const struct iris_on_screen *circles, int count)
{
    float top;
    float bottom;

    for (top = 0.0f; next_circle_edge(circles, count, 0, top, RENDERER_HEIGHT, &bottom); top = bottom) {
        float left;
        float right;

        for (left = 0.0f; next_circle_edge(circles, count, 1, left, RENDERER_WIDTH, &right); left = right) {
            struct renderer_rect tile;
            int owner;

            owner = circle_that_owns(circles, count, (left + right) / 2.0f, (top + bottom) / 2.0f);
            if (owner < 0 || !circle_shares_its_square(circles, count, owner)) {
                continue;
            }
            tile.x = left;
            tile.y = top;
            tile.width = right - left;
            tile.height = bottom - top;
            draw_circle_part(&circles[owner], tile);
        }
    }
}

static int cut_square_out(struct renderer_rect *rects, int count, struct renderer_rect square)
{
    int kept;
    int index;

    kept = count;
    for (index = count - 1; index >= 0; index--) {
        struct renderer_rect parts[SPOTLIGHT_MASK_RECTS_AROUND_AREA_MAX];
        int part_count;
        int part;

        if (!has_area(overlap_of(rects[index], square))) {
            continue;
        }
        part_count = spotlight_mask_rects_around_area(square, rects[index], parts);
        kept = kept - 1;
        rects[index] = rects[kept];
        for (part = 0; part < part_count && kept < IRIS_COVER_RECT_MAX; part++) {
            rects[kept] = parts[part];
            kept = kept + 1;
        }
    }
    return kept;
}

static void draw_irises(const struct scene_effects *effects, const struct screen_view *view)
{
    static struct renderer_rect rects[IRIS_COVER_RECT_MAX];
    struct iris_on_screen circles[SCENE_IRIS_MAX];
    struct renderer_color cover;
    int circles_share_ground;
    int rect_count;
    int count;
    int index;

    count = irises_on_screen(effects, view, circles);
    if (count == 0) {
        return;
    }
    cover = black;
    cover.alpha = 0.0f;
    circles_share_ground = 0;
    rects[0] = whole_screen_area();
    rect_count = 1;
    for (index = 0; index < count; index++) {
        if (iris_clears_whole_screen(circles[index].center_x, circles[index].center_y, circles[index].radius)) {
            return;
        }
        cover.alpha = fmaxf(cover.alpha, circles[index].alpha);
        rect_count = cut_square_out(rects, rect_count, circles[index].square);
    }
    for (index = 0; index < count && iris_texture != RENDERER_NO_TEXTURE; index++) {
        if (circle_shares_its_square(circles, count, index)) {
            circles_share_ground = 1;
        } else if (circles[index].radius > 0.0f) {
            renderer_draw_sprite(iris_texture, circles[index].square, whole_texture_area(), (struct renderer_color){ white.red, white.green, white.blue, circles[index].alpha });
        }
    }
    if (circles_share_ground) {
        draw_circles_that_share_ground(circles, count);
    }
    renderer_draw_filled_rects(rects, rect_count, cover);
}

static struct screen_view view_of_world_objects(const struct scene_stage *stage)
{
    struct screen_view view;

    view = view_of_stage(stage);
    return view_for_objects(stage, &view);
}

//* the living view's marks and labels show over the circles' black, and the ghost view's marks go under it
void scene_view_draw_light_circles(const struct scene_stage *stage)
{
    struct screen_view view;

    if (!stage->effects.ghost_view_is_up) {
        view = view_of_world_objects(stage);
        draw_irises(&stage->effects, &view);
    }
}

int scene_view_light_circles(const struct scene_stage *stage, struct scene_view_circle *circles)
{
    struct iris_on_screen on_screen[SCENE_IRIS_MAX];
    struct screen_view view;
    int count;
    int index;

    view = view_of_world_objects(stage);
    count = irises_on_screen(&stage->effects, &view, on_screen);
    for (index = 0; index < count; index++) {
        circles[index].center_x = on_screen[index].center_x;
        circles[index].center_y = on_screen[index].center_y;
        circles[index].radius = on_screen[index].radius;
    }
    return count;
}

static void draw_dim(const struct scene_effects *effects)
{
    struct renderer_color dim_color;

    if (effects->brightness.value < 1.0f) {
        dim_color = black;
        dim_color.alpha = 1.0f - effects->brightness.value;
        renderer_draw_filled_rect(whole_screen_area(), dim_color);
    }
}

static void draw_flash(const struct scene_effects *effects)
{
    struct renderer_color flash_color;

    if (effects->flash_level.value > 0.0f) {
        flash_color = white;
        flash_color.alpha = effects->flash_level.value;
        renderer_draw_filled_rect(whole_screen_area(), flash_color);
    }
}

static void draw_white_wipe(const struct scene_effects *effects)
{
    struct renderer_rect area;
    struct renderer_color color;

    if (effects->white_wipe_alpha <= 0.0f || effects->white_wipe_size <= 0.0f || white_wipe_texture == RENDERER_NO_TEXTURE) {
        return;
    }
    color = white;
    color.alpha = effects->white_wipe_alpha;
    area.width = effects->white_wipe_size * WHITE_WIPE_DIAMETER_PX;
    area.height = area.width;
    area.x = ((float)RENDERER_WIDTH - area.width) / 2.0f;
    area.y = ((float)RENDERER_HEIGHT - area.height) / 2.0f;
    renderer_draw_sprite(white_wipe_texture, area, whole_texture_area(), color);
}

static renderer_texture texture_of_pattern(void (*fill)(unsigned char *rgba_pixels, int size), int size, const char *failure)
{
    renderer_texture texture;
    unsigned char *pixels;

    texture = RENDERER_NO_TEXTURE;
    pixels = mem_alloc((unsigned int)(size * size) * 4u);
    if (pixels != NULL) {
        fill(pixels, size);
        texture = renderer_texture_create(pixels, size, size);
        mem_free(pixels);
    }
    if (texture == RENDERER_NO_TEXTURE) {
        run_log_write("%s", failure);
    }
    return texture;
}

void scene_view_start(void)
{
    iris_texture = texture_of_pattern(iris_pattern_fill, IRIS_TEXTURE_SIZE, "scene iris_texture_failed");
    white_wipe_texture = texture_of_pattern(white_wipe_pattern_fill, WHITE_WIPE_TEXTURE_SIZE, "scene white_wipe_texture_failed");
}

static void destroy_pattern(renderer_texture *texture)
{
    if (*texture != RENDERER_NO_TEXTURE) {
        renderer_texture_destroy(*texture);
    }
    *texture = RENDERER_NO_TEXTURE;
}

void scene_view_stop(void)
{
    destroy_pattern(&iris_texture);
    destroy_pattern(&white_wipe_texture);
}

static void draw_overlays(const struct scene_stage *stage, const struct screen_view *view)
{
    const struct scene_overlay *overlay;
    char grayscale_name[ASSET_NAME_MAX];
    float width;
    float height;
    int index;

    for (index = 0; index < SCENE_OVERLAY_MAX; index++) {
        overlay = &stage->layers.overlays[index];
        if (!overlay->in_use || overlay->behind_talk) {
            continue;
        }
        width = overlay->width * overlay->size_fraction;
        height = overlay->height * overlay->size_fraction;
        draw_texture_or_placeholder(art_under_the_screen_filter(stage, overlay->texture_name, grayscale_name), world_area_to_screen(view, overlay->shake_x + overlay->x + (overlay->width - width) / 2.0f, overlay->shake_y + overlay->y + (overlay->height - height) / 2.0f, width, height), whole_texture_area());
    }
}

float scene_view_narration_offset(const struct scene_stage *stage)
{
    float margin;
    float offset;

    if (stage->world_is_covered || stage->plate_count == 0 || scene_effects_cover_amount(&stage->effects) >= 1.0f) {
        return 0.0f;
    }
    margin = ((float)RENDERER_WIDTH - SCENE_VIEW_DS_SCREEN_WIDTH * VITA_PIXELS_PER_DS_PIXEL) / 2.0f;
    offset = view_of_stage(stage).moved_x * VITA_PIXELS_PER_DS_PIXEL;
    return fminf(margin, fmaxf(-margin, offset));
}

static void draw_text_line(const struct scene_text_line *line, float offset)
{
    const struct cached_texture *texture;
    struct renderer_rect area;
    struct renderer_color tint;

    texture = texture_cache_use_or_start_loading(line->texture_name);
    if (texture == NULL || texture->state == CACHED_TEXTURE_MISSING) {
        area.x = line->center_x + offset - MISSING_TEXT_MARKER_WIDTH / 2.0f;
        area.y = line->top_y;
        area.width = MISSING_TEXT_MARKER_WIDTH;
        area.height = MISSING_TEXT_MARKER_HEIGHT;
        renderer_draw_filled_rect(area, missing_texture_color);
        return;
    }
    if (texture->state != CACHED_TEXTURE_READY) {
        return;
    }
    area.x = line->center_x + offset - (float)texture->width / 2.0f;
    area.y = line->top_y;
    area.width = (float)texture->width;
    area.height = (float)texture->height;
    tint = white;
    tint.alpha = line->alpha;
    renderer_draw_sprite(texture->texture, area, whole_texture_area(), tint);
}

static void draw_text_lines(const struct scene_stage *stage)
{
    int index;
    float offset = 0.0f;
    int has_offset = 0;

    for (index = 0; index < SCENE_TEXT_LINE_MAX; index++) {
        if (stage->layers.text_lines[index].in_use && stage->layers.text_lines[index].alpha > 0.0f) {
            if (!has_offset) {
                offset = scene_view_narration_offset(stage);
                has_offset = 1;
            }
            draw_text_line(&stage->layers.text_lines[index], offset);
        }
    }
}

//* only the living view has objects over the fades
static int last_layer_under_the_fades(const struct scene_stage *stage)
{
    return stage->soul_mode_is_on ? HIGHER_THAN_ANY_LAYER : SCENE_LAYER_OVER_THE_FADES - 1;
}

static void draw_world_layers(const struct scene_stage *stage)
{
    struct screen_view view;

    struct screen_view objects_view;

    if (stage->world_is_covered) {
        renderer_draw_filled_rect(whole_screen_area(), black);
        return;
    }
    view = view_of_stage(stage);
    objects_view = view_for_objects(stage, &view);
    draw_background(stage, &view);
    draw_objects_in_layer_order(stage, &objects_view, LOWER_THAN_ANY_LAYER, last_layer_under_the_fades(stage));
    draw_black_around_art(&view);
}

static int beams_are_drawn;

int scene_view_has_a_beam_dark(const struct scene_stage *stage)
{
    return stage->effects.mask_is_on && !scene_effects_any_iris(&stage->effects) && scene_effects_any_beam_dark(&stage->effects);
}

void scene_view_draw_beams(const struct scene_stage *stage)
{
    struct screen_view view;

    beams_are_drawn = 1;
    if (stage->effects.mask_is_on && !scene_effects_any_iris(&stage->effects)) {
        view = view_of_world_objects(stage);
        draw_mask(&stage->effects, &view);
    }
}

static void draw_layers_over_the_world(const struct scene_stage *stage)
{
    struct renderer_rect room_edges;
    struct screen_view view;

    view = view_of_world_objects(stage);
    if (stage->effects.ghost_view_is_up) {
        draw_irises(&stage->effects, &view);
    }
    scene_view_draw_scripted_cover(&stage->effects);
    if (!stage->world_is_covered) {
        room_edges = scene_view_art_on_screen(stage);
        objects_stop_at = stage->plate_count > 0 ? &room_edges : NULL;
        draw_objects_in_layer_order(stage, &view, last_layer_under_the_fades(stage), HIGHER_THAN_ANY_LAYER);
        objects_stop_at = NULL;
    }
    if (!stage->soul_mode_is_on) {
        draw_overlays(stage, &view);
    }
    draw_white_wipe(&stage->effects);
    draw_dim(&stage->effects);
    renderer_glass_end();
}

static void draw_dissolve(const struct scene_effects *effects)
{
    struct renderer_rect area;
    float progress;
    float zoom;

    if (!effects->dissolve_is_on) {
        return;
    }
    progress = effects->dissolve_progress.value;
    zoom = 1.0f + (effects->dissolve_end_zoom - 1.0f) * progress;
    area.x = SCENE_VIEW_DISSOLVE_ANCHOR_X * (1.0f - zoom);
    area.y = SCENE_VIEW_DISSOLVE_ANCHOR_Y * (1.0f - zoom);
    area.width = RENDERER_WIDTH * zoom;
    area.height = RENDERER_HEIGHT * zoom;
    renderer_draw_snapshot(area, 1.0f - progress);
}

int scene_view_snapshot_stage(const struct scene_stage *stage)
{
    if (!renderer_snapshot_begin()) {
        return 0;
    }
    draw_world_layers(stage);
    scene_view_draw_light_circles(stage);
    scene_view_draw_beams(stage);
    draw_layers_over_the_world(stage);
    renderer_snapshot_end();
    beams_are_drawn = 0;
    return 1;
}

static int texture_is_still_loading(const char *texture_name)
{
    const struct cached_texture *texture;

    texture = texture_cache_use_or_start_loading(texture_name);
    return texture == NULL || texture->state == CACHED_TEXTURE_LOADING;
}

int scene_view_visible_art_is_loading(const struct scene_stage *stage)
{
    struct screen_view view;
    struct screen_view objects_view;
    char grayscale_name[ASSET_NAME_MAX];
    int is_loading;
    int index;

    is_loading = 0;
    view = view_of_stage(stage);
    objects_view = view_for_objects(stage, &view);
    for (index = 0; index < stage->plate_count && !stage->world_is_covered; index++) {
        const struct scene_plate *plate;

        plate = &stage->plates[index];
        if (area_is_on_screen(world_area_to_screen(&view, plate->x, plate->y, plate->width, plate->height)) && texture_is_still_loading(plate_art_name(stage, plate, grayscale_name))) {
            is_loading = 1;
        }
    }
    for (index = 0; index < SCENE_OBJECT_MAX && !stage->world_is_covered; index++) {
        const struct scene_object *object;
        const struct animation_frame *frame;

        object = &stage->objects[index];
        if (!object->in_use) {
            continue;
        }
        frame = animation_player_current_frame(&object->player);
        if (frame == NULL || animation_frame_is_blank(frame)) {
            continue;
        }
        if (object_is_hidden(stage, object)) {
            continue;
        }
        if (area_is_on_screen(world_area_to_screen(&objects_view, object->is_flipped ? object->x - frame->x - frame->width : object->x + frame->x, object->y + frame->y, frame->width, frame->height)) && texture_is_still_loading(object_art_name(stage, object, frame->texture_name, grayscale_name))) {
            is_loading = 1;
        }
    }
    for (index = 0; index < SCENE_OVERLAY_MAX; index++) {
        if (stage->layers.overlays[index].in_use && !stage->layers.overlays[index].behind_talk && texture_is_still_loading(stage->layers.overlays[index].texture_name)) {
            is_loading = 1;
        }
    }
    for (index = 0; index < SCENE_TEXT_LINE_MAX; index++) {
        if (stage->layers.text_lines[index].in_use && texture_is_still_loading(stage->layers.text_lines[index].texture_name)) {
            is_loading = 1;
        }
    }
    return is_loading;
}

void scene_view_screen_to_world(const struct scene_stage *stage, float screen_x, float screen_y, float *x, float *y)
{
    struct screen_view view;

    view = view_of_stage(stage);
    view = view_for_objects(stage, &view);
    *x = screen_x / VITA_PIXELS_PER_DS_PIXEL + view.left;
    *y = screen_y / VITA_PIXELS_PER_DS_PIXEL + view.top;
}

void scene_view_world_to_screen(const struct scene_stage *stage, float x, float y, float *screen_x, float *screen_y)
{
    struct screen_view view;

    view = view_of_stage(stage);
    view = view_for_objects(stage, &view);
    *screen_x = (x - view.left) * VITA_PIXELS_PER_DS_PIXEL;
    *screen_y = (y - view.top) * VITA_PIXELS_PER_DS_PIXEL;
}

void scene_view_forget_held_poses(void)
{
    memset(held_poses, 0, sizeof(held_poses));
}

void scene_view_draw_world(const struct scene_stage *stage)
{
    beams_are_drawn = 0;
    draw_world_layers(stage);
}

static void draw_black_fade(float fade_amount)
{
    struct renderer_color fade_color;

    if (fade_amount > 0.0f) {
        fade_color = black;
        fade_color.alpha = fade_amount;
        renderer_draw_filled_rect(whole_screen_area(), fade_color);
    }
}

void scene_view_draw_brightness(const struct scene_stage *stage)
{
    draw_flash(&stage->effects);
    draw_black_fade(stage->fade_amount);
}

int scene_view_light_reaches_the_film(const struct scene_effects *effects)
{
    return scene_effects_any_iris(effects) || effects->mask_is_on || effects->flash_level.value > 0.0f || effects->white_wipe_alpha > 0.0f;
}

void scene_view_draw_covers(const struct scene_stage *stage)
{
    if (!beams_are_drawn) {
        scene_view_draw_beams(stage);
    }
    beams_are_drawn = 0;
    draw_layers_over_the_world(stage);
    draw_dissolve(&stage->effects);
    draw_text_lines(stage);
    draw_flash(&stage->effects);
    if (stage->card_texture[0] != '\0') {
        draw_card(stage->card_texture);
    }
    draw_black_fade(stage->fade_amount);
}
