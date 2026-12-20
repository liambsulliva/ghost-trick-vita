#include <stdio.h>
#include <string.h>
#include "script_file.h"
#include "script_machine.h"
#include "script_talk.h"
#include "test_support.h"

#define WORD_MAX 32
#define TICKS_TO_OPEN 40
#define WHITE_OUT_OP 0xe
#define WHITE_OUT_FRAMES 4
#define NATIVE_WHITE 16

static struct script_machine machine;
static struct script_talk_book book;
static unsigned char scene[SCRIPT_FILE_HEADER_SIZE + 256];

static const char strings[] = "\0\0talk_flash\0talk_quake\0talk_plain\0talk_old_row\0talk_hidden\0talk_cues\0talk_bang\0talk_shout\0talk_no_delay\0";

static struct script_talk_view last_view;

static void on_talk_changed(const struct script_talk_view *view)
{
    last_view = *view;
}

static int window_x;
static int window_y;
static int plate_is_up;
static float plate_white;

static void on_talk_window_shaken(int x, int y)
{
    window_x = x;
    window_y = y;
}

static void on_talk_plate_changed(int is_up, float white)
{
    plate_is_up = is_up;
    plate_white = white;
}

static const struct script_outputs outputs = {
    .talk_changed = on_talk_changed,
    .talk_window_shaken = on_talk_window_shaken,
    .talk_plate_changed = on_talk_plate_changed
};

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

static void white_out_then_talk(const char *label)
{
    static const char book_text[] =
        "glyph 0 0 8 8 0 0 8\n"
        "talk talk_flash\n"
        "page - 0 0 0 0 1 0 1 0 0\n"
        "line 0 0 3 0 0 0\n"
        "talk talk_quake\n"
        "page - 0 0 0 0 1 0 0 2 30\n"
        "line 0 0 3 0 0 0\n"
        "talk talk_plain\n"
        "page - 0 0 0 0 1 0 0 0 0\n"
        "line 0 0 3 0 0 0\n"
        "talk talk_old_row\n"
        "page - 0 0 0 0 1 0\n"
        "line 0 0 3 0 0 0\n"
        "talk talk_hidden\n"
        "page - 0 0 0 4 1 0 0 0 0 0 0 1\n"
        "cue 0 5 0\n"
        "line 0 0 3 0 0 0\n"
        "page - 0 0 0 0 0 0 0 0 0 0 0 -1\n"
        "talk talk_cues\n"
        "page - 0 0 0 4 1 0 0 0 0 0 0 0\n"
        "cue 2 4 1\n"
        "line 0 0 4 0 0 0 0\n"
        "page - 0 0 0 0 1 0 0 0 0 0 0 0\n"
        "line 0 0 2 0 0\n"
        "talk talk_bang\n"
        "page - 0 0 0 4 1 0 0 1 40 0 0 0 1 120\n"
        "cue 1 120 0\n"
        "cue 1 30 2\n"
        "line 0 0 1 0\n"
        "talk talk_shout\n"
        "page - 0 0 0 0 1 0 0 0 0 0 0 0 0 0 1\n"
        "cue 4 0 1\n"
        "line 0 0 8 0 0 0 0 0 0 0 0\n"
        "talk talk_no_delay\n"
        "page - 0 0 0 0 1 0 0 0 0 0 0 0 0 0 2\n"
        "cue 4 9 0\n"
        "line 0 0 8 0 0 0 0 0 0 0 0\n";
    unsigned int words[WORD_MAX];
    unsigned int count;

    count = 0;
    words[count++] = WHITE_OUT_OP;
    words[count++] = WHITE_OUT_FRAMES;
    words[count++] = 0x2f;
    words[count++] = 10;
    words[count++] = 0x37;
    words[count++] = offset_of(label);
    words[count++] = 0;
    words[count++] = 0x39;
    words[count++] = 0x2f;
    words[count++] = 6000;
    words[count++] = 0x0;
    memset(&last_view, 0, sizeof(last_view));
    window_x = 0;
    window_y = 0;
    plate_is_up = 0;
    CHECK(script_talk_book_parse(book_text, sizeof(book_text) - 1, &book));
    script_machine_init(&machine, &outputs, SCRIPT_TIMING_REMASTER, NULL);
    machine.talk_book = &book;
    CHECK(script_machine_add_source(&machine, "a", scene, make_script(words, count), NULL));
    CHECK(script_machine_start(&machine, "a"));
}

static void run_ticks(int ticks)
{
    int tick;

    for (tick = 0; tick < ticks; tick++) {
        script_machine_tick(&machine);
    }
}

