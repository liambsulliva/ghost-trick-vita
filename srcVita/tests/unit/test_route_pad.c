#include <stdio.h>
#include <string.h>
#include "script_file.h"
#include "script_input.h"
#include "script_machine.h"
#include "script_route.h"
#include "script_route_pad.h"
#include "test_support.h"

#define NORMAL_PLAY_MODE 3
#define DEMO_MODE 2
#define ROW_Y 100
#define BODY_X 100
#define GATE_X 140
#define TICKS_FOR_A_PILL_TO_SLIDE_IN 40
#define TICKS_FOR_A_MOVE 120
#define CHOOSE_DWELL_TICKS 200
#define TICKS_FOR_THE_REWIND 200
#define A_SONG 6
#define TICKS_FOR_A_DEAD_TALK_TO_START 5
#define TICKS_OF_THE_LIGHTNING 72
#define TICKS_FOR_A_REACH 200
#define TICKS_FOR_THE_TIME_LEAP 300
#define DEAD_TALK_GIMMICK_CLASS 0x2981d97eu
#define OPEN_CHOICE_OP 0x3b
#define GATE_OUT_OF_REACH 300
#define CAMERA_TARGET_AWAY 600
#define TICKS_FOR_A_CAMERA_SCROLL 900
#define CAMERA_STEP_MARGIN 96
#define CAMERA_VIEW_WIDTH 256

static struct script_machine machine;
static struct script_route_pad route_pad;
static struct script_input route_input;
static struct script_route route;
static const struct script_outputs no_outputs;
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

static void start_with_one_step(enum script_route_action action, const char *object, const char *wait)
{
    static const unsigned int words[] = { 0x2f, 60000, 0x0 };
    unsigned int index;

    memset(scene, 0, sizeof(scene));
    memcpy(scene, "1LMG", 4);
    put_u16(&scene[0x08], sizeof(words) / sizeof(words[0]) * 2);
    for (index = 0; index < sizeof(words) / sizeof(words[0]); index++) {
        put_u16(&scene[SCRIPT_FILE_HEADER_SIZE + 2 * index], words[index]);
    }
    memset(&route, 0, sizeof(route));
    snprintf(route.steps[0].script, sizeof(route.steps[0].script), "a");
    route.steps[0].action = action;
    snprintf(route.steps[0].object, sizeof(route.steps[0].object), "%s", object);
    snprintf(route.steps[0].wait, sizeof(route.steps[0].wait), "%s", wait);
    route.step_count = 1;
    script_machine_init(&machine, &no_outputs, SCRIPT_TIMING_REMASTER, NULL);
    machine.route = &route;
    machine.route_is_driving = 1;
    script_route_pad_reset(&route_pad);
    script_input_reset(&route_input);
    CHECK(script_machine_add_source(&machine, "a", scene, SCRIPT_FILE_HEADER_SIZE + sizeof(words) / sizeof(words[0]) * 2, NULL));
    CHECK(script_machine_start(&machine, "a"));
    machine.object_count = 2;
    place_core(0, "body", BODY_X);
    place_core(1, "gate", GATE_X);
    machine.mode_byte = NORMAL_PLAY_MODE;
    machine.pause_bit = 0;
    script_soul_set_first_core(&machine, 0, 0);
}

static void run_ticks(int ticks)
{
    int tick;

    for (tick = 0; tick < ticks; tick++) {
        struct input_state frame;

        script_route_pad_frame(&route_pad, &machine, &frame);
        script_input_frame(&route_input, &machine, &frame);
        script_soul_step_before_tasks(&machine);
        machine.tick = machine.tick + 1;
    }
}

static void test_the_pad_opens_the_ghost_view_only_once_its_pill_is_up(void)
{
    start_with_one_step(SCRIPT_ROUTE_GHOST_ON, "body", "playable");
    run_ticks(TICKS_FOR_A_PILL_TO_SLIDE_IN);
    CHECK(!machine.soul.is_on);
    script_soul_run_command(&machine, "Button", "Trick:On");
    run_ticks(TICKS_FOR_A_PILL_TO_SLIDE_IN);
    CHECK(machine.soul.is_on);
}

static void test_the_ghost_view_waits_for_a_trick_to_give_control_back(void)
{
    start_with_one_step(SCRIPT_ROUTE_GHOST_ON, "body", "no_talk");
    machine.mode_byte = DEMO_MODE;
    machine.soul.a_trick_is_playing_out = 1;
    script_soul_run_command(&machine, "Button", "Trick:On");
    run_ticks(TICKS_FOR_A_PILL_TO_SLIDE_IN * 2);
    CHECK(!machine.soul.is_on);
    CHECK(!script_pills_is_up(&machine, SCRIPT_PILL_GHOST));
    machine.mode_byte = SCRIPT_MODE_NORMAL;
    run_ticks(TICKS_FOR_A_PILL_TO_SLIDE_IN * 2);
    CHECK(machine.soul.is_on);
}

