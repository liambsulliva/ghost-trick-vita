#include <string.h>
#include "fakes/fake_platform.h"
#include "fakes/fake_reader.h"
#include "fakes/fake_renderer.h"
#include "fakes/fake_texture_files.h"
#include "script_bridge.h"
#include "script_tables.h"
#include "script_view.h"
#include "texture_cache.h"
#include "test_support.h"

#define TENTHS 10.0f
#define TOP_BELT_REST_TENTHS (-58)
#define BOTTOM_BELT_REST_TENTHS 5048
#define TOP_CORNER_REST_TENTHS 315
#define BOTTOM_CORNER_REST_TENTHS 4654
#define STEP_THOUSANDTHS 5625
#define SLIDE_STEPS 16
#define OFF_THE_SCREEN 900
#define HIDDEN (-1)
#define PHONE_SPLIT_NAME "split"
#define TICKS_BEFORE_THE_SPLIT_OPENS_THE_BELTS 15

static struct script_tables tables;
static struct script_effect_row split_row;
static const struct phone_split_spawn no_slide = { 0.0f, 0.0f, 0, 0 };
static renderer_texture strip;
static renderer_texture corner;

static renderer_texture loaded(const char *name)
{
    const struct cached_texture *texture;
    int round;

    texture = texture_cache_use_or_start_loading(name);
    for (round = 0; round < 8; round++) {
        fake_reader_release_reads(64);
        texture_cache_upload_finished_reads(64);
        texture_cache_begin_frame();
    }
    texture = texture_cache_use_or_start_loading(name);
    CHECK(texture != NULL && texture->state == CACHED_TEXTURE_READY);
    return texture != NULL ? texture->texture : 0;
}

static void start(void)
{
    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_files_add_rgba_texture("tex/film_strip.gtex", 2, 2);
    fake_files_add_rgba_texture("tex/film_corner.gtex", 2, 2);
    texture_cache_init("tex", 1u << 20);
    script_tables_clear(&tables);
    script_view_start(&tables);
    memset(&split_row, 0, sizeof(split_row));
    split_row.kind = SCRIPT_EFFECT_PHONE_SPLIT;
    strip = loaded("film_strip");
    corner = loaded("film_corner");
}

static int tenths(float value)
{
    return (int)(value * TENTHS + (value < 0.0f ? -0.5f : 0.5f));
}

static int is_near(int value, int wanted)
{
    return value >= wanted - 1 && value <= wanted + 1;
}

// how far the belts and the corners both are from their places, in tenths of a pixel
static int offset_drawn(void)
{
    int index;
    int offset;
    int corners;

    offset = HIDDEN;
    corners = 0;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        const struct fake_draw *draw;
        int y;

        draw = fake_renderer_draw(index);
        y = tenths(draw->screen_area.y);
        if (draw->texture == strip) {
            if (offset == HIDDEN) {
                offset = TOP_BELT_REST_TENTHS - y;
            }
            CHECK(is_near(y, TOP_BELT_REST_TENTHS - offset) || is_near(y, BOTTOM_BELT_REST_TENTHS + offset));
        } else if (draw->texture == corner) {
            CHECK(is_near(y, corners < 2 ? TOP_CORNER_REST_TENTHS - offset : BOTTOM_CORNER_REST_TENTHS + offset));
            corners = corners + 1;
        }
    }
    CHECK_INT(corners, offset == HIDDEN ? 0 : 4);
    return offset;
}

static int offset_on_the_world(void)
{
    fake_renderer_clear_draws();
    script_view_draw_on_world();
    return offset_drawn();
}

static int offset_on_the_covers(void)
{
    fake_renderer_clear_draws();
    script_view_draw_on_covers();
    return offset_drawn();
}

static int offset_after_a_tick(void)
{
    script_view_advance();
    return offset_on_the_world();
}

static void check_offset(int steps_left)
{
    CHECK(is_near(offset_after_a_tick(), (steps_left * STEP_THOUSANDTHS + 50) / 100));
}

static void run_ticks(int count)
{
    int tick;

    for (tick = 0; tick < count; tick++) {
        script_view_advance();
    }
}

static void check_the_belts_slide_in(void)
{
    int step;

    for (step = 1; step <= SLIDE_STEPS; step++) {
        check_offset(SLIDE_STEPS - step);
    }
    CHECK_INT(offset_after_a_tick(), 0);
    CHECK_INT(offset_after_a_tick(), 0);
}

static void open_at_once(void)
{
    script_view_film_frame_changed(1, 0);
    CHECK_INT(offset_after_a_tick(), 0);
}

static void test_the_belts_slide_in_two_ds_pixels_a_tick(void)
{
    start();
    CHECK_INT(offset_after_a_tick(), HIDDEN);
    script_view_film_frame_changed(1, 1);
    check_the_belts_slide_in();
}

