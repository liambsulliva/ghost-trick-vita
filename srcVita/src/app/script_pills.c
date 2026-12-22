#include <stdio.h>
#include <string.h>
#include "script_machine.h"

#define PILL_HIDDEN 0
#define PILL_SHOWN 1
#define PILL_SLIDING_IN 2
#define PILL_SLIDING_OUT 3
#define PILL_PRESSED 4
#define PILL_WAIT_BEFORE_SLIDE_IN 3
#define BIT(id) (1u << (unsigned int)(id))
#define ALL_ON_BUTTONS (BIT(SCRIPT_PILL_GHOST) | BIT(SCRIPT_PILL_BACK) | BIT(SCRIPT_PILL_NOTEBOOK) | BIT(SCRIPT_PILL_TRICK) | BIT(SCRIPT_PILL_EXCHANGE) | BIT(SCRIPT_PILL_UNLOCK))

enum pill_group {
    GROUP_NONE,
    GROUP_NORMAL,
    GROUP_GHOST,
    GROUP_DEMO,
    GROUP_DEMO_MODE_PLAY
};

struct pill_effect {
    int effect_id;
    enum script_pill_id pill;
};

static const struct pill_effect pill_effects[] = {
    { 99, SCRIPT_PILL_GHOST },
    { 100, SCRIPT_PILL_BACK },
    { 101, SCRIPT_PILL_HOURGLASS },
    { 102, SCRIPT_PILL_NOTEBOOK },
    { 242, SCRIPT_PILL_CICEL },
    { 243, SCRIPT_PILL_MISSILE },
};

#define PILL_EFFECT_COUNT ((int)(sizeof(pill_effects) / sizeof(pill_effects[0])))

void script_pills_reset(struct script_machine *machine)
{
    struct script_soul *soul;

    soul = &machine->soul;
    memset(soul->pills, 0, sizeof(soul->pills));
    memset(soul->pill_effect_names, 0, sizeof(soul->pill_effect_names));
    soul->pills_registered = 0;
    soul->pills_shown_by_effect = 0;
    soul->pill_slide_in_wait = 0;
    soul->pill_pulse_ticks = 0;
    soul->ghost_pill_is_held_out = 0;
    soul->trick_pill_is_held_out = 0;
    soul->rollback_is_on = 0;
    soul->cancel_is_offered = 0;
    soul->cancel_was_pressed = 0;
    soul->cancel_event.target = NULL;
}

void script_pills_register(struct script_machine *machine, enum script_pill_id id, int is_on)
{
    if (is_on) {
        machine->soul.pills_registered = machine->soul.pills_registered | BIT(id);
    } else {
        machine->soul.pills_registered = machine->soul.pills_registered & ~BIT(id);
    }
}

void script_pills_register_all(struct script_machine *machine)
{
    machine->soul.pills_registered = machine->soul.pills_registered | ALL_ON_BUTTONS;
}

void script_pills_hide_at_once(struct script_machine *machine)
{
    int index;

    for (index = 0; index < SCRIPT_PILL_COUNT; index++) {
        machine->soul.pills[index].state = PILL_HIDDEN;
        machine->soul.pills[index].step = 0;
        machine->soul.pills[index].hold_ticks = 0;
    }
}

void script_pills_unregister_all(struct script_machine *machine)
{
    int index;

    machine->soul.pills_registered = 0;
    for (index = 0; index < SCRIPT_PILL_COUNT; index++) {
        if (index != SCRIPT_PILL_HOURGLASS) {
            machine->soul.pills[index].state = PILL_HIDDEN;
            machine->soul.pills[index].step = 0;
            machine->soul.pills[index].hold_ticks = 0;
        }
    }
}

void script_pills_effect_spawned(struct script_machine *machine, int effect_id, const char *name)
{
    int index;

    for (index = 0; index < PILL_EFFECT_COUNT; index++) {
        if (pill_effects[index].effect_id == effect_id) {
            machine->soul.pills_shown_by_effect = machine->soul.pills_shown_by_effect | BIT(pill_effects[index].pill);
            machine->soul.pill_effect_names[pill_effects[index].pill] = name;
        }
    }
}

void script_pills_effect_deleted(struct script_machine *machine, const char *name)
{
    int index;

    for (index = 0; index < SCRIPT_PILL_COUNT; index++) {
        const char *owner;

        owner = machine->soul.pill_effect_names[index];
        if (owner != NULL && strcmp(owner, name) == 0) {
            machine->soul.pill_effect_names[index] = NULL;
            machine->soul.pills_shown_by_effect = machine->soul.pills_shown_by_effect & ~BIT(index);
        }
    }
}

static enum pill_group current_group(const struct script_machine *machine)
{
    const struct script_soul *soul;

