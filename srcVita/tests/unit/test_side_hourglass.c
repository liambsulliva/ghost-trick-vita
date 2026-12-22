#include <string.h>
#include "script_file.h"
#include "script_flags.h"
#include "script_machine.h"
#include "test_support.h"

#define FATE_SECTION_FLAG 0x1020u
#define OP_OBJECT 0x16
#define OP_JUMP 0x22
#define OP_WAIT 0x2f
#define OP_FLAG_ON 0x61
#define OP_NORMAL_PLAY 0x67
#define OP_DEMO 0x68
#define OP_CHAPTER_END_SAVE 0xef
#define OP_ROLLBACK_ON 0xfe
#define OP_FATE_FULL 0x102
#define OP_FATE_SET 0x103
#define OP_FATE_DOWN 0x105
#define LONG_WAIT_TICKS 60000
#define SETTLE_TICKS 4
#define SCENE_CHANGE_TICKS 30
#define TIME_LEAP_TICKS 600
#define FULL_LEVEL 5
#define SCENE_WORD_MAX 32
#define PHONE_BORDER_EFFECT 48
#define WORDS_BEFORE_THE_RUNNER_GOES_ON 11

static struct script_machine machine;
static struct script_hud_view seen;
static unsigned char first_scene[SCRIPT_FILE_HEADER_SIZE + SCENE_WORD_MAX * 2 + 2];
static unsigned char root_scene[SCRIPT_FILE_HEADER_SIZE + SCENE_WORD_MAX * 2 + 2];
static unsigned char second_scene[SCRIPT_FILE_HEADER_SIZE + SCENE_WORD_MAX * 2 + 2];

static void on_hud(const struct script_hud_view *view)
{
    seen = *view;
}

static const struct script_outputs outputs = { .hud_changed = on_hud };

static void put_u16(unsigned char *at, unsigned int value)
{
    at[0] = (unsigned char)(value & 0xffu);
    at[1] = (unsigned char)(value >> 8);
}

static void add_scene(const char *name, unsigned char *bytes, const unsigned int *words, unsigned int word_count)
{
    unsigned int index;

    CHECK(word_count <= SCENE_WORD_MAX);
    memset(bytes, 0, SCRIPT_FILE_HEADER_SIZE + SCENE_WORD_MAX * 2 + 2);
    memcpy(bytes, "1LMG", 4);
    put_u16(&bytes[0x08], word_count * 2);
    put_u16(&bytes[0x0c], 2);
    for (index = 0; index < word_count; index++) {
        put_u16(&bytes[SCRIPT_FILE_HEADER_SIZE + 2 * index], words[index]);
    }
    CHECK(script_machine_add_source(&machine, name, bytes, SCRIPT_FILE_HEADER_SIZE + word_count * 2 + 2, NULL));
}

static void run_ticks(int ticks)
{
    int tick;

    for (tick = 0; tick < ticks; tick++) {
        script_machine_tick(&machine);
    }
}

static void start_a_rescue(const unsigned int *words, unsigned int word_count, int level)
{
    memset(&seen, 0, sizeof(seen));
    script_machine_init(&machine, &outputs, SCRIPT_TIMING_REMASTER, NULL);
    script_flags_write(&machine.flags, FATE_SECTION_FLAG, 1);
    script_soul_set_fate_level(&machine, level);
    add_scene("scene", first_scene, words, word_count);
    CHECK(script_machine_start(&machine, "scene"));
    run_ticks(SETTLE_TICKS);
}

static void check_only_the_label_shows(void)
{
    CHECK(seen.side_is_on);
    CHECK(!seen.side_hourglass_is_out);
}

static void check_the_hourglass_shows_at(int level)
{
    CHECK(seen.side_is_on);
    CHECK(seen.side_hourglass_is_out);
    CHECK_INT(seen.fate_level, level);
}

static void test_a_rescue_film_shows_the_label_without_the_hourglass(void)
{
    static const unsigned int words[] = { OP_DEMO, OP_WAIT, LONG_WAIT_TICKS, 0x0 };

    start_a_rescue(words, 4, 2);
    check_only_the_label_shows();
}

static void test_a_level_op_brings_it_out_even_when_the_level_stays_the_same(void)
{
    static const unsigned int words[] = { OP_FATE_FULL, OP_WAIT, LONG_WAIT_TICKS, 0x0 };

    start_a_rescue(words, 4, FULL_LEVEL);
    check_the_hourglass_shows_at(FULL_LEVEL);
}

