#include <string.h>
#include "script_machine.h"
#include "test_support.h"

#define MOVIE_TICKS 30

static struct script_machine machine;
static struct script_outputs outputs;
static struct script_vm vm;
static int closed[SCRIPT_BALLOON_MAX];

static float opened_x;
static float opened_y;

static void on_balloon_opened(int slot, const char *label, int kind, float x, float y)
{
    (void)slot;
    (void)label;
    (void)kind;
    opened_x = x;
    opened_y = y;
}

static void on_balloon_closed(int slot)
{
    closed[slot] = closed[slot] + 1;
}

static void set_up(void)
{
    memset(&machine, 0, sizeof(machine));
    memset(&outputs, 0, sizeof(outputs));
    memset(&vm, 0, sizeof(vm));
    memset(closed, 0, sizeof(closed));
    outputs.balloon_closed = on_balloon_closed;
    outputs.balloon_opened = on_balloon_opened;
    machine.outputs = &outputs;
    machine.object_count = 1;
    machine.objects[0].name = "speaker";
    machine.objects[0].actor.exists = 1;
    vm.owner = &machine.objects[0];
    vm.selected_object = SCRIPT_NO_SELECTION;
}

static void open_timed_balloon(int ticks)
{
    unsigned int words[8];

    memset(words, 0, sizeof(words));
    words[0] = 1;
    words[1] = (unsigned int)ticks;
    (void)script_ops_media_run(&machine, &vm, 0x52, words);
}

static void test_timed_balloons_use_slots_two_to_seven(void)
{
    int slot;

    set_up();
    for (slot = 0; slot < SCRIPT_BALLOON_MAX - SCRIPT_TAP_BALLOON_SLOTS; slot++) {
        open_timed_balloon(100 + slot);
    }
    CHECK(!machine.balloons[0].in_use);
    CHECK(!machine.balloons[1].in_use);
    for (slot = SCRIPT_TAP_BALLOON_SLOTS; slot < SCRIPT_BALLOON_MAX; slot++) {
        CHECK(machine.balloons[slot].in_use);
        CHECK_INT(machine.balloons[slot].tap_group, SCRIPT_NO_TAP_GROUP);
    }
}

static void test_a_full_pool_replaces_the_balloon_with_least_time_left(void)
{
    int slot;

    set_up();
    for (slot = 0; slot < SCRIPT_BALLOON_MAX - SCRIPT_TAP_BALLOON_SLOTS; slot++) {
        open_timed_balloon(100 + slot);
    }
    machine.balloons[5].timer = 3;
    open_timed_balloon(77);
    CHECK_INT(closed[5], 1);
    CHECK_INT(machine.balloons[5].timer, MOVIE_TICKS);
    CHECK_INT(closed[2] + closed[3] + closed[4] + closed[6] + closed[7], 0);
}

static void test_a_balloon_with_no_words_leaves_when_its_movie_ends(void)
{
    static const int timers[] = { 0, 20, 60, 90 };
    unsigned int index;
    int tick;

    for (index = 0; index < sizeof(timers) / sizeof(timers[0]); index++) {
        set_up();
        open_timed_balloon(timers[index]);
        for (tick = 1; tick < MOVIE_TICKS; tick++) {
            script_balloons_count_down(&machine);
        }
        CHECK(machine.balloons[2].in_use);
        script_balloons_count_down(&machine);
        CHECK(!machine.balloons[2].in_use);
        CHECK_INT(closed[2], 1);
    }
}

static void test_a_balloon_at_a_screen_point_stays_there_in_a_room_with_its_own_origin(void)
{
    static const unsigned int place_at_200_90[] = { 0x8000, 0xc, 0xa000, 0x5 };

    set_up();
    machine.world_origin_x = 100;
    machine.world_origin_y = 40;
    machine.camera_x = 340;
    machine.camera_y = 64;
    open_timed_balloon(60);
    (void)script_ops_media_run(&machine, &vm, 0x55, place_at_200_90);
    script_balloons_report_changes(&machine);
    CHECK_INT((int)opened_x - (machine.camera_x - machine.world_origin_x), 200);
    CHECK_INT((int)opened_y - (machine.camera_y - machine.world_origin_y), 90);
}

static void test_the_prompts_hide_behind_a_talk_and_come_back(void)
{
    set_up();
    machine.mode_byte = SCRIPT_MODE_NORMAL;
    CHECK(script_balloons_are_live(&machine));
    machine.talk_is_open = 1;
    CHECK(!script_balloons_are_live(&machine));
    machine.talk_is_open = 0;
    machine.soul.dead_talk_is_on = 1;
    CHECK(!script_balloons_are_live(&machine));
    machine.soul.dead_talk_is_on = 0;
    machine.phone_book_is_open = 1;
    CHECK(!script_balloons_are_live(&machine));
    machine.phone_book_is_open = 0;
    machine.choice.is_open = 1;
    CHECK(!script_balloons_are_live(&machine));
    machine.choice.is_open = 0;
    CHECK(script_balloons_are_live(&machine));
}

static void test_a_script_clears_the_timed_balloons_and_leaves_the_prompts(void)
{
    int slot;

    set_up();
    for (slot = SCRIPT_TAP_BALLOON_SLOTS; slot < SCRIPT_BALLOON_MAX; slot++) {
        open_timed_balloon(100);
    }
    machine.balloons[0].in_use = 1;
    machine.balloons[1].in_use = 1;
    script_soul_run_command(&machine, "Exception", "KillAllBalloonStrong");
    for (slot = 0; slot < SCRIPT_BALLOON_MAX; slot++) {
        CHECK_INT(machine.balloons[slot].in_use, slot < SCRIPT_TAP_BALLOON_SLOTS);
        CHECK_INT(closed[slot], slot >= SCRIPT_TAP_BALLOON_SLOTS);
    }
}

int main(void)
{
    test_a_script_clears_the_timed_balloons_and_leaves_the_prompts();
    test_the_prompts_hide_behind_a_talk_and_come_back();
    test_a_balloon_at_a_screen_point_stays_there_in_a_room_with_its_own_origin();
    test_a_balloon_with_no_words_leaves_when_its_movie_ends();
    test_timed_balloons_use_slots_two_to_seven();
    test_a_full_pool_replaces_the_balloon_with_least_time_left();
    return test_finish("unit/balloon_slots");
}
