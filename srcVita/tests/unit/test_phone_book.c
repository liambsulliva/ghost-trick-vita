#include <stdio.h>
#include <string.h>
#include "script_file.h"
#include "script_flags.h"
#include "script_machine.h"
#include "script_route.h"
#include "script_input.h"
#include "script_route_pad.h"
#include "script_ui_view.h"
#include "renderer.h"
#include "test_support.h"

#define MARK_MAX 64
#define TICKS_BEFORE_THE_BOOK_OPENS 60
#define TICKS_AFTER_THE_BOOK_OPENS 400

static struct script_machine machine;
static struct script_route_pad route_pad;
static struct script_input route_input;
static struct script_route route;
static char marks[MARK_MAX][96];
static int mark_count;
static unsigned char scene[SCRIPT_FILE_HEADER_SIZE + 64];

static void on_marked(const char *what, const char *name)
{
    if (mark_count < MARK_MAX) {
        snprintf(marks[mark_count], sizeof(marks[mark_count]), "%s %s", what, name);
        mark_count = mark_count + 1;
    }
}

static int last_sound;

static void on_sound_played(int kind)
{
    last_sound = kind;
}

static const struct script_outputs outputs = { .marked = on_marked, .hud_changed = script_ui_view_hud_changed, .sound_played = on_sound_played };

static int was_marked(const char *text)
{
    int index;

    for (index = 0; index < mark_count; index++) {
        if (strcmp(marks[index], text) == 0) {
            return 1;
        }
    }
    return 0;
}

static void put_u16(unsigned char *at, unsigned int value)
{
    at[0] = (unsigned char)(value & 0xffu);
    at[1] = (unsigned char)(value >> 8);
}

#define TICKS_UNTIL_A_LATE_BOOK 2500
#define TICKS_AFTER_A_LATE_BOOK 2900

#define BOOK_IS_HELD_FLAG 0x1022u
#define FATE_SECTION_FLAG 0x1020u
#define LYNNES_LINE_FLAG 0x1024u
#define SOUND_CURSOR 1
#define SOUND_CHOSEN 2
#define SOUND_BACK 3
#define SOUND_REFUSED 4
#define PLACE_THE_BOOK_HAD 7
#define PRESSES_PAST_THE_EDGE 5
#define TOUCH_SCAN_STEP 4
#define TICKS_THE_SHOW_MAY_TAKE 600
#define TICKS_THE_LIST_MOVES_IN 36
#define WAIT_WORD 1
#define PLACE_WORD 16
#define LEARNED_SECOND_WORD 8
#define LEARNED_THIRD_WORD 12

static unsigned int words[] = { 0x2f, 100, 0x76, 0, 1, 0, 0x76, 0, 4, 0, 0x76, 0, 22, 0, 0x77, 0, 0, 0x2f, 6000, 0x0 };

static void start_a_scene_that_opens_the_phone_book_later(const char *step_line)
{
    unsigned int index;

    memset(scene, 0, sizeof(scene));
    memcpy(scene, "1LMG", 4);
    put_u16(&scene[0x08], sizeof(words) / sizeof(words[0]) * 2);
    for (index = 0; index < sizeof(words) / sizeof(words[0]); index++) {
        put_u16(&scene[SCRIPT_FILE_HEADER_SIZE + 2 * index], words[index]);
    }
    memset(&route, 0, sizeof(route));
    CHECK(script_route_read(&route, step_line, strlen(step_line)));
    script_machine_init(&machine, &outputs, SCRIPT_TIMING_REMASTER, NULL);
    machine.route = &route;
    machine.route_is_driving = 1;
    script_route_pad_reset(&route_pad);
    script_input_reset(&route_input);
    CHECK(script_machine_add_source(&machine, "a", scene, SCRIPT_FILE_HEADER_SIZE + sizeof(words) / sizeof(words[0]) * 2, NULL));
    mark_count = 0;
    CHECK(script_machine_start(&machine, "a"));
}

static void run_ticks(int ticks)
{
    struct input_state frame;
    int tick;

    for (tick = 0; tick < ticks; tick++) {
        script_route_pad_frame(&route_pad, &machine, &frame);
        script_input_frame(&route_input, &machine, &frame);
        script_machine_tick(&machine);
    }
}