static void test_normal_play_brings_it_out(void)
{
    static const unsigned int words[] = { OP_NORMAL_PLAY, OP_WAIT, LONG_WAIT_TICKS, 0x0 };

    start_a_rescue(words, 4, 3);
    check_the_hourglass_shows_at(3);
}

static void test_it_stays_out_empty_at_level_zero(void)
{
    static const unsigned int words[] = { OP_FATE_SET, 1, OP_FATE_DOWN, OP_WAIT, LONG_WAIT_TICKS, 0x0 };

    start_a_rescue(words, 6, 3);
    check_the_hourglass_shows_at(0);
}

static void test_the_chapter_end_save_puts_it_away_until_the_next_rescue_starts(void)
{
    static const unsigned int ending[] = { OP_FATE_FULL, OP_WAIT, 10, OP_CHAPTER_END_SAVE, OP_WAIT, LONG_WAIT_TICKS, 0x0 };
    static const unsigned int opening[] = { OP_DEMO, OP_WAIT, 60, OP_FATE_FULL, OP_WAIT, LONG_WAIT_TICKS, 0x0 };

    start_a_rescue(ending, 7, 1);
    check_the_hourglass_shows_at(FULL_LEVEL);
    run_ticks(20);
    check_only_the_label_shows();
    CHECK_INT(machine.fate_level, FULL_LEVEL);
    add_scene("opening", second_scene, opening, 7);
    CHECK(script_machine_start(&machine, "opening"));
    run_ticks(SETTLE_TICKS);
    check_only_the_label_shows();
    run_ticks(80);
    check_the_hourglass_shows_at(FULL_LEVEL);
}

static void test_the_chapter_end_save_puts_the_button_away_until_a_script_asks_for_it(void)
{
    static const unsigned int ending[] = { OP_ROLLBACK_ON, OP_WAIT, 60, OP_CHAPTER_END_SAVE, OP_WAIT, LONG_WAIT_TICKS, 0x0 };
    static const unsigned int opening[] = { OP_WAIT, 60, OP_ROLLBACK_ON, OP_WAIT, LONG_WAIT_TICKS, 0x0 };

    start_a_rescue(ending, 7, FULL_LEVEL);
    run_ticks(40);
    CHECK(script_pills_is_up(&machine, SCRIPT_PILL_HOURGLASS));
    run_ticks(60);
    CHECK(!machine.soul.rollback_is_on);
    add_scene("opening", second_scene, opening, 6);
    CHECK(script_machine_start(&machine, "opening"));
    run_ticks(40);
    CHECK(!script_pills_is_up(&machine, SCRIPT_PILL_HOURGLASS));
    run_ticks(80);
    CHECK(script_pills_is_up(&machine, SCRIPT_PILL_HOURGLASS));
}

static void test_the_leap_back_puts_it_away_with_the_next_scene(void)
{
    static const unsigned int words[] = { OP_WAIT, LONG_WAIT_TICKS, 0x0 };

    start_a_rescue(words, 3, 2);
    script_soul_bring_out_the_side_hourglass(&machine);
    machine.auto_press = SCRIPT_AUTO_FAST;
    script_soul_run_command(&machine, "Timeleap", "SELECT");
    run_ticks(SETTLE_TICKS);
    check_the_hourglass_shows_at(2);
    run_ticks(TIME_LEAP_TICKS);
    script_machine_reload_scene(&machine);
    run_ticks(SCENE_CHANGE_TICKS);
    check_only_the_label_shows();
}

static void test_another_scene_of_the_same_rescue_keeps_it(void)
{
    static const unsigned int words[] = { OP_WAIT, LONG_WAIT_TICKS, 0x0 };

    start_a_rescue(words, 3, 2);
    script_soul_bring_out_the_side_hourglass(&machine);
    script_machine_reload_scene(&machine);
    run_ticks(SCENE_CHANGE_TICKS);
    check_the_hourglass_shows_at(2);
}

static void test_the_end_of_a_rescue_puts_it_away_for_the_next_one(void)
{
    static const unsigned int words[] = { OP_FATE_FULL, OP_WAIT, LONG_WAIT_TICKS, 0x0 };

    start_a_rescue(words, 4, 2);
    script_flags_write(&machine.flags, FATE_SECTION_FLAG, 0);
    run_ticks(1);
    CHECK(!seen.side_is_on);
    script_flags_write(&machine.flags, FATE_SECTION_FLAG, 1);
    run_ticks(1);
    check_only_the_label_shows();
}

static void check_nothing_shows(void)
{
    CHECK(!seen.side_is_on);
}

