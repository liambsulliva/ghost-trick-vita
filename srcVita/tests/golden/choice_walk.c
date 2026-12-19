#include <signal.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "game_save.h"
#include "input.h"
#include "script_input.h"
#include "script_machine.h"
#include "script_narration.h"
#include "script_route.h"
#include "script_route_pad.h"
#include "script_tables.h"
#include "stick_aim.h"

//* plays the baked route, and at every point a player can act also plays each other input and checks that the scene still ends

#define PATH_MOST 512
#define VISIT_MOST 1024
#define WORKERS_MOST 64
#define HOP_TARGET_MOST 24
#define SECOND_INPUT_COUNT 6
#define SECOND_DELAY_COUNT 3
#define STALL_TICKS 4000u
#define TICKS_THE_ROUTE_GETS_ALONE 9000u
#define IDLE_TICKS_BEFORE_HELP 120u
#define PAGE_READ_TICKS 12u
#define EXPLORE_TICKS 45000u
#define LOCKED_AFTER_TICKS 15000u
#define TICKS_BEFORE_PASSING_A_STEP 900u
#define ATTEMPT_TICKS_MOST 400000u
#define CHILD_SECONDS_MOST 20
#define RETRIES_MOST 3
#define STATE_EVERY_TICKS 8u
#define BRANCH_STATE_MOST 3000
#define STATE_TABLE_SIZE (1u << 25)
#define UNSOLVED_MOST 8192
#define WAIT_TICKS 900
#define MASH_TICKS 420
#define FNV_START 2166136261u
#define FNV_PRIME 16777619u

enum outcome {
    OUTCOME_ROUTE_FINISHED,
    OUTCOME_RETRIED,
    OUTCOME_EXPLORED,
    OUTCOME_NEW_EXIT,
    OUTCOME_STORY_KEPT,
    OUTCOME_EARLY_MARK,
    OUTCOME_ROLLBACK_OFFERED,
    OUTCOME_UNSOLVED,
    OUTCOME_LOCKED,
    OUTCOME_CRASHED,
    OUTCOME_COUNT
};

static const char *const outcome_names[OUTCOME_COUNT] = { "finished", "retried", "explored", "new_exit", "story_kept", "early_mark", "rollback_offered", "unsolved", "locked", "crashed" };

struct visit {
    char script[SCRIPT_SOURCE_NAME_MAX];
    char next[SCRIPT_SOURCE_NAME_MAX];
    unsigned int began_at;
    unsigned int ended_at;
    int first_step;
    int chapter_mark;
    unsigned char game_flags[SCRIPT_FLAG_BYTES];
    struct game_save save;
};

struct unsolved_branch {
    char row[900];
    int state_count;
    int can_end;
    int was_spread;
    unsigned long long states[BRANCH_STATE_MOST];
};

struct child_report {
    int unsolved_index;
    enum outcome outcome;
    char exit_script[SCRIPT_SOURCE_NAME_MAX];
    char detail[1400];
    unsigned int ticks;
    int retries;
};

struct action {
    char name[96];
    unsigned int button;
    int hop_object;
    int hop_slot;
    int wants_trick;
    int panel;
    int wait_ticks;
    int second_after;
    unsigned int second_button;
    unsigned int mash_seed;
    int skips_movie;
    int resumes_the_save;
    int goes_on;
};

static struct script_machine machine;
static struct script_machine kept_machine;
static struct script_machine plain_machine;
static struct script_machine fresh_machine;
static struct script_input pad_input;
static struct script_route_pad route_pad;
static struct script_tables tables;
static struct script_cue_list cue_lists[SCRIPT_SOURCE_MAX];
static struct script_talk_book talk_book;
static struct visit visits[VISIT_MOST];
static int visit_count;
static int visit_now = -1;
static int is_recording_visits;
static int an_exit_was_seen;
static unsigned char game_flags_at_the_exit[SCRIPT_FLAG_BYTES];
static int chapter_mark_at_the_exit;
static int a_step_failed;
static int steps_done;
static unsigned int last_tick_a_step_was_done;
static int is_a_child;
static char script_now[SCRIPT_SOURCE_NAME_MAX];
static struct child_report *report;
static const char *scripts_folder;
static unsigned int stride = 60;
static int shards = 1;
static int seconds_most;
static int walks_every_visit;
static time_t started_at;
static int workers = 8;
static int walks_pairs;
static int walks_saves_only;
static int prints_every_child;
static const char *only_script;
static const char *only_action;
static unsigned int only_tick;
static unsigned int random_word = 1;
static int a_retry_kept_the_failed_story;
static unsigned int last_tick_the_player_could_act;
static unsigned int last_tick_the_hourglass_was_offered;
static int a_retry_was_taken;

static unsigned int next_random(void)
{
    random_word = random_word * 1103515245u + 12345u;
    return (random_word >> 16) & 0x7fffu;
}

static int scene_is(const char *name)
{
    return visit_now >= 0 && strcmp(visits[visit_now].script, name) == 0;
}

static void note_the_visit(const char *name)
{
    if (visit_count > 0) {
        snprintf(visits[visit_count - 1].next, sizeof(visits[0].next), "%s", name);
        visits[visit_count - 1].ended_at = machine.tick;
    }
    snprintf(visits[visit_count].script, sizeof(visits[0].script), "%s", name);
    visits[visit_count].began_at = machine.tick;
    visits[visit_count].chapter_mark = machine.chapter_mark;
    memcpy(visits[visit_count].game_flags, machine.flags.game, sizeof(machine.flags.game));
    game_save_capture(&visits[visit_count].save, &machine, name);
    visit_count = visit_count + 1;
}

static void on_marked(const char *what, const char *name)
{
    if (strcmp(what, "script_begun") == 0) {
        if (machine.scene_is_being_retried && strcmp(script_now, name) == 0) {
            if (is_a_child && memcmp(machine.flags.game, visits[visit_now].game_flags, SCRIPT_GAME_FLAG_BANK_BYTES) != 0) {
                a_retry_kept_the_failed_story = 1;
            }
            return;
        }
        snprintf(script_now, sizeof(script_now), "%s", name);
        an_exit_was_seen = 1;
        chapter_mark_at_the_exit = machine.chapter_mark;
        memcpy(game_flags_at_the_exit, machine.flags.game, sizeof(game_flags_at_the_exit));
        if (is_recording_visits && visit_count < VISIT_MOST) {
            note_the_visit(name);
        }
    } else if (strcmp(what, "route_step_done") == 0) {
        steps_done = steps_done + 1;
        last_tick_a_step_was_done = machine.tick;
    } else if (strcmp(what, "route_step_failed") == 0) {
        a_step_failed = 1;
    }
    if (prints_every_child && is_a_child) {
        printf("  %u %s %s\n", machine.tick, what, name);
    }
}

static int movie_ticks_of(unsigned int class_id)
{
    const struct script_movie *movie;

    movie = script_tables_find_movie_of_class(&tables, class_id);
    return movie != NULL ? movie->frame_count * movie->ticks_per_frame : 0;
}

static void on_movie(const char *name)
{
    (void)name;
}

static const struct script_outputs outputs = {
    .marked = on_marked,
    .movie_of_class_started = movie_ticks_of,
    .movie_started = on_movie
};

