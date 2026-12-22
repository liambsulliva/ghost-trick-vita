#include <stdio.h>
#include <math.h>
#include <string.h>
#include "fakes/fake_platform.h"
#include "fakes/fake_renderer.h"
#include "fakes/fake_reader.h"
#include "fakes/fake_texture_files.h"
#include "texture_cache.h"
#include "pause_people.h"
#include "pause_widgets.h"
#include "phone_book_plates.h"
#include "phone_book_wheel.h"
#include "fate_meter.h"
#include "scene_stage.h"
#include "scene_view.h"
#include "script_ui_view.h"
#include "run_log.h"
#include "test_support.h"

#define PILL_FULLY_SHOWN 8
#define TICKS_FOR_A_BALLOON_TO_OPEN 20
#define PAUSE_ICON_CELL_Y 421.0f
#define PILL_ART_TEXELS 512.0f
#define PILL_RING_PRESSED_CELL_Y 180.0f
#define TOP_PILL_SCREEN_Y_LIMIT 100.0f

static void show_pill(struct script_hud_view *view, enum script_pill_id id, int slide_step, int is_pressed)
{
    view->pills[id].is_on_screen = 1;
    view->pills[id].slide_step = slide_step;
    view->pills[id].is_pressed = is_pressed;
}

static void test_a_shown_pill_answers_a_tap_inside_it(void)
{
    struct script_hud_view view;

    memset(&view, 0, sizeof(view));
    show_pill(&view, SCRIPT_PILL_TRICK, PILL_FULLY_SHOWN, 0);
    script_ui_view_hud_changed(&view);
    CHECK_INT(script_ui_view_pill_at(850.0f, 510.0f), SCRIPT_PILL_TRICK);
    CHECK_INT(script_ui_view_pill_at(480.0f, 510.0f), -1);
}

static void test_a_sliding_or_pressed_pill_does_not_answer(void)
{
    struct script_hud_view view;

    memset(&view, 0, sizeof(view));
    show_pill(&view, SCRIPT_PILL_TRICK, 3, 0);
    script_ui_view_hud_changed(&view);
    CHECK_INT(script_ui_view_pill_at(850.0f, 510.0f), -1);
    show_pill(&view, SCRIPT_PILL_TRICK, PILL_FULLY_SHOWN, 1);
    script_ui_view_hud_changed(&view);
    CHECK_INT(script_ui_view_pill_at(850.0f, 510.0f), -1);
}

static void test_pills_stay_quiet_during_a_movie(void)
{
    struct script_hud_view view;

    memset(&view, 0, sizeof(view));
    show_pill(&view, SCRIPT_PILL_GHOST, PILL_FULLY_SHOWN, 0);
    view.is_hidden_for_movie = 1;
    script_ui_view_hud_changed(&view);
    CHECK_INT(script_ui_view_pill_at(100.0f, 510.0f), -1);
}

static int pill_draws_now(void)
{
    fake_renderer_clear_draws();
    script_ui_view_draw();
    return fake_renderer_draw_count();
}

static int the_pause_icon_is_drawn(void)
{
    int index;

    for (index = 0; index < fake_renderer_draw_count(); index++) {
        const struct fake_draw *draw;

        draw = fake_renderer_draw(index);
        if (!draw->is_filled_rect && draw->screen_area.x > 800.0f && draw->texture_area.x == 0.0f && draw->texture_area.y == PAUSE_ICON_CELL_Y / PILL_ART_TEXELS) {
            return 1;
        }
    }
    return 0;
}

static void test_phone_rows_load_while_the_book_is_hidden(void)
{
    static const char notes[] = "order 1\nplace_count 2\nthumb unknown 0 0 104 78\nnote 2 1 20 first\nnote 2 2 20 second\nnote 2 2 40 renamed\n";
    struct script_hud_view view;
    int frame;

    fake_files_reset();
    fake_reader_reset();
    fake_files_add_rgba_texture("tex/first.gtex", 8, 8);
    fake_files_add_rgba_texture("tex/second.gtex", 8, 8);
    fake_files_add_rgba_texture("tex/renamed.gtex", 8, 8);
    texture_cache_init("tex", TEXTURE_CACHE_DEFAULT_BUDGET_BYTES);
    CHECK_INT(pause_people_read_text(notes, sizeof(notes) - 1), 3);
    memset(&view, 0, sizeof(view));
    view.phone_book_count = 2;
    view.phone_book_places[0] = 1;
    view.phone_book_places[1] = 2;
    view.phone_book_note_levels[1] = 21;
    view.phone_book_cursor = 1;
    view.phone_book_next_level = 31;
    for (frame = 0; frame < 8; frame++) {
        texture_cache_begin_frame();
        script_ui_view_hud_changed(&view);
        texture_cache_upload_finished_reads(4);
    }
    CHECK(texture_cache_use_or_start_loading("first")->state == CACHED_TEXTURE_READY);
    CHECK(texture_cache_use_or_start_loading("second")->state == CACHED_TEXTURE_READY);
    CHECK(texture_cache_use_or_start_loading("renamed")->state == CACHED_TEXTURE_READY);
    texture_cache_clear();
}

static void test_phone_rows_are_ready_across_both_ends(void)
{
    static const char notes[] = "order 1\nplace_count 7\nthumb unknown 0 0 104 78\nnote 2 1 20 first\nnote 2 7 20 last\n";
    struct script_hud_view view;
    int index;
    int side;

    memset(&view, 0, sizeof(view));
    view.phone_book_count = 7;
    for (index = 0; index < view.phone_book_count; index++) {
        view.phone_book_places[index] = index + 1;
    }
    for (side = 0; side < 2; side++) {
        int frame;

        fake_files_reset();
        fake_reader_reset();
        fake_files_add_rgba_texture("tex/first.gtex", 8, 8);
        fake_files_add_rgba_texture("tex/last.gtex", 8, 8);
        texture_cache_init("tex", TEXTURE_CACHE_DEFAULT_BUDGET_BYTES);
        CHECK_INT(pause_people_read_text(notes, sizeof(notes) - 1), 2);
        view.phone_book_cursor = side == 0 ? 1 : 5;
        for (frame = 0; frame < 8; frame++) {
            texture_cache_begin_frame();
            script_ui_view_hud_changed(&view);
            texture_cache_upload_finished_reads(4);
        }
        CHECK(texture_cache_use_or_start_loading("first")->state == CACHED_TEXTURE_READY);
        CHECK(texture_cache_use_or_start_loading("last")->state == CACHED_TEXTURE_READY);
        texture_cache_clear();
    }
}

static int draws_of_width(float width)
{
    int index;
    int found;

    found = 0;
    fake_renderer_clear_draws();
    script_ui_view_draw();
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        const struct fake_draw *draw;

        draw = fake_renderer_draw(index);
        found = found + (!draw->is_filled_rect && draw->screen_area.width == width);
    }
    return found;
}

static void settle_the_phone_wheel(struct script_hud_view *view)
{
    view->phone_wheel.enter_age = PHONE_WHEEL_SETTLED;
    view->phone_wheel.bar_age = PHONE_WHEEL_SETTLED;
    view->phone_wheel.arrow_age = PHONE_WHEEL_SETTLED;
    view->phone_wheel.flip_age = PHONE_WHEEL_SETTLED;
    view->phone_wheel.scroll_age = PHONE_WHEEL_SETTLED;
}

static const struct fake_draw *draw_of_width(float width)
{
    const struct fake_draw *found;
    int index;

    found = NULL;
    fake_renderer_clear_draws();
    script_ui_view_draw();
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        if (!fake_renderer_draw(index)->is_filled_rect && fake_renderer_draw(index)->screen_area.width == width) {
            found = fake_renderer_draw(index);
        }
    }
    return found;
}

static int narrow_draws_on_the_screen(void)
{
    const struct fake_draw *draw;
    int index;
    int found;

    found = 0;
    fake_renderer_clear_draws();
    script_ui_view_draw();
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        draw = fake_renderer_draw(index);
        found = found + (draw->screen_area.width < (float)RENDERER_WIDTH && draw->screen_area.x < (float)RENDERER_WIDTH);
    }
    return found;
}

static void check_the_rows_leave_the_screen(struct script_hud_view *view)
{
    settle_the_phone_wheel(view);
    view->phone_wheel.leave_speed = 18;
    view->phone_wheel.leave_age = 0;
    view->phone_wheel.bar_leave_age = 1;
    script_ui_view_hud_changed(view);
    CHECK(narrow_draws_on_the_screen() > 0);
    view->phone_wheel.leave_age = 14;
    script_ui_view_hud_changed(view);
    CHECK_INT(narrow_draws_on_the_screen(), 0);
}

static void test_the_phone_rows_leave_the_screen_in_a_set_without_the_wheel(void)
{
    static const char notes[] = "order 1\nplace_count 2\nthumb unknown 0 0 104 78\nthumb frame 0 0 104 78\nnote 2 1 20 first\nnote 2 2 20 first\n";
    static const char plates[] = "sheet ds_phone_book\nplate 32785 0 60 128 32 -64 -16\nplace 1 32785 32785 32785 20 255\nplace 2 32785 32785 32785 20 255\n";
    static struct script_tables tables;
    struct script_hud_view view;
    int index;

    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_files_add_rgba_texture("tex/first.gtex", 512, 512);
    fake_files_add_rgba_texture("tex/ds_phone_book.gtex", 512, 512);
    fake_files_add_rgba_texture("tex/" PAUSE_PEOPLE_THUMB_SHEET ".gtex", 512, 512);
    texture_cache_init("tex", TEXTURE_CACHE_DEFAULT_BUDGET_BYTES);
    CHECK(texture_cache_load_now("first")->state == CACHED_TEXTURE_READY);
    CHECK(texture_cache_load_now("ds_phone_book")->state == CACHED_TEXTURE_READY);
    CHECK(texture_cache_load_now(PAUSE_PEOPLE_THUMB_SHEET)->state == CACHED_TEXTURE_READY);
    CHECK_INT(pause_people_read_text(notes, sizeof(notes) - 1), 2);
    memset(&tables, 0, sizeof(tables));
    script_ui_view_start(&tables);
    scene_stage_hide_card();
    scene_stage_set_fade(0.0f);
    memset(&view, 0, sizeof(view));
    view.phone_book_is_up = 1;
    view.phone_book_count = 2;
    for (index = 0; index < 2; index++) {
        view.phone_book_places[index] = index + 1;
        view.phone_book_note_levels[index] = 21;
    }
    check_the_rows_leave_the_screen(&view);
    CHECK_INT(phone_book_plates_read_text(plates, sizeof(plates) - 1), 2);
    check_the_rows_leave_the_screen(&view);
    CHECK_INT(phone_book_plates_read_text("", 0), 0);
    script_ui_view_stop_clips();
    texture_cache_clear();
}

