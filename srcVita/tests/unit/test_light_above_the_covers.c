#include <string.h>
#include "ds_units.h"
#include "fakes/fake_platform.h"
#include "fakes/fake_reader.h"
#include "fakes/fake_renderer.h"
#include "fakes/fake_texture_files.h"
#include "scene_effects.h"
#include "scene_stage.h"
#include "script_bridge.h"
#include "script_tables.h"
#include "script_view.h"
#include "soul_transition.h"
#include "texture_cache.h"
#include "test_support.h"

static struct script_tables tables;

static void start(void)
{
    int round;

    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_files_add_rgba_texture("tex/soul_spokes.gtex", 4, 4);
    texture_cache_init("tex", 1u << 20);
    script_tables_clear(&tables);
    scene_stage_reset();
    script_view_start(&tables);
    soul_transition_stop();
    texture_cache_use_or_start_loading("soul_spokes");
    for (round = 0; round < 8; round++) {
        fake_reader_release_reads(64);
        texture_cache_upload_finished_reads(64);
        texture_cache_begin_frame();
    }
}

static int draws_above_the_covers(void)
{
    fake_renderer_clear_draws();
    script_view_draw_on_covers();
    return fake_renderer_draw_count();
}

static void test_the_ghost_view_opens_unseen_behind_black_and_a_title(void)
{
    start();
    soul_transition_begin_entering();
    soul_transition_advance();
    CHECK_INT(draws_above_the_covers(), 1);
    scene_stage_set_fade(1.0f);
    CHECK_INT(draws_above_the_covers(), 0);
    scene_stage_set_fade(0.25f);
    CHECK_INT(draws_above_the_covers(), 1);
    CHECK(fake_renderer_draw(0)->color.red == 0.75f);
    scene_stage_set_fade(0.0f);
    scene_stage_show_card("chapter_title");
    CHECK_INT(draws_above_the_covers(), 0);
    scene_stage_hide_card();
    CHECK_INT(draws_above_the_covers(), 1);
    soul_transition_stop();
}

static void test_the_transition_respects_the_mask_after_the_card(void)
{
    int tick;

    start();
    scene_stage_show_card("chapter_title");
    script_view_soul_changed(1, 1);
    scene_stage_hide_card();
    script_view_advance();
    CHECK_INT(draws_above_the_covers(), 0);
    scene_effects_set_cover_mask(scene_stage_effects(), 1, 0, 1.0f, 0);
    for (tick = 0; tick < 40; tick++) {
        script_view_advance();
        CHECK_INT(draws_above_the_covers(), 0);
    }
    scene_effects_set_cover_mask(scene_stage_effects(), 0, 0, 0.0f, 0);
    CHECK_INT(draws_above_the_covers(), 0);
    script_view_soul_changed(1, 1);
    script_view_advance();
    CHECK_INT(draws_above_the_covers(), 1);
    scene_effects_set_cover_mask(scene_stage_effects(), 1, 0, 0.25f, 0);
    CHECK_INT(draws_above_the_covers(), 1);
    CHECK(fake_renderer_draw(0)->color.red == 0.75f);
    scene_effects_set_cover_mask(scene_stage_effects(), 1, 0, 1.0f, 0);
    CHECK_INT(draws_above_the_covers(), 0);
}

static void take_the_still(void)
{
    script_view_screen_still_changed(1, 0);
    CHECK(script_view_wants_snapshot());
    script_view_snapshot_taken();
}

static void test_only_shaking_stills_follow_the_camera_shake(void)
{
    start();
    script_view_screen_still_changed(1, 1);
    script_view_snapshot_taken();
    scene_stage_shake_camera(2.0f, -3.0f);
    CHECK_INT(draws_above_the_covers(), 1);
    CHECK(fake_renderer_draw(0)->screen_area.x == -2.0f * VITA_PIXELS_PER_DS_PIXEL);
    CHECK(fake_renderer_draw(0)->screen_area.y == 3.0f * VITA_PIXELS_PER_DS_PIXEL);
    take_the_still();
    CHECK_INT(draws_above_the_covers(), 1);
    CHECK(fake_renderer_draw(0)->screen_area.x == 0.0f);
    CHECK(fake_renderer_draw(0)->screen_area.y == 0.0f);
}

static void test_a_still_goes_white_and_black_with_the_screen(void)
{
    start();
    take_the_still();
    CHECK_INT(draws_above_the_covers(), 1);
    CHECK(fake_renderer_draw(0)->is_snapshot);
    scene_effects_set_flash(scene_stage_effects(), 0.5f);
    CHECK_INT(draws_above_the_covers(), 2);
    CHECK(fake_renderer_draw(1)->is_filled_rect);
    CHECK(fake_renderer_draw(1)->color.red == 1.0f && fake_renderer_draw(1)->color.alpha == 0.5f);
    scene_effects_set_flash(scene_stage_effects(), 0.0f);
    scene_stage_set_fade(1.0f);
    CHECK_INT(draws_above_the_covers(), 2);
    CHECK(fake_renderer_draw(1)->color.red == 0.0f && fake_renderer_draw(1)->color.alpha == 1.0f);
}

static void test_a_still_that_holds_a_fade_is_not_faded_twice(void)
{
    start();
    scene_stage_set_fade(0.5f);
    take_the_still();
    CHECK_INT(draws_above_the_covers(), 1);
    scene_stage_set_fade(0.0f);
}

