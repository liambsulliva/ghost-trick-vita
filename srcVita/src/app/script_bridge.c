#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "animation.h"
#include "class_effects.h"
#include "clock.h"
#include "music_engine.h"
#include "run_log.h"
#include "scene_stage.h"
#include "scene_view.h"
#include "script_ui_view.h"
#include "script_background_loop.h"
#include "script_bridge.h"
#include "script_classes.h"
#include "script_player.h"
#include "script_view.h"
#include "sound_engine.h"
#include "soul_transition.h"
#include "texture_cache.h"
#include "ds_units.h"
#include "read_ahead.h"

#define ALL_EFFECTS_NAME "*"
#define DIM_LEVEL_WHEN_FULL (1.0f - (float)SCRIPT_NARRATION_DIM_TOP_LEVEL / (float)NATIVE_ALPHA_FULL)
#define CARD_FADE_IN_STARTS 22
#define CARD_FADE_IN_ENDS 31
#define CARD_FADE_OUT_STARTS 242
#define CARD_FADE_OUT_ENDS 273
#define PENDING_OVERLAY_MAX 64
#define OVERLAYS_PER_BALLOON SCRIPT_BALLOON_PART_MAX
#define BALLOON_SHAKE_DS_PIXELS_PER_STRENGTH 2.0f
#define DS_TICKS_PER_FRAME 4
#define LOGGED_ONCE_MAX 256
#define LOG_FOR_TOOLS_DISSOLVE "scene dissolve ticks=%d end_zoom=%.3f snapshot=%d snapshot_us=%llu"

struct pending_overlay {
    int in_use;
    unsigned int due_tick;
    int is_hide;
    int overlay_id;
    const struct script_balloon_part *part;
    float center_x;
    float center_y;
};

static const struct script_tables *tables;
static unsigned int tick;

static int card_is_showing;
static unsigned int card_started_tick;
static int black_level;
static int white_level;
static int mask_fade_is_alive;
static int mask_fade_is_white;
static float mask_fade_alpha;
static int zoom_ticks_left;
#define NO_SOUL_TEXTURE "-"
#define SCREEN_FILTER_NONE 0
#define SCREEN_FILTER_GRAYSCALE 1
#define SCREEN_FILTER_CAMERA 6
#define ALL_SOUND_LOOPS "*"

static int soul_vision_is_on;
static int mask_is_on;
#define NO_MOVIE_SOUND -1
//* the ten year rewind halves the music under its own sound, func_ov004_020d75f8
#define FINAL_MOVIE_SOUND_KIND 491
#define FINAL_MOVIE_MUSIC_VOLUME 128
#define FINAL_MOVIE_MUSIC_TICKS 30
//* native func_020472f0 raises its grey by 0x800 a tick up to 0x1f000 when a script gives no time
#define GREY_WORLD_TICKS 62

typedef char the_stage_holds_every_script_object[SCENE_OBJECT_MAX >= SCRIPT_OBJECT_MAX ? 1 : -1];
static int movie_sound_kind_waiting = NO_MOVIE_SOUND;
static unsigned int movie_started_at_tick;
static const struct script_balloon_row *open_balloon_rows[SCRIPT_BALLOON_MAX];
static struct pending_overlay pending_overlays[PENDING_OVERLAY_MAX];
static char logged_once[LOGGED_ONCE_MAX][ASSET_NAME_MAX];
static int logged_once_count;
static int log_once_full_was_logged;

static void write_cue(const char *kind, const char *name)
{
    run_log_write("cue tick=%u kind=%s name=%s", script_player_tick(), kind, name);
}

static void log_once(const char *what, const char *name)
{
    char key[ASSET_NAME_MAX];
    int index;

    snprintf(key, sizeof(key), "%s %s", what, name);
    for (index = 0; index < logged_once_count; index++) {
        if (strcmp(logged_once[index], key) == 0) {
            return;
        }
    }
    if (logged_once_count >= LOGGED_ONCE_MAX) {
        if (!log_once_full_was_logged) {
            run_log_write("script log_once_full kept=%d", LOGGED_ONCE_MAX);
            log_once_full_was_logged = 1;
        }
        return;
    }
    snprintf(logged_once[logged_once_count], sizeof(logged_once[logged_once_count]), "%s", key);
    logged_once_count = logged_once_count + 1;
    run_log_write("script %s name=%s", what, name);
}

static char grey_world_effect[ASSET_NAME_MAX];

static void on_swirl_changed(int is_on)
{
    script_view_swirl_changed(is_on);
    scene_stage_set_world_covered(is_on);
}

static void on_stage_cleared(void)
{
    float white_wipe_size;
    float white_wipe_alpha;

    white_wipe_size = scene_stage_effects()->white_wipe_size;
    white_wipe_alpha = scene_stage_effects()->white_wipe_alpha;
    scene_stage_clear_room();
    scene_layers_clear(scene_stage_layers());
    scene_effects_reset(scene_stage_effects());
    scene_effects_set_flash(scene_stage_effects(), (float)white_level / ((float)NATIVE_BRIGHTNESS_SCALE));
    scene_effects_set_white_wipe(scene_stage_effects(), white_wipe_size, white_wipe_alpha);
    mask_is_on = 0;
    scene_view_forget_held_poses();
    script_view_effects_cleared();
    script_view_free_units_cleared();
    scene_stage_hide_card();
    card_is_showing = 0;
    memset(open_balloon_rows, 0, sizeof(open_balloon_rows));
    memset(pending_overlays, 0, sizeof(pending_overlays));
    script_view_talk_changed(NULL);
    script_view_film_frame_cleared();
    on_swirl_changed(0);
    script_view_screen_still_changed(0, 0);
    scene_stage_set_mono_mode(0);
    grey_world_effect[0] = '\0';
    mask_fade_alpha = 0.0f;
    mask_fade_is_alive = 0;
    mask_fade_is_white = 0;
    sound_request_stop_loop(ALL_SOUND_LOOPS, 0);
    script_ui_view_stop_clips();
}

static void on_scene_change_was_forced(void)
{
    write_cue("music_stop", "-");
    music_request_stop(0);
}

static void on_ui_clip_started(const char *name, int level_from, int level_to)
{
    write_cue("ui_clip", name);
    script_ui_view_clip_started(name, level_from, level_to);
}

static void on_death_card_line_changed(int place, int clock)
{
    script_ui_view_set_death_card_line(place, clock);
}

static void on_world_origin_changed(int x, int y)
{
    scene_stage_set_object_origin((float)x, (float)y);
}

