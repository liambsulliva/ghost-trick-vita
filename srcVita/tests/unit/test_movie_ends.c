#include <stdio.h>
#include <string.h>
#include "ds_units.h"
#include "fakes/fake_platform.h"
#include "fakes/fake_reader.h"
#include "fakes/fake_renderer.h"
#include "fakes/fake_texture_files.h"
#include "run_log.h"
#include "scene_effects.h"
#include "scene_stage.h"
#include "script_bridge.h"
#include "script_file.h"
#include "script_machine.h"
#include "script_tables.h"
#include "script_view.h"
#include "test_support.h"
#include "texture_cache.h"

#define OP_WAIT 0x2f
#define OP_MOVIE 0xec
#define OP_MOVIE_END 0xed
#define OP_FADE_IN_FROM_BLACK 0xb
#define OP_FADE_IN_FROM_WHITE 0xd
#define A_LONG_WAIT 6000
#define MOVIE_FRAMES 4
#define MOVIE_TICKS (MOVIE_FRAMES * 3)
#define FADE_TICKS 30
#define WORD_MOST 16
#define TICKS_BEFORE_A_SKIP 4
#define TIME_JUMP_CLASS 0x5d6fc538u
#define FINAL_REWIND_CLASS 0x17ab4d1au
#define LAST_REWIND_PRESS_TICK 63

enum end_color {
    WHITE,
    BLACK,
    WHITE_MASK
};

struct class_case {
    unsigned int class_id;
    enum end_color end;
};

static const struct class_case classes[] = {
    { 0x5d6fc538u, WHITE }, { 0x034157e8u, WHITE }, { 0x763c72f1u, WHITE }, { 0x17ab4d1au, WHITE },
    { 0x7b0ddf0fu, WHITE }, { 0x14f605fbu, WHITE }, { 0x1e1ed2e0u, WHITE }, { 0x03084241u, WHITE },
    { 0x41ee4e1eu, BLACK }, { 0x7a432165u, BLACK }, { 0x05009c07u, BLACK }, { 0x4b535d93u, BLACK },
    { 0x3ec931d8u, BLACK }, { 0x244eee54u, BLACK }, { 0x2e50609fu, BLACK },
    { 0x5712045du, BLACK }, { 0x7070bcc2u, WHITE_MASK },
};

static struct script_machine machine;
static struct script_tables tables;
static unsigned char scene[SCRIPT_FILE_HEADER_SIZE + 2 * WORD_MOST + 4];
static const char strings[] = "\0\0";

static void put_u16(unsigned char *at, unsigned int value)
{
    at[0] = (unsigned char)(value & 0xffu);
    at[1] = (unsigned char)(value >> 8);
}

static void load_every_frame(void)
{
    int round;

    for (round = 0; round < 8; round++) {
        fake_reader_release_reads(64);
        texture_cache_upload_finished_reads(64);
        texture_cache_begin_frame();
    }
}

static void start_a_scene(const unsigned int *script, unsigned int count, unsigned int class_id)
{
    char text[128];
    char path[64];
    unsigned int code_size;
    unsigned int index;
    int frame;

    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    run_log_open("run.log");
    for (frame = 0; frame < MOVIE_FRAMES; frame++) {
        snprintf(path, sizeof(path), "tex/movie_time_jump_%03d.gtex", frame);
        fake_files_add_rgba_texture(path, 2, 2);
    }
    texture_cache_init("tex", 1u << 20);
    script_tables_clear(&tables);
    snprintf(text, sizeof(text), "movie time_jump %d 3 %08x -1\n", MOVIE_FRAMES, class_id);
    CHECK(script_tables_read_effects(&tables, text, (unsigned int)strlen(text)));
    script_bridge_start(&tables);
    memset(scene, 0, sizeof(scene));
    memcpy(scene, "1LMG", 4);
    code_size = count * 2u;
    put_u16(&scene[0x08], code_size);
    put_u16(&scene[0x0c], sizeof(strings) - 1);
    for (index = 0; index < count; index++) {
        put_u16(&scene[SCRIPT_FILE_HEADER_SIZE + 2 * index], script[index]);
    }
    memcpy(&scene[SCRIPT_FILE_HEADER_SIZE + code_size], strings, sizeof(strings) - 1);
    script_machine_init(&machine, script_bridge_outputs(), SCRIPT_TIMING_DS, NULL);
    CHECK(script_machine_add_source(&machine, "a", scene, SCRIPT_FILE_HEADER_SIZE + code_size + sizeof(strings) - 1, NULL));
    CHECK(script_machine_start(&machine, "a"));
}

