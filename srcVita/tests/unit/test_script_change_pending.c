#include <string.h>
#include "game_save.h"
#include "script_file.h"
#include "script_machine.h"
#include "test_support.h"

#define TICKS_BEFORE_THE_TEARDOWN 1
#define TICKS_THAT_COVER_THE_CHANGE 60
#define WORD_MAX 32
#define FLAG_WHEN_NOTHING_IS_PENDING 9
#define FLAG_AFTER_THE_WAIT 10

static struct script_machine machine;
static const struct script_outputs no_outputs;
static unsigned char scene[SCRIPT_FILE_HEADER_SIZE + 256];
static unsigned char next_scene[SCRIPT_FILE_HEADER_SIZE + 160];

static const char strings[] = "\0\0b\0SYSTEM\0LOAD START\0CHAPTER SELECT START\0";

static void put_u16(unsigned char *at, unsigned int value)
{
    at[0] = (unsigned char)(value & 0xffu);
    at[1] = (unsigned char)(value >> 8);
}

static unsigned int make_script(unsigned char *into, const unsigned int *words, unsigned int word_count)
{
    unsigned int index;
    unsigned int code_size;

    memset(into, 0, SCRIPT_FILE_HEADER_SIZE + word_count * 2 + sizeof(strings) - 1);
    memcpy(into, "1LMG", 4);
    code_size = word_count * 2;
    put_u16(&into[0x08], code_size);
    put_u16(&into[0x0c], sizeof(strings) - 1);
    for (index = 0; index < word_count; index++) {
        put_u16(&into[SCRIPT_FILE_HEADER_SIZE + 2 * index], words[index]);
    }
    memcpy(&into[SCRIPT_FILE_HEADER_SIZE + code_size], strings, sizeof(strings) - 1);
    return SCRIPT_FILE_HEADER_SIZE + code_size + sizeof(strings) - 1;
}

static unsigned int add_flag_set_unless_a_change_is_pending(unsigned int *words, unsigned int at)
{
    words[at] = 0x6b;
    words[at + 1] = 0x33;
    words[at + 2] = 0x61;
    words[at + 3] = FLAG_WHEN_NOTHING_IS_PENDING;
    words[at + 4] = 0;
    return at + 5;
}

static void add_the_scene_that_only_waits(void)
{
    static const unsigned int idle_words[] = { 0x2f, 6000, 0x0 };

    CHECK(script_machine_add_source(&machine, "b", next_scene, make_script(next_scene, idle_words, 3), NULL));
}

static void start_scene(int with_script_change_first)
{
    unsigned int words[WORD_MAX];
    unsigned int count;

    count = 0;
    if (with_script_change_first) {
        words[count++] = 0x24;
        words[count++] = 2;
    }
    count = add_flag_set_unless_a_change_is_pending(words, count);
    words[count++] = 0x2f;
    words[count++] = 6000;
    words[count++] = 0x0;
    script_machine_init(&machine, &no_outputs, SCRIPT_TIMING_REMASTER, NULL);
    CHECK(script_machine_add_source(&machine, "a", scene, make_script(scene, words, count), NULL));
    add_the_scene_that_only_waits();
    CHECK(script_machine_start(&machine, "a"));
}

static int flag_is_set(unsigned int flag)
{
    int value;

    return script_flags_read_known(&machine.flags, flag, &value) && value;
}

static void run_ticks(int ticks)
{
    int tick;

    for (tick = 0; tick < ticks; tick++) {
        script_machine_tick(&machine);
    }
}

static void test_with_no_change_pending_the_condition_is_clear(void)
{
    start_scene(0);
    run_ticks(TICKS_BEFORE_THE_TEARDOWN);
    CHECK(flag_is_set(FLAG_WHEN_NOTHING_IS_PENDING));
}

static void test_a_requested_mode_sets_the_condition_and_op_6c_waits_for_it(void)
{
    static const unsigned int words[] = {
        0x6b, 0x33, 0x61, FLAG_WHEN_NOTHING_IS_PENDING, 0,
        0x6c, 0x61, FLAG_AFTER_THE_WAIT, 0,
        0x2f, 6000, 0x0
    };

    script_machine_init(&machine, &no_outputs, SCRIPT_TIMING_REMASTER, NULL);
    CHECK(script_machine_add_source(&machine, "a", scene, make_script(scene, words, sizeof(words) / sizeof(words[0])), NULL));
    CHECK(script_machine_start(&machine, "a"));
    machine.mode_a_script_asked_for = SCRIPT_MODE_NORMAL;
    run_ticks(1);
    CHECK(!flag_is_set(FLAG_WHEN_NOTHING_IS_PENDING));
    CHECK(!flag_is_set(FLAG_AFTER_THE_WAIT));
    run_ticks(1);
    CHECK(flag_is_set(FLAG_AFTER_THE_WAIT));
}

static void test_a_requested_script_change_sets_the_condition(void)
{
    start_scene(1);
    run_ticks(TICKS_BEFORE_THE_TEARDOWN);
    CHECK(!flag_is_set(FLAG_WHEN_NOTHING_IS_PENDING));
}