static void on_camera_moved(int x, int y)
{
    scene_stage_set_camera((float)x, (float)y);
}

static void on_camera_shaken(int x, int y)
{
    scene_stage_shake_camera((float)x, (float)y);
}

static void on_screen_filter_changed(int mode)
{
    if (mode == SCREEN_FILTER_CAMERA) {
        scene_stage_set_camera_tone();
        return;
    }
    //* native func_0200e930 gives every color back on 0, but not to the still picture a grey effect holds
    if (mode == SCREEN_FILTER_NONE && grey_world_effect[0] != '\0') {
        scene_stage_spare_new_art_from_grey();
        return;
    }
    scene_stage_set_mono_mode(mode == SCREEN_FILTER_GRAYSCALE);
}

static void on_mask_fade_color_changed(int is_white)
{
    mask_fade_is_white = is_white;
}

static void on_sounds_stopped(int fade_ticks)
{
    sound_request_fade_out(fade_ticks);
}

static void on_named_sounds_stopped(const char *tag, int fade_ticks)
{
    sound_request_stop_loop(tag, fade_ticks);
}

static void on_sound_kind_stopped(int kind)
{
    const char *name;

    name = script_tables_sound_name(tables, kind);
    if (name != NULL) {
        sound_request_stop_clip(name);
    }
}

static void on_music_volume_changed(int volume, int ticks)
{
    music_request_volume(volume, ticks);
}

static void on_talk_changed(const struct script_talk_view *view)
{
    script_view_talk_changed(view);
}

static void on_room_loaded(int room, int camera_x, int camera_y)
{
    char name[16];
    int found;
    int index;

    snprintf(name, sizeof(name), "%d", room);
    write_cue("room", name);
    script_view_set_room(room);
    scene_stage_clear_plates();
    found = 0;
    for (index = 0; index < tables->room_plate_count; index++) {
        const struct script_room_plate *plate;

        plate = &tables->room_plates[index];
        if (plate->room == room) {
            scene_stage_add_plate(plate->texture_name, plate->x, plate->y, plate->width, plate->height);
            if (strcmp(plate->soul_texture_name, NO_SOUL_TEXTURE) != 0) {
                scene_stage_set_last_plate_soul_texture(plate->soul_texture_name);
            }
            scene_stage_set_last_plate_ghost_textures(strcmp(plate->missile_texture_name, NO_SOUL_TEXTURE) != 0 ? plate->missile_texture_name : "", strcmp(plate->boss_texture_name, NO_SOUL_TEXTURE) != 0 ? plate->boss_texture_name : "");
            found = 1;
        }
    }
    if (!found && (room < 0 || room >= SCRIPT_ROOM_ID_MAX || tables->room_bounds[room].width <= 0)) {
        log_once("no_room_row", name);
    }
    scene_stage_set_camera((float)camera_x, (float)camera_y);
}

static void on_camera_cut(int x, int y)
{
    write_cue("camera", "cut");
    scene_stage_set_camera((float)x, (float)y);
}

static int record_of(const struct script_actor_view *actor, int records_per_frame)
{
    if (actor->frame_word_index < 0) {
        return 0;
    }
    return actor->frame_word_index * records_per_frame + (actor->ticks_into_frame * records_per_frame) / DS_TICKS_PER_FRAME;
}

static void on_soul_object_styled(const char *object_name, unsigned int class_id, int has_core, enum script_soul_look look, int is_dead, int is_scripted_view)
{
    const struct script_soul_style *style;

    style = script_tables_ghost_view_style(tables, class_id, has_core, look, is_dead, is_scripted_view);
    if (style != NULL) {
        scene_stage_set_object_soul_tint(object_name, style->red, style->green, style->blue, style->alpha, style->paint, style->turns_with_ghost);
        return;
    }
    scene_stage_clear_object_soul_tint(object_name);
    if (script_class_needs_a_ghost_view_look(class_id)) {
        log_once("gimmick_has_no_look", object_name);
    }
}

//* native func_0200ef98 loads the outline's palette, the one the object the ghost is in wears
static void on_soul_object_outlined(const char *object_name)
{
    const struct script_soul_style *style;

    if (object_name == NULL) {
        scene_stage_clear_outlines();
        return;
    }
    style = script_tables_soul_style(tables, 0, 0, 0, SCRIPT_SOUL_LOOK_ACTIVE, 0);
    if (style != NULL) {
        scene_stage_outline_object(object_name, style->red, style->green, style->blue);
    }
}

static void on_actor_changed(const struct script_actor_view *actor)
{
    const struct script_motion_row *row;

    if (!actor->is_visible) {
        scene_stage_remove_object(actor->name);
        return;
    }
    row = script_tables_find_motion(tables, actor->file_name, actor->table_offset);
    if (row == NULL) {
        log_once("no_motion_row", actor->name);
        return;
    }
    scene_stage_place_object(actor->name, row->animation_name, (float)actor->x, (float)actor->y, script_class_layer(actor->class_id, actor->level, actor->creation_index), record_of(actor, row->records_per_frame));
    scene_stage_set_object_flipped(actor->name, actor->is_flipped);
    scene_stage_set_object_color_level(actor->name, actor->color_level);
    scene_stage_set_object_color_filter(actor->name, actor->color_filter);
    scene_stage_set_object_keeps_its_colors(actor->name, actor->keeps_its_colors);
    scene_stage_set_object_views(actor->name, script_class_draws_in_living_view(actor->class_id), script_class_draws_in_soul_view(actor->class_id));
    scene_stage_set_object_ghost_copy(actor->name, actor->ghost_copy_level);
}

static void on_background_loop_moved(int position)
{
    scene_stage_set_background_loop((float)position);
}

static void on_free_unit_changed(int index, int in_use, unsigned int class_id, float x, float y, float depth)
{
    const char *light;

    light = script_class_light_animation(class_id);
    if (light == NULL) {
        script_view_free_unit_changed(index, in_use, class_id, x, y, depth);
        return;
    }
    if (!in_use) {
        scene_stage_remove_object(light);
        return;
    }
    scene_stage_place_object(light, light, x + SCENE_VIEW_DS_SCREEN_WIDTH / 2.0f, y + SCENE_VIEW_DS_SCREEN_HEIGHT / 2.0f, script_class_layer(class_id, script_class_default_level(class_id), 0), 0);
    scene_stage_set_object_repeat(light, (float)SCRIPT_BACKGROUND_LOOP_WIDTH);
    scene_stage_set_object_views(light, 1, 0);
}