static void avert_the_fate_and_change_the_scene(const unsigned int *next_words, unsigned int next_word_count)
{
    static const unsigned int words[] = { OP_WAIT, LONG_WAIT_TICKS, 0x0 };
    static const unsigned int root_words[] = { OP_FLAG_ON, FATE_SECTION_FLAG, 0, OP_WAIT, LONG_WAIT_TICKS, 0x0 };

    start_a_rescue(words, 3, 2);
    script_soul_bring_out_the_side_hourglass(&machine);
    machine.auto_press = SCRIPT_AUTO_FAST;
    script_soul_run_command(&machine, "EyeCatch", "DestinyLock");
    run_ticks(SETTLE_TICKS);
    check_the_hourglass_shows_at(2);
    add_scene("root", root_scene, root_words, 6);
    CHECK(script_machine_start(&machine, "root"));
    run_ticks(SETTLE_TICKS);
    add_scene("next", second_scene, next_words, next_word_count);
    CHECK(script_machine_start(&machine, "next"));
    run_ticks(SETTLE_TICKS);
}

static void test_the_scene_after_an_averted_fate_shows_no_label(void)
{
    static const unsigned int words[] = { OP_WAIT, LONG_WAIT_TICKS, 0x0 };

    avert_the_fate_and_change_the_scene(words, 3);
    check_nothing_shows();
    script_flags_write(&machine.flags, FATE_SECTION_FLAG, 0);
    run_ticks(1);
    script_flags_write(&machine.flags, FATE_SECTION_FLAG, 1);
    run_ticks(1);
    CHECK(seen.side_is_on);
}

static void test_a_rescue_that_goes_on_keeps_the_label_and_the_hourglass(void)
{
    unsigned int words[] = { OP_OBJECT, OP_JUMP, SCRIPT_FILE_HEADER_SIZE + 2 * WORDS_BEFORE_THE_RUNNER_GOES_ON, 0, 0, OP_FLAG_ON, FATE_SECTION_FLAG, 0, OP_WAIT, LONG_WAIT_TICKS, 0x0, OP_WAIT, LONG_WAIT_TICKS, 0x0 };

    avert_the_fate_and_change_the_scene(words, 14);
    check_the_hourglass_shows_at(2);
    words[6] = FATE_SECTION_FLAG + 1;
    avert_the_fate_and_change_the_scene(words, 14);
    check_nothing_shows();
}

static void split_the_screen_for_a_call(void)
{
    script_soul_effect_spawned(&machine, PHONE_BORDER_EFFECT, "call", 0.0f, 0.0f, 0);
}

static void test_a_call_in_the_present_shows_no_label(void)
{
    static const unsigned int words[] = { OP_WAIT, LONG_WAIT_TICKS, 0x0 };

    start_a_rescue(words, 3, 2);
    script_flags_write(&machine.flags, FATE_SECTION_FLAG, 0);
    run_ticks(1);
    split_the_screen_for_a_call();
    script_flags_write(&machine.flags, FATE_SECTION_FLAG, 1);
    run_ticks(1);
    CHECK(!seen.side_is_on);
    script_soul_effect_deleted(&machine, "call");
    run_ticks(1);
    CHECK(!seen.side_is_on);
    script_flags_write(&machine.flags, FATE_SECTION_FLAG, 0);
    run_ticks(1);
    script_flags_write(&machine.flags, FATE_SECTION_FLAG, 1);
    run_ticks(1);
    check_only_the_label_shows();
}

static void test_a_call_during_a_rescue_keeps_the_label(void)
{
    static const unsigned int words[] = { OP_WAIT, LONG_WAIT_TICKS, 0x0 };

    start_a_rescue(words, 3, 2);
    split_the_screen_for_a_call();
    run_ticks(SETTLE_TICKS);
    check_only_the_label_shows();
}

int main(void)
{
    test_a_rescue_film_shows_the_label_without_the_hourglass();
    test_a_level_op_brings_it_out_even_when_the_level_stays_the_same();
    test_normal_play_brings_it_out();
    test_it_stays_out_empty_at_level_zero();
    test_the_chapter_end_save_puts_it_away_until_the_next_rescue_starts();
    test_the_chapter_end_save_puts_the_button_away_until_a_script_asks_for_it();
    test_the_leap_back_puts_it_away_with_the_next_scene();
    test_another_scene_of_the_same_rescue_keeps_it();
    test_the_end_of_a_rescue_puts_it_away_for_the_next_one();
    test_the_scene_after_an_averted_fate_shows_no_label();
    test_a_rescue_that_goes_on_keeps_the_label_and_the_hourglass();
    test_a_call_in_the_present_shows_no_label();
    test_a_call_during_a_rescue_keeps_the_label();
    return test_finish("unit/side_hourglass");
}