    soul = &machine->soul;
    if (script_machine_picture_is_hidden(machine)) {
        return GROUP_NONE;
    }
    if (machine->film_frame_is_on || machine->eyecatch_ticks_left > 0 || soul->is_leaving_view || (soul->is_on && soul->view_change_ticks_left > 0)) {
        return GROUP_NONE;
    }
    if (machine->pause_bit && machine->talk.phase != SCRIPT_TALK_CLOSED) {
        return GROUP_NONE;
    }
    if (soul->question_is_open || script_soul_is_joined_to_a_corpse(machine)) {
        return GROUP_NONE;
    }
    if (soul->is_on) {
        return machine->demo_soul_is_on || script_soul_the_boss_holds_the_view(soul) ? GROUP_DEMO : GROUP_GHOST;
    }
    if (!machine->pause_bit && machine->mode_byte == SCRIPT_MODE_NORMAL) {
        return GROUP_NORMAL;
    }
    if (script_soul_a_trick_plays_out_in_demo_mode(machine)) {
        return GROUP_DEMO_MODE_PLAY;
    }
    return GROUP_DEMO;
}

static int current_core_is_busy(const struct script_machine *machine)
{
    const struct script_soul *soul;

    soul = &machine->soul;
    return soul->active_object >= 0 && soul->active_object < machine->object_count && (machine->objects[soul->active_object].actor.busy_cores & (1 << soul->active_slot)) != 0;
}

static int both_ghosts_can_switch(const struct script_soul *soul)
{
    return (soul->pills_registered & BIT(SCRIPT_PILL_MISSILE)) != 0 && (soul->pills_registered & BIT(SCRIPT_PILL_CICEL)) != 0;
}

//* the button groups of func_0204fdc4 keep the other ghost's face in both worlds
static int the_switch_is_offered(const struct script_soul *soul, enum pill_group group)
{
    return both_ghosts_can_switch(soul) && (group == GROUP_NORMAL || (group == GROUP_GHOST && !soul->view_demo_is_on));
}

int script_pills_cancel_is_offered(const struct script_machine *machine)
{
    return machine->soul.cancel_is_offered && !machine->soul.is_on;
}

static int pill_is_wanted(const struct script_machine *machine, enum script_pill_id id, enum pill_group group)
{
    const struct script_soul *soul;
    int is_registered;

    soul = &machine->soul;
    if (soul->pills_shown_by_effect & BIT(id)) {
        return 1;
    }
    //* native Cancel is its own object in Back's place with Back's art, func_0204f340, and no button group hides it
    if (id == SCRIPT_PILL_BACK && script_pills_cancel_is_offered(machine)) {
        return 1;
    }
    is_registered = (soul->pills_registered & BIT(id)) != 0;
    if (script_exchange_is_on(machine)) {
        return (id == SCRIPT_PILL_EXCHANGE || id == SCRIPT_PILL_UNLOCK) && is_registered && group == GROUP_GHOST && script_exchange_offers_the_buttons(machine);
    }
    switch (id) {
    case SCRIPT_PILL_GHOST:
        return is_registered && group == GROUP_NORMAL && !soul->ghost_pill_is_held_out;
    case SCRIPT_PILL_TRICK:
        if (group == GROUP_GHOST) {
            return is_registered && !soul->trick_pill_is_held_out && script_soul_ghost_view_offers_a_trick(machine);
        }
        return is_registered && group == GROUP_NORMAL && soul->active_ghost != SCRIPT_GHOST_MISSILE && !soul->trick_pill_is_held_out && !current_core_is_busy(machine);
    case SCRIPT_PILL_NOTEBOOK:
        return is_registered && group == GROUP_NORMAL;
    case SCRIPT_PILL_BACK:
        return !soul->back_is_held_off && (is_registered || (soul->pills_registered & BIT(SCRIPT_PILL_GHOST)) != 0) && group == GROUP_GHOST && !soul->view_demo_is_on;
    case SCRIPT_PILL_HOURGLASS:
        return soul->rollback_is_on && group != GROUP_NONE && script_soul_fate_section_is_on(machine);
    case SCRIPT_PILL_JOWD:
        return is_registered && group == GROUP_NORMAL;
    case SCRIPT_PILL_MISSILE:
        return the_switch_is_offered(soul, group) && soul->active_ghost != SCRIPT_GHOST_MISSILE;
    case SCRIPT_PILL_CICEL:
        return the_switch_is_offered(soul, group) && soul->active_ghost == SCRIPT_GHOST_MISSILE;
    default:
        return 0;
    }
}

static int some_pill_is_leaving(const struct script_soul *soul)
{
    int index;

    for (index = 0; index < SCRIPT_PILL_COUNT; index++) {
        if (soul->pills[index].state == PILL_SLIDING_OUT || soul->pills[index].state == PILL_PRESSED || soul->pills[index].hold_ticks > 0) {
            return 1;
        }
    }
    return 0;
}