static char *read_file(const char *name, const char *extension, unsigned int *size)
{
    char path[PATH_MOST];
    char *bytes;
    FILE *source;
    long length;

    snprintf(path, sizeof(path), "%s/%s%s", scripts_folder, name, extension);
    source = fopen(path, "rb");
    if (source == NULL) {
        return NULL;
    }
    fseek(source, 0, SEEK_END);
    length = ftell(source);
    fseek(source, 0, SEEK_SET);
    bytes = malloc((size_t)length + 1);
    if (bytes == NULL || fread(bytes, 1, (size_t)length, source) != (size_t)length) {
        fprintf(stderr, "cannot read %s\n", path);
        exit(2);
    }
    fclose(source);
    bytes[length] = '\0';
    *size = (unsigned int)length;
    return bytes;
}

static void read_table(const char *name, int (*reader)(struct script_tables *, const char *, unsigned int))
{
    unsigned int size;
    char *text;

    text = read_file(name, ".txt", &size);
    if (text == NULL || !reader(&tables, text, size)) {
        fprintf(stderr, "cannot use %s.txt\n", name);
        exit(2);
    }
    free(text);
}

static void load_the_game(void)
{
    unsigned int size;
    char *text;
    int index;

    script_tables_clear(&tables);
    read_table("chain", script_tables_read_chain);
    read_table("rooms", script_tables_read_rooms);
    read_table("effects", script_tables_read_effects);
    read_table("soul", script_tables_read_soul);
    read_table("route_steps", script_tables_read_route);
    read_table("route_pacing", script_tables_read_route_pacing);
    script_machine_init(&machine, &outputs, SCRIPT_TIMING_REMASTER, NULL);
    script_machine_start_from_black(&machine);
    for (index = 0; index < tables.file_count; index++) {
        const struct script_cue_list *cues;

        cues = NULL;
        text = read_file(tables.file_names[index], ".cues", &size);
        if (text != NULL && script_cues_parse(text, size, &cue_lists[index])) {
            cues = &cue_lists[index];
        }
        text = read_file(tables.file_names[index], ".lmg", &size);
        if (text == NULL || !script_machine_add_source(&machine, tables.file_names[index], (unsigned char *)text, size, cues)) {
            fprintf(stderr, "cannot add %s\n", tables.file_names[index]);
            exit(2);
        }
    }
    text = read_file("talk", ".txt", &size);
    if (text != NULL && script_talk_book_parse(text, size, &talk_book)) {
        machine.talk_book = &talk_book;
    }
    memcpy(machine.room_bounds, tables.room_bounds, sizeof(machine.room_bounds));
    machine.trickless_core_infos = tables.trickless_core_infos;
    machine.trickless_core_info_count = tables.trickless_core_info_count;
    machine.route = &tables.route;
    machine.chapter_mark = tables.chapter_mark;
    machine.route_is_driving = 1;
    fresh_machine = machine;
}

static void start_the_game(void)
{
    int index;

    script_route_pad_reset(&route_pad);
    script_input_reset(&pad_input);
    if (!script_machine_start(&machine, tables.entry_name)) {
        fprintf(stderr, "cannot start %s\n", tables.entry_name);
        exit(2);
    }
    for (index = 0; index < tables.start_command_count; index++) {
        script_soul_run_command(&machine, tables.start_command_verbs[index], tables.start_command_args[index]);
    }
}

static void tick_the_route(void)
{
    struct input_state frame;

    script_route_pad_frame(&route_pad, &machine, &frame);
    script_input_frame(&pad_input, &machine, &frame);
    script_machine_tick(&machine);
}

static void describe_the_state(char *text, size_t size);

static void trace_the_tick(const struct input_state *frame)
{
    static const struct script_talk_message *last_message;
    static int last_phase;
    static int last_mode;
    static int last_pause;
    char text[512];

    static unsigned int last_flags;
    unsigned int flags;
    unsigned int flag;

    flags = 0;
    for (flag = 1; flag < 32; flag++) {
        flags |= script_flags_read(&machine.flags, flag) ? 1u << flag : 0u;
    }
    if (flags != last_flags) {
        printf("  %u local flags %x was %x\n", machine.tick, flags, last_flags);
        last_flags = flags;
    }
    if (frame->pressed != 0) {
        printf("  %u pressed %x\n", machine.tick, frame->pressed);
    }
    if (machine.talk.message != last_message || (int)machine.talk.phase != last_phase || machine.mode_byte != last_mode || machine.pause_bit != last_pause) {
        last_message = machine.talk.message;
        last_phase = (int)machine.talk.phase;
        last_mode = machine.mode_byte;
        last_pause = machine.pause_bit;
        describe_the_state(text, sizeof(text));
        printf("  %u now talk=%s page=%d %s\n", machine.tick, last_message != NULL ? last_message->label : "-", machine.talk.page_index, text);
    }
}

//* states seen on branches that end, shared by every worker, so an unsolved branch that meets one can end too
static unsigned long long *states_that_end;
static struct unsolved_branch *unsolved_branches;
static int *unsolved_count;
static unsigned long long states_of_the_branch[BRANCH_STATE_MOST];
static int state_count;

static unsigned long long mix(unsigned long long hash, const void *bytes, size_t count)
{
    const unsigned char *at;
    size_t index;

    at = bytes;
    for (index = 0; index < count; index++) {
        hash = (hash ^ at[index]) * 1099511628211ull;
    }
    return hash;
}

static unsigned long long state_of_the_scene(void)
{
    unsigned long long hash;
    int index;

    hash = mix(14695981039346656037ull, script_now, strlen(script_now));
    hash = mix(hash, machine.flags.local, sizeof(machine.flags.local));
    hash = mix(hash, machine.flags.chapter, sizeof(machine.flags.chapter));
    hash = mix(hash, machine.flags.game, sizeof(machine.flags.game));
    hash = mix(hash, &machine.mode_byte, sizeof(machine.mode_byte));
    hash = mix(hash, &machine.soul.active_object, sizeof(machine.soul.active_object));
    for (index = 0; index < machine.object_count; index++) {
        hash = mix(hash, &machine.objects[index].current_act, sizeof(machine.objects[index].current_act));
        hash = mix(hash, &machine.objects[index].is_deleted, sizeof(machine.objects[index].is_deleted));
    }
    return hash | 1ull;
}

static int state_ends(unsigned long long state)
{
    size_t at;

    for (at = state >> 20; states_that_end[at % STATE_TABLE_SIZE] != 0; at++) {
        if (states_that_end[at % STATE_TABLE_SIZE] == state) {
            return 1;
        }
    }
    return 0;
}

static void note_a_state_that_ends(unsigned long long state)
{
    size_t at;

    for (at = state >> 20;; at++) {
        unsigned long long *place;

        place = &states_that_end[at % STATE_TABLE_SIZE];
        if (*place == state || __sync_bool_compare_and_swap(place, 0ull, state) || *place == state) {
            return;
        }
    }
}

static void note_the_state(void)
{
    unsigned long long state;

    if (machine.tick % STATE_EVERY_TICKS != 0u || state_count >= BRANCH_STATE_MOST) {
        return;
    }
    state = state_of_the_scene();
    if (state_count == 0 || states_of_the_branch[state_count - 1] != state) {
        states_of_the_branch[state_count] = state;
        state_count = state_count + 1;
    }
}