static void on_background_color_level_changed(int level)
{
    scene_stage_set_background_color_level(level);
}

static void on_brightness_changed(int signed_level)
{
    black_level = signed_level < 0 ? -signed_level : 0;
    white_level = signed_level > 0 ? signed_level : 0;
    scene_effects_set_flash(scene_stage_effects(), (float)white_level / ((float)NATIVE_BRIGHTNESS_SCALE));
}

static void on_white_wipe_changed(float size, float alpha)
{
    scene_effects_set_white_wipe(scene_stage_effects(), size, alpha);
}

static void turn_the_world_grey(const char *name, float x)
{
    snprintf(grey_world_effect, sizeof(grey_world_effect), "%s", name);
    scene_stage_fade_to_mono(x >= 1.0f ? (int)x : GREY_WORLD_TICKS);
}

static void hide_the_card(void)
{
    if (!card_is_showing) {
        return;
    }
    card_is_showing = 0;
    scene_stage_hide_card();
    write_cue("card", "hide");
}

static void on_mask_fade_changed(int is_alive, int alpha)
{
    mask_fade_alpha = (float)alpha / ((float)NATIVE_ALPHA_FULL);
    mask_fade_is_alive = is_alive;
    if (!is_alive) {
        mask_fade_is_white = 0;
        mask_fade_alpha = 0.0f;
    }
    if (!is_alive) {
        hide_the_card();
    }
}

static void on_beam_created(const char *name, float apex_x, float apex_y, float base_x, float base_y, float half_width, float cover_alpha)
{
    write_cue("beam", name);
    scene_effects_create_beam(scene_stage_effects(), name, apex_x, apex_y, base_x, base_y, half_width);
    scene_effects_ramp_beam_cover(scene_stage_effects(), name, cover_alpha, 0);
}

static void on_beam_pinned(const char *name, int is_on_the_screen)
{
    scene_effects_pin_beam(scene_stage_effects(), name, is_on_the_screen);
}

static void on_beam_layered(const char *name, int layer)
{
    scene_effects_layer_beam(scene_stage_effects(), name, layer);
}

static void on_beam_cover_ramped(const char *name, float cover_alpha, int ticks)
{
    write_cue("beam", name);
    scene_effects_ramp_beam_cover(scene_stage_effects(), name, cover_alpha, ticks);
}

static void on_beam_width_ramped(const char *name, float half_width, int ticks)
{
    const struct scene_beam *beam;

    write_cue("beam", name);
    beam = scene_effects_find_beam(scene_stage_effects(), name);
    if (beam != NULL) {
        scene_effects_animate_beam(scene_stage_effects(), name, beam->base_x.value, beam->base_y.value, half_width, ticks);
    }
}

static void on_beam_base_ramped(const char *name, float base_x, float base_y, int ticks)
{
    const struct scene_beam *beam;

    write_cue("beam", name);
    beam = scene_effects_find_beam(scene_stage_effects(), name);
    if (beam != NULL) {
        scene_effects_animate_beam(scene_stage_effects(), name, base_x, base_y, beam->half_width.value, ticks);
    }
}

static void on_beam_apex_ramped(const char *name, float apex_x, float apex_y, int ticks)
{
    write_cue("beam", name);
    scene_effects_move_beam_apex(scene_stage_effects(), name, apex_x, apex_y, ticks);
}

static void on_beam_deleted(const char *name)
{
    write_cue("beam", name);
    scene_effects_delete_beam(scene_stage_effects(), name);
}

static void on_iris_created(const char *name, float x, float y, float radius, float alpha, int shows_in_the_ghost_view)
{
    write_cue("iris_create", name);
    scene_effects_create_iris(scene_stage_effects(), name, x, y, radius, alpha, shows_in_the_ghost_view);
}

static void on_iris_radius_ramped(const char *name, float radius, int ticks)
{
    write_cue("iris", name);
    scene_effects_ramp_iris_radius(scene_stage_effects(), name, radius, ticks);
}

static void on_iris_alpha_ramped(const char *name, float alpha, int ticks)
{
    write_cue("iris_alpha", name);
    scene_effects_ramp_iris_alpha(scene_stage_effects(), name, alpha, ticks);
}

static void on_iris_moved(const char *name, float x, float y, int ticks)
{
    write_cue("iris_move", name);
    scene_effects_move_iris(scene_stage_effects(), name, x, y, ticks);
}

static void on_iris_placed(const char *name, float x, float y)
{
    scene_effects_place_iris(scene_stage_effects(), name, x, y);
}

static void on_iris_pinned(const char *name, int is_on_the_screen)
{
    scene_effects_pin_iris(scene_stage_effects(), name, is_on_the_screen);
}

static void on_iris_deleted(const char *name)
{
    write_cue("iris_delete", name);
    scene_effects_delete_iris(scene_stage_effects(), name);
}

static void start_dissolve(const struct script_effect_row *row, const char *name)
{
    unsigned long long started_us;
    int has_snapshot;

    write_cue("dissolve", name);
    started_us = clock_now_us();
    has_snapshot = scene_view_snapshot_stage(scene_stage_view());
    if (has_snapshot) {
        scene_effects_start_dissolve(scene_stage_effects(), row->end_zoom, row->ticks);
    }
    zoom_ticks_left = row->ticks;
    run_log_write(LOG_FOR_TOOLS_DISSOLVE, row->ticks, row->end_zoom, has_snapshot, clock_now_us() - started_us);
}

static void start_card(const char *name, const char *texture_name)
{
    write_cue("card", name);
    scene_stage_show_card(texture_name);
    card_is_showing = 1;
    card_started_tick = tick;
}

static void on_sound_played(int kind);

static void on_phone_split_spawned(int id, const char *name, const struct phone_split_request *request)
{
    const struct script_effect_row *row;
    const struct scene_stage *stage;
    struct phone_split_spawn spawn;
    float camera_x;
    float left_px;
    float top_px;

    row = script_tables_find_effect(tables, id);
    if (row == NULL || row->kind != SCRIPT_EFFECT_PHONE_SPLIT) {
        return;
    }
    stage = scene_stage_view();
    camera_x = stage->camera_x + stage->shake_x - stage->object_origin_x;
    scene_view_world_to_screen(stage, camera_x, stage->camera_y + stage->shake_y - stage->object_origin_y, &left_px, &top_px);
    phone_split_plan(request, camera_x, left_px, &spawn);
    script_view_phone_split_spawned(row, name, &spawn);
}

