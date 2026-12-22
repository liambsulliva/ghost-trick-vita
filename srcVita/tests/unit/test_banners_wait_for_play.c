#include <string.h>
#include "script_file.h"
#include "script_flags.h"
#include "script_machine.h"
#include "test_support.h"

#define FATE_SECTION_FLAG 0x1020u
#define BOOK_IS_HELD_FLAG 0x1022u
#define OP_WAIT 0x2f
#define OP_NORMAL_PLAY 0x67
#define OP_DEMO 0x68
#define OP_NOTE 0x76
#define OP_FATE_SET 0x103
#define LONG_WAIT_TICKS 60000
#define GAME_START_TICKS 60
#define SETTLE_TICKS 100
#define BANNER_TICKS 400
#define SCENE_WORD_MAX 32
#define PLACE 12
#define OTHER_PLACE 4

static struct script_machine machine;
static unsigned char scene[SCRIPT_FILE_HEADER_SIZE + SCENE_WORD_MAX * 2 + 2];
static int time_banners;
static int trace_banners;
static int trace_sounds;
static int red_room_turns;
static int room_is_red;

static void on_ui_clip(const char *name, int level_from, int level_to)
{
    (void)level_from;
    (void)level_to;
    if (strncmp(name, "TIME_", 5) == 0) {
        time_banners = time_banners + 1;
    } else if (strcmp(name, "BANGO") == 0) {
        trace_banners = trace_banners + 1;
    }
}

static void on_sound(int sound)
{
    (void)sound;
    trace_sounds = trace_sounds + 1;
}

static void on_soul_vision(int is_on, int with_effect)
{
    (void)with_effect;
    red_room_turns = red_room_turns + 1;
    room_is_red = is_on;
}

static const struct script_outputs outputs = { .soul_vision_changed = on_soul_vision, .ui_clip_started = on_ui_clip, .sound_played = on_sound };

static void run_ticks(int ticks)
{
    int tick;

    for (tick = 0; tick < ticks; tick++) {
        script_machine_tick(&machine);
    }
}

static void play(const unsigned int *words, unsigned int word_count)
{
    unsigned int index;

    CHECK(word_count <= SCENE_WORD_MAX);
    memset(scene, 0, sizeof(scene));
    memcpy(scene, "1LMG", 4);
    scene[0x08] = (unsigned char)(word_count * 2);
    scene[0x0c] = 2;
    for (index = 0; index < word_count; index++) {
        scene[SCRIPT_FILE_HEADER_SIZE + 2 * index] = (unsigned char)(words[index] & 0xffu);
        scene[SCRIPT_FILE_HEADER_SIZE + 2 * index + 1] = (unsigned char)(words[index] >> 8);
    }
    time_banners = 0;
    trace_banners = 0;
    trace_sounds = 0;
    red_room_turns = 0;
    room_is_red = 0;
    script_machine_init(&machine, &outputs, SCRIPT_TIMING_REMASTER, NULL);
    script_flags_write(&machine.flags, FATE_SECTION_FLAG, 1);
    script_soul_set_fate_level(&machine, 5);
    CHECK(script_machine_add_source(&machine, "scene", scene, SCRIPT_FILE_HEADER_SIZE + word_count * 2 + 2, NULL));
    CHECK(script_machine_start(&machine, "scene"));
    run_ticks(SETTLE_TICKS);
}

static void ask_for_the_trace(const char *kind)
{
    script_soul_run_command(&machine, "EyeCatch", kind);
    run_ticks(BANNER_TICKS);
}

static void test_time_passing_shows_in_normal_play(void)
{
    static const unsigned int words[] = { OP_WAIT, GAME_START_TICKS, OP_NORMAL_PLAY, OP_WAIT, 5, OP_FATE_SET, 3, OP_WAIT, LONG_WAIT_TICKS, 0 };

    play(words, 10);
    CHECK_INT(time_banners, 1);
}

static void test_a_level_a_cutscene_drops_shows_once_control_returns(void)
{
    static const unsigned int words[] = { OP_WAIT, GAME_START_TICKS, OP_NORMAL_PLAY, OP_WAIT, 3, OP_DEMO, OP_WAIT, 3, OP_FATE_SET, 3, OP_WAIT, 3, OP_NORMAL_PLAY, OP_WAIT, LONG_WAIT_TICKS, 0 };

    play(words, 16);
    CHECK_INT(machine.fate_level, 3);
    CHECK_INT(time_banners, 1);
}

