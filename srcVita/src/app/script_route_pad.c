#include <math.h>
#include <string.h>
#include "script_machine.h"
#include "script_narration.h"
#include "script_route.h"
#include "script_route_pad.h"
#include "stick_aim.h"

#define TICKS_TO_READ_A_PAGE 120u
#define TICKS_BEFORE_A_RETRY 60u
#define TICKS_TO_READ_A_CHOICE 60u
#define TICKS_BETWEEN_PRESSES 30u
#define TICKS_BETWEEN_CURSOR_MOVES 6u
#define FRAMES_TO_READ_A_QUESTION 60u
#define TIP_IS_ON_THE_CORE_DS_PIXELS 0.5f

void script_route_pad_reset(struct script_route_pad *pad)
{
    memset(pad, 0, sizeof(*pad));
}

static int pad_may_press(const struct script_route_pad *pad, const struct script_machine *machine, unsigned int gap)
{
    return !pad->has_pressed || machine->tick - pad->last_press_at >= gap;
}

static void press(struct script_route_pad *pad, const struct script_machine *machine, struct input_state *frame, unsigned int button)
{
    frame->pressed = frame->pressed | button;
    pad->has_pressed = 1;
    pad->last_press_at = machine->tick;
}

static int a_page_holds_the_player(const struct script_machine *machine)
{
    return (machine->talk.phase != SCRIPT_TALK_CLOSED && script_talk_wants_a_press(machine)) || script_narration_wants_a_press(&machine->narration);
}

static int read_the_page(struct script_route_pad *pad, const struct script_machine *machine, struct input_state *frame)
{
    if (!a_page_holds_the_player(machine)) {
        pad->page_was_waiting = 0;
        return 0;
    }
    if (!script_soul_page_wants_a_press(machine)) {
        pad->page_was_waiting = 0;
        return 1;
    }
    if (pad->reads_at_once) {
        press(pad, machine, frame, INPUT_CROSS);
        pad->page_was_waiting = 0;
        return 1;
    }
    if (!pad->page_was_waiting) {
        pad->page_was_waiting = 1;
        pad->page_ready_at = machine->tick;
    }
    if (machine->tick - pad->page_ready_at >= TICKS_TO_READ_A_PAGE) {
        press(pad, machine, frame, INPUT_CROSS);
        pad->page_was_waiting = 0;
    }
    return 1;
}

static int answer_yes_to_the_question(struct script_route_pad *pad, const struct script_machine *machine, struct input_state *frame)
{
    if (!machine->soul.question_is_open) {
        pad->question_frames = 0;
        return 0;
    }
    if (pad->question_frames < FRAMES_TO_READ_A_QUESTION) {
        pad->question_frames = pad->question_frames + 1;
        return 1;
    }
    if (machine->soul.question_cursor != SCRIPT_QUESTION_OPTION_YES) {
        frame->pressed = frame->pressed | INPUT_LEFT;
    } else {
        frame->pressed = frame->pressed | INPUT_CROSS;
    }
    return 1;
}

static int retry_the_game_over(struct script_route_pad *pad, const struct script_machine *machine, struct input_state *frame)
{
    if (!script_soul_game_over_waits(machine)) {
        pad->game_over_was_waiting = 0;
        return 0;
    }
    if (!pad->game_over_was_waiting) {
        pad->game_over_was_waiting = 1;
        pad->game_over_since = machine->tick;
    }
    if (machine->tick - pad->game_over_since >= TICKS_BEFORE_A_RETRY && pad_may_press(pad, machine, TICKS_BETWEEN_PRESSES)) {
        press(pad, machine, frame, INPUT_CROSS);
    }
    return 1;
}

static int press_the_rewind_button(struct script_route_pad *pad, const struct script_machine *machine, struct input_state *frame)
{
    if (!script_soul_rewind_button_waits(machine)) {
        return 0;
    }
    if (pad_may_press(pad, machine, TICKS_BETWEEN_PRESSES)) {
        press(pad, machine, frame, INPUT_CROSS);
    }
    return 1;
}