static void test_demo_mode_keeps_the_ghost_view_shut_while_input_is_off(void)
{
    start_with_one_step(SCRIPT_ROUTE_GHOST_ON, "body", "no_talk");
    machine.mode_byte = DEMO_MODE;
    machine.soul.input_is_off = 1;
    script_soul_run_command(&machine, "Button", "Trick:On");
    run_ticks(TICKS_FOR_A_PILL_TO_SLIDE_IN * 2);
    CHECK(!machine.soul.is_on);
    CHECK(!script_pills_is_up(&machine, SCRIPT_PILL_GHOST));
}

static void test_the_pad_moves_the_soul_with_the_stick(void)
{
    start_with_one_step(SCRIPT_ROUTE_MOVE, "gate", "view");
    run_ticks(1);
    machine.soul.is_on = 1;
    run_ticks(TICKS_FOR_A_MOVE);
    CHECK_INT(machine.soul.active_object, 1);
}

static void open_a_choice_of_two(void)
{
    static const unsigned int no_words[8];
    static const char *const events[2] = { "first", "second" };
    int index;

    for (index = 0; index < 2; index++) {
        machine.choice.panels[index].action = SCRIPT_CHOICE_SENDS_EVENT;
        machine.choice.panels[index].target = "body";
        machine.choice.panels[index].kind = "select";
        machine.choice.panels[index].event = events[index];
    }
    machine.choice.panel_count = 2;
    machine.choice.panel_limit = 2;
    machine.choice.control_is_up = 1;
    script_choice_run_op(&machine, NULL, OPEN_CHOICE_OP, no_words);
}

static void test_the_pad_picks_the_route_panel_only_once_the_step_has_begun(void)
{
    start_with_one_step(SCRIPT_ROUTE_CHOOSE, "second", "choice");
    route.steps[0].dwell_ticks = CHOOSE_DWELL_TICKS;
    open_a_choice_of_two();
    run_ticks(CHOOSE_DWELL_TICKS / 2);
    CHECK(machine.choice.is_open);
    run_ticks(CHOOSE_DWELL_TICKS * 2);
    CHECK(!machine.choice.is_open);
    CHECK_INT(machine.choice.chosen, 1);
    CHECK(script_soul_route_step(&machine) == NULL);
}

static int body_got(const char *verb, const char *arg)
{
    int index;

    for (index = 0; index < machine.objects[0].message_count; index++) {
        if (strcmp(machine.objects[0].messages[index].verb, verb) == 0 && strcmp(machine.objects[0].messages[index].arg, arg) == 0) {
            return 1;
        }
    }
    return 0;
}

static void test_the_pad_presses_the_rewind_button_once_it_is_up(void)
{
    start_with_one_step(SCRIPT_ROUTE_WAIT, "-", "ticks:1");
    machine.music_id = A_SONG;
    script_soul_run_command(&machine, "Timeleap", "SELECT");
    run_ticks(TICKS_FOR_THE_REWIND);
    CHECK_INT(machine.soul.rewind_select_ticks, 0);
    CHECK(body_got("timeleap", "jump"));
    CHECK_INT(machine.music_id, 0);
}

static void test_a_press_on_rewind_finishes_a_touch_step_before_its_dwell_ends(void)
{
    start_with_one_step(SCRIPT_ROUTE_TOUCH, "-", "timeleap_armed");
    route.steps[0].dwell_ticks = TICKS_FOR_THE_REWIND * 2;
    script_soul_run_command(&machine, "Timeleap", "SELECT");
    run_ticks(SCRIPT_REWIND_SLIDE_TICKS / 2);
    CHECK(script_soul_route_step(&machine) != NULL);
    run_ticks(SCRIPT_REWIND_SLIDE_TICKS);
    CHECK(script_soul_route_step(&machine) == NULL);
    CHECK(!body_got("timeleap", "jump"));
}

static void test_the_final_rewind_keeps_the_music(void)
{
    start_with_one_step(SCRIPT_ROUTE_WAIT, "-", "ticks:1");
    machine.music_id = A_SONG;
    script_soul_run_command(&machine, "Timeleap", "RESTART FINAL");
    run_ticks(TICKS_FOR_THE_REWIND);
    CHECK(body_got("timeleap", "jump"));
    CHECK_INT(machine.music_id, A_SONG);
}

static int gate_got(const char *verb, const char *arg)
{
    int index;

    for (index = 0; index < machine.objects[1].message_count; index++) {
        if (strcmp(machine.objects[1].messages[index].verb, verb) == 0 && strcmp(machine.objects[1].messages[index].arg, arg) == 0) {
            return 1;
        }
    }
    return 0;
}

static void test_a_dead_talk_from_a_living_core_is_a_core_talk(void)
{
    start_with_one_step(SCRIPT_ROUTE_DEAD_TALK, "-", "ticks:1");
    run_ticks(TICKS_FOR_A_DEAD_TALK_TO_START);
    CHECK(body_got("SYSTEM", "CORETALK"));
    CHECK(!body_got("SYSTEM", "DEADTALK"));
}

