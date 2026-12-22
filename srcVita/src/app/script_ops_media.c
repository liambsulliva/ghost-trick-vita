#include <string.h>
#include "script_machine.h"
#include "ds_units.h"

#define PARAGRAPH_ARG_COUNT 4
#define FIRST_TAP_BALLOON_SLOT 0
#define DEATH_CARD_PLACE_MASK 0xffu
#define DEATH_CARD_CLOCK_LENGTH 4
#define SOUL_BALLOON_SLOT 1
#define ANY_TAP_GROUP -1
#define LABEL_THAT_CLOSES 0u
//* a balloon with no words is a 40 frame movie that shows from frame 10, and native keeps it to its end whatever the timer says (func_020449cc)
#define WORDLESS_BALLOON_TICKS 30
#define BALLOON_SOUND_AFTER_TICKS 5
#define NO_HEARD_FLAG 0x1000u
#define STARTS_AT_THE_CORE 1u
#define SOUL_BALLOON_SOUND_KIND 6
#define BALLOON_TAPPED_SOUND_KIND 17

static const char *const paragraph_args[PARAGRAPH_ARG_COUNT] = { "paragraph0", "paragraph1", "paragraph2", "paragraph3" };

static int group_within_its_page(const struct script_narration *narration, int group)
{
    int page;

    for (page = 0; page < narration->page; page++) {
        group = group - narration->cues->pages[narration->message->first_page + page].group_count;
    }
    return group;
}

void script_narration_report_to_outputs(void *listener, const char *label, enum script_narration_event event, int group)
{
    struct script_machine *machine;
    int group_on_page;

    machine = listener;
    if (event == SCRIPT_NARRATION_GROUP_IN) {
        group_on_page = group_within_its_page(&machine->narration, group);
        if (group_on_page >= 0 && group_on_page < PARAGRAPH_ARG_COUNT) {
            script_machine_send(machine, "*", "monologue", paragraph_args[group_on_page]);
        }
    }
    if (event == SCRIPT_NARRATION_TEXT_OUT) {
        script_machine_send(machine, "*", "monologue", machine->narration.page >= machine->narration.message->page_count - 1 ? "before end" : "pagefeed");
    }
    if (event == SCRIPT_NARRATION_DIM_OUT) {
        script_machine_send(machine, "*", "message", "end");
    }
    if (machine->outputs->narration_changed != NULL) {
        machine->outputs->narration_changed(label, event, group);
    }
}

static int the_narration_stops_the_world(const struct script_machine *machine)
{
    return !machine->demo_soul_is_on && !machine->soul.is_on && !script_machine_handles(machine, "Monologue", "DirectStart");
}

static void start_narration(struct script_machine *machine, struct script_vm *vm, const unsigned int *words)
{
    const struct script_cue_message *message;
    const char *label;

    label = script_machine_string(machine, vm, words[0]);
    if (label == NULL) {
        return;
    }
    message = script_cues_find(vm->source->cues, label);
    if (message == NULL) {
        script_machine_note(machine, vm, "missing_cue", label);
        return;
    }
    machine->narration_stops_the_world = the_narration_stops_the_world(machine);
    if (machine->narration_stops_the_world) {
        machine->pause_bit = 1;
        machine->mode_byte = SCRIPT_MODE_NARRATION;
    }
    script_narration_start(&machine->narration, vm->source->cues, message, machine->timing);
    machine->narration_started_this_tick = 1;
}

static void close_slot(struct script_machine *machine, int slot)
{
    if (!machine->balloons[slot].in_use) {
        return;
    }
    machine->balloons[slot].in_use = 0;
    if (machine->outputs->balloon_closed != NULL) {
        machine->outputs->balloon_closed(slot);
    }
}

//* native func_02010858 deletes slots 2 to 7, so the two balloons a tap answers stay
void script_balloons_close_the_timed_ones(struct script_machine *machine)
{
    int slot;

    for (slot = SCRIPT_TAP_BALLOON_SLOTS; slot < SCRIPT_BALLOON_MAX; slot++) {
        close_slot(machine, slot);
    }
}

static struct script_balloon *claim_slot(struct script_machine *machine, int tap_group)
{
    int index;
    int shortest;