static void test_a_page_that_flashes_brings_a_white_screen_back(void)
{
    white_out_then_talk("talk_flash");
    run_ticks(10);
    CHECK_INT(machine.brightness, NATIVE_WHITE);
    run_ticks(TICKS_TO_OPEN);
    CHECK_INT(machine.talk.phase != SCRIPT_TALK_CLOSED, 1);
    CHECK_INT(machine.brightness, 0);
}

static void test_a_page_with_no_flash_leaves_a_white_screen_white(void)
{
    white_out_then_talk("talk_plain");
    run_ticks(10 + TICKS_TO_OPEN);
    CHECK_INT(machine.brightness, NATIVE_WHITE);
}

static void test_a_page_that_quakes_shakes_the_screen_for_its_frames(void)
{
    int tick;
    int shook;

    white_out_then_talk("talk_quake");
    shook = 0;
    for (tick = 0; tick < 10 + TICKS_TO_OPEN; tick++) {
        script_machine_tick(&machine);
        if (machine.shake_ticks_left > 0) {
            shook = 1;
            CHECK_INT(machine.shake_level, 2);
            CHECK(machine.shake_ticks_left <= 30);
        }
    }
    CHECK(shook);
    run_ticks(40);
    CHECK_INT(machine.shake_ticks_left, 0);
}

static void test_a_page_row_baked_before_the_effects_still_reads(void)
{
    white_out_then_talk("talk_old_row");
    run_ticks(10 + TICKS_TO_OPEN);
    CHECK_INT(machine.talk.phase != SCRIPT_TALK_CLOSED, 1);
    CHECK_INT(machine.shake_ticks_left, 0);
    CHECK_INT(machine.brightness, NATIVE_WHITE);
}

static void test_a_hidden_box_stays_hidden_for_its_cues_and_throughout(void)
{
    white_out_then_talk("talk_hidden");
    run_ticks(10);
    while (machine.talk.phase != SCRIPT_TALK_REVEALING) {
        script_machine_tick(&machine);
    }
    CHECK_INT(last_view.box_is_hidden, 1);
    run_ticks(6);
    CHECK_INT(machine.talk.page_index, 0);
    CHECK_INT(last_view.box_is_hidden, 0);
    run_ticks(30);
    CHECK_INT(machine.talk.page_index, 1);
    CHECK_INT(last_view.box_is_hidden, 1);
}

static void test_a_mid_page_cue_holds_text_flashes_and_turns_by_itself(void)
{
    int tick;
    int held_at_two;

    white_out_then_talk("talk_cues");
    run_ticks(10);
    held_at_two = 0;
    for (tick = 0; tick < 60; tick++) {
        script_machine_tick(&machine);
        if (machine.talk.page_index == 0 && machine.talk.phase == SCRIPT_TALK_REVEALING && machine.talk.glyphs_shown == 2 && machine.talk.cue_ticks > 0) {
            held_at_two = 1;
        }
    }
    CHECK(held_at_two);
    CHECK_INT(machine.brightness, 0);
    CHECK_INT(machine.talk.page_index, 1);
}

static void run_until_the_page_reveals(void)
{
    run_ticks(10);
    while (machine.talk.phase != SCRIPT_TALK_REVEALING) {
        script_machine_tick(&machine);
    }
}

static void test_the_bang_page_shakes_its_box_and_fades_to_black(void)
{
    int tick;
    int box_moved;

    white_out_then_talk("talk_bang");
    run_until_the_page_reveals();
    CHECK_INT(plate_is_up, 1);
    CHECK(plate_white > 0.9f);
    box_moved = 0;
    for (tick = 0; tick < 60; tick++) {
        script_machine_tick(&machine);
        box_moved = box_moved || window_x != 0 || window_y != 0;
        CHECK_INT(window_x, machine.shake_offset_x);
        CHECK_INT(window_y, machine.shake_offset_y);
    }
    CHECK(box_moved);
    CHECK_INT(window_x, 0);
    CHECK(plate_white > 0.4f && plate_white < 0.6f);
    run_ticks(62);
    CHECK_INT(plate_is_up, 1);
    CHECK(plate_white == 0.0f);
    script_fades_add(&machine, NULL, 1, 1);
    run_ticks(3);
    CHECK_INT(plate_is_up, 0);
}