static void keep_the_states_of_the_branch(enum outcome outcome)
{
    int index;

    if (outcome <= OUTCOME_NEW_EXIT) {
        for (index = 0; index < state_count; index++) {
            note_a_state_that_ends(states_of_the_branch[index]);
        }
    } else if (outcome == OUTCOME_UNSOLVED) {
        index = __sync_fetch_and_add(unsolved_count, 1);
        if (index < UNSOLVED_MOST) {
            unsolved_branches[index].state_count = state_count;
            memcpy(unsolved_branches[index].states, states_of_the_branch, sizeof(states_of_the_branch[0]) * (size_t)state_count);
        }
        report->unsolved_index = index;
    }
}

static int settle_the_unsolved(int count)
{
    int settled;
    int changed;

    settled = 0;
    do {
        int branch;

        changed = 0;
        for (branch = 0; branch < count; branch++) {
            struct unsolved_branch *unsolved;
            int index;

            unsolved = &unsolved_branches[branch];
            for (index = unsolved->state_count - 1; index >= 0 && !unsolved->can_end; index--) {
                if (state_ends(unsolved->states[index])) {
                    unsolved->can_end = 1;
                }
            }
            if (unsolved->can_end && !unsolved->was_spread) {
                for (; index >= 0; index--) {
                    note_a_state_that_ends(unsolved->states[index]);
                }
                unsolved->was_spread = 1;
                settled = settled + 1;
                changed = 1;
            }
        }
    } while (changed);
    return settled;
}

static void report_the_unsolved(void)
{
    int branch;
    int count;
    int settled;

    count = *unsolved_count < UNSOLVED_MOST ? *unsolved_count : UNSOLVED_MOST;
    settled = settle_the_unsolved(count);
    for (branch = 0; branch < count; branch++) {
        if (!unsolved_branches[branch].can_end) {
            printf("dead_end\t%s\n", unsolved_branches[branch].row);
        }
    }
    printf("settled\t%d of %d unsolved branches meet a state that ends, %d not kept\n", settled, count, *unsolved_count - count);
}

static void note_what_the_player_is_offered(void)
{
    if (script_soul_player_has_control(&machine) || (machine.soul.is_on && machine.soul.view_change_ticks_left == 0 && !machine.soul.input_is_off) || machine.choice.is_open || script_phone_book_takes_input(&machine) || machine.talk.phase == SCRIPT_TALK_WAITING || script_soul_wants_a_tap(&machine)) {
        last_tick_the_player_could_act = machine.tick;
    }
    if (script_soul_offers_the_rollback(&machine) || script_soul_game_over_waits(&machine)) {
        last_tick_the_player_could_act = machine.tick;
        last_tick_the_hourglass_was_offered = machine.tick;
    }
}

static void tick_with(const struct input_state *frame)
{
    script_input_frame(&pad_input, &machine, frame);
    script_machine_tick(&machine);
    note_what_the_player_is_offered();
    if (is_a_child) {
        note_the_state();
    }
    if (prints_every_child && is_a_child) {
        trace_the_tick(frame);
    }
}

static void tick_with_button(unsigned int button)
{
    struct input_state frame;

    memset(&frame, 0, sizeof(frame));
    frame.pressed = button;
    frame.held = button;
    tick_with(&frame);
}

static unsigned int hash_bytes(unsigned int hash, const void *bytes, size_t count)
{
    const unsigned char *from;
    size_t index;

    from = bytes;
    for (index = 0; index < count; index++) {
        hash = (hash ^ from[index]) * FNV_PRIME;
    }
    return hash;
}

static unsigned int hash_number(unsigned int hash, int number)
{
    return hash_bytes(hash, &number, sizeof(number));
}

static unsigned int what_the_player_can_do(void)
{
    const struct script_soul *soul;
    unsigned int hash;
    int index;

    soul = &machine.soul;
    hash = FNV_START;
    for (index = 0; index < SCRIPT_PILL_COUNT; index++) {
        hash = hash_number(hash, script_pills_is_up(&machine, (enum script_pill_id)index));
    }
    hash = hash_number(hash, soul->is_on);
    hash = hash_number(hash, soul->view_change_ticks_left > 0);
    hash = hash_number(hash, soul->drag_ticks_left > 0);
    hash = hash_number(hash, soul->action_is_due_in > 0);
    hash = hash_number(hash, soul->active_object * 2 + soul->active_slot);
    hash = hash_number(hash, soul->tutorial_mode * 2 + soul->tutorial_holds_input);
    hash = hash_number(hash, soul->input_is_off * 2 + soul->dead_talk_is_on);
    hash = hash_number(hash, script_soul_rewind_button_waits(&machine));
    hash = hash_number(hash, machine.choice.is_open * 2 + script_phone_book_takes_input(&machine));
    hash = hash_number(hash, (int)machine.talk.phase);
    hash = hash_number(hash, machine.narration.is_running);
    hash = hash_number(hash, machine.pause_bit * 256 + machine.mode_byte);
    hash = hash_number(hash, machine.movie_ticks_left > 0);
    hash = hash_number(hash, machine.eyecatch_ticks_left > 0);
    hash = hash_number(hash, machine.film_frame_is_on);
    hash = hash_number(hash, script_soul_game_over_waits(&machine));
    return hash;
}

static int block_first_step(void)
{
    return visits[visit_now].first_step;
}

static int step_is_in_the_block(int step)
{
    return step >= 0 && step < tables.route.step_count && scene_is(tables.route.steps[step].script);
}

static void put_the_route_on(int step)
{
    struct script_soul *soul;

    soul = &machine.soul;
    soul->route_step = step;
    soul->route_step_began_at = machine.tick;
    soul->route_ready_at = 0;
    soul->route_action_has_begun = 0;
    soul->route_tricks_when_step_began = soul->tricks_fired + soul->tricks_refused;
    soul->route_presses_when_step_began = soul->presses_taken;
    soul->route_taps_when_step_began = soul->taps_taken;
    soul->route_character_presses_when_step_began = soul->character_presses_taken;
    soul->route_picks_when_step_began = machine.choice.picks;
    soul->route_phone_answers_when_step_began = machine.phone_book.answers;
    soul->route_dead_talks_when_step_began = soul->dead_talks_begun_by_a_reach;
    soul->exchange.route_swaps_when_step_began = soul->exchange.swaps_done;
    soul->route_aimed_node = SCRIPT_NO_OBJECT;
}

static void push_toward(int object_index, int slot, struct input_state *frame)
{
    float aim_x;
    float aim_y;
    float length;

    if (!script_soul_route_hop_aim(&machine, object_index, slot, &aim_x, &aim_y)) {
        return;
    }
    aim_x = aim_x - machine.soul.tip_x;
    aim_y = aim_y - machine.soul.tip_y;
    length = __builtin_sqrtf(aim_x * aim_x + aim_y * aim_y);
    if (length < 0.5f) {
        return;
    }
    frame->stick_x = aim_x / length * STICK_AXIS_FOR_FULL_SPEED;
    frame->stick_y = aim_y / length * STICK_AXIS_FOR_FULL_SPEED;
}

static int frame_is_empty(const struct input_state *frame)
{
    return frame->pressed == 0 && frame->held == 0 && frame->stick_x == 0.0f && frame->stick_y == 0.0f;
}

struct step_needs {
    int wants_view;
    int object;
    int slot;
};

static struct step_needs needs_of_the_step(const struct script_route_step *step)
{
    struct script_route_wait_token token;
    struct step_needs needs;
    const char *wait;