static void start_a_movie_of(unsigned int class_id)
{
    const unsigned int script[] = { OP_MOVIE, class_id & 0xffffu, class_id >> 16, OP_MOVIE_END, OP_WAIT, A_LONG_WAIT, 0 };

    start_a_scene(script, sizeof(script) / sizeof(script[0]), class_id);
}

static void run_a_tick(void)
{
    script_machine_tick(&machine);
    script_bridge_finish_tick();
    (void)script_view_movie_is_waiting_for_frames();
    load_every_frame();
}

static int run_until_the_movie_plays(void)
{
    int tick;

    for (tick = 0; tick < 16; tick++) {
        run_a_tick();
        if (script_view_movie_covers_the_screen()) {
            return 1;
        }
    }
    return 0;
}

static int screen_shows(enum end_color end)
{
    const struct scene_effects *effects;
    float fade;

    effects = scene_stage_effects();
    fade = scene_stage_view()->fade_amount;
    switch (end) {
    case WHITE:
        return effects->flash_level.value >= 1.0f && fade <= 0.0f;
    case BLACK:
        return fade >= 1.0f && effects->flash_level.value <= 0.0f;
    default:
        return effects->mask_fade_is_white && effects->mask_fade_alpha >= 1.0f && fade <= 0.0f;
    }
}

static int movie_is_drawn(void)
{
    int index;

    fake_renderer_clear_draws();
    script_view_draw_on_covers();
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        if (fake_renderer_draw(index)->texture != 0 && !fake_renderer_draw(index)->is_filled_rect) {
            return 1;
        }
    }
    return 0;
}

static void check_the_end_is_held(const struct class_case *row)
{
    int tick;

    for (tick = 0; tick < FADE_TICKS * 3; tick++) {
        CHECK(!script_view_movie_covers_the_screen());
        CHECK(!movie_is_drawn());
        CHECK(screen_shows(row->end));
        run_a_tick();
    }
}

static void test_every_movie_hands_over_to_the_color_native_leaves(void)
{
    unsigned int index;
    int ticks_drawn;

    for (index = 0; index < sizeof(classes) / sizeof(classes[0]); index++) {
        start_a_movie_of(classes[index].class_id);
        CHECK(run_until_the_movie_plays());
        ticks_drawn = 0;
        while (script_view_movie_covers_the_screen() && ticks_drawn <= MOVIE_TICKS) {
            CHECK(movie_is_drawn());
            ticks_drawn = ticks_drawn + 1;
            run_a_tick();
        }
        CHECK_INT(ticks_drawn, MOVIE_TICKS);
        CHECK_INT(machine.movie_ticks_left, 0);
        check_the_end_is_held(&classes[index]);
    }
}

static void test_a_skip_reaches_the_same_color_on_the_next_tick(void)
{
    unsigned int index;
    int tick;

    for (index = 0; index < sizeof(classes) / sizeof(classes[0]); index++) {
        start_a_movie_of(classes[index].class_id);
        CHECK(run_until_the_movie_plays());
        for (tick = 0; tick < TICKS_BEFORE_A_SKIP; tick++) {
            run_a_tick();
        }
        CHECK(script_machine_skip_movie(&machine));
        CHECK(movie_is_drawn());
        CHECK(script_view_movie_covers_the_screen());
        CHECK(!script_view_movie_is_waiting_for_frames());
        run_a_tick();
        check_the_end_is_held(&classes[index]);
    }
}

static void test_a_skip_never_waits_for_frames_that_are_still_loading(void)
{
    start_a_movie_of(TIME_JUMP_CLASS);
    fake_reader_hold_reads(1);
    script_machine_tick(&machine);
    script_bridge_finish_tick();
    script_machine_tick(&machine);
    script_bridge_finish_tick();
    CHECK(script_view_movie_is_waiting_for_frames());
    CHECK(script_machine_skip_movie(&machine));
    CHECK(!script_view_movie_is_waiting_for_frames());
    fake_reader_hold_reads(0);
}

static void test_a_fast_run_leaves_the_same_color_without_the_movie(void)
{
    unsigned int index;
    int tick;

    for (index = 0; index < sizeof(classes) / sizeof(classes[0]); index++) {
        start_a_movie_of(classes[index].class_id);
        machine.auto_press = SCRIPT_AUTO_FAST;
        for (tick = 0; tick < FADE_TICKS * 2; tick++) {
            run_a_tick();
            CHECK(!script_view_movie_covers_the_screen());
        }
        CHECK(screen_shows(classes[index].end));
    }
}