    if (tap_group == SCRIPT_TAP_GROUP_LEFT || tap_group == SCRIPT_TAP_GROUP_RIGHT) {
        index = tap_group == SCRIPT_TAP_GROUP_LEFT ? 0 : 1;
        close_slot(machine, index);
        return &machine->balloons[index];
    }
    shortest = SCRIPT_TAP_BALLOON_SLOTS;
    for (index = SCRIPT_TAP_BALLOON_SLOTS; index < SCRIPT_BALLOON_MAX; index++) {
        if (!machine->balloons[index].in_use) {
            return &machine->balloons[index];
        }
        if (machine->balloons[index].timer < machine->balloons[shortest].timer) {
            shortest = index;
        }
    }
    close_slot(machine, shortest);
    return &machine->balloons[shortest];
}

static struct script_balloon *open_balloon(struct script_machine *machine, struct script_vm *vm, const char *label, int kind, int ticks, int tap_group)
{
    struct script_object *object;
    struct script_balloon *balloon;

    if (tap_group == SCRIPT_TAP_GROUP_LEFT && machine->mode_byte == SCRIPT_MODE_DEMO) {
        close_slot(machine, 0);
        return NULL;
    }
    object = script_machine_current_object(machine, vm);
    if (object == NULL || !object->actor.exists) {
        return NULL;
    }
    balloon = claim_slot(machine, tap_group);
    memset(balloon, 0, sizeof(*balloon));
    balloon->in_use = 1;
    balloon->tap_group = tap_group;
    balloon->owner_object = (int)(object - machine->objects);
    balloon->label = label;
    balloon->kind = kind;
    balloon->timer = ticks;
    balloon->open_is_pending = 1;
    if (tap_group == SCRIPT_NO_TAP_GROUP) {
        balloon->sound = script_talk_book_balloon_sound(machine->talk_book, machine->scene_name, label);
        balloon->sound_in_ticks = BALLOON_SOUND_AFTER_TICKS;
    }
    return balloon;
}

//* the check mark is on a balloon the player has heard before, which native keeps in the flag each op ends with (func_02027424, func_02027458)
static void keep_the_heard_flag(const struct script_machine *machine, struct script_balloon *balloon, unsigned int flag)
{
    balloon->has_a_heard_flag = flag != NO_HEARD_FLAG && script_flags_is_known(flag);
    balloon->heard_flag = flag;
    balloon->was_heard = balloon->has_a_heard_flag && script_flags_read(&machine->flags, flag);
}

static void open_tap_balloon_that_talks(struct script_machine *machine, struct script_vm *vm, const char *label, const unsigned int *words)
{
    struct script_balloon *balloon;

    balloon = open_balloon(machine, vm, label, SCRIPT_BALLOON_KIND_TAP_DOTS, (int)script_machine_u32(words, 2), SCRIPT_TAP_GROUP_LEFT);
    if (balloon != NULL) {
        keep_the_heard_flag(machine, balloon, script_machine_u32(words, 4));
    }
}

static void open_tap_balloon_that_sends(struct script_machine *machine, struct script_vm *vm, const unsigned int *words)
{
    struct script_balloon *balloon;

    balloon = open_balloon(machine, vm, NULL, SCRIPT_BALLOON_KIND_TAP_DOTS, (int)script_machine_u32(words, 0), SCRIPT_TAP_GROUP_LEFT);
    if (balloon == NULL) {
        return;
    }
    keep_the_heard_flag(machine, balloon, script_machine_u32(words, 5));
    balloon->tap_target = script_machine_string(machine, vm, words[2]);
    balloon->tap_verb = script_machine_string(machine, vm, words[3]);
    balloon->tap_arg = script_machine_string(machine, vm, words[4]);
}

static void keep_balloons_hidden(struct script_machine *machine, int stay_hidden);

static struct script_balloon *open_soul_balloon(struct script_machine *machine, int ticks, unsigned int starts_at, unsigned int heard_flag)
{
    struct script_balloon *balloon;

    close_slot(machine, SOUL_BALLOON_SLOT);
    keep_balloons_hidden(machine, 0);
    if (ticks == 0) {
        return NULL;
    }
    balloon = &machine->balloons[SOUL_BALLOON_SLOT];
    memset(balloon, 0, sizeof(*balloon));
    balloon->in_use = 1;
    balloon->tap_group = SCRIPT_TAP_GROUP_RIGHT;
    balloon->owner_object = SCRIPT_NO_OBJECT;
    balloon->kind = SCRIPT_BALLOON_KIND_TAP_MARKS;
    balloon->timer = ticks;
    balloon->open_is_pending = 1;
    balloon->waits_to_fly = 1;
    balloon->flies_from_the_core = starts_at == STARTS_AT_THE_CORE;
    keep_the_heard_flag(machine, balloon, heard_flag);
    return balloon;
}