static void test_go_there_waits_for_the_phone_book_to_open(void)
{
    start_a_scene_that_opens_the_phone_book_later("step a phone_call tel 4 0 -\n");
    run_ticks(TICKS_BEFORE_THE_BOOK_OPENS);
    CHECK(!machine.phone_book_is_open);
    CHECK(!was_marked("route_step_done 0:phone_call:tel:4"));
    run_ticks(TICKS_AFTER_THE_BOOK_OPENS);
    CHECK(was_marked("route_step_done 0:phone_call:tel:4"));
    CHECK(!machine.phone_book_is_open);
    CHECK_INT(machine.phone_book_place, 4);
}

static void test_stay_here_answers_the_phone_book_without_picking_a_place(void)
{
    start_a_scene_that_opens_the_phone_book_later("step a phone_stay tel 0 0 -\n");
    CHECK_INT(route.steps[0].action, SCRIPT_ROUTE_PHONE_STAY);
    CHECK_TEXT(script_route_action_name(SCRIPT_ROUTE_PHONE_STAY), "phone_stay");
    run_ticks(TICKS_BEFORE_THE_BOOK_OPENS);
    CHECK(!was_marked("route_step_done 0:phone_stay:tel:0"));
    run_ticks(TICKS_AFTER_THE_BOOK_OPENS);
    CHECK(was_marked("route_step_done 0:phone_stay:tel:0"));
    CHECK(!machine.phone_book_is_open);
    CHECK_INT(machine.phone_book_place, 0);
}

static void test_a_book_opened_long_after_the_step_is_still_answered(void)
{
    words[WAIT_WORD] = TICKS_UNTIL_A_LATE_BOOK;
    start_a_scene_that_opens_the_phone_book_later("step a phone_call tel 4 0 -\n");
    run_ticks(TICKS_UNTIL_A_LATE_BOOK - 10);
    CHECK(!was_marked("route_step_ready 0:phone_call:tel:4"));
    CHECK(!was_marked("route_step_failed 0:phone_call:tel:4"));
    run_ticks(TICKS_AFTER_A_LATE_BOOK - TICKS_UNTIL_A_LATE_BOOK + 10);
    CHECK(was_marked("route_step_done 0:phone_call:tel:4"));
    CHECK(!was_marked("route_step_failed 0:phone_call:tel:4"));
    CHECK_INT(machine.phone_book_place, 4);
    words[WAIT_WORD] = 100;
}

static void start_a_scene_the_player_plays(unsigned int place)
{
    unsigned int index;

    words[PLACE_WORD] = place;
    memset(scene, 0, sizeof(scene));
    memcpy(scene, "1LMG", 4);
    put_u16(&scene[0x08], sizeof(words) / sizeof(words[0]) * 2);
    for (index = 0; index < sizeof(words) / sizeof(words[0]); index++) {
        put_u16(&scene[SCRIPT_FILE_HEADER_SIZE + 2 * index], words[index]);
    }
    script_machine_init(&machine, &outputs, SCRIPT_TIMING_REMASTER, NULL);
    script_input_reset(&route_input);
    CHECK(script_machine_add_source(&machine, "a", scene, SCRIPT_FILE_HEADER_SIZE + sizeof(words) / sizeof(words[0]) * 2, NULL));
    mark_count = 0;
    CHECK(script_machine_start(&machine, "a"));
    script_flags_write(&machine.flags, LYNNES_LINE_FLAG, 1);
    words[PLACE_WORD] = 0;
}

static void press_on_the_pad(unsigned int buttons)
{
    struct input_state frame;

    memset(&frame, 0, sizeof(frame));
    frame.pressed = buttons;
    script_input_frame(&route_input, &machine, &frame);
    script_machine_tick(&machine);
}

static void wait_until_the_list_answers(void)
{
    int tick;

    for (tick = 0; tick < TICKS_THE_SHOW_MAY_TAKE && machine.phone_book.leave != SCRIPT_PHONE_STAYS_UP; tick++) {
        script_machine_tick(&machine);
    }
    CHECK_INT(machine.phone_book.leave, SCRIPT_PHONE_STAYS_UP);
}