static void on_effect_spawned(int id, const char *name, float x, float y)
{
    const struct script_effect_row *row;
    const struct script_fx_movie *fx_movie;
    const struct class_effect_spec *class_spec;
    char text[64];

    row = script_tables_find_effect(tables, id);
    if (row == NULL) {
        class_spec = class_effects_find(id);
        if (class_spec != NULL) {
            if (class_spec->kind == CLASS_EFFECT_DRAWN_ELSEWHERE) {
                if (class_spec->variant == 1) {
                    turn_the_world_grey(name, x);
                }
                return;
            }
            script_view_class_effect_spawned(class_spec, name, x, y);
            return;
        }
        snprintf(text, sizeof(text), "%d %s", id, name);
        log_once("effect_not_drawn", text);
        return;
    }
    switch (row->kind) {
    case SCRIPT_EFFECT_CARD:
        start_card(name, row->texture_name);
        break;
    case SCRIPT_EFFECT_UI_CLIP:
        script_ui_view_clip_started(row->texture_name, 0, 0);
        break;
    case SCRIPT_EFFECT_GREY_WORLD:
        turn_the_world_grey(name, x);
        break;
    case SCRIPT_EFFECT_DISSOLVE:
        start_dissolve(row, name);
        break;
    case SCRIPT_EFFECT_WHITE_FILTER:
    case SCRIPT_EFFECT_PHONE_SPLIT:
        break;
    case SCRIPT_EFFECT_MOVIE:
        fx_movie = script_tables_find_fx_movie(tables, row->texture_name);
        if (fx_movie != NULL && fx_movie->sound_kind >= 0) {
            on_sound_played(fx_movie->sound_kind);
        }
        script_view_effect_spawned(row, name, x, y);
        break;
    default:
        script_view_effect_spawned(row, name, x, y);
        break;
    }
}

static void on_effect_deleted(const char *name)
{
    if (grey_world_effect[0] != '\0' && (strcmp(name, ALL_EFFECTS_NAME) == 0 || strcmp(name, grey_world_effect) == 0)) {
        grey_world_effect[0] = '\0';
        scene_stage_set_mono_mode(0);
    }
    script_view_effect_deleted(name);
}

static void show_group(const char *label, int group)
{
    char row_label[ASSET_NAME_MAX];
    int is_known;
    int index;

    is_known = 0;
    script_tables_text_label(tables, script_player_script_name(), label, row_label, sizeof(row_label));
    for (index = 0; index < tables->text_row_count; index++) {
        const struct script_text_row *row;

        row = &tables->text_rows[index];
        if (strcmp(row->label, row_label) != 0) {
            continue;
        }
        is_known = 1;
        if (row->group == group) {
            scene_layers_show_text(scene_stage_layers(), row->id, row->texture_name, row->center_x, row->top_y, SCRIPT_NARRATION_GROUP_IN_TICKS);
            write_cue("text_show", row->texture_name);
        }
    }
    //* the bake checks a message's page count, so a page with no rows is an empty paragraph
    if (!is_known) {
        log_once("no_text_lines", label);
    }
}

static void fade_out_message(const char *label)
{
    char row_label[ASSET_NAME_MAX];
    int index;

    script_tables_text_label(tables, script_player_script_name(), label, row_label, sizeof(row_label));
    for (index = 0; index < tables->text_row_count; index++) {
        const struct script_text_row *row;

        row = &tables->text_rows[index];
        if (strcmp(row->label, row_label) == 0) {
            scene_layers_hide_text(scene_stage_layers(), row->id, SCRIPT_NARRATION_TEXT_OUT_TICKS);
            write_cue("text_hide", row->texture_name);
        }
    }
}

static void on_narration_changed(const char *label, enum script_narration_event event, int group)
{
    switch (event) {
    case SCRIPT_NARRATION_DIM_IN:
        write_cue("dim", label);
        scene_effects_dim_to(scene_stage_effects(), DIM_LEVEL_WHEN_FULL, SCRIPT_NARRATION_DIM_TICKS);
        break;
    case SCRIPT_NARRATION_DIM_FULL:
        write_cue("dim", label);
        scene_effects_dim_to(scene_stage_effects(), DIM_LEVEL_WHEN_FULL, 0);
        break;
    case SCRIPT_NARRATION_GROUP_IN:
        show_group(label, group);
        break;
    case SCRIPT_NARRATION_TEXT_OUT:
        fade_out_message(label);
        break;
    case SCRIPT_NARRATION_TEXT_FULL:
        write_cue("text_full", label);
        scene_layers_finish_text_fade_ins(scene_stage_layers());
        break;
    case SCRIPT_NARRATION_CUT:
        write_cue("text_hide_all", label);
        write_cue("dim", label);
        scene_layers_hide_all_text(scene_stage_layers());
        scene_effects_dim_to(scene_stage_effects(), 1.0f, 0);
        break;
    default:
        write_cue("dim", label);
        scene_effects_dim_to(scene_stage_effects(), 1.0f, SCRIPT_NARRATION_DIM_TICKS);
        break;
    }
}

static void forget_pending_overlay(int overlay_id)
{
    int index;

    for (index = 0; index < PENDING_OVERLAY_MAX; index++) {
        if (pending_overlays[index].in_use && pending_overlays[index].overlay_id == overlay_id) {
            pending_overlays[index].in_use = 0;
        }
    }
}

static void schedule_overlay(unsigned int due_tick, int is_hide, int overlay_id, const struct script_balloon_part *part, float center_x, float center_y)
{
    int index;

    forget_pending_overlay(overlay_id);
    for (index = 0; index < PENDING_OVERLAY_MAX; index++) {
        if (!pending_overlays[index].in_use) {
            pending_overlays[index].in_use = 1;
            pending_overlays[index].due_tick = due_tick;
            pending_overlays[index].is_hide = is_hide;
            pending_overlays[index].overlay_id = overlay_id;
            pending_overlays[index].part = part;
            pending_overlays[index].center_x = center_x;
            pending_overlays[index].center_y = center_y;
            return;
        }
    }
    run_log_write("script too_many_pending_overlays");
}