static void step_pill(struct script_pill *pill, int is_wanted, int may_slide_in)
{
    switch (pill->state) {
    case PILL_PRESSED:
        pill->press_ticks = pill->press_ticks + 1;
        if (pill->press_ticks >= SCRIPT_PILL_PRESS_TICKS) {
            pill->state = PILL_SHOWN;
        }
        break;
    case PILL_SHOWN:
        if (pill->hold_ticks > 0) {
            pill->hold_ticks = pill->hold_ticks - 1;
        } else if (!is_wanted) {
            pill->state = PILL_SLIDING_OUT;
            pill->step = SCRIPT_PILL_SLIDE_STEPS;
        }
        break;
    case PILL_SLIDING_IN:
        pill->step = pill->step + 1;
        if (!is_wanted) {
            pill->state = PILL_SLIDING_OUT;
        } else if (pill->step >= SCRIPT_PILL_SLIDE_STEPS) {
            pill->state = PILL_SHOWN;
        }
        break;
    case PILL_SLIDING_OUT:
        pill->step = pill->step - 1;
        if (pill->step <= 0) {
            pill->step = 0;
            pill->state = PILL_HIDDEN;
        }
        break;
    default:
        if (is_wanted && may_slide_in) {
            pill->state = PILL_SLIDING_IN;
            pill->step = 0;
        }
        break;
    }
}

static int pill_press_changes_the_view(const struct script_pill *pill)
{
    return pill->state == PILL_PRESSED;
}

void script_pills_step(struct script_machine *machine)
{
    struct script_soul *soul;
    enum pill_group group;
    int is_leaving;
    int index;
    int some_slid_in;
    int view_press_holds_the_others;
    int is_missiles;

    soul = &machine->soul;
    if (machine->mode_byte == SCRIPT_MODE_DEMO) {
        soul->demo_mode_was_on = 1;
    } else if (soul->demo_mode_was_on) {
        soul->demo_mode_was_on = 0;
        soul->a_trick_is_playing_out = 0;
    }
    group = current_group(machine);
    is_leaving = some_pill_is_leaving(soul);
    view_press_holds_the_others = pill_press_changes_the_view(&soul->pills[SCRIPT_PILL_GHOST]) || pill_press_changes_the_view(&soul->pills[SCRIPT_PILL_BACK]);
    if (is_leaving) {
        soul->pill_slide_in_wait = PILL_WAIT_BEFORE_SLIDE_IN;
    } else if (soul->pill_slide_in_wait > 0) {
        soul->pill_slide_in_wait = soul->pill_slide_in_wait - 1;
    }
    some_slid_in = 0;
    is_missiles = soul->active_ghost == SCRIPT_GHOST_MISSILE;
    for (index = 0; index < SCRIPT_PILL_COUNT; index++) {
        struct script_pill *pill;
        int was_hidden;
        int is_wanted;

        pill = &soul->pills[index];
        if (index == SCRIPT_PILL_BACK && soul->cancel_was_pressed && pill->state == PILL_PRESSED) {
            continue;
        }
        was_hidden = pill->state == PILL_HIDDEN;
        is_wanted = pill_is_wanted(machine, (enum script_pill_id)index, group) && (was_hidden || pill->is_missiles == is_missiles);
        step_pill(pill, is_wanted || (view_press_holds_the_others && pill->state == PILL_SHOWN), !is_leaving && soul->pill_slide_in_wait == 0);
        if (was_hidden && pill->state == PILL_SLIDING_IN) {
            pill->is_missiles = is_missiles;
            some_slid_in = 1;
        }
    }
    soul->pill_pulse_ticks = some_slid_in ? 0u : soul->pill_pulse_ticks + 1u;
}

void script_pills_press(struct script_machine *machine, enum script_pill_id id, int ticks_after_press)
{
    struct script_pill *pill;

    pill = &machine->soul.pills[id];
    if (pill->state != PILL_SHOWN) {
        return;
    }
    pill->state = PILL_PRESSED;
    pill->step = SCRIPT_PILL_SLIDE_STEPS;
    pill->press_ticks = 0;
    pill->hold_ticks = ticks_after_press;
}

int script_pills_is_sliding_in(const struct script_machine *machine, enum script_pill_id id)
{
    return machine->soul.pills[id].state == PILL_SLIDING_IN;
}

int script_pills_is_up(const struct script_machine *machine, enum script_pill_id id)
{
    return machine->soul.pills[id].state == PILL_SHOWN;
}

int script_pills_any_on_screen(const struct script_machine *machine)
{
    int index;

    for (index = 0; index < SCRIPT_PILL_COUNT; index++) {
        if (machine->soul.pills[index].state != PILL_HIDDEN) {
            return 1;
        }
    }
    return 0;
}

int script_pills_pause_is_offered(const struct script_machine *machine)
{
    enum pill_group group;

    group = current_group(machine);
    return group == GROUP_NORMAL || group == GROUP_DEMO_MODE_PLAY;
}

void script_pills_fill_view(const struct script_machine *machine, struct script_hud_view *view)
{
    int index;

    view->pulse_ticks = (int)machine->soul.pill_pulse_ticks;
    view->pause_is_offered = script_pills_pause_is_offered(machine);
    for (index = 0; index < SCRIPT_PILL_COUNT; index++) {
        const struct script_pill *pill;

        pill = &machine->soul.pills[index];
        view->pills[index].is_on_screen = pill->state != PILL_HIDDEN;
        view->pills[index].is_pressed = pill->state == PILL_PRESSED;
        view->pills[index].is_missiles = pill->is_missiles;
        view->pills[index].slide_step = pill->state == PILL_SHOWN || pill->state == PILL_PRESSED ? SCRIPT_PILL_SLIDE_STEPS : pill->step;
    }
}
