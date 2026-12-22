#include <string.h>
#include "fake_platform.h"
#include "fake_reader.h"
#include "fake_renderer.h"
#include "fake_texture_files.h"
#include "scene_stage.h"
#include "scene_view.h"
#include "script_classes.h"
#include "script_machine.h"
#include "script_tables.h"
#include "script_ui_view.h"
#include "script_view.h"
#include "test_support.h"
#include "texture_cache.h"

#define GMK_COMMON_CLASS 0x789c5740u
#define COT_UNFOLD 463
#define COT_FOLD 464
#define COT_SPENT 465
#define NAME_WIDTH 160.0f
#define ACTION_WIDTH 90.0f
#define FOLD_WIDTH 70.0f
#define SHOWN_AGE 60
#define ARRIVAL_AGE 30
#define CYCLE_TICKS 260
#define CYCLES 3

#define PHONE_SPLIT_EFFECT 48
#define COVER_KINDS 4
#define HOLD_KINDS 3
#define TUTORIAL_WITH_CONTROL 1

static struct script_machine machine;
static struct script_tables tables;
static int mark_is_shown;
static int mark_info;
static int mark_age;

static void on_mark(int is_shown, int core_info, int age_ticks, float x, float y)
{
    (void)x;
    (void)y;
    mark_is_shown = is_shown;
    mark_info = core_info;
    mark_age = age_ticks;
}

static int ds_art;

static int ds_art_is_on(void) { return ds_art; }

static const struct script_outputs outputs = { .soul_mark_changed = on_mark, .ds_art_is_on = ds_art_is_on };

static void set_up_a_core_in_the_ghost_view(unsigned int class_id)
{
    script_machine_init(&machine, &outputs, SCRIPT_TIMING_REMASTER, NULL);
    machine.object_count = 1;
    machine.objects[0].name = "any_object";
    machine.objects[0].actor.exists = 1;
    machine.objects[0].actor.is_visible = 1;
    machine.objects[0].actor.has_core = 1;
    machine.objects[0].actor.class_id = class_id;
    machine.objects[0].actor.core_infos[0] = COT_UNFOLD;
    machine.objects[0].actor.core_infos[1] = COT_SPENT;
    machine.soul.is_on = 1;
    script_soul_set_first_core(&machine, 0, 0);
    machine.soul.mark_age_ticks = ARRIVAL_AGE;
}

static void test_the_label_follows_the_core_state_and_slot(void)
{
    set_up_a_core_in_the_ghost_view(GMK_COMMON_CLASS);
    script_soul_step_before_tasks(&machine);
    CHECK_INT(mark_is_shown, 1);
    CHECK_INT(mark_info, COT_UNFOLD);
    machine.objects[0].actor.core_infos[0] = COT_FOLD;
    script_soul_step_before_tasks(&machine);
    CHECK_INT(mark_info, COT_FOLD);
    script_soul_set_first_core(&machine, 0, 1);
    script_soul_step_before_tasks(&machine);
    CHECK_INT(mark_info, COT_SPENT);
}

static void test_a_core_with_no_info_table_names_no_label(void)
{
    set_up_a_core_in_the_ghost_view(SCRIPT_CLASS_HUM_COMMON);
    script_soul_step_before_tasks(&machine);
    CHECK_INT(mark_is_shown, 1);
    CHECK_INT(mark_info, -1);
}

static void test_the_ghost_view_repeats_the_mark_under_a_talk_that_leaves_it_on(void)
{
    int tick;
    int first_age;
    int restarts;
    int last_age;

    set_up_a_core_in_the_ghost_view(GMK_COMMON_CLASS);
    machine.pause_bit = 1;
    machine.talk.phase = SCRIPT_TALK_WAITING;
    machine.talk.leaves_the_mark_on = 1;
    machine.soul.view_demo_is_on = 1;
    script_soul_step_before_tasks(&machine);
    first_age = mark_age;
    last_age = mark_age;
    restarts = 0;
    for (tick = 0; tick < CYCLE_TICKS * CYCLES; tick++) {
        script_soul_step_before_tasks(&machine);
        CHECK_INT(mark_is_shown, 1);
        if (mark_age < last_age) {
            restarts = restarts + 1;
        }
        last_age = mark_age;
    }
    CHECK_INT(restarts, CYCLES);
    CHECK_INT(mark_age, first_age);
}