static void test_a_dead_talk_from_a_dead_core_talks_to_the_dead(void)
{
    start_with_one_step(SCRIPT_ROUTE_DEAD_TALK, "-", "ticks:1");
    machine.objects[1].is_dead = 1;
    script_soul_set_first_core(&machine, 1, 0);
    run_ticks(TICKS_FOR_A_DEAD_TALK_TO_START);
    CHECK(gate_got("SYSTEM", "DEADTALK"));
    CHECK(!body_got("SYSTEM", "DEADTALK"));
    CHECK(!gate_got("SYSTEM", "CORETALK"));
}

static void test_a_dead_talk_that_restarts_sends_nothing_again(void)
{
    start_with_one_step(SCRIPT_ROUTE_WAIT, "-", "ticks:1");
    script_soul_run_command(&machine, "DeadTalk", "Restart");
    CHECK_INT(machine.soul.dead_talk_is_on, 1);
    CHECK_INT(machine.swirl_is_on, 1);
    CHECK(!body_got("SYSTEM", "CORETALK"));
    CHECK(!body_got("SYSTEM", "DEADTALK"));
    machine.objects[1].is_dead = 1;
    script_soul_set_first_core(&machine, 1, 0);
    script_soul_run_command(&machine, "DeadTalk", "Restart");
    CHECK(!gate_got("SYSTEM", "DEADTALK"));
}

static int swirl_effects_played;
static int swirl_effect_was_on;

static void on_swirl_effect_played(int is_on)
{
    swirl_effects_played++;
    swirl_effect_was_on = is_on;
}

static void test_a_dead_talk_plays_the_swirl_opening_and_a_restart_does_not(void)
{
    static struct script_outputs effect_outputs;

    effect_outputs.swirl_effect_played = on_swirl_effect_played;
    start_with_one_step(SCRIPT_ROUTE_DEAD_TALK, "-", "ticks:1");
    machine.outputs = &effect_outputs;
    swirl_effects_played = 0;
    swirl_effect_was_on = 0;
    run_ticks(TICKS_FOR_A_DEAD_TALK_TO_START);
    CHECK(machine.swirl_is_on);
    CHECK_INT(swirl_effects_played, 1);
    CHECK_INT(swirl_effect_was_on, 1);
    script_soul_run_command(&machine, "DeadTalk", "Finish");
    CHECK(!machine.swirl_is_on);
    script_soul_run_command(&machine, "DeadTalk", "Restart");
    CHECK(machine.swirl_is_on);
    CHECK_INT(swirl_effects_played, 1);
    machine.outputs = &no_outputs;
}

static int reaches_marked;
static int steps_played_without_the_player;

static void on_marked(const char *what, const char *detail)
{
    (void)detail;
    if (strcmp(what, "core_reached") == 0) {
        reaches_marked++;
    } else if (strcmp(what, "route_no_player_input") == 0) {
        steps_played_without_the_player++;
    }
}

static const struct script_outputs marking_outputs = { .marked = on_marked };

static void count_the_marks(void)
{
    reaches_marked = 0;
    steps_played_without_the_player = 0;
    machine.outputs = &marking_outputs;
}

static void add_a_step(enum script_route_action action, const char *object, const char *wait)
{
    struct script_route_step *step;

    step = &route.steps[route.step_count];
    snprintf(step->script, sizeof(step->script), "a");
    step->action = action;
    snprintf(step->object, sizeof(step->object), "%s", object);
    snprintf(step->wait, sizeof(step->wait), "%s", wait);
    route.step_count = route.step_count + 1;
}

static void play_ticks_by_hand(int ticks)
{
    int tick;

    for (tick = 0; tick < ticks; tick++) {
        script_soul_step_before_tasks(&machine);
        machine.tick = machine.tick + 1;
    }
}

static void hold_right_until_the_chain_reaches_the_gate(void)
{
    int tick;

    machine.route_is_driving = 0;
    for (tick = 0; tick < TICKS_FOR_A_MOVE && !machine.soul.drag_is_a_reach; tick++) {
        script_soul_set_held(&machine, 1.0f, 0.0f);
        play_ticks_by_hand(1);
    }
    script_soul_set_held(&machine, 0.0f, 0.0f);
    CHECK(machine.soul.drag_is_a_reach);
    CHECK_INT(machine.soul.reached_object, 1);
}

static void reach_by_hand_for_a_gate_whose_body_handles(unsigned int gate_class, int gate_is_dead, const char *first_arg, const char *second_arg)
{
    start_with_one_step(SCRIPT_ROUTE_MOVE, "gate", "view");
    count_the_marks();
    machine.objects[1].actor.class_id = gate_class;
    machine.objects[1].is_dead = gate_is_dead;
    machine.objects[0].handler_count = second_arg != NULL ? 2 : 1;
    machine.objects[0].handlers[0].verb = "SYSTEM";
    machine.objects[0].handlers[0].arg = first_arg;
    machine.objects[0].handlers[1].verb = "SVTUTO";
    machine.objects[0].handlers[1].arg = second_arg;
    machine.soul.is_on = 1;
    hold_right_until_the_chain_reaches_the_gate();
}

