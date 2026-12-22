#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "script_background_loop.h"
#include "script_classes.h"
#include "script_machine.h"
#include "ds_units.h"
#include "soul_chain.h"
#include "stick_aim.h"

#define SOUL_VISION_MESSAGE_AFTER_TICKS 90
#define ROUTE_WAIT_MOST_TICKS 30000u
#define FIRST_CORE_DISABLED_BIT 1
#define SECOND_CORE_DISABLED_BIT 2
#define ROUTE_ACTION_MOST_TICKS 1800u
#define ROUTE_TICKS_TO_REACH_A_DEAD_TALK 900u
#define SOUL_TOUCH_GRAB_DS_PIXELS 16.0f
#define SOUL_PEN_DEAD_ZONE_DS_PIXELS 3.0f
#define SOUL_JUMP_SOUND_KIND 16
#define GHOST_TIP_FOLLOW_LEFT 32
#define GHOST_TIP_FOLLOW_RIGHT 224
#define GHOST_TIP_FOLLOW_TOP 32
#define GHOST_TIP_FOLLOW_BOTTOM 160
#define SOUL_TIP_DS_PIXELS_PER_TICK 6.0f
#define SOUL_TIP_PICKUP_NEAR 16.0f
#define SOUL_TIP_PICKUP_FAR 35.0f
#define SOUL_TIP_PICKUP_OFF_LINE 3.0f
#define SOUL_TIP_SHORTEST_PICKUP 1.0f
#define SOUL_TIP_LENGTH_FOR_SHORTEST_PICKUP 4.0f
#define SOUL_TIP_LENGTH_FOR_ANY_PICKUP 32.0f
#define ROUTE_ACT_JUST_BEGAN_TICKS 30u
#define ROUTE_CAMERA_MARGIN_X 96
#define ROUTE_CAMERA_MARGIN_Y 72
#define ROUTE_NEAR_PIXELS_SEPARATOR ':'
#define ROUTE_NEAR_NAME_MAX 64
#define NO_CORE (-1)
#define SOUL_LIGHTNING_TICKS 72
#define DEAD_TRICK_LIGHT_SOUND_KIND 28
#define DEAD_TRICK_LIGHT_TICKS 78
#define DEAD_TRICK_MUSIC_ID 9
#define DEAD_TRICK_MUSIC_STOP_FADE_TICKS 0
#define SOUL_POSSESSION_FLASH_TICKS 18
#define SOUL_POSSESSION_SPARK_TICKS 148
#define TRICK_ACTION_AFTER_TICKS 8
#define TIME_JUMP_AFTER_TICKS 30
#define GAME_OVER_MENU_TICKS 60
#define TIME_JUMP_MOVIE "time_jump"
#define COUNTDOWN_DEFAULT_INTERVAL 300
#define COUNTDOWN_ZERO_STEP 3
#define COUNTDOWN_ENDING_STEP 4
#define FATE_LEVEL_MOST 7
#define FATE_LEVEL_LOWEST_WIPE 2
#define FATE_LEVEL_HIGHEST_WIPE 4
#define FATE_SECTION_FLAG 0x1020u
#define EYECATCH_FRAMES 114
#define EYECATCH_FRAMES_WITH_HOURGLASS 124
#define EYECATCH_RELEASE_TICKS 3
#define EYECATCH_SOUND_TRICK 11
#define EYECATCH_SOUND_UPDATE 12
#define EYECATCH_SOUND_NUMBER 13
#define FIRST_PHONE_BORDER_EFFECT 48
#define LAST_PHONE_BORDER_EFFECT 49
#define PHONE_EFFECT_READY_AFTER_TICKS 50
#define PHONE_EFFECT_END_AFTER_TICKS 18
#define WHITE_WIPE_EFFECT 50
#define GREY_WORLD_EFFECT 53
#define WHITE_WIPE_FULL_EVENT_TICK 60
#define WHITE_WIPE_READY_TO_LEAVE_TICK 110
#define WHITE_WIPE_OUT_TICKS 90
#define WHITE_WIPE_FIRST_SIZE 0.1f
#define CAMERA_FREE_SPEED_PIXELS 4
#define FREE_CAMERA_CORE_SLACK 1.0f
#define BALLOON_NAMED_BY_LABEL "label"


enum tutorial_mode {
    TUTORIAL_NONE,
    TUTORIAL_TOUCH_CHECK,
    TUTORIAL_MOVE
};

#define GHOST_FOLLOW_LEFT 124
#define GHOST_FOLLOW_RIGHT 132
#define GHOST_FOLLOW_TOP 92
#define GHOST_FOLLOW_BOTTOM 100
#define GHOST_FOLLOW_STEP 4
#define NORMAL_FOLLOW_LEFT 16
#define NORMAL_FOLLOW_RIGHT 240
#define NORMAL_FOLLOW_TOP 8
#define NORMAL_FOLLOW_BOTTOM 176
#define NORMAL_FOLLOW_STEP_X 5.5f
#define NORMAL_FOLLOW_STEP_Y 4.0f
#define NORMAL_FOLLOW_FADE 0.953125f
#define NORMAL_FOLLOW_STOPS_BELOW 0.25f
#define NORMAL_FOLLOW_WAITS_TICKS 4
#define LEAP_SPOKES_AFTER_TICKS 87
#define LEAP_SWIRL_AFTER_TICKS 102
#define LEAP_MESSAGE_AFTER_TICKS 282
#define REWIND_PRESS_TO_MOVIE_TICKS 63
#define REWIND_FADE_TICKS 30
#define MARK_IS_OFF -1
#define MARK_LAST_TICK 165
#define MARK_REPEAT_TICKS 260
#define NO_CORE_INFO -1
#define MARK_TICKS_BEFORE_THE_CORE_SHOWS 30
#define MARK_AFTER_LEAVING_TICKS 5
#define MARK_SOUND_KIND 18
#define TRICK_REFUSED_SOUND_KIND 4
#define CANCEL_SOUND_KIND 3
#define PILL_HOLD_AFTER_VIEW_CHANGE 2
#define PILL_HOLD_AFTER_TRICK 1
#define SOUL_VIEW_ENTER_TICKS 33
#define SOUL_VIEW_LEAVE_TICKS 13
#define SOUL_LEAVE_SOUND_KIND 15
#define CHARACTER_SWITCH_SOUND_KIND 31
#define CHARACTER_SWITCH_PAN_SPEED 0x10000
#define QUIET_LEAVING_FLAG 0x1003

static const char *const core_verbs[SCRIPT_CORE_SLOT_COUNT] = { "core", "core1" };
static const char *const fate_wipe_clips[] = { "TIME_1", "TIME_2", "TIME_3" };
static const char *const countdown_clips[] = { "DEATH_COUNT_3", "DEATH_COUNT_2", "DEATH_COUNT_1", "DEATH_COUNT_0" };

static int object_shows_a_core(const struct script_object *object, int slot)
{
    const struct script_actor *actor;

    actor = &object->actor;
    if (!actor->exists || !actor->is_visible || actor->is_hard_hidden || actor->is_frozen_and_hidden) {
        return 0;
    }
    return slot == 1 ? actor->has_second_core : actor->has_core;
}

static int object_can_be_a_core(const struct script_object *object, int slot)
{
    return object_shows_a_core(object, slot) && !(object->actor.disabled_cores & (slot == 1 ? SECOND_CORE_DISABLED_BIT : FIRST_CORE_DISABLED_BIT));
}

//* native func_020595cc counts the enabled cores whether or not the object is in view
static int object_has_an_enabled_core(const struct script_actor *actor)
{
    return (actor->has_core && !(actor->disabled_cores & FIRST_CORE_DISABLED_BIT)) || (actor->has_second_core && !(actor->disabled_cores & SECOND_CORE_DISABLED_BIT));
}

static void core_position(const struct script_machine *machine, int object_index, int slot, float *x, float *y)
{
    const struct script_actor *actor;

    actor = &machine->objects[object_index].actor;
    if (slot == 1 && actor->has_second_core) {
        *x = (float)(actor->x + actor->second_core_x);
        *y = (float)(actor->y + actor->second_core_y);
    } else {
        *x = (float)(actor->x + actor->core_x);
        *y = (float)(actor->y + actor->core_y);
    }
}

void script_soul_core_position(const struct script_machine *machine, int object_index, int slot, float *x, float *y)
{
    core_position(machine, object_index, slot, x, y);
}

#define DEAD_TALK_GIMMICK_CLASS_ID 0x2981d97eu

static int core_is_for_the_dead(const struct script_machine *machine, int object_index)
{
    return machine->objects[object_index].is_dead || machine->objects[object_index].actor.class_id == DEAD_TALK_GIMMICK_CLASS_ID;
}

//* native calls slot 14 on every gimmick in a scripted view (func_02033800) and on every visible one in the player's (func_02059128)
static int object_wears_the_dead_look(const struct script_machine *machine, int object_index)
{
    return core_is_for_the_dead(machine, object_index) || script_class_wears_the_dead_look(machine->objects[object_index].actor.class_id);
}

static int core_is_a_dead_talk_gimmick(const struct script_machine *machine, int object_index)
{
    return machine->objects[object_index].actor.class_id == DEAD_TALK_GIMMICK_CLASS_ID;
}

static int object_holds_the_other_ghost(const struct script_machine *machine, int object_index)
{
    const struct script_soul *soul;
    int other;

    soul = &machine->soul;
    other = soul->active_ghost == SCRIPT_GHOST_MISSILE ? SCRIPT_GHOST_CICEL : SCRIPT_GHOST_MISSILE;
    return object_index != NO_CORE && soul->ghost_core_objects[other] == object_index;
}

static int the_scene_holds_a_core_talk(const struct script_machine *machine)
{
    return script_machine_handles(machine, "SYSTEM", "CORETALK");
}

static int the_soul_has_heard_this_core_from_here(const struct script_machine *machine, int object_index)
{
    const struct script_soul *soul;

    soul = &machine->soul;
    return soul->heard_object == object_index && soul->heard_from_object == soul->active_object && soul->heard_as_ghost == (int)soul->active_ghost;
}

static int core_starts_a_talk_when_reached(const struct script_machine *machine, int object_index)
{
    return core_is_a_dead_talk_gimmick(machine, object_index) || (object_holds_the_other_ghost(machine, object_index) && the_scene_holds_a_core_talk(machine) && !the_soul_has_heard_this_core_from_here(machine, object_index));
}

//* native func_0205d0d4 asks for a dead talk body before it asks for a corpse
static enum script_core_color core_color(const struct script_machine *machine, int object_index)
{
    if (core_is_a_dead_talk_gimmick(machine, object_index)) {
        return SCRIPT_CORE_DEAD_TALK;
    }
    return machine->objects[object_index].is_dead ? SCRIPT_CORE_CORPSE : SCRIPT_CORE_PLAIN;
}

static int core_leaps_when_reached(const struct script_machine *machine, int object_index)
{
    return machine->objects[object_index].is_dead && !core_is_a_dead_talk_gimmick(machine, object_index);
}

static int core_answers_a_reach(const struct script_machine *machine, int object_index)
{
    return core_starts_a_talk_when_reached(machine, object_index) || core_leaps_when_reached(machine, object_index);
}

static void take_character_button(struct script_machine *machine);
static void switch_character(struct script_machine *machine, int ghost);

static void arrive_at_core(struct script_machine *machine, int object_index, int slot)
{
    struct script_soul *soul;

    soul = &machine->soul;
    if (soul->active_object != object_index) {
        soul->dead_core_holds_the_tip = 0;
    }
    soul->active_object = object_index;
    soul->active_slot = slot;
    soul->chain_is_sent = 0;
    soul->reached_object = NO_CORE;
    soul->heard_object = NO_CORE;
    soul->corpse_object = NO_CORE;
    machine->active_core_name = machine->objects[object_index].name;
    if (soul->is_on) {
        soul->mark_age_ticks = 0;
    }
    if (machine->outputs->marked != NULL) {
        machine->outputs->marked("core", machine->objects[object_index].name);
    }
    soul->ghost_core_objects[soul->active_ghost] = object_index;
    soul->ghost_core_slots[soul->active_ghost] = slot;
    if (soul->is_on) {
        if (core_is_for_the_dead(machine, object_index)) {
            script_machine_send(machine, "*", "SYSTEM", "SV_DEADCORE");
        } else {
            script_machine_send(machine, "*", "SYSTEM", "SV_CHGCORE");
            script_machine_send(machine, "*", "SYSTEM", soul->active_ghost == SCRIPT_GHOST_MISSILE ? "SV_CHGCORE_MISSILE" : "SV_CHGCORE_CICEL");
        }
    }
    soul->touch_drags_the_tip = 0;
}

static void start_dead_trick_light(struct script_machine *machine)
{
    if (machine->outputs->sound_played != NULL) {
        machine->outputs->sound_played(DEAD_TRICK_LIGHT_SOUND_KIND);
    }
    if (!script_machine_handles(machine, "timeleap", "none stop")) {
        script_machine_stop_music(machine, DEAD_TRICK_MUSIC_STOP_FADE_TICKS);
    }
}

static void finish_dead_trick_light(struct script_machine *machine)
{
    if (script_machine_handles(machine, "timeleap", "custom start")) {
        script_machine_send(machine, "*", "timeleap", "custom start");
        return;
    }
    if (script_machine_handles(machine, "timeleap", "call bgm")) {
        script_machine_send(machine, "*", "timeleap", "call bgm");
        return;
    }
    script_machine_start_music(machine, DEAD_TRICK_MUSIC_ID);
}

static void put_the_soul_on(struct script_machine *machine, int object_index, int slot)
{
    struct script_soul *soul;

    soul = &machine->soul;
    if (soul->drag_ticks_left > 0) {
        return;
    }
    if (soul->is_on && soul->active_object != NO_CORE && soul->active_object != object_index && machine->objects[object_index].is_dead) {
        start_dead_trick_light(machine);
        finish_dead_trick_light(machine);
    }
    arrive_at_core(machine, object_index, slot);
}

static int the_chain_can_touch(const struct script_machine *machine, int object_index, int slot)
{
    float from_x;
    float from_y;
    float to_x;
    float to_y;

    if (machine->soul.active_object == NO_CORE) {
        return 1;
    }
    core_position(machine, machine->soul.active_object, machine->soul.active_slot, &from_x, &from_y);
    core_position(machine, object_index, slot, &to_x, &to_y);
    return sqrtf((to_x - from_x) * (to_x - from_x) + (to_y - from_y) * (to_y - from_y)) <= script_soul_reach(machine) + SOUL_TIP_PICKUP_NEAR;
}

//* native func_020610ac sends the chain's tip, which stops at the ghost's reach, and naming the soul's own core calls it back
void script_soul_travel_to_core(struct script_machine *machine, int object_index, int slot)
{
    struct script_soul *soul;

    soul = &machine->soul;
    if (object_index < 0 || object_index >= machine->object_count) {
        return;
    }
    soul->chain_is_sent = 0;
    if (soul->active_object == object_index && soul->active_slot == slot) {
        return;
    }
    if (the_chain_can_touch(machine, object_index, slot) && (!soul->is_on || soul->active_object == NO_CORE || machine->auto_press == SCRIPT_AUTO_FAST)) {
        put_the_soul_on(machine, object_index, slot);
        return;
    }
    soul->chain_is_sent = 1;
    soul->chain_sent_object = object_index;
    soul->chain_sent_slot = slot;
}

//* native func_02032914 hides the flame, the chain, every core and every button from here until the time leap closes the view
int script_soul_is_joined_to_a_corpse(const struct script_machine *machine)
{
    return machine->soul.is_on && machine->soul.dead_core_holds_the_tip;
}

int script_soul_core_the_scripts_see(const struct script_machine *machine, int *slot)
{
    if (machine->soul.corpse_object != NO_CORE && machine->soul.corpse_object < machine->object_count) {
        *slot = machine->soul.corpse_slot;
        return machine->soul.corpse_object;
    }
    *slot = machine->soul.active_slot;
    return machine->soul.active_object;
}

static float core_mark_opacity(const struct script_actor *actor)
{
    int shown_level;

    if (!script_class_is_soul_start(actor->class_id) && !script_class_is_past_dead(actor->class_id)) {
        return 1.0f;
    }
    shown_level = script_ghost_copy_shown_level(&actor->ghost_copy);
    return shown_level < 0 ? 1.0f : (float)shown_level / (float)SCRIPT_GHOST_COPY_LEVEL_FULL;
}

static int core_info_for_the_label(const struct script_machine *machine)
{
    const struct script_actor *actor;

    actor = &machine->objects[machine->soul.active_object].actor;
    return script_class_is_gimmick(actor->class_id) ? actor->core_infos[machine->soul.active_slot] : NO_CORE_INFO;
}

static int another_picture_hides_the_mark(const struct script_machine *machine)
{
    return machine->swirl_is_on || machine->soul.dead_talk_is_on || machine->film_frame_is_on || machine->soul.phone_split_name[0] != '\0';
}

static int a_scripted_event_holds_the_soul(const struct script_machine *machine);

//* native func_02040570 keeps the core's words up whatever holds the soul, and the remaster shows its ring in the ghost view only while the player may move
static int the_mark_waits_for_control(const struct script_machine *machine)
{
    const struct script_soul *soul;

    soul = &machine->soul;
    if (!soul->is_on || soul->view_change_ticks_left > 0 || script_machine_shows_ds_art(machine)) {
        return 0;
    }
    if (machine->talk.phase != SCRIPT_TALK_CLOSED && machine->talk.leaves_the_mark_on) {
        return 0;
    }
    return a_scripted_event_holds_the_soul(machine);
}

void script_soul_report_start_core(struct script_machine *machine)
{
    float x;
    float y;
    int index;

    if (machine->outputs->soul_start_pulsed == NULL) {
        return;
    }
    for (index = 0; index < machine->object_count && !another_picture_hides_the_mark(machine); index++) {
        if (script_ghost_start_core_glows(&machine->objects[index].actor)) {
            core_position(machine, index, 0, &x, &y);
            machine->outputs->soul_start_pulsed(x, y, core_mark_opacity(&machine->objects[index].actor));
            return;
        }
    }
    machine->outputs->soul_start_pulsed(0.0f, 0.0f, 0.0f);
}

//* native func_020328f8 names the active ghost, and func_0205d534 gives each other ghost in a visible core a flame of its own
static void report_the_flames(struct script_machine *machine)
{
    const struct script_ghost_rules *rules;
    const struct script_soul *soul;
    int ghost;

    rules = &machine->ghost_rules;
    soul = &machine->soul;
    if (machine->outputs->soul_flame_changed == NULL) {
        return;
    }
    for (ghost = 0; ghost < SCRIPT_GHOST_COUNT; ghost++) {
        struct script_ghost_flame flame = { 0 };
        int is_bright;
        int is_off;
        int object;
        int slot;

        object = soul->ghost_core_objects[ghost];
        slot = soul->ghost_core_slots[ghost];
        flame.ghost = ghost;
        flame.is_active = ghost == soul->active_ghost;
        if (flame.is_active) {
            is_off = rules->active_flame_is_off || script_exchange_draws_the_strands(machine) || script_soul_is_joined_to_a_corpse(machine);
            is_bright = ghost != SCRIPT_GHOST_BOSS || rules->boss_flame_is_bright;
        } else {
            is_off = (ghost == SCRIPT_GHOST_MISSILE && rules->missile_flame_is_off) || (ghost == SCRIPT_GHOST_BOSS && rules->boss_flame_is_off) || object < 0 || object >= machine->object_count || !object_shows_a_core(&machine->objects[object], slot);
            is_bright = soul->active_ghost == SCRIPT_GHOST_BOSS || (ghost == SCRIPT_GHOST_BOSS ? rules->boss_flame_is_bright : rules->waiting_flames_are_bright);
        }
        flame.is_shown = soul->is_on && !is_off;
        flame.is_dim = !is_bright;
        flame.is_in_front = rules->cores_are_in_front;
        if (flame.is_shown && !flame.is_active) {
            core_position(machine, object, slot, &flame.x, &flame.y);
        }
        machine->outputs->soul_flame_changed(&flame);
    }
}

static int shares_the_look_of(const struct script_machine *machine, int object_index, int lit_object)
{
    return lit_object != NO_CORE && script_class_is_a_shared_part_of(machine->objects[object_index].actor.class_id, machine->objects[lit_object].actor.class_id);
}

//* native func_02061388 takes the enabled core nearest the tip, on another object and within the ghost's reach of the tip, while the line is out
static int object_the_line_would_pick(const struct script_machine *machine)
{
    const struct script_soul *soul;
    float nearest;
    int found;
    int index;
    int slot;

    soul = &machine->soul;
    found = NO_CORE;
    nearest = script_soul_reach(machine);
    if (!soul->is_on || !soul->tip_is_out || soul->chain.state != SOUL_CHAIN_AIMING || script_exchange_is_on(machine)) {
        return NO_CORE;
    }
    for (index = 0; index < machine->object_count; index++) {
        for (slot = 0; slot < SCRIPT_CORE_SLOT_COUNT; slot++) {
            float away;
            float x;
            float y;

            if (index == soul->active_object || !object_can_be_a_core(&machine->objects[index], slot)) {
                continue;
            }
            core_position(machine, index, slot, &x, &y);
            away = sqrtf((x - soul->tip_x) * (x - soul->tip_x) + (y - soul->tip_y) * (y - soul->tip_y));
            if (away < nearest) {
                nearest = away;
                found = index;
            }
        }
    }
    return found;
}

//* native func_020593a8 outlines one object, and func_02053104 its shared parts with it
static void report_the_outlined_object(const struct script_machine *machine)
{
    int aimed;
    int index;

    aimed = machine->soul.is_on ? machine->soul.outlined_object : NO_CORE;
    machine->outputs->soul_object_outlined(NULL);
    for (index = 0; aimed != NO_CORE && index < machine->object_count; index++) {
        if (machine->objects[index].actor.exists && (index == aimed || shares_the_look_of(machine, index, aimed))) {
            machine->outputs->soul_object_outlined(machine->objects[index].name);
        }
    }
}