static void press_and_wait_for_the_answer(unsigned int buttons)
{
    press_on_the_pad(buttons);
    wait_until_the_list_answers();
}

static void wait_for_the_book(void)
{
    int tick;

    for (tick = 0; tick < TICKS_AFTER_THE_BOOK_OPENS && !machine.phone_book_is_open; tick++) {
        press_on_the_pad(0u);
    }
    CHECK(machine.phone_book_is_open);
    for (tick = 0; tick < TICKS_THE_SHOW_MAY_TAKE && !machine.phone_book.show_is_over; tick++) {
        press_on_the_pad(0u);
    }
    CHECK(script_phone_book_takes_input(&machine));
}

static void test_the_book_stays_shut_until_the_flash_has_its_picture(void)
{
    unsigned int opened_at;
    int tick;

    start_a_scene_the_player_plays(4);
    for (tick = 0; tick < TICKS_AFTER_THE_BOOK_OPENS && !machine.phone_book_is_open; tick++) {
        press_on_the_pad(0u);
    }
    CHECK(machine.phone_book_is_open);
    for (tick = 1; tick < SCRIPT_PHONE_BOOK_WAITS_FOR_THE_FLASH_TICKS; tick++) {
        CHECK(!script_phone_book_takes_input(&machine));
        press_on_the_pad(INPUT_CROSS);
        CHECK(machine.phone_book_is_open);
    }
    opened_at = machine.tick;
    for (tick = 1; tick < TICKS_THE_LIST_MOVES_IN; tick++) {
        press_on_the_pad(INPUT_CROSS);
        CHECK(!script_phone_book_takes_input(&machine));
        CHECK_INT(machine.tick, opened_at);
    }
    press_on_the_pad(INPUT_CROSS);
    CHECK(script_phone_book_takes_input(&machine));
    CHECK_INT(machine.tick, opened_at + 1);
}

static void test_the_player_picks_any_place_the_book_offers(void)
{
    start_a_scene_the_player_plays(4);
    wait_for_the_book();
    CHECK_INT(machine.phone_book.count, 3);
    CHECK_INT(machine.phone_book.places[0], 1);
    CHECK_INT(machine.phone_book.places[1], 4);
    CHECK_INT(machine.phone_book.places[2], 22);
    CHECK_INT(machine.phone_book.cursor, 1);
    press_on_the_pad(INPUT_DOWN);
    CHECK_INT(machine.phone_book.cursor, 2);
    press_on_the_pad(INPUT_DOWN);
    CHECK_INT(machine.phone_book.cursor, 0);
    press_and_wait_for_the_answer(INPUT_CROSS);
    CHECK(!machine.phone_book_is_open);
    CHECK_INT(machine.phone_book_place, 1);
    CHECK(was_marked("phone_book_answered movie place=1"));
}

static void test_the_list_follows_the_order_the_places_were_learned(void)
{
    words[LEARNED_SECOND_WORD] = 22;
    words[LEARNED_THIRD_WORD] = 4;
    start_a_scene_the_player_plays(4);
    words[LEARNED_SECOND_WORD] = 4;
    words[LEARNED_THIRD_WORD] = 22;
    wait_for_the_book();
    CHECK_INT(machine.phone_book.places[0], 1);
    CHECK_INT(machine.phone_book.places[1], 22);
    CHECK_INT(machine.phone_book.places[2], 4);
    CHECK_INT(machine.phone_book.cursor, 2);
    press_on_the_pad(INPUT_UP);
    press_and_wait_for_the_answer(INPUT_CROSS);
    CHECK_INT(machine.phone_book_place, 22);
}

static void test_the_player_stays_here_with_circle(void)
{
    start_a_scene_the_player_plays(22);
    wait_for_the_book();
    CHECK_INT(machine.phone_book.cursor, 2);
    press_and_wait_for_the_answer(INPUT_CIRCLE);
    CHECK(!machine.phone_book_is_open);
    CHECK_INT(machine.phone_book_place, 0);
    CHECK(was_marked("phone_book_answered cancel place=0"));
}

