#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "animation_library.h"
#include "run_log.h"
#include "scene_stage.h"
#include "texture_cache.h"

static struct scene_stage stage;

static int frame_can_be_shown(const struct animation_frame *frame)
{
    const struct cached_texture *texture;

    if (animation_frame_is_blank(frame)) {
        return 1;
    }
    texture = texture_cache_use_or_start_loading(frame->texture_name);
    return texture != NULL && texture->state != CACHED_TEXTURE_LOADING;
}

static struct scene_object *find_object(const char *name)
{
    int index;

    for (index = 0; index < SCENE_OBJECT_MAX; index++) {
        if (stage.objects[index].in_use && strcmp(stage.objects[index].name, name) == 0) {
            return &stage.objects[index];
        }
    }
    return NULL;
}

static struct scene_object *find_free_object(void)
{
    int index;

    for (index = 0; index < SCENE_OBJECT_MAX; index++) {
        if (!stage.objects[index].in_use) {
            return &stage.objects[index];
        }
    }
    return NULL;
}

static void log_object_coverage(const struct scene_object *object)
{
    const struct animation *animation;

    animation = object->player.animation;
    if (animation == NULL) {
        return;
    }
    run_log_write("animation coverage object=%s name=%s frames_shown=%u frames_total=%u late_frames=%u",
        object->name, animation->name, animation_player_count_shown_frames(&object->player), animation->frame_count, object->player.late_frame_count);
}

static unsigned int frames_passed_over(unsigned int from, unsigned int to, unsigned int frame_count)
{
    return (to + frame_count - from - 1) % frame_count;
}

void scene_stage_reset(void)
{
    memset(&stage, 0, sizeof(stage));
    stage.background_color_level = SCENE_COLOR_LEVEL_NORMAL;
    scene_effects_reset(&stage.effects);
}

const struct scene_stage *scene_stage_view(void)
{
    return &stage;
}

struct scene_effects *scene_stage_effects(void)
{
    return &stage.effects;
}

struct scene_layers *scene_stage_layers(void)
{
    return &stage.layers;
}

void scene_stage_request_animation_textures(const struct animation *animation)
{
    unsigned int frame;

    for (frame = 0; frame < animation->frame_count; frame++) {
        if (!animation_frame_is_blank(&animation->frames[frame])) {
            texture_cache_use_or_start_loading(animation->frames[frame].texture_name);
        }
    }
}

static int set_object_without_reading_ahead(const char *object_name, const char *animation_name, float x, float y, int layer, int is_flipped)
{
    const struct animation *animation;
    struct scene_object *object;

    animation = animation_library_load(animation_name);
    if (animation == NULL) {
        return 0;
    }
    object = find_object(object_name);
    if (object != NULL) {
        log_object_coverage(object);
    } else {
        object = find_free_object();
        if (object == NULL) {
            run_log_write("scene too_many_objects name=%s", object_name);
            return 0;
        }
        object->has_soul_tint = 0;
        object->is_outlined = 0;
        object->color_level = SCENE_COLOR_LEVEL_NORMAL;
        object->color_filter = 0;
        object->keeps_its_colors = 0;
        object->hides_in_living_view = 0;
        object->hides_in_soul_view = 0;
        object->ghost_copy_level = SCENE_NO_GHOST_COPY;
        object->flash_alpha = 0.0f;
        object->repeat_width = 0.0f;
    }
    snprintf(object->name, sizeof(object->name), "%s", object_name);
    animation_player_start(&object->player, animation);
    object->x = x;
    object->y = y;
    object->layer = layer;
    object->is_flipped = is_flipped;
    object->in_use = 1;
    return 1;
}

int scene_stage_set_object(const char *object_name, const char *animation_name, float x, float y, int layer, int is_flipped)
{
    const struct scene_object *object;

    if (!set_object_without_reading_ahead(object_name, animation_name, x, y, layer, is_flipped)) {
        return 0;
    }
    object = find_object(object_name);
    scene_stage_request_animation_textures(object->player.animation);
    return 1;
}

static void show_object_frame(struct scene_object *object, int frame_index)
{
    unsigned int previous_frame;

    previous_frame = object->player.frame_index;
    animation_player_show_frame(&object->player, (unsigned int)frame_index);
    if (object->player.frame_index != previous_frame) {
        run_log_write("frame_change object=%s from=%u to=%u passed_over=%u", object->name, previous_frame, object->player.frame_index, frames_passed_over(previous_frame, object->player.frame_index, object->player.animation->frame_count));
    }
}

void scene_stage_place_object(const char *object_name, const char *animation_name, float x, float y, int layer, int frame_index)
{
    struct scene_object *object;

    object = find_object(object_name);
    if (object == NULL || object->player.animation == NULL || strcmp(object->player.animation->name, animation_name) != 0) {
        if (!set_object_without_reading_ahead(object_name, animation_name, x, y, layer, 0)) {
            return;
        }
        object = find_object(object_name);
    }
    object->x = x;
    object->y = y;
    object->layer = layer;
    show_object_frame(object, frame_index);
}

