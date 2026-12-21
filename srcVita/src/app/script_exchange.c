#include <math.h>
#include <string.h>
#include "script_machine.h"

#define OUTLINE_TICKS 0x18
#define SWAP_CHAIN_TICKS 0x19
#define SWAP_SETTLE_TICKS 0x20
//* native func_020611b4 starts this wait again at each answer, so the pair can answer a tick apart
#define ANSWER_WAIT_TICKS 1
#define NO_OBJECT -1
#define ARC_TICKS 0x18
#define ARC_HALF_TURN 0x8000
#define ARC_FIRST_SPEED 0x1800
#define ARC_FLATNESS 0.75f
#define RING_LEVEL_FULL 31.0f
#define RADIANS_PER_ANGLE_UNIT (3.14159265f / 32768.0f)
#define RING_KIND_COUNT 27

static struct script_exchange *exchange_of(struct script_machine *machine)
{
    return &machine->soul.exchange;
}

static int object_is_known(const struct script_machine *machine, int object_index)
{
    return object_index >= 0 && object_index < machine->object_count;
}

static void end_the_link(struct script_machine *machine)
{
    struct script_exchange *exchange;

    exchange = exchange_of(machine);
    exchange->phase = SCRIPT_EXCHANGE_OFF;
    exchange->ticks = 0;
    exchange->root_object = NO_OBJECT;
    exchange->target_object = NO_OBJECT;
    exchange->scripts_answered = 0;
}

void script_exchange_reset(struct script_machine *machine)
{
    memset(exchange_of(machine), 0, sizeof(struct script_exchange));
    end_the_link(machine);
}

int script_exchange_is_on(const struct script_machine *machine)
{
    return machine->soul.exchange.phase != SCRIPT_EXCHANGE_OFF;
}

int script_exchange_holds_the_chain_out(const struct script_machine *machine)
{
    enum script_exchange_phase phase;

    phase = machine->soul.exchange.phase;
    return phase == SCRIPT_EXCHANGE_LINKED || phase == SCRIPT_EXCHANGE_PRESSED || phase == SCRIPT_EXCHANGE_ASKED;
}

//* native draws the chain as thin strands and leaves the flame out in soul states 5 and 7 (func_02060ae0)
int script_exchange_draws_the_strands(const struct script_machine *machine)
{
    return machine->soul.is_on && (script_exchange_holds_the_chain_out(machine) || (machine->soul.exchange.phase == SCRIPT_EXCHANGE_SETTLING && machine->soul.exchange.ticks < SWAP_CHAIN_TICKS));
}

//* native func_02034b14 gives both ends the active look, and func_02034ac4 paints them pale when the rings have closed
enum script_soul_look script_exchange_look(const struct script_machine *machine, int object_index)
{
    const struct script_exchange *exchange;

    exchange = &machine->soul.exchange;
    if (!script_exchange_draws_the_strands(machine) || (object_index != exchange->root_object && object_index != exchange->target_object)) {
        return SCRIPT_SOUL_LOOK_PLAIN;
    }
    return exchange->phase == SCRIPT_EXCHANGE_LINKED && exchange->ticks < OUTLINE_TICKS ? SCRIPT_SOUL_LOOK_ACTIVE : SCRIPT_SOUL_LOOK_LINKED;
}

int script_exchange_draws_the_core(const struct script_machine *machine, int object_index, int slot)
{
    const struct script_exchange *exchange;

    exchange = &machine->soul.exchange;
    if (!script_exchange_draws_the_strands(machine)) {
        return 0;
    }
    if (exchange->phase == SCRIPT_EXCHANGE_LINKED) {
        return (object_index == exchange->root_object && slot == exchange->root_slot) || (object_index == exchange->target_object && slot == exchange->target_slot);
    }
    return object_index == exchange->root_object || object_index == exchange->target_object;
}