static void check_a_fade_in_after_the_movie(unsigned int op)
{
    const unsigned int script[] = { OP_MOVIE, 0xdf0f, 0x7b0d, OP_MOVIE_END, op, FADE_TICKS, OP_WAIT, A_LONG_WAIT, 0 };
    int tick;

    start_a_scene(script, sizeof(script) / sizeof(script[0]), 0x7b0ddf0fu);
    CHECK(run_until_the_movie_plays());
    while (script_view_movie_covers_the_screen()) {
        run_a_tick();
    }
    CHECK(scene_stage_effects()->flash_level.value >= 1.0f);
    for (tick = 0; tick < FADE_TICKS + 2; tick++) {
        CHECK(scene_stage_view()->fade_amount <= 0.0f);
        run_a_tick();
    }
    CHECK(scene_stage_effects()->flash_level.value <= 0.0f);
    CHECK_INT(machine.brightness, 0);
}

static void test_either_fade_in_starts_from_white(void)
{
    check_a_fade_in_after_the_movie(OP_FADE_IN_FROM_WHITE);
    check_a_fade_in_after_the_movie(OP_FADE_IN_FROM_BLACK);
}

static void test_the_rewind_the_player_picks_ends_white(void)
{
    static const unsigned int script[] = { OP_WAIT, A_LONG_WAIT, 0 };
    const struct class_case rewind = { TIME_JUMP_CLASS, WHITE };
    int ticks_drawn;

    start_a_scene(script, sizeof(script) / sizeof(script[0]), 0);
    run_a_tick();
    machine.time_jump_movie_ticks = MOVIE_TICKS;
    machine.soul.rewind_select_ticks = 1;
    machine.soul.rewind_press_ticks = LAST_REWIND_PRESS_TICK;
    CHECK(run_until_the_movie_plays());
    ticks_drawn = 0;
    while (script_view_movie_covers_the_screen() && ticks_drawn <= MOVIE_TICKS) {
        CHECK(movie_is_drawn());
        ticks_drawn = ticks_drawn + 1;
        run_a_tick();
    }
    CHECK_INT(ticks_drawn, MOVIE_TICKS);
    check_the_end_is_held(&rewind);
}

static void run_a_rewind_after(const char *arg)
{
    static const unsigned int script[] = { OP_WAIT, A_LONG_WAIT, 0 };

    start_a_scene(script, sizeof(script) / sizeof(script[0]), FINAL_REWIND_CLASS);
    run_a_tick();
    machine.time_jump_movie_ticks = MOVIE_TICKS / 2;
    script_soul_run_command(&machine, "Timeleap", arg);
    CHECK(machine.soul.rewind_select_ticks > 0);
    script_soul_run_command(&machine, "Timeleap", "SELECT");
    machine.soul.rewind_press_ticks = LAST_REWIND_PRESS_TICK;
    CHECK(run_until_the_movie_plays());
}

static void test_only_the_last_rewind_plays_the_final_movie(void)
{
    run_a_rewind_after("RESTART FINAL");
    CHECK(machine.movie_class_id == FINAL_REWIND_CLASS);
    CHECK(machine.movie_ticks_left > MOVIE_TICKS / 2);
    CHECK(machine.soul.time_jump_event.at > (long long)machine.tick + MOVIE_TICKS / 2);
    run_a_rewind_after("RESTART");
    CHECK(machine.movie_class_id == TIME_JUMP_CLASS);
    CHECK(machine.movie_ticks_left <= MOVIE_TICKS / 2);
    CHECK(machine.soul.time_jump_event.at <= (long long)machine.tick + MOVIE_TICKS / 2);
}

static int draws_besides_black(void)
{
    int count;
    int index;

    fake_renderer_clear_draws();
    script_view_draw_on_world();
    count = 0;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        count = count + !fake_renderer_draw(index)->is_filled_rect;
    }
    return count;
}

