#include <stdio.h>
#include <string.h>
#include "script_file.h"
#include "script_machine.h"
#include "script_talk.h"
#include "test_support.h"

#define WORD_MAX 32
#define TICKS_TO_OPEN 40
#define SOUL_BALLOON_SLOT 1
#define FOREVER 0xffffu
#define A_FLAG 0x19

static struct script_machine machine;
static struct script_talk_book book;
static unsigned char scene[SCRIPT_FILE_HEADER_SIZE + 256];

static const char strings[] = "\0\0talk_plain\0game\0EVENT\0tapped\0";

static int move_count;
static float moved_x;
static float moved_y;

static void on_balloon_moved(int slot, float x, float y)
{
    (void)slot;
    move_count = move_count + 1;
    moved_x = x;
    moved_y = y;
}

static const struct script_outputs outputs = {
    .balloon_moved = on_balloon_moved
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

static void run_script(const unsigned int *words, unsigned int count)
{
    static const char book_text[] =
        "glyph 0 0 8 8 0 0 8\n"
        "talk talk_plain\n"
        "page - 0 0 0 0 1 0 0 0 0\n"
        "line 0 0 3 0 0 0\n";

    move_count = 0;
    moved_x = 0.0f;
    moved_y = 0.0f;
    CHECK(script_talk_book_parse(book_text, sizeof(book_text) - 1, &book));
    script_machine_init(&machine, &outputs, SCRIPT_TIMING_REMASTER, NULL);
    machine.talk_book = &book;
    CHECK(script_machine_add_source(&machine, "a", scene, make_script(words, count), NULL));
    CHECK(script_machine_start(&machine, "a"));
    script_machine_tick(&machine);
}

static void open_a_balloon_that_talks(unsigned int ticks)
{
    unsigned int words[WORD_MAX];
    unsigned int count;

    count = 0;
    words[count++] = 0x4c;
    words[count++] = offset_of("talk_plain");
    words[count++] = 0;
    words[count++] = ticks;
    words[count++] = 0;
    words[count++] = 0;
    words[count++] = 0;
    words[count++] = 0x2f;
    words[count++] = 6000;
    words[count++] = 0x0;
    run_script(words, count);
}

static void open_a_balloon_that_sends(unsigned int ticks)
{
    unsigned int words[WORD_MAX];
    unsigned int count;

    count = 0;
    words[count++] = 0x4e;
    words[count++] = ticks;
    words[count++] = 0;
    words[count++] = offset_of("game");
    words[count++] = offset_of("EVENT");
    words[count++] = offset_of("tapped");
    words[count++] = 0;
    words[count++] = 0;
    words[count++] = 0x2f;
    words[count++] = 6000;
    words[count++] = 0x0;
    run_script(words, count);
}

static void open_a_balloon_that_sets_a_flag(unsigned int ticks)
{
    unsigned int words[WORD_MAX];
    unsigned int count;

    count = 0;
    words[count++] = 0x4f;
    words[count++] = A_FLAG;
    words[count++] = 0;
    words[count++] = ticks;
    words[count++] = 1;
    words[count++] = 0x1547;
    words[count++] = 0;
    words[count++] = 0x2f;
    words[count++] = 6000;
    words[count++] = 0x0;
    run_script(words, count);
}

static void let_the_tapped_balloon_close(void)
{
    int tick;

    for (tick = 0; tick < SCRIPT_TAP_BALLOON_CLOSE_TICKS; tick++) {
        script_balloons_count_down(&machine);
    }
}

static void let_the_balloon_land(void)
{
    machine.balloons[SOUL_BALLOON_SLOT].waits_to_fly = 0;
    machine.balloons[SOUL_BALLOON_SLOT].lands_in_ticks = 0;
}

static void test_tapping_an_op_4f_balloon_sets_its_flag(void)
{
    open_a_balloon_that_sets_a_flag(320);
    CHECK_INT(machine.balloons[SOUL_BALLOON_SLOT].in_use, 1);
    CHECK_INT(machine.balloons[SOUL_BALLOON_SLOT].timer, 320);
    CHECK_INT(machine.balloons[SOUL_BALLOON_SLOT].kind, SCRIPT_BALLOON_KIND_TAP_MARKS);
    CHECK_INT(script_flags_read(&machine.flags, A_FLAG), 0);
    let_the_balloon_land();
    script_balloons_tap(&machine, SCRIPT_TAP_GROUP_RIGHT);
    let_the_tapped_balloon_close();
    CHECK_INT(script_flags_read(&machine.flags, A_FLAG), 1);
    CHECK_INT(machine.balloons[SOUL_BALLOON_SLOT].in_use, 0);
    CHECK_INT(machine.talk.phase, SCRIPT_TALK_CLOSED);
    open_a_balloon_that_sets_a_flag(0);
    CHECK_INT(machine.balloons[SOUL_BALLOON_SLOT].in_use, 0);
}

static void test_a_script_with_no_actor_opens_the_soul_s_balloon(void)
{
    open_a_balloon_that_sends(FOREVER);
    CHECK_INT(machine.balloons[SOUL_BALLOON_SLOT].in_use, 1);
    CHECK_INT(machine.balloons[SOUL_BALLOON_SLOT].kind, SCRIPT_BALLOON_KIND_TAP_MARKS);
    CHECK_INT(machine.balloons[SOUL_BALLOON_SLOT].tap_group, SCRIPT_TAP_GROUP_RIGHT);
    CHECK(strcmp(machine.balloons[SOUL_BALLOON_SLOT].tap_arg, "tapped") == 0);
}

static void test_a_balloon_opened_forever_does_not_run_out(void)
{
    int tick;

    open_a_balloon_that_sends(FOREVER);
    for (tick = 0; tick < 70000; tick++) {
        script_balloons_count_down(&machine);
    }
    CHECK_INT(machine.balloons[SOUL_BALLOON_SLOT].in_use, 1);
}

static void test_a_balloon_opened_for_no_time_only_closes_the_one_there(void)
{
    open_a_balloon_that_sends(0);
    CHECK_INT(machine.balloons[SOUL_BALLOON_SLOT].in_use, 0);
}

static void test_tapping_a_balloon_that_talks_opens_its_talk(void)
{
    open_a_balloon_that_talks(FOREVER);
    CHECK_INT(machine.balloons[SOUL_BALLOON_SLOT].in_use, 1);
    CHECK_INT(machine.balloons[SOUL_BALLOON_SLOT].kind, SCRIPT_BALLOON_KIND_TAP_MARKS);
    CHECK_INT(machine.talk.phase, SCRIPT_TALK_CLOSED);
    let_the_balloon_land();
    script_balloons_tap(&machine, SCRIPT_TAP_GROUP_RIGHT);
    let_the_tapped_balloon_close();
    CHECK_INT(machine.balloons[SOUL_BALLOON_SLOT].in_use, 0);
    CHECK(machine.talk.phase != SCRIPT_TALK_CLOSED);
}

static void test_tapping_an_op_45_balloon_opens_its_talk_and_follows_its_owner(void)
{
    static const char book_text[] =
        "glyph 0 0 8 8 0 0 8\n"
        "talk talk_plain\n"
        "page - 0 0 0 0 1 0 0 0 0\n"
        "line 0 0 3 0 0 0\n";
    unsigned int words[WORD_MAX];
    unsigned int count;

    count = 0;
    words[count++] = 0x45;
    words[count++] = offset_of("talk_plain");
    words[count++] = 0;
    words[count++] = 120;
    words[count++] = 0;
    words[count++] = 0;
    words[count++] = 0;
    words[count++] = 0x2f;
    words[count++] = 6000;
    words[count++] = 0x0;
    CHECK(script_talk_book_parse(book_text, sizeof(book_text) - 1, &book));
    script_machine_init(&machine, &outputs, SCRIPT_TIMING_REMASTER, NULL);
    machine.talk_book = &book;
    CHECK(script_machine_add_source(&machine, "a", scene, make_script(words, count), NULL));
    CHECK(script_machine_start(&machine, "a"));
    machine.runner.owner = &machine.objects[0];
    machine.objects[0].actor.exists = 1;
    machine.objects[0].actor.x = 100;
    machine.objects[0].actor.y = 50;
    move_count = 0;
    script_machine_tick(&machine);
    CHECK_INT(machine.balloons[0].in_use, 1);
    CHECK_INT(machine.balloons[0].kind, SCRIPT_BALLOON_KIND_TAP_DOTS);
    CHECK_INT(machine.balloons[0].tap_group, SCRIPT_TAP_GROUP_LEFT);
    machine.objects[0].actor.x = 140;
    script_machine_tick(&machine);
    CHECK_INT(move_count, 1);
    CHECK_INT((int)moved_x, 140);
    script_balloons_tap(&machine, SCRIPT_TAP_GROUP_LEFT);
    let_the_tapped_balloon_close();
    while (machine.pan_is_active) {
        script_machine_tick(&machine);
    }
    script_machine_tick(&machine);
    CHECK_INT(machine.balloons[0].in_use, 0);
    CHECK(machine.talk.phase != SCRIPT_TALK_CLOSED);
}

int main(void)
{
    test_a_script_with_no_actor_opens_the_soul_s_balloon();
    test_a_balloon_opened_forever_does_not_run_out();
    test_a_balloon_opened_for_no_time_only_closes_the_one_there();
    test_tapping_a_balloon_that_talks_opens_its_talk();
    test_tapping_an_op_45_balloon_opens_its_talk_and_follows_its_owner();
    test_tapping_an_op_4f_balloon_sets_its_flag();
    return test_finish("unit/soul_balloon");
}