static void report_soul_view(struct script_machine *machine)
{
    struct script_soul *soul;
    int index;
    int is_joined;
    int is_swapping;
    int is_scripted_view;
    int lit_object;
    int slot;

    soul = &machine->soul;
    is_joined = script_soul_is_joined_to_a_corpse(machine);
    is_swapping = script_exchange_draws_the_strands(machine);
    lit_object = is_joined ? script_soul_core_the_scripts_see(machine, &slot) : soul->active_object;
    if (machine->outputs->soul_cursor_moved != NULL) {
        if (soul->is_on && soul->drag_ticks_left > 0) {
            machine->outputs->soul_cursor_moved(1, soul->chain.x[0], soul->chain.y[0], soul->chain.x[SOUL_CHAIN_TIP], soul->chain.y[SOUL_CHAIN_TIP], SCRIPT_SOUL_LIGHTNING);
        } else if (soul->is_on && !is_joined && !is_swapping && soul->active_object != NO_CORE) {
            float core_x;
            float core_y;

            core_position(machine, soul->active_object, soul->active_slot, &core_x, &core_y);
            if (soul->tip_is_out) {
                machine->outputs->soul_cursor_moved(1, core_x, core_y, soul->tip_x, soul->tip_y, SCRIPT_SOUL_BEAM);
            } else {
                machine->outputs->soul_cursor_moved(1, core_x, core_y, core_x, core_y, SCRIPT_SOUL_RESTING);
            }
        } else {
            machine->outputs->soul_cursor_moved(0, 0.0f, 0.0f, 0.0f, 0.0f, SCRIPT_SOUL_RESTING);
        }
    }
    if (machine->outputs->soul_chain_moved != NULL) {
        machine->outputs->soul_chain_moved(&soul->chain, soul->is_on && !is_joined && !is_swapping && soul->tip_is_out && soul->drag_ticks_left == 0);
    }
    if (machine->outputs->soul_object_outlined != NULL && script_machine_shows_ds_art(machine)) {
        report_the_outlined_object(machine);
    }
    script_exchange_report(machine);
    if (machine->outputs->soul_mark_changed != NULL) {
        if (soul->mark_age_ticks >= 0 && !is_joined && soul->active_object != NO_CORE && !another_picture_hides_the_mark(machine) && !the_mark_waits_for_control(machine)) {
            float x;
            float y;

            core_position(machine, soul->active_object, soul->active_slot, &x, &y);
            machine->outputs->soul_mark_changed(1, core_info_for_the_label(machine), soul->mark_age_ticks, x, y);
        } else {
            machine->outputs->soul_mark_changed(0, NO_CORE_INFO, 0, 0.0f, 0.0f);
        }
    }
    report_the_flames(machine);
    //* native func_02033800 and func_02037274 take the core color off every object in a scripted view and the phone book
    is_scripted_view = machine->phone_view_is_on || machine->demo_soul_is_on;
    if (!soul->is_on && !is_scripted_view) {
        soul->view_objects_are_colored = 0;
        return;
    }
    for (index = 0; index < machine->object_count; index++) {
        struct script_actor *actor;

        actor = &machine->objects[index].actor;
        //* native func_02059cac colors an object once, as the view opens
        if (!soul->view_objects_are_colored) {
            actor->has_lost_its_core_color = !object_has_an_enabled_core(actor);
        }
        if (machine->outputs->soul_object_styled != NULL && machine->objects[index].actor.exists) {
            enum script_soul_look look;

            look = script_exchange_look(machine, index);
            if (look == SCRIPT_SOUL_LOOK_PLAIN && soul->is_on && (index == lit_object || shares_the_look_of(machine, index, lit_object))) {
                look = SCRIPT_SOUL_LOOK_ACTIVE;
            }
            machine->outputs->soul_object_styled(machine->objects[index].name, actor->class_id, actor->has_core && !actor->has_lost_its_core_color, look, object_wears_the_dead_look(machine, index), is_scripted_view);
        }
        if (!soul->is_on || is_joined || machine->outputs->soul_core_marked == NULL) {
            continue;
        }
        for (slot = 0; slot < SCRIPT_CORE_SLOT_COUNT; slot++) {
            float x;
            float y;

            if ((index == soul->active_object && slot == soul->active_slot && !machine->ghost_rules.active_flame_is_off) || script_exchange_draws_the_core(machine, index, slot) || !object_can_be_a_core(&machine->objects[index], slot)) {
                continue;
            }
            core_position(machine, index, slot, &x, &y);
            machine->outputs->soul_core_marked(index, slot, x, y, core_color(machine, index), core_mark_opacity(&machine->objects[index].actor));
        }
    }
    soul->view_objects_are_colored = 1;
}

void script_soul_report_view(struct script_machine *machine)
{
    report_soul_view(machine);
}

static void set_soul_view_with_effect(struct script_machine *machine, int is_on, int with_effect);

static void start_time_leap(struct script_machine *machine)
{
    struct script_soul *soul;

    soul = &machine->soul;
    if (machine->auto_press == SCRIPT_AUTO_FAST) {
        script_machine_set_swirl(machine, 1);
        script_machine_send(machine, "*", "timeleap", "start");
        return;
    }
    soul->leap_spokes_at = (long long)machine->tick + LEAP_SPOKES_AFTER_TICKS;
    soul->leap_swirl_at = (long long)machine->tick + LEAP_SWIRL_AFTER_TICKS;
    soul->leap_message_at = (long long)machine->tick + LEAP_MESSAGE_AFTER_TICKS;
}

static void step_the_time_leap(struct script_machine *machine)
{
    struct script_soul *soul;

    soul = &machine->soul;
    if (soul->leap_spokes_at == (long long)machine->tick && machine->outputs->soul_vision_changed != NULL) {
        machine->outputs->soul_vision_changed(1, 1);
    }
    if (soul->leap_swirl_at == (long long)machine->tick) {
        script_machine_set_swirl(machine, 1);
        if (soul->is_on) {
            set_soul_view_with_effect(machine, 0, 0);
            machine->pause_bit = 1;
            soul->leap_holds_the_world = 1;
        } else if (machine->outputs->soul_vision_changed != NULL) {
            machine->outputs->soul_vision_changed(0, 0);
        }
    }
    if (soul->leap_message_at == (long long)machine->tick) {
        if (soul->leap_holds_the_world) {
            soul->leap_holds_the_world = 0;
            machine->pause_bit = 0;
        }
        script_machine_send(machine, "*", "timeleap", "start");
    }
}

static void start_the_possession_sparks(struct script_machine *machine, int object_index, int slot)
{
    struct script_soul *soul;

    soul = &machine->soul;
    soul->flash_ticks_left = SOUL_POSSESSION_FLASH_TICKS;
    soul->sparks_elapsed_ticks = 1;
    soul->sparks_object = object_index;
    soul->sparks_slot = slot;
}

static void start_the_dead_trick(struct script_machine *machine)
{
    start_dead_trick_light(machine);
    machine->soul.dead_light_ticks_left = DEAD_TRICK_LIGHT_TICKS;
    machine->soul.dead_core_holds_the_tip = machine->soul.is_on;
    start_time_leap(machine);
}

static void start_dead_talk(struct script_machine *machine, int object_index, int with_effect);
static int the_scene_starts_its_dead_talk_on_arrival(const struct script_machine *machine);

static void finish_the_reach(struct script_machine *machine)
{
    struct script_soul *soul;
    int object_index;

    soul = &machine->soul;
    object_index = soul->reached_object;
    soul->drag_is_a_reach = 0;
    soul->dead_talks_begun_by_a_reach = soul->dead_talks_begun_by_a_reach + 1;
    if (machine->outputs->marked != NULL) {
        machine->outputs->marked("core_reached", machine->objects[object_index].name);
    }
    if (core_leaps_when_reached(machine, object_index)) {
        soul->corpse_object = object_index;
        soul->corpse_slot = soul->reached_slot;
        machine->active_core_name = machine->objects[object_index].name;
    }
    if (soul->is_on && core_is_for_the_dead(machine, object_index)) {
        script_machine_send(machine, "*", "SYSTEM", "SV_DEADCORE");
    }
    if (!core_leaps_when_reached(machine, object_index)) {
        if (!core_is_a_dead_talk_gimmick(machine, object_index)) {
            soul->heard_object = object_index;
            soul->heard_from_object = soul->active_object;
            soul->heard_as_ghost = (int)soul->active_ghost;
        }
        start_dead_talk(machine, object_index, 1);
        return;
    }
    start_the_possession_sparks(machine, object_index, soul->reached_slot);
    start_the_dead_trick(machine);
    script_hints_player_did(machine, SCRIPT_ROUTE_DEAD_TALK, machine->objects[object_index].name);
    if (soul->is_on && the_scene_starts_its_dead_talk_on_arrival(machine)) {
        start_dead_talk(machine, object_index, 1);
    }
}

//* native func_02061718 connects the line to a core the ghost can't jump to, and the line stays out until the scene moves on
static void connect_to_core(struct script_machine *machine, int object_index, int slot)
{
    struct script_soul *soul;
    float core_x;
    float core_y;

    soul = &machine->soul;
    core_position(machine, object_index, slot, &core_x, &core_y);
    soul_chain_connect(&soul->chain, core_x, core_y);
    soul->chain_is_sent = 0;
    soul->drag_object = object_index;
    soul->drag_slot = slot;
    soul->drag_is_a_reach = 0;
    soul->drag_ticks_left = SOUL_LIGHTNING_TICKS;
}

static void reach_for_core(struct script_machine *machine, int object_index, int slot)
{
    struct script_soul *soul;

    soul = &machine->soul;
    soul->reached_object = object_index;
    soul->reached_slot = slot;
    if (machine->auto_press == SCRIPT_AUTO_FAST) {
        finish_the_reach(machine);
        return;
    }
    connect_to_core(machine, object_index, slot);
    soul->drag_is_a_reach = 1;
}

static void finish_drag_when_due(struct script_machine *machine)
{
    struct script_soul *soul;

    soul = &machine->soul;
    if (soul->drag_ticks_left <= 0) {
        return;
    }
    soul->drag_ticks_left = soul->drag_ticks_left - 1;
    if (soul->drag_ticks_left > 0) {
        return;
    }
    if (soul->drag_is_a_reach) {
        finish_the_reach(machine);
        return;
    }
    if (machine->objects[soul->drag_object].is_dead) {
        start_the_possession_sparks(machine, soul->drag_object, soul->drag_slot);
    }
    arrive_at_core(machine, soul->drag_object, soul->drag_slot);
    if (machine->objects[soul->drag_object].is_dead) {
        start_the_dead_trick(machine);
    }
}

static void report_possession_effects(struct script_machine *machine)
{
    struct script_soul *soul;
    int sparks_object;
    int sparks_slot;

    soul = &machine->soul;
    if (machine->outputs->soul_flash_changed != NULL) {
        machine->outputs->soul_flash_changed((float)soul->flash_ticks_left / (float)SOUL_POSSESSION_FLASH_TICKS);
    }
    sparks_object = soul->sparks_object;
    sparks_slot = soul->sparks_slot;
    if (sparks_object == NO_CORE || sparks_object >= machine->object_count) {
        sparks_object = soul->active_object;
        sparks_slot = soul->active_slot;
    }
    if (machine->outputs->soul_sparks_changed != NULL && sparks_object != NO_CORE) {
        float x;
        float y;

        core_position(machine, sparks_object, sparks_slot, &x, &y);
        machine->outputs->soul_sparks_changed(soul->sparks_elapsed_ticks, x, y);
    }
    if (soul->flash_ticks_left > 0) {
        soul->flash_ticks_left = soul->flash_ticks_left - 1;
    }
    if (soul->sparks_elapsed_ticks > 0) {
        soul->sparks_elapsed_ticks = soul->sparks_elapsed_ticks >= SOUL_POSSESSION_SPARK_TICKS ? 0 : soul->sparks_elapsed_ticks + 1;
    }
    if (soul->dead_light_ticks_left > 0) {
        soul->dead_light_ticks_left = soul->dead_light_ticks_left - 1;
        if (soul->dead_light_ticks_left == 0) {
            finish_dead_trick_light(machine);
        }
    }
}

static int nearest_core_to_camera(const struct script_machine *machine)
{
    float camera_x;
    float camera_y;
    float best;
    int best_object;
    int object_index;

    camera_x = (float)machine->camera_x + (float)DS_VIEW_WIDTH / 2.0f;
    camera_y = (float)machine->camera_y + (float)DS_VIEW_HEIGHT / 2.0f;
    best = 0.0f;
    best_object = NO_CORE;
    for (object_index = 0; object_index < machine->object_count; object_index++) {
        float x;
        float y;
        float distance;

        if (!object_can_be_a_core(&machine->objects[object_index], 0)) {
            continue;
        }
        core_position(machine, object_index, 0, &x, &y);
        distance = (x - camera_x) * (x - camera_x) + (y - camera_y) * (y - camera_y);
        if (best_object == NO_CORE || distance < best) {
            best = distance;
            best_object = object_index;
        }
    }
    return best_object;
}

static int core_is_within_tip_pickup(float root_x, float root_y, float tip_x, float tip_y, float core_x, float core_y)
{
    float along_x;
    float along_y;
    float length_squared;
    float fraction;
    float off_x;
    float off_y;
    float distance;

    distance = sqrtf((core_x - tip_x) * (core_x - tip_x) + (core_y - tip_y) * (core_y - tip_y));
    if (distance <= SOUL_TIP_PICKUP_NEAR) {
        return 1;
    }
    if (distance > SOUL_TIP_PICKUP_FAR) {
        return 0;
    }
    along_x = tip_x - root_x;
    along_y = tip_y - root_y;
    length_squared = along_x * along_x + along_y * along_y;
    if (length_squared <= 0.0f) {
        return 0;
    }
    fraction = ((core_x - root_x) * along_x + (core_y - root_y) * along_y) / length_squared;
    if (fraction < 0.0f || fraction > 1.0f) {
        return 0;
    }
    off_x = root_x + along_x * fraction - core_x;
    off_y = root_y + along_y * fraction - core_y;
    return sqrtf(off_x * off_x + off_y * off_y) <= SOUL_TIP_PICKUP_OFF_LINE;
}

static int short_tip_cannot_pick_up(float tip_length, float distance)
{
    float pickup;
    float length_needed;

    pickup = SOUL_TIP_SHORTEST_PICKUP;
    length_needed = SOUL_TIP_LENGTH_FOR_SHORTEST_PICKUP;
    while (length_needed <= SOUL_TIP_LENGTH_FOR_ANY_PICKUP) {
        if (tip_length < length_needed && distance > pickup) {
            return 1;
        }
        pickup = pickup * 2.0f;
        length_needed = length_needed * 2.0f;
    }
    return 0;
}

struct tip_candidate {
    int object_index;
    int slot;
    float x;
    float y;
};

static int tip_candidates_near(const struct script_machine *machine, int from_object, int from_slot, float root_x, float root_y, float within, struct tip_candidate *candidates)
{
    int count;
    int object_index;

    count = 0;
    for (object_index = 0; object_index < machine->object_count; object_index++) {
        int slot;

        for (slot = 0; slot < SCRIPT_CORE_SLOT_COUNT; slot++) {
            float x;
            float y;

            if ((object_index == from_object && slot == from_slot) || !object_can_be_a_core(&machine->objects[object_index], slot)) {
                continue;
            }
            core_position(machine, object_index, slot, &x, &y);
            if (within >= 0.0f && (x - root_x) * (x - root_x) + (y - root_y) * (y - root_y) > within * within) {
                continue;
            }
            candidates[count].object_index = object_index;
            candidates[count].slot = slot;
            candidates[count].x = x;
            candidates[count].y = y;
            count++;
        }
    }
    return count;
}

static unsigned int tip_tests;

static int candidate_picked_by_a_tip(const struct tip_candidate *candidates, int count, float root_x, float root_y, float tip_x, float tip_y, int *found_slot)
{
    float tip_length;
    float best;
    int best_object;
    int index;

    tip_length = sqrtf((tip_x - root_x) * (tip_x - root_x) + (tip_y - root_y) * (tip_y - root_y));
    best = 0.0f;
    best_object = NO_CORE;
    for (index = 0; index < count; index++) {
        float x;
        float y;
        float distance;

        tip_tests = tip_tests + 1u;
        x = candidates[index].x;
        y = candidates[index].y;
        if (!core_is_within_tip_pickup(root_x, root_y, tip_x, tip_y, x, y)) {
            continue;
        }
        distance = sqrtf((x - tip_x) * (x - tip_x) + (y - tip_y) * (y - tip_y));
        if (short_tip_cannot_pick_up(tip_length, distance)) {
            continue;
        }
        if (best_object == NO_CORE || distance < best) {
            best = distance;
            best_object = candidates[index].object_index;
            *found_slot = candidates[index].slot;
        }
    }
    return best_object;
}

static int core_picked_by_a_tip(const struct script_machine *machine, int from_object, int from_slot, float root_x, float root_y, float tip_x, float tip_y, int *found_slot)
{
    struct tip_candidate candidates[SCRIPT_OBJECT_MAX * SCRIPT_CORE_SLOT_COUNT];
    int count;

    count = tip_candidates_near(machine, from_object, from_slot, root_x, root_y, -1.0f, candidates);
    return candidate_picked_by_a_tip(candidates, count, root_x, root_y, tip_x, tip_y, found_slot);
}

static int core_under_the_tip(const struct script_machine *machine, float root_x, float root_y, int *found_slot)
{
    return core_picked_by_a_tip(machine, machine->soul.active_object, machine->soul.active_slot, root_x, root_y, machine->soul.tip_x, machine->soul.tip_y, found_slot);
}

static void jump_to_picked_core(struct script_machine *machine)
{
    struct script_soul *soul;
    float core_x;
    float core_y;

    soul = &machine->soul;
    if (!soul->chain_is_sent && core_answers_a_reach(machine, soul->chain_pick_object)) {
        reach_for_core(machine, soul->chain_pick_object, soul->chain_pick_slot);
        soul->chain_pick_object = NO_CORE;
        return;
    }
    if (machine->objects[soul->chain_pick_object].is_dead) {
        connect_to_core(machine, soul->chain_pick_object, soul->chain_pick_slot);
        soul->chain_pick_object = NO_CORE;
        return;
    }
    core_position(machine, soul->chain_pick_object, soul->chain_pick_slot, &core_x, &core_y);
    soul_chain_jump(&soul->chain, core_x, core_y);
    if (machine->outputs->sound_played != NULL) {
        machine->outputs->sound_played(SOUL_JUMP_SOUND_KIND);
    }
    arrive_at_core(machine, soul->chain_pick_object, soul->chain_pick_slot);
    soul->chain_pick_object = NO_CORE;
    soul->drag_carries_on = 1;
}

static int aim_the_chain_from_input(struct script_machine *machine)
{
    struct script_soul *soul;
    struct soul_chain *chain;

    soul = &machine->soul;
    chain = &soul->chain;
    if (!soul->touch_is_down) {
        soul->touch_drags_the_tip = 0;
    } else if (!soul->touch_drags_the_tip) {
        float grab_x;
        float grab_y;

        grab_x = soul->touch_x - chain->x[SOUL_CHAIN_TIP];
        grab_y = soul->touch_y - chain->y[SOUL_CHAIN_TIP];
        soul->touch_drags_the_tip = soul->drag_carries_on || sqrtf(grab_x * grab_x + grab_y * grab_y) <= SOUL_TOUCH_GRAB_DS_PIXELS;
        soul->pen_x = soul->touch_x;
        soul->pen_y = soul->touch_y;
    }
    if (soul->touch_is_down && soul->touch_drags_the_tip) {
        if (fabsf(soul->touch_x - soul->pen_x) >= SOUL_PEN_DEAD_ZONE_DS_PIXELS || fabsf(soul->touch_y - soul->pen_y) >= SOUL_PEN_DEAD_ZONE_DS_PIXELS) {
            soul->pen_x = soul->touch_x;
            soul->pen_y = soul->touch_y;
        }
        soul_chain_aim(chain, soul->pen_x, soul->pen_y, script_soul_reach(machine));
        return 1;
    }
    if (soul->held_x != 0.0f || soul->held_y != 0.0f) {
        soul_chain_aim(chain, chain->x[SOUL_CHAIN_TIP] + soul->held_x * SOUL_TIP_DS_PIXELS_PER_TICK, chain->y[SOUL_CHAIN_TIP] + soul->held_y * SOUL_TIP_DS_PIXELS_PER_TICK, script_soul_reach(machine));
        return 1;
    }
    return 0;
}

static int talk_holds_the_soul(const struct script_machine *machine)
{
    return machine->pause_bit && machine->soul.tutorial_mode == TUTORIAL_NONE && (machine->talk_is_open || machine->talk.phase != SCRIPT_TALK_CLOSED);
}

static int core_is_busy(const struct script_machine *machine)
{
    const struct script_soul *soul;

    soul = &machine->soul;
    return soul->active_object != NO_CORE && (machine->objects[soul->active_object].actor.busy_cores & (1 << soul->active_slot)) != 0;
}

static int core_names_no_trick(const struct script_machine *machine)
{
    const struct script_soul *soul;
    int core_info;
    int index;

    soul = &machine->soul;
    if (soul->active_object == NO_CORE) {
        return 0;
    }
    core_info = machine->objects[soul->active_object].actor.core_infos[soul->active_slot];
    for (index = 0; index < machine->trickless_core_info_count; index++) {
        if (machine->trickless_core_infos[index] == core_info) {
            return 1;
        }
    }
    return 0;
}

//* native func_02032914 never counts down to the buttons and the touches while the ghost is the boss, func_020328e4
int script_soul_the_boss_holds_the_view(const struct script_soul *soul)
{
    return soul->is_on && soul->active_ghost == SCRIPT_GHOST_BOSS;
}

static int a_scripted_event_holds_the_soul(const struct script_machine *machine)
{
    const struct script_soul *soul;

    soul = &machine->soul;
    return soul->view_change_ticks_left > 0 || soul->view_demo_is_on || script_soul_the_boss_holds_the_view(soul) || machine->demo_soul_is_on || machine->film_frame_is_on || soul->ghost_pill_is_held_out || soul->tutorial_holds_input || soul->input_is_off || soul->dead_talk_is_on || machine->narration.is_running || machine->movie_ticks_left > 0 || machine->choice.is_open || talk_holds_the_soul(machine) || script_hints_hold_the_soul(machine);
}

#define SWAP_LINK_REACH_DS_PIXELS 4096.0f

static void keep_the_chain_on_the_swap(struct script_machine *machine, float root_x, float root_y)
{
    struct script_soul *soul;

    soul = &machine->soul;
    soul->chain_pick_object = NO_CORE;
    soul->tip_input_is_held = 0;
    soul->touch_drags_the_tip = 0;
    soul->drag_carries_on = 0;
    if (script_exchange_holds_the_chain_out(machine)) {
        float core_x;
        float core_y;

        core_position(machine, soul->exchange.target_object, soul->exchange.target_slot, &core_x, &core_y);
        soul_chain_aim(&soul->chain, core_x, core_y, SWAP_LINK_REACH_DS_PIXELS);
    } else {
        soul_chain_rest_at(&soul->chain, root_x, root_y);
    }
    soul_chain_step(&soul->chain);
    soul->tip_x = soul->chain.x[SOUL_CHAIN_TIP];
    soul->tip_y = soul->chain.y[SOUL_CHAIN_TIP];
    soul->tip_is_out = soul->chain.state != SOUL_CHAIN_RESTING;
}

static void hold_the_chain_where_it_was_sent(struct script_machine *machine)
{
    struct script_soul *soul;
    float core_x;
    float core_y;

    soul = &machine->soul;
    soul->tip_input_is_held = 0;
    core_position(machine, soul->chain_sent_object, soul->chain_sent_slot, &core_x, &core_y);
    soul->chain_pick_object = NO_CORE;
    if (the_chain_can_touch(machine, soul->chain_sent_object, soul->chain_sent_slot)) {
        soul->chain_pick_object = soul->chain_sent_object;
        soul->chain_pick_slot = soul->chain_sent_slot;
    }
    soul_chain_send(&soul->chain, core_x, core_y, script_soul_reach(machine) + (soul->chain_pick_object != NO_CORE ? SOUL_TIP_PICKUP_NEAR : 0.0f));
    soul_chain_step(&soul->chain);
    soul->tip_x = soul->chain.x[SOUL_CHAIN_TIP];
    soul->tip_y = soul->chain.y[SOUL_CHAIN_TIP];
    soul->tip_is_out = 1;
    if (soul->chain_pick_object != NO_CORE && soul->chain.state == SOUL_CHAIN_AIMING && soul_chain_tip_is_at_head(&soul->chain)) {
        jump_to_picked_core(machine);
    }
}