static void check_the_camera_stays_on_the_soul(void)
{
    int tick;

    machine.room_bounds[0].width = 1024;
    machine.room_bounds[0].height = 1024;
    machine.camera_x = BODY_X - 128;
    for (tick = 0; tick < TICKS_OF_THE_LIGHTNING / 4; tick++) {
        play_ticks_by_hand(1);
        CHECK_INT(machine.camera_x, BODY_X - 128);
    }
}

static void check_the_line_stays_on_the_gate(void)
{
    CHECK(soul_chain_just_connected(&machine.soul.chain));
    CHECK_INT(machine.soul.drag_ticks_left, TICKS_OF_THE_LIGHTNING - 1);
    CHECK_INT(machine.soul.chain_pick_object, SCRIPT_NO_OBJECT);
    play_ticks_by_hand(1);
    CHECK_INT(machine.soul.chain.state, SOUL_CHAIN_CONNECTED);
    CHECK(machine.soul.chain.x[SOUL_CHAIN_TIP] - machine.soul.chain.x[0] == (float)(GATE_X - BODY_X));
}

static void test_reaching_a_dead_talk_core_starts_its_talk_after_the_lightning_and_the_soul_stays(void)
{
    reach_by_hand_for_a_gate_whose_body_handles(DEAD_TALK_GIMMICK_CLASS, 0, "DEADTALK", NULL);
    CHECK(!machine.soul.dead_talk_is_on);
    check_the_line_stays_on_the_gate();
    check_the_camera_stays_on_the_soul();
    play_ticks_by_hand(TICKS_OF_THE_LIGHTNING / 2);
    CHECK(!machine.soul.dead_talk_is_on);
    CHECK(!gate_got("SYSTEM", "DEADTALK"));
    play_ticks_by_hand(TICKS_OF_THE_LIGHTNING);
    CHECK(machine.soul.dead_talk_is_on);
    CHECK(gate_got("SYSTEM", "DEADTALK"));
    CHECK_INT(machine.soul.active_object, 0);
    CHECK_TEXT(machine.active_core_name, "body");
    CHECK(!machine.soul.question_is_open);
    CHECK_INT(reaches_marked, 1);
    machine.outputs = &no_outputs;
}

static void test_reaching_the_other_ghosts_core_starts_a_core_talk_and_the_soul_stays(void)
{
    start_with_one_step(SCRIPT_ROUTE_MOVE, "gate", "view");
    machine.objects[0].handler_count = 1;
    machine.objects[0].handlers[0].verb = "SYSTEM";
    machine.objects[0].handlers[0].arg = "CORETALK";
    machine.soul.ghost_core_objects[SCRIPT_GHOST_MISSILE] = 1;
    machine.soul.ghost_core_slots[SCRIPT_GHOST_MISSILE] = 0;
    machine.soul.is_on = 1;
    hold_right_until_the_chain_reaches_the_gate();
    play_ticks_by_hand(TICKS_FOR_A_REACH);
    CHECK(machine.soul.dead_talk_is_on);
    CHECK(body_got("SYSTEM", "CORETALK"));
    CHECK(!gate_got("SYSTEM", "DEADTALK"));
    CHECK_INT(machine.soul.active_object, 0);
    CHECK_INT(machine.soul.ghost_core_objects[SCRIPT_GHOST_MISSILE], 1);
    CHECK(!machine.soul.question_is_open);
}

static void test_reaching_the_other_ghosts_core_again_after_its_talk_moves_the_soul_onto_it(void)
{
    int tick;

    test_reaching_the_other_ghosts_core_starts_a_core_talk_and_the_soul_stays();
    script_soul_run_command(&machine, "DeadTalk", "Finish");
    CHECK(!machine.soul.dead_talk_is_on);
    for (tick = 0; tick < TICKS_FOR_A_MOVE && machine.soul.active_object != 1; tick++) {
        script_soul_set_held(&machine, 1.0f, 0.0f);
        play_ticks_by_hand(1);
    }
    script_soul_set_held(&machine, 0.0f, 0.0f);
    CHECK_INT(machine.soul.active_object, 1);
    CHECK(!machine.soul.dead_talk_is_on);
    CHECK(!machine.soul.drag_is_a_reach);
}