    needs.wants_view = -1;
    needs.object = SCRIPT_NO_OBJECT;
    needs.slot = 0;
    if (step->action == SCRIPT_ROUTE_MOVE || step->action == SCRIPT_ROUTE_SWAP || step->action == SCRIPT_ROUTE_GHOST_OFF) {
        needs.wants_view = 1;
    } else if (step->action == SCRIPT_ROUTE_TRICK || step->action == SCRIPT_ROUTE_GHOST_ON) {
        needs.wants_view = 0;
    }
    wait = step->wait;
    while (wait != NULL && *wait != '\0') {
        wait = script_route_read_wait_token(wait, &token);
        if (token.word == SCRIPT_ROUTE_WAIT_VIEW) {
            needs.wants_view = 1;
        } else if (token.word == SCRIPT_ROUTE_WAIT_PLAYABLE || token.word == SCRIPT_ROUTE_WAIT_FREE) {
            needs.wants_view = 0;
        } else if (token.word == SCRIPT_ROUTE_WAIT_CORE && token.first != NULL) {
            needs.object = script_machine_index_of_object(&machine, token.first);
            needs.slot = token.second != NULL ? atoi(token.second) : 0;
        }
    }
    if (needs.object == SCRIPT_NO_OBJECT && step->action == SCRIPT_ROUTE_TRICK) {
        needs.object = script_machine_index_of_object(&machine, step->object);
        needs.slot = step->slot;
    }
    return needs;
}

static unsigned int idle_since;

static void help_the_route(struct input_state *frame)
{
    const struct script_route_step *step;
    struct step_needs needs;
    int hop_object;
    int hop_slot;

    if (!frame_is_empty(frame) || machine.soul.drag_ticks_left > 0 || machine.soul.view_change_ticks_left > 0) {
        idle_since = machine.tick;
        return;
    }
    if (machine.tick - idle_since < IDLE_TICKS_BEFORE_HELP) {
        return;
    }
    if (machine.choice.is_open && machine.choice.cancel_is_offered && machine.tick - machine.choice.opened_at > 4u * IDLE_TICKS_BEFORE_HELP) {
        frame->pressed = INPUT_CIRCLE;
        idle_since = machine.tick;
        return;
    }
    if (script_phone_book_takes_input(&machine)) {
        frame->pressed = script_phone_book_offers_stay(&machine) ? INPUT_CIRCLE : INPUT_CROSS;
        idle_since = machine.tick;
        return;
    }
    if (script_exchange_is_on(&machine)) {
        frame->pressed = INPUT_CIRCLE;
        idle_since = machine.tick;
        return;
    }
    step = script_soul_route_step(&machine);
    if (step == NULL || !script_soul_player_has_control(&machine)) {
        return;
    }
    needs = needs_of_the_step(step);
    if (needs.object != SCRIPT_NO_OBJECT && (machine.soul.active_object != needs.object || machine.soul.active_slot != needs.slot)) {
        if (machine.soul.is_on) {
            if (script_soul_route_hop(&machine, needs.object, needs.slot, &hop_object, &hop_slot)) {
                push_toward(needs.object, needs.slot, frame);
            }
        } else {
            frame->pressed = INPUT_L;
            idle_since = machine.tick;
        }
        return;
    }
    if (needs.wants_view == 1 && !machine.soul.is_on) {
        frame->pressed = INPUT_L;
        idle_since = machine.tick;
    } else if (needs.wants_view == 0 && machine.soul.is_on) {
        frame->pressed = INPUT_CIRCLE;
        idle_since = machine.tick;
    }
}

static int every_panel_was_seen(void)
{
    int panel;
    int was_seen;

    panel = script_choice_first_unseen(&machine);
    if (panel == SCRIPT_CHOICE_NONE) {
        return 0;
    }
    was_seen = 0;
    if (machine.choice.turned_panels[panel].action != SCRIPT_CHOICE_EMPTY) {
        (void)script_flags_read_known(&machine.flags, machine.choice.turned_panels[panel].flag, &was_seen);
    } else {
        (void)script_flags_read_known(&machine.flags, machine.choice.panels[panel].flag, &was_seen);
    }
    return was_seen;
}

static void tick_the_helped_route(void)
{
    const struct script_route_step *step;
    struct input_state frame;

    if (machine.scene_is_being_retried) {
        machine.route_step_after_retry = block_first_step();
    }
    step = script_soul_route_step(&machine);
    if (machine.choice.is_open && machine.choice.cancel_is_offered && (step == NULL || step->action != SCRIPT_ROUTE_CHOOSE) && every_panel_was_seen() && machine.tick - machine.choice.opened_at == PAGE_READ_TICKS) {
        tick_with_button(INPUT_CIRCLE);
        return;
    }
    script_route_pad_frame(&route_pad, &machine, &frame);
    help_the_route(&frame);
    tick_with(&frame);
}

static void pass_to_a_step_the_scene_is_ready_for(void)
{
    int step;

    for (step = machine.soul.route_step + 1; step_is_in_the_block(step); step++) {
        if (script_soul_route_wait_holds(&machine, tables.route.steps[step].wait)) {
            put_the_route_on(step);
            return;
        }
    }
}

static int play_the_route_alone(void)
{
    unsigned int began_at;
    int retries;

    began_at = machine.tick;
    retries = machine.retries_of_the_scene;
    last_tick_a_step_was_done = machine.tick;
    while (!an_exit_was_seen && !machine.is_finished) {
        struct input_state frame;

        if (machine.scene_is_being_retried) {
            machine.route_step_after_retry = block_first_step();
        }
        script_route_pad_frame(&route_pad, &machine, &frame);
        tick_with(&frame);
        if (machine.tick - last_tick_a_step_was_done > TICKS_THE_ROUTE_GETS_ALONE || machine.tick - began_at > ATTEMPT_TICKS_MOST / 4u || machine.retries_of_the_scene > retries + 3) {
            return 0;
        }
    }
    return 1;
}

static int play_the_route_until_it_stalls(void)
{
    unsigned int control_ticks;
    unsigned int began_at;
    int seen_steps;

    control_ticks = 0;
    began_at = machine.tick;
    seen_steps = steps_done;
    a_step_failed = 0;
    while (!an_exit_was_seen && !machine.is_finished) {
        int retries;

        retries = machine.retries_of_the_scene;
        tick_the_helped_route();
        if (steps_done != seen_steps || machine.retries_of_the_scene != retries) {
            seen_steps = steps_done;
            control_ticks = 0;
        } else if (script_soul_player_has_control(&machine) || machine.tick % 8u == 0u) {
            control_ticks = control_ticks + 1;
            if (control_ticks % TICKS_BEFORE_PASSING_A_STEP == 0u && !machine.soul.route_action_has_begun) {
                pass_to_a_step_the_scene_is_ready_for();
            }
        }
        if (a_step_failed || control_ticks > STALL_TICKS || machine.tick - began_at > ATTEMPT_TICKS_MOST) {
            return 0;
        }
    }
    return 1;
}