static void test_the_ds_phone_wheel_sits_where_the_ds_has_it(void)
{
    static const char wheel[] = "sheet ds_phone_book\nplate 32777 0 0 256 24 -128 72\nplate 32782 0 30 192 24 -64 72\nplate 32785 0 60 128 32 -64 -16\nplate 32786 0 100 126 32 -63 -16\nplate 98322 0 140 124 32 -62 -16\nplace 1 32785 32785 32785 20 255\nplace 2 32785 32785 32785 20 255\nprompt bar 32777\nprompt where_to 32782\npart up 0 200 20 20 -10 -10\npart up_lit 0 200 21 20 -10 -10\npart down 0 200 22 20 -11 -10\npart down_lit 0 200 23 20 -11 -10\npart dial 200 200 170 170 -85 -85\npart dial_centre 200 200 92 92 -46 -46\npart frame 0 240 130 34 -77 -17\npart row_line 0 280 72 4 -8 -2\npart line 0 290 250 6 -125 -3\n";
    static struct script_tables tables;
    struct script_hud_view view;
    const struct fake_draw *draw;

    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_files_add_rgba_texture("tex/ds_phone_book.gtex", 512, 512);
    texture_cache_init("tex", TEXTURE_CACHE_DEFAULT_BUDGET_BYTES);
    CHECK(texture_cache_load_now("ds_phone_book")->state == CACHED_TEXTURE_READY);
    CHECK_INT(phone_book_plates_read_text(wheel, sizeof(wheel) - 1), 2);
    memset(&tables, 0, sizeof(tables));
    script_ui_view_start(&tables);
    scene_stage_hide_card();
    scene_stage_set_fade(0.0f);
    memset(&view, 0, sizeof(view));
    view.phone_book_is_up = 1;
    view.phone_book_count = 2;
    view.phone_book_places[0] = 1;
    view.phone_book_places[1] = 2;
    settle_the_phone_wheel(&view);
    script_ui_view_hud_changed(&view);
    draw = draw_of_width(252.0f);
    CHECK(draw != NULL && draw->screen_area.x == 490.0f && draw->screen_area.y == 216.0f);
    draw = draw_of_width(256.0f);
    CHECK(draw != NULL && draw->screen_area.x == 504.0f && draw->screen_area.y == 280.0f);
    draw = draw_of_width(260.0f);
    CHECK(draw != NULL && draw->screen_area.x == 486.0f);
    draw = draw_of_width(384.0f);
    CHECK(draw != NULL && draw->screen_area.y == 496.0f);
    CHECK_INT(draws_of_width(960.0f), 2);
    CHECK_INT(draws_of_width(40.0f), 1);
    view.phone_wheel.here = 1;
    script_ui_view_hud_changed(&view);
    CHECK_INT(draws_of_width(248.0f), 1);
    CHECK_INT(draws_of_width(252.0f), 0);
    view.phone_wheel.here = 0;
    view.phone_wheel.flip_age = 0;
    script_ui_view_hud_changed(&view);
    CHECK_INT(draws_of_width(252.0f), 0);
    CHECK_INT(draws_of_width(260.0f), 1);
    CHECK_INT(draws_of_width(144.0f), 1);
    view.phone_wheel.flip_age = PHONE_WHEEL_SETTLED;
    view.phone_wheel.dial_last_step = -1;
    view.phone_wheel.scroll_age = 3;
    script_ui_view_hud_changed(&view);
    CHECK_INT(draws_of_width(42.0f), 1);
    CHECK_INT(draws_of_width(44.0f), 1);
    view.phone_wheel.frame_is_hidden = 1;
    view.phone_book_is_update = 1;
    view.phone_wheel.bar_leave_age = PHONE_WHEEL_SETTLED;
    script_ui_view_hud_changed(&view);
    CHECK_INT(draws_of_width(260.0f), 0);
    CHECK_INT(draws_of_width(960.0f), 1);
    view.phone_book_is_up = 0;
    view.phone_wheel.dark_ticks = 30;
    script_ui_view_hud_changed(&view);
    CHECK_INT(draws_of_width(960.0f), 1);
    CHECK(fake_renderer_draw(0)->is_filled_rect);
    view.phone_wheel.dark_ticks = 0;
    script_ui_view_hud_changed(&view);
    CHECK_INT(draws_of_width(960.0f), 0);
    CHECK_INT(phone_book_plates_read_text("", 0), 0);
    script_ui_view_stop_clips();
    texture_cache_clear();
}

static void test_the_new_number_notice_follows_each_set(void)
{
    static const char words[] = "text bar.phone_tab 0 0 101 30\ntext bar.new_number 0 40 203 30\n";
    static const char plates[] = "sheet ds_phone_book\nplate 32777 0 0 256 24 -128 72\nplate 32784 0 30 168 24 -72 72\nplate 32785 0 60 128 32 -64 -16\nplace 1 32785 32785 32785 20 255\nprompt bar 32777\n";
    static const char notice[] = "prompt new_number 32784\n";
    static struct script_tables tables;
    char with_notice[sizeof(plates) + sizeof(notice)];
    struct script_hud_view view;

    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_files_add_rgba_texture("tex/pause_widgets.gtex", 512, 512);
    fake_files_add_rgba_texture("tex/ds_phone_book.gtex", 512, 512);
    texture_cache_init("tex", TEXTURE_CACHE_DEFAULT_BUDGET_BYTES);
    CHECK(texture_cache_load_now("pause_widgets")->state == CACHED_TEXTURE_READY);
    CHECK(texture_cache_load_now("ds_phone_book")->state == CACHED_TEXTURE_READY);
    CHECK_INT(pause_widgets_read_text(words, sizeof(words) - 1), 2);
    memset(&tables, 0, sizeof(tables));
    script_ui_view_start(&tables);
    scene_stage_hide_card();
    scene_stage_set_fade(0.0f);
    memset(&view, 0, sizeof(view));
    view.phone_book_is_up = 1;
    settle_the_phone_wheel(&view);
    view.phone_book_shows_new_number = 1;
    script_ui_view_hud_changed(&view);
    CHECK_INT(draws_of_width(101.0f), 1);
    CHECK_INT(draws_of_width(203.0f), 1);
    view.phone_book_is_update = 1;
    script_ui_view_hud_changed(&view);
    CHECK_INT(draws_of_width(203.0f), 0);
    snprintf(with_notice, sizeof(with_notice), "%s%s", plates, notice);
    CHECK_INT(phone_book_plates_read_text(with_notice, (unsigned int)strlen(with_notice)), 1);
    CHECK_INT(draws_of_width(336.0f), 1);
    CHECK_INT(draws_of_width(512.0f), 1);
    CHECK_INT(draws_of_width(101.0f) + draws_of_width(203.0f), 0);
    view.phone_book_is_update = 0;
    script_ui_view_hud_changed(&view);
    CHECK_INT(draws_of_width(336.0f), 1);
    view.phone_book_shows_new_number = 0;
    script_ui_view_hud_changed(&view);
    CHECK_INT(draws_of_width(336.0f), 0);
    CHECK_INT(draws_of_width(101.0f), 1);
    view.phone_book_shows_new_number = 1;
    script_ui_view_hud_changed(&view);
    CHECK_INT(phone_book_plates_read_text(plates, sizeof(plates) - 1), 1);
    CHECK_INT(draws_of_width(101.0f), 1);
    CHECK_INT(phone_book_plates_read_text("", 0), 0);
    CHECK_INT(pause_widgets_read_text("", 0), 0);
    script_ui_view_stop_clips();
    texture_cache_clear();
}