//* native func_0205d844: half a turn round the midpoint, three quarters as deep as it is wide
static void place_on_the_arc(float from_x, float from_y, float to_x, float to_y, int tick, float *x, float *y)
{
    float middle_x;
    float middle_y;
    float reach;
    float first_angle;
    float along;
    float across;
    int slowing;
    int angle;

    slowing = (2 * ARC_HALF_TURN / ARC_TICKS - ARC_FIRST_SPEED) / ARC_TICKS;
    angle = (slowing * tick + ARC_FIRST_SPEED) * tick / 2;
    middle_x = (from_x + to_x) / 2.0f;
    middle_y = (from_y + to_y) / 2.0f;
    reach = sqrtf((from_x - middle_x) * (from_x - middle_x) + (from_y - middle_y) * (from_y - middle_y));
    first_angle = atan2f(from_y - middle_y, from_x - middle_x);
    along = cosf((float)angle * RADIANS_PER_ANGLE_UNIT) * reach;
    across = sinf((float)angle * RADIANS_PER_ANGLE_UNIT) * reach * ARC_FLATNESS;
    *x = middle_x + along * cosf(first_angle) - across * sinf(first_angle);
    *y = middle_y + along * sinf(first_angle) + across * cosf(first_angle);
}

//* native func_0201f110 and func_0201f138: it starts at half the mean speed and ends at one and a half times it
static float eased(float from, float to, int tick, int ticks)
{
    float along;

    along = (float)tick / (float)ticks;
    return from + (to - from) * (along + along * along) / 2.0f;
}

static void place_a_ring(const struct script_machine *machine, int object_index, int slot, int tick, int ticks, int is_opening, struct script_exchange_ring *ring)
{
    //* radii in DS pixels, from data_0209a1fc
    static const unsigned char radii[RING_KIND_COUNT][2] = { { 24, 36 }, { 16, 24 }, { 12, 18 }, { 36, 54 }, { 24, 36 }, { 24, 36 }, { 16, 24 }, { 16, 24 }, { 16, 24 }, { 36, 54 }, { 16, 24 }, { 12, 18 }, { 16, 24 }, { 12, 18 }, { 12, 18 }, { 12, 18 }, { 24, 36 }, { 48, 72 }, { 48, 72 }, { 16, 24 }, { 24, 36 }, { 24, 36 }, { 24, 36 }, { 16, 24 }, { 24, 36 }, { 16, 24 }, { 16, 24 } };
    int kind;

    if (!object_is_known(machine, object_index)) {
        return;
    }
    kind = machine->objects[object_index].actor.ring_kind;
    if (kind < 0 || kind >= RING_KIND_COUNT) {
        kind = RING_KIND_COUNT - 1;
    }
    script_soul_core_position(machine, object_index, slot, &ring->x, &ring->y);
    ring->radius = is_opening ? eased(radii[kind][0], radii[kind][1], tick, ticks) : eased(radii[kind][1], radii[kind][0], tick, ticks);
    ring->alpha = is_opening ? 1.0f : eased(RING_LEVEL_FULL, 0.0f, tick, ticks) / RING_LEVEL_FULL;
}

void script_exchange_report(struct script_machine *machine)
{
    struct script_exchange_picture picture;
    const struct script_exchange *exchange;
    int is_opening;

    if (machine->outputs->soul_exchange_changed == NULL) {
        return;
    }
    exchange = exchange_of(machine);
    memset(&picture, 0, sizeof(picture));
    picture.strands_are_out = script_exchange_draws_the_strands(machine);
    picture.cores_glow = picture.strands_are_out && (exchange->phase == SCRIPT_EXCHANGE_ASKED || exchange->phase == SCRIPT_EXCHANGE_SETTLING);
    if (picture.strands_are_out && !picture.cores_glow) {
        script_soul_core_position(machine, exchange->root_object, exchange->root_slot, &picture.x[0], &picture.y[0]);
        script_soul_core_position(machine, exchange->target_object, exchange->target_slot, &picture.x[1], &picture.y[1]);
    } else if (picture.strands_are_out) {
        picture.x[0] = exchange->swapped_root_x;
        picture.y[0] = exchange->swapped_root_y;
        picture.x[1] = exchange->swapped_target_x;
        picture.y[1] = exchange->swapped_target_y;
    }
    if (picture.strands_are_out && exchange->phase == SCRIPT_EXCHANGE_SETTLING) {
        float root_x;
        float root_y;
        float target_x;
        float target_y;

        script_soul_core_position(machine, exchange->root_object, exchange->root_slot, &root_x, &root_y);
        script_soul_core_position(machine, exchange->target_object, exchange->target_slot, &target_x, &target_y);
        place_on_the_arc(exchange->swapped_root_x, exchange->swapped_root_y, target_x, target_y, exchange->ticks, &picture.x[0], &picture.y[0]);
        place_on_the_arc(exchange->swapped_target_x, exchange->swapped_target_y, root_x, root_y, exchange->ticks, &picture.x[1], &picture.y[1]);
    }
    is_opening = exchange->phase == SCRIPT_EXCHANGE_SETTLING && exchange->ticks >= SWAP_CHAIN_TICKS;
    picture.rings_are_out = machine->soul.is_on && (is_opening || (exchange->phase == SCRIPT_EXCHANGE_LINKED && exchange->ticks < OUTLINE_TICKS));
    if (picture.rings_are_out) {
        int tick;
        int ticks;

        tick = is_opening ? exchange->ticks - SWAP_CHAIN_TICKS : exchange->ticks;
        ticks = is_opening ? SWAP_SETTLE_TICKS : OUTLINE_TICKS;
        place_a_ring(machine, exchange->root_object, exchange->root_slot, tick, ticks, is_opening, &picture.rings[0]);
        place_a_ring(machine, exchange->target_object, exchange->target_slot, tick, ticks, is_opening, &picture.rings[1]);
    }
    machine->outputs->soul_exchange_changed(&picture);
}