static void test_the_text_fades_away_before_the_box_closes(void)
{
    int tick;
    int half_gone;

    white_out_then_talk("talk_bang");
    run_until_the_page_reveals();
    run_ticks(110);
    CHECK(last_view.text_alpha == 1.0f);
    half_gone = 0;
    for (tick = 0; tick < 60 && machine.talk.phase == SCRIPT_TALK_REVEALING; tick++) {
        half_gone = half_gone || (last_view.text_alpha > 0.4f && last_view.text_alpha < 0.6f);
        script_machine_tick(&machine);
    }
    CHECK(half_gone);
    CHECK_INT(machine.talk.phase, SCRIPT_TALK_CLOSING);
    CHECK(last_view.text_alpha == 0.0f);
}

static void test_text_skipped_by_a_press_stays_gone(void)
{
    white_out_then_talk("talk_bang");
    run_until_the_page_reveals();
    run_ticks(20);
    machine.talk.press_is_pending = 1;
    run_ticks(3);
    CHECK_INT(machine.talk.phase, SCRIPT_TALK_CLOSING);
    CHECK(last_view.text_alpha == 0.0f);
}

static void test_a_plain_quake_leaves_the_box_still(void)
{
    int tick;

    white_out_then_talk("talk_quake");
    for (tick = 0; tick < 10 + TICKS_TO_OPEN; tick++) {
        script_machine_tick(&machine);
        CHECK_INT(window_x, 0);
        CHECK_INT(window_y, 0);
    }
}

static void test_a_shout_shows_at_once_and_its_letters_still_take_their_time(void)
{
    white_out_then_talk("talk_shout");
    run_until_the_page_reveals();
    CHECK_INT(last_view.glyphs_shown, 0);
    while (machine.talk.glyphs_shown == 0) {
        script_machine_tick(&machine);
    }
    CHECK(machine.talk.glyphs_shown < 4);
    CHECK_INT(last_view.glyphs_shown, 8);
    CHECK_INT(machine.brightness, NATIVE_WHITE);
    CHECK_INT(machine.talk.phase, SCRIPT_TALK_REVEALING);
    run_ticks(30);
    CHECK_INT(machine.talk.phase, SCRIPT_TALK_WAITING);
    CHECK_INT(machine.brightness, 0);
}

static void test_text_with_no_delay_shows_up_to_the_next_wait_in_one_step(void)
{
    white_out_then_talk("talk_no_delay");
    run_until_the_page_reveals();
    while (machine.talk.glyphs_shown == 0) {
        script_machine_tick(&machine);
    }
    CHECK_INT(last_view.glyphs_shown, 4);
    run_ticks(12);
    CHECK_INT(last_view.glyphs_shown, 8);
    CHECK_INT(machine.talk.phase, SCRIPT_TALK_WAITING);
}

static void test_a_script_with_its_own_words_opens_its_own_talk(void)
{
    static const char book_text[] =
        "glyph 0 0 8 8 0 0 8\n"
        "talk dog_talk\npage - 0 0 0 0 1 0 0 0 0\nline 0 0 1 0\n"
        "talk dog_talk-st06_game004\npage - 0 0 0 0 1 0 0 0 0\nline 0 0 2 0 0\n";

    CHECK(script_talk_book_parse(book_text, sizeof(book_text) - 1, &book));
    script_machine_init(&machine, &outputs, SCRIPT_TIMING_REMASTER, NULL);
    machine.talk_book = &book;
    machine.scene_name = "st06-st06_game004_Expand";
    script_talk_open(&machine, "dog_talk");
    CHECK(machine.talk.message == &book.messages[1]);
    machine.scene_name = "st06-st06_game001_Expand";
    script_talk_open(&machine, "dog_talk");
    CHECK(machine.talk.message == &book.messages[0]);
}

int main(void)
{
    test_a_script_with_its_own_words_opens_its_own_talk();
    test_a_page_that_flashes_brings_a_white_screen_back();
    test_a_page_with_no_flash_leaves_a_white_screen_white();
    test_a_page_that_quakes_shakes_the_screen_for_its_frames();
    test_a_page_row_baked_before_the_effects_still_reads();
    test_a_hidden_box_stays_hidden_for_its_cues_and_throughout();
    test_a_mid_page_cue_holds_text_flashes_and_turns_by_itself();
    test_the_bang_page_shakes_its_box_and_fades_to_black();
    test_the_text_fades_away_before_the_box_closes();
    test_text_skipped_by_a_press_stays_gone();
    test_a_plain_quake_leaves_the_box_still();
    test_a_shout_shows_at_once_and_its_letters_still_take_their_time();
    test_text_with_no_delay_shows_up_to_the_next_wait_in_one_step();
    return test_finish("unit/talk_page_effects");
}