static void open_soul_balloon_that_talks(struct script_machine *machine, struct script_vm *vm, const unsigned int *words)
{
    struct script_balloon *balloon;
    const char *label;
    int ticks;

    label = script_machine_string(machine, vm, words[0]);
    ticks = (short)words[2];
    balloon = &machine->balloons[SOUL_BALLOON_SLOT];
    if (label != NULL && balloon->in_use && balloon->label != NULL && strcmp(balloon->label, label) == 0) {
        balloon->timer = ticks;
        return;
    }
    balloon = open_soul_balloon(machine, ticks, words[3], script_machine_u32(words, 4));
    if (balloon != NULL) {
        balloon->label = label;
    }
}

static void open_soul_balloon_that_sends(struct script_machine *machine, struct script_vm *vm, const unsigned int *words)
{
    struct script_balloon *balloon;

    balloon = open_soul_balloon(machine, (short)words[0], words[1], script_machine_u32(words, 5));
    if (balloon == NULL) {
        return;
    }
    balloon->tap_target = script_machine_string(machine, vm, words[2]);
    balloon->tap_verb = script_machine_string(machine, vm, words[3]);
    balloon->tap_arg = script_machine_string(machine, vm, words[4]);
}

static void open_soul_balloon_that_sets_a_flag(struct script_machine *machine, const unsigned int *words)
{
    struct script_balloon *balloon;

    balloon = open_soul_balloon(machine, (short)words[2], words[3], script_machine_u32(words, 4));
    if (balloon != NULL) {
        balloon->tap_sets_a_flag = 1;
        balloon->tap_flag = script_machine_u32(words, 0);
    }
}

static int a_tap_opens_its_talk(const struct script_balloon *balloon)
{
    return balloon->label != NULL && (balloon->kind == SCRIPT_BALLOON_KIND_TAP_MARKS || balloon->kind == SCRIPT_BALLOON_KIND_TAP_DOTS);
}

static void balloon_anchor(const struct script_machine *machine, const struct script_balloon *balloon, float *x, float *y)
{
    const struct script_actor *actor;

    actor = &machine->objects[balloon->owner_object].actor;
    if (balloon->placement == SCRIPT_BALLOON_AT_WORLD_POINT) {
        *x = balloon->offset_x;
        *y = balloon->offset_y;
    } else if (balloon->placement == SCRIPT_BALLOON_AT_SCREEN_POINT) {
        *x = (float)(machine->camera_x - machine->world_origin_x) + balloon->offset_x;
        *y = (float)(machine->camera_y - machine->world_origin_y) + balloon->offset_y;
    } else {
        *x = (float)(actor->x + actor->points[0][0]) + balloon->offset_x;
        *y = (float)(actor->y + actor->points[0][1]) + balloon->offset_y;
    }
}

int script_balloon_is_in_view(const struct script_machine *machine, const struct script_balloon *balloon)
{
    float x;
    float y;

    if (balloon->tap_group != SCRIPT_TAP_GROUP_LEFT || balloon->owner_object == SCRIPT_NO_OBJECT || machine->outputs->tap_balloon_can_be_seen == NULL) {
        return 1;
    }
    balloon_anchor(machine, balloon, &x, &y);
    return machine->outputs->tap_balloon_can_be_seen(x, y);
}

static void deliver_the_tap(struct script_machine *machine, int slot)
{
    struct script_balloon *balloon;

    balloon = &machine->balloons[slot];
    if (balloon->is_out_of_reach) {
        script_machine_send(machine, "*", "talk", "out of range");
    } else if (a_tap_opens_its_talk(balloon)) {
        script_talk_open(machine, balloon->label);
    } else if (balloon->tap_sets_a_flag) {
        (void)script_flags_write_known(&machine->flags, balloon->tap_flag, 1);
    } else if (balloon->tap_target != NULL && balloon->tap_verb != NULL && balloon->tap_arg != NULL) {
        script_machine_send(machine, balloon->tap_target, balloon->tap_verb, balloon->tap_arg);
    }
    balloon->in_use = 0;
}

int script_balloon_takes_a_tap(const struct script_balloon *balloon)
{
    return balloon->in_use && !balloon->is_hidden && !balloon->was_tapped && !balloon->waits_to_fly && balloon->lands_in_ticks == 0;
}

int script_balloons_one_is_closing_after_a_tap(const struct script_machine *machine)
{
    int slot;

    for (slot = 0; slot < SCRIPT_TAP_BALLOON_SLOTS; slot++) {
        if (machine->balloons[slot].in_use && machine->balloons[slot].was_tapped && script_balloons_are_live(machine)) {
            return 1;
        }
    }
    return 0;
}