static void test_pills_hide_under_a_card_or_a_full_fade(void)
{
    static struct script_tables tables;
    struct script_hud_view view;

    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_files_add_rgba_texture("assets/textures/hud_button_art.gtex", 8, 8);
    fake_files_add_rgba_texture("assets/textures/hud_sheet.gtex", 8, 8);
    texture_cache_init("assets/textures", TEXTURE_CACHE_DEFAULT_BUDGET_BYTES);
    CHECK(texture_cache_load_now("hud_button_art")->state == CACHED_TEXTURE_READY);
    CHECK(texture_cache_load_now("hud_sheet")->state == CACHED_TEXTURE_READY);
    memset(&tables, 0, sizeof(tables));
    script_ui_view_start(&tables);
    memset(&view, 0, sizeof(view));
    view.pause_is_offered = 1;
    show_pill(&view, SCRIPT_PILL_GHOST, PILL_FULLY_SHOWN, 0);
    script_ui_view_hud_changed(&view);
    scene_stage_hide_card();
    scene_stage_set_fade(0.0f);
    CHECK(pill_draws_now() > 0);
    CHECK(the_pause_icon_is_drawn());
    CHECK_INT(script_ui_view_pill_at(100.0f, 510.0f), SCRIPT_PILL_GHOST);
    view.phone_book_is_up = 1;
    script_ui_view_hud_changed(&view);
    CHECK_INT(pill_draws_now(), 1);
    CHECK(fake_renderer_draw(0)->is_filled_rect);
    CHECK(!the_pause_icon_is_drawn());
    CHECK_INT(script_ui_view_pill_at(100.0f, 510.0f), -1);
    view.phone_book_is_up = 0;
    script_ui_view_hud_changed(&view);
    CHECK(pill_draws_now() > 1);
    CHECK(the_pause_icon_is_drawn());
    CHECK_INT(script_ui_view_pill_at(100.0f, 510.0f), SCRIPT_PILL_GHOST);
    scene_stage_set_fade(0.5f);
    CHECK(pill_draws_now() > 0);
    scene_stage_set_fade(1.0f);
    CHECK_INT(pill_draws_now(), 0);
    CHECK_INT(script_ui_view_pill_at(100.0f, 510.0f), -1);
    scene_stage_set_fade(0.0f);
    scene_stage_show_card("some_card");
    CHECK_INT(pill_draws_now(), 0);
    CHECK_INT(script_ui_view_pill_at(100.0f, 510.0f), -1);
    scene_stage_hide_card();
    CHECK(pill_draws_now() > 0);
    scene_effects_set_flash(scene_stage_effects(), 1.0f);
    CHECK_INT(pill_draws_now(), 0);
    CHECK_INT(script_ui_view_pill_at(100.0f, 510.0f), -1);
    scene_effects_set_flash(scene_stage_effects(), 0.0f);
    scene_effects_set_cover_mask(scene_stage_effects(), 1, 0, 1.0f, 0);
    CHECK_INT(pill_draws_now(), 0);
    CHECK_INT(script_ui_view_pill_at(100.0f, 510.0f), -1);
    scene_effects_reset(scene_stage_effects());
    CHECK(pill_draws_now() > 0);
}

static int a_pressed_ring_is_drawn_at_the_top_right(void)
{
    int index;

    for (index = 0; index < fake_renderer_draw_count(); index++) {
        const struct fake_draw *draw;

        draw = fake_renderer_draw(index);
        if (!draw->is_filled_rect && draw->screen_area.x > 800.0f && draw->screen_area.y < TOP_PILL_SCREEN_Y_LIMIT && draw->texture_area.y == PILL_RING_PRESSED_CELL_Y / PILL_ART_TEXELS) {
            return 1;
        }
    }
    return 0;
}

static void test_start_presses_the_start_button_down_and_it_rises_again(void)
{
    struct script_hud_view view;
    int tick;

    memset(&view, 0, sizeof(view));
    view.pause_is_offered = 1;
    show_pill(&view, SCRIPT_PILL_GHOST, PILL_FULLY_SHOWN, 0);
    script_ui_view_hud_changed(&view);
    scene_stage_hide_card();
    scene_stage_set_fade(0.0f);
    (void)pill_draws_now();
    CHECK(!a_pressed_ring_is_drawn_at_the_top_right());
    script_ui_view_press_start_button();
    (void)pill_draws_now();
    CHECK(a_pressed_ring_is_drawn_at_the_top_right());
    for (tick = 0; tick < SCRIPT_PILL_PRESS_TICKS; tick++) {
        script_ui_view_advance();
    }
    (void)pill_draws_now();
    CHECK(!a_pressed_ring_is_drawn_at_the_top_right());
    view.pause_is_offered = 0;
    script_ui_view_hud_changed(&view);
    script_ui_view_press_start_button();
    view.pause_is_offered = 1;
    script_ui_view_hud_changed(&view);
    (void)pill_draws_now();
    CHECK(!a_pressed_ring_is_drawn_at_the_top_right());
}

static int a_tap_somewhere_finds(enum script_pill_id id)
{
    float x;
    float y;

    for (y = 10.0f; y < 544.0f; y = y + 10.0f) {
        for (x = 5.0f; x < 960.0f; x = x + 10.0f) {
            if (script_ui_view_pill_at(x, y) == (int)id) {
                return 1;
            }
        }
    }
    return 0;
}

static void test_every_pill_has_a_place_and_draws(void)
{
    struct script_hud_view view;
    int id;

    scene_stage_hide_card();
    scene_stage_set_fade(0.0f);
    for (id = 0; id < SCRIPT_PILL_COUNT; id++) {
        memset(&view, 0, sizeof(view));
        show_pill(&view, (enum script_pill_id)id, PILL_FULLY_SHOWN, 0);
        script_ui_view_hud_changed(&view);
        CHECK(pill_draws_now() > 0);
        CHECK(a_tap_somewhere_finds((enum script_pill_id)id));
    }
    memset(&view, 0, sizeof(view));
    script_ui_view_hud_changed(&view);
}

static void test_the_rewind_button_answers_only_while_it_is_up(void)
{
    struct script_hud_view view;

    memset(&view, 0, sizeof(view));
    script_ui_view_hud_changed(&view);
    CHECK(!script_ui_view_rewind_button_is_at(480.0f, 272.0f));
    view.rewind_select_ticks = 30;
    script_ui_view_hud_changed(&view);
    CHECK(script_ui_view_rewind_button_is_at(480.0f, 272.0f));
    CHECK(!script_ui_view_rewind_button_is_at(100.0f, 100.0f));
}

static int side_hud_draws(void)
{
    fake_renderer_clear_draws();
    script_ui_view_draw_under_talk();
    return fake_renderer_draw_count();
}

static void check_each_full_cover_hides_the_side_hud(void)
{
    struct scene_effects *effects;

    effects = scene_stage_effects();
    scene_effects_set_flash(effects, 1.0f);
    CHECK_INT(side_hud_draws(), 0);
    scene_effects_set_flash(effects, 0.5f);
    CHECK(side_hud_draws() > 0);
    CHECK(fake_renderer_draw(0)->color.alpha == 0.5f);
    scene_effects_set_flash(effects, 0.0f);
    scene_effects_set_cover_mask(effects, 1, 0, 1.0f, 0);
    CHECK_INT(side_hud_draws(), 0);
    scene_stage_show_card("some_card");
    CHECK_INT(side_hud_draws(), 1);
    CHECK(fake_renderer_draw(0)->color.alpha == 1.0f);
    scene_stage_set_fade(0.5f);
    CHECK_INT(side_hud_draws(), 1);
    CHECK(fake_renderer_draw(0)->color.alpha == 0.5f);
    scene_stage_set_fade(1.0f);
    CHECK_INT(side_hud_draws(), 0);
    scene_stage_set_fade(0.0f);
    scene_stage_hide_card();
    CHECK_INT(side_hud_draws(), 0);
    scene_effects_set_cover_mask(effects, 1, 0, 1.0f, 1);
    CHECK_INT(side_hud_draws(), 0);
    scene_effects_set_cover_mask(effects, 1, 0, 0.25f, 0);
    CHECK(side_hud_draws() > 0);
    CHECK(fake_renderer_draw(0)->color.alpha == 0.75f);
    scene_effects_set_cover_mask(effects, 1, 1, 0.0f, 0);
    CHECK_INT(side_hud_draws(), 0);
    scene_effects_create_beam(effects, "lamp", 0.0f, 0.0f, 10.0f, 10.0f, 5.0f);
    CHECK(side_hud_draws() > 0);
    scene_effects_set_cover_mask(effects, 1, 0, 1.0f, 0);
    CHECK_INT(side_hud_draws(), 0);
    scene_effects_reset(effects);
    scene_effects_set_cover_mask(effects, 1, 0, 0.0f, 0);
    scene_effects_create_beam(effects, "lamp", 0.0f, 0.0f, 10.0f, 10.0f, 0.0f);
    CHECK_INT(side_hud_draws(), 0);
    scene_effects_ramp_beam_cover(effects, "lamp", 0.0f, 0);
    CHECK(side_hud_draws() > 0);
    scene_effects_reset(effects);
    scene_effects_create_iris(effects, "lamp", 128.0f, 96.0f, 40.0f, 1.0f, 0);
    scene_effects_set_cover_mask(effects, 1, 0, 1.0f, 0);
    CHECK_INT(side_hud_draws(), 0);
    scene_effects_reset(effects);
    CHECK(side_hud_draws() > 0);
    CHECK(fake_renderer_draw(0)->color.alpha == 1.0f);
}