static void test_a_book_opened_while_held_never_offers_stay_here(void)
{
    int tick;

    start_a_scene_the_player_plays(4);
    script_flags_write(&machine.flags, BOOK_IS_HELD_FLAG, 1);
    for (tick = 0; tick < TICKS_AFTER_THE_BOOK_OPENS && !machine.phone_book_is_open; tick++) {
        press_on_the_pad(0u);
    }
    script_flags_write(&machine.flags, BOOK_IS_HELD_FLAG, 0);
    wait_for_the_book();
    CHECK(!script_phone_book_offers_stay(&machine));
    press_and_wait_for_the_answer(INPUT_CIRCLE);
    CHECK(machine.phone_book_is_open);
    press_and_wait_for_the_answer(INPUT_CROSS);
    CHECK(!machine.phone_book_is_open);
    CHECK_INT(machine.phone_book_place, 22);
}

static void test_the_book_waits_while_the_script_holds_it(void)
{
    start_a_scene_the_player_plays(4);
    wait_for_the_book();
    press_on_the_pad(INPUT_DOWN);
    script_flags_write(&machine.flags, BOOK_IS_HELD_FLAG, 1);
    press_and_wait_for_the_answer(INPUT_CROSS);
    CHECK(machine.phone_book_is_open);
    script_flags_write(&machine.flags, BOOK_IS_HELD_FLAG, 0);
    press_and_wait_for_the_answer(INPUT_CROSS);
    CHECK(!machine.phone_book_is_open);
    CHECK_INT(machine.phone_book_place, 22);
}

static int ticks_until_the_list_answers(void)
{
    int tick;

    for (tick = 0; tick < TICKS_THE_SHOW_MAY_TAKE && machine.phone_book.leave != SCRIPT_PHONE_STAYS_UP; tick++) {
        script_machine_tick(&machine);
    }
    return tick;
}

static void test_the_list_leaves_before_the_answer(void)
{
    struct script_hud_view view;
    unsigned int pressed_at;

    start_a_scene_the_player_plays(4);
    wait_for_the_book();
    press_on_the_pad(INPUT_DOWN);
    CHECK_INT(last_sound, SOUND_CURSOR);
    pressed_at = machine.tick;
    press_on_the_pad(INPUT_CROSS);
    CHECK(machine.phone_book_is_open);
    CHECK(!script_phone_book_takes_input(&machine));
    CHECK_INT(machine.tick, pressed_at);
    CHECK_INT(ticks_until_the_list_answers(), 88);
    CHECK_INT(last_sound, SOUND_CHOSEN);
    CHECK_INT(machine.phone_book_place, 22);
    script_phone_book_fill_view(&machine, &view);
    CHECK_INT(view.phone_wheel.dark_ticks, 30);
    machine.phone_view_is_on = 0;
    script_phone_book_fill_view(&machine, &view);
    CHECK_INT(view.phone_wheel.dark_ticks, 0);
    start_a_scene_the_player_plays(4);
    wait_for_the_book();
    press_on_the_pad(INPUT_CIRCLE);
    CHECK_INT(ticks_until_the_list_answers(), 33);
    CHECK_INT(last_sound, SOUND_BACK);
    script_phone_book_fill_view(&machine, &view);
    CHECK_INT(view.phone_wheel.dark_ticks, 0);
}

static void test_the_place_the_call_comes_from_only_buzzes(void)
{
    struct script_hud_view view;

    start_a_scene_the_player_plays(4);
    wait_for_the_book();
    script_phone_book_fill_view(&machine, &view);
    CHECK_INT(view.phone_wheel.here, 4);
    press_and_wait_for_the_answer(INPUT_CROSS);
    CHECK_INT(last_sound, SOUND_REFUSED);
    CHECK(machine.phone_book_is_open);
    CHECK(script_phone_book_takes_input(&machine));
}