static void test_reaching_a_corpse_starts_its_time_leap_and_the_soul_stays(void)
{
    int slot;

    reach_by_hand_for_a_gate_whose_body_handles(0, 1, "SV_DEADCORE", NULL);
    play_ticks_by_hand(TICKS_OF_THE_LIGHTNING);
    CHECK(body_got("SYSTEM", "SV_DEADCORE"));
    CHECK(machine.soul.leap_swirl_at > (long long)machine.tick);
    CHECK(machine.soul.dead_core_holds_the_tip);
    CHECK(!machine.soul.dead_talk_is_on);
    CHECK(!gate_got("SYSTEM", "DEADTALK"));
    CHECK_INT(machine.soul.active_object, 0);
    CHECK_INT(machine.soul.reached_object, 1);
    CHECK_TEXT(machine.active_core_name, "gate");
    CHECK_INT(script_soul_core_the_scripts_see(&machine, &slot), 1);
    CHECK(!machine.soul.question_is_open);
    CHECK(!script_soul_ghost_view_offers_a_trick(&machine));
    play_ticks_by_hand(TICKS_FOR_THE_TIME_LEAP);
    CHECK(!machine.soul.is_on);
    CHECK(body_got("timeleap", "start"));
    CHECK(!machine.pause_bit);
    CHECK_INT(machine.soul.active_object, 0);
    machine.outputs = &no_outputs;
}

static void test_a_scene_waiting_on_the_dead_core_starts_the_dead_talk_when_the_corpse_is_reached(void)
{
    reach_by_hand_for_a_gate_whose_body_handles(0, 1, "SV_DEADCORE", "onClick");
    play_ticks_by_hand(TICKS_FOR_A_REACH);
    CHECK(machine.soul.dead_talk_is_on);
    CHECK(gate_got("SYSTEM", "DEADTALK"));
    CHECK_INT(machine.soul.active_object, 0);
    machine.outputs = &no_outputs;
}

static void test_a_living_core_no_ghost_holds_is_a_plain_move(void)
{
    start_with_one_step(SCRIPT_ROUTE_MOVE, "gate", "view");
    machine.objects[0].handler_count = 1;
    machine.objects[0].handlers[0].verb = "SYSTEM";
    machine.objects[0].handlers[0].arg = "CORETALK";
    run_ticks(1);
    machine.soul.is_on = 1;
    run_ticks(TICKS_FOR_A_MOVE);
    CHECK_INT(machine.soul.active_object, 1);
    CHECK(!machine.soul.dead_talk_is_on);
    CHECK_INT(machine.soul.reached_object, -1);
}

static void make_the_gate_a_dead_talk_core(void)
{
    machine.objects[1].actor.class_id = DEAD_TALK_GIMMICK_CLASS;
    machine.objects[0].handler_count = 1;
    machine.objects[0].handlers[0].verb = "SYSTEM";
    machine.objects[0].handlers[0].arg = "DEADTALK";
}

static void test_the_pad_does_a_dead_talk_step_by_reaching(void)
{
    start_with_one_step(SCRIPT_ROUTE_DEAD_TALK, "gate", "view");
    count_the_marks();
    make_the_gate_a_dead_talk_core();
    run_ticks(1);
    machine.soul.is_on = 1;
    run_ticks(TICKS_FOR_A_REACH);
    CHECK(machine.soul.dead_talk_is_on);
    CHECK(gate_got("SYSTEM", "DEADTALK"));
    CHECK_INT(machine.soul.active_object, 0);
    CHECK_INT(machine.soul.dead_talks_begun_by_a_reach, 1);
    CHECK_INT(reaches_marked, 1);
    CHECK_INT(steps_played_without_the_player, 0);
    CHECK(script_soul_route_step(&machine) == NULL);
    machine.outputs = &no_outputs;
}

static void test_a_move_onto_a_dead_talk_core_reaches_it_and_its_dead_talk_step_passes(void)
{
    start_with_one_step(SCRIPT_ROUTE_MOVE, "gate", "view");
    add_a_step(SCRIPT_ROUTE_DEAD_TALK, "gate", "view & core:gate & no_talk");
    count_the_marks();
    make_the_gate_a_dead_talk_core();
    run_ticks(1);
    machine.soul.is_on = 1;
    run_ticks(TICKS_FOR_A_REACH);
    CHECK(machine.soul.dead_talk_is_on);
    CHECK_INT(machine.soul.active_object, 0);
    CHECK_INT(reaches_marked, 1);
    CHECK_INT(steps_played_without_the_player, 0);
    CHECK(script_soul_route_step(&machine) == NULL);
    machine.outputs = &no_outputs;
}

static void test_the_pad_opens_the_view_for_a_dead_talk_and_closes_it_after(void)
{
    start_with_one_step(SCRIPT_ROUTE_DEAD_TALK, "gate", "playable");
    count_the_marks();
    make_the_gate_a_dead_talk_core();
    script_soul_run_command(&machine, "Button", "Trick:On");
    run_ticks(TICKS_FOR_A_PILL_TO_SLIDE_IN + TICKS_FOR_A_REACH);
    CHECK(machine.soul.dead_talk_is_on);
    CHECK(machine.soul.is_on);
    CHECK_INT(steps_played_without_the_player, 0);
    script_soul_run_command(&machine, "DeadTalk", "Finish");
    run_ticks(TICKS_FOR_A_PILL_TO_SLIDE_IN * 2);
    CHECK(!machine.soul.is_on);
    CHECK_INT(machine.soul.active_object, 0);
    machine.outputs = &no_outputs;
}