static void test_a_level_dropped_in_a_cutscene_waits_for_its_end(void)
{
    static const unsigned int words[] = { OP_WAIT, GAME_START_TICKS, OP_NORMAL_PLAY, OP_WAIT, 3, OP_DEMO, OP_FATE_SET, 3, OP_WAIT, LONG_WAIT_TICKS, 0 };

    play(words, 11);
    CHECK_INT(machine.fate_level, 3);
    CHECK_INT(time_banners, 0);
}

static void test_a_level_dropped_before_another_screen_never_shows(void)
{
    static const unsigned int words[] = { OP_WAIT, GAME_START_TICKS, OP_NORMAL_PLAY, OP_WAIT, 3, OP_DEMO, OP_WAIT, LONG_WAIT_TICKS, 0 };
    int *const screens[] = { &machine.soul.is_on, &machine.soul.dead_talk_is_on, &machine.movie_ticks_left, &machine.phone_book_is_open, &machine.narration.is_running };
    static const struct script_cue_message monologue = { "monologue", 0, 1 };
    unsigned int index;

    for (index = 0; index < sizeof(screens) / sizeof(screens[0]); index++) {
        play(words, 9);
        script_soul_set_fate_level(&machine, 3);
        machine.narration.message = &monologue;
        *screens[index] = 5;
        run_ticks(1);
        *screens[index] = 0;
        machine.mode_byte = SCRIPT_MODE_NORMAL;
        run_ticks(1);
        CHECK_INT(time_banners, 0);
    }
    play(words, 9);
    script_soul_set_fate_level(&machine, 3);
    machine.talk.phase = SCRIPT_TALK_WAITING;
    run_ticks(1);
    machine.talk.phase = SCRIPT_TALK_CLOSED;
    machine.mode_byte = SCRIPT_MODE_NORMAL;
    run_ticks(1);
    CHECK_INT(time_banners, 0);
}

static void test_a_level_dropped_while_play_is_paused_shows_afterwards(void)
{
    static const unsigned int words[] = { OP_WAIT, GAME_START_TICKS, OP_NORMAL_PLAY, OP_WAIT, LONG_WAIT_TICKS, 0 };

    play(words, 6);
    machine.pause_bit = 1;
    script_soul_set_fate_level(&machine, 2);
    run_ticks(5);
    CHECK_INT(time_banners, 0);
    machine.pause_bit = 0;
    run_ticks(5);
    CHECK_INT(time_banners, 1);
}

static void test_a_title_takes_the_place_of_the_time_banner(void)
{
    static const unsigned int words[] = { OP_WAIT, GAME_START_TICKS, OP_NORMAL_PLAY, OP_WAIT, LONG_WAIT_TICKS, 0 };

    play(words, 6);
    script_soul_set_fate_level(&machine, 3);
    ask_for_the_trace("Trick");
    CHECK_INT(time_banners, 0);
    script_soul_set_fate_level(&machine, 2);
    run_ticks(2);
    CHECK_INT(time_banners, 1);
}

static void test_the_trace_shows_once_for_a_new_place(void)
{
    static const unsigned int words[] = { OP_WAIT, GAME_START_TICKS, OP_NORMAL_PLAY, OP_NOTE, 0, PLACE, 0, OP_WAIT, LONG_WAIT_TICKS, 0 };

    play(words, 10);
    CHECK(machine.note_was_added);
    ask_for_the_trace("NumberGet");
    CHECK_INT(trace_banners, 1);
    CHECK_INT(trace_sounds, 1);
    ask_for_the_trace("NumberGet");
    CHECK_INT(trace_banners, 1);
    CHECK_INT(trace_sounds, 1);
    CHECK_INT(machine.mode_byte, SCRIPT_MODE_NORMAL);
    ask_for_the_trace("NumberGetForce");
    CHECK_INT(trace_banners, 2);
}