static int route_step_chooses(const struct script_machine *machine, int *panel)
{
    const struct script_route_step *step;

    step = script_soul_route_step(machine);
    if (step == NULL || step->action != SCRIPT_ROUTE_CHOOSE) {
        return 0;
    }
    *panel = script_choice_find(machine, step->object);
    return *panel != SCRIPT_CHOICE_NONE;
}

static int choose_a_panel(struct script_route_pad *pad, const struct script_machine *machine, struct input_state *frame)
{
    int wanted;

    if (!machine->choice.is_open) {
        pad->choice_was_open = 0;
        return 0;
    }
    if (!pad->choice_was_open) {
        pad->choice_was_open = 1;
        pad->choice_seen_at = machine->tick;
    }
    if (machine->tick - pad->choice_seen_at < TICKS_TO_READ_A_CHOICE) {
        return 1;
    }
    if (route_step_chooses(machine, &wanted)) {
        if (!script_soul_route_step_has_begun(machine)) {
            return 1;
        }
    } else {
        wanted = script_choice_first_unseen(machine);
    }
    if (wanted == SCRIPT_CHOICE_CANCEL) {
        if (pad_may_press(pad, machine, TICKS_BETWEEN_PRESSES)) {
            press(pad, machine, frame, INPUT_CIRCLE);
        }
        return 1;
    }
    if (wanted == SCRIPT_CHOICE_NONE) {
        return 1;
    }
    if (machine->choice.cursor != wanted) {
        if (pad_may_press(pad, machine, TICKS_BETWEEN_CURSOR_MOVES)) {
            press(pad, machine, frame, INPUT_DOWN);
        }
        return 1;
    }
    if (pad_may_press(pad, machine, TICKS_BETWEEN_PRESSES)) {
        press(pad, machine, frame, INPUT_CROSS);
    }
    return 1;
}

static void push_the_stick_toward(const struct script_machine *machine, int target, int slot, struct input_state *frame)
{
    float core_x;
    float core_y;
    float along_x;
    float along_y;
    float length;

    if (!machine->soul.is_on || target == SCRIPT_NO_OBJECT || !script_soul_route_hop_aim(machine, target, slot, &core_x, &core_y)) {
        return;
    }
    along_x = core_x - machine->soul.tip_x;
    along_y = core_y - machine->soul.tip_y;
    length = sqrtf(along_x * along_x + along_y * along_y);
    if (length < TIP_IS_ON_THE_CORE_DS_PIXELS) {
        return;
    }
    frame->stick_x = along_x / length * STICK_AXIS_FOR_FULL_SPEED;
    frame->stick_y = along_y / length * STICK_AXIS_FOR_FULL_SPEED;
}

static void push_the_stick_toward_the_next_core(const struct script_machine *machine, const struct script_route_step *step, struct input_state *frame)
{
    push_the_stick_toward(machine, script_machine_index_of_object(machine, step->object), step->slot, frame);
}

static void open_the_ghost_view(struct script_route_pad *pad, const struct script_machine *machine, struct input_state *frame)
{
    if (script_pills_is_up(machine, SCRIPT_PILL_GHOST) && pad_may_press(pad, machine, TICKS_BETWEEN_PRESSES)) {
        press(pad, machine, frame, INPUT_L);
    }
}

static void reach_for_the_dead_talk(struct script_route_pad *pad, const struct script_machine *machine, const struct script_route_step *step, struct input_state *frame)
{
    int target;

    target = script_soul_route_dead_talk_core(machine, step);
    if (target == SCRIPT_NO_OBJECT || machine->soul.active_object == target || machine->soul.corpse_object == target || machine->soul.drag_is_a_reach || machine->soul.dead_talk_is_on) {
        return;
    }
    if (pad->core_left_for_the_dead_talk == NULL && machine->soul.active_object != SCRIPT_NO_OBJECT) {
        pad->core_left_for_the_dead_talk = machine->objects[machine->soul.active_object].name;
    }
    if (machine->soul.is_on) {
        push_the_stick_toward(machine, target, 0, frame);
        return;
    }
    pad->opened_the_view_for_the_dead_talk = 1;
    open_the_ghost_view(pad, machine, frame);
}