static void test_the_side_label_and_hourglass_draw_under_the_talk(void)
{
    static struct script_tables tables;
    struct script_hud_view view;
    int main_draws;

    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_files_add_rgba_texture("assets/textures/side_label.gtex", 8, 8);
    fake_files_add_rgba_texture("assets/textures/ui_hourglass.gtex", 8, 8);
    texture_cache_init("assets/textures", TEXTURE_CACHE_DEFAULT_BUDGET_BYTES);
    CHECK(texture_cache_load_now("side_label")->state == CACHED_TEXTURE_READY);
    CHECK(texture_cache_load_now("ui_hourglass")->state == CACHED_TEXTURE_READY);
    memset(&tables, 0, sizeof(tables));
    script_ui_view_start(&tables);
    memset(&view, 0, sizeof(view));
    view.side_is_on = 1;
    view.side_hourglass_is_out = 1;
    view.fate_level = 3;
    view.world_is_running = 1;
    script_ui_view_hud_changed(&view);
    scene_stage_hide_card();
    scene_stage_set_fade(0.0f);
    scene_effects_reset(scene_stage_effects());
    fake_renderer_clear_draws();
    script_ui_view_draw();
    main_draws = fake_renderer_draw_count();
    fake_renderer_clear_draws();
    script_ui_view_draw_under_talk();
    CHECK_INT(main_draws, 0);
    CHECK(fake_renderer_draw_count() > 0);
    view.fate_level = 0;
    script_ui_view_hud_changed(&view);
    fake_renderer_clear_draws();
    script_ui_view_draw_under_talk();
    CHECK(fake_renderer_draw_count() > 1);
    view.side_hourglass_is_out = 0;
    view.fate_level = 5;
    script_ui_view_hud_changed(&view);
    fake_renderer_clear_draws();
    script_ui_view_draw_under_talk();
    CHECK_INT(fake_renderer_draw_count(), 1);
    view.side_hourglass_is_out = 1;
    view.fate_level = 3;
    script_ui_view_hud_changed(&view);
    fake_renderer_clear_draws();
    scene_stage_set_fade(1.0f);
    script_ui_view_draw_under_talk();
    CHECK_INT(fake_renderer_draw_count(), 0);
    scene_stage_set_fade(0.0f);
    check_each_full_cover_hides_the_side_hud();
    view.is_hidden_for_movie = 1;
    script_ui_view_hud_changed(&view);
    fake_renderer_clear_draws();
    script_ui_view_draw_under_talk();
    CHECK_INT(fake_renderer_draw_count(), 0);
    view.a_call_splits_the_screen = 1;
    script_ui_view_hud_changed(&view);
    script_ui_view_draw_under_talk();
    CHECK(fake_renderer_draw_count() > 0);
    view.a_call_splits_the_screen = 0;
    view.is_hidden_for_movie = 0;
    view.swirl_is_on = 1;
    script_ui_view_hud_changed(&view);
    fake_renderer_clear_draws();
    script_ui_view_draw_under_talk();
    CHECK_INT(fake_renderer_draw_count(), 0);
    view.swirl_is_on = 0;
    script_ui_view_hud_changed(&view);
    fake_renderer_clear_draws();
    script_ui_view_draw_under_talk();
    CHECK(fake_renderer_draw_count() > 0);
}

static void test_the_start_button_shows_top_right_with_the_ui_and_steps_aside_for_the_hourglass(void)
{
    static struct script_tables tables;
    struct script_hud_view view;

    memset(&tables, 0, sizeof(tables));
    script_ui_view_start(&tables);
    scene_stage_hide_card();
    scene_stage_set_fade(0.0f);
    memset(&view, 0, sizeof(view));
    view.pause_is_offered = 1;
    script_ui_view_hud_changed(&view);
    CHECK(!script_ui_view_start_button_is_shown());
    CHECK(!script_ui_view_start_button_is_at(910.0f, 30.0f));
    show_pill(&view, SCRIPT_PILL_GHOST, PILL_FULLY_SHOWN, 0);
    script_ui_view_hud_changed(&view);
    CHECK(script_ui_view_start_button_is_shown());
    CHECK(script_ui_view_start_button_is_at(910.0f, 30.0f));
    CHECK(!script_ui_view_start_button_is_at(480.0f, 30.0f));
    show_pill(&view, SCRIPT_PILL_HOURGLASS, PILL_FULLY_SHOWN, 0);
    script_ui_view_hud_changed(&view);
    CHECK(!script_ui_view_start_button_is_at(910.0f, 30.0f));
    CHECK_INT(script_ui_view_pill_at(910.0f, 30.0f), SCRIPT_PILL_HOURGLASS);
    CHECK(script_ui_view_start_button_is_at(830.0f, 30.0f));
    view.pause_is_offered = 0;
    script_ui_view_hud_changed(&view);
    CHECK(!script_ui_view_start_button_is_shown());
    CHECK(!script_ui_view_start_button_is_at(830.0f, 30.0f));
    view.pause_is_offered = 1;
    view.picture_is_hidden = 1;
    script_ui_view_hud_changed(&view);
    CHECK(!script_ui_view_start_button_is_shown());
    view.picture_is_hidden = 0;
    view.is_hidden_for_movie = 1;
    script_ui_view_hud_changed(&view);
    CHECK(!script_ui_view_start_button_is_shown());
    memset(&view, 0, sizeof(view));
    script_ui_view_hud_changed(&view);
}

static const char choice_book_text[] = "font talk_font\nglyph 0 0 8 8 0 0 9\ntalk cap_one\npage - 0 0 0 0 1 0\nline 40 440 3 0 0 0\ntalk cap_two\npage - 0 0 0 0 2 0\nline 40 422 2 0 0\nline 40 458 2 0 0\n";

static void start_choice_textures(int with_button_art)
{
    static struct script_tables tables;

    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_files_add_rgba_texture("assets/textures/talk_font.gtex", 8, 8);
    if (with_button_art) {
        fake_files_add_rgba_texture("assets/textures/ui_choice_buttons.gtex", 8, 8);
    }
    texture_cache_init("assets/textures", TEXTURE_CACHE_DEFAULT_BUDGET_BYTES);
    CHECK(texture_cache_load_now("talk_font")->state == CACHED_TEXTURE_READY);
    if (with_button_art) {
        CHECK(texture_cache_load_now("ui_choice_buttons")->state == CACHED_TEXTURE_READY);
    }
    memset(&tables, 0, sizeof(tables));
    script_ui_view_start(&tables);
    scene_stage_hide_card();
    scene_stage_set_fade(0.0f);
}

static void open_three_panels(struct script_hud_view *view, const struct script_talk_book *book)
{
    memset(view, 0, sizeof(*view));
    view->picture_is_hidden = 1;
    view->swirl_is_on = 1;
    view->choice.is_open = 1;
    view->choice.panel_count = 3;
    view->choice.cursor = 1;
    view->choice.book = book;
    view->choice.is_shown[0] = 1;
    view->choice.is_shown[1] = 1;
    view->choice.is_shown[2] = 1;
    view->choice.was_chosen[2] = 1;
    view->choice.captions[0] = script_talk_book_find(book, "cap_one");
    view->choice.captions[1] = script_talk_book_find(book, "cap_two");
    view->choice.captions[2] = script_talk_book_find(book, "cap_one");
}

static int draws_with_texture(renderer_texture texture, float top, float bottom)
{
    int index;
    int count;

    count = 0;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        const struct fake_draw *draw;

        draw = fake_renderer_draw(index);
        if (!draw->is_filled_rect && draw->texture == texture && draw->screen_area.y >= top && draw->screen_area.y + draw->screen_area.height <= bottom) {
            count = count + 1;
        }
    }
    return count;
}

static int filled_rects_between(float top, float bottom)
{
    int index;
    int count;

    count = 0;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        const struct fake_draw *draw;

        draw = fake_renderer_draw(index);
        if (draw->is_filled_rect && draw->screen_area.y >= top && draw->screen_area.y + draw->screen_area.height <= bottom) {
            count = count + 1;
        }
    }
    return count;
}

static void test_every_open_choice_panel_draws_its_button_icon_and_caption_over_the_swirl(void)
{
    static struct script_talk_book book;
    struct script_hud_view view;
    renderer_texture art;
    renderer_texture font;
    static const float row_top[3] = { 80.0f, 210.0f, 330.0f };
    static const float row_bottom[3] = { 210.0f, 330.0f, 460.0f };
    int row;

    CHECK(script_talk_book_parse(choice_book_text, sizeof(choice_book_text) - 1, &book));
    start_choice_textures(1);
    art = texture_cache_load_now("ui_choice_buttons")->texture;
    font = texture_cache_load_now("talk_font")->texture;
    open_three_panels(&view, &book);
    script_ui_view_hud_changed(&view);
    fake_renderer_clear_draws();
    script_ui_view_draw();
    for (row = 0; row < 3; row++) {
        CHECK_INT(draws_with_texture(art, row_top[row], row_bottom[row]), 10);
    }
    CHECK_INT(draws_with_texture(font, row_top[0], row_bottom[0]), 3);
    CHECK_INT(draws_with_texture(font, row_top[1], row_bottom[1]), 4);
    CHECK_INT(draws_with_texture(font, row_top[2], row_bottom[2]), 3);
    view.choice.is_open = 0;
    script_ui_view_hud_changed(&view);
    fake_renderer_clear_draws();
    script_ui_view_draw();
    CHECK_INT(draws_with_texture(art, 0.0f, 544.0f), 0);
    CHECK_INT(draws_with_texture(font, 0.0f, 544.0f), 0);
}

static int cells_drawn_from(renderer_texture art, float cell_x, float cell_y)
{
    const struct fake_draw *draw;
    int count;
    int index;

    count = 0;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        draw = fake_renderer_draw(index);
        count = count + (!draw->is_filled_rect && draw->texture == art && fabsf(draw->texture_area.x - cell_x / 512.0f) < 0.0001f && fabsf(draw->texture_area.y - cell_y / 236.0f) < 0.0001f);
    }
    return count;
}

static void check_choice_cells(int sharp_art, float plain_x, float plain_y, float marked_x, float marked_y)
{
    static struct script_talk_book book;
    struct script_hud_view view;
    renderer_texture art;

    CHECK(script_talk_book_parse(choice_book_text, sizeof(choice_book_text) - 1, &book));
    start_choice_textures(1);
    texture_cache_use_sharp_art(sharp_art);
    art = texture_cache_load_now("ui_choice_buttons")->texture;
    open_three_panels(&view, &book);
    script_ui_view_hud_changed(&view);
    fake_renderer_clear_draws();
    script_ui_view_draw();
    CHECK_INT(cells_drawn_from(art, plain_x, plain_y), 2);
    CHECK_INT(cells_drawn_from(art, marked_x, marked_y), 1);
    texture_cache_use_sharp_art(0);
}

static void test_choice_panels_are_orange_in_both_sets(void)
{
    check_choice_cells(0, 8.0f, 8.0f, 117.0f, 0.0f);
    check_choice_cells(1, 125.0f, 125.0f, 0.0f, 117.0f);
}

