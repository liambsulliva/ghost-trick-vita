#include <string.h>
#include "script_machine.h"
#include "test_support.h"

#define NORMAL_PLAY_MODE 3
#define DEMO_MODE 2
#define LEFT_SLOT 0
#define RIGHT_SLOT 1
#define FOREVER 0xffffu
#define HEARD_FLAG 0x19
#define TAP_FLAG 0x20
#define NO_FLAG 0x1000
#define FROM_THE_PILL 0
#define FROM_THE_CORE 1
#define OPENS_SOUND 6
#define TAPPED_SOUND 17
#define CORE_X 140
#define CORE_Y 90

static struct script_machine machine;
static struct script_source source;
static struct script_outputs outputs;
static struct script_tap_balloon_look looks[SCRIPT_BALLOON_MAX];
static int look_count;
static int opened_count;
static int closed_count;
static int last_sound;

static void on_opened(int slot, const char *label, int kind, float x, float y)
{
    (void)slot;
    (void)label;
    (void)kind;
    (void)x;
    (void)y;
    opened_count = opened_count + 1;
}

static void on_closed(int slot)
{
    (void)slot;
    closed_count = closed_count + 1;
}

static void on_look(int slot, const struct script_tap_balloon_look *look)
{
    looks[slot] = *look;
    look_count = look_count + 1;
}

static void on_sound(int kind)
{
    last_sound = kind;
}

static void run_op(unsigned int op, const unsigned int *words)
{
    struct script_vm vm;

    memset(&vm, 0, sizeof(vm));
    vm.selected_object = SCRIPT_NO_SELECTION;
    vm.source = &source;
    vm.owner = &machine.objects[0];
    script_ops_media_run(&machine, &vm, op, words);
}

static void open_the_balloon(unsigned int starts_at, unsigned int heard_flag)
{
    unsigned int words[8] = { TAP_FLAG, 0, FOREVER, starts_at, heard_flag & 0xffffu, heard_flag >> 16, 0, 0 };

    run_op(0x4f, words);
}

static void start(void)
{
    memset(&outputs, 0, sizeof(outputs));
    outputs.balloon_opened = on_opened;
    outputs.balloon_closed = on_closed;
    outputs.tap_balloon_look = on_look;
    outputs.sound_played = on_sound;
    look_count = 0;
    opened_count = 0;
    closed_count = 0;
    last_sound = 0;
    memset(looks, 0, sizeof(looks));
    script_machine_init(&machine, &outputs, SCRIPT_TIMING_REMASTER, NULL);
    machine.object_count = 1;
    machine.objects[0].actor.exists = 1;
    machine.objects[0].actor.x = CORE_X;
    machine.objects[0].actor.y = CORE_Y;
    script_soul_set_first_core(&machine, 0, 0);
    machine.mode_byte = NORMAL_PLAY_MODE;
    machine.pause_bit = 0;
}

static void run_ticks(int ticks)
{
    int tick;

    for (tick = 0; tick < ticks; tick++) {
        script_balloons_count_down(&machine);
        script_balloons_report_changes(&machine);
    }
}

static void test_a_soul_balloon_waits_for_normal_play_and_then_flies_from_the_pill(void)
{
    start();
    machine.mode_byte = DEMO_MODE;
    open_the_balloon(FROM_THE_PILL, NO_FLAG);
    run_ticks(5);
    CHECK_INT(opened_count, 0);
    machine.mode_byte = NORMAL_PLAY_MODE;
    machine.pause_bit = 1;
    run_ticks(1);
    CHECK_INT(opened_count, 0);
    machine.pause_bit = 0;
    run_ticks(1);
    CHECK_INT(opened_count, 1);
    CHECK_INT(last_sound, OPENS_SOUND);
    CHECK_INT(looks[RIGHT_SLOT].entry, SCRIPT_TAP_BALLOON_FLIES_FROM_THE_PILL);
    run_ticks(5);
    CHECK_INT(opened_count, 1);
}

static void test_a_balloon_can_name_the_core_as_its_start(void)
{
    float x;
    float y;

    start();
    open_the_balloon(FROM_THE_CORE, NO_FLAG);
    run_ticks(1);
    script_soul_core_position(&machine, 0, 0, &x, &y);
    CHECK_INT(looks[RIGHT_SLOT].entry, SCRIPT_TAP_BALLOON_FLIES_FROM_THE_CORE);
    CHECK_INT((int)looks[RIGHT_SLOT].core_x, (int)x);
    CHECK_INT((int)looks[RIGHT_SLOT].core_y, (int)y);
    machine.soul.active_object = -1;
    open_the_balloon(FROM_THE_CORE, NO_FLAG);
    run_ticks(1);
    CHECK_INT(looks[RIGHT_SLOT].entry, SCRIPT_TAP_BALLOON_FLIES_FROM_THE_PILL);
}

