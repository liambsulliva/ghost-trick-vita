#include <stdio.h>
#include <string.h>
#include "script_file.h"
#include "script_machine.h"
#include "test_support.h"

static struct script_machine machine;
static unsigned char scene[SCRIPT_FILE_HEADER_SIZE + 128];
static int background_level = -1;
static int effect_level = -1;
static char effect_name[16];
static const char strings[] = "\0\0BG\0candle\0*\0@can\0?";
#define BG_OFFSET 2
#define CANDLE_OFFSET 5
#define EVERYTHING_OFFSET 12
#define PART_OF_A_NAME_OFFSET 14
#define SELF_OFFSET 19

static void on_background(int level) { background_level = level; }
static void on_marked(const char *what, const char *name) { (void)what; (void)name; }
static void on_effect(const char *name, int level)
{
    snprintf(effect_name, sizeof(effect_name), "%s", name);
    effect_level = level;
}

static const struct script_outputs outputs = { .marked = on_marked, .background_color_level_changed = on_background, .effect_color_level_changed = on_effect };

static void put_u16(unsigned char *at, unsigned int value)
{
    at[0] = (unsigned char)(value & 0xffu);
    at[1] = (unsigned char)(value >> 8);
}

static void run_a_level_op(unsigned int name_offset, unsigned int level)
{
    const unsigned int words[] = { 0xf7, name_offset, level, 0x2f, 600, 0x0 };
    unsigned int index;
    unsigned int code_size;

    background_level = -1;
    effect_level = -1;
    effect_name[0] = '\0';
    memset(scene, 0, sizeof(scene));
    memcpy(scene, "1LMG", 4);
    code_size = sizeof(words) / sizeof(words[0]) * 2;
    put_u16(&scene[0x08], code_size);
    put_u16(&scene[0x0c], sizeof(strings) - 1);
    for (index = 0; index < sizeof(words) / sizeof(words[0]); index++) {
        put_u16(&scene[SCRIPT_FILE_HEADER_SIZE + 2 * index], words[index]);
    }
    memcpy(&scene[SCRIPT_FILE_HEADER_SIZE + code_size], strings, sizeof(strings) - 1);
    script_machine_init(&machine, &outputs, SCRIPT_TIMING_REMASTER, NULL);
    CHECK_INT(machine.background_color_level, SCRIPT_COLOR_LEVEL_NORMAL);
    CHECK(script_machine_add_source(&machine, "a", scene, SCRIPT_FILE_HEADER_SIZE + code_size + sizeof(strings) - 1, NULL));
    CHECK(script_machine_start(&machine, "a"));
    for (index = 0; index < 20; index++) {
        script_machine_tick(&machine);
    }
}

static void test_bg_takes_the_palette_level(void)
{
    run_a_level_op(BG_OFFSET, 176);
    CHECK_INT(machine.background_color_level, 176);
    CHECK_INT(background_level, 176);
    CHECK_INT(effect_level, -1);
}

static void check_the_effects_hear_the_level(unsigned int name_offset, const char *name)
{
    run_a_level_op(name_offset, 400);
    CHECK_TEXT(effect_name, name);
    CHECK_INT(effect_level, 400);
    CHECK_INT(background_level, -1);
}

int main(void)
{
    test_bg_takes_the_palette_level();
    check_the_effects_hear_the_level(CANDLE_OFFSET, "candle");
    check_the_effects_hear_the_level(EVERYTHING_OFFSET, "*");
    check_the_effects_hear_the_level(PART_OF_A_NAME_OFFSET, "@can");
    run_a_level_op(SELF_OFFSET, 400);
    CHECK_INT(effect_level, -1);
    return test_finish("unit/color_level");
}