static int take_the_hourglass(void)
{
    unsigned int began_at;
    int retries;

    began_at = machine.tick;
    retries = machine.retries_of_the_scene;
    while (machine.tick - began_at < STALL_TICKS && !an_exit_was_seen) {
        if (machine.soul.question_is_open) {
            script_soul_note_question_answer(&machine, 1);
            tick_with_button(0);
        } else if (script_pills_is_up(&machine, SCRIPT_PILL_HOURGLASS) && machine.tick % 40u == 0u) {
            tick_with_button(INPUT_R);
        } else if (script_soul_wants_a_tap(&machine) || script_soul_game_over_waits(&machine)) {
            tick_with_button(machine.tick % 20u == 0u ? INPUT_CROSS : 0u);
        } else {
            tick_with_button(0);
        }
        if (machine.retries_of_the_scene != retries) {
            if (machine.scene_is_being_retried) {
                machine.route_step_after_retry = block_first_step();
            } else {
                put_the_route_on(block_first_step());
            }
            return 1;
        }
    }
    return an_exit_was_seen;
}

static int random_step_the_scene_is_ready_for(void)
{
    int first;
    int count;
    int tries;

    first = block_first_step();
    if (!step_is_in_the_block(first)) {
        return -1;
    }
    count = 0;
    while (step_is_in_the_block(first + count)) {
        count = count + 1;
    }
    for (tries = 0; tries < 2 * count; tries++) {
        int step;

        step = first + (int)(next_random() % (unsigned int)count);
        if (script_soul_route_wait_holds(&machine, tables.route.steps[step].wait)) {
            return step;
        }
    }
    return first + (int)(next_random() % (unsigned int)count);
}

static unsigned int random_button(void)
{
    static const unsigned int buttons[] = { INPUT_CROSS, INPUT_CROSS, INPUT_L, INPUT_CIRCLE, INPUT_SQUARE, INPUT_TRIANGLE, INPUT_LEFT, INPUT_RIGHT, INPUT_UP, INPUT_DOWN };

    return buttons[next_random() % (sizeof(buttons) / sizeof(buttons[0]))];
}

static int explore(void)
{
    unsigned int began_at;

    began_at = machine.tick;
    while (machine.tick - began_at < EXPLORE_TICKS) {
        int step;
        int ticks;

        step = random_step_the_scene_is_ready_for();
        if (step >= 0 && next_random() % 4u != 0u) {
            put_the_route_on(step);
            for (ticks = 0; ticks < 700 && !an_exit_was_seen && !machine.is_finished; ticks++) {
                int done;

                done = steps_done;
                tick_the_helped_route();
                if (steps_done != done && next_random() % 3u == 0u) {
                    break;
                }
            }
        } else {
            for (ticks = 0; ticks < 240 && !an_exit_was_seen && !machine.is_finished; ticks++) {
                tick_with_button(next_random() % 10u == 0u ? random_button() : 0u);
            }
        }
        if (an_exit_was_seen || machine.is_finished) {
            return 1;
        }
    }
    return 0;
}

static void describe_the_state(char *text, size_t size)
{
    const struct script_soul *soul;

    soul = &machine.soul;
    snprintf(text, size, "step=%d pause=%d mode=%d view=%d talk=%d/%d choice=%d phone=%d tutorial=%d/%d input_off=%d dead_talk=%d registered=%x narration=%d movie=%d film=%d game_over=%d core=%s change=%d leaving=%d demo_view=%d fades=%d exchange=%d countdown=%d/%d", soul->route_step, machine.pause_bit, machine.mode_byte, soul->is_on, (int)machine.talk.phase, machine.talk_is_open, machine.choice.is_open, machine.phone_book_is_open, soul->tutorial_mode, soul->tutorial_holds_input, soul->input_is_off, soul->dead_talk_is_on, soul->pills_registered, machine.narration.is_running, machine.movie_ticks_left, machine.film_frame_is_on, machine.game_over_is_pending, machine.active_core_name != NULL ? machine.active_core_name : "-", soul->view_change_ticks_left, soul->is_leaving_view, soul->view_demo_is_on, machine.fade_count, (int)soul->exchange.phase, soul->countdown_is_running, soul->countdown_step);
}

static void describe_the_flags_that_differ(char *text, size_t size, const unsigned char *expected)
{
    size_t used;
    unsigned int flag;

    used = 0;
    text[0] = '\0';
    for (flag = 1; flag < SCRIPT_FLAG_COUNT && used + 12 < size; flag++) {
        int is_set;

        is_set = (game_flags_at_the_exit[flag / 8] >> (flag % 8)) & 1;
        if (is_set != ((expected[flag / 8] >> (flag % 8)) & 1)) {
            used = used + (size_t)snprintf(text + used, size - used, "%c%x ", is_set ? '+' : '-', flag | 0x1000u);
        }
    }
}

static int visit_that_follows(const char *script)
{
    int index;

    if (strcmp(visits[visit_now].next, script) == 0) {
        return visit_now + 1;
    }
    for (index = 0; index + 1 < visit_count; index++) {
        if (scene_is(visits[index].script) && strcmp(visits[index].next, script) == 0) {
            return index + 1;
        }
    }
    return -1;
}

static void note_the_exit(enum outcome outcome)
{
    int follows;
    int latest;

    if (machine.is_finished && !an_exit_was_seen) {
        report->outcome = visits[visit_now].next[0] == '\0' ? outcome : OUTCOME_NEW_EXIT;
        snprintf(report->exit_script, sizeof(report->exit_script), "(end)");
        return;
    }
    follows = visit_that_follows(script_now);
    report->outcome = follows >= 0 ? outcome : OUTCOME_NEW_EXIT;
    snprintf(report->exit_script, sizeof(report->exit_script), "%s", script_now);
    if (follows >= 0) {
        describe_the_flags_that_differ(report->detail, sizeof(report->detail), visits[follows].game_flags);
    }
    latest = follows >= 0 ? visits[follows].chapter_mark : visits[visit_now].chapter_mark;
    if (chapter_mark_at_the_exit > latest) {
        report->outcome = OUTCOME_EARLY_MARK;
        snprintf(report->detail, sizeof(report->detail), "chapter_mark %d before its turn, the route has %d", chapter_mark_at_the_exit, latest);
    }
}

static void add_the_busy_handlers(char *text, size_t size)
{
    size_t used;
    int index;
    int handler;

    used = strlen(text);
    for (index = 0; index < machine.object_count; index++) {
        const struct script_object *object;

        object = &machine.objects[index];
        for (handler = 0; handler < object->handler_count && used + 110 < size; handler++) {
            if (object->handlers[handler].is_busy) {
                used = used + (size_t)snprintf(text + used, size - used, " busy=%.16s:%.12s|%.20s@%x/%d%d%d%d:%x,%d%s", object->name, object->handlers[handler].verb, object->handlers[handler].arg, object->handlers[handler].vm.pc * 2 + 0x34, object->actor.has_queued_table, object->actor.stepping_is_stopped, object->actor.is_frozen_and_hidden, object->actor.motion_is_done, object->actor.table_word * 2 + 0x34, object->actor.ticks_left, object->is_sleeping ? "(asleep)" : "");
            }
        }
    }
}