static void move_soul_tip(struct script_machine *machine)
{
    struct script_soul *soul;
    float root_x;
    float root_y;
    int found_object;
    int found_slot;
    int input_is_held;

    soul = &machine->soul;
    if (!soul->touch_is_down && soul->held_x == 0.0f && soul->held_y == 0.0f) {
        soul->drag_carries_on = 0;
    }
    if (!soul->is_on || soul->active_object == NO_CORE) {
        soul->tip_is_out = 0;
        soul->chain_needs_reset = 1;
        soul->chain_is_sent = 0;
        soul->chain_pick_object = NO_CORE;
        soul->tip_input_is_held = 0;
        soul->drag_carries_on = 0;
        return;
    }
    core_position(machine, soul->active_object, soul->active_slot, &root_x, &root_y);
    if (soul->chain_needs_reset) {
        soul_chain_rest_at(&soul->chain, root_x, root_y);
        soul->chain_needs_reset = 0;
    }
    if (soul->chain.state != SOUL_CHAIN_JUMPING) {
        soul_chain_hold_root(&soul->chain, root_x, root_y);
    }
    if (script_exchange_is_on(machine)) {
        keep_the_chain_on_the_swap(machine, root_x, root_y);
        return;
    }
    if (soul->chain.state == SOUL_CHAIN_CONNECTED && soul->drag_ticks_left == 0) {
        soul_chain_retract(&soul->chain);
    }
    if (soul->chain_is_sent) {
        hold_the_chain_where_it_was_sent(machine);
        return;
    }
    input_is_held = 0;
    if (soul->drag_ticks_left > 0 || soul->dead_core_holds_the_tip) {
        if (soul->chain.state == SOUL_CHAIN_AIMING) {
            soul_chain_retract(&soul->chain);
        }
        soul->chain_pick_object = NO_CORE;
    } else if (a_scripted_event_holds_the_soul(machine)) {
        if (soul->chain.state == SOUL_CHAIN_AIMING) {
            soul_chain_retract(&soul->chain);
        }
    } else if (soul->chain_pick_object == NO_CORE && (soul->chain.state == SOUL_CHAIN_RESTING || soul->chain.state == SOUL_CHAIN_AIMING)) {
        input_is_held = aim_the_chain_from_input(machine);
    }
    soul->tip_input_is_held = input_is_held;
    soul_chain_step(&soul->chain);
    soul->tip_x = soul->chain.x[SOUL_CHAIN_TIP];
    soul->tip_y = soul->chain.y[SOUL_CHAIN_TIP];
    if (soul->chain.state == SOUL_CHAIN_AIMING) {
        if (soul->chain_pick_object != NO_CORE) {
            if (soul_chain_tip_is_at_head(&soul->chain)) {
                jump_to_picked_core(machine);
            }
        } else {
            found_slot = 0;
            found_object = core_under_the_tip(machine, root_x, root_y, &found_slot);
            if (found_object != NO_CORE && script_exchange_link(machine, found_object, found_slot)) {
                soul->touch_drags_the_tip = 0;
            } else if (found_object != NO_CORE && machine->auto_press == SCRIPT_AUTO_FAST && core_answers_a_reach(machine, found_object)) {
                soul_chain_rest_at(&soul->chain, root_x, root_y);
                reach_for_core(machine, found_object, found_slot);
            } else if (found_object != NO_CORE && machine->auto_press == SCRIPT_AUTO_FAST) {
                soul_chain_rest_at(&soul->chain, root_x, root_y);
                put_the_soul_on(machine, found_object, found_slot);
            } else if (found_object != NO_CORE) {
                float core_x;
                float core_y;

                core_position(machine, found_object, found_slot, &core_x, &core_y);
                soul_chain_pick(&soul->chain, core_x, core_y);
                soul->chain_pick_object = found_object;
                soul->chain_pick_slot = found_slot;
                if (!script_pills_any_on_screen(machine) && machine->outputs->marked != NULL) {
                    machine->outputs->marked("chain_moved_without_touch_targets", machine->objects[found_object].name);
                }
            } else if (!input_is_held && soul_chain_tip_is_at_head(&soul->chain)) {
                soul_chain_retract(&soul->chain);
            }
        }
    }
    soul->tip_is_out = soul->chain.state != SOUL_CHAIN_RESTING;
}

static void fire_trick(struct script_machine *machine)
{
    struct script_soul *soul;
    const struct script_object *object;

    soul = &machine->soul;
    if (soul->active_object == NO_CORE || soul->action_is_due_in > 0) {
        return;
    }
    object = &machine->objects[soul->active_object];
    soul->tricks_fired = soul->tricks_fired + 1;
    soul->a_trick_is_playing_out = 1;
    script_hints_player_did(machine, SCRIPT_ROUTE_TRICK, object->name);
    if (soul->countdown_is_running && soul->countdown_step >= COUNTDOWN_ENDING_STEP && soul->countdown_ticks < TRICK_ACTION_AFTER_TICKS) {
        soul->countdown_ticks = TRICK_ACTION_AFTER_TICKS;
    }
    if (machine->outputs->marked != NULL) {
        machine->outputs->marked("trick", object->name);
    }
    if (object->is_dead) {
        return;
    }
    script_machine_send(machine, object->name, core_verbs[soul->active_slot], "ready");
    soul->action_is_due_in = TRICK_ACTION_AFTER_TICKS;
    soul->action_object = soul->active_object;
    soul->action_slot = soul->active_slot;
}

static void send_trick_action_when_due(struct script_machine *machine)
{
    struct script_soul *soul;

    soul = &machine->soul;
    if (soul->action_is_due_in <= 0 || machine->pause_bit) {
        return;
    }
    soul->action_is_due_in = soul->action_is_due_in - 1;
    if (soul->action_is_due_in == 0) {
        script_machine_send(machine, machine->objects[soul->action_object].name, core_verbs[soul->action_slot], "action");
    }
}

static void start_ui_clip(struct script_machine *machine, const char *name, int level_from, int level_to)
{
    if (machine->outputs->ui_clip_started != NULL) {
        machine->outputs->ui_clip_started(name, level_from, level_to);
    }
}

void script_soul_set_fate_level(struct script_machine *machine, int level)
{
    int previous;

    if (level < 0) {
        level = 0;
    }
    if (level > FATE_LEVEL_MOST) {
        level = FATE_LEVEL_MOST;
    }
    previous = machine->fate_level;
    if (previous == level) {
        return;
    }
    machine->fate_previous_level = previous;
    machine->fate_level = level;
}

//* native pGameMainNormal stays through a scripted demo, and only another main screen takes its place
static int another_screen_replaces_normal_play(const struct script_machine *machine)
{
    if (machine->mode_byte != SCRIPT_MODE_NORMAL && machine->mode_byte != SCRIPT_MODE_DEMO) {
        return 1;
    }
    return machine->soul.is_on || machine->soul.is_leaving_view || machine->soul.dead_talk_is_on || script_exchange_is_on(machine) || machine->movie_ticks_left > 0 || machine->phone_book_is_open || machine->narration.is_running || machine->talk.phase != SCRIPT_TALK_CLOSED;
}

//* native func_02032488 compares the level only in unpaused normal play, and func_02032328 takes the level as it is on the way in
static void announce_the_fate_level(struct script_machine *machine)
{
    int known;
    int level;

    if (another_screen_replaces_normal_play(machine)) {
        machine->normal_play_was_left = 1;
        return;
    }
    level = machine->fate_level;
    if (machine->normal_play_was_left) {
        machine->normal_play_was_left = 0;
        machine->fate_level_the_banner_knows = level;
    }
    if (machine->pause_bit || machine->mode_byte != SCRIPT_MODE_NORMAL) {
        return;
    }
    known = machine->fate_level_the_banner_knows;
    machine->fate_level_the_banner_knows = level;
    if (level >= FATE_LEVEL_LOWEST_WIPE && level <= FATE_LEVEL_HIGHEST_WIPE && known > level && script_flags_read(&machine->flags, FATE_SECTION_FLAG)) {
        start_ui_clip(machine, fate_wipe_clips[level - FATE_LEVEL_LOWEST_WIPE], level, level);
    }
}

void script_soul_bring_out_the_side_hourglass(struct script_machine *machine)
{
    if (script_soul_fate_section_is_on(machine)) {
        machine->side_hourglass_is_out = 1;
    }
}

static void put_the_side_hourglass_away_outside_a_rescue(struct script_machine *machine)
{
    if (!script_soul_fate_section_is_on(machine)) {
        machine->side_hourglass_is_out = 0;
    }
}

//* a rescue that goes on after "Fate Averted!" sets the flag again in its next scene, while a stage's root sets it on the way to any scene
void script_soul_note_a_set_flag(struct script_machine *machine, unsigned int flag)
{
    if (flag == FATE_SECTION_FLAG) {
        machine->rescue_is_over = 0;
    }
}

//* a call in the present sets the flag only to get the two choices of a traced call
static void note_a_fate_section_set_for_a_call(struct script_machine *machine)
{
    int is_on;

    is_on = script_soul_fate_section_is_on(machine);
    if (!is_on) {
        machine->rescue_is_over = 0;
    }
    if (is_on != machine->fate_section_was_on) {
        machine->fate_section_is_only_for_a_call = is_on && machine->soul.phone_split_name[0] != '\0';
        machine->fate_section_was_on = is_on;
    }
}

static void run_countdown(struct script_machine *machine)
{
    struct script_soul *soul;

    soul = &machine->soul;
    if (!soul->countdown_is_running || machine->pause_bit || machine->mode_byte != SCRIPT_MODE_NORMAL) {
        return;
    }
    script_soul_set_fate_level(machine, soul->countdown_step >= COUNTDOWN_ENDING_STEP ? 0 : 1);
    soul->countdown_ticks = soul->countdown_ticks - 1;
    if (soul->countdown_ticks > 0) {
        return;
    }
    if (soul->countdown_step < COUNTDOWN_ZERO_STEP) {
        start_ui_clip(machine, countdown_clips[soul->countdown_step], machine->fate_level, machine->fate_level);
        soul->countdown_ticks = machine->countdown_interval;
        soul->countdown_step = soul->countdown_step + 1;
    } else if (soul->countdown_step == COUNTDOWN_ZERO_STEP) {
        start_ui_clip(machine, countdown_clips[COUNTDOWN_ZERO_STEP], machine->fate_level, machine->fate_level);
        script_machine_send(machine, "*", "countdown", "zero");
        soul->countdown_ticks = machine->countdown_interval * 3 / 2;
        soul->countdown_step = COUNTDOWN_ENDING_STEP;
    } else {
        script_machine_send(machine, "*", "countdown", "end");
        soul->countdown_is_running = 0;
    }
}

void script_soul_set_countdown(struct script_machine *machine, int first_tick_count)
{
    struct script_soul *soul;

    soul = &machine->soul;
    soul->countdown_is_running = first_tick_count != 0;
    soul->countdown_step = 0;
    soul->countdown_ticks = first_tick_count;
}

void script_soul_set_countdown_interval(struct script_machine *machine, int interval)
{
    machine->countdown_interval = interval < 0 ? COUNTDOWN_DEFAULT_INTERVAL : interval;
}

static void report_hud(struct script_machine *machine)
{
    struct script_hud_view view;

    if (machine->outputs->hud_changed == NULL) {
        return;
    }
    view.side_is_on = script_soul_fate_section_is_on(machine) && !machine->fate_section_is_only_for_a_call && !machine->rescue_is_over;
    view.side_hourglass_is_out = machine->side_hourglass_is_out;
    view.fate_level = machine->fate_level;
    view.world_is_running = !machine->pause_bit && machine->mode_byte == SCRIPT_MODE_NORMAL && machine->eyecatch_ticks_left == 0 && !machine->soul.question_is_open;
    view.is_hidden_for_movie = machine->movie_ticks_left > 0 || machine->soul.phone_split_name[0] != '\0';
    view.a_call_splits_the_screen = machine->movie_ticks_left == 0 && machine->soul.phone_split_name[0] != '\0';
    view.movie_can_be_skipped = machine->movie_ticks_left > 0;
    view.narration_arrow_is_on = script_narration_wants_a_press(&machine->narration);
    view.soul_view_is_on = machine->soul.is_on;
    view.picture_is_hidden = script_machine_buttons_are_hidden(machine);
    view.tap_balloons_are_live = script_balloons_are_live(machine);
    view.swirl_is_on = machine->swirl_is_on && !machine->swirl_is_black;
    view.active_ghost = machine->soul.active_ghost;
    view.rewind_select_ticks = machine->soul.rewind_select_ticks;
    view.rewind_press_ticks = machine->soul.rewind_press_ticks;
    view.question_is_up = machine->soul.question_is_open;
    view.question_kind = machine->soul.question_kind;
    view.question_cursor = machine->soul.question_cursor;
    script_pills_fill_view(machine, &view);
    script_phone_book_fill_view(machine, &view);
    script_choice_fill_view(machine, &view);
    machine->outputs->hud_changed(&view);
}

//* the DS set's banners start later than the PC's and its hourglass has a length of its own
static int banner_frames(const struct script_machine *machine, const char *name, int frames_without_a_table)
{
    const struct ui_clip *clip;

    clip = machine->ui_clips != NULL ? ui_clips_find(machine->ui_clips, name) : NULL;
    return clip != NULL ? ui_clips_ticks(machine->ui_clips, clip, machine->fate_previous_level, machine->fate_level) : frames_without_a_table;
}

static void start_eye_catch(struct script_machine *machine, const char *kind)
{
    const char *clip;
    int frames;

    if (strcmp(kind, "Trick") == 0) {
        clip = "TRICK";
        frames = EYECATCH_FRAMES;
    } else if (strcmp(kind, "DestinyUpdate") == 0) {
        clip = "KOSHIN";
        frames = EYECATCH_FRAMES_WITH_HOURGLASS;
    } else if (strcmp(kind, "DestinyLock") == 0) {
        machine->rescue_ends_with_the_scene = 1;
        clip = "KANRYO";
        frames = EYECATCH_FRAMES;
    } else if (strcmp(kind, "NumberGet") == 0 || strcmp(kind, "NumberGetForce") == 0) {
        clip = "BANGO";
        frames = EYECATCH_FRAMES;
    } else {
        script_machine_note(machine, NULL, "eyecatch_kind_not_ported", kind);
        return;
    }
    if (strcmp(kind, "NumberGetForce") == 0) {
        script_phone_book_start_demo(machine);
    }
    if (strcmp(kind, "NumberGet") == 0 && !script_phone_book_takes_the_trace(machine)) {
        machine->pause_bit = 0;
        script_machine_send(machine, "*", "number_get", "cancel");
        return;
    }
    machine->normal_play_was_left = 1;
    start_ui_clip(machine, clip, machine->fate_previous_level, machine->fate_level);
    if (machine->outputs->sound_played != NULL) {
        machine->outputs->sound_played(strcmp(kind, "DestinyUpdate") == 0 ? EYECATCH_SOUND_UPDATE : (strcmp(clip, "BANGO") == 0 ? EYECATCH_SOUND_NUMBER : EYECATCH_SOUND_TRICK));
    }
    if (machine->eyecatch_ticks_left == 0) {
        machine->mode_before_eyecatch = machine->mode_byte;
    }
    machine->mode_byte = SCRIPT_MODE_DEMO;
    machine->eyecatch_marks_the_core = strcmp(kind, "Trick") == 0;
    machine->eyecatch_ticks_left = machine->auto_press == SCRIPT_AUTO_FAST ? 0 : banner_frames(machine, clip, frames) + EYECATCH_RELEASE_TICKS;
}

int script_soul_step_eyecatch(struct script_machine *machine)
{
    if (machine->eyecatch_ticks_left <= 0) {
        return 0;
    }
    if (machine->eyecatch_ticks_left == 1 && script_phone_book_step_update(machine)) {
        report_hud(machine);
        return 1;
    }
    machine->eyecatch_ticks_left = machine->eyecatch_ticks_left - 1;
    if (machine->eyecatch_ticks_left == 0 && machine->mode_byte == SCRIPT_MODE_DEMO) {
        machine->mode_byte = machine->mode_before_eyecatch;
    }
    if (machine->eyecatch_ticks_left == 0 && machine->eyecatch_marks_the_core) {
        machine->eyecatch_marks_the_core = 0;
        script_ghost_copies_show_for_a_moment(machine);
        script_soul_start_player_mark(machine);
    }
    //* native pGameMainEyeCatch leaves layer-7 uSoulDeadEffect pulsing while Trick Time runs
    script_soul_report_start_core(machine);
    report_hud(machine);
    return 1;
}

int script_soul_step_the_phone_book(struct script_machine *machine)
{
    if (!script_phone_book_step_show(machine)) {
        return 0;
    }
    report_hud(machine);
    return 1;
}

static void send_timed_native_event(struct script_machine *machine, struct script_timed_event *event)
{
    if (event->target == NULL || event->at != (long long)machine->tick) {
        return;
    }
    script_machine_send(machine, event->target, event->verb, event->arg);
    event->target = NULL;
}

static void schedule_native_event(struct script_machine *machine, struct script_timed_event *event, const char *verb, const char *arg, int ticks)
{
    event->target = "*";
    event->verb = verb;
    event->arg = arg;
    event->at = (long long)machine->tick + ticks;
}

void script_soul_movie_was_skipped(struct script_machine *machine)
{
    struct script_timed_event *event;

    event = &machine->soul.time_jump_event;
    if (event->target != NULL && event->at > (long long)machine->tick + 1) {
        event->at = (long long)machine->tick + 1;
    }
}

static int is_phone_border_effect(int effect_id)
{
    return effect_id >= FIRST_PHONE_BORDER_EFFECT && effect_id <= LAST_PHONE_BORDER_EFFECT;
}

//* cartridge movie 0x8f, which native func_0204748c plays at one frame a tick, as percent of its size at frame 30
static const short white_wipe_growth[WHITE_WIPE_FULL_EVENT_TICK + 1] = {
    10, 10, 10, 10, 10, 11, 11, 12, 13, 14, 15, 17, 19, 21, 24, 26, 30, 33, 37, 41, 45,
    50, 55, 60, 65, 71, 76, 82, 88, 94, 100, 146, 191, 236, 280, 324, 366, 407, 446, 483, 519,
    552, 584, 613, 640, 664, 686, 706, 724, 739, 752, 763, 772, 780, 786, 790, 794, 796, 798, 799, 800,
};

static void set_the_white_wipe(struct script_machine *machine, float size, float alpha)
{
    struct script_soul *soul;

    soul = &machine->soul;
    if (soul->white_wipe_size == size && soul->white_wipe_alpha == alpha) {
        return;
    }
    soul->white_wipe_size = size;
    soul->white_wipe_alpha = alpha;
    if (machine->outputs->white_wipe_changed != NULL) {
        machine->outputs->white_wipe_changed(size, alpha);
    }
}

static void grow_the_white_wipe(struct script_machine *machine, int tick)
{
    float size;

    size = (float)white_wipe_growth[tick < WHITE_WIPE_FULL_EVENT_TICK ? tick : WHITE_WIPE_FULL_EVENT_TICK] / 100.0f;
    set_the_white_wipe(machine, size, size < 1.0f ? (size - WHITE_WIPE_FIRST_SIZE) / (1.0f - WHITE_WIPE_FIRST_SIZE) : 1.0f);
}

static void step_the_white_wipe(struct script_machine *machine)
{
    struct script_soul *soul;

    soul = &machine->soul;
    if (soul->white_wipe_name[0] == '\0') {
        set_the_white_wipe(machine, 0.0f, 0.0f);
        return;
    }
    if (soul->white_wipe_out_ticks == 0) {
        soul->white_wipe_ticks = soul->white_wipe_ticks + 1;
        grow_the_white_wipe(machine, soul->white_wipe_ticks);
        if (!soul->white_wipe_is_filter && soul->white_wipe_ticks == WHITE_WIPE_FULL_EVENT_TICK) {
            script_machine_send(machine, "*", "SYSTEM", "TIMELIMIT W/I");
        }
        if (soul->white_wipe_ticks >= WHITE_WIPE_READY_TO_LEAVE_TICK && (soul->white_wipe_is_filter || !soul->white_wipe_is_held)) {
            soul->white_wipe_out_ticks = 1;
        }
        return;
    }
    if (soul->white_wipe_out_ticks <= soul->white_wipe_leave_ticks) {
        set_the_white_wipe(machine, soul->white_wipe_size, (float)(soul->white_wipe_leave_ticks - soul->white_wipe_out_ticks) / (float)soul->white_wipe_leave_ticks);
        if (soul->white_wipe_out_ticks == soul->white_wipe_leave_ticks) {
            if (soul->white_wipe_is_filter) {
                soul->white_wipe_name[0] = '\0';
                return;
            }
            script_machine_send(machine, "*", "SYSTEM", "TIMELIMIT W/O");
        }
    }
    if (soul->white_wipe_out_ticks == soul->white_wipe_leave_ticks + soul->white_wipe_grey_delay_ticks && machine->outputs->effect_spawned != NULL) {
        machine->outputs->effect_spawned(GREY_WORLD_EFFECT, soul->white_wipe_name, soul->white_wipe_x, 0.0f);
    }
    if (soul->white_wipe_out_ticks <= soul->white_wipe_leave_ticks + soul->white_wipe_grey_delay_ticks) {
        soul->white_wipe_out_ticks = soul->white_wipe_out_ticks + 1;
    }
}

void script_soul_effect_spawned(struct script_machine *machine, int effect_id, const char *name, float x, float y, int delay_ticks)
{
    script_pills_effect_spawned(machine, effect_id, name);
    if (effect_id == WHITE_WIPE_EFFECT || effect_id == SCRIPT_WHITE_FILTER_EFFECT) {
        machine->soul.white_wipe_is_filter = effect_id == SCRIPT_WHITE_FILTER_EFFECT;
        snprintf(machine->soul.white_wipe_name, sizeof(machine->soul.white_wipe_name), "%s", name);
        machine->soul.white_wipe_ticks = 0;
        machine->soul.white_wipe_out_ticks = 0;
        machine->soul.white_wipe_is_held = 0;
        machine->soul.white_wipe_x = x;
        machine->soul.white_wipe_leave_ticks = effect_id == WHITE_WIPE_EFFECT && y >= 1.0f ? (int)y : WHITE_WIPE_OUT_TICKS;
        machine->soul.white_wipe_grey_delay_ticks = delay_ticks > 0 ? delay_ticks : 0;
    }
    if (is_phone_border_effect(effect_id)) {
        schedule_native_event(machine, &machine->soul.phone_event, name, "ready", PHONE_EFFECT_READY_AFTER_TICKS);
        snprintf(machine->soul.phone_split_name, sizeof(machine->soul.phone_split_name), "%s", name);
    }
}

void script_soul_effect_deleted(struct script_machine *machine, const char *name)
{
    if (name[0] == '*' || strcmp(machine->soul.phone_split_name, name) == 0) {
        machine->soul.phone_split_name[0] = '\0';
    }
    if (name[0] == '*' || strcmp(machine->soul.white_wipe_name, name) == 0) {
        machine->soul.white_wipe_name[0] = '\0';
    }
}

void script_soul_effect_signalled(struct script_machine *machine, const char *name)
{
    schedule_native_event(machine, &machine->soul.phone_event, name, "end", PHONE_EFFECT_END_AFTER_TICKS);
}

static void forget_the_reach(struct script_soul *soul)
{
    if (soul->drag_is_a_reach) {
        soul->drag_ticks_left = 0;
        soul->drag_is_a_reach = 0;
    }
    soul->reached_object = NO_CORE;
}

static void close_the_view_task(struct script_soul *soul)
{
    soul->view_demo_is_on = 0;
    soul->view_follow_is_off = 0;
    soul->view_keeps_the_camera = 0;
    soul->view_back_is_offered = 0;
}