static void check_a_line_waits_for_its_flag(unsigned int place, unsigned int flag)
{
    words[LEARNED_THIRD_WORD] = place;
    start_a_scene_the_player_plays(4);
    words[LEARNED_THIRD_WORD] = 22;
    script_flags_write(&machine.flags, LYNNES_LINE_FLAG, 0);
    wait_for_the_book();
    press_on_the_pad(INPUT_DOWN);
    CHECK_INT(machine.phone_book.places[machine.phone_book.cursor], (int)place);
    press_and_wait_for_the_answer(INPUT_CROSS);
    CHECK_INT(machine.phone_book_place, 0);
    CHECK(machine.phone_book_is_open);
    CHECK(!script_phone_book_takes_input(&machine));
    //* closing the refusal's message lets the world go
    machine.pause_bit = 0;
    wait_for_the_book();
    CHECK_INT(machine.pause_bit, 1);
    CHECK_INT(machine.phone_book.places[machine.phone_book.cursor], (int)place);
    script_flags_write(&machine.flags, flag, 1);
    press_and_wait_for_the_answer(INPUT_CROSS);
    CHECK_INT(machine.phone_book_place, (int)place);
    CHECK(!machine.phone_book_is_open);
}

static void test_three_lines_are_refused_until_the_story_opens_them(void)
{
    check_a_line_waits_for_its_flag(0x0f, 0x1023u);
    check_a_line_waits_for_its_flag(0x16, 0x1024u);
    check_a_line_waits_for_its_flag(0x03, 0x1025u);
}

static void test_a_held_list_flips_its_new_numbers_in_one_by_one(void)
{
    struct script_hud_view view;
    int tick;

    start_a_scene_the_player_plays(4);
    script_flags_write(&machine.flags, BOOK_IS_HELD_FLAG, 1);
    for (tick = 0; tick < TICKS_AFTER_THE_BOOK_OPENS && !machine.phone_book_is_open; tick++) {
        press_on_the_pad(0u);
    }
    for (tick = 0; tick < SCRIPT_PHONE_BOOK_WAITS_FOR_THE_FLASH_TICKS; tick++) {
        press_on_the_pad(0u);
    }
    CHECK_INT(machine.phone_book.new_row_count, 3);
    script_flags_write(&machine.flags, BOOK_IS_HELD_FLAG, 0);
    for (tick = 0; tick < TICKS_THE_SHOW_MAY_TAKE && !machine.phone_book.show_is_over; tick++) {
        script_phone_book_fill_view(&machine, &view);
        CHECK(view.phone_book_is_up);
        CHECK_INT(view.phone_book_count, tick < 150 ? 1 : (tick < 246 ? 2 : 3));
        CHECK_INT(view.phone_book_cursor, view.phone_book_count - 1);
        CHECK_INT(view.phone_wheel.here, 0);
        script_machine_tick(&machine);
    }
    CHECK_INT(tick, 372);
    script_phone_book_fill_view(&machine, &view);
    CHECK_INT(view.phone_wheel.here, 4);
}

static void test_a_turn_past_the_end_only_turns_the_dial(void)
{
    struct script_hud_view view;

    start_a_scene_the_player_plays(22);
    wait_for_the_book();
    press_on_the_pad(INPUT_UP);
    script_phone_book_fill_view(&machine, &view);
    CHECK_INT(view.phone_wheel.scroll_steps, -1);
    CHECK_INT(view.phone_wheel.dial_steps, -1);
    press_on_the_pad(INPUT_DOWN);
    press_on_the_pad(INPUT_DOWN);
    script_phone_book_fill_view(&machine, &view);
    CHECK_INT(view.phone_book_cursor, 0);
    CHECK_INT(view.phone_wheel.scroll_steps, 0);
    CHECK_INT(view.phone_wheel.dial_steps, 1);
}