void scene_stage_set_object_flipped(const char *object_name, int is_flipped)
{
    struct scene_object *object;

    object = find_object(object_name);
    if (object != NULL) {
        object->is_flipped = is_flipped;
    }
}

void scene_stage_set_object_color_level(const char *object_name, int level)
{
    struct scene_object *object;

    object = find_object(object_name);
    if (object != NULL) {
        object->color_level = level;
    }
}

void scene_stage_set_object_color_filter(const char *object_name, int filter)
{
    struct scene_object *object;

    object = find_object(object_name);
    if (object != NULL) {
        object->color_filter = filter;
    }
}

void scene_stage_set_object_keeps_its_colors(const char *object_name, int is_on)
{
    struct scene_object *object;

    object = find_object(object_name);
    if (object != NULL) {
        object->keeps_its_colors = is_on;
    }
}

void scene_stage_set_object_ghost_copy(const char *object_name, int level)
{
    struct scene_object *object;

    object = find_object(object_name);
    if (object != NULL) {
        object->ghost_copy_level = level;
    }
}

void scene_stage_set_object_flash(const char *object_name, float alpha)
{
    struct scene_object *object;
    int index;

    for (index = 0; index < SCENE_OBJECT_MAX; index++) {
        stage.objects[index].flash_alpha = 0.0f;
    }
    object = object_name != NULL ? find_object(object_name) : NULL;
    if (object != NULL) {
        object->flash_alpha = alpha;
    }
}

void scene_stage_set_background_color_level(int level)
{
    stage.background_color_level = level;
}

void scene_stage_set_object_origin(float x, float y)
{
    stage.object_origin_x = x;
    stage.object_origin_y = y;
}

void scene_stage_set_object_views(const char *object_name, int shows_in_living_view, int shows_in_soul_view)
{
    struct scene_object *object;

    object = find_object(object_name);
    if (object != NULL) {
        object->hides_in_living_view = !shows_in_living_view;
        object->hides_in_soul_view = !shows_in_soul_view;
    }
}

void scene_stage_set_mono_mode(int is_on)
{
    stage.mono_mode_is_on = is_on;
    stage.camera_tone_is_on = 0;
    stage.new_art_keeps_its_colors = 0;
    stage.greys_begun = stage.greys_begun + (is_on ? 1 : 0);
    scene_effects_set_grey(&stage.effects, is_on ? 1.0f : 0.0f);
}

void scene_stage_set_camera_tone(void)
{
    scene_stage_set_mono_mode(1);
    stage.camera_tone_is_on = 1;
}

void scene_stage_fade_to_mono(int ticks)
{
    stage.mono_mode_is_on = 1;
    stage.camera_tone_is_on = 0;
    stage.new_art_keeps_its_colors = 1;
    stage.greys_begun = stage.greys_begun + 1;
    scene_effects_fade_to_grey(&stage.effects, ticks);
}

int scene_stage_is_all_grey(void)
{
    return stage.mono_mode_is_on && stage.effects.grey_level.value >= 1.0f;
}

//* a grey effect outlasts op 0x13 with 0, and only what loads after the op has colors
void scene_stage_spare_new_art_from_grey(void)
{
    stage.new_art_keeps_its_colors = stage.mono_mode_is_on;
}

//* 0 means new art is not spared, any other value names the grey it is spared from
int scene_stage_grey_new_art_is_spared(void)
{
    return stage.mono_mode_is_on && stage.new_art_keeps_its_colors ? stage.greys_begun : 0;
}

void scene_stage_set_soul_mode(int is_on)
{
    stage.soul_mode_is_on = is_on;
    stage.effects.ghost_view_is_up = is_on;
}

void scene_stage_set_world_covered(int is_on)
{
    stage.world_is_covered = is_on != 0;
}

void scene_stage_set_object_soul_tint(const char *object_name, float red, float green, float blue, float alpha, int paint, int turns_with_ghost)
{
    struct scene_object *object;

    object = find_object(object_name);
    if (object != NULL) {
        object->has_soul_tint = 1;
        object->soul_red = red;
        object->soul_green = green;
        object->soul_blue = blue;
        object->soul_alpha = alpha;
        object->soul_paint = paint;
        object->soul_turns_with_ghost = turns_with_ghost;
    }
}

void scene_stage_clear_object_soul_tint(const char *object_name)
{
    struct scene_object *object;

    object = find_object(object_name);
    if (object != NULL) {
        object->has_soul_tint = 0;
    }
}

void scene_stage_outline_object(const char *object_name, float red, float green, float blue)
{
    struct scene_object *object;

    object = find_object(object_name);
    if (object != NULL) {
        object->is_outlined = 1;
        object->outline_red = red;
        object->outline_green = green;
        object->outline_blue = blue;
    }
}

void scene_stage_clear_outlines(void)
{
    int index;

    for (index = 0; index < SCENE_OBJECT_MAX; index++) {
        stage.objects[index].is_outlined = 0;
    }
}

