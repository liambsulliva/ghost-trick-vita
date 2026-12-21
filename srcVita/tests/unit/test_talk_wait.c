#include <stdio.h>
#include <string.h>
#include "input.h"
#include "script_file.h"
#include "script_input.h"
#include "script_machine.h"
#include "script_talk.h"
#include "test_support.h"

#define WORD_MAX 40
#define SHOWN_FLAG 7
#define ADDRESS_OF(index) (SCRIPT_FILE_HEADER_SIZE + (index) * 2)
#define TICKS_TO_REVEAL 120

static struct script_machine machine;
static struct script_talk_book book;
static int early_closes;
static unsigned char scene[SCRIPT_FILE_HEADER_SIZE + 256];

static const char strings[] = "\0\0talk_paused_end\0talk_press_end\0talk_long\0talk_held_end\0talk_two_pages\0GameApp\0Message\0Forward\0*\0thing\0EVENT\0free\0held\0";

static const struct script_outputs outputs = { 0 };

static unsigned int offset_of(const char *text)
{
    unsigned int offset;

    for (offset = 0; offset < sizeof(strings) - 1; offset++) {
        if (strcmp(&strings[offset], text) == 0) {
            return offset;
        }
    }
    return 0;
}

static void put_u16(unsigned char *at, unsigned int value)
{
    at[0] = (unsigned char)(value & 0xffu);
    at[1] = (unsigned char)(value >> 8);
}

static unsigned int make_script(const unsigned int *words, unsigned int word_count)
{
    unsigned int index;
    unsigned int code_size;

    memset(scene, 0, sizeof(scene));
    memcpy(scene, "1LMG", 4);
    code_size = word_count * 2;
    put_u16(&scene[0x08], code_size);
    put_u16(&scene[0x0c], sizeof(strings) - 1);
    for (index = 0; index < word_count; index++) {
        put_u16(&scene[SCRIPT_FILE_HEADER_SIZE + 2 * index], words[index]);
    }
    memcpy(&scene[SCRIPT_FILE_HEADER_SIZE + code_size], strings, sizeof(strings) - 1);
    return SCRIPT_FILE_HEADER_SIZE + code_size + sizeof(strings) - 1;
}

static void start_talks_then_set_a_flag(const char *label, const char *label_on_top)
{
    static const char book_text[] =
        "glyph 0 0 8 8 0 0 8\n"
        "talk talk_paused_end\n"
        "page - 0 0 0 2 1 0\n"
        "line 0 0 3 0 0 0\n"
        "talk talk_press_end\n"
        "page - 0 0 0 0 1 0\n"
        "line 0 0 3 0 0 0\n"
        "talk talk_long\n"
        "page - 0 0 0 0 1 0\n"
        "line 0 0 24 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0\n"
        "talk talk_held_end\n"
        "page - 0 0 0 3 1 0\n"
        "line 0 0 3 0 0 0\n"
        "talk talk_two_pages\n"
        "page - 0 0 0 0 1 0\n"
        "line 0 0 3 0 0 0\n"
        "page - 0 0 0 0 1 0\n"
        "line 0 0 3 0 0 0\n";
    unsigned int words[WORD_MAX];
    unsigned int count;

    count = 0;
    words[count++] = 0x37;
    words[count++] = offset_of(label);
    words[count++] = 0;
    if (label_on_top != NULL) {
        words[count++] = 0x37;
        words[count++] = offset_of(label_on_top);
        words[count++] = 0;
    }
    words[count++] = 0x39;
    words[count++] = 0x61;
    words[count++] = SHOWN_FLAG;
    words[count++] = 0;
    words[count++] = 0x2f;
    words[count++] = 6000;
    words[count++] = 0x0;
    CHECK(script_talk_book_parse(book_text, sizeof(book_text) - 1, &book));
    script_machine_init(&machine, &outputs, SCRIPT_TIMING_REMASTER, NULL);
    machine.talk_book = &book;
    CHECK(script_machine_add_source(&machine, "a", scene, make_script(words, count), NULL));
    CHECK(script_machine_start(&machine, "a"));
}

static void start_talk_then_set_a_flag(const char *label)
{
    start_talks_then_set_a_flag(label, NULL);
}

static void run_ticks(int ticks)
{
    int tick;

    for (tick = 0; tick < ticks; tick++) {
        script_machine_tick(&machine);
    }
}

static int flag_is_set(unsigned int flag)
{
    int value;

    return script_flags_read_known(&machine.flags, flag, &value) && value;
}