static void test_choice_panels_still_draw_without_their_button_art(void)
{
    static struct script_talk_book book;
    struct script_hud_view view;
    renderer_texture font;

    CHECK(script_talk_book_parse(choice_book_text, sizeof(choice_book_text) - 1, &book));
    start_choice_textures(0);
    font = texture_cache_load_now("talk_font")->texture;
    open_three_panels(&view, &book);
    script_ui_view_hud_changed(&view);
    fake_renderer_clear_draws();
    script_ui_view_draw();
    CHECK_INT(filled_rects_between(80.0f, 210.0f), 1);
    CHECK_INT(filled_rects_between(210.0f, 330.0f), 1);
    CHECK_INT(filled_rects_between(330.0f, 460.0f), 1);
    CHECK_INT(draws_with_texture(font, 0.0f, 544.0f), 10);
}

static float caption_ink_middle_in_first_row(const char *book_text, unsigned int size)
{
    static struct script_talk_book book;
    struct script_hud_view view;
    renderer_texture font;
    int index;

    CHECK(script_talk_book_parse(book_text, size, &book));
    start_choice_textures(1);
    font = texture_cache_load_now("talk_font")->texture;
    open_three_panels(&view, &book);
    script_ui_view_hud_changed(&view);
    fake_renderer_clear_draws();
    script_ui_view_draw();
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        const struct fake_draw *draw;

        draw = fake_renderer_draw(index);
        if (!draw->is_filled_rect && draw->texture == font) {
            return draw->screen_area.y + draw->screen_area.height / 2.0f;
        }
    }
    return -1.0f;
}

static void test_a_caption_sits_at_the_same_height_in_its_panel_whatever_the_font(void)
{
    static const char low_ink_book[] = "font talk_font\nglyph 0 0 8 26 0 10 9\ntalk cap_one\npage - 0 0 0 0 1 0\nline 40 440 3 0 0 0\ntalk cap_two\npage - 0 0 0 0 1 0\nline 40 440 1 0\n";
    static const char high_ink_book[] = "font talk_font\nglyph 0 0 8 31 0 34 9\ntalk cap_one\npage - 0 0 0 0 1 0\nline 40 440 3 0 0 0\ntalk cap_two\npage - 0 0 0 0 1 0\nline 40 440 1 0\n";
    float low;
    float high;

    low = caption_ink_middle_in_first_row(low_ink_book, sizeof(low_ink_book) - 1);
    high = caption_ink_middle_in_first_row(high_ink_book, sizeof(high_ink_book) - 1);
    CHECK(low > 0.0f && high > 0.0f);
    CHECK(low - high < 0.5f && high - low < 0.5f);
    CHECK(low > 150.0f && low < 165.0f);
}

static int pill_art_lines;

static void note_pill_art_line(const char *line)
{
    if (strstr(line, "hud_button_art") != NULL) {
        pill_art_lines = pill_art_lines + 1;
    }
}

static int pill_art_is_read(int sharp_art)
{
    int tick;

    start_choice_textures(1);
    texture_cache_use_sharp_art(sharp_art);
    pill_art_lines = 0;
    run_log_watch(note_pill_art_line);
    for (tick = 0; tick < 16; tick++) {
        script_ui_view_advance();
        fake_reader_release_reads(64);
        texture_cache_upload_finished_reads(64);
        texture_cache_begin_frame();
    }
    run_log_watch(NULL);
    texture_cache_use_sharp_art(0);
    return pill_art_lines > 0;
}

static void test_the_ds_set_never_asks_for_the_remastered_pill_art(void)
{
    CHECK_INT(pill_art_is_read(0), 1);
    CHECK_INT(pill_art_is_read(1), 0);
}

static const struct fake_draw *the_only_draw_from(renderer_texture texture)
{
    const struct fake_draw *found;
    int count;
    int index;

    found = NULL;
    count = 0;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        const struct fake_draw *draw;

        draw = fake_renderer_draw(index);
        if (!draw->is_filled_rect && !draw->is_rect_batch && draw->texture == texture) {
            found = draw;
            count = count + 1;
        }
    }
    return count == 1 ? found : NULL;
}

static void check_whole_pills(int columns)
{
    static struct script_tables tables;
    struct script_hud_view view;
    const struct cached_texture *sheet;
    const struct fake_draw *draw;
    int id;

    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_files_add_rgba_texture("assets/textures/hud_pills.gtex", 88u * (unsigned int)columns, 320);
    texture_cache_init("assets/textures", TEXTURE_CACHE_DEFAULT_BUDGET_BYTES);
    texture_cache_use_sharp_art(1);
    sheet = texture_cache_load_now("hud_pills");
    CHECK(sheet->state == CACHED_TEXTURE_READY);
    memset(&tables, 0, sizeof(tables));
    script_ui_view_start(&tables);
    scene_stage_hide_card();
    scene_stage_set_fade(0.0f);
    for (id = 0; id < SCRIPT_PILL_COUNT; id++) {
        memset(&view, 0, sizeof(view));
        show_pill(&view, (enum script_pill_id)id, PILL_FULLY_SHOWN, id % 2);
        view.pills[id].is_missiles = id / 2 % 2;
        script_ui_view_hud_changed(&view);
        CHECK(pill_draws_now() > 0);
        draw = the_only_draw_from(sheet->texture);
        CHECK(draw != NULL);
        if (draw != NULL) {
            CHECK(draw->texture_area.y == (float)id / (float)SCRIPT_PILL_COUNT);
            CHECK(draw->texture_area.x == (float)(id % columns) / (float)columns);
            CHECK(draw->texture_area.width == 1.0f / (float)columns);
            CHECK(draw->screen_area.x >= 0.0f);
            CHECK(draw->screen_area.x + draw->screen_area.width <= 960.0f);
            CHECK(draw->screen_area.y >= 0.0f);
            CHECK(draw->screen_area.y + draw->screen_area.height <= 544.0f + 4.0f);
        }
    }
    fake_files_reset();
    fake_reader_reset();
    texture_cache_init("assets/textures", TEXTURE_CACHE_DEFAULT_BUDGET_BYTES);
    texture_cache_use_sharp_art(1);
    memset(&view, 0, sizeof(view));
    show_pill(&view, SCRIPT_PILL_GHOST, PILL_FULLY_SHOWN, 0);
    script_ui_view_hud_changed(&view);
    CHECK_INT(pill_draws_now(), 0);
    texture_cache_use_sharp_art(0);
    memset(&view, 0, sizeof(view));
    script_ui_view_hud_changed(&view);
}

static void test_a_sharp_set_draws_the_rewind_button_whole_with_its_words(void)
{
    static struct script_tables tables;
    struct script_hud_view view;
    const struct cached_texture *sheet;
    const struct fake_draw *draw;

    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_files_add_rgba_texture("assets/textures/rewind_button.gtex", 8, 8);
    texture_cache_init("assets/textures", TEXTURE_CACHE_DEFAULT_BUDGET_BYTES);
    texture_cache_use_sharp_art(1);
    sheet = texture_cache_load_now("rewind_button");
    CHECK(sheet->state == CACHED_TEXTURE_READY);
    memset(&tables, 0, sizeof(tables));
    script_ui_view_start(&tables);
    scene_stage_hide_card();
    scene_stage_set_fade(0.0f);
    memset(&view, 0, sizeof(view));
    view.rewind_select_ticks = SCRIPT_REWIND_SLIDE_TICKS;
    script_ui_view_hud_changed(&view);
    CHECK(pill_draws_now() > 0);
    draw = the_only_draw_from(sheet->texture);
    CHECK(draw != NULL);
    if (draw != NULL) {
        CHECK(draw->texture_area.y == 0.0f);
        CHECK(draw->texture_area.height == 0.5f);
        CHECK(draw->screen_area.x + draw->screen_area.width / 2.0f == 480.0f);
    }
    texture_cache_use_sharp_art(0);
    memset(&view, 0, sizeof(view));
    script_ui_view_hud_changed(&view);
}

static void test_a_clip_flash_covers_the_scene_but_not_the_buttons_or_the_side_label(void)
{
    static const char flash_clip[] = "clip FLASH 4\nelement rect - 1 1 1\ntrack x 0 480\ntrack y 0 272\ntrack w 0 960\ntrack h 0 544\ntrack alpha 0 1\nelement rect - 1 0 0\ntrack x 0 480\ntrack y 0 272\ntrack w 0 100\ntrack h 0 100\ntrack alpha 0 1\n";
    static struct script_tables tables;
    struct script_hud_view view;
    int index;

    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_files_add_rgba_texture("assets/textures/side_label.gtex", 8, 8);
    texture_cache_init("assets/textures", TEXTURE_CACHE_DEFAULT_BUDGET_BYTES);
    CHECK(texture_cache_load_now("side_label")->state == CACHED_TEXTURE_READY);
    memset(&tables, 0, sizeof(tables));
    CHECK(ui_clips_read(&tables.ui_clips, flash_clip, sizeof(flash_clip) - 1));
    script_ui_view_start(&tables);
    memset(&view, 0, sizeof(view));
    view.side_is_on = 1;
    view.world_is_running = 1;
    script_ui_view_hud_changed(&view);
    script_ui_view_clip_started("FLASH", 0, 0);
    fake_renderer_clear_draws();
    CHECK(script_ui_view_draw_clip_backdrops());
    script_ui_view_draw_under_talk();
    CHECK(fake_renderer_draw_count() > 1);
    CHECK(fake_renderer_draw(0)->is_filled_rect);
    CHECK(fake_renderer_draw(0)->screen_area.width == 960.0f);
    for (index = 1; index < fake_renderer_draw_count(); index++) {
        CHECK(!fake_renderer_draw(index)->is_filled_rect);
    }
    fake_renderer_clear_draws();
    script_ui_view_draw();
    CHECK_INT(fake_renderer_draw_count(), 1);
    CHECK(fake_renderer_draw(0)->screen_area.width == 100.0f);
    script_ui_view_stop_clips();
}