void scene_stage_set_last_plate_ghost_textures(const char *missile_texture_name, const char *boss_texture_name)
{
    struct scene_plate *plate;

    if (stage.plate_count == 0) {
        return;
    }
    plate = &stage.plates[stage.plate_count - 1];
    snprintf(plate->missile_texture_name, sizeof(plate->missile_texture_name), "%s", missile_texture_name);
    snprintf(plate->boss_texture_name, sizeof(plate->boss_texture_name), "%s", boss_texture_name);
}

void scene_stage_set_soul_ghost(int ghost)
{
    stage.soul_ghost = ghost;
}

int scene_stage_soul_ghost(void)
{
    return stage.soul_ghost;
}

void scene_stage_set_last_plate_soul_texture(const char *texture_name)
{
    if (stage.plate_count > 0) {
        snprintf(stage.plates[stage.plate_count - 1].soul_texture_name, sizeof(stage.plates[stage.plate_count - 1].soul_texture_name), "%s", texture_name);
    }
}

int scene_stage_plays_animation(const struct animation *animation)
{
    int index;

    for (index = 0; index < SCENE_OBJECT_MAX; index++) {
        if (stage.objects[index].in_use && stage.objects[index].player.animation == animation) {
            return 1;
        }
    }
    return 0;
}

void scene_stage_remove_object(const char *object_name)
{
    struct scene_object *object;

    object = find_object(object_name);
    if (object != NULL) {
        log_object_coverage(object);
        object->in_use = 0;
    }
}

void scene_stage_clear_room(void)
{
    int index;

    scene_stage_clear_plates();
    stage.background_color_level = SCENE_COLOR_LEVEL_NORMAL;
    scene_layers_clear_overlays(&stage.layers);
    for (index = 0; index < SCENE_OBJECT_MAX; index++) {
        if (stage.objects[index].in_use) {
            log_object_coverage(&stage.objects[index]);
            stage.objects[index].in_use = 0;
        }
    }
}

void scene_stage_clear_plates(void)
{
    stage.plate_count = 0;
    stage.background_loops = 0;
}

//* the picture stays where the loop left it until the next room, as func_0200f1e0 only places it again when the camera moves
void scene_stage_set_background_loop(float position)
{
    stage.background_loops = 1;
    stage.background_loop_position = position;
}

void scene_stage_set_object_repeat(const char *object_name, float width)
{
    struct scene_object *object;

    object = find_object(object_name);
    if (object != NULL) {
        object->repeat_width = width;
    }
}

void scene_stage_add_plate(const char *texture_name, float x, float y, float width, float height)
{
    struct scene_plate *plate;

    if (stage.plate_count >= SCENE_PLATE_MAX) {
        run_log_write("scene too_many_plates name=%s", texture_name);
        return;
    }
    plate = &stage.plates[stage.plate_count];
    memset(plate, 0, sizeof(*plate));
    snprintf(plate->texture_name, sizeof(plate->texture_name), "%s", texture_name);
    plate->x = x;
    plate->y = y;
    plate->width = width;
    plate->height = height;
    stage.plate_count = stage.plate_count + 1;
    texture_cache_use_or_start_loading(texture_name);
}

void scene_stage_set_camera(float x, float y)
{
    stage.camera_x = x;
    stage.camera_y = y;
}

void scene_stage_shake_camera(float x, float y)
{
    stage.shake_x = x;
    stage.shake_y = y;
}

void scene_stage_show_card(const char *texture_name)
{
    snprintf(stage.card_texture, sizeof(stage.card_texture), "%s", texture_name);
}

void scene_stage_hide_card(void)
{
    stage.card_texture[0] = '\0';
}

void scene_stage_set_fade(float fade_amount)
{
    stage.fade_amount = fade_amount;
}

float scene_stage_cover_amount(void)
{
    return 1.0f - (1.0f - stage.fade_amount) * (1.0f - scene_effects_cover_amount(&stage.effects));
}

static void advance_object(struct scene_object *object, unsigned long long elapsed_us)
{
    unsigned int previous_frame;

    previous_frame = object->player.frame_index;
    animation_player_advance(&object->player, elapsed_us, frame_can_be_shown);
    if (object->player.frame_index != previous_frame) {
        run_log_write("frame_change object=%s from=%u to=%u passed_over=%u", object->name, previous_frame, object->player.frame_index, frames_passed_over(previous_frame, object->player.frame_index, object->player.animation->frame_count));
    }
}

void scene_stage_advance_objects(unsigned long long elapsed_us)
{
    int index;

    for (index = 0; index < SCENE_OBJECT_MAX; index++) {
        if (stage.objects[index].in_use) {
            advance_object(&stage.objects[index], elapsed_us);
        }
    }
}

void scene_stage_log_coverage(void)
{
    int index;

    for (index = 0; index < SCENE_OBJECT_MAX; index++) {
        if (stage.objects[index].in_use) {
            log_object_coverage(&stage.objects[index]);
        }
    }
}