static void test_the_world_halts_until_the_book_is_answered(void)
{
    int tick;

    start_a_scene_the_player_plays(4);
    for (tick = 0; tick < TICKS_AFTER_THE_BOOK_OPENS && !machine.phone_book_is_open; tick++) {
        press_on_the_pad(0u);
    }
    CHECK(machine.phone_book_is_open);
    CHECK_INT(machine.pause_bit, 1);
    wait_for_the_book();
    CHECK_INT(machine.pause_bit, 1);
    press_and_wait_for_the_answer(INPUT_CIRCLE);
    CHECK_INT(machine.pause_bit, 0);
    start_a_scene_the_player_plays(4);
    wait_for_the_book();
    press_on_the_pad(INPUT_DOWN);
    press_and_wait_for_the_answer(INPUT_CROSS);
    CHECK_INT(machine.pause_bit, 0);
}

static void test_the_book_keeps_the_pad_from_the_ghost(void)
{
    start_a_scene_the_player_plays(4);
    wait_for_the_book();
    press_on_the_pad(INPUT_L);
    CHECK(!machine.soul.is_on);
    CHECK(machine.phone_book_is_open);
}

static void test_the_route_never_picks_a_place_the_book_lacks(void)
{
    start_a_scene_that_opens_the_phone_book_later("step a phone_call tel 13 0 -\n");
    run_ticks(TICKS_BEFORE_THE_BOOK_OPENS + TICKS_AFTER_THE_BOOK_OPENS);
    CHECK(machine.phone_book_is_open);
    CHECK(!was_marked("route_step_done 0:phone_call:tel:13"));
}

static void start_a_traced_call_the_player_plays(unsigned int place)
{
    start_a_scene_the_player_plays(place);
    script_flags_write(&machine.flags, FATE_SECTION_FLAG, 1);
}

static void test_a_book_opened_in_a_fate_section_offers_only_go_there_and_stay_here(void)
{
    start_a_traced_call_the_player_plays(4);
    wait_for_the_book();
    CHECK(machine.phone_book.is_traced);
    CHECK_INT(machine.phone_book.count, SCRIPT_PHONE_TRACE_CHOICES);
    CHECK_INT(machine.phone_book.cursor, SCRIPT_PHONE_TRACE_GO_THERE);
    CHECK_INT(script_phone_book_index_of(&machine, 4), -1);
    CHECK(was_marked("phone_book_opened mode=0 place=4 trace=1"));
}

static void test_a_book_opened_outside_a_fate_section_marks_the_list(void)
{
    start_a_scene_the_player_plays(4);
    wait_for_the_book();
    CHECK(!machine.phone_book.is_traced);
    CHECK(was_marked("phone_book_opened mode=0 place=4 trace=0"));
}

static void test_go_there_in_a_traced_call_keeps_the_place_the_book_had(void)
{
    start_a_traced_call_the_player_plays(4);
    machine.phone_book_place = PLACE_THE_BOOK_HAD;
    wait_for_the_book();
    press_and_wait_for_the_answer(INPUT_CROSS);
    CHECK(!machine.phone_book_is_open);
    CHECK_INT(machine.phone_book_place, PLACE_THE_BOOK_HAD);
    CHECK(was_marked("phone_book_answered movie place=7"));
}

static void test_stay_here_is_the_second_choice_of_a_traced_call(void)
{
    start_a_traced_call_the_player_plays(4);
    wait_for_the_book();
    press_on_the_pad(INPUT_DOWN);
    CHECK_INT(machine.phone_book.cursor, SCRIPT_PHONE_TRACE_STAY_HERE);
    press_and_wait_for_the_answer(INPUT_CROSS);
    CHECK(!machine.phone_book_is_open);
    CHECK_INT(machine.phone_book_place, 0);
    CHECK(was_marked("phone_book_answered cancel place=0"));
    CHECK(!was_marked("phone_book_answered movie place=0"));
}

static void test_circle_stays_here_in_a_traced_call(void)
{
    start_a_traced_call_the_player_plays(4);
    wait_for_the_book();
    press_and_wait_for_the_answer(INPUT_CIRCLE);
    CHECK(!machine.phone_book_is_open);
    CHECK(was_marked("phone_book_answered cancel place=0"));
}