static void test_the_pad_opens_the_ghost_view_once_the_next_core_comes_within_reach(void)
{
    start_with_one_step(SCRIPT_ROUTE_GHOST_ON, "body", "reach:gate&playable");
    machine.objects[1].actor.x = BODY_X + GATE_OUT_OF_REACH;
    script_soul_run_command(&machine, "Button", "Trick:On");
    run_ticks(TICKS_FOR_A_PILL_TO_SLIDE_IN);
    CHECK(!machine.soul.is_on);
    machine.objects[1].actor.x = GATE_X;
    run_ticks(TICKS_FOR_A_PILL_TO_SLIDE_IN);
    CHECK(machine.soul.is_on);
}

static void test_the_pad_does_not_push_toward_a_core_out_of_reach(void)
{
    start_with_one_step(SCRIPT_ROUTE_MOVE, "gate", "view");
    machine.objects[1].actor.x = BODY_X + 300;
    run_ticks(1);
    machine.soul.is_on = 1;
    run_ticks(TICKS_FOR_A_MOVE);
    CHECK_INT(machine.soul.active_object, 0);
    CHECK(!machine.soul.tip_is_out);
}

static void start_a_move_with_missile_and_cores(int count)
{
    start_with_one_step(SCRIPT_ROUTE_MOVE, "gate", "view");
    machine.object_count = count;
    script_soul_make_ghost_active(&machine, SCRIPT_GHOST_MISSILE);
}

static int moved_to_the_gate_past(int stepping_stone)
{
    int tick;
    int touched;

    run_ticks(1);
    machine.soul.is_on = 1;
    touched = 0;
    for (tick = 0; tick < TICKS_FOR_A_MOVE * 2 && machine.soul.active_object != 1; tick++) {
        run_ticks(1);
        touched = touched || machine.soul.active_object == stepping_stone;
    }
    return machine.soul.active_object == 1 && !touched;
}

static void test_a_core_on_the_line_is_the_hop_a_push_takes(void)
{
    int hop_object;
    int hop_slot;

    start_a_move_with_missile_and_cores(3);
    machine.objects[1].actor.x = BODY_X + 90;
    place_core(2, "lantern", BODY_X + 40);
    machine.objects[2].actor.y = ROW_Y + 3;
    CHECK(script_soul_route_hop(&machine, 1, 0, &hop_object, &hop_slot));
    CHECK_INT(hop_object, 2);
}

static void test_the_pad_aims_past_a_core_a_slanted_push_can_miss(void)
{
    int hop_object;
    int hop_slot;
    float aim_x;
    float aim_y;

    start_a_move_with_missile_and_cores(3);
    machine.objects[1].actor.x = BODY_X + 90;
    place_core(2, "lantern", BODY_X + 50);
    machine.objects[2].actor.y = ROW_Y + 13;
    CHECK(script_soul_route_hop(&machine, 1, 0, &hop_object, &hop_slot));
    CHECK_INT(hop_object, 1);
    CHECK(script_soul_route_hop_aim(&machine, 1, 0, &aim_x, &aim_y));
    CHECK(aim_y < (float)ROW_Y);
    CHECK(moved_to_the_gate_past(2));
}

static void test_a_missile_hop_never_steps_from_a_core_to_one_of_its_shape(void)
{
    int hop_object;
    int hop_slot;

    start_a_move_with_missile_and_cores(4);
    machine.objects[1].actor.x = BODY_X + 300;
    place_core(2, "first_twin", BODY_X + 100);
    place_core(3, "second_twin", BODY_X + 200);
    machine.objects[2].actor.shape = 7;
    machine.objects[3].actor.shape = 7;
    CHECK(!script_soul_route_hop(&machine, 1, 0, &hop_object, &hop_slot));
    machine.objects[3].actor.shape = 0;
    CHECK(script_soul_route_hop(&machine, 1, 0, &hop_object, &hop_slot));
    CHECK_INT(hop_object, 2);
}

static void test_the_route_searches_again_only_when_a_core_moves(void)
{
    unsigned int searches;
    int hop_object;
    int hop_slot;
    float aim_x;
    float aim_y;
    int tick;

    start_a_move_with_missile_and_cores(3);
    machine.objects[1].actor.x = BODY_X + 90;
    place_core(2, "lantern", BODY_X + 40);
    CHECK(script_soul_route_hop_aim(&machine, 1, 0, &aim_x, &aim_y));
    searches = script_soul_route_searches();
    for (tick = 0; tick < 30; tick++) {
        CHECK(script_soul_route_hop(&machine, 1, 0, &hop_object, &hop_slot));
        CHECK(script_soul_route_hop_aim(&machine, 1, 0, &aim_x, &aim_y));
    }
    CHECK_INT(script_soul_route_searches(), searches);
    CHECK_INT(hop_object, 2);
    machine.objects[2].actor.y = ROW_Y + 200;
    CHECK(script_soul_route_hop(&machine, 1, 0, &hop_object, &hop_slot));
    CHECK_INT(script_soul_route_searches(), searches + 1u);
    CHECK_INT(hop_object, 1);
}

