#include <string.h>
#include "script_file.h"
#include "script_machine.h"
#include "test_support.h"

#define NORMAL_PLAY_MODE 3
#define ROW_Y 100
#define BODY_X 100
#define CORPSE_X 140
#define LAMP_X 60
#define BODY 0
#define CORPSE 1
#define LAMP 2
#define TICKS_TO_REACH_THE_CORPSE 200
#define TICKS_BEFORE_THE_LEAP_SWIRL 100
#define TICKS_TO_REACH_THE_LAMP 120
#define TICKS_FOR_THE_BUTTONS 60
#define TICKS_WHILE_JOINED 60

static struct script_machine machine;
static int ghost_colors_are_on;
static int flame_is_shown;
static int label_is_shown;
static int cores_marked;
static const char *lit_object;

static void soul_vision_changed(int is_on, int with_effect)
{
    (void)with_effect;
    ghost_colors_are_on = is_on;
}

static void on_cursor_moved(int is_shown, float x, float y, float from_x, float from_y, int motion)
{
    (void)x;
    (void)y;
    (void)from_x;
    (void)from_y;
    (void)motion;
    flame_is_shown = is_shown;
}

static void on_mark_changed(int is_shown, int core_info, int age_ticks, float x, float y)
{
    (void)core_info;
    (void)age_ticks;
    (void)x;
    (void)y;
    label_is_shown = is_shown;
}

static void on_core_marked(int object_index, int slot, float x, float y, enum script_core_color color, float opacity)
{
    (void)object_index;
    (void)slot;
    (void)x;
    (void)y;
    (void)color;
    (void)opacity;
    cores_marked = cores_marked + 1;
}

static void on_object_styled(const char *object_name, unsigned int class_id, int has_core, enum script_soul_look look, int is_dead, int is_scripted_view)
{
    (void)class_id;
    (void)has_core;
    (void)is_dead;
    (void)is_scripted_view;
    if (look == SCRIPT_SOUL_LOOK_ACTIVE) {
        lit_object = object_name;
    }
}

static const struct script_outputs view_outputs = {
    .soul_vision_changed = soul_vision_changed,
    .soul_cursor_moved = on_cursor_moved,
    .soul_mark_changed = on_mark_changed,
    .soul_core_marked = on_core_marked,
    .soul_object_styled = on_object_styled,
};
static unsigned char scene[SCRIPT_FILE_HEADER_SIZE + 16];

static void put_u16(unsigned char *at, unsigned int value)
{
    at[0] = (unsigned char)(value & 0xffu);
    at[1] = (unsigned char)(value >> 8);
}

static void place_core(int index, const char *name, int x)
{
    machine.objects[index].name = name;
    machine.objects[index].actor.exists = 1;
    machine.objects[index].actor.is_visible = 1;
    machine.objects[index].actor.has_core = 1;
    machine.objects[index].actor.x = x;
    machine.objects[index].actor.y = ROW_Y;
}

static void start_in_the_ghost_view_beside_a_corpse(void)
{
    static const unsigned int words[] = { 0x2f, 60000, 0x0 };
    unsigned int index;

    memset(scene, 0, sizeof(scene));
    memcpy(scene, "1LMG", 4);
    put_u16(&scene[0x08], sizeof(words) / sizeof(words[0]) * 2);
    for (index = 0; index < sizeof(words) / sizeof(words[0]); index++) {
        put_u16(&scene[SCRIPT_FILE_HEADER_SIZE + 2 * index], words[index]);
    }
    script_machine_init(&machine, &view_outputs, SCRIPT_TIMING_REMASTER, NULL);
    CHECK(script_machine_add_source(&machine, "a", scene, SCRIPT_FILE_HEADER_SIZE + sizeof(words) / sizeof(words[0]) * 2, NULL));
    CHECK(script_machine_start(&machine, "a"));
    machine.object_count = 3;
    place_core(BODY, "body", BODY_X);
    place_core(CORPSE, "corpse", CORPSE_X);
    place_core(LAMP, "lamp", LAMP_X);
    machine.objects[CORPSE].is_dead = 1;
    machine.mode_byte = NORMAL_PLAY_MODE;
    machine.pause_bit = 0;
    script_soul_set_first_core(&machine, BODY, 0);
    machine.soul.is_on = 1;
}

static void hold(float held_x, int ticks)
{
    int tick;

    for (tick = 0; tick < ticks; tick++) {
        script_soul_set_held(&machine, held_x, 0.0f);
        script_soul_step_before_tasks(&machine);
        machine.tick = machine.tick + 1;
    }
}

static void hold_right(int ticks)
{
    hold(1.0f, ticks);
}