static void hold_the_soul(int hold, int is_on)
{
    if (hold == 0) {
        machine.pause_bit = is_on;
        machine.talk.phase = is_on ? SCRIPT_TALK_WAITING : SCRIPT_TALK_CLOSED;
    } else if (hold == 1) {
        machine.soul.view_demo_is_on = is_on;
    } else {
        machine.soul.tutorial_holds_input = is_on;
    }
}

static void test_the_mark_waits_until_the_player_may_move_the_soul(void)
{
    int hold;
    int tick;

    for (hold = 0; hold < HOLD_KINDS; hold++) {
        set_up_a_core_in_the_ghost_view(GMK_COMMON_CLASS);
        machine.soul.mark_age_ticks = SHOWN_AGE;
        hold_the_soul(hold, 1);
        for (tick = 0; tick < CYCLE_TICKS * CYCLES; tick++) {
            script_soul_step_before_tasks(&machine);
            CHECK_INT(mark_is_shown, 0);
        }
        hold_the_soul(hold, 0);
        for (tick = 1; tick <= ARRIVAL_AGE; tick++) {
            script_soul_step_before_tasks(&machine);
            CHECK_INT(mark_is_shown, 1);
            CHECK_INT(mark_age, tick);
        }
    }
}

static void test_the_ds_set_keeps_the_words_up_while_a_script_holds_the_soul(void)
{
    int hold;
    int tick;

    ds_art = 1;
    for (hold = 0; hold < HOLD_KINDS; hold++) {
        set_up_a_core_in_the_ghost_view(GMK_COMMON_CLASS);
        machine.soul.mark_age_ticks = SHOWN_AGE;
        hold_the_soul(hold, 1);
        for (tick = 1; tick <= ARRIVAL_AGE; tick++) {
            script_soul_step_before_tasks(&machine);
            CHECK_INT(mark_is_shown, 1);
            CHECK_INT(mark_age, SHOWN_AGE + tick);
        }
        hold_the_soul(hold, 0);
    }
    ds_art = 0;
}

static void test_a_tutorial_page_that_gives_control_shows_the_mark(void)
{
    set_up_a_core_in_the_ghost_view(GMK_COMMON_CLASS);
    machine.pause_bit = 1;
    machine.talk.phase = SCRIPT_TALK_WAITING;
    machine.soul.tutorial_mode = TUTORIAL_WITH_CONTROL;
    script_soul_step_before_tasks(&machine);
    CHECK_INT(mark_is_shown, 1);
}

static void test_a_script_can_start_the_mark_while_it_holds_the_soul(void)
{
    set_up_a_core_in_the_ghost_view(GMK_COMMON_CLASS);
    machine.soul.view_demo_is_on = 1;
    script_soul_step_before_tasks(&machine);
    CHECK(!script_soul_mark_is_showing(&machine));
    machine.soul.view_demo_is_on = 0;
    CHECK(script_soul_mark_is_showing(&machine));
}

static int cycles_shown_in_the_living_world(int mode_byte)
{
    int tick;
    int cycles;

    set_up_a_core_in_the_ghost_view(GMK_COMMON_CLASS);
    machine.soul.is_on = 0;
    machine.mode_byte = mode_byte;
    script_soul_start_player_mark(&machine);
    cycles = 0;
    for (tick = 0; tick < CYCLE_TICKS * CYCLES; tick++) {
        script_soul_step_before_tasks(&machine);
        if (mark_is_shown && mark_age == SHOWN_AGE) {
            cycles = cycles + 1;
        }
    }
    return cycles;
}

static void test_the_living_world_repeats_the_mark_in_play_only(void)
{
    CHECK_INT(cycles_shown_in_the_living_world(SCRIPT_MODE_NORMAL), CYCLES);
    CHECK_INT(cycles_shown_in_the_living_world(SCRIPT_MODE_DEMO), 1);
    CHECK_INT(mark_is_shown, 0);
}

static void test_the_gap_between_cycles_counts_as_not_showing(void)
{
    set_up_a_core_in_the_ghost_view(GMK_COMMON_CLASS);
    machine.soul.mark_age_ticks = SHOWN_AGE;
    CHECK(script_soul_mark_is_showing(&machine));
    machine.soul.mark_age_ticks = CYCLE_TICKS;
    CHECK(!script_soul_mark_is_showing(&machine));
}

static int texture_drawn_this_wide(float width)
{
    int index;

    for (index = 0; index < fake_renderer_draw_count(); index++) {
        if (!fake_renderer_draw(index)->is_filled_rect && fake_renderer_draw(index)->screen_area.width == width) {
            return 1;
        }
    }
    return 0;
}