static void set_soul_view_with_effect(struct script_machine *machine, int is_on, int with_effect)
{
    struct script_soul *soul;
    int holds_the_world;

    soul = &machine->soul;
    if (is_on && !soul->is_on) {
        close_the_view_task(soul);
    }
    soul->is_on = is_on;
    soul->dead_core_holds_the_tip = 0;
    if (!is_on) {
        forget_the_reach(soul);
    }
    soul->view_is_a_tutorial = 0;
    if (is_on) {
        soul->view_was_entered_with_effect = with_effect;
    }
    holds_the_world = with_effect && machine->auto_press != SCRIPT_AUTO_FAST;
    soul->is_leaving_view = 0;
    if (!is_on && !holds_the_world) {
        close_the_view_task(soul);
    }
    if (!is_on) {
        soul->tutorial_holds_input = 0;
        soul->player_opened_soul_view = 0;
        soul->mark_age_ticks = MARK_IS_OFF;
        soul->is_leaving_view = holds_the_world;
    }
    soul->view_change_ticks_left = holds_the_world ? (is_on ? SOUL_VIEW_ENTER_TICKS : SOUL_VIEW_LEAVE_TICKS) : 0;
    if (holds_the_world && is_on) {
        soul->camera_was_saved = 1;
        soul->saved_camera_x = machine->camera_x;
        soul->saved_camera_y = machine->camera_y;
        soul->saved_camera_core = soul->active_object;
    } else if (holds_the_world && soul->camera_was_saved) {
        soul->camera_was_saved = 0;
        //* native func_02033140 leaves the camera alone after CancelCameraHosei
        if (soul->view_keeps_the_camera || script_machine_pan_camera_home(machine)) {
        } else if (soul->saved_camera_core == soul->active_object) {
            script_machine_pan_camera_back_to(machine, soul->saved_camera_x, soul->saved_camera_y);
        }
    }
    machine->soul_state_keeps_pause = is_on;
    machine->pause_bit = (is_on && with_effect) || soul->is_leaving_view;
    if (machine->outputs->soul_vision_changed != NULL) {
        machine->outputs->soul_vision_changed(is_on, with_effect);
    }
    if (is_on) {
        soul->start_message_at = (long long)machine->tick + 1;
        if (with_effect) {
            machine->soul_sound_at = (long long)machine->tick + 1;
        }
    } else {
        soul->final_message_at = (long long)machine->tick + 1;
        if (with_effect && machine->outputs->sound_played != NULL) {
            machine->outputs->sound_played(SOUL_LEAVE_SOUND_KIND);
        }
    }
}

static void set_soul_view(struct script_machine *machine, int is_on)
{
    set_soul_view_with_effect(machine, is_on, 1);
}

static int leaving_skips_the_effect(struct script_machine *machine)
{
    int is_quiet;

    is_quiet = machine->soul.next_leaving_is_quiet || script_flags_read(&machine->flags, QUIET_LEAVING_FLAG);
    machine->soul.next_leaving_is_quiet = 0;
    return is_quiet;
}

void script_soul_start_player_mark(struct script_machine *machine)
{
    if (machine->soul.active_object == NO_CORE) {
        return;
    }
    machine->soul.mark_age_ticks = 0;
    if (machine->outputs->marked != NULL) {
        machine->outputs->marked("player_mark", machine->objects[machine->soul.active_object].name);
    }
    if (machine->outputs->sound_played != NULL) {
        machine->outputs->sound_played(MARK_SOUND_KIND);
    }
}

int script_soul_mark_is_showing(const struct script_machine *machine)
{
    return machine->soul.mark_age_ticks >= 0 && machine->soul.mark_age_ticks <= MARK_LAST_TICK && !the_mark_waits_for_control(machine);
}

static void age_the_player_mark(struct script_machine *machine)
{
    struct script_soul *soul;

    soul = &machine->soul;
    if (soul->mark_age_ticks < 0) {
        return;
    }
    if (!soul->is_on && machine->pause_bit && machine->talk.phase != SCRIPT_TALK_CLOSED) {
        soul->mark_age_ticks = MARK_IS_OFF;
        return;
    }
    if (another_picture_hides_the_mark(machine)) {
        soul->mark_age_ticks = MARK_TICKS_BEFORE_THE_CORE_SHOWS + MARK_REPEAT_TICKS - 1;
        return;
    }
    if (the_mark_waits_for_control(machine)) {
        soul->mark_age_ticks = 0;
        return;
    }
    soul->mark_age_ticks = soul->mark_age_ticks + 1;
    if (!soul->is_on && machine->mode_byte != SCRIPT_MODE_NORMAL && !script_soul_mark_is_showing(machine)) {
        soul->mark_age_ticks = MARK_IS_OFF;
    } else if (soul->mark_age_ticks >= MARK_TICKS_BEFORE_THE_CORE_SHOWS + MARK_REPEAT_TICKS) {
        soul->mark_age_ticks = MARK_TICKS_BEFORE_THE_CORE_SHOWS;
    }
}

static int something_still_runs_the_scene(const struct script_machine *machine)
{
    return machine->soul.is_on || machine->pause_bit || machine->talk_is_open || machine->talk.phase != SCRIPT_TALK_CLOSED || machine->choice.is_open || machine->phone_book_is_open || machine->narration.is_running || machine->movie_ticks_left > 0 || machine->game_over_is_pending || machine->teardown_at >= 0 || machine->load_at >= 0;
}

//* the ds stays in demo mode for good when a leftover watch sends ReturnDemo and no act waits for the view to close
static void give_control_back_when_no_script_will(struct script_machine *machine)
{
    struct script_soul *soul;

    soul = &machine->soul;
    if (soul->ticks_left_without_a_script == 0) {
        return;
    }
    if (machine->mode_byte != SCRIPT_MODE_DEMO || machine->mode_a_script_asked_for != 0) {
        soul->ticks_left_without_a_script = 0;
        return;
    }
    if (something_still_runs_the_scene(machine)) {
        soul->ticks_left_without_a_script = TICKS_BEFORE_A_LEFT_SCENE_GIVES_CONTROL_BACK;
        return;
    }
    soul->ticks_left_without_a_script = soul->ticks_left_without_a_script - 1;
    if (soul->ticks_left_without_a_script > 0) {
        return;
    }
    machine->mode_byte = SCRIPT_MODE_NORMAL;
    script_soul_start_player_mark(machine);
    if (machine->outputs->marked != NULL) {
        machine->outputs->marked("control_given_back", soul->active_object >= 0 ? machine->objects[soul->active_object].name : "-");
    }
}

static void finish_leaving_view_when_due(struct script_machine *machine)
{
    struct script_soul *soul;

    soul = &machine->soul;
    if (soul->view_change_ticks_left <= 0) {
        return;
    }
    soul->view_change_ticks_left = soul->view_change_ticks_left - 1;
    if (soul->is_leaving_view && soul->view_change_ticks_left == SOUL_VIEW_LEAVE_TICKS - MARK_AFTER_LEAVING_TICKS && (machine->mode_byte == SCRIPT_MODE_NORMAL || soul->leaving_shows_the_mark)) {
        soul->leaving_shows_the_mark = 0;
        script_ghost_copies_show_for_a_moment(machine);
        script_soul_start_player_mark(machine);
    }
    if (soul->is_on && soul->view_change_ticks_left == 0 && soul->player_opened_soul_view) {
        soul->mark_age_ticks = MARK_TICKS_BEFORE_THE_CORE_SHOWS;
    }
    if (soul->view_change_ticks_left == 0 && soul->is_leaving_view) {
        soul->is_leaving_view = 0;
        close_the_view_task(soul);
        machine->pause_bit = 0;
        if (soul->the_view_returned_to_demo && !script_machine_handles(machine, "SYSTEM", "SV_END")) {
            memset(machine->words_run_since_the_view, 0, sizeof(machine->words_run_since_the_view));
            soul->ticks_left_without_a_script = TICKS_BEFORE_A_LEFT_SCENE_GIVES_CONTROL_BACK;
        }
        soul->the_view_returned_to_demo = 0;
        script_machine_send(machine, "*", "SYSTEM", "SV_END");
    }
}

static void enter_scripted_soul_view(struct script_machine *machine, const char *arg)
{
    set_soul_view_with_effect(machine, 1, strcmp(arg, "NoEffectStart") != 0);
    machine->soul.tutorial_holds_input = 1;
    machine->soul.view_is_a_tutorial = 1;
    machine->soul_vision_message_at = (long long)machine->tick + SOUL_VISION_MESSAGE_AFTER_TICKS;
}

static void leave_soul_view(struct script_machine *machine)
{
    machine->soul.tutorial_mode = TUTORIAL_NONE;
    machine->mode_byte = SCRIPT_MODE_DEMO;
    set_soul_view_with_effect(machine, 0, !leaving_skips_the_effect(machine));
}

static void run_tutorial_command(struct script_machine *machine, const char *arg)
{
    struct script_soul *soul;

    soul = &machine->soul;
    if (strcmp(arg, "TouchCheck") == 0) {
        soul->tutorial_mode = TUTORIAL_TOUCH_CHECK;
        soul->tutorial_click_was_sent = 0;
        soul->tutorial_holds_input = 0;
    } else if (strcmp(arg, "MoveStart") == 0) {
        soul->tutorial_mode = TUTORIAL_MOVE;
        soul->tutorial_holds_input = 0;
    } else if (strcmp(arg, "TouchCheckEnd") == 0 || strcmp(arg, "MoveEnd") == 0) {
        soul->tutorial_mode = TUTORIAL_NONE;
        if (strcmp(arg, "MoveEnd") == 0) {
            soul->tutorial_holds_input = soul->is_on;
        }
    } else if (strcmp(arg, "ReturnGame") == 0) {
        soul->leaving_shows_the_mark = 1;
        leave_soul_view(machine);
    }
}

static void offer_cancel(struct script_machine *machine, int is_on)
{
    if (machine->soul.cancel_is_offered != is_on) {
        machine->soul.cancel_is_offered = is_on;
        machine->soul.cancel_was_pressed = 0;
    }
}

static void run_button_command(struct script_machine *machine, const char *arg)
{
    struct script_soul *soul;

    soul = &machine->soul;
    if (strcmp(arg, "All:Off") == 0) {
        soul->trick_is_on = 0;
        script_pills_unregister_all(machine);
    } else if (strcmp(arg, "All:On") == 0) {
        soul->trick_is_on = 1;
        soul->back_is_held_off = 0;
        script_pills_register_all(machine);
    } else if (strcmp(arg, "Action:On") == 0) {
        soul->trick_is_on = 1;
        script_pills_register(machine, SCRIPT_PILL_TRICK, 1);
    } else if (strcmp(arg, "Trick:On") == 0) {
        soul->trick_is_on = 1;
        script_pills_register(machine, SCRIPT_PILL_GHOST, 1);
    } else if (strcmp(arg, "Trick:Off") == 0) {
        script_pills_register(machine, SCRIPT_PILL_GHOST, 0);
    } else if (strcmp(arg, "BackToMain:On") == 0 || strcmp(arg, "BackToMain:Off") == 0) {
        script_pills_register(machine, SCRIPT_PILL_BACK, strcmp(arg, "BackToMain:On") == 0);
        soul->back_is_held_off = strcmp(arg, "BackToMain:Off") == 0;
    } else if (strcmp(arg, "Database:On") == 0 || strcmp(arg, "Database:Off") == 0) {
        script_pills_register(machine, SCRIPT_PILL_NOTEBOOK, strcmp(arg, "Database:On") == 0);
    } else if (strcmp(arg, "Rollback:On") == 0) {
        soul->rollback_is_on = 1;
    } else if (strcmp(arg, "Input:Off") == 0) {
        soul->input_is_off = 1;
    } else if (strcmp(arg, "Input:On") == 0) {
        soul->input_is_off = 0;
    } else if (strcmp(arg, "Camera:Off") == 0) {
        soul->camera_is_locked = 1;
    } else if (strcmp(arg, "Camera:On") == 0) {
        soul->camera_is_locked = 0;
    } else if (strcmp(arg, "Jawed:On") == 0 || strcmp(arg, "Jawed:Off") == 0) {
        script_pills_register(machine, SCRIPT_PILL_JOWD, strcmp(arg, "Jawed:On") == 0);
    } else if (strcmp(arg, "Missile:On") == 0 || strcmp(arg, "Missile:Off") == 0) {
        script_pills_register(machine, SCRIPT_PILL_MISSILE, strcmp(arg, "Missile:On") == 0);
    } else if (strcmp(arg, "Cicel:On") == 0 || strcmp(arg, "Cicel:Off") == 0) {
        script_pills_register(machine, SCRIPT_PILL_CICEL, strcmp(arg, "Cicel:On") == 0);
    } else if (strcmp(arg, "Exchange:On") == 0 || strcmp(arg, "Exchange:Off") == 0) {
        script_pills_register(machine, SCRIPT_PILL_EXCHANGE, strcmp(arg, "Exchange:On") == 0);
    } else if (strcmp(arg, "Unlock:On") == 0 || strcmp(arg, "Unlock:Off") == 0) {
        script_pills_register(machine, SCRIPT_PILL_UNLOCK, strcmp(arg, "Unlock:On") == 0);
    } else if (strcmp(arg, "Cancel:On") == 0 || strcmp(arg, "Cancel:Off") == 0) {
        offer_cancel(machine, strcmp(arg, "Cancel:On") == 0);
    }
}

float script_soul_reach(const struct script_machine *machine)
{
    int ghost;

    ghost = machine->soul.active_ghost;
    if (ghost >= 0 && ghost < SCRIPT_GHOST_COUNT && machine->ghost_rules.hand_is_long[ghost]) {
        return SCRIPT_LONG_HAND_REACH_DS_PIXELS;
    }
    if (ghost == SCRIPT_GHOST_MISSILE) {
        return SCRIPT_MISSILE_REACH_DS_PIXELS;
    }
    if (ghost == SCRIPT_GHOST_BOSS) {
        return SCRIPT_BOSS_REACH_DS_PIXELS;
    }
    return SCRIPT_CICEL_REACH_DS_PIXELS;
}

static int set_flames(struct script_ghost_rules *rules, const char *arg)
{
    const struct {
        const char *command;
        int *flag;
        int value;
    } flame_commands[] = {
        { "SoulFireDisp:On", &rules->active_flame_is_off, 0 },
        { "SoulFireDisp:Off", &rules->active_flame_is_off, 1 },
        { "MissileFireDisp:On", &rules->missile_flame_is_off, 0 },
        { "MissileFireDisp:Off", &rules->missile_flame_is_off, 1 },
        { "BossFireDisp:On", &rules->boss_flame_is_off, 0 },
        { "BossFireDisp:Off", &rules->boss_flame_is_off, 1 },
        { "SoulFireColorActive:On", &rules->waiting_flames_are_bright, 1 },
        { "SoulFireColorActive:Off", &rules->waiting_flames_are_bright, 0 },
        { "BossFireColorActive:On", &rules->boss_flame_is_bright, 1 },
        { "BossFireColorActive:Off", &rules->boss_flame_is_bright, 0 },
        { "CoreAndFirePrio:On", &rules->cores_are_in_front, 1 },
        { "CoreAndFirePrio:Off", &rules->cores_are_in_front, 0 },
    };
    unsigned int index;

    for (index = 0; index < sizeof(flame_commands) / sizeof(flame_commands[0]); index++) {
        if (strcmp(arg, flame_commands[index].command) == 0) {
            *flame_commands[index].flag = flame_commands[index].value;
            return 1;
        }
    }
    return 0;
}

static int set_long_hand(struct script_machine *machine, const char *arg)
{
    static const struct {
        const char *command;
        int ghost;
        int is_long;
    } long_hand_commands[] = {
        { "MissileHandLong:On", SCRIPT_GHOST_MISSILE, 1 },
        { "MissileHandLong:Off", SCRIPT_GHOST_MISSILE, 0 },
        { "CicelHandLong:On", SCRIPT_GHOST_CICEL, 1 },
        { "CicelHandLong:Off", SCRIPT_GHOST_CICEL, 0 },
        { "BossHandLong:On", SCRIPT_GHOST_BOSS, 1 },
        { "BossHandLong:Off", SCRIPT_GHOST_BOSS, 0 },
    };
    unsigned int index;

    for (index = 0; index < sizeof(long_hand_commands) / sizeof(long_hand_commands[0]); index++) {
        if (strcmp(arg, long_hand_commands[index].command) == 0) {
            machine->ghost_rules.hand_is_long[long_hand_commands[index].ghost] = long_hand_commands[index].is_long;
            return 1;
        }
    }
    return 0;
}

static void show_the_soul_line(struct script_machine *machine, int is_shown)
{
    if (machine->outputs->soul_line_shown != NULL) {
        machine->outputs->soul_line_shown(is_shown);
    }
}

static void run_exception_command(struct script_machine *machine, const char *arg)
{
    if (set_long_hand(machine, arg) || set_flames(&machine->ghost_rules, arg)) {
        return;
    }
    if (strcmp(arg, "UpdatePhoneDemo") == 0) {
        machine->phone_book.demo_pending = 1;
    } else if (strcmp(arg, "BgLoopOn") == 0) {
        script_background_loop_set(machine, 1);
    } else if (strcmp(arg, "BgLoopOff") == 0) {
        script_background_loop_set(machine, 0);
    } else if (strcmp(arg, "CoreHoseiOff") == 0) {
        machine->soul.camera_follow_is_off = 1;
    } else if (strcmp(arg, "CoreHoseiOn") == 0) {
        machine->soul.camera_follow_is_off = 0;
    } else if (strcmp(arg, "BreakTalk") == 0) {
        machine->pause_bit = 0;
        machine->soul_state_keeps_pause = 0;
    } else if (strcmp(arg, "CountdownSkip") == 0) {
        if (machine->soul.countdown_step < COUNTDOWN_ZERO_STEP) {
            machine->soul.countdown_step = machine->soul.countdown_step + 1;
            machine->soul.countdown_ticks = 1;
        }
    } else if (strcmp(arg, "CountdownForceZero") == 0) {
        if (machine->soul.countdown_step < COUNTDOWN_ZERO_STEP) {
            machine->soul.countdown_step = COUNTDOWN_ZERO_STEP;
            machine->soul.countdown_ticks = 1;
        }
    } else if (strcmp(arg, "GameOverWhiteWait") == 0) {
        machine->soul.white_wipe_is_held = 1;
    } else if (strcmp(arg, "GameOverWhiteProceed") == 0) {
        machine->soul.white_wipe_is_held = 0;
    } else if (strcmp(arg, "ForceDemo") == 0) {
        machine->mode_byte = SCRIPT_MODE_DEMO;
    } else if (strcmp(arg, "Missile:On") == 0) {
        script_soul_make_ghost_active(machine, SCRIPT_GHOST_MISSILE);
    } else if (strcmp(arg, "Missile:Off") == 0 || strcmp(arg, "Cicel:On") == 0) {
        script_soul_make_ghost_active(machine, SCRIPT_GHOST_CICEL);
    } else if (strcmp(arg, "Boss:On") == 0) {
        script_soul_make_ghost_active(machine, SCRIPT_GHOST_BOSS);
    } else if (strcmp(arg, "SoulLineOff") == 0) {
        show_the_soul_line(machine, 0);
    } else if (strcmp(arg, "SoulLineOn") == 0) {
        show_the_soul_line(machine, 1);
    } else if (strcmp(arg, "KillPlayerMark") == 0) {
        if (!machine->soul.is_on) {
            machine->soul.mark_age_ticks = MARK_IS_OFF;
        }
    } else if (strcmp(arg, "KillAllBalloonStrong") == 0) {
        script_balloons_close_the_timed_ones(machine);
    } else if (strcmp(arg, "FadeoutPastDead") == 0) {
        script_ghost_copies_fade_the_shown_ones(machine);
    } else if (strcmp(arg, "PhoneCancel") == 0) {
        script_machine_ask_for_demo_mode(machine);
    } else if (strcmp(arg, "ObjColorModeReset") == 0) {
        machine->new_art_keeps_its_colors = 1;
    } else if (strcmp(arg, "ColorTest") == 0) {
        machine->new_art_keeps_its_colors = 1;
        script_motion_reload_the_colors(machine, "cicel");
    }
}

static void return_from_soul_view(struct script_machine *machine, int mode)
{
    if (machine->soul.is_on) {
        machine->mode_byte = mode;
        machine->soul.back_is_held_off = 0;
        set_soul_view_with_effect(machine, 0, !leaving_skips_the_effect(machine));
    }
}

static void run_custom_soul_command(struct script_machine *machine, const char *arg)
{
    struct script_soul *soul;

    soul = &machine->soul;
    if (strcmp(arg, "Start") == 0) {
        set_soul_view(machine, 1);
        return;
    }
    if (strcmp(arg, "NoEffectStart") == 0) {
        set_soul_view_with_effect(machine, 1, 0);
        return;
    }
    if (!soul->is_on && !soul->is_leaving_view) {
        return;
    }
    if (strcmp(arg, "DemoModeOn") == 0) {
        soul->view_demo_is_on = 1;
    } else if (strcmp(arg, "DemoModeOff") == 0 || strcmp(arg, "DemoModeOffButtonOff") == 0) {
        soul->view_demo_is_on = 0;
        machine->pause_bit = (soul->is_on && soul->view_was_entered_with_effect) || soul->is_leaving_view;
        soul->view_follow_is_off = 0;
        soul->view_back_is_offered = strcmp(arg, "DemoModeOff") == 0;
        soul->back_is_held_off = 0;
    } else if (strcmp(arg, "HoseiOff") == 0) {
        soul->view_follow_is_off = 1;
    } else if (strcmp(arg, "CancelCameraHosei") == 0) {
        soul->view_keeps_the_camera = 1;
    } else if (strcmp(arg, "NoEffectFinish") == 0) {
        soul->next_leaving_is_quiet = 1;
    } else if (strcmp(arg, "ReturnGame") == 0) {
        return_from_soul_view(machine, SCRIPT_MODE_NORMAL);
    } else if (strcmp(arg, "ReturnDemo") == 0) {
        soul->the_view_returned_to_demo = soul->is_on;
        return_from_soul_view(machine, SCRIPT_MODE_DEMO);
    }
}

static void run_system_command(struct script_machine *machine, const char *arg)
{
    int mode;

    if (strcmp(arg, "ChangeMode") != 0 || machine->mode_a_script_asked_for == 0) {
        return;
    }
    mode = machine->mode_a_script_asked_for;
    machine->mode_a_script_asked_for = 0;
    if (mode == SCRIPT_MODE_DEMO && machine->soul.is_on) {
        return_from_soul_view(machine, SCRIPT_MODE_DEMO);
    }
    machine->mode_byte = mode;
}

static void close_the_film_frame(struct script_machine *machine)
{
    machine->film_frame_is_on = 0;
    if (machine->outputs->film_frame_changed != NULL) {
        machine->outputs->film_frame_changed(0, 0);
    }
}

static void run_event_frame_command(struct script_machine *machine, const char *arg)
{
    if (strcmp(arg, "On") != 0) {
        close_the_film_frame(machine);
    }
}

//* native leaves pGameMainSV for the talk, so its colours go too (func_0200ef60) and Finish brings them back (func_0203baac)
static void show_the_ghost_view_colors(struct script_machine *machine, int is_on)
{
    if (machine->soul.is_on && machine->outputs->soul_vision_changed != NULL) {
        machine->outputs->soul_vision_changed(is_on, 0);
    }
}

static int put_up_the_dead_talk(struct script_machine *machine, int object_index, int with_effect)
{
    if (object_index == NO_CORE) {
        object_index = machine->soul.reached_object != NO_CORE ? machine->soul.reached_object : machine->soul.active_object;
    }
    machine->soul.dead_talk_is_on = 1;
    machine->soul.dead_talk_object = object_index;
    machine->soul.dead_core_holds_the_tip = 0;
    script_hints_player_did(machine, SCRIPT_ROUTE_DEAD_TALK, object_index >= 0 && object_index < machine->object_count ? machine->objects[object_index].name : NULL);
    script_machine_set_swirl_with_effect(machine, 1, with_effect);
    show_the_ghost_view_colors(machine, 0);
    close_the_film_frame(machine);
    return object_index;
}

static void start_dead_talk(struct script_machine *machine, int object_index, int with_effect)
{
    object_index = put_up_the_dead_talk(machine, object_index, with_effect);
    if (object_index != NO_CORE && !core_is_for_the_dead(machine, object_index)) {
        script_machine_send(machine, "*", "SYSTEM", "CORETALK");
        return;
    }
    script_machine_send(machine, object_index != NO_CORE ? machine->objects[object_index].name : "*", "SYSTEM", "DEADTALK");
}

static int the_scene_starts_its_dead_talk_on_arrival(const struct script_machine *machine)
{
    return script_machine_handles(machine, "SYSTEM", "SV_DEADCORE") && script_machine_handles(machine, "SVTUTO", "onClick");
}

