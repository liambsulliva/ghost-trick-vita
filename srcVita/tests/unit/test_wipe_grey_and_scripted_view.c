#include <stdio.h>
#include <string.h>
#include "animation.h"
#include "animation_library.h"
#include "fakes/fake_platform.h"
#include "fakes/fake_reader.h"
#include "fakes/fake_renderer.h"
#include "fakes/fake_texture_files.h"
#include "scene_stage.h"
#include "scene_view.h"
#include "script_bridge.h"
#include "script_tables.h"
#include "texture_cache.h"
#include "test_support.h"

#define GREY_WORLD_EFFECT 53
#define NATIVE_GREY_TICKS 62
#define WIPE_WIDTH_PX (128.0f * 1.23f * 2.8125f)
#define CORE_STYLE_CLASS_ID 0x4080f0cdu
#define PLAIN_OBJECT_CLASS_ID 0x1234u

static const char lamp_still[] =
    "animation t_lamp\n"
    "loops 0\n"
    "frame lamp_00 4 -10 -20 20 20 0 0 1 1\n";

static struct script_tables tables;

static void finish_every_read(void)
{
    int round;

    for (round = 0; round < 64; round++) {
        fake_reader_release_reads(64);
        texture_cache_upload_finished_reads(64);
        texture_cache_begin_frame();
    }
}

static renderer_texture loaded(const char *name)
{
    const struct cached_texture *texture;

    texture_cache_use_or_start_loading(name);
    finish_every_read();
    texture = texture_cache_use_or_start_loading(name);
    CHECK(texture != NULL && texture->state == CACHED_TEXTURE_READY);
    return texture != NULL ? texture->texture : 0;
}

static int draws_of(renderer_texture texture)
{
    int count;
    int index;

    count = 0;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        if (fake_renderer_draw(index)->texture == texture) {
            count = count + 1;
        }
    }
    return count;
}

static const struct fake_draw *find_draw_of(renderer_texture texture)
{
    int index;

    for (index = 0; index < fake_renderer_draw_count(); index++) {
        if (fake_renderer_draw(index)->texture == texture) {
            return fake_renderer_draw(index);
        }
    }
    return NULL;
}

static int nearly(float actual, float expected)
{
    return actual > expected - 0.02f && actual < expected + 0.02f;
}

static const struct fake_draw *find_the_wipe(void)
{
    int index;

    for (index = 0; index < fake_renderer_draw_count(); index++) {
        const struct fake_draw *draw;

        draw = fake_renderer_draw(index);
        if (!draw->is_filled_rect && draw->color.red == 1.0f && draw->screen_area.width == draw->screen_area.height) {
            return draw;
        }
    }
    return NULL;
}

static void draw_the_world(void)
{
    fake_renderer_clear_draws();
    scene_view_draw_world(scene_stage_view());
    scene_view_draw_covers(scene_stage_view());
}

static const struct script_outputs *start_in_a_room(void)
{
    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_files_add_rgba_texture("tex/room.gtex", 4, 4);
    fake_files_add_rgba_texture("tex/room-mono.gtex", 4, 4);
    fake_files_add("anims/t_lamp.anim", (const unsigned char *)lamp_still, sizeof(lamp_still) - 1);
    texture_cache_init("tex", 1u << 20);
    animation_library_init("anims");
    memset(&tables, 0, sizeof(tables));
    tables.effect_rows[0].id = GREY_WORLD_EFFECT;
    tables.effect_rows[0].kind = SCRIPT_EFFECT_GREY_WORLD;
    tables.effect_row_count = 1;
    script_bridge_start(&tables);
    scene_stage_reset();
    scene_view_start();
    scene_stage_add_plate("room", 0.0f, 0.0f, 512.0f, 256.0f);
    scene_stage_set_camera(128.0f, 96.0f);
    return script_bridge_outputs();
}

static void stop_the_room(void)
{
    scene_stage_reset();
    scene_view_stop();
    animation_library_clear();
}

static void pass_ticks(int ticks)
{
    scene_effects_advance(scene_stage_effects(), (unsigned long long)ticks * MICROSECONDS_PER_TICK);
}