//* native func_0202d06c draws the frame a movie is on, then counts the tick
static void test_a_clip_draws_each_of_its_frames_once_from_the_first(void)
{
    static const char clip[] = "clip STEPS 3\nelement rect - 1 1 1\ntrack x 0 480\ntrack y 0 272\ntrack w 0 10 1 20 2 30\ntrack h 0 100\n";
    static const float widths[] = { 10.0f, 20.0f, 30.0f };
    static struct script_tables tables;
    struct script_hud_view view;
    int tick;

    memset(&tables, 0, sizeof(tables));
    CHECK(ui_clips_read(&tables.ui_clips, clip, sizeof(clip) - 1));
    script_ui_view_start(&tables);
    memset(&view, 0, sizeof(view));
    script_ui_view_hud_changed(&view);
    script_ui_view_clip_started("STEPS", 0, 0);
    for (tick = 0; tick < 3; tick++) {
        script_ui_view_advance();
        fake_renderer_clear_draws();
        script_ui_view_draw();
        CHECK_INT(fake_renderer_draw_count(), 1);
        CHECK(fake_renderer_draw(0)->screen_area.width == widths[tick]);
    }
    script_ui_view_advance();
    fake_renderer_clear_draws();
    script_ui_view_draw();
    CHECK_INT(fake_renderer_draw_count(), 0);
}

static void test_a_banner_s_hourglass_plays_its_own_movie_until_the_sand_settles(void)
{
    static const char text[] = "clip GLASS 100\nelement rect - 1 1 1\ntrack x 0 480\ntrack y 0 272\ntrack w 0 1 99 100\ntrack h 0 100\ntrack alpha 0 0.5\nclip KOSHIN 20\nelement fate_meter GLASS 1 1 1\ntrack window 0 2\n";
    static struct script_tables tables;
    struct script_hud_view view;
    int age;

    memset(&tables, 0, sizeof(tables));
    CHECK(ui_clips_read(&tables.ui_clips, text, sizeof(text) - 1));
    script_ui_view_start(&tables);
    memset(&view, 0, sizeof(view));
    script_ui_view_hud_changed(&view);
    script_ui_view_clip_started("KOSHIN", 2, 3);
    for (age = 0; age < 180; age++) {
        struct fate_meter_look look;

        script_ui_view_advance();
        fake_renderer_clear_draws();
        script_ui_view_draw();
        look = fate_meter_look_at(2, 3, age - 2);
        CHECK_INT(fake_renderer_draw_count(), age > 2 && age < 177);
        if (fake_renderer_draw_count() == 1) {
            CHECK(fabsf(fake_renderer_draw(0)->screen_area.width - (float)(look.movie_frame + 1)) < 0.01f);
            CHECK(fabsf(fake_renderer_draw(0)->color.alpha - look.alpha * 0.5f) < 0.001f);
        }
    }
}

static float narration_arrow_y(void)
{
    fake_renderer_clear_draws();
    script_ui_view_draw();
    CHECK_INT(fake_renderer_draw_count(), 1);
    return fake_renderer_draw(0)->screen_area.y;
}

static void test_the_narration_arrow_starts_its_bob_at_the_top(void)
{
    struct script_hud_view view;
    float top;

    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_files_add_rgba_texture("assets/textures/narration_arrow.gtex", 8, 8);
    texture_cache_init("assets/textures", TEXTURE_CACHE_DEFAULT_BUDGET_BYTES);
    CHECK(texture_cache_load_now("narration_arrow")->state == CACHED_TEXTURE_READY);
    memset(&view, 0, sizeof(view));
    script_ui_view_hud_changed(&view);
    script_ui_view_draw();
    view.narration_arrow_is_on = 1;
    script_ui_view_hud_changed(&view);
    top = narration_arrow_y();
    script_ui_view_advance();
    CHECK(narration_arrow_y() == top);
    script_ui_view_advance();
    CHECK(narration_arrow_y() > top);
    view.narration_arrow_is_on = 0;
    script_ui_view_hud_changed(&view);
}

static int card_part_is_drawn(const char *name)
{
    const struct cached_texture *texture;

    texture = texture_cache_use_or_start_loading(name);
    return texture != NULL && texture->state == CACHED_TEXTURE_READY && the_only_draw_from(texture->texture) != NULL;
}

static void draw_a_card_at(int place, int clock)
{
    script_ui_view_stop_clips();
    script_ui_view_set_death_card_line(place, clock);
    script_ui_view_clip_started("CARD", 0, 0);
    fake_renderer_clear_draws();
    script_ui_view_draw();
}

static void test_the_death_card_names_its_own_time_and_place(void)
{
    static const char card_clip[] = "clip CARD 4\nelement card_part hour_tens 1 1 1\ntrack w 0 40\ntrack h 0 48\nelement card_part hour_units 1 1 1\ntrack w 0 40\ntrack h 0 48\nelement card_part meridiem 1 1 1\ntrack w 0 80\ntrack h 0 48\nelement card_part place 1 1 1\ntrack w 0 480\ntrack h 0 48\n";
    static const char *const textures[] = { "card_digit_0", "card_digit_1", "card_digit_2", "card_digit_7", "card_am", "card_pm", "card_place_0", "card_place_9" };
    static struct script_tables tables;
    char path[64];
    size_t index;

    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    texture_cache_init("assets/textures", TEXTURE_CACHE_DEFAULT_BUDGET_BYTES);
    for (index = 0; index < sizeof(textures) / sizeof(textures[0]); index++) {
        snprintf(path, sizeof(path), "assets/textures/%s.gtex", textures[index]);
        fake_files_add_rgba_texture(path, 8, 8);
        CHECK(texture_cache_load_now(textures[index])->state == CACHED_TEXTURE_READY);
    }
    memset(&tables, 0, sizeof(tables));
    CHECK(ui_clips_read(&tables.ui_clips, card_clip, sizeof(card_clip) - 1));
    script_ui_view_start(&tables);
    draw_a_card_at(1, 1901);
    CHECK_INT(fake_renderer_draw_count(), 3);
    CHECK(card_part_is_drawn("card_digit_7"));
    CHECK(card_part_is_drawn("card_pm"));
    CHECK(card_part_is_drawn("card_place_0"));
    draw_a_card_at(5, 9);
    CHECK_INT(fake_renderer_draw_count(), 4);
    CHECK(card_part_is_drawn("card_digit_1"));
    CHECK(card_part_is_drawn("card_digit_2"));
    CHECK(card_part_is_drawn("card_am"));
    CHECK(card_part_is_drawn("card_place_9"));
    script_ui_view_stop_clips();
}

static void test_the_card_s_hands_point_at_its_time_and_stay_there(void)
{
    static const char card_clip[] = "clip CARD 60\nelement card_hand card_hand_hour 1 1 1\ntrack x 0 480\ntrack y 0 272\ntrack w 0 20\ntrack h 0 100\ntrack window 0 200 9 40\nelement card_hand card_hand_minute 1 1 1\ntrack x 0 480\ntrack y 0 272\ntrack w 0 20\ntrack h 0 100\ntrack window 0 200 9 40\n";
    static const struct {
        int clock;
        float hour_turn;
        float minute_turn;
    } times[] = { { 1901, 210.5f, 6.0f }, { 701, 210.5f, 6.0f }, { 1230, 15.0f, 180.0f }, { 0, 0.0f, 0.0f }, { 1545, 112.5f, 270.0f } };
    static struct script_tables tables;
    size_t index;
    int age;
    int hand;

    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    texture_cache_init("assets/textures", TEXTURE_CACHE_DEFAULT_BUDGET_BYTES);
    fake_files_add_rgba_texture("assets/textures/card_hand_hour.gtex", 8, 8);
    fake_files_add_rgba_texture("assets/textures/card_hand_minute.gtex", 8, 8);
    CHECK(texture_cache_load_now("card_hand_hour")->state == CACHED_TEXTURE_READY);
    CHECK(texture_cache_load_now("card_hand_minute")->state == CACHED_TEXTURE_READY);
    memset(&tables, 0, sizeof(tables));
    CHECK(ui_clips_read(&tables.ui_clips, card_clip, sizeof(card_clip) - 1));
    script_ui_view_start(&tables);
    for (index = 0; index < sizeof(times) / sizeof(times[0]); index++) {
        draw_a_card_at(1, times[index].clock);
        for (age = 0; age < 30; age++) {
            script_ui_view_advance();
            fake_renderer_clear_draws();
            script_ui_view_draw();
            CHECK_INT(fake_renderer_draw_count(), 2);
            for (hand = 0; hand < 2; hand++) {
                const struct renderer_rect *area;
                float reach;
                float turn;

                area = &fake_renderer_draw(hand)->screen_area;
                reach = age < 9 ? 200.0f - 160.0f * (float)age / 9.0f : 40.0f;
                turn = (hand == 0 ? times[index].hour_turn : times[index].minute_turn) * 0.017453293f;
                CHECK(fabsf(area->x + area->width / 2.0f - (480.0f + reach * sinf(turn))) < 0.1f);
                CHECK(fabsf(area->y + area->height / 2.0f - (272.0f - reach * cosf(turn))) < 0.1f);
                CHECK(fabsf(area->width - 20.0f * cosf(turn)) < 0.1f);
            }
        }
    }
    script_ui_view_stop_clips();
}