static void run_dead_talk_command(struct script_machine *machine, const char *arg)
{
    if (strcmp(arg, "Finish") == 0) {
        if (machine->soul.dead_talk_is_on) {
            show_the_ghost_view_colors(machine, 1);
        }
        machine->soul.dead_talk_is_on = 0;
        forget_the_reach(&machine->soul);
        script_machine_set_swirl(machine, 0);
    } else if (strcmp(arg, "Abort") == 0) {
        if (machine->soul.dead_talk_is_on) {
            script_machine_set_swirl(machine, 0);
        }
        machine->soul.dead_talk_is_on = 0;
        forget_the_reach(&machine->soul);
        run_custom_soul_command(machine, "NoEffectFinish");
        return_from_soul_view(machine, SCRIPT_MODE_DEMO);
    } else if (strcmp(arg, "Restart") == 0) {
        if (!machine->soul.is_on) {
            set_soul_view_with_effect(machine, 1, 0);
        }
        //* native func_0203c03c enters func_0203bd84 at state 3, past the state that sends DEADTALK or CORETALK
        put_up_the_dead_talk(machine, machine->soul.dead_talk_is_on ? machine->soul.dead_talk_object : NO_CORE, 0);
    }
}

static int start_the_final_rewind_movie(struct script_machine *machine)
{
    int ticks;

    if (!machine->soul.time_leap_is_final || machine->auto_press == SCRIPT_AUTO_FAST || machine->outputs->movie_of_class_started == NULL) {
        return 0;
    }
    ticks = machine->outputs->movie_of_class_started(SCRIPT_MOVIE_CLASS_ROLLBACK_FINAL);
    if (ticks > 0) {
        machine->movie_ticks_left = ticks;
        machine->movie_class_id = SCRIPT_MOVIE_CLASS_ROLLBACK_FINAL;
        machine->movie_vm = NULL;
    }
    return ticks;
}

//* native func_0203e318 fades the music out over 30 frames once Rewind is pressed, except in its final mode
static void fade_the_music_for_the_rewind(struct script_machine *machine)
{
    if (!machine->soul.time_leap_is_final) {
        script_machine_stop_music(machine, REWIND_FADE_TICKS);
    }
}

static void start_the_time_jump(struct script_machine *machine)
{
    int ticks;

    script_machine_black_out_the_swirl(machine);
    ticks = start_the_final_rewind_movie(machine);
    if (ticks <= 0 && machine->outputs->movie_started != NULL && machine->time_jump_movie_ticks > 0) {
        ticks = machine->time_jump_movie_ticks;
        machine->movie_ticks_left = machine->auto_press == SCRIPT_AUTO_FAST ? 0 : machine->time_jump_movie_ticks;
        machine->movie_class_id = SCRIPT_MOVIE_CLASS_ROLLBACK;
        machine->movie_vm = NULL;
        machine->outputs->movie_started(TIME_JUMP_MOVIE);
        if (machine->movie_ticks_left == 0) {
            script_fades_end_a_movie(machine, machine->movie_class_id);
        }
    }
    machine->soul.time_jump_holds_the_room = ticks > 0 && machine->movie_ticks_left > 0;
    machine->side_hourglass_leaves_with_the_scene = 1;
    schedule_native_event(machine, &machine->soul.time_jump_event, "timeleap", "jump", ticks > 0 ? ticks : TIME_JUMP_AFTER_TICKS);
}

static void step_the_rewind_select(struct script_machine *machine)
{
    struct script_soul *soul;

    soul = &machine->soul;
    if (soul->rewind_select_ticks == 0) {
        return;
    }
    soul->rewind_select_ticks = soul->rewind_select_ticks + 1;
    if (soul->rewind_press_ticks == 0) {
        return;
    }
    soul->rewind_press_ticks = soul->rewind_press_ticks + 1;
    if (soul->rewind_press_ticks > REWIND_PRESS_TO_MOVIE_TICKS) {
        soul->rewind_select_ticks = 0;
        soul->rewind_press_ticks = 0;
        start_the_time_jump(machine);
    }
}

static void run_message_command(struct script_machine *machine, const char *arg)
{
    (void)arg;
    script_talk_note_forward(machine);
}

static void run_free_camera_command(struct script_machine *machine, const char *arg)
{
    machine->soul.camera_tutorial_is_on = strcmp(arg, "TutorialStart") == 0;
}

static int timeleap_is_up(const struct script_machine *machine)
{
    return machine->soul.rewind_select_ticks != 0 || machine->soul.time_jump_event.target != NULL;
}

static void run_timeleap_command(struct script_machine *machine, const char *arg)
{
    if (strcmp(arg, "BREAK") == 0) {
        //* native func_0203e508 only asks for demo mode, as op 0x68 does, and leaves the vortex up until op 0xdf
        script_machine_ask_for_demo_mode(machine);
    } else if (strcmp(arg, "SELECT") == 0 || ((strcmp(arg, "RESTART") == 0 || strcmp(arg, "RESTART FINAL") == 0) && !timeleap_is_up(machine))) {
        if (!timeleap_is_up(machine)) {
            machine->soul.time_leap_is_final = strcmp(arg, "RESTART FINAL") == 0;
        }
        if (machine->auto_press == SCRIPT_AUTO_FAST) {
            fade_the_music_for_the_rewind(machine);
            start_the_time_jump(machine);
        } else {
            machine->soul.rewind_select_ticks = 1;
            machine->soul.rewind_press_ticks = 0;
            if (machine->outputs->marked != NULL) {
                machine->outputs->marked("rewind_select", arg);
            }
        }
    }
}

struct gameapp_command {
    const char *verb;
    void (*run)(struct script_machine *machine, const char *arg);
};

static const struct gameapp_command gameapp_commands[] = {
    { "SoulVision", enter_scripted_soul_view },
    { "Message", run_message_command },
    { "SVTUTO", run_tutorial_command },
    { "Button", run_button_command },
    { "Exception", run_exception_command },
    { "CustomSoulVision", run_custom_soul_command },
    { "EyeCatch", start_eye_catch },
    { "FreeCamera", run_free_camera_command },
    { "Timeleap", run_timeleap_command },
    { "DeadTalk", run_dead_talk_command },
    { "System", run_system_command },
    { "Exchange", script_exchange_run_command },
    { "EventFrame", run_event_frame_command },
};

static const struct gameapp_command *find_gameapp_command(const char *verb)
{
    unsigned int index;

    for (index = 0; index < sizeof(gameapp_commands) / sizeof(gameapp_commands[0]); index++) {
        if (strcmp(verb, gameapp_commands[index].verb) == 0) {
            return &gameapp_commands[index];
        }
    }
    return NULL;
}

int script_soul_knows_command(const char *verb)
{
    return find_gameapp_command(verb) != NULL;
}

void script_soul_run_command(struct script_machine *machine, const char *verb, const char *arg)
{
    const struct gameapp_command *command;

    command = find_gameapp_command(verb);
    if (command != NULL) {
        command->run(machine, arg);
    }
}

static int tutorial_input_is_held(const struct script_machine *machine)
{
    const struct script_soul *soul;

    soul = &machine->soul;
    return soul->tip_is_out || soul->held_x != 0.0f || soul->held_y != 0.0f;
}

static void send_tutorial_input(struct script_machine *machine)
{
    struct script_soul *soul;
    int is_held;

    soul = &machine->soul;
    is_held = tutorial_input_is_held(machine);
    if (soul->tutorial_mode == TUTORIAL_TOUCH_CHECK) {
        if (!soul->tutorial_click_was_sent) {
            if (is_held) {
                soul->tutorial_click_was_sent = 1;
                script_machine_send(machine, "*", "SVTUTO", "onClick");
            }
        } else if (is_held) {
            script_machine_send(machine, "*", "SVTUTO", "onTouch");
        } else {
            soul->tutorial_click_was_sent = 0;
            script_machine_send(machine, "*", "SVTUTO", "onRelease");
        }
    } else if (soul->tutorial_mode == TUTORIAL_MOVE && is_held) {
        script_machine_send(machine, "*", "SVTUTO", "move");
    }
}

int script_soul_world_is_playable(const struct script_machine *machine)
{
    return !machine->pause_bit && machine->mode_byte == SCRIPT_MODE_NORMAL && !machine->soul.input_is_off && !machine->soul.dead_talk_is_on && !machine->choice.is_open;
}

int script_soul_a_trick_plays_out_in_demo_mode(const struct script_machine *machine)
{
    return machine->soul.a_trick_is_playing_out && !machine->pause_bit && machine->mode_byte == SCRIPT_MODE_DEMO && machine->talk.phase == SCRIPT_TALK_CLOSED && !machine->soul.input_is_off && !machine->soul.dead_talk_is_on && !machine->choice.is_open && !machine->narration.is_running && machine->movie_ticks_left == 0;
}

static const char *pill_word(enum script_pill_id id)
{
    switch (id) {
    case SCRIPT_PILL_TRICK:
        return "trick";
    case SCRIPT_PILL_GHOST:
        return "ghost";
    case SCRIPT_PILL_BACK:
        return "back";
    case SCRIPT_PILL_EXCHANGE:
        return "swap";
    case SCRIPT_PILL_UNLOCK:
        return "unlock";
    default:
        return "other";
    }
}

static int pill_answers_a_press(const struct script_machine *machine, enum script_pill_id id)
{
    char detail[48];

    if (script_pills_is_up(machine, id)) {
        return 1;
    }
    if (machine->auto_press == SCRIPT_AUTO_OFF) {
        return 0;
    }
    if (machine->outputs->marked != NULL) {
        snprintf(detail, sizeof(detail), "pill=%s step=%d", pill_word(id), machine->soul.route_step);
        machine->outputs->marked("acted_before_pill", detail);
    }
    return 1;
}

static int game_over_waits_for_a_retry(const struct script_machine *machine)
{
    return machine->game_over_is_pending && machine->talk.phase == SCRIPT_TALK_CLOSED && !machine->talk_is_open;
}

static const struct script_route_step *current_route_step(const struct script_machine *machine);
static void finish_route_step(struct script_machine *machine, const struct script_route_step *step);

static void forget_the_core_kept_for_the_retry(struct script_machine *machine)
{
    machine->soul_core_kept_for_the_retry[0] = '\0';
    machine->scene_kept_for_the_retry[0] = '\0';
    machine->soul_slot_kept_for_the_retry = 0;
}

static void keep_the_core_the_soul_failed_on(struct script_machine *machine)
{
    forget_the_core_kept_for_the_retry(machine);
    if (machine->soul.active_object == NO_CORE || machine->scene_name == NULL) {
        return;
    }
    snprintf(machine->soul_core_kept_for_the_retry, sizeof(machine->soul_core_kept_for_the_retry), "%s", machine->objects[machine->soul.active_object].name);
    snprintf(machine->scene_kept_for_the_retry, sizeof(machine->scene_kept_for_the_retry), "%s", machine->scene_name);
    machine->soul_slot_kept_for_the_retry = machine->soul.active_slot;
}

static void reload_the_scene_for_the_retry(struct script_machine *machine)
{
    machine->route_step_after_retry = machine->soul.route_step;
    keep_the_core_the_soul_failed_on(machine);
    machine->scene_is_being_retried = 1;
    machine->retry_fades_in_from_black = 1;
    if (script_machine_go_back_to_the_checkpoint(machine)) {
        forget_the_core_kept_for_the_retry(machine);
        if (machine->outputs->marked != NULL) {
            machine->outputs->marked("retry_from_checkpoint", machine->checkpoint_scene);
        }
        return;
    }
    script_machine_reload_scene(machine);
}

//* native pGameRestartShort (func_0203e998) plays the short rewind before it starts the scene again
static int start_the_rewind_of_a_retry(struct script_machine *machine)
{
    if (machine->auto_press == SCRIPT_AUTO_FAST || machine->outputs->movie_of_class_started == NULL) {
        return 0;
    }
    machine->movie_ticks_left = machine->outputs->movie_of_class_started(SCRIPT_MOVIE_CLASS_ROLLBACK_SHORT);
    if (machine->movie_ticks_left <= 0) {
        return 0;
    }
    machine->movie_class_id = SCRIPT_MOVIE_CLASS_ROLLBACK_SHORT;
    machine->movie_vm = NULL;
    machine->skipped_movie_vm = NULL;
    machine->retry_waits_for_the_rewind = 1;
    return 1;
}

static void retry_the_fate_attempt(struct script_machine *machine, const char *what)
{
    int restarts_in_place;

    machine->game_over_is_pending = 0;
    machine->soul.rollback_is_on = 0;
    restarts_in_place = script_machine_handles(machine, "SYSTEM", "RESTART");
    machine->retries_of_the_scene = machine->retries_of_the_scene + 1;
    if (machine->outputs->marked != NULL) {
        machine->outputs->marked(what, restarts_in_place ? "restart" : "reload");
    }
    if (restarts_in_place) {
        script_machine_send(machine, "*", "SYSTEM", "RESTART");
        script_hints_scene_retried(machine);
        return;
    }
    if (start_the_rewind_of_a_retry(machine)) {
        return;
    }
    reload_the_scene_for_the_retry(machine);
}

//* the world stands still under the film, as pGameRestartShort has left the scene by then
int script_soul_step_the_rewind_of_a_retry(struct script_machine *machine)
{
    if (!machine->retry_waits_for_the_rewind) {
        return 0;
    }
    if (machine->movie_ticks_left > 0) {
        machine->movie_ticks_left = machine->movie_ticks_left - 1;
        if (machine->movie_ticks_left == 0) {
            script_fades_end_a_movie(machine, machine->movie_class_id);
        }
    }
    if (machine->movie_ticks_left == 0) {
        machine->retry_waits_for_the_rewind = 0;
        reload_the_scene_for_the_retry(machine);
    }
    script_fades_update(machine);
    report_hud(machine);
    return 1;
}

//* the five pGameRestart classes run func_0203e890, which plays the clock as a child and sends timeleap jump when it ends, so the room's scripts stand still meanwhile
int script_soul_step_the_time_jump(struct script_machine *machine)
{
    if (!machine->soul.time_jump_holds_the_room) {
        return 0;
    }
    if (machine->movie_ticks_left > 0) {
        machine->movie_ticks_left = machine->movie_ticks_left - 1;
        if (machine->movie_ticks_left == 0) {
            script_fades_end_a_movie(machine, machine->movie_class_id);
        }
    }
    if (machine->movie_ticks_left == 0) {
        machine->soul.time_jump_holds_the_room = 0;
        if (machine->soul.time_jump_event.target != NULL) {
            machine->soul.time_jump_event.at = (long long)machine->tick;
        }
    }
    script_fades_update(machine);
    report_hud(machine);
    return 1;
}

static void retry_after_the_game_over(struct script_machine *machine)
{
    retry_the_fate_attempt(machine, "game_over_retry");
}

struct question_rule {
    const char *name;
    int marked_option;
};

static const struct question_rule question_rules[SCRIPT_QUESTION_KIND_COUNT] = {
    [SCRIPT_QUESTION_ROLLBACK] = { "rollback", SCRIPT_QUESTION_OPTION_NO }
};

static void open_question(struct script_machine *machine, enum script_question_kind kind)
{
    struct script_soul *soul;

    soul = &machine->soul;
    soul->question_is_open = 1;
    soul->question_kind = kind;
    soul->question_cursor = question_rules[kind].marked_option;
    soul->question_answer_is_pending = SCRIPT_QUESTION_ANSWER_NONE;
    soul->question_answer = SCRIPT_QUESTION_ANSWER_NONE;
    if (machine->outputs->marked != NULL) {
        machine->outputs->marked("question_opened", question_rules[kind].name);
    }
}

static int the_scene_is_between_states(const struct script_machine *machine)
{
    return machine->fade_count > 0 || machine->soul.input_is_off || machine->narration.is_running || machine->movie_ticks_left > 0 || machine->teardown_at >= 0 || machine->load_at >= 0;
}

int script_soul_offers_the_rollback(const struct script_machine *machine)
{
    return !the_scene_is_between_states(machine) && script_pills_is_up(machine, SCRIPT_PILL_HOURGLASS) && !machine->pause_bit && machine->talk.phase == SCRIPT_TALK_CLOSED && !machine->talk_is_open && !machine->choice.is_open && !game_over_waits_for_a_retry(machine);
}

static int take_rollback(struct script_machine *machine)
{
    if (!script_soul_offers_the_rollback(machine)) {
        return 0;
    }
    script_pills_press(machine, SCRIPT_PILL_HOURGLASS, 0);
    open_question(machine, SCRIPT_QUESTION_ROLLBACK);
    return 1;
}

static void act_on_the_answer(struct script_machine *machine, enum script_question_kind kind, int is_yes)
{
    switch (kind) {
    case SCRIPT_QUESTION_ROLLBACK:
        if (is_yes) {
            retry_the_fate_attempt(machine, "rollback_retry");
        }
        break;
    default:
        break;
    }
}

static void answer_the_question(struct script_machine *machine, int is_yes)
{
    struct script_soul *soul;

    soul = &machine->soul;
    soul->question_is_open = 0;
    soul->question_answer = is_yes ? SCRIPT_QUESTION_ANSWER_YES : SCRIPT_QUESTION_ANSWER_NO;
    if (machine->outputs->marked != NULL) {
        machine->outputs->marked("question_answered", is_yes ? "yes" : "no");
    }
    act_on_the_answer(machine, soul->question_kind, is_yes);
}

static void drop_the_input_the_question_holds(struct script_machine *machine)
{
    struct script_soul *soul;

    soul = &machine->soul;
    machine->press_is_pending = 0;
    soul->ghost_is_pending = 0;
    soul->character_button_is_pending = 0;
    soul->tap_group_is_pending = 0;
    soul->rollback_is_pending = 0;
    soul->question_answer_is_pending = SCRIPT_QUESTION_ANSWER_NONE;
    soul->direction_x = 0;
    soul->direction_y = 0;
    soul->held_x = 0.0f;
    soul->held_y = 0.0f;
    soul->touch_is_down = 0;
}

int script_soul_step_question(struct script_machine *machine)
{
    struct script_soul *soul;
    int answer;

    soul = &machine->soul;
    if (!soul->question_is_open) {
        return 0;
    }
    answer = soul->question_answer_is_pending;
    if (answer == SCRIPT_QUESTION_ANSWER_NONE && machine->press_is_pending) {
        answer = soul->question_cursor == SCRIPT_QUESTION_OPTION_YES ? SCRIPT_QUESTION_ANSWER_YES : SCRIPT_QUESTION_ANSWER_NO;
    }
    if (answer == SCRIPT_QUESTION_ANSWER_NONE && soul->ghost_is_pending) {
        answer = SCRIPT_QUESTION_ANSWER_NO;
    }
    if (answer == SCRIPT_QUESTION_ANSWER_NONE && soul->direction_x != 0) {
        soul->question_cursor = soul->direction_x > 0 ? SCRIPT_QUESTION_OPTION_NO : SCRIPT_QUESTION_OPTION_YES;
    }
    drop_the_input_the_question_holds(machine);
    if (answer != SCRIPT_QUESTION_ANSWER_NONE) {
        answer_the_question(machine, answer == SCRIPT_QUESTION_ANSWER_YES);
    }
    script_pills_step(machine);
    report_hud(machine);
    return 1;
}

static void step_the_game_over(struct script_machine *machine)
{
    if (!game_over_waits_for_a_retry(machine)) {
        return;
    }
    if (machine->game_over_talk_ended_at == 0) {
        machine->game_over_talk_ended_at = machine->tick;
    }
    if (machine->auto_press != SCRIPT_AUTO_OFF && machine->tick - machine->game_over_talk_ended_at >= GAME_OVER_MENU_TICKS) {
        retry_after_the_game_over(machine);
    }
}

int script_soul_ghost_view_offers_a_trick(const struct script_machine *machine)
{
    const struct script_soul *soul;

    soul = &machine->soul;
    return soul->is_on && !soul->is_leaving_view && machine->mode_byte == SCRIPT_MODE_NORMAL && soul->tutorial_mode == TUTORIAL_NONE && !a_scripted_event_holds_the_soul(machine) && !script_exchange_is_on(machine) && soul->trick_is_on && soul->active_ghost != SCRIPT_GHOST_MISSILE && soul->active_object != NO_CORE && soul->drag_ticks_left == 0 && !soul->dead_core_holds_the_tip && soul->action_is_due_in == 0 && !soul->trick_waits_for_the_leave && !core_is_busy(machine) && !core_names_no_trick(machine);
}

static void take_trick_in_the_ghost_view(struct script_machine *machine)
{
    if (!script_soul_ghost_view_offers_a_trick(machine) || !pill_answers_a_press(machine, SCRIPT_PILL_TRICK)) {
        return;
    }
    script_pills_press(machine, SCRIPT_PILL_TRICK, PILL_HOLD_AFTER_TRICK);
    if (machine->outputs->marked != NULL) {
        machine->outputs->marked("trick_from_ghost_view", machine->objects[machine->soul.active_object].name);
    }
    machine->soul.trick_waits_for_the_leave = 1;
    machine->mode_byte = SCRIPT_MODE_NORMAL;
    set_soul_view(machine, 0);
}

static void fire_the_trick_kept_for_the_leave(struct script_machine *machine)
{
    struct script_soul *soul;
    const struct script_route_step *leave;

    soul = &machine->soul;
    if (!soul->trick_waits_for_the_leave || soul->is_leaving_view || soul->view_change_ticks_left > 0) {
        return;
    }
    soul->trick_waits_for_the_leave = 0;
    if (soul->is_on || !script_soul_world_is_playable(machine) || !soul->trick_is_on || core_is_busy(machine) || core_names_no_trick(machine)) {
        if (machine->outputs->marked != NULL) {
            machine->outputs->marked("trick_from_ghost_view_dropped", soul->active_object != NO_CORE ? machine->objects[soul->active_object].name : "-");
        }
        return;
    }
    soul->mark_age_ticks = MARK_IS_OFF;
    leave = current_route_step(machine);
    if (leave != NULL && leave->action == SCRIPT_ROUTE_GHOST_OFF && soul->route_step + 1 < machine->route->step_count) {
        const struct script_route_step *next = &machine->route->steps[soul->route_step + 1];

        if (next->action == SCRIPT_ROUTE_TRICK && strcmp(next->script, leave->script) == 0 &&
            next->slot == soul->active_slot && strcmp(next->object, machine->objects[soul->active_object].name) == 0 &&
            (leave->object[0] == '\0' || strcmp(leave->object, next->object) == 0)) {
            finish_route_step(machine, leave);
        }
    }
    fire_trick(machine);
}

static void take_press(struct script_machine *machine)
{
    struct script_soul *soul;

    soul = &machine->soul;
    soul->presses_taken = soul->presses_taken + 1;
    if (machine->talk.phase != SCRIPT_TALK_CLOSED && script_talk_wants_a_press(machine)) {
        script_talk_note_press(machine);
        return;
    }
    if (script_narration_takes_a_skip(&machine->narration)) {
        script_narration_note_press(&machine->narration);
        return;
    }
    if (machine->choice.is_open) {
        script_choice_pick(machine, machine->choice.cursor);
        return;
    }
    if (game_over_waits_for_a_retry(machine)) {
        retry_after_the_game_over(machine);
        return;
    }
    if (soul->rewind_select_ticks >= SCRIPT_REWIND_SLIDE_TICKS) {
        if (soul->rewind_press_ticks == 0) {
            soul->rewind_press_ticks = 1;
            //* native func_0203e318 fades both screens to black before the film
            script_fades_add(machine, NULL, SCRIPT_FADE_OUT_KIND, REWIND_FADE_TICKS);
            fade_the_music_for_the_rewind(machine);
        }
        return;
    }
    if (soul->tutorial_mode != TUTORIAL_NONE) {
        return;
    }
    if (soul->exchange.phase == SCRIPT_EXCHANGE_LINKED) {
        if (pill_answers_a_press(machine, SCRIPT_PILL_EXCHANGE)) {
            script_pills_press(machine, SCRIPT_PILL_EXCHANGE, PILL_HOLD_AFTER_TRICK);
            script_exchange_confirm(machine);
        }
        return;
    }
    if (soul->is_on) {
        take_trick_in_the_ghost_view(machine);
        return;
    }
    if (script_soul_world_is_playable(machine) && soul->trick_is_on && soul->active_ghost != SCRIPT_GHOST_MISSILE && !core_is_busy(machine) && pill_answers_a_press(machine, SCRIPT_PILL_TRICK)) {
        script_pills_press(machine, SCRIPT_PILL_TRICK, PILL_HOLD_AFTER_TRICK);
        if (core_names_no_trick(machine)) {
            soul->tricks_refused = soul->tricks_refused + 1;
            script_hints_player_did(machine, SCRIPT_ROUTE_TRICK, machine->active_core_name);
            if (machine->outputs->sound_played != NULL) {
                machine->outputs->sound_played(TRICK_REFUSED_SOUND_KIND);
            }
            return;
        }
        soul->mark_age_ticks = MARK_IS_OFF;
        fire_trick(machine);
    }
}