static void test_a_press_on_rewind_fades_the_vortex_to_black(void)
{
    static const unsigned int script[] = { OP_WAIT, A_LONG_WAIT, 0 };
    float darkness;
    int ticks;

    start_a_scene(script, sizeof(script) / sizeof(script[0]), 0);
    script_machine_set_swirl(&machine, 1);
    script_fades_add(&machine, NULL, SCRIPT_FADE_IN_KIND, 0);
    machine.time_jump_movie_ticks = MOVIE_TICKS;
    script_soul_run_command(&machine, "Timeleap", "SELECT");
    for (ticks = 0; ticks < SCRIPT_REWIND_SLIDE_TICKS; ticks++) {
        run_a_tick();
    }
    CHECK(scene_stage_view()->fade_amount == 0.0f);
    machine.press_is_pending = 1;
    darkness = 0.0f;
    for (ticks = 0; ticks < FADE_TICKS + 2; ticks++) {
        run_a_tick();
        CHECK(scene_stage_view()->fade_amount >= darkness);
        darkness = scene_stage_view()->fade_amount;
        CHECK(ticks != FADE_TICKS / 2 || (darkness > 0.3f && darkness < 0.7f));
    }
    CHECK(darkness == 1.0f);
    CHECK(!script_view_movie_covers_the_screen());
    for (ticks = 0; ticks < FADE_TICKS && !script_view_movie_covers_the_screen(); ticks++) {
        run_a_tick();
    }
    CHECK(script_view_movie_covers_the_screen() || run_until_the_movie_plays());
}

static void test_the_rewind_fades_out_over_black(void)
{
    static const unsigned int script[] = { OP_WAIT, A_LONG_WAIT, 0 };

    start_a_scene(script, sizeof(script) / sizeof(script[0]), 0);
    fake_files_add_rgba_texture("tex/swirl_back.gtex", 2, 2);
    script_machine_set_swirl(&machine, 1);
    run_a_tick();
    draws_besides_black();
    load_every_frame();
    CHECK(draws_besides_black() > 0);
    machine.time_jump_movie_ticks = MOVIE_TICKS;
    machine.soul.rewind_select_ticks = 1;
    machine.soul.rewind_press_ticks = LAST_REWIND_PRESS_TICK;
    CHECK(run_until_the_movie_plays());
    while (script_view_movie_covers_the_screen()) {
        run_a_tick();
    }
    CHECK_INT(draws_besides_black(), 0);
    CHECK(scene_stage_view()->world_is_covered);
    CHECK(script_machine_picture_is_hidden(&machine));
    script_machine_set_swirl(&machine, 0);
    script_machine_set_swirl(&machine, 1);
    CHECK(draws_besides_black() > 0);
}

static void test_the_pills_stay_hidden_while_the_screen_is_white(void)
{
    start_a_movie_of(TIME_JUMP_CLASS);
    CHECK(run_until_the_movie_plays());
    while (script_view_movie_covers_the_screen()) {
        run_a_tick();
    }
    CHECK(script_machine_picture_is_hidden(&machine));
}

static void test_the_room_stands_still_while_the_rewind_clock_plays(void)
{
    static const unsigned int script[] = { OP_WAIT, A_LONG_WAIT, 0 };
    unsigned int tick_at_the_clock;

    start_a_scene(script, sizeof(script) / sizeof(script[0]), 0);
    run_a_tick();
    machine.time_jump_movie_ticks = MOVIE_TICKS;
    machine.soul.rewind_select_ticks = 1;
    machine.soul.rewind_press_ticks = LAST_REWIND_PRESS_TICK;
    CHECK(run_until_the_movie_plays());
    tick_at_the_clock = machine.tick;
    while (script_view_movie_covers_the_screen()) {
        CHECK_INT((int)machine.tick, (int)tick_at_the_clock);
        CHECK(machine.soul.time_jump_event.target != NULL);
        run_a_tick();
    }
    run_a_tick();
    CHECK(machine.tick > tick_at_the_clock);
    CHECK(machine.soul.time_jump_event.target == NULL);
}

int main(void)
{
    test_every_movie_hands_over_to_the_color_native_leaves();
    test_a_skip_reaches_the_same_color_on_the_next_tick();
    test_a_skip_never_waits_for_frames_that_are_still_loading();
    test_a_fast_run_leaves_the_same_color_without_the_movie();
    test_either_fade_in_starts_from_white();
    test_the_rewind_the_player_picks_ends_white();
    test_only_the_last_rewind_plays_the_final_movie();
    test_a_press_on_rewind_fades_the_vortex_to_black();
    test_the_rewind_fades_out_over_black();
    test_the_room_stands_still_while_the_rewind_clock_plays();
    test_the_pills_stay_hidden_while_the_screen_is_white();
    fake_files_reset();
    return test_finish("unit/movie_ends");
}