static void test_the_grey_world_drains_the_color_over_time(void)
{
    const struct script_outputs *outputs;
    renderer_texture room;
    renderer_texture grey_room;

    outputs = start_in_a_room();
    room = loaded("room");
    grey_room = loaded("room-mono");
    outputs->effect_spawned(GREY_WORLD_EFFECT, "grey", 0.0f, 0.0f);
    draw_the_world();
    CHECK_INT(draws_of(room), 1);
    pass_ticks(NATIVE_GREY_TICKS / 2);
    draw_the_world();
    CHECK_INT(draws_of(room), 1);
    CHECK_INT(draws_of(grey_room), 1);
    CHECK(nearly(find_draw_of(grey_room)->color.alpha, 0.5f));
    pass_ticks(NATIVE_GREY_TICKS / 2);
    draw_the_world();
    CHECK_INT(draws_of(room), 0);
    CHECK(find_draw_of(grey_room)->color.alpha == 1.0f);
    outputs->effect_deleted("grey");
    draw_the_world();
    CHECK_INT(draws_of(room), 1);
    CHECK_INT(draws_of(grey_room), 0);
    stop_the_room();
}

static void check_the_filter_gives_the_colors_back(int is_ds_art)
{
    const struct script_outputs *outputs;
    renderer_texture room;
    renderer_texture grey_room;

    outputs = start_in_a_room();
    texture_cache_use_sharp_art(is_ds_art);
    CHECK_INT(outputs->ds_art_is_on(), is_ds_art);
    room = loaded("room");
    grey_room = loaded("room-mono");
    outputs->screen_filter_changed(1);
    draw_the_world();
    CHECK_INT(draws_of(grey_room), 1);
    outputs->screen_filter_changed(0);
    CHECK_INT(scene_stage_grey_new_art_is_spared(), 0);
    draw_the_world();
    CHECK_INT(draws_of(room), 1);
    CHECK_INT(draws_of(grey_room), 0);
    outputs->effect_spawned(GREY_WORLD_EFFECT, "grey", 0.0f, 0.0f);
    pass_ticks(NATIVE_GREY_TICKS);
    outputs->screen_filter_changed(0);
    CHECK(scene_stage_is_all_grey());
    CHECK(scene_stage_grey_new_art_is_spared());
    outputs->room_loaded(1, 0, 0);
    scene_stage_set_soul_mode(1);
    scene_stage_set_soul_mode(0);
    CHECK(scene_stage_is_all_grey());
    outputs->effect_deleted("grey");
    CHECK(!scene_stage_is_all_grey());
    texture_cache_use_sharp_art(0);
    stop_the_room();
}

static void test_the_room_gets_its_colors_back_when_the_filter_ends(void)
{
    check_the_filter_gives_the_colors_back(0);
    check_the_filter_gives_the_colors_back(1);
}

static void test_a_script_sets_how_long_the_color_takes_to_drain(void)
{
    const struct script_outputs *outputs;

    outputs = start_in_a_room();
    outputs->effect_spawned(GREY_WORLD_EFFECT, "grey", 100.0f, 0.0f);
    pass_ticks(50);
    CHECK(nearly(scene_stage_effects()->grey_level.value, 0.5f));
    CHECK(!scene_stage_is_all_grey());
    pass_ticks(50);
    CHECK(scene_stage_is_all_grey());
    stop_the_room();
}

static void test_the_wipe_grows_from_the_middle_of_the_screen(void)
{
    const struct script_outputs *outputs;
    const struct fake_draw *wipe;

    outputs = start_in_a_room();
    loaded("room");
    outputs->white_wipe_changed(0.5f, 0.4f);
    draw_the_world();
    wipe = find_the_wipe();
    CHECK(wipe != NULL);
    if (wipe != NULL) {
        CHECK(nearly(wipe->screen_area.width, 0.5f * WIPE_WIDTH_PX));
        CHECK(nearly(wipe->screen_area.x + wipe->screen_area.width / 2.0f, (float)RENDERER_WIDTH / 2.0f));
        CHECK(nearly(wipe->screen_area.y + wipe->screen_area.height / 2.0f, (float)RENDERER_HEIGHT / 2.0f));
        CHECK(wipe->color.alpha == 0.4f);
    }
    CHECK(scene_effects_cover_amount(scene_stage_effects()) == 0.0f);
    outputs->white_wipe_changed(5.19f, 1.0f);
    CHECK(scene_effects_cover_amount(scene_stage_effects()) > 0.7f);
    CHECK(scene_effects_cover_amount(scene_stage_effects()) < 0.8f);
    outputs->white_wipe_changed(7.99f, 1.0f);
    CHECK(scene_effects_cover_amount(scene_stage_effects()) == 1.0f);
    outputs->white_wipe_changed(8.0f, 1.0f);
    CHECK(scene_effects_cover_amount(scene_stage_effects()) == 1.0f);
    outputs->stage_cleared();
    CHECK(scene_stage_effects()->white_wipe_alpha == 1.0f);
    outputs->white_wipe_changed(8.0f, 0.0f);
    draw_the_world();
    CHECK(find_the_wipe() == NULL);
    stop_the_room();
}