static void take_cancel(struct script_machine *machine)
{
    struct script_soul *soul;

    soul = &machine->soul;
    if (!script_pills_is_up(machine, SCRIPT_PILL_BACK)) {
        return;
    }
    script_pills_press(machine, SCRIPT_PILL_BACK, 0);
    soul->cancel_was_pressed = 1;
    if (machine->outputs->sound_played != NULL) {
        machine->outputs->sound_played(CANCEL_SOUND_KIND);
    }
    schedule_native_event(machine, &soul->cancel_event, "CANCEL", "CALL", SCRIPT_PILL_PRESS_TICKS);
}

static void take_ghost_button(struct script_machine *machine)
{
    struct script_soul *soul;

    soul = &machine->soul;
    if (script_pills_cancel_is_offered(machine)) {
        take_cancel(machine);
        return;
    }
    if (soul->view_change_ticks_left > 0 || soul->tutorial_holds_input) {
        return;
    }
    if (script_exchange_is_on(machine)) {
        if (soul->exchange.phase == SCRIPT_EXCHANGE_LINKED && pill_answers_a_press(machine, SCRIPT_PILL_UNLOCK)) {
            script_pills_press(machine, SCRIPT_PILL_UNLOCK, PILL_HOLD_AFTER_TRICK);
            script_exchange_cancel(machine);
        }
        return;
    }
    if (soul->is_on && !soul->view_demo_is_on && soul->tutorial_mode == TUTORIAL_NONE) {
        if (pill_answers_a_press(machine, SCRIPT_PILL_BACK)) {
            script_pills_press(machine, SCRIPT_PILL_BACK, PILL_HOLD_AFTER_VIEW_CHANGE);
            machine->mode_byte = SCRIPT_MODE_NORMAL;
            set_soul_view(machine, 0);
        }
        return;
    }
    if (!soul->is_on && script_soul_world_is_playable(machine) && !soul->ghost_pill_is_held_out && pill_answers_a_press(machine, SCRIPT_PILL_GHOST)) {
        script_pills_press(machine, SCRIPT_PILL_GHOST, PILL_HOLD_AFTER_VIEW_CHANGE);
        soul->player_opened_soul_view = 1;
        set_soul_view(machine, 1);
        if (soul->active_object == NO_CORE) {
            int first_core;

            first_core = nearest_core_to_camera(machine);
            if (first_core != NO_CORE) {
                arrive_at_core(machine, first_core, 0);
            }
        }
    }
}

static int free_camera_is_allowed(const struct script_machine *machine)
{
    const struct script_soul *soul;

    soul = &machine->soul;
    if (soul->is_on || soul->camera_is_locked) {
        return 0;
    }
    if (soul->camera_tutorial_is_on) {
        return 1;
    }
    return !soul->free_camera_is_forbidden && script_soul_world_is_playable(machine) && !a_scripted_event_holds_the_soul(machine);
}

void script_soul_drag_camera(struct script_machine *machine, float delta_x, float delta_y)
{
    struct script_soul *soul;
    int whole_x;
    int whole_y;

    soul = &machine->soul;
    if (!free_camera_is_allowed(machine)) {
        return;
    }
    soul->camera_drag_x = soul->camera_drag_x + delta_x;
    soul->camera_drag_y = soul->camera_drag_y + delta_y;
    whole_x = (int)soul->camera_drag_x;
    whole_y = (int)soul->camera_drag_y;
    soul->camera_drag_x = soul->camera_drag_x - (float)whole_x;
    soul->camera_drag_y = soul->camera_drag_y - (float)whole_y;
    if (whole_x != 0 || whole_y != 0) {
        script_machine_scroll_camera(machine, whole_x, whole_y);
    }
    soul->free_camera_moved_this_tick = 1;
}

static void move_free_camera(struct script_machine *machine)
{
    struct script_soul *soul;
    float move_x;
    float move_y;

    soul = &machine->soul;
    move_x = soul->held_x;
    move_y = soul->held_y;
    if (move_x == 0.0f && move_y == 0.0f) {
        move_x = soul->view_pan_x;
        move_y = soul->view_pan_y;
    }
    if (move_x == 0.0f && move_y == 0.0f) {
        return;
    }
    if (!free_camera_is_allowed(machine) || (talk_holds_the_soul(machine) && !soul->camera_tutorial_is_on)) {
        return;
    }
    script_machine_scroll_camera(machine, (int)lroundf(move_x * CAMERA_FREE_SPEED_PIXELS), (int)lroundf(move_y * CAMERA_FREE_SPEED_PIXELS));
    soul->free_camera_moved_this_tick = 1;
}

static void follow_point_in_ghost_view(struct script_machine *machine, float point_x, float point_y, int left, int right, int top, int bottom)
{
    int across;
    int down;
    int step_x;
    int step_y;

    //* native func_02032914 follows from its first update, while the opening spokes still play
    across = (int)point_x - (machine->camera_x - machine->world_origin_x);
    down = (int)point_y - (machine->camera_y - machine->world_origin_y);
    step_x = across < left ? -GHOST_FOLLOW_STEP : (across > right ? GHOST_FOLLOW_STEP : 0);
    step_y = down < top ? -GHOST_FOLLOW_STEP : (down > bottom ? GHOST_FOLLOW_STEP : 0);
    if (step_x != 0 || step_y != 0) {
        script_machine_scroll_camera(machine, step_x, step_y);
    }
}

static void follow_core_in_ghost_view(struct script_machine *machine, float core_x, float core_y)
{
    follow_point_in_ghost_view(machine, core_x, core_y, GHOST_FOLLOW_LEFT, GHOST_FOLLOW_RIGHT, GHOST_FOLLOW_TOP, GHOST_FOLLOW_BOTTOM);
}

static int normal_play_is_running(const struct script_machine *machine)
{
    return !machine->soul.is_on && !machine->pause_bit && machine->mode_byte == SCRIPT_MODE_NORMAL && !machine->film_frame_is_on && !machine->swirl_is_on;
}

static void count_the_wait_before_following(struct script_machine *machine)
{
    struct script_soul *soul;

    soul = &machine->soul;
    if (!normal_play_is_running(machine)) {
        soul->camera_follow_wait = NORMAL_FOLLOW_WAITS_TICKS;
        soul->camera_follow_x = 0.0f;
    } else if (soul->camera_follow_wait > 0) {
        soul->camera_follow_wait = soul->camera_follow_wait - 1;
    }
}

static void follow_core_in_normal_play(struct script_machine *machine, float core_x, float core_y)
{
    struct script_soul *soul;
    const struct script_room_bounds *bounds;
    int across;
    int down;
    float step_y;
    int whole_x;
    int whole_y;

    soul = &machine->soul;
    if (!normal_play_is_running(machine) || soul->camera_follow_wait > 0 || machine->room < 0 || machine->room >= SCRIPT_ROOM_ID_MAX) {
        return;
    }
    bounds = &machine->room_bounds[machine->room];
    across = (int)core_x - (machine->camera_x - machine->world_origin_x);
    down = (int)core_y - (machine->camera_y - machine->world_origin_y);
    step_y = 0.0f;
    if (bounds->height > DS_VIEW_HEIGHT) {
        step_y = (float)script_machine_camera_band_snap(machine, (int)core_y);
        if (step_y == 0.0f) {
            step_y = down < NORMAL_FOLLOW_TOP ? -NORMAL_FOLLOW_STEP_Y : (down > NORMAL_FOLLOW_BOTTOM ? NORMAL_FOLLOW_STEP_Y : 0.0f);
        }
    }
    if (bounds->width > DS_VIEW_WIDTH) {
        if (across < NORMAL_FOLLOW_LEFT) {
            soul->camera_follow_x = -NORMAL_FOLLOW_STEP_X;
        } else if (across > NORMAL_FOLLOW_RIGHT) {
            soul->camera_follow_x = NORMAL_FOLLOW_STEP_X;
        }
    } else {
        soul->camera_follow_x = 0.0f;
    }
    soul->camera_carry_x = soul->camera_carry_x + soul->camera_follow_x;
    soul->camera_carry_y = soul->camera_carry_y + step_y;
    whole_x = (int)soul->camera_carry_x;
    whole_y = (int)soul->camera_carry_y;
    soul->camera_carry_x = soul->camera_carry_x - (float)whole_x;
    soul->camera_carry_y = soul->camera_carry_y - (float)whole_y;
    if (whole_x != 0 || whole_y != 0) {
        script_machine_scroll_camera(machine, whole_x, whole_y);
    }
    soul->camera_follow_x = soul->camera_follow_x * NORMAL_FOLLOW_FADE;
    if (fabsf(soul->camera_follow_x) < NORMAL_FOLLOW_STOPS_BELOW) {
        soul->camera_follow_x = 0.0f;
    }
}

static void pan_the_ghost_view(struct script_machine *machine)
{
    struct script_soul *soul;

    soul = &machine->soul;
    if (!soul->is_on) {
        soul->view_was_panned = 0;
        return;
    }
    soul->free_camera_holds = 0;
    if (soul->tip_input_is_held && (soul->held_x != 0.0f || soul->held_y != 0.0f || soul->touch_drags_the_tip)) {
        soul->view_was_panned = 0;
    }
    if ((soul->view_pan_x == 0.0f && soul->view_pan_y == 0.0f) || soul->camera_is_locked || a_scripted_event_holds_the_soul(machine)) {
        return;
    }
    script_machine_scroll_camera(machine, (int)lroundf(soul->view_pan_x * CAMERA_FREE_SPEED_PIXELS), (int)lroundf(soul->view_pan_y * CAMERA_FREE_SPEED_PIXELS));
    soul->view_was_panned = 1;
}

//* native func_02032914 follows the tip through a jump, for as long as the player holds the stick or the pen
static int the_player_holds_the_chain_out(const struct script_machine *machine)
{
    const struct script_soul *soul;
    int input_is_held;

    soul = &machine->soul;
    input_is_held = soul->held_x != 0.0f || soul->held_y != 0.0f || (soul->touch_is_down && (soul->touch_drags_the_tip || soul->drag_carries_on));
    return soul->is_on && input_is_held && !soul->dead_core_holds_the_tip && soul->drag_ticks_left == 0 && !script_exchange_is_on(machine) && !a_scripted_event_holds_the_soul(machine) && (soul->tip_is_out || soul->drag_carries_on);
}

static void follow_core_with_camera(struct script_machine *machine)
{
    struct script_soul *soul;
    float core_x;
    float core_y;

    soul = &machine->soul;
    count_the_wait_before_following(machine);
    if (machine->auto_press == SCRIPT_AUTO_FAST || soul->camera_follow_is_off || soul->view_follow_is_off || soul->camera_is_locked || soul->dead_talk_is_on || machine->pan_is_active || soul->active_object == NO_CORE) {
        return;
    }
    if (soul->is_on && (soul->view_is_a_tutorial || core_is_busy(machine))) {
        return;
    }
    core_position(machine, soul->active_object, soul->active_slot, &core_x, &core_y);
    if (soul->is_on && script_exchange_holds_the_chain_out(machine)) {
        float target_x;
        float target_y;

        core_position(machine, soul->exchange.target_object, soul->exchange.target_slot, &target_x, &target_y);
        follow_core_in_ghost_view(machine, (core_x + target_x) / 2.0f, (core_y + target_y) / 2.0f);
    } else if (the_player_holds_the_chain_out(machine) && !soul->view_was_panned) {
        follow_point_in_ghost_view(machine, soul->tip_x, soul->tip_y, GHOST_TIP_FOLLOW_LEFT, GHOST_TIP_FOLLOW_RIGHT, GHOST_TIP_FOLLOW_TOP, GHOST_TIP_FOLLOW_BOTTOM);
    } else if (soul->is_on && !soul->view_was_panned) {
        follow_core_in_ghost_view(machine, core_x, core_y);
    } else if (!soul->is_on && soul->free_camera_moved_this_tick) {
        soul->camera_follow_x = 0.0f;
        soul->free_camera_holds = 1;
        soul->free_camera_core_x = core_x;
        soul->free_camera_core_y = core_y;
    } else if (!soul->is_on && soul->free_camera_holds && fabsf(core_x - soul->free_camera_core_x) <= FREE_CAMERA_CORE_SLACK && fabsf(core_y - soul->free_camera_core_y) <= FREE_CAMERA_CORE_SLACK) {
        return;
    } else if (!soul->is_on) {
        soul->free_camera_holds = 0;
        follow_core_in_normal_play(machine, core_x, core_y);
    }
}

static const struct script_route_step *current_route_step(const struct script_machine *machine)
{
    const struct script_soul *soul;

    soul = &machine->soul;
    if (machine->route == NULL || soul->route_script == NULL || soul->route_step < 0 || soul->route_step >= machine->route->step_count) {
        return NULL;
    }
    if (strcmp(machine->route->steps[soul->route_step].script, soul->route_script) != 0) {
        return NULL;
    }
    return &machine->route->steps[soul->route_step];
}

static void mark_route_step(struct script_machine *machine, const char *what, const struct script_route_step *step)
{
    char detail[SCRIPT_ROUTE_NAME_MAX + 32];

    if (machine->outputs->marked == NULL) {
        return;
    }
    snprintf(detail, sizeof(detail), "%d:%s:%s:%d", machine->soul.route_step, script_route_action_name(step->action), step->object[0] != '\0' ? step->object : "-", step->slot);
    machine->outputs->marked(what, detail);
}

static void go_to_route_step(struct script_machine *machine, int step_index)
{
    struct script_soul *soul;

    soul = &machine->soul;
    soul->route_step = step_index;
    soul->route_step_began_at = machine->tick;
    soul->route_ready_at = 0;
    soul->route_action_has_begun = 0;
    soul->route_tricks_when_step_began = soul->tricks_fired + soul->tricks_refused;
    soul->route_presses_when_step_began = soul->presses_taken;
    soul->route_taps_when_step_began = soul->taps_taken;
    soul->route_character_presses_when_step_began = soul->character_presses_taken;
    soul->route_picks_when_step_began = machine->choice.picks;
    soul->route_phone_answers_when_step_began = machine->phone_book.answers;
    soul->route_dead_talks_when_step_began = soul->dead_talks_begun_by_a_reach;
    soul->exchange.route_swaps_when_step_began = soul->exchange.swaps_done;
    soul->route_aimed_node = NO_CORE;
}

static void finish_route_step(struct script_machine *machine, const struct script_route_step *step)
{
    mark_route_step(machine, "route_step_done", step);
    if (step->action == SCRIPT_ROUTE_PHONE_CALL && step->slot != 0 && machine->phone_book.is_traced) {
        mark_route_step(machine, "route_place_in_traced_call", step);
    }
    if (!script_hints_have_passed_step(machine, machine->soul.route_step)) {
        mark_route_step(machine, "hint_behind_route", step);
    }
    if (script_hints_are_ahead_of_step(machine, machine->soul.route_step)) {
        mark_route_step(machine, "hint_ahead_of_route", step);
    }
    machine->soul.route_last_action_tick = machine->tick;
    go_to_route_step(machine, machine->soul.route_step + 1);
}

static int balloon_sending(const struct script_machine *machine, const char *kind, const char *event)
{
    int index;

    for (index = 0; index < SCRIPT_BALLOON_MAX; index++) {
        const struct script_balloon *balloon;

        balloon = &machine->balloons[index];
        if (!balloon->in_use || balloon->is_hidden || balloon->was_tapped || balloon->tap_arg == NULL || strcmp(balloon->tap_arg, event) != 0) {
            continue;
        }
        if (kind == NULL || (balloon->tap_verb != NULL && strcmp(balloon->tap_verb, kind) == 0)) {
            return index;
        }
    }
    return -1;
}

static int balloon_labelled(const struct script_machine *machine, const char *label)
{
    int index;

    for (index = 0; index < SCRIPT_BALLOON_MAX; index++) {
        if (machine->balloons[index].in_use && !machine->balloons[index].is_hidden && !machine->balloons[index].was_tapped && machine->balloons[index].label != NULL && strcmp(machine->balloons[index].label, label) == 0) {
            return index;
        }
    }
    return -1;
}

static int balloon_named(const struct script_machine *machine, const char *name)
{
    char kind[SCRIPT_ROUTE_NAME_MAX];
    const char *separator;

    separator = strchr(name, ':');
    if (separator == NULL || (size_t)(separator - name) >= sizeof(kind)) {
        return balloon_sending(machine, NULL, name);
    }
    memcpy(kind, name, (size_t)(separator - name));
    kind[separator - name] = '\0';
    if (strcmp(kind, BALLOON_NAMED_BY_LABEL) == 0) {
        return balloon_labelled(machine, separator + 1);
    }
    return balloon_sending(machine, kind, separator + 1);
}

static int route_word_without_argument_holds(const struct script_machine *machine, enum script_route_wait_word word)
{
    const struct script_soul *soul;

    soul = &machine->soul;
    switch (word) {
    case SCRIPT_ROUTE_WAIT_PLAYABLE:
        return script_phone_book_takes_input(machine) || (script_soul_world_is_playable(machine) && soul->trick_is_on);
    case SCRIPT_ROUTE_WAIT_FREE:
        return script_phone_book_takes_input(machine) || script_soul_world_is_playable(machine);
    case SCRIPT_ROUTE_WAIT_VIEW:
        return soul->is_on && !soul->view_demo_is_on;
    case SCRIPT_ROUTE_WAIT_NO_TALK:
        return machine->talk.phase == SCRIPT_TALK_CLOSED && !machine->talk_is_open;
    case SCRIPT_ROUTE_WAIT_CAMERA_TUTORIAL:
        return soul->camera_tutorial_is_on;
    case SCRIPT_ROUTE_WAIT_TIMELEAP_ARMED:
        return soul->rewind_select_ticks >= SCRIPT_REWIND_SLIDE_TICKS || soul->time_jump_event.target != NULL;
    case SCRIPT_ROUTE_WAIT_CHOICE:
        return machine->choice.is_open;
    case SCRIPT_ROUTE_WAIT_RETRIED:
        return machine->retries_of_the_scene > 0;
    default:
        return 0;
    }
}

static int first_hop_toward(const struct script_machine *machine, int target_object, int target_slot, int *hop_object, int *hop_slot);

static int soul_can_reach_core(const struct script_machine *machine, int object_index, int slot)
{
    int hop_object;
    int hop_slot;

    if (machine->soul.active_object == NO_CORE || !object_can_be_a_core(&machine->objects[object_index], slot)) {
        return 0;
    }
    if (machine->soul.active_object == object_index && machine->soul.active_slot == slot) {
        return 1;
    }
    return first_hop_toward(machine, object_index, slot, &hop_object, &hop_slot);
}

static int two_objects_and_pixels(const struct script_machine *machine, const char *first_name, const char *second_name_and_pixels, int *first_index, int *second_index, int *pixels)
{
    char second_name[ROUTE_NEAR_NAME_MAX];
    const char *separator;
    size_t length;

    if (second_name_and_pixels == NULL) {
        return 0;
    }
    separator = strchr(second_name_and_pixels, ROUTE_NEAR_PIXELS_SEPARATOR);
    if (separator == NULL) {
        return 0;
    }
    length = (size_t)(separator - second_name_and_pixels);
    if (length >= sizeof(second_name)) {
        return 0;
    }
    memcpy(second_name, second_name_and_pixels, length);
    second_name[length] = '\0';
    *first_index = script_machine_index_of_object(machine, first_name);
    *second_index = script_machine_index_of_object(machine, second_name);
    *pixels = atoi(separator + 1);
    return *first_index != SCRIPT_NO_OBJECT && *second_index != SCRIPT_NO_OBJECT && machine->objects[*first_index].actor.exists && machine->objects[*second_index].actor.exists;
}

static int actors_are_near_along_x(const struct script_machine *machine, const char *first_name, const char *second_name_and_pixels)
{
    const struct script_actor *first;
    const struct script_actor *second;
    int first_index;
    int second_index;
    int pixels;
    int difference;

    if (!two_objects_and_pixels(machine, first_name, second_name_and_pixels, &first_index, &second_index, &pixels)) {
        return 0;
    }
    first = &machine->objects[first_index].actor;
    second = &machine->objects[second_index].actor;
    difference = (second->x + second->points[0][0]) - (first->x + first->points[0][0]);
    if (difference < 0) {
        difference = -difference;
    }
    return difference <= pixels;
}

static int first_cores_are_within(const struct script_machine *machine, const char *first_name, const char *second_name_and_pixels)
{
    int first_index;
    int second_index;
    int pixels;
    float first_x;
    float first_y;
    float second_x;
    float second_y;

    if (!two_objects_and_pixels(machine, first_name, second_name_and_pixels, &first_index, &second_index, &pixels)) {
        return 0;
    }
    core_position(machine, first_index, 0, &first_x, &first_y);
    core_position(machine, second_index, 0, &second_x, &second_y);
    return (second_x - first_x) * (second_x - first_x) + (second_y - first_y) * (second_y - first_y) <= (float)pixels * (float)pixels;
}

