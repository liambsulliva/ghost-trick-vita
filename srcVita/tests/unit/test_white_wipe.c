#include <stdio.h>
#include <string.h>
#include "script_file.h"
#include "script_machine.h"
#include "test_support.h"

#define WORD_MAX 16
#define WHITE_WIPE_EFFECT 50
#define GREY_WORLD_EFFECT 53
#define FULL_SIZE 8.0f
#define TICKS_TO_CLEAR 400

static struct script_machine machine;
static unsigned char scene[SCRIPT_FILE_HEADER_SIZE + 128];

static const char strings[] = "\0\0";

static float last_size;
static float last_alpha;
static float grey_ticks;
static int grey_spawns;

static void on_white_wipe(float size, float alpha)
{
    last_size = size;
    last_alpha = alpha;
}

static void on_effect_spawned(int id, const char *name, float x, float y)
{
    (void)name;
    (void)y;
    if (id == GREY_WORLD_EFFECT) {
        grey_spawns = grey_spawns + 1;
        grey_ticks = x;
    }
}

static const struct script_outputs outputs = { .white_wipe_changed = on_white_wipe, .effect_spawned = on_effect_spawned };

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

static void start_a_scene_with_the_white_wipe(float x, float y, int delay_ticks)
{
    unsigned int words[WORD_MAX];
    unsigned int count;

    count = 0;
    words[count++] = 0x2f;
    words[count++] = 6000;
    words[count++] = 0x0;
    script_machine_init(&machine, &outputs, SCRIPT_TIMING_REMASTER, NULL);
    CHECK(script_machine_add_source(&machine, "a", scene, make_script(words, count), NULL));
    CHECK(script_machine_start(&machine, "a"));
    last_size = 0.0f;
    last_alpha = 0.0f;
    grey_spawns = 0;
    grey_ticks = 0.0f;
    script_soul_effect_spawned(&machine, WHITE_WIPE_EFFECT, "wipe", x, y, delay_ticks);
}

static void run_ticks(int ticks)
{
    int tick;

    for (tick = 0; tick < ticks; tick++) {
        script_machine_tick(&machine);
    }
}

static void test_the_wipe_grows_from_the_middle_like_the_cartridge_movie(void)
{
    start_a_scene_with_the_white_wipe(0.0f, 0.0f, 0);
    run_ticks(4);
    CHECK(last_alpha == 0.0f);
    run_ticks(14);
    CHECK(last_alpha > 0.28f && last_alpha < 0.32f);
    CHECK(last_size > 0.35f && last_size < 0.39f);
    run_ticks(12);
    CHECK(last_alpha == 1.0f);
    CHECK(last_size == 1.0f);
    run_ticks(30);
    CHECK(last_size == FULL_SIZE);
}

static void test_the_wipe_holds_then_fades_and_the_grey_follows(void)
{
    start_a_scene_with_the_white_wipe(0.0f, 0.0f, 0);
    run_ticks(110);
    CHECK(last_alpha == 1.0f);
    run_ticks(45);
    CHECK(last_alpha == 0.5f);
    CHECK(last_size == FULL_SIZE);
    CHECK_INT(grey_spawns, 0);
    run_ticks(45);
    CHECK(last_alpha == 0.0f);
    CHECK_INT(grey_spawns, 1);
    run_ticks(200);
    CHECK_INT(grey_spawns, 1);
}

static void test_the_script_sets_the_fade_time_the_grey_time_and_the_wait_between(void)
{
    start_a_scene_with_the_white_wipe(100.0f, 20.0f, 60);
    run_ticks(130);
    CHECK(last_alpha == 0.0f);
    run_ticks(59);
    CHECK_INT(grey_spawns, 0);
    run_ticks(1);
    CHECK_INT(grey_spawns, 1);
    CHECK(grey_ticks == 100.0f);
}

static void test_a_script_can_hold_the_screen_white(void)
{
    start_a_scene_with_the_white_wipe(0.0f, 0.0f, 0);
    machine.soul.white_wipe_is_held = 1;
    run_ticks(TICKS_TO_CLEAR);
    CHECK(last_alpha == 1.0f);
    machine.soul.white_wipe_is_held = 0;
    run_ticks(TICKS_TO_CLEAR);
    CHECK(last_alpha == 0.0f);
}

static void test_the_standalone_filter_uses_the_disc_without_starting_grey(void)
{
    start_a_scene_with_the_white_wipe(0.0f, 0.0f, 0);
    script_soul_effect_spawned(&machine, 14, "flash", 90.0f, 25.0f, 10);
    run_ticks(20);
    CHECK(last_size > 0.44f && last_size < 0.46f);
    CHECK(last_alpha > 0.38f && last_alpha < 0.40f);
    run_ticks(10);
    CHECK(last_size == 1.0f && last_alpha == 1.0f);
    run_ticks(80);
    CHECK(last_size == FULL_SIZE && last_alpha == 1.0f);
    run_ticks(45);
    CHECK(last_alpha == 0.5f);
    run_ticks(45);
    CHECK(last_alpha == 0.0f);
    run_ticks(100);
    CHECK_INT(grey_spawns, 0);
}

static void test_deleting_the_effect_ends_the_wipe(void)
{
    start_a_scene_with_the_white_wipe(0.0f, 0.0f, 0);
    run_ticks(60);
    script_soul_effect_deleted(&machine, "wipe");
    run_ticks(1);
    CHECK(last_alpha == 0.0f);
}

int main(void)
{
    test_the_wipe_grows_from_the_middle_like_the_cartridge_movie();
    test_the_standalone_filter_uses_the_disc_without_starting_grey();
    test_the_wipe_holds_then_fades_and_the_grey_follows();
    test_the_script_sets_the_fade_time_the_grey_time_and_the_wait_between();
    test_a_script_can_hold_the_screen_white();
    test_deleting_the_effect_ends_the_wipe();
    return test_finish("unit/white_wipe");
}