static void set_style(int index, const char *name, unsigned int class_id, float red, float blue)
{
    snprintf(tables.soul_styles[index].object_name, sizeof(tables.soul_styles[index].object_name), "%s", name);
    tables.soul_styles[index].class_id = class_id;
    tables.soul_styles[index].red = red;
    tables.soul_styles[index].blue = blue;
    tables.soul_styles[index].alpha = 1.0f;
    tables.soul_style_count = index + 1;
}

static void test_only_the_dead_stay_blue_in_a_scripted_view(void)
{
    const struct script_outputs *outputs;

    outputs = start_in_a_room();
    set_style(0, "phone_view", 0, 1.0f, 0.0f);
    set_style(1, "dead", 0, 0.0f, 1.0f);
    set_style(2, "", CORE_STYLE_CLASS_ID, 0.0f, 1.0f);
    scene_stage_place_object("lamp", "t_lamp", 100.0f, 100.0f, 1, 0);
    outputs->soul_object_styled("lamp", PLAIN_OBJECT_CLASS_ID, 1, 0, 0, 1);
    CHECK(scene_stage_view()->objects[0].soul_red == 1.0f);
    outputs->soul_object_styled("lamp", PLAIN_OBJECT_CLASS_ID, 1, 0, 1, 1);
    CHECK(scene_stage_view()->objects[0].soul_red == 0.0f);
    outputs->soul_object_styled("lamp", PLAIN_OBJECT_CLASS_ID, 1, 0, 0, 0);
    CHECK(scene_stage_view()->objects[0].soul_blue == 1.0f);
    stop_the_room();
}

static void test_an_object_with_no_look_loses_the_tint_it_had(void)
{
    const struct script_outputs *outputs;

    outputs = start_in_a_room();
    set_style(0, "phone_view", 0, 1.0f, 0.0f);
    scene_stage_place_object("lamp", "t_lamp", 100.0f, 100.0f, 1, 0);
    outputs->soul_object_styled("lamp", PLAIN_OBJECT_CLASS_ID, 0, 0, 0, 1);
    CHECK_INT(scene_stage_view()->objects[0].has_soul_tint, 1);
    outputs->soul_object_styled("lamp", PLAIN_OBJECT_CLASS_ID, 0, 0, 0, 0);
    CHECK_INT(scene_stage_view()->objects[0].has_soul_tint, 0);
    stop_the_room();
}

static void test_an_outline_takes_the_color_of_the_object_the_ghost_is_in(void)
{
    const struct script_outputs *outputs;

    outputs = start_in_a_room();
    set_style(0, "dead", 0, 0.0f, 1.0f);
    set_style(1, "active", 0, 0.5f, 0.25f);
    scene_stage_place_object("lamp", "t_lamp", 100.0f, 100.0f, 1, 0);
    outputs->soul_object_outlined("lamp");
    CHECK_INT(scene_stage_view()->objects[0].is_outlined, 1);
    CHECK(scene_stage_view()->objects[0].outline_red == 0.5f && scene_stage_view()->objects[0].outline_blue == 0.25f);
    outputs->soul_object_outlined(NULL);
    CHECK_INT(scene_stage_view()->objects[0].is_outlined, 0);
    stop_the_room();
}

static int place_in_the_draws_of(renderer_texture texture)
{
    int index;

    for (index = 0; index < fake_renderer_draw_count(); index++) {
        if (fake_renderer_draw(index)->texture == texture) {
            return index;
        }
    }
    return -1;
}

static int place_of_the_fade(void)
{
    int index;

    for (index = 0; index < fake_renderer_draw_count(); index++) {
        if (fake_renderer_draw(index)->is_filled_rect && nearly(fake_renderer_draw(index)->color.alpha, 0.5f)) {
            return index;
        }
    }
    return -1;
}