int script_exchange_offers_the_buttons(const struct script_machine *machine)
{
    return machine->soul.exchange.phase == SCRIPT_EXCHANGE_LINKED && machine->soul.exchange.ticks >= OUTLINE_TICKS;
}

static void tell_both_ends(struct script_machine *machine, const char *root_word, const char *target_word)
{
    const struct script_exchange *exchange;

    exchange = exchange_of(machine);
    if (object_is_known(machine, exchange->root_object)) {
        script_machine_send(machine, machine->objects[exchange->root_object].name, "EXCHANGE", root_word);
    }
    if (object_is_known(machine, exchange->target_object)) {
        script_machine_send(machine, machine->objects[exchange->target_object].name, "EXCHANGE", target_word);
    }
}

int script_exchange_link(struct script_machine *machine, int object_index, int slot)
{
    struct script_soul *soul;
    struct script_exchange *exchange;
    int shape;

    soul = &machine->soul;
    exchange = &soul->exchange;
    if (exchange->phase != SCRIPT_EXCHANGE_OFF || soul->active_ghost != SCRIPT_GHOST_MISSILE || !object_is_known(machine, soul->active_object) || !object_is_known(machine, object_index)) {
        return 0;
    }
    shape = machine->objects[soul->active_object].actor.shape;
    if (shape == 0 || machine->objects[object_index].actor.shape != shape) {
        return 0;
    }
    exchange->phase = SCRIPT_EXCHANGE_LINKED;
    exchange->ticks = 0;
    exchange->root_object = soul->active_object;
    exchange->root_slot = soul->active_slot;
    exchange->target_object = object_index;
    exchange->target_slot = slot;
    exchange->scripts_answered = 0;
    if (machine->outputs->marked != NULL) {
        machine->outputs->marked("exchange_linked", machine->objects[object_index].name);
    }
    tell_both_ends(machine, "CONNECTED", "CONNECTED");
    return 1;
}

void script_exchange_confirm(struct script_machine *machine)
{
    struct script_exchange *exchange;

    exchange = exchange_of(machine);
    if (exchange->phase != SCRIPT_EXCHANGE_LINKED) {
        return;
    }
    exchange->phase = SCRIPT_EXCHANGE_PRESSED;
    exchange->ticks = 0;
}

void script_exchange_cancel(struct script_machine *machine)
{
    if (exchange_of(machine)->phase != SCRIPT_EXCHANGE_LINKED) {
        return;
    }
    if (machine->outputs->marked != NULL) {
        machine->outputs->marked("exchange_cancelled", machine->objects[exchange_of(machine)->target_object].name);
    }
    tell_both_ends(machine, "CANCEL", "CANCEL");
    soul_chain_unlock(&machine->soul.chain);
    end_the_link(machine);
}

