#include <string.h>
#include "script_file.h"
#include "script_machine.h"
#include "script_opcodes.h"
#include "test_support.h"

#define STRING_SIZE_OFFSET 0x0c
#define TICKS_TO_RUN 3

static struct script_machine machine;
static unsigned char scene[SCRIPT_FILE_HEADER_SIZE + 64];
static int last_place;
static int last_clock;

static void on_death_card_line_changed(int place, int clock)
{
    last_place = place;
    last_clock = clock;
}

static const struct script_outputs outputs = { .death_card_line_changed = on_death_card_line_changed };

static void put_u16(unsigned char *at, unsigned int value)
{
    at[0] = (unsigned char)(value & 0xffu);
    at[1] = (unsigned char)(value >> 8);
}

static void test_the_card_keeps_the_last_place_and_the_last_whole_time(void)
{
    static const unsigned int words[] = { 0x75, 20, 0x7c, 0, 0x7c, 5, 0x0 };
    static const char strings[] = "2149\0*\0";
    unsigned int code_size;
    unsigned int index;
    int tick;

    code_size = sizeof(words) / sizeof(words[0]) * 2;
    memset(scene, 0, sizeof(scene));
    memcpy(scene, "1LMG", 4);
    put_u16(&scene[0x08], code_size);
    put_u16(&scene[STRING_SIZE_OFFSET], sizeof(strings));
    for (index = 0; index < sizeof(words) / sizeof(words[0]); index++) {
        put_u16(&scene[SCRIPT_FILE_HEADER_SIZE + 2 * index], words[index]);
    }
    memcpy(&scene[SCRIPT_FILE_HEADER_SIZE + code_size], strings, sizeof(strings));
    script_machine_init(&machine, &outputs, SCRIPT_TIMING_REMASTER, NULL);
    CHECK(script_machine_add_source(&machine, "a", scene, SCRIPT_FILE_HEADER_SIZE + code_size + (unsigned int)sizeof(strings), NULL));
    CHECK(script_machine_start(&machine, "a"));
    for (tick = 0; tick < TICKS_TO_RUN; tick++) {
        script_machine_tick(&machine);
    }
    CHECK_INT(last_place, 20);
    CHECK_INT(last_clock, 2149);
}

int main(void)
{
    test_the_card_keeps_the_last_place_and_the_last_whole_time();
    return test_finish("unit/death_card_ops");
}