static void test_trace_complete_shows_each_new_place_without_taking_input(void)
{
    static const unsigned int words[] = { OP_WAIT, GAME_START_TICKS, OP_NORMAL_PLAY, OP_NOTE, 0, PLACE, 0, OP_NOTE, 0, OTHER_PLACE, 0, OP_WAIT, LONG_WAIT_TICKS, 0 };
    struct script_hud_view view;
    unsigned int before;

    play(words, 14);
    before = machine.tick;
    script_soul_run_command(&machine, "EyeCatch", "NumberGet");
    run_ticks(116);
    script_phone_book_fill_view(&machine, &view);
    CHECK(!view.phone_book_is_up);
    CHECK_INT(view.phone_book_places[view.phone_book_cursor], PLACE);
    CHECK(!room_is_red);
    run_ticks(1);
    script_phone_book_fill_view(&machine, &view);
    CHECK(!view.phone_book_is_up && view.phone_book_is_update);
    CHECK(room_is_red);
    CHECK_INT(red_room_turns, 1);
    run_ticks(14);
    script_phone_book_fill_view(&machine, &view);
    CHECK(!view.phone_book_is_up);
    run_ticks(1);
    script_phone_book_fill_view(&machine, &view);
    CHECK(view.phone_book_is_up && view.phone_book_count == 1);
    CHECK(!view.phone_book_is_traced && !view.phone_book_offers_stay);
    CHECK(!view.phone_book_shows_new_number);
    CHECK(!script_phone_book_takes_input(&machine));
    CHECK_INT(view.phone_book_places[view.phone_book_cursor], PLACE);
    CHECK_INT(view.phone_wheel.enter_age, 0);
    CHECK_INT(view.phone_wheel.arrow_age, -1);
    run_ticks(34);
    script_phone_book_fill_view(&machine, &view);
    CHECK(!view.phone_book_shows_new_number);
    run_ticks(1);
    script_phone_book_fill_view(&machine, &view);
    CHECK(view.phone_book_shows_new_number);
    CHECK_INT(view.phone_wheel.bar_age, 0);
    run_ticks(31);
    script_phone_book_fill_view(&machine, &view);
    CHECK_INT(view.phone_wheel.flip_age, 0);
    run_ticks(83);
    script_phone_book_fill_view(&machine, &view);
    CHECK_INT(view.phone_book_count, 1);
    run_ticks(1);
    script_phone_book_fill_view(&machine, &view);
    CHECK_INT(view.phone_wheel.scroll_steps, 1);
    CHECK_INT(view.phone_wheel.scroll_age, 0);
    CHECK_INT(view.phone_wheel.flip_age, -12);
    CHECK_INT(view.phone_book_count, 2);
    CHECK_INT(view.phone_book_places[view.phone_book_cursor], OTHER_PLACE);
    CHECK(view.phone_book_shows_new_number);
    run_ticks(116);
    script_phone_book_fill_view(&machine, &view);
    CHECK(view.phone_book_shows_new_number);
    CHECK_INT(view.phone_wheel.leave_age, 0);
    run_ticks(18);
    script_phone_book_fill_view(&machine, &view);
    CHECK_INT(view.phone_wheel.leave_age, 18);
    CHECK(view.phone_book_is_update);
    run_ticks(1);
    script_phone_book_fill_view(&machine, &view);
    CHECK(!view.phone_book_is_up && !view.phone_book_is_update && !view.phone_book_shows_new_number);
    CHECK(!room_is_red && !machine.phone_view_is_on);
    CHECK_INT(red_room_turns, 2);
    CHECK_INT(machine.tick, before);
    CHECK_INT(machine.mode_byte, SCRIPT_MODE_NORMAL);
    run_ticks(1);
    CHECK_INT(machine.tick, before + 1);
}

static void test_the_forced_trace_renames_the_entry_once(void)
{
    static const unsigned int words[] = { OP_WAIT, GAME_START_TICKS, OP_NORMAL_PLAY, OP_NOTE, 0, 22, 0, OP_NOTE, 2, 22, 30, OP_WAIT, LONG_WAIT_TICKS, 0 };
    struct script_hud_view view;

    play(words, 14);
    script_soul_run_command(&machine, "Exception", "UpdatePhoneDemo");
    script_soul_run_command(&machine, "EyeCatch", "NumberGetForce");
    run_ticks(117);
    script_phone_book_fill_view(&machine, &view);
    CHECK(view.phone_book_is_update);
    CHECK_INT(view.phone_book_places[view.phone_book_cursor], 22);
    CHECK_INT(view.phone_book_note_levels[view.phone_book_cursor], 21);
    CHECK_INT(view.phone_book_next_level, 31);
    run_ticks(120);
    script_phone_book_fill_view(&machine, &view);
    CHECK_INT(view.phone_book_note_levels[view.phone_book_cursor], 21);
    run_ticks(1);
    script_phone_book_fill_view(&machine, &view);
    CHECK_INT(view.phone_book_note_levels[view.phone_book_cursor], 31);
    CHECK_INT(machine.note_levels[2][22], 31);
    CHECK(view.phone_book_shows_new_number);
    run_ticks(120);
    script_phone_book_fill_view(&machine, &view);
    CHECK(view.phone_book_is_update && view.phone_book_shows_new_number);
    CHECK_INT(machine.mode_byte, SCRIPT_MODE_DEMO);
    run_ticks(1);
    CHECK_INT(machine.mode_byte, SCRIPT_MODE_NORMAL);
    script_soul_run_command(&machine, "EyeCatch", "NumberGetForce");
    run_ticks(117);
    CHECK_INT(machine.mode_byte, SCRIPT_MODE_NORMAL);
}