static int the_tap_pans_to_the_owner(const struct script_machine *machine, const struct script_balloon *balloon)
{
    return balloon->tap_group == SCRIPT_TAP_GROUP_LEFT && !balloon->tap_keeps_the_camera && balloon->owner_object != SCRIPT_NO_OBJECT && machine->objects[balloon->owner_object].actor.exists;
}

//* native func_02046284 and func_020453fc start the closing pictures on the tap, and the balloon answers once they have played
int script_balloons_tap(struct script_machine *machine, int tap_group)
{
    int taken;
    int index;

    taken = 0;
    for (index = 0; index < SCRIPT_BALLOON_MAX; index++) {
        struct script_balloon *balloon;

        balloon = &machine->balloons[index];
        if (balloon->tap_group != tap_group || !script_balloon_takes_a_tap(balloon) || !script_balloon_is_in_view(machine, balloon)) {
            continue;
        }
        if (!balloon->is_out_of_reach) {
            script_hints_player_did(machine, SCRIPT_ROUTE_TAP_BALLOON, NULL);
        }
        taken = 1;
        balloon->was_tapped = 1;
        balloon->closes_in_ticks = SCRIPT_TAP_BALLOON_CLOSE_TICKS;
        if (balloon->has_a_heard_flag && !balloon->is_out_of_reach) {
            script_flags_write(&machine->flags, balloon->heard_flag, 1);
        }
        if (machine->outputs->sound_played != NULL) {
            machine->outputs->sound_played(BALLOON_TAPPED_SOUND_KIND);
        }
        if (machine->outputs->balloon_closed != NULL) {
            machine->outputs->balloon_closed(index);
        }
        if (the_tap_pans_to_the_owner(machine, balloon)) {
            script_machine_pan_camera_to_balloon_owner(machine, &machine->objects[balloon->owner_object]);
            if (machine->pan_is_active && machine->outputs->marked != NULL) {
                machine->outputs->marked("balloon_tap_pans_first", machine->objects[balloon->owner_object].name);
            }
        }
    }
    return taken;
}

int script_balloons_are_live(const struct script_machine *machine)
{
    if (machine->talk_is_open || machine->soul.dead_talk_is_on || machine->phone_book_is_open || machine->choice.is_open) {
        return 0;
    }
    return machine->mode_byte == SCRIPT_MODE_NORMAL && !script_machine_picture_is_hidden(machine);
}

int script_balloons_can_be_tapped(const struct script_machine *machine, int tap_group)
{
    int index;

    for (index = 0; index < SCRIPT_BALLOON_MAX; index++) {
        if (machine->balloons[index].in_use && machine->balloons[index].tap_group == tap_group) {
            return 1;
        }
    }
    return 0;
}

static void place_balloon(struct script_machine *machine, const struct script_vm *vm, const unsigned int *words, int placement)
{
    const struct script_object *object;
    int index;

    object = script_machine_current_object(machine, vm);
    if (object == NULL) {
        return;
    }
    for (index = 0; index < SCRIPT_BALLOON_MAX; index++) {
        if (machine->balloons[index].in_use && machine->balloons[index].owner_object == (int)(object - machine->objects)) {
            machine->balloons[index].offset_x = (float)(int)script_machine_u32(words, 0) / ((float)NATIVE_FIXED_ONE);
            machine->balloons[index].offset_y = (float)(int)script_machine_u32(words, 2) / ((float)NATIVE_FIXED_ONE);
            machine->balloons[index].placement = placement;
        }
    }
}

void script_balloons_count_down(struct script_machine *machine)
{
    int index;

    if (machine->pause_bit) {
        return;
    }
    for (index = 0; index < SCRIPT_BALLOON_MAX; index++) {
        struct script_balloon *balloon;

        balloon = &machine->balloons[index];
        if (balloon->in_use && balloon->was_tapped) {
            balloon->closes_in_ticks = balloon->closes_in_ticks > 0 ? balloon->closes_in_ticks - 1 : 0;
            if (balloon->closes_in_ticks == 0 && !machine->pan_is_active) {
                deliver_the_tap(machine, index);
            }
            continue;
        }
        if (balloon->lands_in_ticks > 0 && !balloon->is_hidden && script_balloons_are_live(machine)) {
            balloon->lands_in_ticks = balloon->lands_in_ticks - 1;
        }
        if (!balloon->in_use || balloon->is_hidden || balloon->timer <= 0) {
            continue;
        }
        balloon->timer = balloon->timer - 1;
        if (balloon->timer == 0) {
            balloon->in_use = 0;
            if (machine->outputs->balloon_closed != NULL) {
                machine->outputs->balloon_closed(index);
            }
        }
    }
}