static void on_balloon_opened(int slot, const char *label, int kind, float anchor_x, float anchor_y)
{
    const struct script_balloon_row *row;
    char name[SCRIPT_CUE_LABEL_MAX];
    int index;

    if (kind == SCRIPT_BALLOON_KIND_TAP_MARKS || kind == SCRIPT_BALLOON_KIND_TAP_DOTS) {
        script_ui_view_tap_balloon_opened(slot, kind, anchor_x, anchor_y);
        open_balloon_rows[slot] = NULL;
        return;
    }
    row = script_tables_find_balloon_for(tables, script_player_script_name(), label, kind);
    open_balloon_rows[slot] = row;
    if (row == NULL) {
        snprintf(name, sizeof(name), "%s", label != NULL ? label : "kind");
        log_once("no_balloon_row", name);
        return;
    }
    for (index = 0; index < row->part_count; index++) {
        const struct script_balloon_part *part;

        part = &row->parts[index];
        schedule_overlay(tick + (unsigned int)row->delay_ticks + (unsigned int)part->after_ticks, 0, slot * OVERLAYS_PER_BALLOON + index + 1, part, anchor_x + part->dx, anchor_y + part->dy);
    }
}

static void move_pending_overlay(int overlay_id, float center_x, float center_y)
{
    int index;

    for (index = 0; index < PENDING_OVERLAY_MAX; index++) {
        if (pending_overlays[index].in_use && pending_overlays[index].overlay_id == overlay_id) {
            pending_overlays[index].center_x = center_x;
            pending_overlays[index].center_y = center_y;
        }
    }
}

static void on_balloon_moved(int slot, float anchor_x, float anchor_y)
{
    const struct script_balloon_row *row;
    int index;

    script_ui_view_tap_balloon_moved(slot, anchor_x, anchor_y);
    row = open_balloon_rows[slot];
    for (index = 0; row != NULL && index < row->part_count; index++) {
        const struct script_balloon_part *part;
        int overlay_id;

        part = &row->parts[index];
        overlay_id = slot * OVERLAYS_PER_BALLOON + index + 1;
        move_pending_overlay(overlay_id, anchor_x + part->dx, anchor_y + part->dy);
        scene_layers_move_overlay(scene_stage_layers(), overlay_id, anchor_x + part->dx - part->width / 2.0f, anchor_y + part->dy - part->height / 2.0f);
    }
}

static void on_balloon_closed(int slot)
{
    const struct script_balloon_row *row;
    int index;

    script_ui_view_tap_balloon_closed(slot);
    row = open_balloon_rows[slot];
    if (row == NULL) {
        return;
    }
    for (index = 0; index < row->part_count; index++) {
        schedule_overlay(tick + (unsigned int)row->delay_ticks, 1, slot * OVERLAYS_PER_BALLOON + index + 1, &row->parts[index], 0.0f, 0.0f);
    }
    open_balloon_rows[slot] = NULL;
}

struct balloon_shake {
    int strength;
    int ticks_left;
};

static struct balloon_shake balloon_shakes[SCRIPT_BALLOON_MAX];

static int pending_art_is_loading(const struct pending_overlay *pending)
{
    const struct cached_texture *texture;

    if (!pending->in_use || pending->is_hide) {
        return 0;
    }
    texture = texture_cache_use_or_start_loading(pending->part->texture_name);
    return texture == NULL || texture->state == CACHED_TEXTURE_LOADING;
}

static int balloon_of_overlay(int overlay_id)
{
    return (overlay_id - 1) / OVERLAYS_PER_BALLOON;
}

static int balloon_art_is_loading(int balloon)
{
    int index;

    for (index = 0; index < PENDING_OVERLAY_MAX; index++) {
        if (balloon_of_overlay(pending_overlays[index].overlay_id) == balloon && pending_art_is_loading(&pending_overlays[index])) {
            return 1;
        }
    }
    return 0;
}

int script_bridge_balloon_art_is_loading(void)
{
    int index;

    for (index = 0; index < PENDING_OVERLAY_MAX; index++) {
        if (pending_art_is_loading(&pending_overlays[index])) {
            return 1;
        }
    }
    return 0;
}

static void run_due_overlays(void)
{
    int index;

    for (index = 0; index < PENDING_OVERLAY_MAX; index++) {
        struct pending_overlay *pending;

        pending = &pending_overlays[index];
        if (!pending->in_use || pending->due_tick > tick) {
            continue;
        }
        if (!pending->is_hide && balloon_art_is_loading(balloon_of_overlay(pending->overlay_id))) {
            continue;
        }
        pending->in_use = 0;
        if (pending->is_hide) {
            write_cue("overlay_hide", pending->part->texture_name);
            scene_layers_hide_overlay(scene_stage_layers(), pending->overlay_id);
        } else {
            write_cue("overlay", pending->part->texture_name);
            scene_layers_show_overlay(scene_stage_layers(), pending->overlay_id, pending->part->texture_name, pending->center_x - pending->part->width / 2.0f, pending->center_y - pending->part->height / 2.0f, pending->part->width, pending->part->height, pending->part->grow_ticks);
        }
    }
}

static void on_balloon_shaken(int slot, int strength, int ticks)
{
    balloon_shakes[slot].strength = strength;
    balloon_shakes[slot].ticks_left = ticks;
}

static void set_balloon_shake(int slot, float x, float y)
{
    int part;

    for (part = 1; part <= OVERLAYS_PER_BALLOON; part++) {
        scene_layers_shake_overlay(scene_stage_layers(), slot * OVERLAYS_PER_BALLOON + part, x, y);
    }
}

static void shake_balloons(void)
{
    int slot;

    for (slot = 0; slot < SCRIPT_BALLOON_MAX; slot++) {
        struct balloon_shake *shake;

        shake = &balloon_shakes[slot];
        if (shake->ticks_left <= 0) {
            continue;
        }
        shake->ticks_left = shake->ticks_left - 1;
        if (shake->ticks_left == 0) {
            set_balloon_shake(slot, 0.0f, 0.0f);
        } else {
            float reach;

            reach = (float)shake->strength * BALLOON_SHAKE_DS_PIXELS_PER_STRENGTH;
            set_balloon_shake(slot, (tick & 1u) != 0u ? reach : -reach, ((tick >> 1) & 1u) != 0u ? reach : -reach);
        }
    }
}

static void on_music_prepared(int id)
{
    const char *name;
    char number[16];

    name = script_tables_music_name(tables, id);
    if (name == NULL) {
        snprintf(number, sizeof(number), "%d", id);
        log_once("no_music_row", number);
        return;
    }
    music_request_prepare(name);
}