static int the_soul_can_go_back_to(const struct script_machine *machine, int core)
{
    int hop_object;
    int hop_slot;

    return core != SCRIPT_NO_OBJECT && machine->soul.active_object != core && (!machine->soul.is_on || script_soul_route_hop(machine, core, 0, &hop_object, &hop_slot));
}

static int walk_back_from_the_dead_talk(struct script_route_pad *pad, const struct script_machine *machine, struct input_state *frame)
{
    int core;

    if (pad->core_left_for_the_dead_talk == NULL && !pad->opened_the_view_for_the_dead_talk) {
        return 0;
    }
    if (machine->soul.dead_talk_is_on || machine->soul.drag_is_a_reach) {
        return 1;
    }
    core = pad->core_left_for_the_dead_talk != NULL ? script_machine_index_of_object(machine, pad->core_left_for_the_dead_talk) : SCRIPT_NO_OBJECT;
    if (the_soul_can_go_back_to(machine, core)) {
        if (machine->soul.is_on) {
            push_the_stick_toward(machine, core, 0, frame);
        } else {
            pad->opened_the_view_for_the_dead_talk = 1;
            open_the_ghost_view(pad, machine, frame);
        }
        return 1;
    }
    pad->core_left_for_the_dead_talk = NULL;
    if (!pad->opened_the_view_for_the_dead_talk || !machine->soul.is_on) {
        pad->opened_the_view_for_the_dead_talk = 0;
        return 0;
    }
    if (script_pills_is_up(machine, SCRIPT_PILL_BACK) && pad_may_press(pad, machine, TICKS_BETWEEN_PRESSES)) {
        press(pad, machine, frame, INPUT_CIRCLE);
    }
    return 1;
}

static int a_character_pill_is_up(const struct script_machine *machine)
{
    return script_pills_is_up(machine, SCRIPT_PILL_JOWD) || script_pills_is_up(machine, SCRIPT_PILL_MISSILE) || script_pills_is_up(machine, SCRIPT_PILL_CICEL);
}

static void answer_the_phone_book(struct script_route_pad *pad, const struct script_machine *machine, const struct script_route_step *step, struct input_state *frame)
{
    int wanted;

    if (!script_phone_book_takes_input(machine)) {
        return;
    }
    if (step->action == SCRIPT_ROUTE_PHONE_STAY && !machine->phone_book.is_traced) {
        if (pad_may_press(pad, machine, TICKS_BETWEEN_PRESSES)) {
            press(pad, machine, frame, INPUT_CIRCLE);
        }
        return;
    }
    if (machine->phone_book.is_traced) {
        wanted = step->action == SCRIPT_ROUTE_PHONE_STAY ? SCRIPT_PHONE_TRACE_STAY_HERE : SCRIPT_PHONE_TRACE_GO_THERE;
    } else {
        wanted = step->slot == 0 ? machine->phone_book.cursor : script_phone_book_index_of(machine, step->slot);
    }
    if (wanted < 0) {
        return;
    }
    if (wanted != machine->phone_book.cursor) {
        if (pad_may_press(pad, machine, TICKS_BETWEEN_CURSOR_MOVES)) {
            press(pad, machine, frame, machine->phone_book.is_traced && wanted < machine->phone_book.cursor ? INPUT_UP : INPUT_DOWN);
        }
        return;
    }
    if (pad_may_press(pad, machine, TICKS_BETWEEN_PRESSES)) {
        press(pad, machine, frame, INPUT_CROSS);
    }
}