static void test_a_talk_balloon_sits_on_its_anchor_and_takes_taps_there(void)
{
    struct script_hud_view view;
    float x;
    float y;

    script_ui_view_start(NULL);
    memset(&view, 0, sizeof(view));
    view.tap_balloons_are_live = 1;
    script_ui_view_hud_changed(&view);
    scene_view_world_to_screen(scene_stage_view(), 100.0f, 80.0f, &x, &y);
    script_ui_view_tap_balloon_opened(0, SCRIPT_BALLOON_KIND_TAP_DOTS, 100.0f, 80.0f);
    CHECK_INT(script_ui_view_tap_balloon_kind_at(x, y - 20.0f), SCRIPT_BALLOON_KIND_TAP_DOTS);
    view.phone_book_is_up = 1;
    script_ui_view_hud_changed(&view);
    CHECK_INT(script_ui_view_tap_balloon_kind_at(x, y - 20.0f), 0);
    view.phone_book_is_up = 0;
    script_ui_view_hud_changed(&view);
    CHECK_INT(script_ui_view_tap_balloon_kind_at(x, y - 20.0f), SCRIPT_BALLOON_KIND_TAP_DOTS);
    CHECK_INT(script_ui_view_tap_balloon_kind_at(x, y - 80.0f), 0);
    CHECK_INT(script_ui_view_tap_balloon_kind_at(x + 65.0f, y - 20.0f), 0);
    script_ui_view_tap_balloon_moved(0, 200.0f, 80.0f);
    CHECK_INT(script_ui_view_tap_balloon_kind_at(x, y - 20.0f), 0);
    script_ui_view_tap_balloon_closed(0);
}

static int tap_balloon_draws(int kind, int with_glyphs)
{
    static struct script_tables tables;
    struct script_hud_view view;
    int tick;

    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_files_add_rgba_texture("assets/textures/ui_tap_balloon.gtex", 8, 8);
    texture_cache_init("assets/textures", TEXTURE_CACHE_DEFAULT_BUDGET_BYTES);
    CHECK(texture_cache_load_now("ui_tap_balloon")->state == CACHED_TEXTURE_READY);
    if (with_glyphs) {
        fake_files_add_rgba_texture("assets/textures/hud_sheet.gtex", 8, 8);
        CHECK(texture_cache_load_now("hud_sheet")->state == CACHED_TEXTURE_READY);
    }
    memset(&tables, 0, sizeof(tables));
    script_ui_view_start(&tables);
    scene_stage_hide_card();
    scene_stage_set_fade(0.0f);
    memset(&view, 0, sizeof(view));
    view.tap_balloons_are_live = 1;
    view.world_is_running = 1;
    script_ui_view_hud_changed(&view);
    script_ui_view_tap_balloon_opened(0, kind, 100.0f, 80.0f);
    for (tick = 0; tick < TICKS_FOR_A_BALLOON_TO_OPEN; tick++) {
        script_ui_view_advance();
    }
    return pill_draws_now();
}

static void test_tap_balloons_draw_in_a_set_with_no_button_glyphs(void)
{
    static const int kinds[] = { SCRIPT_BALLOON_KIND_TAP_DOTS, SCRIPT_BALLOON_KIND_TAP_MARKS, SCRIPT_BALLOON_KIND_TAP_HINT };
    unsigned int index;

    for (index = 0; index < sizeof(kinds) / sizeof(kinds[0]); index++) {
        CHECK_INT(tap_balloon_draws(kinds[index], 0), 1);
    }
    CHECK_INT(tap_balloon_draws(SCRIPT_BALLOON_KIND_TAP_DOTS, 1), 5);
    CHECK_INT(tap_balloon_draws(SCRIPT_BALLOON_KIND_TAP_HINT, 1), 3);
    CHECK_INT(tap_balloon_draws(SCRIPT_BALLOON_KIND_TAP_MARKS, 1), 6);
}

static void show_a_tap_balloon(int has_native_art, int kind, enum script_tap_balloon_entry entry, int was_heard)
{
    static struct script_tables tables;
    struct script_tap_balloon_look look;
    struct script_hud_view view;

    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_files_add_rgba_texture("assets/textures/ui_tap_balloon.gtex", 8, 8);
    fake_files_add_rgba_texture("assets/textures/ds_tap_balloons.gtex", 8, 8);
    fake_files_add_rgba_texture("assets/textures/ui_mark.gtex", 8, 8);
    texture_cache_init("assets/textures", TEXTURE_CACHE_DEFAULT_BUDGET_BYTES);
    texture_cache_use_sharp_art(1);
    CHECK(texture_cache_load_now("ui_tap_balloon")->state == CACHED_TEXTURE_READY);
    CHECK(texture_cache_load_now("ui_mark")->state == CACHED_TEXTURE_READY);
    if (has_native_art) {
        CHECK(texture_cache_load_now("ds_tap_balloons")->state == CACHED_TEXTURE_READY);
    } else {
        fake_reader_hold_reads(1);
    }
    memset(&tables, 0, sizeof(tables));
    script_ui_view_start(&tables);
    scene_stage_hide_card();
    scene_stage_set_fade(0.0f);
    memset(&view, 0, sizeof(view));
    view.tap_balloons_are_live = 1;
    view.world_is_running = 1;
    script_ui_view_hud_changed(&view);
    script_ui_view_tap_balloon_opened(0, kind, 100.0f, 80.0f);
    memset(&look, 0, sizeof(look));
    look.entry = entry;
    look.was_heard = was_heard;
    look.core_x = 100.0f;
    look.core_y = 80.0f;
    script_ui_view_tap_balloon_look(0, &look);
}

static const struct fake_draw *last_draw_after(int ticks)
{
    int tick;

    for (tick = 0; tick < ticks; tick++) {
        script_ui_view_advance();
    }
    return pill_draws_now() == 0 ? NULL : fake_renderer_draw(fake_renderer_draw_count() - 1);
}

static void check_the_picture(const struct fake_draw *draw, int column, int row, int rows)
{
    CHECK(draw != NULL);
    if (draw == NULL) {
        return;
    }
    CHECK_INT((int)(draw->texture_area.x * 4.0f + 0.5f), column);
    CHECK_INT((int)(draw->texture_area.y * 384.0f + 0.5f), row);
    CHECK_INT((int)(draw->texture_area.height * 384.0f + 0.5f), rows);
}

static void test_the_ds_set_shows_native_s_own_tap_balloons(void)
{
    struct script_tap_balloon_look hidden;
    const struct fake_draw *draw;
    float x;
    float y;

    show_a_tap_balloon(1, SCRIPT_BALLOON_KIND_TAP_MARKS, SCRIPT_TAP_BALLOON_OPENS, 0);
    check_the_picture(last_draw_after(1), 0, 0x00, 0x20);
    check_the_picture(last_draw_after(5), 0, 0x20, 0x20);
    draw = last_draw_after(15);
    check_the_picture(draw, 0, 0x88, 0x28);
    CHECK(fabsf(draw->screen_area.x + draw->screen_area.width / 2.0f - 480.0f) < 0.01f);
    CHECK(fabsf(draw->screen_area.y + draw->screen_area.height / 2.0f - 52.5f) < 0.01f);
    CHECK(fabsf(draw->screen_area.width - 180.0f) < 0.01f);
    script_ui_view_tap_balloon_closed(0);
    check_the_picture(last_draw_after(1), 0, 0xb0, 0x20);
    CHECK(last_draw_after(20) == NULL);
    show_a_tap_balloon(1, SCRIPT_BALLOON_KIND_TAP_MARKS, SCRIPT_TAP_BALLOON_OPENS, 1);
    check_the_picture(last_draw_after(1), 1, 0x00, 0x20);
    show_a_tap_balloon(1, SCRIPT_BALLOON_KIND_TAP_DOTS, SCRIPT_TAP_BALLOON_OPENS, 0);
    draw = last_draw_after(1);
    check_the_picture(draw, 2, 0x40, 0x40);
    scene_view_world_to_screen(scene_stage_view(), 100.0f, 80.0f, &x, &y);
    CHECK(fabsf(draw->screen_area.y + draw->screen_area.height / 2.0f - y) < 0.01f);
    show_a_tap_balloon(1, SCRIPT_BALLOON_KIND_TAP_DOTS, SCRIPT_TAP_BALLOON_COMES_BACK, 1);
    check_the_picture(last_draw_after(1), 3, 0xc0, 0x40);
    memset(&hidden, 0, sizeof(hidden));
    hidden.entry = SCRIPT_TAP_BALLOON_HIDDEN;
    script_ui_view_tap_balloon_look(0, &hidden);
    CHECK(last_draw_after(1) == NULL);
}

static void dim_the_balloon(int is_out_of_reach)
{
    struct script_tap_balloon_look look;

    memset(&look, 0, sizeof(look));
    look.entry = SCRIPT_TAP_BALLOON_OPENS;
    look.is_out_of_reach = is_out_of_reach;
    script_ui_view_tap_balloon_look(0, &look);
}

static void check_the_grey(const struct fake_draw *draw, float brightness)
{
    CHECK(draw != NULL && fabsf(draw->color.red - brightness) < 0.001f && fabsf(draw->color.green - brightness) < 0.001f && fabsf(draw->color.blue - brightness) < 0.001f && draw->color.alpha == 1.0f);
}

static void test_a_balloon_out_of_reach_turns_grey_and_keeps_its_age(void)
{
    int has_native_art;

    for (has_native_art = 0; has_native_art <= 1; has_native_art++) {
        show_a_tap_balloon(has_native_art, SCRIPT_BALLOON_KIND_TAP_DOTS, SCRIPT_TAP_BALLOON_OPENS, 0);
        check_the_grey(last_draw_after(20), 1.0f);
        dim_the_balloon(1);
        check_the_grey(last_draw_after(1), 16.0f / 31.0f);
        if (has_native_art) {
            check_the_picture(last_draw_after(1), 2, 0xc0, 0x40);
        }
        dim_the_balloon(0);
        check_the_grey(last_draw_after(1), 1.0f);
        fake_reader_hold_reads(0);
    }
}