static void test_a_traced_call_reaches_no_other_place(void)
{
    int press;

    start_a_traced_call_the_player_plays(22);
    wait_for_the_book();
    for (press = 0; press < PRESSES_PAST_THE_EDGE; press++) {
        press_on_the_pad(INPUT_DOWN);
    }
    CHECK_INT(machine.phone_book.cursor, SCRIPT_PHONE_TRACE_STAY_HERE);
    for (press = 0; press < PRESSES_PAST_THE_EDGE; press++) {
        press_on_the_pad(INPUT_UP);
    }
    CHECK_INT(machine.phone_book.cursor, SCRIPT_PHONE_TRACE_GO_THERE);
    press_and_wait_for_the_answer(INPUT_CROSS);
    CHECK_INT(machine.phone_book_place, 0);
    CHECK(was_marked("phone_book_answered movie place=0"));
}

static void test_the_fate_flag_is_read_when_the_book_opens(void)
{
    start_a_scene_the_player_plays(4);
    wait_for_the_book();
    script_flags_write(&machine.flags, FATE_SECTION_FLAG, 1);
    press_on_the_pad(0u);
    CHECK(!machine.phone_book.is_traced);
    CHECK_INT(machine.phone_book.count, 3);
    start_a_traced_call_the_player_plays(4);
    wait_for_the_book();
    script_flags_write(&machine.flags, FATE_SECTION_FLAG, 0);
    press_on_the_pad(0u);
    CHECK(machine.phone_book.is_traced);
    CHECK_INT(machine.phone_book.count, SCRIPT_PHONE_TRACE_CHOICES);
}

static void touch_the_screen(float x, float y)
{
    struct input_state frame;

    memset(&frame, 0, sizeof(frame));
    frame.touch_is_down = 1;
    frame.touch_x = x;
    frame.touch_y = y;
    script_input_frame(&route_input, &machine, &frame);
    script_machine_tick(&machine);
    wait_until_the_list_answers();
}

static int find_the_choice_on_screen(int choice, float *x, float *y)
{
    int scan_x;
    int scan_y;

    for (scan_y = 0; scan_y < RENDERER_HEIGHT; scan_y = scan_y + TOUCH_SCAN_STEP) {
        for (scan_x = 0; scan_x < RENDERER_WIDTH; scan_x = scan_x + TOUCH_SCAN_STEP) {
            if (script_ui_view_phone_choice_at((float)scan_x, (float)scan_y) == choice) {
                *x = (float)scan_x;
                *y = (float)scan_y;
                return 1;
            }
        }
    }
    return 0;
}

static void test_tapping_stay_here_chooses_it(void)
{
    float go_x;
    float go_y;
    float stay_x;
    float stay_y;

    start_a_traced_call_the_player_plays(4);
    wait_for_the_book();
    press_on_the_pad(0u);
    CHECK(find_the_choice_on_screen(SCRIPT_PHONE_TRACE_GO_THERE, &go_x, &go_y));
    CHECK(find_the_choice_on_screen(SCRIPT_PHONE_TRACE_STAY_HERE, &stay_x, &stay_y));
    CHECK(stay_y > go_y);
    touch_the_screen(stay_x, stay_y);
    CHECK(!machine.phone_book_is_open);
    CHECK(was_marked("phone_book_answered cancel place=0"));
}

static void test_tapping_go_there_chooses_it(void)
{
    float x;
    float y;

    start_a_traced_call_the_player_plays(4);
    wait_for_the_book();
    press_on_the_pad(INPUT_DOWN);
    CHECK(find_the_choice_on_screen(SCRIPT_PHONE_TRACE_GO_THERE, &x, &y));
    touch_the_screen(x, y);
    CHECK(!machine.phone_book_is_open);
    CHECK(was_marked("phone_book_answered movie place=0"));
}

static void test_the_list_takes_no_tap(void)
{
    float x;
    float y;

    start_a_scene_the_player_plays(4);
    wait_for_the_book();
    press_on_the_pad(0u);
    CHECK(!find_the_choice_on_screen(SCRIPT_PHONE_TRACE_GO_THERE, &x, &y));
    touch_the_screen((float)RENDERER_WIDTH / 2.0f, (float)RENDERER_HEIGHT / 2.0f);
    CHECK(machine.phone_book_is_open);
}