static void draw_with(int core_info, float x)
{
    script_view_mark_changed(1, core_info, SHOWN_AGE, x, 96.0f);
    fake_renderer_clear_draws();
    script_view_draw_on_world();
}

static void test_the_view_draws_the_row_of_the_core_state(void)
{
    static const char text[] = "label 463 core_cot 160 32 core_unfold 90 32\nlabel 464 core_cot 160 32 core_fold 70 32\nlabel 465 core_cot 160 32 - 0 0\n";
    int index;

    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_files_add_rgba_texture("assets/textures/core_cot.gtex", 8, 8);
    fake_files_add_rgba_texture("assets/textures/core_unfold.gtex", 8, 8);
    fake_files_add_rgba_texture("assets/textures/core_fold.gtex", 8, 8);
    texture_cache_init("assets/textures", TEXTURE_CACHE_DEFAULT_BUDGET_BYTES);
    CHECK(texture_cache_load_now("core_cot")->state == CACHED_TEXTURE_READY);
    CHECK(texture_cache_load_now("core_unfold")->state == CACHED_TEXTURE_READY);
    CHECK(texture_cache_load_now("core_fold")->state == CACHED_TEXTURE_READY);
    script_tables_clear(&tables);
    CHECK(script_tables_read_core_labels(&tables, text, sizeof(text) - 1));
    script_view_start(&tables);
    draw_with(COT_UNFOLD, 100.0f);
    CHECK(texture_drawn_this_wide(NAME_WIDTH));
    CHECK(texture_drawn_this_wide(ACTION_WIDTH));
    draw_with(COT_FOLD, 100.0f);
    CHECK(texture_drawn_this_wide(FOLD_WIDTH));
    CHECK(!texture_drawn_this_wide(ACTION_WIDTH));
    draw_with(COT_SPENT, 100.0f);
    CHECK(texture_drawn_this_wide(NAME_WIDTH));
    CHECK(!texture_drawn_this_wide(FOLD_WIDTH));
    draw_with(-1, 100.0f);
    CHECK(!texture_drawn_this_wide(NAME_WIDTH));
    for (index = -40; index <= 300; index += 20) {
        int draw;

        draw_with(COT_UNFOLD, (float)index);
        for (draw = 0; draw < fake_renderer_draw_count(); draw++) {
            if (fake_renderer_draw(draw)->screen_area.width == NAME_WIDTH) {
                CHECK(fake_renderer_draw(draw)->screen_area.x >= 0.0f);
                CHECK(fake_renderer_draw(draw)->screen_area.x + NAME_WIDTH <= 960.0f);
            }
        }
    }
}

static int the_ring_and_orb_are_drawn(int ghost_view_is_on, int ds_set_is_on)
{
    int count;
    int index;

    texture_cache_use_sharp_art(ds_set_is_on);
    script_view_soul_changed(ghost_view_is_on, 0);
    draw_with(-1, 100.0f);
    count = 0;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        if (fake_renderer_draw(index)->texture == texture_cache_load_now("ui_mark")->texture) {
            count++;
        }
    }
    script_view_soul_changed(0, 0);
    texture_cache_use_sharp_art(0);
    return count;
}

static void test_the_ds_set_shows_the_ring_and_orb_in_the_living_world_only(void)
{
    fake_files_add_rgba_texture("assets/textures/ui_mark.gtex", 8, 8);
    CHECK(texture_cache_load_now("ui_mark")->state == CACHED_TEXTURE_READY);
    CHECK_INT(the_ring_and_orb_are_drawn(0, 0), 2);
    CHECK_INT(the_ring_and_orb_are_drawn(1, 0), 2);
    CHECK_INT(the_ring_and_orb_are_drawn(0, 1), 2);
    CHECK_INT(the_ring_and_orb_are_drawn(1, 1), 0);
}

static void check_line(float x, float y, int age, int right, int vertical, int is_long)
{
    float screen_x;
    float screen_y;
    int index;

    script_view_mark_changed(1, COT_UNFOLD, age, x, y);
    scene_view_world_to_screen(scene_stage_view(), x, y, &screen_x, &screen_y);
    fake_renderer_clear_draws();
    script_view_draw_on_world();
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        const struct fake_draw *draw = fake_renderer_draw(index);
        struct renderer_rect line = draw->screen_area;

        if (draw->is_filled_rect && line.height == 2.0f && line.width > 100.0f) {
            CHECK_INT(line.x >= screen_x, right);
            CHECK_INT(line.width > 180.0f, is_long);
            CHECK_INT(line.y < screen_y - 10.0f ? -1 : line.y > screen_y + 10.0f, vertical);
            return;
        }
    }
    CHECK(0);
}