static void play_music(int id, int volume, int fade_in_ticks)
{
    const char *name;
    char number[16];

    name = script_tables_music_name(tables, id);
    if (name == NULL) {
        snprintf(number, sizeof(number), "%d", id);
        log_once("no_music_row", number);
        return;
    }
    write_cue("music", name);
    read_ahead_note_song(name, script_player_tick());
    music_request_play_at(name, 1, volume, fade_in_ticks);
}

static void on_music_started(int id)
{
    play_music(id, SCRIPT_MUSIC_VOLUME_FULL, 0);
}

static void on_music_started_at(int id, int volume, int fade_in_ticks)
{
    play_music(id, volume, fade_in_ticks);
}

static void on_music_stopped(int fade_ticks)
{
    write_cue("music_stop", "-");
    music_request_stop(fade_ticks);
}

static const char *cued_sound_name(int kind)
{
    const char *name;
    char number[16];

    name = script_tables_sound_name(tables, kind);
    if (name == NULL) {
        snprintf(number, sizeof(number), "%d", kind);
        log_once("no_sound_row", number);
        return NULL;
    }
    write_cue("sound", name);
    return name;
}

static void play_sound(int kind)
{
    const char *name;

    name = cued_sound_name(kind);
    if (name != NULL) {
        sound_request_play(name);
    }
}

static int sound_is_the_waiting_movie_sound(int kind)
{
    return kind == movie_sound_kind_waiting && tick == movie_started_at_tick;
}

static void on_sound_played(int kind)
{
    if (sound_is_the_waiting_movie_sound(kind)) {
        return;
    }
    play_sound(kind);
}

static unsigned int on_sound_started(const struct script_sound_start *start)
{
    struct sound_request request;

    if (sound_is_the_waiting_movie_sound(start->kind)) {
        return 0;
    }
    request.name = cued_sound_name(start->kind);
    if (request.name == NULL) {
        return 0;
    }
    request.loop_tag = start->tag;
    request.volume = start->volume;
    request.pan = start->pan;
    request.fade_in_ticks = start->fade_in_ticks;
    return sound_request_start(&request);
}

static void start_movie_with_its_sound(const char *name)
{
    const struct script_movie *movie;
    const char *sound_name;

    script_view_movie_started(name);
    movie = script_tables_find_movie(tables, name);
    movie_sound_kind_waiting = movie != NULL ? movie->sound_kind : NO_MOVIE_SOUND;
    movie_started_at_tick = tick;
    if (movie_sound_kind_waiting >= 0) {
        sound_name = script_tables_sound_name(tables, movie_sound_kind_waiting);
        if (sound_name != NULL) {
            sound_request_prepare(sound_name);
        }
    }
    if (movie_sound_kind_waiting == FINAL_MOVIE_SOUND_KIND) {
        write_cue("music_volume", name);
        music_request_volume(FINAL_MOVIE_MUSIC_VOLUME, FINAL_MOVIE_MUSIC_TICKS);
    }
}

static void stop_the_movie_and_its_sound(void)
{
    script_view_movie_stopped();
    movie_sound_kind_waiting = NO_MOVIE_SOUND;
    sound_request_fade_out(0);
    write_cue("movie", "skipped");
}

static void play_the_movie_sound_once_its_frames_are_ready(void)
{
    int kind;

    if (movie_sound_kind_waiting == NO_MOVIE_SOUND || script_view_movie_is_waiting_for_frames()) {
        return;
    }
    kind = movie_sound_kind_waiting;
    movie_sound_kind_waiting = NO_MOVIE_SOUND;
    play_sound(kind);
}

static int on_movie_of_class_started(unsigned int class_id)
{
    const struct script_movie *movie;
    char text[32];

    movie = script_tables_find_movie_of_class(tables, class_id);
    if (movie == NULL) {
        snprintf(text, sizeof(text), "%08x", class_id);
        log_once("movie_of_class_not_baked", text);
        return 0;
    }
    start_movie_with_its_sound(movie->name);
    return movie->frame_count * movie->ticks_per_frame;
}

static void on_hud_changed(const struct script_hud_view *view)
{
    scene_stage_set_soul_ghost(view->active_ghost);
    script_ui_view_hud_changed(view);
}

static void on_hint_changed(const struct script_hint_view *view)
{
    script_ui_view_hint_changed(view);
    script_view_hint_changed(view);
    scene_stage_set_object_flash(view->flash_object, view->flash_alpha);
}

static void on_soul_vision_changed(int is_on, int with_effect)
{
    soul_vision_is_on = is_on;
    script_view_soul_changed(is_on, with_effect);
    run_log_write("script soul_vision on=%d tick=%u", is_on, script_player_tick());
}

static void on_marked(const char *what, const char *name)
{
    if (strcmp(what, "demo_end") == 0) {
        write_cue("demo_end", name);
        return;
    }
    script_player_note_mark(what, name);
    run_log_write("script %s name=%s tick=%u", what, name, script_player_tick());
}

enum output_group {
    OUTPUT_ACTORS,
    OUTPUT_CAMERA,
    OUTPUT_SOUL,
    OUTPUT_EFFECTS,
    OUTPUT_GROUP_COUNT
};

static unsigned long long output_us[OUTPUT_GROUP_COUNT];
static unsigned int actor_calls;

static void add_output_time(enum output_group group, unsigned long long started_us)
{
    output_us[group] = output_us[group] + (clock_now_us() - started_us);
}

static void timed_actor_changed(const struct script_actor_view *actor)
{
    unsigned long long started_us;

    started_us = clock_now_us();
    on_actor_changed(actor);
    actor_calls = actor_calls + 1u;
    add_output_time(OUTPUT_ACTORS, started_us);
}

static void timed_camera_moved(int x, int y)
{
    unsigned long long started_us;

    started_us = clock_now_us();
    on_camera_moved(x, y);
    add_output_time(OUTPUT_CAMERA, started_us);
}

static void timed_soul_chain_moved(const struct soul_chain *chain, int is_out)
{
    unsigned long long started_us;

    started_us = clock_now_us();
    script_view_chain_moved(chain, is_out);
    add_output_time(OUTPUT_SOUL, started_us);
}

static void timed_soul_cursor_moved(int is_shown, float x, float y, float from_x, float from_y, int motion)
{
    unsigned long long started_us;

    started_us = clock_now_us();
    script_view_cursor_moved(is_shown, x, y, from_x, from_y, motion);
    add_output_time(OUTPUT_SOUL, started_us);
}

