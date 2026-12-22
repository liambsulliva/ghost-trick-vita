#include <string.h>
#include "script_machine.h"
#include "script_talk.h"
#include "test_support.h"

#define ROOM_WIDTH 1024
#define ROOM_HEIGHT 192
#define CORE_FAR_RIGHT_X 800
#define CORE_Y 96
#define TICKS_HELD_STILL 3
#define TICKS_TO_GATHER_SPEED 20
#define TICKS_IN_A_FILM 140
#define DS_ROOM_WIDTH 256
#define SEA_HEIGHT 576
#define DEEPEST_CAMERA_Y 384
#define TICKS_BEFORE_THE_TALK 40
#define OP_PAN 0xc7

static struct script_machine machine;
static const struct script_outputs no_outputs;

static void run_ticks(int ticks)
{
    int tick;

    for (tick = 0; tick < ticks; tick++) {
        script_soul_step_before_tasks(&machine);
    }
}

static void start_a_demo_with_a_far_core(void)
{
    script_machine_init(&machine, &no_outputs, SCRIPT_TIMING_REMASTER, NULL);
    machine.room = 0;
    machine.room_bounds[0].width = ROOM_WIDTH;
    machine.room_bounds[0].height = ROOM_HEIGHT;
    machine.object_count = 1;
    machine.objects[0].name = "body";
    machine.objects[0].actor.exists = 1;
    machine.objects[0].actor.has_core = 1;
    machine.objects[0].actor.x = CORE_FAR_RIGHT_X;
    machine.objects[0].actor.y = CORE_Y;
    script_soul_set_first_core(&machine, 0, 0);
    machine.mode_byte = SCRIPT_MODE_DEMO;
    machine.mode_a_script_asked_for = SCRIPT_MODE_DEMO;
    run_ticks(1);
}

static void check_the_camera_stays_then_follows(void)
{
    int start_x;

    start_x = machine.camera_x;
    run_ticks(TICKS_HELD_STILL);
    CHECK_INT(machine.camera_x, start_x);
    run_ticks(1);
    CHECK(machine.camera_x > start_x);
}

static void test_the_camera_waits_when_a_demo_gives_control_back(void)
{
    start_a_demo_with_a_far_core();
    CHECK_INT(machine.camera_x, 0);
    machine.mode_byte = SCRIPT_MODE_NORMAL;
    check_the_camera_stays_then_follows();
}

static void test_the_camera_waits_again_after_every_pause_and_drops_its_speed(void)
{
    start_a_demo_with_a_far_core();
    machine.mode_byte = SCRIPT_MODE_NORMAL;
    run_ticks(TICKS_TO_GATHER_SPEED);
    CHECK(machine.soul.camera_follow_x > 0.0f);
    machine.pause_bit = 1;
    run_ticks(1);
    CHECK(machine.soul.camera_follow_x == 0.0f);
    machine.pause_bit = 0;
    check_the_camera_stays_then_follows();
}

static void test_the_camera_stays_where_a_memory_film_put_it(void)
{
    start_a_demo_with_a_far_core();
    machine.mode_byte = SCRIPT_MODE_NORMAL;
    machine.film_frame_is_on = 1;
    run_ticks(TICKS_IN_A_FILM);
    CHECK_INT(machine.camera_x, 0);
    machine.film_frame_is_on = 0;
    check_the_camera_stays_then_follows();
}

static void test_the_camera_stays_under_the_swirl(void)
{
    start_a_demo_with_a_far_core();
    machine.mode_byte = SCRIPT_MODE_NORMAL;
    machine.swirl_is_on = 1;
    run_ticks(TICKS_IN_A_FILM);
    CHECK_INT(machine.camera_x, 0);
    machine.swirl_is_on = 0;
    check_the_camera_stays_then_follows();
}

static void test_only_a_pan_already_under_way_waits_for_the_pause(void)
{
    int left;

    start_a_demo_with_a_far_core();
    script_machine_pan_camera_back_to(&machine, 100, 0);
    left = machine.pan_ticks_left;
    machine.pause_bit = 1;
    script_machine_update_camera(&machine);
    CHECK_INT(machine.pan_ticks_left, left);
    script_machine_pan_camera_back_to(&machine, 200, 0);
    left = machine.pan_ticks_left;
    script_machine_update_camera(&machine);
    CHECK_INT(machine.pan_ticks_left, left - 1);
    CHECK(machine.camera_x > 0);
    machine.pause_bit = 0;
    script_machine_pan_camera_back_to(&machine, 300, 0);
    left = machine.pan_ticks_left;
    machine.pause_bit = 1;
    script_machine_update_camera(&machine);
    CHECK_INT(machine.pan_ticks_left, left);
}

//* st14_game060 pans down a sea at 0.375 pixels a tick, waits 40 ticks and opens a talk over it
static void test_a_pan_keeps_moving_behind_a_talk(void)
{
    static const char book_text[] =
        "glyph 0 0 8 8 0 0 8\n"
        "talk sinking\n"
        "page - 0 0 0 0 1 0\n"
        "line 0 0 3 0 0 0\n";
    static struct script_talk_book book;
    const unsigned int down_the_sea[] = { 0, SEA_HEIGHT, 1536, 0 };
    struct script_vm vm;
    int ticks_left;
    int tick;

    memset(&vm, 0, sizeof(vm));
    start_a_demo_with_a_far_core();
    CHECK(script_talk_book_parse(book_text, sizeof(book_text) - 1, &book));
    machine.talk_book = &book;
    machine.room_bounds[0].width = DS_ROOM_WIDTH;
    machine.room_bounds[0].height = SEA_HEIGHT;
    script_ops_view_run(&machine, &vm, OP_PAN, down_the_sea);
    CHECK_INT(machine.pan_is_active, 1);
    for (tick = 0; tick < TICKS_BEFORE_THE_TALK; tick++) {
        script_machine_update_camera(&machine);
    }
    ticks_left = machine.pan_ticks_left;
    script_talk_open(&machine, "sinking");
    CHECK_INT(machine.pause_bit, 1);
    script_machine_update_camera(&machine);
    CHECK_INT(machine.pan_ticks_left, ticks_left - 1);
    for (tick = 1; tick < ticks_left; tick++) {
        script_machine_update_camera(&machine);
    }
    CHECK_INT(machine.pan_is_active, 0);
    CHECK_INT(machine.camera_y, DEEPEST_CAMERA_Y);
}

int main(void)
{
    test_a_pan_keeps_moving_behind_a_talk();
    test_only_a_pan_already_under_way_waits_for_the_pause();
    test_the_camera_stays_where_a_memory_film_put_it();
    test_the_camera_stays_under_the_swirl();
    test_the_camera_waits_when_a_demo_gives_control_back();
    test_the_camera_waits_again_after_every_pause_and_drops_its_speed();
    return test_finish("unit/camera_waits_after_control_returns");
}