static void test_the_line_uses_the_room_when_it_opens(void)
{
    static const char text[] = "label 463 core_cot 160 32 - 0 0 8\n";
    struct script_hud_view hud = {0};
    float x;
    float y;

    script_tables_clear(&tables);
    CHECK(script_tables_read_core_labels(&tables, text, sizeof(text) - 1));
    tables.room_bounds[1].width = 320;
    tables.room_bounds[1].height = 224;
    script_view_start(&tables);
    script_ui_view_start(&tables);
    script_view_set_room(1);
    scene_stage_set_camera(0, 0);
    scene_stage_set_object_origin(0, 16);
    check_line(160, 49, SHOWN_AGE, 1, 1, 0);
    scene_stage_set_camera(80, 0);
    check_line(161, 50, SHOWN_AGE + 1, 1, 1, 0);
    check_line(161, 50, SHOWN_AGE, 0, 0, 0);
    tables.core_labels[0].characters = 9;
    script_view_mark_changed(0, -1, 0, 0, 0);
    check_line(160, 174, SHOWN_AGE + 1, 1, 0, 1);
    check_line(161, 175, SHOWN_AGE, 0, -1, 1);
    hud.pills[SCRIPT_PILL_EXCHANGE].is_on_screen = 1;
    script_ui_view_hud_changed(&hud);
    scene_view_screen_to_world(scene_stage_view(), 539, 83, &x, &y);
    script_view_mark_changed(0, -1, 0, 0, 0);
    check_line(x, y, SHOWN_AGE + 1, 1, 1, 1);
    scene_view_screen_to_world(scene_stage_view(), 604, 126, &x, &y);
    check_line(x, y, SHOWN_AGE, 0, 0, 1);
}

static void cover_the_world(int cover, int is_on)
{
    if (cover == 0) {
        machine.swirl_is_on = is_on;
    } else if (cover == 1) {
        machine.soul.dead_talk_is_on = is_on;
    } else if (cover == 2) {
        machine.film_frame_is_on = is_on;
    } else if (is_on) {
        script_soul_effect_spawned(&machine, PHONE_SPLIT_EFFECT, "split", 0.0f, 0.0f, 0);
    } else {
        script_soul_effect_deleted(&machine, "split");
    }
}

static void check_the_mark_waits_for_the_picture(int ghost_view_is_on)
{
    int cover;
    int tick;

    for (cover = 0; cover < COVER_KINDS; cover++) {
        set_up_a_core_in_the_ghost_view(GMK_COMMON_CLASS);
        machine.soul.is_on = ghost_view_is_on;
        machine.mode_byte = SCRIPT_MODE_NORMAL;
        script_soul_start_player_mark(&machine);
        script_soul_step_before_tasks(&machine);
        CHECK_INT(mark_is_shown, 1);
        cover_the_world(cover, 1);
        for (tick = 0; tick < CYCLE_TICKS * CYCLES; tick++) {
            script_soul_step_before_tasks(&machine);
            CHECK_INT(mark_is_shown, 0);
        }
        CHECK(!script_soul_mark_is_showing(&machine));
        cover_the_world(cover, 0);
        script_soul_step_before_tasks(&machine);
        CHECK_INT(mark_is_shown, 1);
        CHECK(script_soul_mark_is_showing(&machine));
    }
}

static void test_the_mark_waits_while_another_picture_covers_the_world(void)
{
    check_the_mark_waits_for_the_picture(0);
    check_the_mark_waits_for_the_picture(1);
}

int main(void)
{
    test_the_mark_waits_while_another_picture_covers_the_world();
    test_the_label_follows_the_core_state_and_slot();
    test_a_core_with_no_info_table_names_no_label();
    test_the_ghost_view_repeats_the_mark_under_a_talk_that_leaves_it_on();
    test_the_mark_waits_until_the_player_may_move_the_soul();
    test_the_ds_set_keeps_the_words_up_while_a_script_holds_the_soul();
    test_a_tutorial_page_that_gives_control_shows_the_mark();
    test_a_script_can_start_the_mark_while_it_holds_the_soul();
    test_the_living_world_repeats_the_mark_in_play_only();
    test_the_gap_between_cycles_counts_as_not_showing();
    test_the_view_draws_the_row_of_the_core_state();
    test_the_ds_set_shows_the_ring_and_orb_in_the_living_world_only();
    test_the_line_uses_the_room_when_it_opens();
    return test_finish("unit/core_labels");
}