static void start_a_traced_call_the_route_answers(const char *step_line)
{
    start_a_scene_that_opens_the_phone_book_later(step_line);
    script_flags_write(&machine.flags, FATE_SECTION_FLAG, 1);
}

static void test_the_route_answers_a_traced_call_without_a_place(void)
{
    start_a_traced_call_the_route_answers("step a phone_call tel 0 0 -\n");
    run_ticks(TICKS_BEFORE_THE_BOOK_OPENS + TICKS_AFTER_THE_BOOK_OPENS);
    CHECK(was_marked("route_step_done 0:phone_call:tel:0"));
    CHECK(was_marked("phone_book_answered movie place=0"));
    CHECK(!was_marked("route_place_in_traced_call 0:phone_call:tel:0"));
}

static void test_the_route_stays_here_in_a_traced_call(void)
{
    start_a_traced_call_the_route_answers("step a phone_stay tel 0 0 -\n");
    run_ticks(TICKS_BEFORE_THE_BOOK_OPENS + TICKS_AFTER_THE_BOOK_OPENS);
    CHECK(was_marked("route_step_done 0:phone_stay:tel:0"));
    CHECK(was_marked("phone_book_answered cancel place=0"));
}

static void test_a_route_place_in_a_traced_call_is_marked(void)
{
    start_a_traced_call_the_route_answers("step a phone_call tel 4 0 -\n");
    run_ticks(TICKS_BEFORE_THE_BOOK_OPENS + TICKS_AFTER_THE_BOOK_OPENS);
    CHECK(was_marked("route_step_done 0:phone_call:tel:4"));
    CHECK(was_marked("route_place_in_traced_call 0:phone_call:tel:4"));
    CHECK_INT(machine.phone_book_place, 0);
}

static void test_a_route_place_in_a_listed_call_is_not_marked(void)
{
    start_a_scene_that_opens_the_phone_book_later("step a phone_call tel 4 0 -\n");
    run_ticks(TICKS_BEFORE_THE_BOOK_OPENS + TICKS_AFTER_THE_BOOK_OPENS);
    CHECK(was_marked("route_step_done 0:phone_call:tel:4"));
    CHECK(!was_marked("route_place_in_traced_call 0:phone_call:tel:4"));
}

int main(void)
{
    test_the_book_stays_shut_until_the_flash_has_its_picture();
    test_go_there_waits_for_the_phone_book_to_open();
    test_stay_here_answers_the_phone_book_without_picking_a_place();
    test_a_book_opened_long_after_the_step_is_still_answered();
    test_the_player_picks_any_place_the_book_offers();
    test_the_list_follows_the_order_the_places_were_learned();
    test_the_player_stays_here_with_circle();
    test_a_book_opened_while_held_never_offers_stay_here();
    test_the_book_waits_while_the_script_holds_it();
    test_the_list_leaves_before_the_answer();
    test_the_place_the_call_comes_from_only_buzzes();
    test_three_lines_are_refused_until_the_story_opens_them();
    test_a_held_list_flips_its_new_numbers_in_one_by_one();
    test_a_turn_past_the_end_only_turns_the_dial();
    test_the_world_halts_until_the_book_is_answered();
    test_the_book_keeps_the_pad_from_the_ghost();
    test_the_route_never_picks_a_place_the_book_lacks();
    test_a_book_opened_in_a_fate_section_offers_only_go_there_and_stay_here();
    test_a_book_opened_outside_a_fate_section_marks_the_list();
    test_go_there_in_a_traced_call_keeps_the_place_the_book_had();
    test_stay_here_is_the_second_choice_of_a_traced_call();
    test_circle_stays_here_in_a_traced_call();
    test_a_traced_call_reaches_no_other_place();
    test_the_fate_flag_is_read_when_the_book_opens();
    test_tapping_stay_here_chooses_it();
    test_tapping_go_there_chooses_it();
    test_the_list_takes_no_tap();
    test_the_route_answers_a_traced_call_without_a_place();
    test_the_route_stays_here_in_a_traced_call();
    test_a_route_place_in_a_traced_call_is_marked();
    test_a_route_place_in_a_listed_call_is_not_marked();
    return test_finish("unit/phone_book");
}
