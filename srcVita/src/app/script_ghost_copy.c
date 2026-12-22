#include "script_classes.h"
#include "script_machine.h"

#define GHOST_COPY_FADE_IN_TICKS 60
#define GHOST_COPY_MOMENT_TICKS 45
#define GHOST_COPY_FALL_TICKS 100
#define GHOST_COPY_HOLD_BEFORE_VANISHING 60
#define GHOST_COPY_VANISH_TICKS 100

static void script_ghost_copy_fade_out(struct script_ghost_copy *copy)
{
    copy->hold_ticks = 0;
    copy->fall_ticks = GHOST_COPY_HOLD_BEFORE_VANISHING;
    copy->vanishes = 1;
    copy->is_fading_in = 0;
    copy->vanish_ticks = 0;
}

static void show_copies_for_a_moment(struct script_machine *machine, int with_the_hidden_ones)
{
    int index;

    for (index = 0; index < machine->object_count; index++) {
        struct script_ghost_copy *copy;

        copy = &machine->objects[index].actor.ghost_copy;
        if (!copy->exists || copy->is_gone || copy->vanishes || (copy->level <= 0 && !with_the_hidden_ones)) {
            continue;
        }
        copy->hold_ticks = GHOST_COPY_MOMENT_TICKS;
        copy->fall_ticks = 0;
        copy->is_fading_in = 0;
        copy->level = SCRIPT_GHOST_COPY_LEVEL_FULL;
    }
}

void script_ghost_copies_show_for_a_moment(struct script_machine *machine)
{
    show_copies_for_a_moment(machine, 1);
}

//* native func_020117a8 with 0 starts the fade only for the copies that still show
void script_ghost_copies_fade_the_shown_ones(struct script_machine *machine)
{
    show_copies_for_a_moment(machine, 0);
}

int script_ghost_copy_shown_level(const struct script_ghost_copy *copy)
{
    if (!copy->exists) {
        return -1;
    }
    return copy->is_gone ? 0 : copy->level;
}

int script_ghost_start_core_glows(const struct script_actor *actor)
{
    return actor->exists && script_class_is_soul_start(actor->class_id) && script_ghost_copy_shown_level(&actor->ghost_copy) > 0;
}

static void make_the_copy(struct script_ghost_copy *copy)
{
    copy->exists = 1;
    copy->is_gone = 0;
    copy->level = SCRIPT_GHOST_COPY_LEVEL_FULL;
    copy->was_visible = 1;
}

static void step_the_copy(struct script_ghost_copy *copy, int source_is_visible, int world_is_paused)
{
    if (!copy->exists || copy->is_gone) {
        return;
    }
    if (!source_is_visible) {
        copy->was_visible = 0;
        copy->level = 0;
        return;
    }
    if (!copy->was_visible) {
        copy->was_visible = 1;
        copy->is_fading_in = 1;
        copy->fade_in_ticks = 0;
    }
    if (copy->is_fading_in) {
        copy->level = copy->fade_in_ticks * SCRIPT_GHOST_COPY_LEVEL_FULL / GHOST_COPY_FADE_IN_TICKS;
        copy->fade_in_ticks = copy->fade_in_ticks + 1;
        if (copy->level > SCRIPT_GHOST_COPY_LEVEL_FULL) {
            copy->level = SCRIPT_GHOST_COPY_LEVEL_FULL;
            copy->is_fading_in = 0;
        }
        return;
    }
    if (world_is_paused && !copy->vanishes) {
        return;
    }
    if (copy->hold_ticks > 0) {
        copy->hold_ticks = copy->hold_ticks - 1;
        if (copy->hold_ticks <= 0) {
            copy->fall_ticks = GHOST_COPY_FALL_TICKS;
        }
    }
    if (copy->fall_ticks > 0) {
        copy->fall_ticks = copy->fall_ticks - 1;
        if (copy->fall_ticks <= 0) {
            if (copy->vanishes) {
                copy->vanish_ticks = GHOST_COPY_VANISH_TICKS;
            } else {
                copy->level = 0;
            }
            return;
        }
        if (!copy->vanishes) {
            copy->level = SCRIPT_GHOST_COPY_LEVEL_FULL * copy->fall_ticks / GHOST_COPY_FALL_TICKS;
        }
    }
    if (copy->vanish_ticks != 0) {
        copy->level = SCRIPT_GHOST_COPY_LEVEL_FULL * copy->vanish_ticks / GHOST_COPY_VANISH_TICKS;
        copy->vanish_ticks = copy->vanish_ticks - 1;
        if (copy->vanish_ticks <= 0) {
            copy->is_gone = 1;
            copy->level = 0;
        }
    }
}

static void fade_out_every_past_dead_copy(struct script_machine *machine)
{
    int index;

    for (index = 0; index < machine->object_count; index++) {
        struct script_actor *actor;

        actor = &machine->objects[index].actor;
        if (script_class_is_past_dead(actor->class_id) && actor->ghost_copy.exists && !actor->ghost_copy.is_gone) {
            script_ghost_copy_fade_out(&actor->ghost_copy);
        }
    }
}

