#include <string.h>
#include "script_machine.h"
#include "test_support.h"

#define NORMAL_PLAY_MODE 3
#define FROM 0
#define TO 1
#define FROM_X 100.0f
#define TO_X 140.0f
#define ROW_Y 90.0f
#define TICKS_OF_A_WHOLE_JUMP 60

static struct script_machine machine;
static float flame_x;
static int motion_shown;
static int line_is_out;
static int mark_age;

static void note_cursor(int is_shown, float x, float y, float from_x, float from_y, int motion)
{
    (void)y;
    (void)from_x;
    (void)from_y;
    if (is_shown) {
        flame_x = x;
    }
    motion_shown = motion;
}

static void note_chain(const struct soul_chain *chain, int is_out)
{
    (void)chain;
    line_is_out = is_out;
}

static void note_mark(int is_shown, int core_info, int age_ticks, float x, float y)
{
    (void)core_info;
    (void)x;
    (void)y;
    mark_age = is_shown ? age_ticks : -1;
}

static const struct script_outputs outputs = { .soul_mark_changed = note_mark, .soul_cursor_moved = note_cursor, .soul_chain_moved = note_chain };

static void start_between_two_cores(void)
{
    static const char *const names[] = { "from", "to" };
    int index;

    script_machine_init(&machine, &outputs, SCRIPT_TIMING_REMASTER, NULL);
    machine.object_count = 2;
    for (index = 0; index < 2; index++) {
        machine.objects[index].name = names[index];
        machine.objects[index].actor.exists = 1;
        machine.objects[index].actor.is_visible = 1;
        machine.objects[index].actor.has_core = 1;
        machine.objects[index].actor.x = index == FROM ? (int)FROM_X : (int)TO_X;
        machine.objects[index].actor.y = (int)ROW_Y;
    }
    script_soul_set_first_core(&machine, FROM, 0);
    machine.mode_byte = NORMAL_PLAY_MODE;
    machine.soul.is_on = 1;
    script_soul_step_before_tasks(&machine);
}

static void check_the_soul_is_on_one_core_or_the_other(void)
{
    int line_was_out_at_the_change;
    int tick;

    line_was_out_at_the_change = 0;
    for (tick = 0; tick < TICKS_OF_A_WHOLE_JUMP; tick++) {
        int was_on;

        was_on = machine.soul.active_object;
        script_soul_step_before_tasks(&machine);
        CHECK(flame_x == (machine.soul.active_object == FROM ? FROM_X : TO_X));
        if (was_on == FROM && machine.soul.active_object == TO) {
            line_was_out_at_the_change = line_is_out && motion_shown == SCRIPT_SOUL_BEAM;
        }
    }
    CHECK_INT(machine.soul.active_object, TO);
    CHECK(line_was_out_at_the_change);
    CHECK(!line_is_out);
    CHECK_INT(motion_shown, SCRIPT_SOUL_RESTING);
}

static void test_a_scripted_jump_never_shows_the_soul_between_two_cores(void)
{
    start_between_two_cores();
    script_soul_travel_to_core(&machine, TO, 0);
    check_the_soul_is_on_one_core_or_the_other();
}

static void test_a_players_jump_never_shows_the_soul_between_two_cores_and_its_ring_waits(void)
{
    int tick;

    start_between_two_cores();
    script_soul_set_held(&machine, 1.0f, 0.0f);
    for (tick = 0; tick < TICKS_OF_A_WHOLE_JUMP && machine.soul.active_object == FROM; tick++) {
        script_soul_step_before_tasks(&machine);
        CHECK(flame_x == (machine.soul.active_object == FROM ? FROM_X : TO_X));
    }
    CHECK_INT(machine.soul.active_object, TO);
    CHECK(line_is_out);
    CHECK(mark_age >= 0 && mark_age <= 1);
}

static void send_the_line_until_it_connects(void)
{
    int tick;

    script_soul_travel_to_core(&machine, TO, 0);
    for (tick = 0; tick < TICKS_OF_A_WHOLE_JUMP && machine.soul.drag_ticks_left == 0; tick++) {
        script_soul_step_before_tasks(&machine);
    }
}

static void test_only_a_corpse_in_reach_takes_the_lightning(void)
{
    start_between_two_cores();
    machine.objects[TO].is_dead = 1;
    send_the_line_until_it_connects();
    CHECK(machine.soul.drag_ticks_left > 0);
    CHECK_INT(machine.soul.active_object, FROM);
    CHECK_INT(machine.soul.chain.state, SOUL_CHAIN_CONNECTED);
    start_between_two_cores();
    machine.objects[TO].is_dead = 1;
    machine.objects[TO].actor.x = 400;
    script_soul_travel_to_core(&machine, TO, 0);
    CHECK_INT(machine.soul.drag_ticks_left, 0);
    script_soul_step_before_tasks(&machine);
    CHECK_INT(machine.soul.active_object, FROM);
    CHECK(line_is_out);
}

static void test_a_soul_with_no_view_stays_when_the_core_is_out_of_reach(void)
{
    start_between_two_cores();
    machine.soul.is_on = 0;
    machine.objects[TO].actor.x = 400;
    script_soul_travel_to_core(&machine, TO, 0);
    CHECK_INT(machine.soul.active_object, FROM);
    machine.objects[TO].actor.x = (int)TO_X;
    script_soul_travel_to_core(&machine, TO, 0);
    CHECK_INT(machine.soul.active_object, TO);
}

int main(void)
{
    test_a_soul_with_no_view_stays_when_the_core_is_out_of_reach();
    test_only_a_corpse_in_reach_takes_the_lightning();
    test_a_scripted_jump_never_shows_the_soul_between_two_cores();
    test_a_players_jump_never_shows_the_soul_between_two_cores_and_its_ring_waits();
    return test_finish("unit/soul_jumps_at_once");
}