static void test_the_ghosts_flames_and_long_hands_last_into_the_next_script(void)
{
    static const char *const commands[] = { "SoulFireDisp:Off", "MissileFireDisp:Off", "BossFireDisp:Off", "SoulFireColorActive:On", "BossFireColorActive:On", "CoreAndFirePrio:On", "CicelHandLong:On", "MissileHandLong:On", "BossHandLong:On", "CoreHoseiOff" };
    const struct script_ghost_rules *rules;
    unsigned int index;
    int ghost;

    start_scene(1);
    for (index = 0; index < sizeof(commands) / sizeof(commands[0]); index++) {
        script_soul_run_command(&machine, "Exception", commands[index]);
    }
    CHECK(machine.soul.camera_follow_is_off);
    run_ticks(TICKS_THAT_COVER_THE_CHANGE);
    CHECK(machine.has_runner && strcmp(machine.runner.source->name, "b") == 0);
    rules = &machine.ghost_rules;
    CHECK(rules->active_flame_is_off && rules->missile_flame_is_off && rules->boss_flame_is_off);
    CHECK(rules->waiting_flames_are_bright && rules->boss_flame_is_bright && rules->cores_are_in_front);
    script_soul_run_command(&machine, "Exception", "CoreAndFirePrio:Off");
    CHECK(!rules->cores_are_in_front);
    for (ghost = 0; ghost < SCRIPT_GHOST_COUNT; ghost++) {
        CHECK(rules->hand_is_long[ghost]);
    }
    CHECK(!machine.soul.camera_follow_is_off);
    script_machine_init(&machine, &no_outputs, SCRIPT_TIMING_REMASTER, NULL);
    CHECK(!rules->active_flame_is_off && !rules->waiting_flames_are_bright && !rules->hand_is_long[SCRIPT_GHOST_CICEL]);
}

static void load_into_a_new_machine(const char *text, unsigned int size)
{
    static struct game_save save;

    CHECK_INT(game_save_read_text(&save, text, size), 1);
    script_machine_init(&machine, &no_outputs, SCRIPT_TIMING_REMASTER, NULL);
    add_the_scene_that_only_waits();
    game_save_apply_before_start(&save, &machine);
    CHECK(script_machine_start(&machine, save.script));
    game_save_apply_after_start(&save, &machine);
    run_ticks(TICKS_THAT_COVER_THE_CHANGE);
}

static void test_a_game_saved_in_the_next_script_loads_with_the_flags_it_was_given(void)
{
    static struct game_save save;
    static char text[GAME_SAVE_TEXT_MAX];
    static char old_text[GAME_SAVE_TEXT_MAX];
    unsigned int size;

    start_scene(1);
    script_soul_run_command(&machine, "Exception", "CicelHandLong:On");
    script_soul_run_command(&machine, "Exception", "SoulFireColorActive:On");
    run_ticks(TICKS_THAT_COVER_THE_CHANGE);
    game_save_capture(&save, &machine, "b");
    size = game_save_write_text(&save, text, sizeof(text));
    memset(&save.ghost_rules, 0, sizeof(save.ghost_rules));
    load_into_a_new_machine(old_text, game_save_write_text(&save, old_text, sizeof(old_text)));
    CHECK(!machine.ghost_rules.hand_is_long[SCRIPT_GHOST_CICEL] && !machine.ghost_rules.waiting_flames_are_bright);
    CHECK(script_soul_reach(&machine) == SCRIPT_CICEL_REACH_DS_PIXELS);
    load_into_a_new_machine(text, size);
    CHECK(machine.ghost_rules.waiting_flames_are_bright && !machine.ghost_rules.boss_flame_is_bright);
    CHECK(script_soul_reach(&machine) == SCRIPT_LONG_HAND_REACH_DS_PIXELS);
    start_scene(1);
    run_ticks(TICKS_THAT_COVER_THE_CHANGE);
    CHECK(!machine.ghost_rules.waiting_flames_are_bright);
    CHECK(script_soul_reach(&machine) == SCRIPT_CICEL_REACH_DS_PIXELS);
}

static void check_start_events(int from_save, int chapter_select)
{
    static const unsigned int words[] = {
        0x16, 0x22, SCRIPT_FILE_HEADER_SIZE + 35 * 2, 0, 2,
        0x81, 0x72, 0x5a39,
        0x19, 0x22, SCRIPT_FILE_HEADER_SIZE + 33 * 2, 0, 2,
        0x1a, 0x22, SCRIPT_FILE_HEADER_SIZE + 23 * 2, 0, 4, 11,
        0x61, 7, 0, 0x113,
        0x1a, 0x22, SCRIPT_FILE_HEADER_SIZE + 33 * 2, 0, 4, 22,
        0x61, 8, 0, 0x113,
        0x112, 0, 0
    };
    static struct game_save save;

    script_machine_init(&machine, &no_outputs, SCRIPT_TIMING_REMASTER, NULL);
    CHECK(script_machine_add_source(&machine, "b", next_scene, make_script(next_scene, words, sizeof(words) / sizeof(words[0])), NULL));
    if (from_save) {
        save.is_chapter_select = chapter_select;
        game_save_apply_before_start(&save, &machine);
    }
    CHECK(script_machine_start(&machine, "b"));
    run_ticks(TICKS_THAT_COVER_THE_CHANGE);
    CHECK_INT(flag_is_set(7), from_save && !chapter_select);
    CHECK_INT(flag_is_set(8), chapter_select);
    CHECK(machine.pending_start_event == NULL);
    CHECK(script_machine_start(&machine, "b"));
    run_ticks(TICKS_THAT_COVER_THE_CHANGE);
    CHECK(!flag_is_set(7) && !flag_is_set(8));
}

int main(void)
{
    check_start_events(0, 0);
    check_start_events(1, 0);
    check_start_events(1, 1);
    test_a_game_saved_in_the_next_script_loads_with_the_flags_it_was_given();
    test_the_ghosts_flames_and_long_hands_last_into_the_next_script();
    test_with_no_change_pending_the_condition_is_clear();
    test_a_requested_script_change_sets_the_condition();
    test_a_requested_mode_sets_the_condition_and_op_6c_waits_for_it();
    return test_finish("unit/script_change_pending");
}