static void timed_soul_flame_changed(const struct script_ghost_flame *flame)
{
    unsigned long long started_us;

    started_us = clock_now_us();
    script_view_flame_changed(flame);
    add_output_time(OUTPUT_SOUL, started_us);
}

static void timed_soul_core_marked(int object_index, int slot, float x, float y, enum script_core_color color, float opacity)
{
    unsigned long long started_us;

    started_us = clock_now_us();
    script_view_core_marked(object_index, slot, x, y, color, opacity);
    add_output_time(OUTPUT_SOUL, started_us);
}

static void timed_soul_mark_changed(int is_shown, int core_info, int age_ticks, float x, float y)
{
    unsigned long long started_us;

    started_us = clock_now_us();
    script_view_mark_changed(is_shown, core_info, age_ticks, x, y);
    add_output_time(OUTPUT_SOUL, started_us);
}

static void timed_soul_object_styled(const char *object_name, unsigned int class_id, int has_core, enum script_soul_look look, int is_dead, int is_scripted_view)
{
    unsigned long long started_us;

    started_us = clock_now_us();
    on_soul_object_styled(object_name, class_id, has_core, look, is_dead, is_scripted_view);
    add_output_time(OUTPUT_SOUL, started_us);
}

static void timed_effect_moved(const char *name, float x, float y, float aim_degrees)
{
    unsigned long long started_us;

    started_us = clock_now_us();
    script_view_effect_moved(name, x, y, aim_degrees);
    add_output_time(OUTPUT_EFFECTS, started_us);
}

static void timed_effect_spawned(int id, const char *name, float x, float y)
{
    unsigned long long started_us;

    started_us = clock_now_us();
    on_effect_spawned(id, name, x, y);
    add_output_time(OUTPUT_EFFECTS, started_us);
}

void script_bridge_take_output_times(char *text, unsigned int size)
{
    snprintf(text, size, "actors_us=%llu actor_calls=%u camera_us=%llu soul_us=%llu effects_us=%llu", output_us[OUTPUT_ACTORS], actor_calls, output_us[OUTPUT_CAMERA], output_us[OUTPUT_SOUL], output_us[OUTPUT_EFFECTS]);
    memset(output_us, 0, sizeof(output_us));
    actor_calls = 0u;
}

void script_bridge_forget_output_times(void)
{
    memset(output_us, 0, sizeof(output_us));
    actor_calls = 0u;
}

static const struct script_outputs bridge_outputs = {
    .stage_cleared = on_stage_cleared,
    .scene_change_was_forced = on_scene_change_was_forced,
    .room_loaded = on_room_loaded,
    .camera_cut = on_camera_cut,
    .camera_moved = timed_camera_moved,
    .camera_shaken = on_camera_shaken,
    .world_origin_changed = on_world_origin_changed,
    .ui_clip_started = on_ui_clip_started,
    .death_card_line_changed = on_death_card_line_changed,
    .hud_changed = on_hud_changed,
    .hint_changed = on_hint_changed,
    .screen_filter_changed = on_screen_filter_changed,
    .mask_fade_color_changed = on_mask_fade_color_changed,
    .actor_changed = timed_actor_changed,
    .brightness_changed = on_brightness_changed,
    .white_wipe_changed = on_white_wipe_changed,
    .background_color_level_changed = on_background_color_level_changed,
    .background_loop_moved = on_background_loop_moved,
    .mask_fade_changed = on_mask_fade_changed,
    .beam_created = on_beam_created,
    .beam_pinned = on_beam_pinned,
    .beam_layered = on_beam_layered,
    .beam_cover_ramped = on_beam_cover_ramped,
    .beam_width_ramped = on_beam_width_ramped,
    .beam_base_ramped = on_beam_base_ramped,
    .beam_apex_ramped = on_beam_apex_ramped,
    .beam_deleted = on_beam_deleted,
    .iris_created = on_iris_created,
    .iris_radius_ramped = on_iris_radius_ramped,
    .iris_alpha_ramped = on_iris_alpha_ramped,
    .iris_moved = on_iris_moved,
    .iris_placed = on_iris_placed,
    .iris_pinned = on_iris_pinned,
    .iris_deleted = on_iris_deleted,
    .effect_spawned = timed_effect_spawned,
    .phone_split_spawned = on_phone_split_spawned,
    .effect_deleted = on_effect_deleted,
    .staff_roll_changed = script_view_staff_roll_changed,
    .free_unit_changed = on_free_unit_changed,
    .effect_status_set = script_view_effect_status_set,
    .effect_color_level_changed = script_view_effect_color_level_changed,
    .effect_fade_out_started = script_view_effect_fade_out_started,
    .effect_stepping_changed = script_view_effect_stepping_changed,
    .effect_set_up = script_view_effect_set_up,
    .effect_turned = script_view_effect_turned,
    .effect_placed = script_view_effect_placed,
    .effect_seeked = script_view_effect_seeked,
    .effect_scaled = script_view_effect_scaled,
    .effect_scale_ramp_started = script_view_effect_scale_ramp_started,
    .effect_signalled = script_view_effect_signalled,
    .effect_moved = timed_effect_moved,
    .narration_changed = on_narration_changed,
    .balloon_opened = on_balloon_opened,
    .balloon_moved = on_balloon_moved,
    .balloon_closed = on_balloon_closed,
    .balloon_shaken = on_balloon_shaken,
    .tap_balloon_look = script_ui_view_tap_balloon_look,
    .tap_balloon_can_be_seen = script_ui_view_tap_balloon_can_be_seen,
    .music_prepared = on_music_prepared,
    .music_started = on_music_started,
    .music_started_at = on_music_started_at,
    .music_stopped = on_music_stopped,
    .sound_kind_stopped = on_sound_kind_stopped,
    .music_volume_changed = on_music_volume_changed,
    .sound_started = on_sound_started,
    .sound_placed = sound_request_place,
    .sound_muted = sound_request_mute,
    .sound_is_live = sound_is_live,
    .named_sounds_stopped = on_named_sounds_stopped,
    .sound_played = on_sound_played,
    .sounds_stopped = on_sounds_stopped,
    .ghost_changed = scene_stage_set_soul_ghost,
    .soul_vision_changed = on_soul_vision_changed,
    .soul_line_shown = soul_transition_show_sweep,
    .phone_view_ended = scene_stage_clear_room,
    .soul_cursor_moved = timed_soul_cursor_moved,
    .soul_chain_moved = timed_soul_chain_moved,
    .soul_flame_changed = timed_soul_flame_changed,
    .soul_exchange_changed = script_view_exchange_changed,
    .soul_core_marked = timed_soul_core_marked,
    .soul_start_pulsed = script_view_soul_start_pulsed,
    .soul_object_outlined = on_soul_object_outlined,
    .ds_art_is_on = texture_cache_sharp_art_is_on,
    .soul_mark_changed = timed_soul_mark_changed,
    .soul_flash_changed = script_view_soul_flash_changed,
    .film_frame_changed = script_view_film_frame_changed,
    .swirl_changed = on_swirl_changed,
    .swirl_effect_played = script_view_swirl_effect_played,
    .swirl_blacked_out = script_view_swirl_blacked_out,
    .film_scroll_paused = script_view_film_scroll_paused,
    .screen_still_changed = script_view_screen_still_changed,
    .screen_still_faded = script_view_screen_still_faded,
    .movie_started = start_movie_with_its_sound,
    .movie_skipped = stop_the_movie_and_its_sound,
    .movie_of_class_started = on_movie_of_class_started,
    .soul_sparks_changed = script_view_soul_sparks_changed,
    .soul_object_styled = timed_soul_object_styled,
    .marked = on_marked,
    .talk_changed = on_talk_changed,
    .talk_window_shaken = script_view_talk_window_shaken,
    .talk_plate_changed = script_view_talk_plate_changed
};