static void finish_the_scene_from_here(void)
{
    int tries;

    for (tries = 0; tries <= RETRIES_MOST; tries++) {
        if (an_exit_was_seen || play_the_route_alone() || play_the_route_until_it_stalls()) {
            report->retries = tries;
            note_the_exit(tries == 0 ? OUTCOME_ROUTE_FINISHED : OUTCOME_RETRIED);
            return;
        }
        if (!take_the_hourglass()) {
            break;
        }
        a_retry_was_taken = 1;
    }
    describe_the_state(report->detail, sizeof(report->detail));
    if (explore()) {
        char why[sizeof(report->detail)];

        memcpy(why, report->detail, sizeof(why));
        note_the_exit(OUTCOME_EXPLORED);
        if (report->outcome == OUTCOME_EXPLORED) {
            memcpy(report->detail, why, sizeof(why));
        }
        return;
    }
    if (machine.tick - last_tick_the_player_could_act > LOCKED_AFTER_TICKS) {
        report->outcome = OUTCOME_LOCKED;
    } else if (a_retry_was_taken || machine.tick - last_tick_the_hourglass_was_offered < LOCKED_AFTER_TICKS) {
        report->outcome = OUTCOME_ROLLBACK_OFFERED;
    } else {
        report->outcome = OUTCOME_UNSOLVED;
    }
    describe_the_state(report->detail, sizeof(report->detail));
    if (report->outcome == OUTCOME_LOCKED) {
        add_the_busy_handlers(report->detail, sizeof(report->detail));
    }
}

static void idle_for(int ticks)
{
    int tick;

    for (tick = 0; tick < ticks && !an_exit_was_seen; tick++) {
        tick_with_button(0);
    }
}

static void press_and_answer_yes(unsigned int button)
{
    tick_with_button(button);
    if (button == INPUT_R && machine.soul.question_is_open) {
        idle_for(4);
        script_soul_note_question_answer(&machine, 1);
        tick_with_button(0);
    }
}

static void hop(const struct action *action)
{
    int tick;

    if (!machine.soul.is_on) {
        tick_with_button(INPUT_L);
        for (tick = 0; tick < 60 && machine.soul.view_change_ticks_left > 0; tick++) {
            tick_with_button(0);
        }
    }
    for (tick = 0; tick < 240 && !an_exit_was_seen && (machine.soul.active_object != action->hop_object || machine.soul.active_slot != action->hop_slot || machine.soul.drag_ticks_left > 0); tick++) {
        struct input_state frame;

        memset(&frame, 0, sizeof(frame));
        if (machine.soul.is_on) {
            push_toward(action->hop_object, action->hop_slot, &frame);
        }
        tick_with(&frame);
    }
    if (!action->wants_trick) {
        return;
    }
    for (tick = 0; tick < 90 && machine.soul.is_on && !an_exit_was_seen; tick++) {
        tick_with_button(tick % 30 == 10 ? INPUT_CIRCLE : 0u);
    }
    for (tick = 0; tick < 120 && !an_exit_was_seen; tick++) {
        int fired;

        fired = machine.soul.tricks_fired + machine.soul.tricks_refused;
        tick_with_button(tick % 30 == 10 ? INPUT_CROSS : 0u);
        if (machine.soul.tricks_fired + machine.soul.tricks_refused != fired) {
            break;
        }
    }
}

static void choose(const struct action *action)
{
    int tries;

    for (tries = 0; tries < SCRIPT_CHOICE_PANEL_MAX && machine.choice.is_open && machine.choice.cursor != action->panel; tries++) {
        tick_with_button(INPUT_DOWN);
    }
    tick_with_button(INPUT_CROSS);
}

static void dial(const struct action *action)
{
    int tries;

    for (tries = 0; tries < SCRIPT_PHONE_BOOK_MOST && script_phone_book_takes_input(&machine) && machine.phone_book.cursor != action->panel; tries++) {
        tick_with_button(INPUT_DOWN);
    }
    tick_with_button(INPUT_CROSS);
}

static void mash(unsigned int seed)
{
    int tick;

    random_word = seed;
    for (tick = 0; tick < MASH_TICKS && !an_exit_was_seen; tick++) {
        tick_with_button(next_random() % 3u == 0u ? random_button() : 0u);
    }
}

static void resume_the_save(void)
{
    static char text[GAME_SAVE_TEXT_MAX];
    static struct game_save save;
    int first_step;
    int index;

    first_step = visits[visit_now].first_step;
    if (game_save_write_text(&visits[visit_now].save, text, sizeof(text)) == 0 || !game_save_read_text(&save, text, (unsigned int)strlen(text))) {
        abort();
    }
    machine = fresh_machine;
    script_route_pad_reset(&route_pad);
    script_input_reset(&pad_input);
    game_save_apply_before_start(&save, &machine);
    if (!script_machine_start(&machine, save.script)) {
        abort();
    }
    an_exit_was_seen = 0;
    game_save_apply_after_start(&save, &machine);
    for (index = 0; index < tables.start_command_count; index++) {
        script_soul_run_command(&machine, tables.start_command_verbs[index], tables.start_command_args[index]);
    }
    last_tick_the_player_could_act = 0;
    last_tick_the_hourglass_was_offered = 0;
    steps_done = 0;
    put_the_route_on(first_step);
}

static void act(const struct action *action)
{
    if (action->goes_on) {
        return;
    }
    if (action->resumes_the_save) {
        resume_the_save();
    } else if (action->skips_movie) {
        (void)script_machine_skip_movie(&machine);
        tick_with_button(0);
    } else if (action->hop_object != SCRIPT_NO_OBJECT) {
        hop(action);
    } else if (action->panel >= 0 && machine.choice.is_open) {
        choose(action);
    } else if (action->panel >= 0) {
        dial(action);
    } else if (action->mash_seed != 0) {
        mash(action->mash_seed);
    } else if (action->wait_ticks > 0) {
        idle_for(action->wait_ticks);
    } else {
        press_and_answer_yes(action->button);
    }
    if (action->second_button != 0) {
        idle_for(action->second_after);
        press_and_answer_yes(action->second_button);
    }
}

static int totals[OUTCOME_COUNT];

static void play_in_a_child(const struct action *action)
{
    pid_t child;
    int status;
    unsigned int from_tick;

    if (only_action != NULL && strcmp(action->name, only_action) != 0) {
        return;
    }
    fflush(stdout);
    memset(report, 0, sizeof(*report));
    report->outcome = OUTCOME_CRASHED;
    from_tick = machine.tick;
    child = fork();
    if (child == 0) {
        alarm(CHILD_SECONDS_MOST);
        is_a_child = 1;
        an_exit_was_seen = 0;
        machine.route_is_driving = 0;
        random_word = from_tick * 31u + 7u;
        last_tick_the_player_could_act = machine.tick;
        last_tick_the_hourglass_was_offered = machine.tick - LOCKED_AFTER_TICKS;
        act(action);
        machine.route_is_driving = 1;
        idle_since = machine.tick;
        last_tick_a_step_was_done = machine.tick;
        finish_the_scene_from_here();
        report->ticks = action->resumes_the_save ? machine.tick : machine.tick - from_tick;
        if (a_retry_kept_the_failed_story && (report->outcome <= OUTCOME_EXPLORED)) {
            report->outcome = OUTCOME_STORY_KEPT;
        }
        keep_the_states_of_the_branch(report->outcome);
        fflush(stdout);
        _exit(0);
    }
    if (child < 0 || waitpid(child, &status, 0) != child) {
        fprintf(stderr, "cannot run a child\n");
        exit(2);
    }
    if (WIFSIGNALED(status) || WEXITSTATUS(status) != 0) {
        report->outcome = OUTCOME_CRASHED;
        snprintf(report->detail, sizeof(report->detail), "status=%x", status);
    }
    if (report->outcome == OUTCOME_UNSOLVED && report->unsolved_index < UNSOLVED_MOST) {
        snprintf(unsolved_branches[report->unsolved_index].row, sizeof(unsolved_branches[0].row), "%s\t%u\tstep %d\t%s\t%s", visits[visit_now].script, from_tick, machine.soul.route_step, action->name, report->detail);
    }
    totals[report->outcome] = totals[report->outcome] + 1;
    if (prints_every_child || report->outcome != OUTCOME_ROUTE_FINISHED || report->detail[0] != '\0') {
        printf("%s\t%s\t%u\tstep %d\t%s\t-> %s\t%u ticks\t%d retries\t%s\n", outcome_names[report->outcome], visits[visit_now].script, from_tick, machine.soul.route_step, action->name, report->exit_script, report->ticks, report->retries, report->detail);
    }
}