static void test_scripted_black_covers_a_still(void)
{
    start();
    take_the_still();
    CHECK(!script_view_screen_still_is_waiting());
    scene_effects_set_cover_mask(scene_stage_effects(), 1, 0, 1.0f, 0);
    CHECK_INT(draws_above_the_covers(), 2);
    CHECK(fake_renderer_draw(1)->color.red == 0.0f && fake_renderer_draw(1)->color.alpha == 1.0f);
    script_view_screen_still_changed(1, 0);
    CHECK(script_view_screen_still_is_waiting());
    script_view_snapshot_taken();
    CHECK_INT(draws_above_the_covers(), 1);
    scene_effects_set_cover_mask(scene_stage_effects(), 0, 0, 0.0f, 0);
}

static int film_draws_above_the_covers(float *light)
{
    int count;
    int index;

    count = 0;
    draws_above_the_covers();
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        if (!fake_renderer_draw(index)->is_filled_rect && !fake_renderer_draw(index)->is_snapshot) {
            *light = fake_renderer_draw(index)->color.red;
            count = count + 1;
        }
    }
    return count;
}

static void show_film_strips(void)
{
    fake_files_add_rgba_texture("tex/film_strip.gtex", 4, 4);
    texture_cache_use_or_start_loading("film_strip");
    fake_reader_release_reads(64);
    texture_cache_upload_finished_reads(64);
    texture_cache_begin_frame();
    script_view_film_frame_changed(1, 0);
    script_view_advance();
}

static void test_a_scripted_flash_draws_between_the_picture_and_the_strips(void)
{
    static const char filter[] = "effect 14 white_filter - 0 1 0 0\n";
    static const char effects[] = "effect 14 ui_clip WHITE_FILTER 0 1 0 0\neffect 52 ui_clip countdown 0 1 0 0\n";
    static const char clips[] = "clip countdown 177\nelement rect - 1 1 1\ntrack x 0 480\ntrack y 0 272\ntrack w 0 960\ntrack h 0 544\ntrack alpha 0 0 12 1 84 1 177 0\n";
    int tick;
    float light;

    start();
    CHECK(script_tables_read_effects(&tables, effects, sizeof(effects) - 1));
    CHECK_INT(script_tables_find_effect(&tables, 14)->kind, SCRIPT_EFFECT_WHITE_FILTER);
    CHECK(script_tables_read_ui_clips(&tables, clips, sizeof(clips) - 1));
    script_bridge_start(&tables);
    show_film_strips();
    script_bridge_outputs()->effect_spawned(14, "flash", 0.0f, 0.0f);
    script_view_advance();
    CHECK_INT(draws_above_the_covers(), 0);
    script_bridge_outputs()->effect_spawned(52, "countdown", 0.0f, 0.0f);
    CHECK_INT(draws_above_the_covers(), 0);
    script_view_advance();
    CHECK_INT(draws_above_the_covers(), 0);
    for (tick = 1; tick < 177; tick++) {
        script_view_advance();
        CHECK(film_draws_above_the_covers(&light) > 0);
        CHECK(fake_renderer_draw(0)->is_filled_rect);
        CHECK(fake_renderer_draw(0)->screen_area.width == 960.0f);
        CHECK(fake_renderer_draw(1)->texture == texture_cache_use_or_start_loading("film_strip")->texture);
        CHECK(light == 1.0f);
    }
    script_view_advance();
    CHECK_INT(draws_above_the_covers(), 0);
    script_bridge_stop();
    script_tables_clear(&tables);
    CHECK(script_tables_read_effects(&tables, filter, sizeof(filter) - 1));
    CHECK_INT(script_tables_find_effect(&tables, 14)->kind, SCRIPT_EFFECT_WHITE_FILTER);
}

static void test_the_film_strips_stay_above_white_and_a_circle_of_light(void)
{
    struct scene_effects *effects;
    float light;

    start();
    effects = scene_stage_effects();
    show_film_strips();
    CHECK_INT(film_draws_above_the_covers(&light), 0);
    scene_effects_set_flash(effects, 1.0f);
    CHECK(film_draws_above_the_covers(&light) > 0);
    CHECK(light == 1.0f);
    scene_stage_set_fade(0.25f);
    CHECK(film_draws_above_the_covers(&light) > 0);
    CHECK(light == 0.75f);
    scene_stage_set_fade(0.0f);
    scene_effects_set_flash(effects, 0.0f);
    effects->irises[0].in_use = 1;
    CHECK(film_draws_above_the_covers(&light) > 0);
    effects->irises[0].in_use = 0;
    effects->mask_is_on = 1;
    CHECK(film_draws_above_the_covers(&light) > 0);
    effects->mask_is_on = 0;
    script_view_film_frame_cleared();
    scene_effects_set_flash(effects, 1.0f);
    CHECK_INT(film_draws_above_the_covers(&light), 0);
    scene_effects_set_flash(effects, 0.0f);
}

int main(void)
{
    test_scripted_black_covers_a_still();
    test_a_scripted_flash_draws_between_the_picture_and_the_strips();
    test_the_film_strips_stay_above_white_and_a_circle_of_light();
    test_the_ghost_view_opens_unseen_behind_black_and_a_title();
    test_the_transition_respects_the_mask_after_the_card();
    test_a_still_goes_white_and_black_with_the_screen();
    test_only_shaking_stills_follow_the_camera_shake();
    test_a_still_that_holds_a_fade_is_not_faded_twice();
    fake_files_reset();
    return test_finish("unit/light_above_the_covers");
}