static void test_a_message_paused_on_its_last_page_holds_the_script_until_it_closes(void)
{
    start_talk_then_set_a_flag("talk_paused_end");
    run_ticks(TICKS_TO_REVEAL);
    CHECK_INT(machine.talk.phase, SCRIPT_TALK_WAITING);
    CHECK_INT(machine.pause_bit, 0);
    CHECK(!flag_is_set(SHOWN_FLAG));
    script_talk_note_forward(&machine);
    run_ticks(5);
    CHECK_INT(machine.talk_is_open, 1);
    CHECK(!flag_is_set(SHOWN_FLAG));
    run_ticks(20);
    CHECK_INT(machine.talk_is_open, 0);
    CHECK(flag_is_set(SHOWN_FLAG));
}

static void on_mark(const char *what, const char *name)
{
    (void)name;
    early_closes = early_closes + (strcmp(what, "talk_closed_early") == 0);
}

static const struct script_outputs marking_outputs = { .marked = on_mark };

//* the last page of a tutorial talk, a Forward, then the next lesson, as st01_game000 does after the crossing gate
static void run_two_talks(int waits_for_the_first, unsigned int ticks_between)
{
    unsigned int words[WORD_MAX];
    unsigned int count;

    count = 0;
    words[count++] = 0x37;
    words[count++] = offset_of("talk_paused_end");
    words[count++] = 0;
    words[count++] = 0x2f;
    words[count++] = TICKS_TO_REVEAL;
    words[count++] = 0x1d;
    words[count++] = offset_of("GameApp");
    words[count++] = offset_of("Message");
    words[count++] = offset_of("Forward");
    if (waits_for_the_first) {
        words[count++] = 0x39;
    }
    words[count++] = 0x2f;
    words[count++] = ticks_between;
    words[count++] = 0x37;
    words[count++] = offset_of("talk_two_pages");
    words[count++] = 0;
    words[count++] = 0x2f;
    words[count++] = 6000;
    words[count++] = 0x0;
    early_closes = 0;
    script_machine_init(&machine, &marking_outputs, SCRIPT_TIMING_REMASTER, NULL);
    machine.talk_book = &book;
    CHECK(script_machine_add_source(&machine, "a", scene, make_script(words, count), NULL));
    CHECK(script_machine_start(&machine, "a"));
    run_ticks(2 * TICKS_TO_REVEAL + 40);
}

static void check_the_second_talk_is_up(void)
{
    CHECK_INT(machine.talk_is_open, 1);
    CHECK(machine.talk.message != NULL && strcmp(machine.talk.message->label, "talk_two_pages") == 0);
    CHECK_INT(machine.talk.page_index, 0);
    CHECK_INT(machine.talk.phase, SCRIPT_TALK_WAITING);
    CHECK_INT(early_closes, 0);
}

static void test_the_close_of_one_talk_leaves_the_next_one_open(void)
{
    run_two_talks(1, 10);
    check_the_second_talk_is_up();
    run_two_talks(0, 10);
    check_the_second_talk_is_up();
}

static void test_a_talk_that_closes_before_its_last_page_is_marked(void)
{
    run_two_talks(1, 10);
    machine.talk_close_at = machine.tick + 1;
    run_ticks(3);
    CHECK_INT(early_closes, 1);
    run_two_talks(1, 10);
    script_talk_close_now(&machine);
    run_ticks(3);
    CHECK_INT(machine.talk_is_open, 0);
    CHECK_INT(early_closes, 0);
}

static void test_a_page_that_ends_on_a_press_holds_the_script(void)
{
    start_talk_then_set_a_flag("talk_press_end");
    run_ticks(TICKS_TO_REVEAL);
    CHECK_INT(machine.talk.phase, SCRIPT_TALK_WAITING);
    CHECK(script_talk_holds_the_script(&machine));
    CHECK(!flag_is_set(SHOWN_FLAG));
}

static int ticks_revealing_at(enum script_text_speed speed)
{
    int tick;
    int revealing;

    start_talk_then_set_a_flag("talk_long");
    machine.text_speed = speed;
    revealing = 0;
    for (tick = 0; tick < 300; tick++) {
        script_machine_tick(&machine);
        revealing = revealing + (machine.talk.phase == SCRIPT_TALK_REVEALING);
    }
    CHECK_INT(machine.talk.phase, SCRIPT_TALK_WAITING);
    CHECK_INT(machine.talk.glyphs_shown, 24);
    return revealing;
}

static void test_text_speed_halves_or_doubles_the_glyphs_shown_each_tick(void)
{
    int normal;

    normal = ticks_revealing_at(SCRIPT_TEXT_NORMAL);
    CHECK(normal >= 23 && normal <= 25);
    CHECK_INT(ticks_revealing_at(SCRIPT_TEXT_SLOW), 2 * normal);
    CHECK_INT(ticks_revealing_at(SCRIPT_TEXT_FAST), normal / 2);
}