static struct action plain_action(const char *name)
{
    struct action action;

    memset(&action, 0, sizeof(action));
    snprintf(action.name, sizeof(action.name), "%s", name);
    action.hop_object = SCRIPT_NO_OBJECT;
    action.panel = -1;
    return action;
}

static unsigned int hash_words(const void *bytes, size_t count)
{
    const unsigned char *from;
    unsigned long long hash;
    size_t index;

    from = bytes;
    hash = 14695981039346656037ULL;
    for (index = 0; index + sizeof(unsigned long long) <= count; index += sizeof(unsigned long long)) {
        unsigned long long word;

        memcpy(&word, from + index, sizeof(word));
        hash = (hash ^ word) * 1099511628211ULL;
        hash = hash ^ (hash >> 29);
    }
    return (unsigned int)(hash ^ (hash >> 32));
}

static unsigned int hash_of_the_game(void)
{
    plain_machine = machine;
    plain_machine.soul.presses_taken = 0;
    plain_machine.soul.taps_taken = 0;
    plain_machine.soul.character_presses_taken = 0;
    memset(plain_machine.phase_us, 0, sizeof(plain_machine.phase_us));
    plain_machine.slowest_object_us = 0;
    plain_machine.slowest_object = 0;
    return hash_words(&plain_machine, offsetof(struct script_machine, hints));
}

static unsigned int hash_after(unsigned int button)
{
    unsigned int hash;

    machine.route_is_driving = 0;
    tick_with_button(button);
    hash = hash_of_the_game();
    machine = kept_machine;
    return hash;
}

struct named_button {
    const char *name;
    unsigned int button;
};

static const struct named_button buttons_to_try[] = {
    { "cross", INPUT_CROSS },
    { "l", INPUT_L },
    { "circle", INPUT_CIRCLE },
    { "square", INPUT_SQUARE },
    { "triangle", INPUT_TRIANGLE },
    { "r_yes", INPUT_R },
};

static int was_seen(const unsigned int *seen, int count, unsigned int hash)
{
    int index;

    for (index = 0; index < count; index++) {
        if (seen[index] == hash) {
            return 1;
        }
    }
    return 0;
}

static void try_each_button(void)
{
    unsigned int seen[1 + sizeof(buttons_to_try) / sizeof(buttons_to_try[0])];
    unsigned int index;
    int seen_count;
    int reads_text;

    kept_machine = machine;
    seen[0] = hash_after(0);
    seen_count = 1;
    reads_text = script_soul_wants_a_tap(&machine);
    for (index = 0; index < sizeof(buttons_to_try) / sizeof(buttons_to_try[0]); index++) {
        static const int delays[SECOND_DELAY_COUNT] = { 1, 10, 34 };
        struct action action;
        int delay;
        unsigned int second;

        if (was_seen(seen, seen_count, hash_after(buttons_to_try[index].button))) {
            continue;
        }
        seen[seen_count] = hash_after(buttons_to_try[index].button);
        seen_count = seen_count + 1;
        action = plain_action(buttons_to_try[index].name);
        action.button = buttons_to_try[index].button;
        play_in_a_child(&action);
        if (!walks_pairs || reads_text) {
            continue;
        }
        for (second = 0; second < SECOND_INPUT_COUNT; second++) {
            for (delay = 0; delay < SECOND_DELAY_COUNT; delay++) {
                snprintf(action.name, sizeof(action.name), "%s+%d+%s", buttons_to_try[index].name, delays[delay], buttons_to_try[second].name);
                action.second_button = buttons_to_try[second].button;
                action.second_after = delays[delay];
                play_in_a_child(&action);
            }
        }
    }
}

static int view_can_be_used(void)
{
    if (machine.soul.is_on) {
        return script_soul_player_has_control(&machine);
    }
    return script_pills_is_up(&machine, SCRIPT_PILL_GHOST) && script_soul_player_has_control(&machine);
}

static unsigned int last_cores_tried;

static void try_each_core(void)
{
    struct action action;
    unsigned int hash;
    int object_index;
    int slot;
    int tried;

    if (!view_can_be_used() || machine.soul.active_object == SCRIPT_NO_OBJECT || script_soul_wants_a_tap(&machine)) {
        return;
    }
    hash = hash_number(FNV_START, machine.soul.active_object);
    hash = hash_number(hash, machine.soul.is_on);
    hash = hash_number(hash, (int)(machine.tick / (stride * 4u)));
    if (hash == last_cores_tried) {
        return;
    }
    last_cores_tried = hash;
    tried = 0;
    for (object_index = 0; object_index < machine.object_count && tried < HOP_TARGET_MOST; object_index++) {
        for (slot = 0; slot < SCRIPT_CORE_SLOT_COUNT; slot++) {
            int hop_object;
            int hop_slot;

            if ((object_index == machine.soul.active_object && slot == machine.soul.active_slot) || !script_soul_route_hop(&machine, object_index, slot, &hop_object, &hop_slot)) {
                continue;
            }
            tried = tried + 1;
            action = plain_action("");
            action.hop_object = object_index;
            action.hop_slot = slot;
            snprintf(action.name, sizeof(action.name), "hop %s:%d", machine.objects[object_index].name, slot);
            play_in_a_child(&action);
            action.wants_trick = 1;
            snprintf(action.name, sizeof(action.name), "hop_trick %s:%d", machine.objects[object_index].name, slot);
            play_in_a_child(&action);
        }
    }
}

static void try_each_panel(void)
{
    struct action action;
    int index;

    if (machine.choice.is_open) {
        for (index = 0; index < script_choice_panels_shown(&machine); index++) {
            action = plain_action("");
            action.panel = index;
            snprintf(action.name, sizeof(action.name), "choose %d", index);
            play_in_a_child(&action);
        }
    }
    if (script_phone_book_takes_input(&machine)) {
        for (index = 0; index < machine.phone_book.count; index++) {
            action = plain_action("");
            action.panel = index;
            snprintf(action.name, sizeof(action.name), "phone %d%s", index, machine.phone_book.is_traced ? " traced" : "");
            play_in_a_child(&action);
        }
    }
}

static void try_waiting_and_mashing(unsigned int points)
{
    struct action action;
    unsigned int seed;

    if (machine.movie_ticks_left > 0) {
        action = plain_action("skip_movie");
        action.skips_movie = 1;
        play_in_a_child(&action);
    }
    if (script_soul_player_has_control(&machine)) {
        action = plain_action("wait");
        action.wait_ticks = WAIT_TICKS;
        play_in_a_child(&action);
    }
    if (points % 4u != 0u && !walks_pairs) {
        return;
    }
    for (seed = 1; seed <= (walks_pairs ? 3u : 1u); seed++) {
        action = plain_action("");
        action.mash_seed = seed + machine.tick;
        snprintf(action.name, sizeof(action.name), "mash %u", seed);
        play_in_a_child(&action);
    }
}