static void report_moved(struct script_machine *machine, int slot)
{
    struct script_balloon *balloon;
    float x;
    float y;

    balloon = &machine->balloons[slot];
    if (balloon->is_hidden || balloon->owner_object == SCRIPT_NO_OBJECT || !machine->objects[balloon->owner_object].actor.exists || machine->outputs->balloon_moved == NULL) {
        return;
    }
    balloon_anchor(machine, balloon, &x, &y);
    if (x != balloon->reported_x || y != balloon->reported_y) {
        balloon->reported_x = x;
        balloon->reported_y = y;
        machine->outputs->balloon_moved(slot, x, y);
    }
}

//* a balloon's own sound plays from its place once it has grown past half its size, func_02044800
static void play_the_sound_of(struct script_machine *machine, struct script_balloon *balloon)
{
    float x;
    float y;

    if (balloon->sound == 0 || balloon->is_hidden || balloon->owner_object == SCRIPT_NO_OBJECT) {
        return;
    }
    if (balloon->sound_in_ticks > 0) {
        balloon->sound_in_ticks = balloon->sound_in_ticks - 1;
        return;
    }
    balloon_anchor(machine, balloon, &x, &y);
    script_sounds_play_at(machine, balloon->sound, NULL, (int)x, (int)y);
    balloon->sound = 0;
}

//* native func_02045cf8 holds the balloon back until the trick pill is in and normal play runs, then func_02045ed4 flies it to its place
static int may_take_off(const struct script_machine *machine, const struct script_balloon *balloon)
{
    if (machine->pause_bit || !script_balloons_are_live(machine)) {
        return 0;
    }
    return balloon->flies_from_the_core || !script_pills_is_sliding_in(machine, SCRIPT_PILL_TRICK);
}

static void report_the_look(struct script_machine *machine, int slot, enum script_tap_balloon_entry entry)
{
    struct script_tap_balloon_look look;

    if (machine->outputs->tap_balloon_look == NULL) {
        return;
    }
    memset(&look, 0, sizeof(look));
    look.entry = entry;
    look.was_heard = machine->balloons[slot].was_heard;
    look.is_out_of_reach = machine->balloons[slot].is_out_of_reach;
    if (entry == SCRIPT_TAP_BALLOON_FLIES_FROM_THE_CORE) {
        script_soul_core_position(machine, machine->soul.active_object, machine->soul.active_slot, &look.core_x, &look.core_y);
    }
    machine->outputs->tap_balloon_look(slot, &look);
}

//* native func_020451ec measures from the ghost's core each tick until the tap, and a change only recolors the balloon
static void measure_the_reach(struct script_machine *machine, int slot)
{
    struct script_balloon *balloon;
    float core_x;
    float core_y;
    float x;
    float y;
    int is_out_of_reach;
    int core_object;
    int core_slot;

    balloon = &machine->balloons[slot];
    core_object = script_soul_core_the_scripts_see(machine, &core_slot);
    if (balloon->reach_px == 0 || balloon->was_tapped || balloon->owner_object == SCRIPT_NO_OBJECT || core_object < 0) {
        return;
    }
    script_soul_core_position(machine, core_object, core_slot, &core_x, &core_y);
    balloon_anchor(machine, balloon, &x, &y);
    is_out_of_reach = (x - core_x) * (x - core_x) + (y - core_y) * (y - core_y) >= (float)balloon->reach_px * (float)balloon->reach_px;
    if (is_out_of_reach == balloon->is_out_of_reach) {
        return;
    }
    balloon->is_out_of_reach = is_out_of_reach;
    if (!balloon->open_is_pending && !balloon->is_hidden) {
        report_the_look(machine, slot, SCRIPT_TAP_BALLOON_OPENS);
    }
}

static enum script_tap_balloon_entry take_off(struct script_machine *machine, struct script_balloon *balloon)
{
    balloon->waits_to_fly = 0;
    balloon->lands_in_ticks = SCRIPT_TAP_BALLOON_FLIGHT_TICKS;
    if (machine->outputs->sound_played != NULL) {
        machine->outputs->sound_played(SOUL_BALLOON_SOUND_KIND);
    }
    return balloon->flies_from_the_core && machine->soul.active_object >= 0 ? SCRIPT_TAP_BALLOON_FLIES_FROM_THE_CORE : SCRIPT_TAP_BALLOON_FLIES_FROM_THE_PILL;
}