static void test_a_hop_search_tests_only_the_cores_a_tip_can_reach(void)
{
    static const char *far_names[] = { "far0", "far1", "far2", "far3", "far4", "far5", "far6", "far7", "far8", "far9" };
    unsigned int tests_before;
    int hop_object;
    int hop_slot;
    int index;

    start_a_move_with_missile_and_cores(13);
    machine.objects[1].actor.x = BODY_X + 90;
    place_core(2, "lantern", BODY_X + 40);
    for (index = 0; index < 10; index++) {
        place_core(3 + index, far_names[index], BODY_X + 2000 + 400 * index);
    }
    tests_before = script_soul_tip_tests();
    CHECK(script_soul_route_hop(&machine, 1, 0, &hop_object, &hop_slot));
    CHECK_INT(hop_object, 2);
    CHECK(script_soul_tip_tests() - tests_before < 400u);
}

static void test_a_began_wait_holds_only_just_after_the_act_starts(void)
{
    start_with_one_step(SCRIPT_ROUTE_WAIT, "-", "began:gate:gate_a");
    route.steps[0].dwell_ticks = TICKS_FOR_A_MOVE;
    machine.objects[1].current_act = "gate_a";
    machine.objects[1].act_began_tick = machine.tick;
    machine.tick = machine.tick + 100;
    run_ticks(TICKS_FOR_A_MOVE);
    CHECK_INT(machine.soul.route_step, 0);
    machine.objects[1].current_act = "gate_b";
    machine.objects[1].act_began_tick = machine.tick;
    run_ticks(TICKS_FOR_A_DEAD_TALK_TO_START);
    CHECK_INT(machine.soul.route_step, 0);
    machine.objects[1].current_act = "gate_a";
    machine.objects[1].act_began_tick = machine.tick;
    run_ticks(TICKS_FOR_A_DEAD_TALK_TO_START);
    CHECK_INT(machine.soul.route_step, 1);
}

static void test_a_near_wait_holds_while_two_actors_are_close_along_x(void)
{
    start_with_one_step(SCRIPT_ROUTE_WAIT, "-", "near:gate:body:16");
    route.steps[0].dwell_ticks = TICKS_FOR_A_MOVE;
    machine.objects[1].actor.x = BODY_X + 17;
    run_ticks(TICKS_FOR_A_DEAD_TALK_TO_START);
    CHECK_INT(machine.soul.route_step, 0);
    machine.objects[1].actor.x = BODY_X + 16;
    run_ticks(TICKS_FOR_A_MOVE + TICKS_FOR_A_DEAD_TALK_TO_START);
    CHECK_INT(machine.soul.route_step, 1);
}

static void test_a_cores_wait_holds_while_two_first_cores_are_within_a_distance(void)
{
    start_with_one_step(SCRIPT_ROUTE_WAIT, "-", "cores:gate:body:16");
    route.steps[0].dwell_ticks = TICKS_FOR_A_MOVE;
    machine.objects[1].actor.x = BODY_X + 17;
    run_ticks(TICKS_FOR_A_DEAD_TALK_TO_START);
    CHECK_INT(machine.soul.route_step, 0);
    machine.objects[1].actor.x = BODY_X + 12;
    machine.objects[1].actor.y = ROW_Y + 12;
    run_ticks(TICKS_FOR_A_DEAD_TALK_TO_START);
    CHECK_INT(machine.soul.route_step, 0);
    machine.objects[1].actor.y = ROW_Y + 10;
    run_ticks(TICKS_FOR_A_MOVE + TICKS_FOR_A_DEAD_TALK_TO_START);
    CHECK_INT(machine.soul.route_step, 1);
}

static void test_a_frame_wait_holds_while_an_actor_shows_one_frame(void)
{
    start_with_one_step(SCRIPT_ROUTE_WAIT, "-", "frame:body:11");
    route.steps[0].dwell_ticks = TICKS_FOR_A_MOVE;
    machine.objects[0].actor.frame_number = 10;
    run_ticks(TICKS_FOR_A_DEAD_TALK_TO_START);
    CHECK_INT(machine.soul.route_step, 0);
    machine.objects[0].actor.frame_number = 11;
    run_ticks(TICKS_FOR_A_MOVE + TICKS_FOR_A_DEAD_TALK_TO_START);
    CHECK_INT(machine.soul.route_step, 1);
}