static void play_the_route_step(struct script_route_pad *pad, const struct script_machine *machine, struct input_state *frame)
{
    const struct script_route_step *step;
    int group;

    step = script_soul_route_step(machine);
    if ((step == NULL || step->action != SCRIPT_ROUTE_DEAD_TALK) && walk_back_from_the_dead_talk(pad, machine, frame)) {
        return;
    }
    if (step == NULL || !script_soul_route_step_has_begun(machine)) {
        return;
    }
    switch (step->action) {
    case SCRIPT_ROUTE_MOVE:
        push_the_stick_toward_the_next_core(machine, step, frame);
        break;
    case SCRIPT_ROUTE_TRICK:
        if (script_pills_is_up(machine, SCRIPT_PILL_TRICK) && pad_may_press(pad, machine, TICKS_BETWEEN_PRESSES)) {
            press(pad, machine, frame, INPUT_CROSS);
        }
        break;
    case SCRIPT_ROUTE_TOUCH:
        if (pad_may_press(pad, machine, TICKS_BETWEEN_PRESSES)) {
            press(pad, machine, frame, INPUT_CROSS);
        }
        break;
    case SCRIPT_ROUTE_GHOST_ON:
        if (script_pills_is_up(machine, SCRIPT_PILL_GHOST) && script_soul_route_wait_reaches(machine, step->wait) && pad_may_press(pad, machine, TICKS_BETWEEN_PRESSES)) {
            press(pad, machine, frame, INPUT_L);
        }
        break;
    case SCRIPT_ROUTE_GHOST_OFF:
        if (machine->soul.is_on && script_pills_is_up(machine, SCRIPT_PILL_BACK) && pad_may_press(pad, machine, TICKS_BETWEEN_PRESSES)) {
            press(pad, machine, frame, INPUT_CIRCLE);
        }
        break;
    case SCRIPT_ROUTE_TAP_BALLOON:
        group = script_soul_route_balloon_group(machine, step->object);
        if (group != 0 && pad_may_press(pad, machine, TICKS_BETWEEN_PRESSES)) {
            press(pad, machine, frame, group == SCRIPT_TAP_GROUP_RIGHT ? INPUT_SQUARE : INPUT_TRIANGLE);
        }
        break;
    case SCRIPT_ROUTE_SWAP:
        if (!script_exchange_is_on(machine)) {
            push_the_stick_toward_the_next_core(machine, step, frame);
        } else if (script_pills_is_up(machine, SCRIPT_PILL_EXCHANGE) && pad_may_press(pad, machine, TICKS_BETWEEN_PRESSES)) {
            press(pad, machine, frame, INPUT_CROSS);
        }
        break;
    case SCRIPT_ROUTE_PHONE_CALL:
    case SCRIPT_ROUTE_PHONE_STAY:
        answer_the_phone_book(pad, machine, step, frame);
        break;
    case SCRIPT_ROUTE_DEAD_TALK:
        reach_for_the_dead_talk(pad, machine, step, frame);
        break;
    case SCRIPT_ROUTE_CHARACTER:
        if (a_character_pill_is_up(machine) && pad_may_press(pad, machine, TICKS_BETWEEN_PRESSES)) {
            press(pad, machine, frame, INPUT_TRIANGLE);
        }
        break;
    default:
        break;
    }
}

static int scroll_the_camera(const struct script_machine *machine, struct input_state *frame)
{
    const struct script_route_step *step;
    int push_x;
    int push_y;

    step = script_soul_route_step(machine);
    if (step == NULL || step->action != SCRIPT_ROUTE_CAMERA || !script_soul_route_step_has_begun(machine)) {
        return 0;
    }
    if (machine->soul.camera_tutorial_is_on) {
        frame->held = frame->held | INPUT_RIGHT;
        return 1;
    }
    if (!script_soul_route_camera_push(machine, &push_x, &push_y)) {
        return 0;
    }
    frame->held = frame->held | (push_x < 0 ? INPUT_LEFT : (push_x > 0 ? INPUT_RIGHT : 0u)) | (push_y < 0 ? INPUT_UP : (push_y > 0 ? INPUT_DOWN : 0u));
    return 1;
}

void script_route_pad_frame(struct script_route_pad *pad, const struct script_machine *machine, struct input_state *frame)
{
    memset(frame, 0, sizeof(*frame));
    if (answer_yes_to_the_question(pad, machine, frame)) {
        return;
    }
    if (scroll_the_camera(machine, frame)) {
        return;
    }
    if (press_the_rewind_button(pad, machine, frame)) {
        return;
    }
    if (read_the_page(pad, machine, frame)) {
        return;
    }
    if (retry_the_game_over(pad, machine, frame)) {
        return;
    }
    if (choose_a_panel(pad, machine, frame)) {
        return;
    }
    play_the_route_step(pad, machine, frame);
}