void script_balloons_report_changes(struct script_machine *machine)
{
    int index;

    for (index = 0; index < SCRIPT_BALLOON_MAX; index++) {
        struct script_balloon *balloon;
        enum script_tap_balloon_entry entry;
        float anchor_x;
        float anchor_y;

        balloon = &machine->balloons[index];
        if (!balloon->in_use) {
            continue;
        }
        play_the_sound_of(machine, balloon);
        measure_the_reach(machine, index);
        if (!balloon->open_is_pending) {
            report_moved(machine, index);
            continue;
        }
        if (balloon->waits_to_fly && !may_take_off(machine, balloon)) {
            continue;
        }
        balloon->open_is_pending = 0;
        entry = balloon->comes_back ? SCRIPT_TAP_BALLOON_COMES_BACK : SCRIPT_TAP_BALLOON_OPENS;
        if (balloon->waits_to_fly) {
            entry = take_off(machine, balloon);
        }
        if (machine->outputs->balloon_opened == NULL) {
            continue;
        }
        if (balloon->owner_object == SCRIPT_NO_OBJECT) {
            machine->outputs->balloon_opened(index, NULL, balloon->kind, 0.0f, 0.0f);
            report_the_look(machine, index, entry);
            continue;
        }
        balloon_anchor(machine, balloon, &anchor_x, &anchor_y);
        balloon->reported_x = anchor_x;
        balloon->reported_y = anchor_y;
        machine->outputs->balloon_opened(index, balloon->label, balloon->kind, anchor_x, anchor_y);
        if (balloon->tap_group != SCRIPT_NO_TAP_GROUP) {
            report_the_look(machine, index, entry);
        }
    }
}

static void hide_balloon(struct script_machine *machine, int slot)
{
    struct script_balloon *balloon;

    balloon = &machine->balloons[slot];
    if (!balloon->in_use || balloon->is_hidden) {
        return;
    }
    balloon->is_hidden = 1;
    balloon->open_is_pending = 0;
    if (machine->outputs->balloon_closed != NULL) {
        machine->outputs->balloon_closed(slot);
    }
    if (balloon->tap_group != SCRIPT_NO_TAP_GROUP) {
        report_the_look(machine, slot, SCRIPT_TAP_BALLOON_HIDDEN);
    }
}

static void show_balloon(struct script_machine *machine, int slot)
{
    struct script_balloon *balloon;

    balloon = &machine->balloons[slot];
    if (!balloon->in_use || !balloon->is_hidden) {
        return;
    }
    balloon->is_hidden = 0;
    balloon->open_is_pending = 1;
    balloon->comes_back = 1;
}

static void show_or_hide_every_balloon(struct script_machine *machine, int shown)
{
    int slot;

    for (slot = 0; slot < SCRIPT_BALLOON_MAX; slot++) {
        if (shown) {
            show_balloon(machine, slot);
        } else {
            hide_balloon(machine, slot);
        }
    }
}

static void keep_balloons_hidden(struct script_machine *machine, int stay_hidden)
{
    int slot;

    machine->balloons_stay_hidden = stay_hidden;
    if (!stay_hidden) {
        return;
    }
    for (slot = 0; slot < SCRIPT_TAP_BALLOON_SLOTS; slot++) {
        hide_balloon(machine, slot);
    }
}

static void close_balloons(struct script_machine *machine, int only_tap_group)
{
    int index;

    for (index = 0; index < SCRIPT_BALLOON_MAX; index++) {
        if (machine->balloons[index].in_use && (only_tap_group == ANY_TAP_GROUP || machine->balloons[index].tap_group == only_tap_group)) {
            machine->balloons[index].in_use = 0;
            if (machine->outputs->balloon_closed != NULL) {
                machine->outputs->balloon_closed(index);
            }
        }
    }
}

static void shake_the_actors_balloon(struct script_machine *machine, const struct script_vm *vm, int strength, int ticks)
{
    const struct script_object *object;
    int index;

    object = script_machine_current_object(machine, vm);
    if (object == NULL || machine->outputs->balloon_shaken == NULL) {
        return;
    }
    for (index = 0; index < SCRIPT_BALLOON_MAX; index++) {
        if (machine->balloons[index].in_use && machine->balloons[index].owner_object == (int)(object - machine->objects)) {
            machine->outputs->balloon_shaken(index, strength, ticks);
            return;
        }
    }
}

static int actor_has_a_balloon(struct script_machine *machine, const struct script_vm *vm)
{
    const struct script_object *object;
    int index;

    object = script_machine_current_object(machine, vm);
    if (object == NULL) {
        return 0;
    }
    for (index = 0; index < SCRIPT_BALLOON_MAX; index++) {
        if (machine->balloons[index].in_use && machine->balloons[index].owner_object == (int)(object - machine->objects)) {
            return 1;
        }
    }
    return 0;
}