static void test_a_balloon_counts_as_seen_while_any_of_it_shows(void)
{
    float left;
    float top;
    float x;
    float y;

    show_a_tap_balloon(1, SCRIPT_BALLOON_KIND_TAP_DOTS, SCRIPT_TAP_BALLOON_OPENS, 0);
    scene_view_screen_to_world(scene_stage_view(), 0.0f, 0.0f, &left, &top);
    scene_view_screen_to_world(scene_stage_view(), 960.0f, 544.0f, &x, &y);
    CHECK(script_ui_view_tap_balloon_can_be_seen((left + x) / 2.0f, (top + y) / 2.0f));
    CHECK(script_ui_view_tap_balloon_can_be_seen(left - 31.0f, top));
    CHECK(!script_ui_view_tap_balloon_can_be_seen(left - 33.0f, top));
    CHECK(script_ui_view_tap_balloon_can_be_seen(x + 31.0f, top));
    CHECK(!script_ui_view_tap_balloon_can_be_seen(x + 33.0f, top));
    CHECK(script_ui_view_tap_balloon_can_be_seen(left, top - 31.0f));
    CHECK(!script_ui_view_tap_balloon_can_be_seen(left, top - 33.0f));
    CHECK(script_ui_view_tap_balloon_can_be_seen(left, y + 31.0f));
    CHECK(!script_ui_view_tap_balloon_can_be_seen(left, y + 33.0f));
}

static void test_a_set_without_native_s_tap_balloons_keeps_the_plain_one(void)
{
    const struct fake_draw *draw;

    show_a_tap_balloon(0, SCRIPT_BALLOON_KIND_TAP_MARKS, SCRIPT_TAP_BALLOON_OPENS, 0);
    draw = last_draw_after(30);
    CHECK_INT(fake_renderer_draw_count(), 1);
    CHECK(draw != NULL && draw->texture_area.width > 0.4f && draw->texture_area.width < 0.5f);
    fake_reader_hold_reads(0);
}

static void test_a_soul_balloon_flies_from_its_start_to_the_top(void)
{
    const struct fake_draw *draw;
    float x;
    float y;
    float first_y;

    show_a_tap_balloon(1, SCRIPT_BALLOON_KIND_TAP_MARKS, SCRIPT_TAP_BALLOON_FLIES_FROM_THE_CORE, 0);
    scene_view_world_to_screen(scene_stage_view(), 100.0f, 80.0f, &x, &y);
    draw = last_draw_after(1);
    CHECK_INT(fake_renderer_draw_count(), 3);
    check_the_picture(draw, 0, 0x110, 0x20);
    first_y = draw->screen_area.y + draw->screen_area.height / 2.0f;
    CHECK(fabsf(first_y - y) < fabsf(y - 52.5f) / 40.0f);
    CHECK_INT(script_ui_view_tap_balloon_kind_at(480.0f, 52.5f), 0);
    draw = last_draw_after(24);
    CHECK(fabsf(draw->screen_area.y + draw->screen_area.height / 2.0f - (y + 52.5f) / 2.0f) < 1.0f);
    draw = last_draw_after(25);
    CHECK_INT(fake_renderer_draw_count(), 1);
    check_the_picture(draw, 0, 0x00, 0x20);
    CHECK_INT(script_ui_view_tap_balloon_kind_at(480.0f, 52.5f), SCRIPT_BALLOON_KIND_TAP_MARKS);
    show_a_tap_balloon(1, SCRIPT_BALLOON_KIND_TAP_MARKS, SCRIPT_TAP_BALLOON_FLIES_FROM_THE_PILL, 0);
    draw = last_draw_after(1);
    CHECK(draw->screen_area.x > 700.0f && draw->screen_area.y > 450.0f);
    texture_cache_use_sharp_art(0);
}

//* the glass, then the stream, then the sand, as func_02041220 stacks them
static void check_ds_hourglass(const struct script_hud_view *view, const float *cells, int cell_count)
{
    int index;

    script_ui_view_hud_changed(view);
    fake_renderer_clear_draws();
    script_ui_view_draw_under_talk();
    CHECK_INT(fake_renderer_draw_count(), cell_count);
    for (index = 0; index < cell_count && index < fake_renderer_draw_count(); index++) {
        CHECK(fabsf(fake_renderer_draw(index)->texture_area.x * 896.0f - cells[index]) < 0.01f);
    }
}

static void test_the_ds_set_stacks_the_cartridge_s_hourglass(void)
{
    static const float full[] = { 0.0f, 0.0f, 336.0f };
    static const float next_stream_frame[] = { 0.0f, 16.0f, 336.0f };
    static const float empty[] = { 0.0f, 56.0f };
    static const char clip[] = "clip KOSHIN 100\nelement hourglass ds_hourglass 1 1 1\ntrack x 0 480\ntrack y 0 272\ntrack w 0 0.5\ntrack window 0 0.5\n";
    static struct script_tables tables;
    struct script_hud_view view;
    int tick;

    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_files_add_rgba_texture("assets/textures/ds_hourglass.gtex", 8, 8);
    texture_cache_init("assets/textures", TEXTURE_CACHE_DEFAULT_BUDGET_BYTES);
    texture_cache_use_sharp_art(1);
    CHECK(texture_cache_load_now("ds_hourglass")->state == CACHED_TEXTURE_READY);
    memset(&tables, 0, sizeof(tables));
    CHECK(ui_clips_read(&tables.ui_clips, clip, (unsigned int)strlen(clip)));
    script_ui_view_start(&tables);
    memset(&view, 0, sizeof(view));
    view.side_is_on = 1;
    view.side_hourglass_is_out = 1;
    view.world_is_running = 1;
    view.fate_level = 5;
    scene_stage_hide_card();
    scene_stage_set_fade(0.0f);
    scene_effects_reset(scene_stage_effects());
    check_ds_hourglass(&view, full, 3);
    for (tick = 0; tick < 4; tick++) {
        script_ui_view_advance();
    }
    check_ds_hourglass(&view, next_stream_frame, 3);
    CHECK(fabsf(fake_renderer_draw(0)->screen_area.x + fake_renderer_draw(0)->screen_area.width / 2.0f - 900.0f) < 0.01f);
    view.world_is_running = 0;
    script_ui_view_hud_changed(&view);
    for (tick = 0; tick < 6; tick++) {
        script_ui_view_advance();
    }
    check_ds_hourglass(&view, next_stream_frame, 3);
    view.fate_level = 0;
    check_ds_hourglass(&view, empty, 2);
    memset(&view, 0, sizeof(view));
    script_ui_view_hud_changed(&view);
    script_ui_view_clip_started("KOSHIN", 3, 2);
    fake_renderer_clear_draws();
    script_ui_view_draw();
    CHECK_INT(fake_renderer_draw_count(), 1);
    CHECK(fabsf(fake_renderer_draw(0)->texture_area.x * 896.0f - 448.0f) < 0.01f);
    CHECK(fabsf(fake_renderer_draw(0)->screen_area.height - 540.0f) < 0.01f);
    script_ui_view_stop_clips();
    script_ui_view_clip_started("KOSHIN", 4, 3);
    fake_renderer_clear_draws();
    script_ui_view_draw();
    CHECK(fabsf(fake_renderer_draw(0)->texture_area.x * 896.0f - 616.0f) < 0.01f);
    script_ui_view_stop_clips();
    texture_cache_use_sharp_art(0);
}

int main(void)
{
    test_the_ds_set_stacks_the_cartridge_s_hourglass();
    test_a_clip_flash_covers_the_scene_but_not_the_buttons_or_the_side_label();
    test_a_clip_draws_each_of_its_frames_once_from_the_first();
    test_a_banner_s_hourglass_plays_its_own_movie_until_the_sand_settles();
    test_the_narration_arrow_starts_its_bob_at_the_top();
    test_a_shown_pill_answers_a_tap_inside_it();
    test_the_side_label_and_hourglass_draw_under_the_talk();
    test_a_sliding_or_pressed_pill_does_not_answer();
    test_pills_stay_quiet_during_a_movie();
    test_phone_rows_load_while_the_book_is_hidden();
    test_phone_rows_are_ready_across_both_ends();
    test_the_new_number_notice_follows_each_set();
    test_the_phone_rows_leave_the_screen_in_a_set_without_the_wheel();
    test_the_ds_phone_wheel_sits_where_the_ds_has_it();
    test_pills_hide_under_a_card_or_a_full_fade();
    test_start_presses_the_start_button_down_and_it_rises_again();
    test_every_pill_has_a_place_and_draws();
    test_the_rewind_button_answers_only_while_it_is_up();
    test_the_start_button_shows_top_right_with_the_ui_and_steps_aside_for_the_hourglass();
    test_every_open_choice_panel_draws_its_button_icon_and_caption_over_the_swirl();
    test_choice_panels_are_orange_in_both_sets();
    test_choice_panels_still_draw_without_their_button_art();
    test_a_caption_sits_at_the_same_height_in_its_panel_whatever_the_font();
    test_the_ds_set_never_asks_for_the_remastered_pill_art();
    check_whole_pills(2);
    check_whole_pills(4);
    test_a_sharp_set_draws_the_rewind_button_whole_with_its_words();
    test_the_death_card_names_its_own_time_and_place();
    test_the_card_s_hands_point_at_its_time_and_stay_there();
    test_a_talk_balloon_sits_on_its_anchor_and_takes_taps_there();
    test_tap_balloons_draw_in_a_set_with_no_button_glyphs();
    test_the_ds_set_shows_native_s_own_tap_balloons();
    test_a_balloon_out_of_reach_turns_grey_and_keeps_its_age();
    test_a_balloon_counts_as_seen_while_any_of_it_shows();
    test_a_set_without_native_s_tap_balloons_keeps_the_plain_one();
    test_a_soul_balloon_flies_from_its_start_to_the_top();
    return test_finish("unit/script_ui_view");
}