static void test_a_flying_balloon_takes_no_tap_until_it_lands(void)
{
    start();
    open_the_balloon(FROM_THE_PILL, NO_FLAG);
    CHECK_INT(script_balloons_tap(&machine, SCRIPT_TAP_GROUP_RIGHT), 0);
    run_ticks(1);
    CHECK_INT(script_balloons_tap(&machine, SCRIPT_TAP_GROUP_RIGHT), 0);
    run_ticks(SCRIPT_TAP_BALLOON_FLIGHT_TICKS - 1);
    CHECK_INT(script_balloons_tap(&machine, SCRIPT_TAP_GROUP_RIGHT), 0);
    machine.mode_byte = DEMO_MODE;
    run_ticks(3);
    machine.mode_byte = NORMAL_PLAY_MODE;
    CHECK_INT(script_balloons_tap(&machine, SCRIPT_TAP_GROUP_RIGHT), 0);
    run_ticks(1);
    CHECK_INT(script_balloons_tap(&machine, SCRIPT_TAP_GROUP_RIGHT), 1);
}

static void test_a_tap_plays_the_closing_pictures_before_it_counts(void)
{
    start();
    open_the_balloon(FROM_THE_PILL, HEARD_FLAG);
    run_ticks(SCRIPT_TAP_BALLOON_FLIGHT_TICKS + 1);
    CHECK_INT(looks[RIGHT_SLOT].was_heard, 0);
    CHECK_INT(script_flags_read(&machine.flags, HEARD_FLAG), 0);
    CHECK_INT(script_balloons_tap(&machine, SCRIPT_TAP_GROUP_RIGHT), 1);
    CHECK_INT(script_flags_read(&machine.flags, HEARD_FLAG), 1);
    CHECK_INT(last_sound, TAPPED_SOUND);
    CHECK_INT(closed_count, 1);
    CHECK_INT(script_balloons_tap(&machine, SCRIPT_TAP_GROUP_RIGHT), 0);
    CHECK(script_balloons_one_is_closing_after_a_tap(&machine));
    script_soul_note_ghost(&machine);
    script_soul_step_before_tasks(&machine);
    CHECK(!machine.soul.ghost_is_pending);
    CHECK(!machine.soul.is_on);
    run_ticks(SCRIPT_TAP_BALLOON_CLOSE_TICKS - 1);
    CHECK_INT(script_flags_read(&machine.flags, TAP_FLAG), 0);
    run_ticks(1);
    CHECK_INT(script_flags_read(&machine.flags, TAP_FLAG), 1);
    CHECK(!machine.balloons[RIGHT_SLOT].in_use);
    CHECK(!script_balloons_one_is_closing_after_a_tap(&machine));
    CHECK_INT(closed_count, 1);
}

static void test_a_balloon_heard_before_opens_with_its_check_mark(void)
{
    static const unsigned int sends[] = { FOREVER, 0, 0, 0, 0, HEARD_FLAG, 0, 0 };
    static const unsigned int soul_sends[] = { FOREVER, FROM_THE_PILL, 0, 0, 0, HEARD_FLAG, 0, 0 };

    start();
    script_flags_write(&machine.flags, HEARD_FLAG, 1);
    open_the_balloon(FROM_THE_PILL, HEARD_FLAG);
    run_ticks(1);
    CHECK_INT(looks[RIGHT_SLOT].was_heard, 1);
    run_op(0x4e, soul_sends);
    CHECK_INT(machine.balloons[RIGHT_SLOT].was_heard, 1);
    run_op(0x46, sends);
    CHECK_INT(machine.balloons[LEFT_SLOT].was_heard, 1);
    open_the_balloon(FROM_THE_PILL, NO_FLAG);
    CHECK_INT(machine.balloons[RIGHT_SLOT].was_heard, 0);
    CHECK_INT(machine.balloons[RIGHT_SLOT].has_a_heard_flag, 0);
}

static void test_a_hidden_balloon_vanishes_and_comes_back_already_open(void)
{
    static const unsigned int nothing[8] = { 0 };

    start();
    open_the_balloon(FROM_THE_PILL, NO_FLAG);
    run_ticks(SCRIPT_TAP_BALLOON_FLIGHT_TICKS + 1);
    run_op(0x59, nothing);
    CHECK_INT(looks[RIGHT_SLOT].entry, SCRIPT_TAP_BALLOON_HIDDEN);
    run_op(0x58, nothing);
    run_ticks(1);
    CHECK_INT(looks[RIGHT_SLOT].entry, SCRIPT_TAP_BALLOON_COMES_BACK);
    CHECK_INT(script_balloons_tap(&machine, SCRIPT_TAP_GROUP_RIGHT), 1);
}

int main(void)
{
    test_a_soul_balloon_waits_for_normal_play_and_then_flies_from_the_pill();
    test_a_balloon_can_name_the_core_as_its_start();
    test_a_flying_balloon_takes_no_tap_until_it_lands();
    test_a_tap_plays_the_closing_pictures_before_it_counts();
    test_a_balloon_heard_before_opens_with_its_check_mark();
    test_a_hidden_balloon_vanishes_and_comes_back_already_open();
    return test_finish("unit/tap_balloon_flight");
}
