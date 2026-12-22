#include <string.h>
#include "script_file.h"
#include "script_machine.h"
#include "test_support.h"

#define SPAWN_EFFECT 0xb0
#define NONE 0xffff
#define QUARTER_TURN 0x4000
#define THREE_QUARTER_TURNS 0xc000
#define ACTOR 5
#define SCALE_X_WORD 6
#define LAST_SPAWN_WORD 17

static struct script_machine machine;
static unsigned char scene[SCRIPT_FILE_HEADER_SIZE + 128];
static const char strings[] = "\0smoke\0";
static float spawned_x;
static float moved_x;
static float turned_degrees;
static int turned_mirrored;
static int turned_count;
static struct script_effect_setup setup;

static void on_effect_spawned(int id, const char *name, float x, float y)
{
    (void)id;
    (void)name;
    (void)y;
    spawned_x = x;
}

static void on_effect_moved(const char *name, float x, float y, float aim_degrees)
{
    (void)name;
    (void)y;
    (void)aim_degrees;
    moved_x = x;
}

static void on_effect_turned(const char *name, float degrees, int is_mirrored)
{
    CHECK_INT(strcmp(name, "smoke"), 0);
    turned_degrees = degrees;
    turned_mirrored = is_mirrored;
    turned_count = turned_count + 1;
}

static void on_effect_set_up(const char *name, const struct script_effect_setup *given)
{
    setup = *given;
    on_effect_turned(name, given->degrees, given->is_mirrored);
}

static const struct script_outputs outputs = { .effect_spawned = on_effect_spawned, .effect_moved = on_effect_moved, .effect_set_up = on_effect_set_up, .effect_turned = on_effect_turned };

static struct script_object *an_actor(int is_flipped)
{
    struct script_object *object;

    object = &machine.objects[ACTOR];
    object->actor.exists = 1;
    object->actor.x = 100;
    object->actor.y = 50;
    object->actor.is_flipped = is_flipped;
    return object;
}

static void start_the_scene(unsigned int own_turn, unsigned int is_mirrored)
{
    const unsigned int words[] = { SPAWN_EFFECT, 239, 0, 3, 0, 0, 0x1000, 0, 0x1000, 0, 1, NONE, NONE, own_turn, is_mirrored, NONE, 0, NONE, 0x2f, 600, 0 };
    unsigned int index;
    unsigned int code_size;

    memset(scene, 0, sizeof(scene));
    memcpy(scene, "1LMG", 4);
    code_size = (unsigned int)sizeof(words) / (unsigned int)sizeof(words[0]) * 2;
    scene[0x08] = (unsigned char)code_size;
    scene[0x0c] = sizeof(strings) - 1;
    for (index = 0; index < code_size / 2; index++) {
        scene[SCRIPT_FILE_HEADER_SIZE + 2 * index] = (unsigned char)(words[index] & 0xffu);
        scene[SCRIPT_FILE_HEADER_SIZE + 2 * index + 1] = (unsigned char)(words[index] >> 8);
    }
    memcpy(&scene[SCRIPT_FILE_HEADER_SIZE + code_size], strings, sizeof(strings) - 1);
    turned_count = 0;
    script_machine_init(&machine, &outputs, SCRIPT_TIMING_REMASTER, NULL);
    CHECK(script_machine_add_source(&machine, "a", scene, SCRIPT_FILE_HEADER_SIZE + code_size + (unsigned int)sizeof(strings) - 1, NULL));
    CHECK(script_machine_start(&machine, "a"));
}

static void test_a_scripted_effect_turns_against_the_clock_by_its_own_angle(void)
{
    start_the_scene(THREE_QUARTER_TURNS, 0);
    script_machine_tick(&machine);
    CHECK_INT(turned_count, 1);
    CHECK_INT((int)turned_degrees, -270);
    CHECK_INT(turned_mirrored, 0);
    start_the_scene(THREE_QUARTER_TURNS, 1);
    script_machine_tick(&machine);
    CHECK_INT((int)turned_degrees, 270);
    CHECK_INT(turned_mirrored, 1);
}