static int ticks_until_closed(const char *label, unsigned int held, unsigned int pressed_once_at)
{
    static struct script_input pad;
    struct input_state frame;
    int tick;

    start_talk_then_set_a_flag(label);
    memset(&pad, 0, sizeof(pad));
    memset(&frame, 0, sizeof(frame));
    frame.held = held;
    for (tick = 0; tick < 600 && !flag_is_set(SHOWN_FLAG); tick++) {
        frame.pressed = (unsigned int)tick == pressed_once_at ? INPUT_CROSS : 0u;
        script_input_frame(&pad, &machine, &frame);
        script_machine_tick(&machine);
    }
    return tick;
}

static int ticks_until_the_talk_closes(unsigned int held)
{
    return ticks_until_closed("talk_long", held, 600u);
}

static void test_a_line_that_closes_after_a_hold_also_closes_on_a_press_or_held_circle(void)
{
    int waited;
    int pressed;

    waited = ticks_until_closed("talk_held_end", 0u, 600u);
    CHECK(waited < 600);
    CHECK(waited > 90);
    pressed = ticks_until_closed("talk_held_end", 0u, 40u);
    CHECK(pressed < waited - 30);
    CHECK(ticks_until_closed("talk_held_end", INPUT_CIRCLE, 600u) < waited - 30);
}

static void test_holding_circle_finishes_and_closes_talk_as_fast_as_it_can(void)
{
    int held;

    CHECK_INT(ticks_until_the_talk_closes(0), 600);
    held = ticks_until_the_talk_closes(INPUT_CIRCLE);
    CHECK(held < 40);
    CHECK_INT(ticks_until_the_talk_closes(INPUT_CROSS), 600);
}

static void test_a_message_the_set_lacks_never_holds_the_script(void)
{
    static const char *const opened_first[] = { "*", "talk_paused_end", "talk_press_end", "talk_long", "talk_held_end" };
    unsigned int index;

    for (index = 0; index < sizeof(opened_first) / sizeof(opened_first[0]); index++) {
        start_talks_then_set_a_flag(opened_first[index], "*");
        run_ticks(TICKS_TO_REVEAL);
        CHECK(flag_is_set(SHOWN_FLAG));
        CHECK_INT(machine.talk_is_open, 0);
        CHECK_INT(machine.pause_bit, 0);
    }
}

static int talk_opened_by_event_leaves_the_mark_on(const char *event)
{
    script_machine_send(&machine, "thing", "EVENT", event);
    run_ticks(10);
    CHECK_INT(machine.talk_is_open, 1);
    return machine.talk.leaves_the_mark_on;
}

//* st01_game001 switches to free running in the act that opens the cot lesson, the only talk that leaves the mark on
static void test_only_an_act_that_asked_to_run_free_leaves_the_mark_on(void)
{
    const unsigned int words[] = {
        0x16, 0x22, ADDRESS_OF(37), 0, offset_of("thing"),
        0x81, 0x72, 0x5a39,
        0x19, 0x22, ADDRESS_OF(35), 0, offset_of("thing"),
        0x1a, 0x22, ADDRESS_OF(24), 0, offset_of("EVENT"), offset_of("free"),
        0x20,
        0x37, offset_of("talk_press_end"), 0,
        0x113,
        0x1a, 0x22, ADDRESS_OF(35), 0, offset_of("EVENT"), offset_of("held"),
        0x37, offset_of("talk_two_pages"), 0,
        0x20,
        0x113,
        0x112,
        0x0,
        0x0,
    };

    start_talk_then_set_a_flag("talk_press_end");
    script_machine_init(&machine, &outputs, SCRIPT_TIMING_REMASTER, NULL);
    machine.talk_book = &book;
    CHECK(script_machine_add_source(&machine, "a", scene, make_script(words, sizeof(words) / sizeof(words[0])), NULL));
    CHECK(script_machine_start(&machine, "a"));
    run_ticks(10);
    CHECK_INT(talk_opened_by_event_leaves_the_mark_on("free"), 1);
    CHECK_INT(talk_opened_by_event_leaves_the_mark_on("held"), 0);
    CHECK_INT(talk_opened_by_event_leaves_the_mark_on("held"), 0);
    CHECK_INT(talk_opened_by_event_leaves_the_mark_on("free"), 1);
}

int main(void)
{
    test_only_an_act_that_asked_to_run_free_leaves_the_mark_on();
    test_a_message_paused_on_its_last_page_holds_the_script_until_it_closes();
    test_the_close_of_one_talk_leaves_the_next_one_open();
    test_a_talk_that_closes_before_its_last_page_is_marked();
    test_a_message_the_set_lacks_never_holds_the_script();
    test_a_page_that_ends_on_a_press_holds_the_script();
    test_text_speed_halves_or_doubles_the_glyphs_shown_each_tick();
    test_holding_circle_finishes_and_closes_talk_as_fast_as_it_can();
    test_a_line_that_closes_after_a_hold_also_closes_on_a_press_or_held_circle();
    return test_finish("unit/talk_wait");
}