const struct script_outputs *script_bridge_outputs(void)
{
    return &bridge_outputs;
}

static void point_the_views_at(const struct script_tables *new_tables)
{
    tables = new_tables;
    scene_stage_set_world_covered(0);
    scene_stage_shake_camera(0.0f, 0.0f);
    script_view_start(new_tables);
    script_ui_view_start(new_tables);
    memset(open_balloon_rows, 0, sizeof(open_balloon_rows));
    memset(pending_overlays, 0, sizeof(pending_overlays));
    memset(balloon_shakes, 0, sizeof(balloon_shakes));
}

//* call this before the scene's tables and talk text are freed, the views keep pointers into both
void script_bridge_stop(void)
{
    point_the_views_at(NULL);
}

void script_bridge_start(const struct script_tables *new_tables)
{
    tick = 0;
    card_is_showing = 0;
    card_started_tick = 0;
    black_level = 0;
    white_level = 0;
    mask_fade_is_alive = 0;
    zoom_ticks_left = 0;
    soul_vision_is_on = 0;
    mask_is_on = 0;
    logged_once_count = 0;
    log_once_full_was_logged = 0;
    movie_sound_kind_waiting = NO_MOVIE_SOUND;
    point_the_views_at(new_tables);
    scene_stage_clear_room();
    scene_layers_clear(scene_stage_layers());
    scene_stage_hide_card();
    scene_stage_set_fade(0.0f);
    scene_effects_reset(scene_stage_effects());
}

static float card_fade_amount(void)
{
    int age;

    if (!card_is_showing) {
        return 0.0f;
    }
    age = (int)(tick - card_started_tick);
    if (age < CARD_FADE_IN_STARTS) {
        return 1.0f;
    }
    if (age < CARD_FADE_IN_ENDS) {
        return 1.0f - (float)(age - CARD_FADE_IN_STARTS) / (float)(CARD_FADE_IN_ENDS - CARD_FADE_IN_STARTS);
    }
    if (age < CARD_FADE_OUT_STARTS) {
        return 0.0f;
    }
    if (age < CARD_FADE_OUT_ENDS) {
        return (float)(age - CARD_FADE_OUT_STARTS) / (float)(CARD_FADE_OUT_ENDS - CARD_FADE_OUT_STARTS);
    }
    return 1.0f;
}

static void apply_fade(void)
{
    float brightness_fade;
    float card_fade;

    brightness_fade = (float)black_level / ((float)NATIVE_BRIGHTNESS_SCALE);
    card_fade = card_fade_amount();
    scene_stage_set_fade(brightness_fade > card_fade ? brightness_fade : card_fade);
}

static int any_beam_exists(const struct scene_effects *effects)
{
    int index;

    for (index = 0; index < SCENE_BEAM_MAX; index++) {
        if (effects->beams[index].in_use) {
            return 1;
        }
    }
    return 0;
}

static void apply_mask_rule(void)
{
    struct scene_effects *effects;
    int should_be_on;

    effects = scene_stage_effects();
    should_be_on = any_beam_exists(effects) || scene_effects_any_iris(effects) || mask_fade_is_alive || zoom_ticks_left > 0;
    if (should_be_on != mask_is_on) {
        mask_is_on = should_be_on;
        write_cue("mask", should_be_on ? "on" : "off");
    }
    scene_effects_set_cover_mask(effects, should_be_on, zoom_ticks_left > 0, mask_fade_alpha, mask_fade_is_white);
}

static int is_balloon_part(const struct scene_overlay *part)
{
    return part->in_use && part->id > 0 && part->id <= SCRIPT_BALLOON_MAX * OVERLAYS_PER_BALLOON;
}

static void hide_balloons_behind_the_upper_box(void)
{
    struct scene_overlay *overlays;
    int hidden[SCRIPT_BALLOON_MAX] = { 0 };
    int index;

    overlays = scene_stage_layers()->overlays;
    for (index = 0; index < SCENE_OVERLAY_MAX; index++) {
        const struct scene_overlay *part = &overlays[index];

        if (is_balloon_part(part) && script_view_upper_box_overlaps(part->x, part->y, part->width, part->height)) {
            hidden[balloon_of_overlay(part->id)] = 1;
        }
    }
    for (index = 0; index < SCENE_OVERLAY_MAX; index++) {
        struct scene_overlay *part = &overlays[index];

        if (is_balloon_part(part)) {
            part->behind_talk = hidden[balloon_of_overlay(part->id)];
        }
    }
}

void script_bridge_finish_tick(void)
{
    run_due_overlays();
    hide_balloons_behind_the_upper_box();
    shake_balloons();
    if (card_is_showing && (int)(tick - card_started_tick) >= CARD_FADE_OUT_ENDS) {
        hide_the_card();
    }
    apply_fade();
    apply_mask_rule();
    if (zoom_ticks_left > 0) {
        zoom_ticks_left = zoom_ticks_left - 1;
    }
    scene_effects_advance(scene_stage_effects(), MICROSECONDS_PER_TICK);
    scene_layers_advance(scene_stage_layers(), MICROSECONDS_PER_TICK);
    script_view_advance();
    play_the_movie_sound_once_its_frames_are_ready();
    tick = tick + 1;
}