static void test_a_scripted_effect_is_told_its_size_and_whether_it_waits(void)
{
    start_the_scene(0, 0);
    scene[SCRIPT_FILE_HEADER_SIZE + 2 * SCALE_X_WORD + 1] = 0x20;
    scene[SCRIPT_FILE_HEADER_SIZE + 2 * LAST_SPAWN_WORD] = 1;
    scene[SCRIPT_FILE_HEADER_SIZE + 2 * LAST_SPAWN_WORD + 1] = 0;
    script_machine_tick(&machine);
    CHECK_INT((int)setup.scale_x, 2);
    CHECK_INT((int)setup.scale_y, 1);
    CHECK_INT(setup.runs_in_a_halted_world, 1);
    start_the_scene(0, 0);
    script_machine_tick(&machine);
    CHECK_INT(setup.runs_in_a_halted_world, 0);
}

static void spawn_from_a_motion_table(int is_flipped, int node, int is_mirrored, float offset_x)
{
    struct script_effect_hold hold;

    start_the_scene(0, 0);
    hold.node = node;
    hold.aim_node = -1;
    hold.own_degrees = script_machine_turn_degrees(QUARTER_TURN);
    hold.is_mirrored = is_mirrored;
    script_machine_spawn_table_effect(&machine, an_actor(is_flipped), 239, offset_x, 0.0f, "smoke", &hold);
}

static void test_an_effect_that_let_go_turns_over_with_its_actor(void)
{
    spawn_from_a_motion_table(0, -1, 0, 16.0f);
    CHECK_INT((int)spawned_x, 116);
    CHECK_INT((int)turned_degrees, -90);
    CHECK_INT(turned_mirrored, 0);
    spawn_from_a_motion_table(1, -1, 0, 16.0f);
    CHECK_INT((int)spawned_x, 84);
    CHECK_INT((int)turned_degrees, 90);
    CHECK_INT(turned_mirrored, 1);
    spawn_from_a_motion_table(1, -1, 1, 16.0f);
    CHECK_INT(turned_mirrored, 0);
}

static void test_an_attached_effect_follows_the_side_its_actor_faces(void)
{
    spawn_from_a_motion_table(1, 0, 0, 16.0f);
    CHECK_INT((int)spawned_x, 116);
    script_machine_move_anchored_effects(&machine);
    CHECK_INT((int)moved_x, 116);
    CHECK_INT(turned_mirrored, 1);
    machine.objects[ACTOR].actor.is_flipped = 0;
    script_machine_move_anchored_effects(&machine);
    CHECK_INT(turned_mirrored, 0);
    CHECK_INT((int)turned_degrees, -90);
}

static void test_a_second_effect_of_the_same_name_takes_the_first_ones_place(void)
{
    struct script_effect_hold hold;

    spawn_from_a_motion_table(0, 0, 0, 16.0f);
    memset(&hold, 0, sizeof(hold));
    hold.aim_node = -1;
    script_machine_spawn_table_effect(&machine, &machine.objects[ACTOR], 239, 40.0f, 0.0f, "smoke", &hold);
    turned_count = 0;
    script_machine_move_anchored_effects(&machine);
    CHECK_INT(turned_count, 1);
    CHECK_INT((int)moved_x, 140);
}

int main(void)
{
    test_a_scripted_effect_turns_against_the_clock_by_its_own_angle();
    test_a_scripted_effect_is_told_its_size_and_whether_it_waits();
    test_an_effect_that_let_go_turns_over_with_its_actor();
    test_an_attached_effect_follows_the_side_its_actor_faces();
    test_a_second_effect_of_the_same_name_takes_the_first_ones_place();
    return test_finish("unit/effects_turn_and_mirror");
}