static void connect_to_the_corpse(void)
{
    int tick;

    for (tick = 0; tick < TICKS_TO_REACH_THE_CORPSE && !machine.soul.dead_core_holds_the_tip; tick++) {
        hold_right(1);
    }
    CHECK(machine.soul.dead_core_holds_the_tip);
    CHECK_INT(machine.soul.reached_object, CORPSE);
    CHECK_INT(machine.soul.active_object, BODY);
}

static void test_the_stick_cannot_pull_the_chain_out_while_the_corpse_holds_it(void)
{
    start_in_the_ghost_view_beside_a_corpse();
    connect_to_the_corpse();
    hold(-1.0f, TICKS_BEFORE_THE_LEAP_SWIRL);
    CHECK_INT(machine.soul.active_object, BODY);
    CHECK(!machine.soul.tip_is_out);
}

static void test_the_corpse_lights_up_alone_from_the_connection_until_the_view_closes(void)
{
    int tick;

    start_in_the_ghost_view_beside_a_corpse();
    script_pills_register(&machine, SCRIPT_PILL_GHOST, 1);
    hold(0.0f, TICKS_FOR_THE_BUTTONS);
    CHECK(flame_is_shown);
    CHECK_INT(machine.soul.pills[SCRIPT_PILL_BACK].state != 0, 1);
    connect_to_the_corpse();
    hold(0.0f, 1);
    for (tick = 0; tick < TICKS_WHILE_JOINED; tick++) {
        cores_marked = 0;
        lit_object = "";
        machine.soul.mark_age_ticks = 1;
        hold(0.0f, 1);
        CHECK(machine.soul.is_on);
        CHECK(!flame_is_shown);
        CHECK(!label_is_shown);
        CHECK_INT(cores_marked, 0);
        CHECK_TEXT(lit_object, "corpse");
    }
    CHECK_INT(machine.soul.pills[SCRIPT_PILL_BACK].state, 0);
}

static void test_a_swap_hides_the_flame_and_leaves_both_linked_cores_to_the_strands(void)
{
    start_in_the_ghost_view_beside_a_corpse();
    machine.objects[CORPSE].is_dead = 0;
    machine.objects[BODY].actor.shape = 1;
    machine.objects[CORPSE].actor.shape = 1;
    hold(0.0f, 1);
    script_soul_make_ghost_active(&machine, SCRIPT_GHOST_MISSILE);
    script_soul_set_first_core(&machine, BODY, 0);
    CHECK(script_exchange_link(&machine, CORPSE, 0));
    cores_marked = 0;
    hold(0.0f, 1);
    CHECK(script_exchange_is_on(&machine));
    CHECK(!flame_is_shown);
    CHECK_INT(cores_marked, 1);
}

static void test_the_stick_moves_the_soul_again_once_the_view_reopens(void)
{
    start_in_the_ghost_view_beside_a_corpse();
    connect_to_the_corpse();
    hold_right(TICKS_BEFORE_THE_LEAP_SWIRL + 10);
    CHECK(!machine.soul.is_on);
    machine.soul.leap_message_at = -1;
    machine.pause_bit = 0;
    script_soul_run_command(&machine, "CustomSoulVision", "NoEffectStart");
    machine.soul.is_on = 1;
    hold(-1.0f, TICKS_TO_REACH_THE_LAMP);
    CHECK_INT(machine.soul.active_object, LAMP);
}

static void test_the_leap_takes_its_ghost_colors_off_even_when_the_view_closed_first(void)
{
    start_in_the_ghost_view_beside_a_corpse();
    connect_to_the_corpse();
    script_soul_run_command(&machine, "CustomSoulVision", "ReturnGame");
    CHECK(!machine.soul.is_on);
    CHECK_INT(ghost_colors_are_on, 0);
    hold(0.0f, TICKS_BEFORE_THE_LEAP_SWIRL - 10);
    CHECK_INT(ghost_colors_are_on, 1);
    hold(0.0f, 20);
    CHECK(machine.swirl_is_on);
    CHECK_INT(ghost_colors_are_on, 0);
}

int main(void)
{
    test_the_corpse_lights_up_alone_from_the_connection_until_the_view_closes();
    test_the_leap_takes_its_ghost_colors_off_even_when_the_view_closed_first();
    test_the_stick_cannot_pull_the_chain_out_while_the_corpse_holds_it();
    test_a_swap_hides_the_flame_and_leaves_both_linked_cores_to_the_strands();
    test_the_stick_moves_the_soul_again_once_the_view_reopens();
    return test_finish("unit/dead_core_holds_the_tip");
}