static int ticks_a_banner_holds(const char *kind)
{
    int ticks;

    script_soul_run_command(&machine, "EyeCatch", kind);
    for (ticks = 0; machine.eyecatch_ticks_left > 0; ticks++) {
        run_ticks(1);
    }
    return ticks;
}

static void test_a_banner_holds_the_world_as_long_as_the_set_s_own_clip(void)
{
    static const unsigned int words[] = { OP_WAIT, GAME_START_TICKS, OP_NORMAL_PLAY, OP_WAIT, LONG_WAIT_TICKS, 0 };
    static const char text[] = "clip GLASS 100\nelement rect - 1 1 1\nclip TRICK 116\nelement rect - 1 1 1\nclip KOSHIN 143\nelement fate_meter GLASS 1 1 1\ntrack window 0 2\n";
    static struct ui_clips clips;

    CHECK(ui_clips_read(&clips, text, sizeof(text) - 1));
    play(words, 6);
    script_soul_set_fate_level(&machine, 2);
    script_soul_set_fate_level(&machine, 3);
    CHECK_INT(ticks_a_banner_holds("Trick"), 117);
    CHECK_INT(ticks_a_banner_holds("DestinyUpdate"), 127);
    machine.ui_clips = &clips;
    CHECK_INT(ticks_a_banner_holds("Trick"), 119);
    CHECK_INT(ticks_a_banner_holds("DestinyUpdate"), 181);
    CHECK_INT(ticks_a_banner_holds("DestinyLock"), 117);
}

static void test_a_place_already_listed_is_not_new(void)
{
    static const unsigned int words[] = { OP_WAIT, GAME_START_TICKS, OP_NORMAL_PLAY, OP_NOTE, 0, PLACE, 0, OP_WAIT, LONG_WAIT_TICKS, 0 };

    play(words, 10);
    machine.new_places = 0;
    CHECK(script_machine_start(&machine, "scene"));
    run_ticks(SETTLE_TICKS);
    ask_for_the_trace("NumberGet");
    CHECK_INT(trace_banners, 0);
}

static void test_a_held_book_keeps_the_place_new_until_it_opens(void)
{
    static const unsigned int words[] = { OP_WAIT, GAME_START_TICKS, OP_NORMAL_PLAY, OP_NOTE, 0, PLACE, 0, OP_NOTE, 0, OTHER_PLACE, 0, OP_WAIT, LONG_WAIT_TICKS, 0 };

    play(words, 14);
    script_flags_write(&machine.flags, FATE_SECTION_FLAG, 0);
    script_flags_write(&machine.flags, BOOK_IS_HELD_FLAG, 1);
    ask_for_the_trace("NumberGet");
    CHECK_INT(trace_banners, 1);
    CHECK_INT((int)machine.new_places, 1 << PLACE | 1 << OTHER_PLACE);
    script_phone_book_open(&machine, 0, 1);
    CHECK_INT((int)machine.new_places, 0);
}

int main(void)
{
    test_time_passing_shows_in_normal_play();
    test_a_level_a_cutscene_drops_shows_once_control_returns();
    test_a_level_dropped_in_a_cutscene_waits_for_its_end();
    test_a_level_dropped_before_another_screen_never_shows();
    test_a_level_dropped_while_play_is_paused_shows_afterwards();
    test_a_title_takes_the_place_of_the_time_banner();
    test_the_trace_shows_once_for_a_new_place();
    test_trace_complete_shows_each_new_place_without_taking_input();
    test_the_forced_trace_renames_the_entry_once();
    test_a_banner_holds_the_world_as_long_as_the_set_s_own_clip();
    test_a_place_already_listed_is_not_new();
    test_a_held_book_keeps_the_place_new_until_it_opens();
    return test_finish("unit/banners_wait_for_play");
}