void script_machine_start_music(struct script_machine *machine, int id)
{
    if (machine->music_id == id) {
        return;
    }
    machine->music_id = id;
    if (machine->outputs->music_started != NULL) {
        machine->outputs->music_started(id);
    }
}

void script_machine_start_music_at(struct script_machine *machine, int id, int volume, int fade_in_ticks)
{
    if (machine->music_id == id || (volume == SCRIPT_MUSIC_VOLUME_FULL && fade_in_ticks <= 0) || machine->outputs->music_started_at == NULL) {
        script_machine_start_music(machine, id);
        return;
    }
    machine->music_id = id;
    machine->outputs->music_started_at(id, volume, fade_in_ticks);
}

void script_machine_stop_music(struct script_machine *machine, int fade_ticks)
{
    machine->music_id = 0;
    if (machine->outputs->music_stopped != NULL) {
        machine->outputs->music_stopped(fade_ticks);
    }
}

static void play_sound_where_the_words_say(struct script_machine *machine, struct script_vm *vm, const unsigned int *words)
{
    const struct script_actor *actor;
    const char *tag;
    int node;

    actor = script_machine_current_actor(machine, vm);
    tag = script_machine_string(machine, vm, words[3]);
    node = (int)(short)words[4];
    if (actor != NULL && node >= 0) {
        script_sounds_play_on(machine, (int)words[0], tag, actor, node);
    } else {
        script_sounds_play_at(machine, (int)words[0], tag, (int)(short)words[1], (int)(short)words[2]);
    }
}

static void stop_named_sounds(struct script_machine *machine, struct script_vm *vm, int fade_ticks, unsigned int name_word)
{
    const char *tag;

    tag = script_machine_string(machine, vm, name_word);
    if (tag != NULL && tag[0] != '*') {
        if (machine->outputs->named_sounds_stopped != NULL) {
            machine->outputs->named_sounds_stopped(tag, fade_ticks);
        }
    } else if (machine->outputs->sounds_stopped != NULL) {
        machine->outputs->sounds_stopped(fade_ticks);
    }
}

static void report_death_card_line(const struct script_machine *machine)
{
    if (machine->outputs->death_card_line_changed != NULL) {
        machine->outputs->death_card_line_changed(machine->death_card_place, machine->death_card_clock);
    }
}

//* native keeps four characters or nothing, func_0202663c, and reads each as a digit from 0 to 9, func_02048188
static void set_death_card_clock(struct script_machine *machine, const char *text)
{
    int clock;
    int index;

    if (text == NULL || strlen(text) != DEATH_CARD_CLOCK_LENGTH) {
        return;
    }
    clock = 0;
    for (index = 0; index < DEATH_CARD_CLOCK_LENGTH; index++) {
        clock = clock * 10 + (text[index] < '0' ? 0 : text[index] > '9' ? 9 : text[index] - '0');
    }
    machine->death_card_clock = clock;
    report_death_card_line(machine);
}

enum script_step_result script_ops_media_run(struct script_machine *machine, struct script_vm *vm, unsigned int op, const unsigned int *words)
{
    const char *label;