static int route_token_holds(const struct script_machine *machine, const struct script_route_wait_token *token)
{
    const struct script_soul *soul;
    const char *first;
    const char *second;
    int object_index;

    soul = &machine->soul;
    first = token->first;
    second = token->second;
    if (first == NULL) {
        return route_word_without_argument_holds(machine, token->word);
    }
    switch (token->word) {
    case SCRIPT_ROUTE_WAIT_ACT:
        object_index = script_machine_index_of_object(machine, first);
        return object_index != SCRIPT_NO_OBJECT && second != NULL && machine->objects[object_index].current_act != NULL && strcmp(machine->objects[object_index].current_act, second) == 0;
    case SCRIPT_ROUTE_WAIT_TUTORIAL:
        if (strcmp(first, "touch") == 0) {
            return soul->tutorial_mode == TUTORIAL_TOUCH_CHECK && !soul->tutorial_click_was_sent;
        }
        if (strcmp(first, "touched") == 0) {
            return soul->tutorial_mode == TUTORIAL_TOUCH_CHECK && soul->tutorial_click_was_sent;
        }
        return strcmp(first, "move") == 0 && soul->tutorial_mode == TUTORIAL_MOVE;
    case SCRIPT_ROUTE_WAIT_FLAG:
        return script_flags_read(&machine->flags, (unsigned int)strtoul(first, NULL, 16));
    case SCRIPT_ROUTE_WAIT_NOFLAG:
        return !script_flags_read(&machine->flags, (unsigned int)strtoul(first, NULL, 16));
    case SCRIPT_ROUTE_WAIT_CORE:
        if (soul->is_on && soul->reached_object != NO_CORE && strcmp(machine->objects[soul->reached_object].name, first) == 0 && (second == NULL || soul->reached_slot == atoi(second))) {
            return 1;
        }
        return machine->active_core_name != NULL && strcmp(machine->active_core_name, first) == 0 && (second == NULL || soul->active_slot == atoi(second));
    case SCRIPT_ROUTE_WAIT_USABLE:
        object_index = script_machine_index_of_object(machine, first);
        return object_index != SCRIPT_NO_OBJECT && object_can_be_a_core(&machine->objects[object_index], second != NULL ? atoi(second) : 0);
    case SCRIPT_ROUTE_WAIT_BALLOON:
        if (second != NULL && strcmp(first, BALLOON_NAMED_BY_LABEL) == 0) {
            return balloon_labelled(machine, second) >= 0;
        }
        return (second != NULL ? balloon_sending(machine, first, second) : balloon_sending(machine, NULL, first)) >= 0;
    case SCRIPT_ROUTE_WAIT_TICKS:
        return machine->tick - soul->route_last_action_tick >= (unsigned int)atoi(first);
    case SCRIPT_ROUTE_WAIT_RETRIED:
        return machine->retries_of_the_scene >= atoi(first);
    case SCRIPT_ROUTE_WAIT_BEGAN:
        object_index = script_machine_index_of_object(machine, first);
        return object_index != SCRIPT_NO_OBJECT && second != NULL && machine->objects[object_index].current_act != NULL && strcmp(machine->objects[object_index].current_act, second) == 0 && machine->tick - machine->objects[object_index].act_began_tick <= ROUTE_ACT_JUST_BEGAN_TICKS;
    case SCRIPT_ROUTE_WAIT_NEAR:
        return actors_are_near_along_x(machine, first, second);
    case SCRIPT_ROUTE_WAIT_CORES:
        return first_cores_are_within(machine, first, second);
    case SCRIPT_ROUTE_WAIT_FRAME:
        object_index = script_machine_index_of_object(machine, first);
        return object_index != SCRIPT_NO_OBJECT && second != NULL && machine->objects[object_index].actor.exists && machine->objects[object_index].actor.frame_number == atoi(second);
    case SCRIPT_ROUTE_WAIT_REACH:
        object_index = script_machine_index_of_object(machine, first);
        return object_index != SCRIPT_NO_OBJECT && soul_can_reach_core(machine, object_index, second != NULL ? atoi(second) : 0);
    default:
        return route_word_without_argument_holds(machine, token->word);
    }
}

static int route_wait_holds(const struct script_machine *machine, const char *wait)
{
    struct script_route_wait_token token;

    while (wait != NULL && *wait != '\0') {
        wait = script_route_read_wait_token(wait, &token);
        if (!route_token_holds(machine, &token)) {
            return 0;
        }
    }
    return 1;
}

int script_soul_route_wait_holds(const struct script_machine *machine, const char *wait)
{
    return route_wait_holds(machine, wait);
}

static float core_distance(const struct script_machine *machine, int first_object, int first_slot, int second_object, int second_slot)
{
    float first_x;
    float first_y;
    float second_x;
    float second_y;

    core_position(machine, first_object, first_slot, &first_x, &first_y);
    core_position(machine, second_object, second_slot, &second_x, &second_y);
    return sqrtf((second_x - first_x) * (second_x - first_x) + (second_y - first_y) * (second_y - first_y));
}

static int linking_that_core_would_swap(const struct script_machine *machine, int from_object, int object_index)
{
    int shape;

    if (machine->soul.active_ghost != SCRIPT_GHOST_MISSILE) {
        return 0;
    }
    shape = machine->objects[from_object].actor.shape;
    return shape != 0 && machine->objects[object_index].actor.shape == shape;
}

#define PUSH_TICKS_MOST 90
#define PUSH_TIP_ON_THE_AIM_DS_PIXELS 0.5f

#define TIP_CANDIDATE_SLACK 1.0f

static int first_core_a_push_picks(const struct script_machine *machine, int from_node, float aim_x, float aim_y)
{
    struct tip_candidate candidates[SCRIPT_OBJECT_MAX * SCRIPT_CORE_SLOT_COUNT];
    int count;
    struct soul_chain chain;
    float root_x;
    float root_y;
    int tick;

    core_position(machine, from_node / SCRIPT_CORE_SLOT_COUNT, from_node % SCRIPT_CORE_SLOT_COUNT, &root_x, &root_y);
    count = tip_candidates_near(machine, from_node / SCRIPT_CORE_SLOT_COUNT, from_node % SCRIPT_CORE_SLOT_COUNT, root_x, root_y, script_soul_reach(machine) + SOUL_TIP_PICKUP_FAR + TIP_CANDIDATE_SLACK, candidates);
    if (count == 0) {
        return NO_CORE;
    }
    memset(&chain, 0, sizeof(chain));
    soul_chain_rest_at(&chain, root_x, root_y);
    for (tick = 0; tick < PUSH_TICKS_MOST; tick++) {
        float along_x;
        float along_y;
        float length;
        int found_object;
        int found_slot;

        along_x = aim_x - chain.x[SOUL_CHAIN_TIP];
        along_y = aim_y - chain.y[SOUL_CHAIN_TIP];
        length = sqrtf(along_x * along_x + along_y * along_y);
        if (length >= PUSH_TIP_ON_THE_AIM_DS_PIXELS) {
            float held_x;
            float held_y;

            held_x = stick_aim_axis_speed(along_x / length * STICK_AXIS_FOR_FULL_SPEED);
            held_y = stick_aim_axis_speed(along_y / length * STICK_AXIS_FOR_FULL_SPEED);
            soul_chain_aim(&chain, chain.x[SOUL_CHAIN_TIP] + held_x * SOUL_TIP_DS_PIXELS_PER_TICK, chain.y[SOUL_CHAIN_TIP] + held_y * SOUL_TIP_DS_PIXELS_PER_TICK, script_soul_reach(machine));
        } else if (chain.state == SOUL_CHAIN_RESTING || soul_chain_tip_is_at_head(&chain)) {
            return NO_CORE;
        }
        soul_chain_step(&chain);
        if (chain.state != SOUL_CHAIN_AIMING) {
            continue;
        }
        found_slot = 0;
        found_object = candidate_picked_by_a_tip(candidates, count, root_x, root_y, chain.x[SOUL_CHAIN_TIP], chain.y[SOUL_CHAIN_TIP], &found_slot);
        if (found_object != NO_CORE) {
            return found_object * SCRIPT_CORE_SLOT_COUNT + found_slot;
        }
    }
    return NO_CORE;
}

#define PUSH_AIM_RINGS 2
#define PUSH_AIM_ANGLES 8

static int a_push_lands_on(const struct script_machine *machine, int from_node, int to_node, float *aim_x, float *aim_y)
{
    static const float ring_radius[PUSH_AIM_RINGS] = { 8.0f, 12.0f };
    float core_x;
    float core_y;
    int ring;
    int angle;

    core_position(machine, to_node / SCRIPT_CORE_SLOT_COUNT, to_node % SCRIPT_CORE_SLOT_COUNT, &core_x, &core_y);
    *aim_x = core_x;
    *aim_y = core_y;
    if (first_core_a_push_picks(machine, from_node, core_x, core_y) == to_node) {
        return 1;
    }
    for (ring = 0; ring < PUSH_AIM_RINGS; ring++) {
        for (angle = 0; angle < PUSH_AIM_ANGLES; angle++) {
            float turn;

            turn = 6.2831853f * (float)angle / (float)PUSH_AIM_ANGLES;
            *aim_x = core_x + ring_radius[ring] * cosf(turn);
            *aim_y = core_y + ring_radius[ring] * sinf(turn);
            if (first_core_a_push_picks(machine, from_node, *aim_x, *aim_y) == to_node) {
                return 1;
            }
        }
    }
    return 0;
}

static int core_links_to(const struct script_machine *machine, int from, int node, int target_object)
{
    float aim_x;
    float aim_y;

    if (!object_can_be_a_core(&machine->objects[node / SCRIPT_CORE_SLOT_COUNT], node % SCRIPT_CORE_SLOT_COUNT)) {
        return 0;
    }
    if (node / SCRIPT_CORE_SLOT_COUNT != target_object && (linking_that_core_would_swap(machine, from / SCRIPT_CORE_SLOT_COUNT, node / SCRIPT_CORE_SLOT_COUNT) || core_answers_a_reach(machine, node / SCRIPT_CORE_SLOT_COUNT))) {
        return 0;
    }
    return core_distance(machine, from / SCRIPT_CORE_SLOT_COUNT, from % SCRIPT_CORE_SLOT_COUNT, node / SCRIPT_CORE_SLOT_COUNT, node % SCRIPT_CORE_SLOT_COUNT) <= script_soul_reach(machine) + SOUL_TIP_PICKUP_NEAR && a_push_lands_on(machine, from, node, &aim_x, &aim_y);
}

static int search_first_hop_toward(const struct script_machine *machine, int target_object, int target_slot, int *hop_object, int *hop_slot)
{
    int came_from[SCRIPT_OBJECT_MAX * SCRIPT_CORE_SLOT_COUNT];
    int queue[SCRIPT_OBJECT_MAX * SCRIPT_CORE_SLOT_COUNT];
    int node_count;
    int start;
    int target;
    int head;
    int tail;
    int node;

    node_count = machine->object_count * SCRIPT_CORE_SLOT_COUNT;
    start = machine->soul.active_object * SCRIPT_CORE_SLOT_COUNT + machine->soul.active_slot;
    target = target_object * SCRIPT_CORE_SLOT_COUNT + target_slot;
    for (node = 0; node < node_count; node++) {
        came_from[node] = NO_CORE;
    }
    came_from[start] = start;
    head = 0;
    tail = 0;
    queue[tail++] = start;
    while (head < tail && came_from[target] == NO_CORE) {
        int from;

        from = queue[head++];
        if (core_links_to(machine, from, target, target_object)) {
            came_from[target] = from;
            break;
        }
        for (node = 0; node < node_count; node++) {
            if (node == target || came_from[node] != NO_CORE) {
                continue;
            }
            if (core_links_to(machine, from, node, target_object)) {
                came_from[node] = from;
                queue[tail++] = node;
            }
        }
    }
    if (came_from[target] == NO_CORE) {
        return 0;
    }
    node = target;
    while (came_from[node] != start) {
        node = came_from[node];
    }
    *hop_object = node / SCRIPT_CORE_SLOT_COUNT;
    *hop_slot = node % SCRIPT_CORE_SLOT_COUNT;
    return 1;
}

#define LAYOUT_HASH_START 2166136261u
#define LAYOUT_HASH_PRIME 16777619u

#define ROUTE_HOP_MEMORY_MAX 8

struct route_hop_memory {
    int is_kept;
    unsigned int layout;
    int start;
    int target;
    int found;
    int hop;
    int aim_is_kept;
    int aim_found;
    float aim_x;
    float aim_y;
};

static struct route_hop_memory hop_memories[ROUTE_HOP_MEMORY_MAX];
static int next_hop_memory;
static unsigned int route_searches;

static unsigned int mix_word(unsigned int hash, unsigned int word)
{
    return (hash ^ word) * LAYOUT_HASH_PRIME;
}

static unsigned int float_bits(float value)
{
    unsigned int bits;

    memcpy(&bits, &value, sizeof(bits));
    return bits;
}

static unsigned int core_layout(const struct script_machine *machine)
{
    unsigned int hash;
    int object_index;
    int slot;

    hash = mix_word(LAYOUT_HASH_START, (unsigned int)machine->object_count);
    hash = mix_word(hash, (unsigned int)machine->soul.active_ghost);
    hash = mix_word(hash, float_bits(script_soul_reach(machine)));
    for (object_index = 0; object_index < machine->object_count; object_index++) {
        hash = mix_word(hash, (unsigned int)machine->objects[object_index].actor.shape);
        for (slot = 0; slot < SCRIPT_CORE_SLOT_COUNT; slot++) {
            float x;
            float y;

            if (!object_can_be_a_core(&machine->objects[object_index], slot)) {
                hash = mix_word(hash, 0u);
                continue;
            }
            core_position(machine, object_index, slot, &x, &y);
            hash = mix_word(hash, 1u);
            hash = mix_word(hash, float_bits(x));
            hash = mix_word(hash, float_bits(y));
        }
    }
    return hash;
}

static struct route_hop_memory *hop_memory_of(const struct script_machine *machine, int target_object, int target_slot)
{
    struct route_hop_memory *memory;
    unsigned int layout;
    int start;
    int target;
    int hop_object;
    int hop_slot;
    int index;

    layout = core_layout(machine);
    start = machine->soul.active_object * SCRIPT_CORE_SLOT_COUNT + machine->soul.active_slot;
    target = target_object * SCRIPT_CORE_SLOT_COUNT + target_slot;
    for (index = 0; index < ROUTE_HOP_MEMORY_MAX; index++) {
        memory = &hop_memories[index];
        if (memory->is_kept && memory->layout == layout && memory->start == start && memory->target == target) {
            return memory;
        }
    }
    memory = &hop_memories[next_hop_memory];
    next_hop_memory = (next_hop_memory + 1) % ROUTE_HOP_MEMORY_MAX;
    memory->is_kept = 1;
    memory->layout = layout;
    memory->start = start;
    memory->target = target;
    memory->aim_is_kept = 0;
    memory->found = search_first_hop_toward(machine, target_object, target_slot, &hop_object, &hop_slot);
    memory->hop = memory->found ? hop_object * SCRIPT_CORE_SLOT_COUNT + hop_slot : NO_CORE;
    route_searches = route_searches + 1u;
    return memory;
}

static int first_hop_toward(const struct script_machine *machine, int target_object, int target_slot, int *hop_object, int *hop_slot)
{
    const struct route_hop_memory *memory;

    memory = hop_memory_of(machine, target_object, target_slot);
    if (!memory->found) {
        return 0;
    }
    *hop_object = memory->hop / SCRIPT_CORE_SLOT_COUNT;
    *hop_slot = memory->hop % SCRIPT_CORE_SLOT_COUNT;
    return 1;
}

static int aim_at_the_first_hop(const struct script_machine *machine, int target_object, int target_slot, float *aim_x, float *aim_y)
{
    struct route_hop_memory *memory;

    memory = hop_memory_of(machine, target_object, target_slot);
    if (!memory->found) {
        return 0;
    }
    if (!memory->aim_is_kept) {
        memory->aim_found = a_push_lands_on(machine, memory->start, memory->hop, &memory->aim_x, &memory->aim_y);
        memory->aim_is_kept = 1;
    }
    *aim_x = memory->aim_x;
    *aim_y = memory->aim_y;
    return memory->aim_found;
}

unsigned int script_soul_tip_tests(void)
{
    return tip_tests;
}

unsigned int script_soul_route_searches(void)
{
    return route_searches;
}

static void mark_route_aim(struct script_machine *machine, int object_index, int slot)
{
    char detail[SCRIPT_ROUTE_NAME_MAX + 48];

    if (machine->outputs->marked == NULL) {
        return;
    }
    snprintf(detail, sizeof(detail), "%s:%d from=%s away=%.0f", machine->objects[object_index].name, slot, machine->objects[machine->soul.active_object].name, core_distance(machine, machine->soul.active_object, machine->soul.active_slot, object_index, slot));
    machine->outputs->marked("route_aim", detail);
}

static int route_move_is_done(struct script_machine *machine, const struct script_route_step *step)
{
    struct script_soul *soul;
    int object_index;
    int hop_object;
    int hop_slot;

    soul = &machine->soul;
    object_index = script_machine_index_of_object(machine, step->object);
    if (object_index == SCRIPT_NO_OBJECT) {
        return 0;
    }
    if (soul->active_object == object_index && soul->active_slot == step->slot && soul->drag_ticks_left == 0) {
        return 1;
    }
    if (soul->is_on && soul->reached_object == object_index && soul->reached_slot == step->slot) {
        return 1;
    }
    if (!soul->is_on || soul->active_object == NO_CORE || !object_can_be_a_core(&machine->objects[object_index], step->slot)) {
        return 0;
    }
    if (script_soul_route_hop(machine, object_index, step->slot, &hop_object, &hop_slot) && soul->route_aimed_node != hop_object * SCRIPT_CORE_SLOT_COUNT + hop_slot) {
        soul->route_aimed_node = hop_object * SCRIPT_CORE_SLOT_COUNT + hop_slot;
        mark_route_aim(machine, hop_object, hop_slot);
    }
    return 0;
}

static void mark_no_player_input(struct script_machine *machine, const struct script_route_step *step)
{
    mark_route_step(machine, "route_no_player_input", step);
}

int script_soul_route_dead_talk_core(const struct script_machine *machine, const struct script_route_step *step)
{
    int named;
    int index;

    named = step->object[0] != '\0' ? script_machine_index_of_object(machine, step->object) : SCRIPT_NO_OBJECT;
    if (named != SCRIPT_NO_OBJECT && core_answers_a_reach(machine, named) && object_can_be_a_core(&machine->objects[named], 0)) {
        return named;
    }
    if (!the_scene_holds_a_core_talk(machine)) {
        return NO_CORE;
    }
    for (index = 0; index < machine->object_count; index++) {
        if (object_holds_the_other_ghost(machine, index) && object_can_be_a_core(&machine->objects[index], 0)) {
            return index;
        }
    }
    return NO_CORE;
}

static int the_step_names_a_corpse_the_soul_is_on(const struct script_machine *machine, const struct script_route_step *step)
{
    int named;

    named = step->object[0] != '\0' ? script_machine_index_of_object(machine, step->object) : SCRIPT_NO_OBJECT;
    return named != SCRIPT_NO_OBJECT && (named == machine->soul.active_object || named == machine->soul.corpse_object) && core_leaps_when_reached(machine, named);
}

static int the_route_is_still_reaching_for_the_dead_talk(struct script_machine *machine, const struct script_route_step *step)
{
    const struct script_soul *soul;
    int target;
    int hop_object;
    int hop_slot;

    soul = &machine->soul;
    target = script_soul_route_dead_talk_core(machine, step);
    if (target == NO_CORE || machine->tick - soul->route_step_began_at >= ROUTE_TICKS_TO_REACH_A_DEAD_TALK) {
        return 0;
    }
    if (!soul->is_on || soul->drag_is_a_reach) {
        return 1;
    }
    return soul->active_object != NO_CORE && soul->active_object != target && script_soul_route_hop(machine, target, 0, &hop_object, &hop_slot);
}

static int a_reach_began_the_dead_talk(const struct script_machine *machine)
{
    return machine->soul.dead_talks_begun_by_a_reach != machine->soul.route_dead_talks_when_step_began;
}

//* the pad presses Rewind as soon as it may, and the clock then holds the room, so the step can't wait out its dwell
static int the_rewind_press_answers_the_step(const struct script_machine *machine, const struct script_route_step *step)
{
    return step->action == SCRIPT_ROUTE_TOUCH && machine->soul.rewind_press_ticks > 0;
}

static int route_step_is_done(struct script_machine *machine, const struct script_route_step *step)
{
    int camera_push_x;
    int camera_push_y;
    struct script_soul *soul;

    soul = &machine->soul;
    switch (step->action) {
    case SCRIPT_ROUTE_MOVE:
        return route_move_is_done(machine, step);
    case SCRIPT_ROUTE_TRICK:
        return soul->tricks_fired + soul->tricks_refused != soul->route_tricks_when_step_began;
    case SCRIPT_ROUTE_TOUCH:
        return soul->presses_taken != soul->route_presses_when_step_began || the_rewind_press_answers_the_step(machine, step);
    case SCRIPT_ROUTE_GHOST_ON:
        return soul->is_on;
    case SCRIPT_ROUTE_GHOST_OFF:
        return !soul->is_on;
    case SCRIPT_ROUTE_TAP_BALLOON:
        return soul->taps_taken != soul->route_taps_when_step_began;
    case SCRIPT_ROUTE_CAMERA:
        return !soul->camera_tutorial_is_on && !script_soul_route_camera_push(machine, &camera_push_x, &camera_push_y);
    case SCRIPT_ROUTE_PHONE_CALL:
    case SCRIPT_ROUTE_PHONE_STAY:
        return machine->phone_book.answers != soul->route_phone_answers_when_step_began;
    case SCRIPT_ROUTE_DEAD_TALK:
        if (a_reach_began_the_dead_talk(machine)) {
            return 1;
        }
        if (the_route_is_still_reaching_for_the_dead_talk(machine, step)) {
            return 0;
        }
        if (the_step_names_a_corpse_the_soul_is_on(machine, step)) {
            script_hints_player_did(machine, SCRIPT_ROUTE_DEAD_TALK, step->object);
            return 1;
        }
        mark_no_player_input(machine, step);
        start_dead_talk(machine, step->object[0] != '\0' ? script_machine_index_of_object(machine, step->object) : NO_CORE, 1);
        return 1;
    case SCRIPT_ROUTE_CHOOSE:
        return machine->choice.picks != soul->route_picks_when_step_began;
    case SCRIPT_ROUTE_CHARACTER:
        return soul->character_presses_taken != soul->route_character_presses_when_step_began;
    case SCRIPT_ROUTE_SWAP:
        return soul->exchange.swaps_done != soul->exchange.route_swaps_when_step_began;
    default:
        return 1;
    }
}

static void mark_hop_distances(struct script_machine *machine, int target_object, int target_slot)
{
    char detail[SCRIPT_ROUTE_NAME_MAX * 2 + 48];
    float nearest;
    int nearest_object;
    int object_index;

    if (machine->outputs->marked == NULL || machine->soul.active_object == NO_CORE) {
        return;
    }
    nearest = 0.0f;
    nearest_object = NO_CORE;
    for (object_index = 0; object_index < machine->object_count; object_index++) {
        float distance;

        if (object_index == target_object || object_index == machine->soul.active_object || !object_can_be_a_core(&machine->objects[object_index], 0)) {
            continue;
        }
        distance = core_distance(machine, object_index, 0, target_object, target_slot);
        if (nearest_object == NO_CORE || distance < nearest) {
            nearest = distance;
            nearest_object = object_index;
        }
    }
    snprintf(detail, sizeof(detail), "from=%s away=%.0f nearest_other=%s at=%.0f", machine->objects[machine->soul.active_object].name, core_distance(machine, machine->soul.active_object, machine->soul.active_slot, target_object, target_slot), nearest_object != NO_CORE ? machine->objects[nearest_object].name : "-", nearest);
    machine->outputs->marked("route_hop_distances", detail);
}

static void give_up_on_route_step(struct script_machine *machine, const struct script_route_step *step)
{
    struct script_soul *soul;
    int object_index;

    soul = &machine->soul;
    mark_route_step(machine, "route_step_failed", step);
    if (step->action == SCRIPT_ROUTE_MOVE && soul->is_on) {
        object_index = script_machine_index_of_object(machine, step->object);
        if (object_index != SCRIPT_NO_OBJECT && object_can_be_a_core(&machine->objects[object_index], step->slot)) {
            mark_route_step(machine, "route_hop_beyond_reach", step);
            mark_hop_distances(machine, object_index, step->slot);
        }
    }
    finish_route_step(machine, step);
}

static int the_game_waits_for_this_answer(const struct script_machine *machine, const struct script_route_step *step)
{
    if (step->action == SCRIPT_ROUTE_PHONE_CALL || step->action == SCRIPT_ROUTE_PHONE_STAY) {
        return machine->phone_book_is_open;
    }
    return 1;
}

static int wait_reacts_to_an_act_beginning(const char *wait)
{
    struct script_route_wait_token token;
    const char *rest;

    rest = wait;
    while (rest != NULL) {
        rest = script_route_read_wait_token(rest, &token);
        if (token.word == SCRIPT_ROUTE_WAIT_BEGAN) {
            return 1;
        }
    }
    return 0;
}