static void retire_the_copy(struct script_ghost_copy *copy)
{
    copy->exists = 1;
    copy->is_gone = 1;
    copy->level = 0;
}

enum soul_place {
    SOUL_NOWHERE,
    SOUL_ON_A_START_CORE,
    SOUL_ELSEWHERE
};

static enum soul_place where_the_soul_is(const struct script_machine *machine)
{
    int index;

    index = machine->soul.active_object;
    if (index < 0 || index >= machine->object_count || !machine->objects[index].actor.exists) {
        if (machine->soul_core_kept_for_the_retry[0] != '\0') {
            index = script_machine_index_of_object(machine, machine->soul_core_kept_for_the_retry);
            if (index >= 0 && machine->objects[index].actor.exists) {
                return script_class_is_soul_start(machine->objects[index].actor.class_id) ? SOUL_ON_A_START_CORE : SOUL_ELSEWHERE;
            }
        }
        return SOUL_NOWHERE;
    }
    return script_class_is_soul_start(machine->objects[index].actor.class_id) ? SOUL_ON_A_START_CORE : SOUL_ELSEWHERE;
}

static int soul_is_on_start_core(const struct script_machine *machine, int index)
{
    int ghost;

    if (machine->soul.active_object == index) {
        return 1;
    }
    for (ghost = 0; ghost < SCRIPT_GHOST_COUNT; ghost++) {
        if (machine->soul.ghost_core_objects[ghost] == index) {
            return 1;
        }
    }
    return 0;
}

//* native func_020538a4 creates the start-core effect on its first visible frame with an enabled core 0, before op 0x9c runs
static void watch_the_soul_leave_its_start(struct script_machine *machine, int index, enum soul_place soul_place)
{
    struct script_actor *actor;
    int soul_is_here;

    actor = &machine->objects[index].actor;
    soul_is_here = soul_is_on_start_core(machine, index);
    if (!actor->ghost_copy.exists) {
        if (!actor->is_visible || (actor->has_table && !actor->has_core) || (actor->disabled_cores & 1) != 0) {
            return;
        }
        if (machine->film_frame_is_on || soul_place == SOUL_ELSEWHERE) {
            retire_the_copy(&actor->ghost_copy);
            return;
        }
        make_the_copy(&actor->ghost_copy);
    } else if (!actor->ghost_copy.is_gone) {
        if (machine->film_frame_is_on) {
            retire_the_copy(&actor->ghost_copy);
            return;
        }
        if (soul_place == SOUL_ELSEWHERE && !actor->ghost_copy.held_the_soul && !actor->ghost_copy.vanishes) {
            retire_the_copy(&actor->ghost_copy);
            return;
        }
    }
    if (soul_is_here) {
        actor->ghost_copy.held_the_soul = 1;
        return;
    }
    if (actor->ghost_copy.held_the_soul && !actor->ghost_copy.is_gone) {
        actor->ghost_copy.held_the_soul = 0;
        script_ghost_copy_fade_out(&actor->ghost_copy);
        fade_out_every_past_dead_copy(machine);
    }
}

//* native func_02053dd4 creates the body copy on its first visible frame, without waiting for op 0x9c
static void place_a_past_dead_copy(struct script_machine *machine, struct script_actor *actor, enum soul_place soul_place)
{
    if (actor->ghost_copy.exists) {
        if (!actor->ghost_copy.is_gone && (machine->film_frame_is_on || (soul_place == SOUL_ELSEWHERE && !actor->ghost_copy.vanishes))) {
            retire_the_copy(&actor->ghost_copy);
        }
        return;
    }
    if (!actor->is_visible) {
        return;
    }
    if (machine->film_frame_is_on || soul_place == SOUL_ELSEWHERE) {
        retire_the_copy(&actor->ghost_copy);
    } else {
        make_the_copy(&actor->ghost_copy);
    }
}

void script_ghost_copies_update(struct script_machine *machine)
{
    enum soul_place soul_place;
    int index;

    if (machine->game_start_at >= 0) {
        return;
    }
    soul_place = where_the_soul_is(machine);
    for (index = 0; index < machine->object_count; index++) {
        struct script_actor *actor;

        actor = &machine->objects[index].actor;
        if (actor->exists && script_class_is_soul_start(actor->class_id)) {
            watch_the_soul_leave_its_start(machine, index, soul_place);
        }
    }
    for (index = 0; index < machine->object_count; index++) {
        struct script_actor *actor;

        actor = &machine->objects[index].actor;
        if (actor->exists && script_class_is_past_dead(actor->class_id)) {
            place_a_past_dead_copy(machine, actor, soul_place);
        }
    }
    for (index = 0; index < machine->object_count; index++) {
        struct script_actor *actor;

        actor = &machine->objects[index].actor;
        if (actor->exists) {
            step_the_copy(&actor->ghost_copy, actor->is_visible, machine->pause_bit);
        }
    }
}