static void test_a_camera_step_scrolls_until_its_object_is_in_view(void)
{
    int camera_before;
    int across;

    start_with_one_step(SCRIPT_ROUTE_CAMERA, "gate", "playable");
    machine.objects[1].actor.x = BODY_X + CAMERA_TARGET_AWAY;
    camera_before = machine.camera_x;
    run_ticks(TICKS_FOR_A_PILL_TO_SLIDE_IN);
    CHECK(machine.camera_x > camera_before);
    CHECK_INT(machine.soul.route_step, 0);
    run_ticks(TICKS_FOR_A_CAMERA_SCROLL);
    across = machine.objects[1].actor.x - (machine.camera_x - machine.world_origin_x);
    CHECK(across >= CAMERA_STEP_MARGIN && across <= CAMERA_VIEW_WIDTH - CAMERA_STEP_MARGIN);
    CHECK_INT(machine.soul.route_step, 1);
    CHECK_INT(machine.soul.is_on, 0);
}

static void test_a_fast_forward_presses_through_a_page_at_once(void)
{
    struct input_state frame;

    start_with_one_step(SCRIPT_ROUTE_WAIT, "body", "");
    machine.talk.phase = SCRIPT_TALK_WAITING;
    script_route_pad_frame(&route_pad, &machine, &frame);
    CHECK((frame.pressed & INPUT_CROSS) == 0);
    script_route_pad_reset(&route_pad);
    route_pad.reads_at_once = 1;
    script_route_pad_frame(&route_pad, &machine, &frame);
    CHECK((frame.pressed & INPUT_CROSS) != 0);
}

static void test_a_fast_forward_leaves_a_page_still_writing_alone(void)
{
    struct input_state frame;

    start_with_one_step(SCRIPT_ROUTE_WAIT, "body", "");
    route_pad.reads_at_once = 1;
    machine.talk.phase = SCRIPT_TALK_REVEALING;
    script_route_pad_frame(&route_pad, &machine, &frame);
    CHECK((frame.pressed & INPUT_CROSS) == 0);
    machine.talk.phase = SCRIPT_TALK_OPENING;
    script_route_pad_frame(&route_pad, &machine, &frame);
    CHECK((frame.pressed & INPUT_CROSS) == 0);
}

int main(void)
{
    test_a_fast_forward_presses_through_a_page_at_once();
    test_a_fast_forward_leaves_a_page_still_writing_alone();
    test_a_dead_talk_plays_the_swirl_opening_and_a_restart_does_not();
    test_a_camera_step_scrolls_until_its_object_is_in_view();
    test_the_pad_opens_the_ghost_view_only_once_its_pill_is_up();
    test_the_pad_opens_the_ghost_view_once_the_next_core_comes_within_reach();
    test_the_pad_moves_the_soul_with_the_stick();
    test_the_pad_does_not_push_toward_a_core_out_of_reach();
    test_a_core_on_the_line_is_the_hop_a_push_takes();
    test_the_pad_aims_past_a_core_a_slanted_push_can_miss();
    test_a_missile_hop_never_steps_from_a_core_to_one_of_its_shape();
    test_the_route_searches_again_only_when_a_core_moves();
    test_a_hop_search_tests_only_the_cores_a_tip_can_reach();
    test_a_began_wait_holds_only_just_after_the_act_starts();
    test_a_near_wait_holds_while_two_actors_are_close_along_x();
    test_a_cores_wait_holds_while_two_first_cores_are_within_a_distance();
    test_a_frame_wait_holds_while_an_actor_shows_one_frame();
    test_the_pad_picks_the_route_panel_only_once_the_step_has_begun();
    test_the_pad_presses_the_rewind_button_once_it_is_up();
    test_a_press_on_rewind_finishes_a_touch_step_before_its_dwell_ends();
    test_the_final_rewind_keeps_the_music();
    test_a_dead_talk_from_a_living_core_is_a_core_talk();
    test_a_dead_talk_from_a_dead_core_talks_to_the_dead();
    test_a_dead_talk_that_restarts_sends_nothing_again();
    test_reaching_a_dead_talk_core_starts_its_talk_after_the_lightning_and_the_soul_stays();
    test_reaching_the_other_ghosts_core_starts_a_core_talk_and_the_soul_stays();
    test_reaching_the_other_ghosts_core_again_after_its_talk_moves_the_soul_onto_it();
    test_reaching_a_corpse_starts_its_time_leap_and_the_soul_stays();
    test_a_scene_waiting_on_the_dead_core_starts_the_dead_talk_when_the_corpse_is_reached();
    test_a_living_core_no_ghost_holds_is_a_plain_move();
    test_the_pad_does_a_dead_talk_step_by_reaching();
    test_a_move_onto_a_dead_talk_core_reaches_it_and_its_dead_talk_step_passes();
    test_the_pad_opens_the_view_for_a_dead_talk_and_closes_it_after();
    test_the_ghost_view_waits_for_a_trick_to_give_control_back();
    test_demo_mode_keeps_the_ghost_view_shut_while_input_is_off();
    return test_finish("unit/route_pad");
}