static void send_the_tutorial_clicks(struct script_machine *machine)
{
    struct script_exchange *exchange;
    int is_dragging;

    exchange = exchange_of(machine);
    if (!exchange->tutorial_is_on) {
        return;
    }
    is_dragging = machine->soul.tip_input_is_held;
    if (is_dragging && !exchange->tutorial_click_is_sent) {
        script_machine_send(machine, "*", "Exchange", "onClick");
        exchange->tutorial_click_is_sent = 1;
    } else if (!is_dragging && exchange->tutorial_click_is_sent) {
        script_machine_send(machine, "*", "Exchange", "onRelease");
        exchange->tutorial_click_is_sent = 0;
    }
}

void script_exchange_step(struct script_machine *machine)
{
    struct script_exchange *exchange;

    exchange = exchange_of(machine);
    send_the_tutorial_clicks(machine);
    if (exchange->phase == SCRIPT_EXCHANGE_OFF) {
        return;
    }
    if (!machine->soul.is_on || machine->soul.active_ghost != SCRIPT_GHOST_MISSILE || !object_is_known(machine, exchange->root_object) || !object_is_known(machine, exchange->target_object)) {
        if (exchange->phase == SCRIPT_EXCHANGE_SETTLING) {
            exchange->swaps_done = exchange->swaps_done + 1;
            script_hints_player_did(machine, SCRIPT_ROUTE_SWAP, NULL);
        }
        end_the_link(machine);
        return;
    }
    switch (exchange->phase) {
    case SCRIPT_EXCHANGE_LINKED:
        if (exchange->ticks < OUTLINE_TICKS) {
            exchange->ticks = exchange->ticks + 1;
        }
        break;
    case SCRIPT_EXCHANGE_PRESSED:
        exchange->phase = SCRIPT_EXCHANGE_ASKED;
        exchange->scripts_answered = 0;
        if (machine->outputs->marked != NULL) {
            machine->outputs->marked("exchange", machine->objects[exchange->target_object].name);
        }
        script_soul_core_position(machine, exchange->root_object, exchange->root_slot, &exchange->swapped_root_x, &exchange->swapped_root_y);
        script_soul_core_position(machine, exchange->target_object, exchange->target_slot, &exchange->swapped_target_x, &exchange->swapped_target_y);
        tell_both_ends(machine, "ROOT", "TARGET");
        script_motion_hard_hide(&machine->objects[exchange->root_object].actor);
        script_motion_hard_hide(&machine->objects[exchange->target_object].actor);
        break;
    case SCRIPT_EXCHANGE_ASKED:
        if (exchange->ticks > 0) {
            exchange->ticks = exchange->ticks - 1;
        } else if (exchange->scripts_answered) {
            exchange->phase = SCRIPT_EXCHANGE_SETTLING;
        }
        break;
    case SCRIPT_EXCHANGE_SETTLING:
        exchange->ticks = exchange->ticks + 1;
        if (exchange->ticks >= SWAP_CHAIN_TICKS + SWAP_SETTLE_TICKS) {
            exchange->swaps_done = exchange->swaps_done + 1;
            script_hints_player_did(machine, SCRIPT_ROUTE_SWAP, NULL);
            end_the_link(machine);
        }
        break;
    default:
        break;
    }
}

void script_exchange_note_core(struct script_machine *machine, int is_target, int object_index, int slot)
{
    struct script_exchange *exchange;

    exchange = exchange_of(machine);
    if (exchange->phase != SCRIPT_EXCHANGE_ASKED && exchange->phase != SCRIPT_EXCHANGE_LINKED) {
        return;
    }
    if (exchange->phase == SCRIPT_EXCHANGE_ASKED) {
        exchange->scripts_answered = 1;
        exchange->ticks = ANSWER_WAIT_TICKS;
    }
    if (is_target) {
        exchange->target_object = object_index;
        exchange->target_slot = slot;
    } else {
        exchange->root_object = object_index;
        exchange->root_slot = slot;
    }
}

void script_exchange_run_command(struct script_machine *machine, const char *arg)
{
    struct script_exchange *exchange;

    exchange = exchange_of(machine);
    if (strcmp(arg, "TutoStart") == 0) {
        exchange->tutorial_is_on = 1;
        exchange->tutorial_click_is_sent = 0;
    } else if (strcmp(arg, "TutoEnd") == 0) {
        exchange->tutorial_is_on = 0;
    }
}