static void test_the_belts_slide_out_and_are_put_away_a_tick_later(void)
{
    int step;

    start();
    open_at_once();
    script_view_film_frame_changed(0, 1);
    for (step = 1; step <= SLIDE_STEPS; step++) {
        check_offset(step);
    }
    CHECK_INT(offset_on_the_world(), OFF_THE_SCREEN);
    CHECK_INT(offset_after_a_tick(), HIDDEN);
    CHECK_INT(offset_after_a_tick(), HIDDEN);
}

static void test_a_slide_turns_round_where_it_is(void)
{
    start();
    script_view_film_frame_changed(1, 1);
    run_ticks(4);
    script_view_film_frame_changed(0, 1);
    check_offset(13);
    check_offset(14);
    script_view_film_frame_changed(1, 1);
    check_offset(13);
    check_offset(12);
}

static void test_the_plain_commands_cut_a_slide_short(void)
{
    start();
    script_view_film_frame_changed(1, 1);
    run_ticks(4);
    script_view_film_frame_changed(1, 0);
    CHECK_INT(offset_after_a_tick(), 0);
    script_view_film_frame_changed(0, 1);
    run_ticks(4);
    script_view_film_frame_changed(0, 0);
    CHECK_INT(offset_after_a_tick(), HIDDEN);
    script_view_film_frame_changed(1, 1);
    check_the_belts_slide_in();
}

static void test_a_slide_to_where_the_belts_are_moves_nothing(void)
{
    start();
    script_view_film_frame_changed(0, 1);
    CHECK_INT(offset_after_a_tick(), HIDDEN);
    open_at_once();
    script_view_film_frame_changed(1, 1);
    CHECK_INT(offset_after_a_tick(), 0);
}

static void test_the_last_command_of_a_tick_wins(void)
{
    start();
    open_at_once();
    script_view_film_frame_changed(0, 0);
    script_view_film_frame_changed(1, 1);
    CHECK_INT(offset_after_a_tick(), 0);
}

static void test_a_new_scene_drops_a_slide_and_a_waiting_command(void)
{
    start();
    script_view_film_frame_changed(1, 1);
    run_ticks(4);
    script_view_film_frame_changed(1, 1);
    script_bridge_outputs()->stage_cleared();
    CHECK_INT(offset_on_the_world(), HIDDEN);
    CHECK_INT(offset_after_a_tick(), HIDDEN);
    script_view_film_frame_changed(1, 1);
    check_the_belts_slide_in();
}

static void test_the_phone_split_slides_the_same_belts_and_puts_them_away(void)
{
    start();
    script_view_phone_split_spawned(&split_row, PHONE_SPLIT_NAME, &no_slide);
    run_ticks(TICKS_BEFORE_THE_SPLIT_OPENS_THE_BELTS);
    CHECK_INT(offset_on_the_world(), HIDDEN);
    check_the_belts_slide_in();
    script_view_effect_deleted(PHONE_SPLIT_NAME);
    CHECK_INT(offset_after_a_tick(), HIDDEN);
}

static void test_the_phone_split_leaves_belts_it_did_not_open(void)
{
    start();
    script_view_film_frame_changed(1, 1);
    run_ticks(4);
    script_view_phone_split_spawned(&split_row, PHONE_SPLIT_NAME, &no_slide);
    check_offset(11);
    run_ticks(TICKS_BEFORE_THE_SPLIT_OPENS_THE_BELTS);
    CHECK_INT(offset_on_the_world(), 0);
    script_view_effect_deleted(PHONE_SPLIT_NAME);
    CHECK_INT(offset_after_a_tick(), 0);
}

static void test_the_belts_slide_over_a_still(void)
{
    start();
    script_view_screen_still_changed(1, 0);
    script_view_film_frame_changed(1, 1);
    run_ticks(1);
    CHECK_INT(offset_on_the_world(), HIDDEN);
    CHECK_INT(offset_on_the_covers(), HIDDEN);
    script_view_snapshot_taken();
    CHECK(is_near(offset_on_the_covers(), 844));
    CHECK_INT(offset_on_the_world(), HIDDEN);
    run_ticks(SLIDE_STEPS);
    CHECK_INT(offset_on_the_covers(), 0);
    script_view_film_frame_changed(0, 1);
    run_ticks(SLIDE_STEPS);
    CHECK_INT(offset_on_the_covers(), OFF_THE_SCREEN);
    run_ticks(1);
    CHECK_INT(offset_on_the_covers(), HIDDEN);
}

int main(void)
{
    test_the_belts_slide_in_two_ds_pixels_a_tick();
    test_the_belts_slide_out_and_are_put_away_a_tick_later();
    test_a_slide_turns_round_where_it_is();
    test_the_plain_commands_cut_a_slide_short();
    test_a_slide_to_where_the_belts_are_moves_nothing();
    test_the_last_command_of_a_tick_wins();
    test_a_new_scene_drops_a_slide_and_a_waiting_command();
    test_the_phone_split_slides_the_same_belts_and_puts_them_away();
    test_the_phone_split_leaves_belts_it_did_not_open();
    test_the_belts_slide_over_a_still();
    fake_files_reset();
    return test_finish("unit/film_belts_slide");
}