static void try_the_save_of_the_scene(void)
{
    struct action action;

    action = plain_action("go_on");
    action.goes_on = 1;
    play_in_a_child(&action);
    action = plain_action("resume_save");
    action.goes_on = 0;
    action.resumes_the_save = 1;
    play_in_a_child(&action);
}

static void walk_the_visit(int shard)
{
    unsigned int seen;
    unsigned int tried_at;
    unsigned int points;
    unsigned int points_left;
    int index;

    seen = 0;
    tried_at = 0;
    points = 0;
    points_left = 0;
    an_exit_was_seen = 0;
    if (shard == 0 && (only_tick == 0 || only_tick == machine.tick)) {
        try_the_save_of_the_scene();
    }
    if (walks_saves_only) {
        return;
    }
    while (!an_exit_was_seen && !machine.is_finished) {
        unsigned int now;

        now = what_the_player_can_do();
        if (only_tick != 0 ? machine.tick == only_tick : (now != seen || machine.tick - tried_at >= stride)) {
            seen = now;
            tried_at = machine.tick;
            points = points + 1;
            if ((int)(points % (unsigned int)shards) == shard && seconds_most > 0 && time(NULL) - started_at > seconds_most) {
                points_left = points_left + 1;
            } else if ((int)(points % (unsigned int)shards) == shard) {
                try_each_button();
                try_each_core();
                try_each_panel();
                try_waiting_and_mashing(points / (unsigned int)shards);
            }
        }
        tick_the_route();
    }
    printf("total\t%s\t%u\tpoints %u\tnot_tried %u", visits[visit_now].script, visits[visit_now].began_at, points, points_left);
    for (index = 0; index < OUTCOME_COUNT; index++) {
        printf("\t%s %d", outcome_names[index], totals[index]);
    }
    printf("\n");
}

static void record_the_visits(void)
{
    struct visit *shared;
    int *shared_count;
    pid_t child;
    int status;

    shared = mmap(NULL, sizeof(visits), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0);
    shared_count = mmap(NULL, sizeof(int), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0);
    child = fork();
    if (child == 0) {
        int seen;

        is_recording_visits = 1;
        start_the_game();
        seen = 0;
        while (!machine.is_finished) {
            while (seen < visit_count) {
                visits[seen].first_step = machine.soul.route_step;
                seen = seen + 1;
            }
            tick_the_route();
            if (machine.tick % STATE_EVERY_TICKS == 0u) {
                note_a_state_that_ends(state_of_the_scene());
            }
        }
        visits[visit_count - 1].ended_at = machine.tick;
        memcpy(shared, visits, sizeof(visits));
        *shared_count = visit_count;
        _exit(0);
    }
    if (child < 0 || waitpid(child, &status, 0) != child || status != 0) {
        fprintf(stderr, "the route does not finish\n");
        exit(2);
    }
    memcpy(visits, shared, sizeof(visits));
    visit_count = *shared_count;
}

static int running;
static int a_worker_failed;

static void wait_for_a_worker(void)
{
    int status;

    if (waitpid(-1, &status, 0) > 0) {
        running = running - 1;
        if (status != 0) {
            a_worker_failed = 1;
        }
    }
}

static void walk_in_workers(void)
{
    int shard;

    for (shard = 0; shard < shards; shard++) {
        while (running >= workers) {
            wait_for_a_worker();
        }
        fflush(stdout);
        if (fork() == 0) {
            report = mmap(NULL, sizeof(*report), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0);
            setvbuf(stdout, NULL, _IOLBF, 0);
            walk_the_visit(shard);
            fflush(stdout);
            _exit(totals[OUTCOME_LOCKED] + totals[OUTCOME_CRASHED] + totals[OUTCOME_STORY_KEPT] + totals[OUTCOME_EARLY_MARK] > 0);
        }
        running = running + 1;
    }
}

static int is_visit_to_walk(int visit)
{
    int earlier;

    if (only_tick != 0) {
        return visits[visit].began_at <= only_tick && visits[visit].ended_at > only_tick;
    }
    for (earlier = 0; earlier < visit && !walks_every_visit; earlier++) {
        if (strcmp(visits[earlier].script, visits[visit].script) == 0 && visits[earlier].first_step == visits[visit].first_step) {
            return 0;
        }
    }
    return only_script == NULL || strstr(visits[visit].script, only_script) != NULL;
}

static void *shared_memory(size_t size)
{
    void *memory;

    memory = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0);
    if (memory == MAP_FAILED) {
        perror("mmap");
        exit(2);
    }
    return memory;
}

int main(int argument_count, char **arguments)
{
    int index;

    for (index = 1; index + 1 < argument_count; index += 2) {
        if (strcmp(arguments[index], "--scripts") == 0) {
            scripts_folder = arguments[index + 1];
        } else if (strcmp(arguments[index], "--stride") == 0) {
            stride = (unsigned int)atoi(arguments[index + 1]);
        } else if (strcmp(arguments[index], "--workers") == 0) {
            workers = atoi(arguments[index + 1]);
        } else if (strcmp(arguments[index], "--shards") == 0) {
            shards = atoi(arguments[index + 1]);
        } else if (strcmp(arguments[index], "--pairs") == 0) {
            walks_pairs = atoi(arguments[index + 1]);
        } else if (strcmp(arguments[index], "--saves-only") == 0) {
            walks_saves_only = atoi(arguments[index + 1]);
        } else if (strcmp(arguments[index], "--script") == 0) {
            only_script = arguments[index + 1];
        } else if (strcmp(arguments[index], "--seconds") == 0) {
            seconds_most = atoi(arguments[index + 1]);
        } else if (strcmp(arguments[index], "--every-visit") == 0) {
            walks_every_visit = atoi(arguments[index + 1]);
        } else if (strcmp(arguments[index], "--tick") == 0) {
            only_tick = (unsigned int)strtoul(arguments[index + 1], NULL, 10);
        } else if (strcmp(arguments[index], "--action") == 0) {
            only_action = arguments[index + 1];
        } else if (strcmp(arguments[index], "--trace") == 0) {
            prints_every_child = atoi(arguments[index + 1]);
        } else {
            fprintf(stderr, "unknown argument %s\n", arguments[index]);
            return 2;
        }
    }
    if (scripts_folder == NULL) {
        fprintf(stderr, "pass --scripts <folder>\n");
        return 2;
    }
    started_at = time(NULL);
    states_that_end = shared_memory(STATE_TABLE_SIZE * sizeof(states_that_end[0]));
    unsolved_branches = shared_memory(UNSOLVED_MOST * sizeof(unsolved_branches[0]));
    unsolved_count = shared_memory(sizeof(*unsolved_count));
    load_the_game();
    record_the_visits();
    start_the_game();
    for (index = 0; index < visit_count; index++) {
        visit_now = index;
        if (is_visit_to_walk(index)) {
            walk_in_workers();
        }
        an_exit_was_seen = 0;
        while (!an_exit_was_seen && !machine.is_finished) {
            tick_the_route();
        }
    }
    while (running > 0) {
        wait_for_a_worker();
    }
    report_the_unsolved();
    return a_worker_failed;
}