    switch (op) {
    case 0x37:
    case 0x5c:
    case 0xdb:
        if (op == 0xdb) {
            machine->soul.rollback_is_on = 0;
            machine->game_over_is_pending = 1;
            machine->game_over_talk_ended_at = 0;
        }
        label = script_machine_string(machine, vm, words[0]);
        if (label != NULL) {
            script_talk_open(machine, label);
            machine->talk.leaves_the_mark_on = vm->kind == SCRIPT_VM_HANDLER && vm->asked_to_run_free;
        }
        return SCRIPT_STEP_NEXT_THEN_YIELD;
    case 0x75:
        machine->death_card_place = (int)(words[0] & DEATH_CARD_PLACE_MASK);
        report_death_card_line(machine);
        return SCRIPT_STEP_NEXT;
    case 0x7c:
        set_death_card_clock(machine, script_machine_string(machine, vm, words[0]));
        return SCRIPT_STEP_NEXT;
    case 0x5e:
        if (machine->narration.is_running) {
            return SCRIPT_STEP_MOVED_THEN_YIELD;
        }
        break;
    case 0x45:
        if (words[0] == LABEL_THAT_CLOSES) {
            close_balloons(machine, SCRIPT_TAP_GROUP_LEFT);
            break;
        }
        label = script_machine_string(machine, vm, words[0]);
        if (label != NULL) {
            open_tap_balloon_that_talks(machine, vm, label, words);
        }
        break;
    case 0x4c:
        open_soul_balloon_that_talks(machine, vm, words);
        break;
    case 0x46:
        open_tap_balloon_that_sends(machine, vm, words);
        break;
    case 0x4e:
        open_soul_balloon_that_sends(machine, vm, words);
        break;
    case 0x4f:
        open_soul_balloon_that_sets_a_flag(machine, words);
        break;
    case 0x4d:
        close_balloons(machine, SCRIPT_TAP_GROUP_RIGHT);
        keep_balloons_hidden(machine, 0);
        break;
    case 0x4b:
        vm->condition = script_balloons_can_be_tapped(machine, SCRIPT_TAP_GROUP_LEFT);
        break;
    case 0x50:
        vm->condition = script_balloons_can_be_tapped(machine, SCRIPT_TAP_GROUP_RIGHT);
        break;
    case 0x57:
    case 0x5b:
        close_balloons(machine, ANY_TAP_GROUP);
        break;
    case 0x58:
        if (!machine->balloons_stay_hidden) {
            show_or_hide_every_balloon(machine, 1);
        }
        break;
    case 0x59:
        show_or_hide_every_balloon(machine, 0);
        break;
    case 0x4a:
        keep_balloons_hidden(machine, words[0] != 0);
        break;
    case 0x48:
        if (machine->balloons[FIRST_TAP_BALLOON_SLOT].in_use) {
            machine->balloons[FIRST_TAP_BALLOON_SLOT].reach_px = (int)words[0];
        }
        break;
    case 0x49:
        if (machine->balloons[FIRST_TAP_BALLOON_SLOT].in_use) {
            machine->balloons[FIRST_TAP_BALLOON_SLOT].tap_keeps_the_camera = 1;
        }
        break;
    case 0x54:
        place_balloon(machine, vm, words, SCRIPT_BALLOON_AT_WORLD_POINT);
        break;
    case 0x55:
        place_balloon(machine, vm, words, SCRIPT_BALLOON_AT_SCREEN_POINT);
        break;
    case 0x5a:
        if (actor_has_a_balloon(machine, vm)) {
            return SCRIPT_STEP_MOVED_THEN_YIELD;
        }
        break;
    case 0x109:
        if (machine->outputs->music_volume_changed != NULL) {
            machine->outputs->music_volume_changed((int)words[0], (int)words[1]);
        }
        break;
    case 0x10c:
        script_sounds_play(machine, (int)words[0], script_machine_string(machine, vm, words[3]), (int)words[1], (int)words[2]);
        break;
    case 0x10d:
        play_sound_where_the_words_say(machine, vm, words);
        break;
    case 0x10e:
        stop_named_sounds(machine, vm, (int)words[0], words[1]);
        break;
    case 0x39:
        if (script_talk_holds_the_script(machine) || script_choice_holds_the_script(machine)) {
            return SCRIPT_STEP_MOVED_THEN_YIELD;
        }
        break;
    case 0x56:
        shake_the_actors_balloon(machine, vm, (int)words[0], (int)words[1]);
        break;
    case 0x51:
        label = script_machine_string(machine, vm, words[0]);
        if (label != NULL) {
            open_balloon(machine, vm, label, (int)words[2], (int)words[3], SCRIPT_NO_TAP_GROUP);
        }
        break;
    case 0x52:
        open_balloon(machine, vm, NULL, (int)words[0], WORDLESS_BALLOON_TICKS, SCRIPT_NO_TAP_GROUP);
        break;
    case 0x53:
        place_balloon(machine, vm, words, SCRIPT_BALLOON_ON_OWNER);
        break;
    case 0x5d:
        start_narration(machine, vm, words);
        return SCRIPT_STEP_NEXT_THEN_YIELD;
    case 0x106:
        script_machine_start_music(machine, (int)words[0]);
        break;
    case 0x107:
        script_machine_start_music_at(machine, (int)words[0], (int)words[1], (int)words[2]);
        break;
    case 0x108:
        script_machine_stop_music(machine, (int)words[0]);
        break;
    case 0x10a:
        if (machine->outputs->music_prepared != NULL) {
            machine->outputs->music_prepared((int)words[0]);
        }
        break;
    case 0x10b:
        script_sounds_play(machine, (int)words[0], script_machine_string(machine, vm, words[1]), SCRIPT_SOUND_VOLUME_FULL, 0);
        break;
    default:
        break;
    }
    return SCRIPT_STEP_NEXT;
}
