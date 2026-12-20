#include <string.h>
#include "script_file.h"
#include "script_machine.h"
#include "script_talk.h"
#include "test_support.h"

#define CODE_WORD_MAX 64
#define TICKS_PAST_THE_WHOLE_CARD 1200
#define A_LONG_WAIT 6000
#define TICKS_PAST_GAME_START 30
#define OP_DEMO_VIEW_ON 0xe2
#define OP_DEMO_VIEW_OFF 0xe3
#define OP_NARRATION 0x5d
#define OP_WAIT_FOR_NARRATION 0x5e
#define OP_TALK 0x37
#define OP_WAIT 0x2f
#define OP_END 0x0
#define CARD_STRING 2
#define TALK_STRING 11
#define SYSTEM_STRING 20
#define GAME_START_STRING 27
#define MESSAGE_STRING 38
#define END_STRING 46
#define THING_STRING 50
#define MESSAGE_ENDED_FLAG 7
#define ADDRESS_OF(index) (SCRIPT_FILE_HEADER_SIZE + (index) * 2)

static const char strings[] = "\0\0m01_0001\0m01_0002\0SYSTEM\0GAME START\0message\0end\0thing\0";
static const char card_text[] = "message m01_0001\npage 0 0 1 50\n";
static const char talk_text[] = "glyph 0 0 8 8 0 0 8\ntalk m01_0002\npage - 0 0 0 3 1 0\nline 0 0 3 0 0 0\n";

static struct script_machine machine;
static struct script_cue_list cues;
static struct script_talk_book book;
static unsigned char scene[SCRIPT_FILE_HEADER_SIZE + CODE_WORD_MAX * 2 + sizeof(strings)];
static const struct script_outputs no_outputs;

static void put_u16(unsigned char *at, unsigned int value)
{
    at[0] = (unsigned char)(value & 0xffu);
    at[1] = (unsigned char)(value >> 8);
}

static void start(const unsigned int *words, unsigned int word_count)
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
    CHECK(script_cues_parse(card_text, sizeof(card_text) - 1, &cues));
    CHECK(script_talk_book_parse(talk_text, sizeof(talk_text) - 1, &book));
    script_machine_init(&machine, &no_outputs, SCRIPT_TIMING_REMASTER, NULL);
    machine.talk_book = &book;
    CHECK(script_machine_add_source(&machine, "a", scene, SCRIPT_FILE_HEADER_SIZE + code_size + sizeof(strings) - 1, &cues));
    CHECK(script_machine_start(&machine, "a"));
}

static int world_ticks_inside_the_demo_view(void)
{
    int tick;
    int running;

    running = 0;
    for (tick = 0; tick < TICKS_PAST_THE_WHOLE_CARD; tick++) {
        if (script_narration_wants_a_press(&machine.narration)) {
            script_narration_note_press(&machine.narration);
        }
        script_machine_tick(&machine);
        running = running + (machine.demo_soul_is_on && !machine.pause_bit);
    }
    return running;
}

static void test_a_card_in_the_demo_view_leaves_the_world_stopped_until_the_view_closes(void)
{
    static const unsigned int words[] = { OP_WAIT, TICKS_PAST_GAME_START, OP_DEMO_VIEW_ON, 0, OP_NARRATION, CARD_STRING, 0, OP_WAIT_FOR_NARRATION, OP_WAIT, 60, OP_DEMO_VIEW_OFF, OP_WAIT, A_LONG_WAIT, OP_END };

    start(words, sizeof(words) / sizeof(words[0]));
    CHECK_INT(world_ticks_inside_the_demo_view(), 0);
    CHECK_INT(machine.demo_soul_is_on, 0);
    CHECK_INT(machine.pause_bit, 0);
}

static void test_a_card_in_play_stops_the_world_and_lets_it_go(void)
{
    static const unsigned int words[] = { OP_NARRATION, CARD_STRING, 0, OP_WAIT_FOR_NARRATION, OP_WAIT, A_LONG_WAIT, OP_END };

    start(words, sizeof(words) / sizeof(words[0]));
    script_machine_tick(&machine);
    CHECK_INT(machine.narration.is_running, 1);
    CHECK_INT(machine.pause_bit, 1);
    world_ticks_inside_the_demo_view();
    CHECK_INT(machine.narration.is_running, 0);
    CHECK_INT(machine.pause_bit, 0);
}

static int message_end_was_heard_after(unsigned int op, unsigned int label)
{
    const unsigned int words[] = {
        0x16, 0x22, ADDRESS_OF(37), 0, THING_STRING,
        0x81, 0x72, 0x5a39,
        0x19, 0x22, ADDRESS_OF(35), 0, THING_STRING,
        0x1a, 0x22, ADDRESS_OF(25), 0, SYSTEM_STRING, GAME_START_STRING,
        op, label, 0,
        OP_WAIT, A_LONG_WAIT,
        0x113,
        0x1a, 0x22, ADDRESS_OF(35), 0, MESSAGE_STRING, END_STRING,
        0x61, MESSAGE_ENDED_FLAG, 0,
        0x113,
        0x112,
        OP_END,
        OP_END,
    };
    int value;

    start(words, sizeof(words) / sizeof(words[0]));
    world_ticks_inside_the_demo_view();
    CHECK(machine.talk_is_open == 0 && machine.narration.is_running == 0);
    CHECK_INT((int)(machine.talk.message != NULL), 0);
    return script_flags_read_known(&machine.flags, MESSAGE_ENDED_FLAG, &value) && value;
}

static void test_only_a_card_says_the_message_ended(void)
{
    CHECK(message_end_was_heard_after(OP_NARRATION, CARD_STRING));
    CHECK(!message_end_was_heard_after(OP_TALK, TALK_STRING));
}

int main(void)
{
    test_only_a_card_says_the_message_ended();
    test_a_card_in_the_demo_view_leaves_the_world_stopped_until_the_view_closes();
    test_a_card_in_play_stops_the_world_and_lets_it_go();
    return test_finish("unit/narration_world");
}