static void test_an_object_over_the_fades_stays_solid_while_the_room_fades_in(void)
{
    renderer_texture lamp;

    start_in_a_room();
    fake_files_add_rgba_texture("tex/lamp_00.gtex", 4, 4);
    lamp = loaded("lamp_00");
    scene_effects_set_cover_mask(scene_stage_effects(), 1, 0, 0.5f, 0);
    scene_stage_place_object("lamp", "t_lamp", 128.0f, 96.0f, SCENE_LAYER_OVER_THE_FADES - 1, 0);
    draw_the_world();
    CHECK(place_of_the_fade() >= 0);
    CHECK(place_in_the_draws_of(lamp) >= 0 && place_in_the_draws_of(lamp) < place_of_the_fade());
    scene_stage_place_object("lamp", "t_lamp", 128.0f, 96.0f, SCENE_LAYER_OVER_THE_FADES, 0);
    draw_the_world();
    CHECK(place_in_the_draws_of(lamp) > place_of_the_fade());
    CHECK_INT(draws_of(lamp), 1);
    scene_stage_set_soul_mode(1);
    draw_the_world();
    CHECK(place_in_the_draws_of(lamp) >= 0 && place_in_the_draws_of(lamp) < place_of_the_fade());
    CHECK_INT(draws_of(lamp), 1);
    scene_stage_set_soul_mode(0);
    scene_stage_set_world_covered(1);
    draw_the_world();
    CHECK_INT(draws_of(lamp), 0);
    stop_the_room();
}

static void test_an_object_over_the_fades_stops_at_the_edge_of_the_room(void)
{
    const struct fake_draw *draw;
    renderer_texture lamp;

    start_in_a_room();
    scene_stage_reset();
    scene_stage_add_plate("room", 0.0f, 0.0f, 256.0f, 192.0f);
    scene_stage_set_camera(0.0f, 0.0f);
    fake_files_add_rgba_texture("tex/lamp_00.gtex", 4, 4);
    lamp = loaded("lamp_00");
    scene_stage_place_object("lamp", "t_lamp", 2.0f, 96.0f, SCENE_LAYER_OVER_THE_FADES, 0);
    draw_the_world();
    draw = find_draw_of(lamp);
    CHECK(draw != NULL);
    if (draw != NULL) {
        CHECK(nearly(draw->screen_area.x, 120.0f));
        CHECK(nearly(draw->screen_area.width, 12.0f * 2.8125f));
        CHECK(nearly(draw->texture_area.x, 0.4f));
        CHECK(nearly(draw->texture_area.width, 0.6f));
    }
    scene_stage_place_object("lamp", "t_lamp", -20.0f, 96.0f, SCENE_LAYER_OVER_THE_FADES, 0);
    draw_the_world();
    CHECK_INT(draws_of(lamp), 0);
    scene_stage_place_object("lamp", "t_lamp", 128.0f, 0.0f, SCENE_LAYER_OVER_THE_FADES, 0);
    draw_the_world();
    draw = find_draw_of(lamp);
    CHECK(draw != NULL);
    if (draw != NULL) {
        CHECK(nearly(draw->texture_area.y, 0.0f));
        CHECK(nearly(draw->texture_area.height, 1.0f));
    }
    stop_the_room();
}

static void test_the_stage_takes_a_new_ghost_at_once(void)
{
    const struct script_outputs *outputs;

    outputs = start_in_a_room();
    outputs->ghost_changed(SCENE_GHOST_BOSS);
    CHECK_INT(scene_stage_soul_ghost(), SCENE_GHOST_BOSS);
    outputs->ghost_changed(SCENE_GHOST_CICEL);
    CHECK_INT(scene_stage_soul_ghost(), SCENE_GHOST_CICEL);
    stop_the_room();
}

int main(void)
{
    test_an_object_over_the_fades_stops_at_the_edge_of_the_room();
    test_an_object_over_the_fades_stays_solid_while_the_room_fades_in();
    test_an_object_with_no_look_loses_the_tint_it_had();
    test_an_outline_takes_the_color_of_the_object_the_ghost_is_in();
    test_the_grey_world_drains_the_color_over_time();
    test_the_room_gets_its_colors_back_when_the_filter_ends();
    test_a_script_sets_how_long_the_color_takes_to_drain();
    test_the_wipe_grows_from_the_middle_of_the_screen();
    test_only_the_dead_stay_blue_in_a_scripted_view();
    test_the_stage_takes_a_new_ghost_at_once();
    fake_files_reset();
    return test_finish("unit/wipe_grey_and_scripted_view");
}