static void run_route(struct script_machine *machine)
{
    struct script_soul *soul;
    const struct script_route_step *step;

    soul = &machine->soul;
    step = current_route_step(machine);
    if (step == NULL || soul->view_change_ticks_left > 0) {
        return;
    }
    if (!soul->route_action_has_begun) {
        if (soul->drag_ticks_left > 0 || (soul->action_is_due_in > 0 && !script_phone_book_takes_input(machine))) {
            return;
        }
        if ((step->action == SCRIPT_ROUTE_DEAD_TALK && a_reach_began_the_dead_talk(machine)) || the_rewind_press_answers_the_step(machine, step)) {
            soul->route_ready_at = machine->tick;
        } else if (!route_wait_holds(machine, step->wait) || !the_game_waits_for_this_answer(machine, step)) {
            soul->route_ready_at = 0;
            if (machine->tick - soul->route_step_began_at > ROUTE_WAIT_MOST_TICKS) {
                give_up_on_route_step(machine, step);
            }
            return;
        }
        if (soul->route_ready_at == 0) {
            soul->route_ready_at = machine->tick + (unsigned int)step->dwell_ticks;
            if (wait_reacts_to_an_act_beginning(step->wait)) {
                soul->route_ready_at = soul->route_step_began_at + (unsigned int)step->dwell_ticks;
                if (soul->route_ready_at < machine->tick) {
                    soul->route_ready_at = machine->tick;
                }
            }
            mark_route_step(machine, "route_step_ready", step);
        }
        if (machine->tick < soul->route_ready_at) {
            return;
        }
        soul->route_action_has_begun = 1;
        soul->route_step_began_at = machine->tick;
        soul->route_acted_step = soul->route_step;
        if (soul->route_step > machine->route_furthest_acted_step) {
            machine->route_furthest_acted_step = soul->route_step;
        }
        soul->route_action_began_at = machine->tick;
        soul->route_talk_ticks = 0;
        mark_route_step(machine, "route_step_began", step);
        if ((step->action == SCRIPT_ROUTE_TRICK || step->action == SCRIPT_ROUTE_SWAP || step->action == SCRIPT_ROUTE_DEAD_TALK) && !script_hints_have_passed_step(machine, soul->route_step) && !script_hints_can_point_at_step(machine, soul->route_step)) {
            mark_route_step(machine, "hint_has_no_target", step);
        }
    }
    if (route_step_is_done(machine, step)) {
        finish_route_step(machine, step);
    } else if (machine->talk.phase != SCRIPT_TALK_CLOSED) {
        soul->route_talk_ticks = soul->route_talk_ticks + 1;
    } else if (machine->tick - soul->route_step_began_at - soul->route_talk_ticks > ROUTE_ACTION_MOST_TICKS) {
        give_up_on_route_step(machine, step);
    }
}

static int first_step_not_yet_played(const struct script_machine *machine, const char *script)
{
    const struct script_route *route;
    int floor;
    int index;

    route = machine->route;
    if (route == NULL || route->step_count == 0) {
        return -1;
    }
    floor = machine->route_furthest_acted_step;
    if (floor < 0) {
        return script_route_first_step_of_script(route, script);
    }
    if (floor >= route->step_count) {
        floor = route->step_count - 1;
    }
    if (strcmp(route->steps[floor].script, script) == 0) {
        if (floor + 1 < route->step_count && strcmp(route->steps[floor + 1].script, script) == 0) {
            return floor + 1;
        }
        if (machine->outputs->marked != NULL) {
            machine->outputs->marked("route_block_already_played", script);
        }
        return -1;
    }
    while (floor > 0 && strcmp(route->steps[floor - 1].script, route->steps[floor].script) == 0) {
        floor = floor - 1;
    }
    for (index = floor; index < route->step_count; index++) {
        if (strcmp(route->steps[index].script, script) == 0) {
            return index;
        }
    }
    if (script_route_first_step_of_script(route, script) >= 0 && machine->outputs->marked != NULL) {
        machine->outputs->marked("route_block_already_played", script);
    }
    return -1;
}

void script_soul_script_began(struct script_machine *machine, const char *script)
{
    struct script_soul *soul;
    const struct script_route_step *unfinished;

    soul = &machine->soul;
    unfinished = current_route_step(machine);
    if (unfinished != NULL) {
        mark_route_step(machine, "route_step_failed", unfinished);
    }
    soul->route_script = script;
    if (!machine->scene_is_being_retried) {
        machine->retries_of_the_scene = 0;
    }
    script_hints_script_began(machine, script, machine->scene_is_being_retried);
    machine->scene_is_being_retried = 0;
    if (strcmp(machine->scene_kept_for_the_retry, script) != 0) {
        forget_the_core_kept_for_the_retry(machine);
    }
    if (machine->route != NULL && machine->route_step_after_retry >= 0 && machine->route_step_after_retry < machine->route->step_count && strcmp(machine->route->steps[machine->route_step_after_retry].script, script) == 0) {
        go_to_route_step(machine, machine->route_step_after_retry);
    } else {
        go_to_route_step(machine, first_step_not_yet_played(machine, script));
    }
    machine->route_step_after_retry = -1;
    soul->route_last_action_tick = machine->tick;
}

void script_soul_act_began(struct script_machine *machine, const char *object_name, const char *act_name)
{
    const struct script_soul *soul;
    const struct script_route_step *step;
    char act_prefix[SCRIPT_ROUTE_NAME_MAX];
    char act_token[SCRIPT_ROUTE_WAIT_MAX];
    int index;

    soul = &machine->soul;
    script_hints_act_began(machine, object_name, act_name);
    step = current_route_step(machine);
    if (step == NULL || soul->route_action_has_begun) {
        return;
    }
    snprintf(act_prefix, sizeof(act_prefix), "act:%s:", object_name);
    if (strstr(step->wait, act_prefix) == NULL) {
        return;
    }
    snprintf(act_token, sizeof(act_token), "%s%s", act_prefix, act_name);
    if (script_route_wait_has_token(step->wait, act_token)) {
        return;
    }
    for (index = soul->route_step + 1; index < machine->route->step_count; index++) {
        const struct script_route_step *later;

        later = &machine->route->steps[index];
        if (strcmp(later->script, soul->route_script) != 0) {
            return;
        }
        if (script_route_wait_has_token(later->wait, act_token)) {
            mark_route_step(machine, "route_step_failed", step);
            go_to_route_step(machine, index);
            return;
        }
    }
}

void script_soul_step_before_tasks(struct script_machine *machine)
{
    struct script_soul *soul;

    soul = &machine->soul;
    if (soul->start_message_at == (long long)machine->tick) {
        soul->start_message_at = -1;
        script_machine_send(machine, "*", "SYSTEM", "SV_START");
    }
    if (soul->final_message_at == (long long)machine->tick) {
        soul->final_message_at = -1;
        script_machine_send(machine, "*", "SYSTEM", "SV_FINAL");
        if (!soul->is_leaving_view) {
            script_machine_send(machine, "*", "SYSTEM", "SV_END");
        }
    }
    give_control_back_when_no_script_will(machine);
    finish_leaving_view_when_due(machine);
    fire_the_trick_kept_for_the_leave(machine);
    if (machine->route_is_driving) {
        run_route(machine);
    }
    if (script_hints_hold_the_soul(machine) || script_balloons_one_is_closing_after_a_tap(machine)) {
        machine->press_is_pending = 0;
        soul->ghost_is_pending = 0;
        soul->character_button_is_pending = 0;
        soul->tap_group_is_pending = 0;
        soul->rollback_is_pending = 0;
    }
    if (soul->rollback_is_pending) {
        soul->rollback_is_pending = 0;
        if (take_rollback(machine)) {
            return;
        }
    }
    if (machine->press_is_pending) {
        machine->press_is_pending = 0;
        take_press(machine);
    }
    if (soul->ghost_is_pending) {
        soul->ghost_is_pending = 0;
        take_ghost_button(machine);
    }
    if (soul->character_button_is_pending) {
        soul->character_button_is_pending = 0;
        take_character_button(machine);
    }
    if (soul->tap_group_is_pending != 0) {
        if (!machine->pause_bit && script_balloons_are_live(machine) && !script_hints_take_tap(machine, soul->tap_group_is_pending)) {
            soul->taps_taken = soul->taps_taken + script_balloons_tap(machine, soul->tap_group_is_pending);
        }
        soul->tap_group_is_pending = 0;
    }
    script_choice_take_cancel(machine);
    if (machine->choice.is_open) {
        script_choice_move_cursor(machine, soul->direction_y);
    }
    soul->direction_x = 0;
    soul->direction_y = 0;
    //* native func_0205f7c0 picks the outlined object before it moves the line, so the outline lasts through the tick of a connection
    soul->outlined_object = object_the_line_would_pick(machine);
    script_exchange_step(machine);
    move_soul_tip(machine);
    send_tutorial_input(machine);
    move_free_camera(machine);
    pan_the_ghost_view(machine);
    follow_core_with_camera(machine);
    soul->free_camera_moved_this_tick = 0;
    age_the_player_mark(machine);
    step_the_rewind_select(machine);
    step_the_time_leap(machine);
    step_the_game_over(machine);
    finish_drag_when_due(machine);
    report_soul_view(machine);
    report_possession_effects(machine);
    send_trick_action_when_due(machine);
    run_countdown(machine);
    announce_the_fate_level(machine);
    put_the_side_hourglass_away_outside_a_rescue(machine);
    note_a_fate_section_set_for_a_call(machine);
    script_pills_step(machine);
    script_hints_step(machine);
    report_hud(machine);
    script_hints_report(machine);
    send_timed_native_event(machine, &soul->phone_event);
    send_timed_native_event(machine, &soul->time_jump_event);
    send_timed_native_event(machine, &soul->cancel_event);
    step_the_white_wipe(machine);
}

int script_soul_wants_a_tap(const struct script_machine *machine)
{
    if (machine->talk.phase != SCRIPT_TALK_CLOSED && script_talk_wants_a_press(machine)) {
        return 1;
    }
    return script_narration_wants_a_press(&machine->narration);
}

void script_soul_set_touch(struct script_machine *machine, int is_down, float x, float y)
{
    machine->soul.touch_is_down = is_down;
    machine->soul.touch_x = x;
    machine->soul.touch_y = y;
}

void script_soul_note_ghost(struct script_machine *machine)
{
    machine->soul.ghost_is_pending = 1;
}

void script_soul_note_question_answer(struct script_machine *machine, int is_yes)
{
    machine->soul.question_answer_is_pending = is_yes ? SCRIPT_QUESTION_ANSWER_YES : SCRIPT_QUESTION_ANSWER_NO;
}

void script_soul_note_pill(struct script_machine *machine, enum script_pill_id id)
{
    if (id == SCRIPT_PILL_NOTEBOOK && (script_pills_is_up(machine, id) || (script_pills_any_on_screen(machine) && script_pills_pause_is_offered(machine)))) {
        if (script_pills_is_up(machine, id)) {
            script_pills_press(machine, id, 0);
        }
        machine->record_is_wanted = 1;
        return;
    }
    if (id == SCRIPT_PILL_HOURGLASS) {
        machine->soul.rollback_is_pending = 1;
    }
}

void script_soul_note_tap(struct script_machine *machine, int tap_group)
{
    machine->soul.tap_group_is_pending = tap_group;
}

void script_soul_note_character_button(struct script_machine *machine)
{
    machine->soul.character_button_is_pending = 1;
}

void script_soul_make_ghost_active(struct script_machine *machine, int ghost)
{
    struct script_soul *soul;

    soul = &machine->soul;
    if (ghost == soul->active_ghost) {
        return;
    }
    soul->active_ghost = ghost;
    //* native func_020328e4 reads the ghost as it draws, and a script can open the view later in this tick
    if (machine->outputs->ghost_changed != NULL) {
        machine->outputs->ghost_changed(ghost);
    }
    soul->corpse_object = NO_CORE;
    if (soul->ghost_core_objects[ghost] != NO_CORE && soul->ghost_core_objects[ghost] < machine->object_count) {
        soul->active_object = soul->ghost_core_objects[ghost];
        soul->active_slot = soul->ghost_core_slots[ghost];
        machine->active_core_name = machine->objects[soul->active_object].name;
    }
    if (machine->outputs->marked != NULL) {
        machine->outputs->marked("ghost", ghost == SCRIPT_GHOST_MISSILE ? "missile" : ghost == SCRIPT_GHOST_BOSS ? "boss" : "cicel");
    }
}

static int a_tutorial_shows_a_switch_button(const struct script_machine *machine)
{
    return (machine->soul.pills_shown_by_effect & ((1u << SCRIPT_PILL_MISSILE) | (1u << SCRIPT_PILL_CICEL))) != 0;
}

static void take_character_button(struct script_machine *machine)
{
    if (a_tutorial_shows_a_switch_button(machine)) {
        return;
    }
    if (script_pills_is_up(machine, SCRIPT_PILL_JOWD) || script_pills_is_up(machine, SCRIPT_PILL_MISSILE) || script_pills_is_up(machine, SCRIPT_PILL_CICEL)) {
        machine->soul.character_presses_taken = machine->soul.character_presses_taken + 1;
        script_hints_player_did(machine, SCRIPT_ROUTE_CHARACTER, NULL);
    }
    if (script_pills_is_up(machine, SCRIPT_PILL_JOWD) && script_soul_world_is_playable(machine)) {
        script_pills_press(machine, SCRIPT_PILL_JOWD, 0);
        script_machine_send(machine, "*", "JAWED", "CALL");
        return;
    }
    if (script_pills_is_up(machine, SCRIPT_PILL_MISSILE)) {
        script_pills_press(machine, SCRIPT_PILL_MISSILE, PILL_HOLD_AFTER_VIEW_CHANGE);
        switch_character(machine, SCRIPT_GHOST_MISSILE);
    } else if (script_pills_is_up(machine, SCRIPT_PILL_CICEL)) {
        script_pills_press(machine, SCRIPT_PILL_CICEL, PILL_HOLD_AFTER_VIEW_CHANGE);
        switch_character(machine, SCRIPT_GHOST_CICEL);
    }
}

static void restart_the_view_at_the_new_core(struct script_machine *machine)
{
    struct script_soul *soul;

    soul = &machine->soul;
    soul->chain_needs_reset = 1;
    soul->outlined_object = NO_CORE;
    soul->chain_pick_object = NO_CORE;
    soul->tip_is_out = 0;
    soul->drag_carries_on = 0;
    soul->view_was_panned = 0;
    soul->mark_age_ticks = MARK_IS_OFF;
    if (machine->auto_press != SCRIPT_AUTO_FAST) {
        soul->view_change_ticks_left = SOUL_VIEW_ENTER_TICKS;
    }
    if (machine->outputs->soul_vision_changed != NULL) {
        machine->outputs->soul_vision_changed(1, machine->auto_press != SCRIPT_AUTO_FAST);
    }
}

static void switch_character(struct script_machine *machine, int ghost)
{
    if (ghost == machine->soul.active_ghost) {
        return;
    }
    script_soul_make_ghost_active(machine, ghost);
    if (machine->outputs->sound_played != NULL) {
        machine->outputs->sound_played(CHARACTER_SWITCH_SOUND_KIND);
    }
    if (machine->soul.is_on) {
        restart_the_view_at_the_new_core(machine);
    } else {
        machine->soul.free_camera_holds = 0;
        script_machine_pan_to_the_soul_core(machine, CHARACTER_SWITCH_PAN_SPEED);
    }
}

void script_soul_note_direction(struct script_machine *machine, int direction_x, int direction_y)
{
    machine->soul.direction_x = direction_x;
    machine->soul.direction_y = direction_y;
}

void script_soul_set_held(struct script_machine *machine, float held_x, float held_y)
{
    machine->soul.held_x = held_x;
    machine->soul.held_y = held_y;
}

void script_soul_set_view_pan(struct script_machine *machine, float pan_x, float pan_y)
{
    machine->soul.view_pan_x = pan_x;
    machine->soul.view_pan_y = pan_y;
}

void script_soul_reset(struct script_machine *machine)
{
    if (machine->soul.is_on && machine->outputs != NULL && machine->outputs->soul_vision_changed != NULL) {
        machine->outputs->soul_vision_changed(0, 0);
    }
    memset(&machine->soul, 0, sizeof(machine->soul));
    script_pills_reset(machine);
    script_exchange_reset(machine);
    machine->soul.route_step = -1;
    machine->soul.route_acted_step = -1;
    machine->soul.active_object = NO_CORE;
    machine->soul.reached_object = NO_CORE;
    machine->soul.heard_object = NO_CORE;
    machine->soul.corpse_object = NO_CORE;
    machine->soul.sparks_object = NO_CORE;
    machine->soul.route_aimed_node = NO_CORE;
    machine->soul.ghost_core_objects[SCRIPT_GHOST_CICEL] = NO_CORE;
    machine->soul.ghost_core_objects[SCRIPT_GHOST_MISSILE] = NO_CORE;
    machine->soul.ghost_core_objects[SCRIPT_GHOST_BOSS] = NO_CORE;
    machine->soul.chain_needs_reset = 1;
    machine->soul.outlined_object = NO_CORE;
    machine->soul.chain_pick_object = NO_CORE;
    machine->soul.start_message_at = -1;
    machine->soul.final_message_at = -1;
    machine->soul.leap_spokes_at = -1;
    machine->soul.leap_swirl_at = -1;
    machine->soul.leap_message_at = -1;
    machine->soul.mark_age_ticks = MARK_IS_OFF;
    machine->soul.trick_is_on = 1;
    machine->countdown_interval = COUNTDOWN_DEFAULT_INTERVAL;
    machine->active_core_name = NULL;
}

//* native func_0206115c moves the flame to a core, and each ghost keeps the core it had
void script_soul_show_at_core(struct script_machine *machine, int object_index, int slot)
{
    machine->soul.active_object = object_index;
    machine->soul.active_slot = slot;
    machine->soul.corpse_object = NO_CORE;
    machine->active_core_name = machine->objects[object_index].name;
}

void script_soul_set_first_core(struct script_machine *machine, int object_index, int slot)
{
    if (machine->soul_core_kept_for_the_retry[0] != '\0') {
        int kept_object;

        kept_object = script_machine_index_of_object(machine, machine->soul_core_kept_for_the_retry);
        if (kept_object >= 0) {
            object_index = kept_object;
            slot = machine->soul_slot_kept_for_the_retry;
        }
        forget_the_core_kept_for_the_retry(machine);
    }
    script_soul_show_at_core(machine, object_index, slot);
    machine->soul.ghost_core_objects[machine->soul.active_ghost] = object_index;
    machine->soul.ghost_core_slots[machine->soul.active_ghost] = slot;
}

void script_soul_set_ghost_core(struct script_machine *machine, int ghost, int object_index, int slot)
{
    if (ghost < 0 || ghost >= SCRIPT_GHOST_COUNT) {
        return;
    }
    if (ghost == machine->soul.active_ghost) {
        script_soul_set_first_core(machine, object_index, slot);
        return;
    }
    machine->soul.ghost_core_objects[ghost] = object_index;
    machine->soul.ghost_core_slots[ghost] = slot;
}

static int the_view_is_open_to_the_player(const struct script_machine *machine)
{
    const struct script_soul *soul;

    soul = &machine->soul;
    return soul->player_opened_soul_view || (soul->is_on && !soul->view_demo_is_on && !soul->tutorial_holds_input && !soul->input_is_off);
}

int script_soul_player_has_control(const struct script_machine *machine)
{
    if (a_scripted_event_holds_the_soul(machine) || script_machine_picture_is_hidden(machine) || machine->phone_book_is_open || game_over_waits_for_a_retry(machine)) {
        return 0;
    }
    return script_soul_world_is_playable(machine) || the_view_is_open_to_the_player(machine);
}

int script_soul_waits_on_the_player(const struct script_machine *machine)
{
    return machine->soul.tutorial_mode != TUTORIAL_NONE || machine->soul.camera_tutorial_is_on || the_view_is_open_to_the_player(machine) || script_narration_wants_a_press(&machine->narration) || game_over_waits_for_a_retry(machine);
}

const struct script_route_step *script_soul_route_step(const struct script_machine *machine)
{
    return current_route_step(machine);
}

int script_soul_route_step_has_begun(const struct script_machine *machine)
{
    return machine->soul.route_action_has_begun;
}

int script_soul_route_wait_reaches(const struct script_machine *machine, const char *wait)
{
    struct script_route_wait_token token;

    while (wait != NULL && *wait != '\0') {
        wait = script_route_read_wait_token(wait, &token);
        if (token.word == SCRIPT_ROUTE_WAIT_REACH && !route_token_holds(machine, &token)) {
            return 0;
        }
    }
    return 1;
}

int script_soul_route_hop(const struct script_machine *machine, int target_object, int target_slot, int *hop_object, int *hop_slot)
{
    if (machine->soul.active_object == NO_CORE) {
        return 0;
    }
    return first_hop_toward(machine, target_object, target_slot, hop_object, hop_slot);
}

int script_soul_route_camera_push(const struct script_machine *machine, int *push_x, int *push_y)
{
    const struct script_route_step *step;
    const struct script_actor *actor;
    int object_index;
    int across;
    int down;

    *push_x = 0;
    *push_y = 0;
    step = script_soul_route_step(machine);
    if (step == NULL || step->action != SCRIPT_ROUTE_CAMERA || step->object[0] == '\0') {
        return 0;
    }
    object_index = script_machine_index_of_object(machine, step->object);
    if (object_index == SCRIPT_NO_OBJECT) {
        return 0;
    }
    actor = &machine->objects[object_index].actor;
    across = actor->x - (machine->camera_x - machine->world_origin_x);
    down = actor->y - (machine->camera_y - machine->world_origin_y);
    *push_x = across < ROUTE_CAMERA_MARGIN_X ? -1 : (across > DS_VIEW_WIDTH - ROUTE_CAMERA_MARGIN_X ? 1 : 0);
    *push_y = down < ROUTE_CAMERA_MARGIN_Y ? -1 : (down > DS_VIEW_HEIGHT - ROUTE_CAMERA_MARGIN_Y ? 1 : 0);
    if (!script_machine_camera_can_scroll(machine, *push_x, 0)) {
        *push_x = 0;
    }
    if (!script_machine_camera_can_scroll(machine, 0, *push_y)) {
        *push_y = 0;
    }
    return *push_x != 0 || *push_y != 0;
}

int script_soul_route_hop_aim(const struct script_machine *machine, int target_object, int target_slot, float *aim_x, float *aim_y)
{
    int hop_object;
    int hop_slot;

    if (!script_soul_route_hop(machine, target_object, target_slot, &hop_object, &hop_slot)) {
        return 0;
    }
    return aim_at_the_first_hop(machine, target_object, target_slot, aim_x, aim_y);
}

int script_soul_route_balloon_group(const struct script_machine *machine, const char *name)
{
    int balloon;

    if (!script_balloons_are_live(machine)) {
        return 0;
    }
    balloon = balloon_named(machine, name);
    //* a tap from out of reach answers nothing, so the route has to move closer first
    if (balloon < 0 || machine->balloons[balloon].is_out_of_reach || !script_balloon_is_in_view(machine, &machine->balloons[balloon])) {
        return 0;
    }
    return script_balloon_takes_a_tap(&machine->balloons[balloon]) ? machine->balloons[balloon].tap_group : 0;
}

int script_soul_page_wants_a_press(const struct script_machine *machine)
{
    return (machine->talk.phase == SCRIPT_TALK_WAITING && script_talk_wants_a_press(machine)) || script_narration_wants_a_press(&machine->narration);
}

int script_soul_fate_section_is_on(const struct script_machine *machine)
{
    return script_flags_read(&machine->flags, FATE_SECTION_FLAG);
}

int script_soul_game_over_waits(const struct script_machine *machine)
{
    return game_over_waits_for_a_retry(machine);
}

int script_soul_rewind_button_waits(const struct script_machine *machine)
{
    return machine->soul.rewind_select_ticks >= SCRIPT_REWIND_SLIDE_TICKS && machine->soul.rewind_press_ticks == 0;
}
