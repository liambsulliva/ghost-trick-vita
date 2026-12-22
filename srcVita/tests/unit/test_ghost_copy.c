#include <stdio.h>
#include <string.h>
#include "script_classes.h"
#include "script_machine.h"
#include "test_support.h"

#define START_CORE 0
#define BODY 1
#define LAMP 2
#define NO_CORE_HELD (-1)
#define FADE_IN_TICKS 60
#define HOLD_TICKS 60
#define VANISH_TICKS 100
#define MOMENT_TICKS 45
#define FALL_TICKS 100

static struct script_machine machine;
static const struct script_outputs no_outputs;

static void place(int index, const char *name, unsigned int class_id)
{
    machine.objects[index].name = name;
    machine.objects[index].actor.exists = 1;
    machine.objects[index].actor.is_visible = 1;
    machine.objects[index].actor.class_id = class_id;
}

static void start_a_puzzle_with_the_soul_on_its_start_core(void)
{
    script_machine_init(&machine, &no_outputs, SCRIPT_TIMING_REMASTER, NULL);
    machine.object_count = 3;
    place(START_CORE, "souldead", SCRIPT_CLASS_GMK_SOUL_DEAD);
    place(BODY, "linnedead", SCRIPT_CLASS_HUM_PAST_DEAD);
    place(LAMP, "lamp", SCRIPT_CLASS_GMK_COMMON_DEAD);
    machine.soul.active_object = START_CORE;
}

static void run_ticks(int ticks)
{
    int tick;

    for (tick = 0; tick < ticks; tick++) {
        script_ghost_copies_update(&machine);
    }
}

static int shown(int index)
{
    return script_ghost_copy_shown_level(&machine.objects[index].actor.ghost_copy);
}

static void test_a_past_dead_body_shows_a_full_copy_and_never_draws_itself(void)
{
    start_a_puzzle_with_the_soul_on_its_start_core();
    run_ticks(1);
    CHECK_INT(shown(BODY), SCRIPT_GHOST_COPY_LEVEL_FULL);
    CHECK_INT(shown(LAMP), -1);
    CHECK(!script_class_draws_in_living_view(SCRIPT_CLASS_HUM_PAST_DEAD));
    CHECK(!script_class_draws_in_soul_view(SCRIPT_CLASS_HUM_PAST_DEAD_MISSILE));
}

static void test_a_body_shown_again_fades_its_copy_back_in(void)
{
    start_a_puzzle_with_the_soul_on_its_start_core();
    run_ticks(1);
    machine.objects[BODY].actor.is_visible = 0;
    run_ticks(1);
    CHECK_INT(shown(BODY), 0);
    machine.objects[BODY].actor.is_visible = 1;
    run_ticks(FADE_IN_TICKS / 2);
    CHECK(shown(BODY) > 0);
    CHECK(shown(BODY) < SCRIPT_GHOST_COPY_LEVEL_FULL);
    run_ticks(FADE_IN_TICKS);
    CHECK_INT(shown(BODY), SCRIPT_GHOST_COPY_LEVEL_FULL);
}

static void test_leaving_the_start_core_holds_then_fades_the_body_and_the_core(void)
{
    start_a_puzzle_with_the_soul_on_its_start_core();
    run_ticks(10);
    machine.soul.active_object = LAMP;
    run_ticks(HOLD_TICKS - 1);
    CHECK_INT(shown(BODY), SCRIPT_GHOST_COPY_LEVEL_FULL);
    CHECK_INT(shown(START_CORE), SCRIPT_GHOST_COPY_LEVEL_FULL);
    run_ticks(VANISH_TICKS / 2);
    CHECK(shown(BODY) > 0);
    CHECK(shown(BODY) < SCRIPT_GHOST_COPY_LEVEL_FULL);
    CHECK_INT(shown(START_CORE), shown(BODY));
    run_ticks(VANISH_TICKS);
    CHECK_INT(shown(BODY), 0);
    CHECK_INT(shown(START_CORE), 0);
    CHECK(machine.objects[BODY].actor.ghost_copy.is_gone);
    machine.soul.active_object = START_CORE;
    run_ticks(HOLD_TICKS);
    CHECK_INT(shown(BODY), 0);
}

static void test_a_start_core_and_body_show_before_the_soul_lands_and_retire_on_another_core(void)
{
    start_a_puzzle_with_the_soul_on_its_start_core();
    machine.soul.active_object = NO_CORE_HELD;
    run_ticks(HOLD_TICKS + VANISH_TICKS + 10);
    CHECK_INT(shown(START_CORE), SCRIPT_GHOST_COPY_LEVEL_FULL);
    CHECK_INT(shown(BODY), SCRIPT_GHOST_COPY_LEVEL_FULL);
    machine.soul.active_object = START_CORE;
    run_ticks(1);
    CHECK_INT(shown(START_CORE), SCRIPT_GHOST_COPY_LEVEL_FULL);
    CHECK_INT(shown(BODY), SCRIPT_GHOST_COPY_LEVEL_FULL);
    machine.soul.active_object = LAMP;
    run_ticks(HOLD_TICKS - 1);
    CHECK_INT(shown(BODY), SCRIPT_GHOST_COPY_LEVEL_FULL);
    run_ticks(VANISH_TICKS + 1);
    CHECK_INT(shown(START_CORE), 0);
    CHECK_INT(shown(BODY), 0);

    start_a_puzzle_with_the_soul_on_its_start_core();
    machine.soul.active_object = NO_CORE_HELD;
    run_ticks(1);
    CHECK_INT(shown(START_CORE), SCRIPT_GHOST_COPY_LEVEL_FULL);
    CHECK_INT(shown(BODY), SCRIPT_GHOST_COPY_LEVEL_FULL);
    machine.soul.active_object = LAMP;
    run_ticks(1);
    CHECK_INT(shown(START_CORE), 0);
    CHECK_INT(shown(BODY), 0);

    start_a_puzzle_with_the_soul_on_its_start_core();
    machine.soul.active_object = NO_CORE_HELD;
    snprintf(machine.soul_core_kept_for_the_retry, sizeof(machine.soul_core_kept_for_the_retry), "%s", "lamp");
    run_ticks(1);
    CHECK_INT(shown(START_CORE), 0);
    CHECK_INT(shown(BODY), 0);

    start_a_puzzle_with_the_soul_on_its_start_core();
    machine.soul.active_object = NO_CORE_HELD;
    machine.game_start_at = 3;
    run_ticks(1);
    CHECK_INT(shown(START_CORE), -1);
    CHECK_INT(shown(BODY), -1);
    machine.game_start_at = -1;
    run_ticks(1);
    CHECK_INT(shown(START_CORE), SCRIPT_GHOST_COPY_LEVEL_FULL);
    CHECK_INT(shown(BODY), SCRIPT_GHOST_COPY_LEVEL_FULL);
}

static void test_body_declared_before_its_start_core_fades_when_the_soul_leaves(void)
{
    script_machine_init(&machine, &no_outputs, SCRIPT_TIMING_REMASTER, NULL);
    machine.object_count = 3;
    place(0, "linne_dead", SCRIPT_CLASS_HUM_PAST_DEAD);
    place(1, "linne_dead_core", SCRIPT_CLASS_GMK_SOUL_DEAD);
    place(2, "lamp", SCRIPT_CLASS_GMK_COMMON_DEAD);
    machine.soul.active_object = NO_CORE_HELD;
    run_ticks(5);
    CHECK_INT(shown(0), SCRIPT_GHOST_COPY_LEVEL_FULL);
    CHECK_INT(shown(1), SCRIPT_GHOST_COPY_LEVEL_FULL);
    machine.soul.active_object = 1;
    run_ticks(5);
    machine.soul.active_object = 2;
    run_ticks(HOLD_TICKS - 1);
    CHECK_INT(shown(0), SCRIPT_GHOST_COPY_LEVEL_FULL);
    CHECK_INT(shown(1), SCRIPT_GHOST_COPY_LEVEL_FULL);
    run_ticks(VANISH_TICKS + 1);
    CHECK_INT(shown(0), 0);
    CHECK_INT(shown(1), 0);
}

static void test_a_retry_that_starts_the_soul_on_another_core_shows_no_body(void)
{
    start_a_puzzle_with_the_soul_on_its_start_core();
    machine.soul.active_object = LAMP;
    run_ticks(1);
    CHECK_INT(shown(BODY), 0);
    machine.soul.active_object = START_CORE;
    run_ticks(HOLD_TICKS);
    CHECK_INT(shown(BODY), 0);
}

static void test_a_film_frame_puts_the_body_away_for_good(void)
{
    start_a_puzzle_with_the_soul_on_its_start_core();
    machine.film_frame_is_on = 1;
    run_ticks(1);
    CHECK_INT(shown(BODY), 0);
    machine.film_frame_is_on = 0;
    run_ticks(HOLD_TICKS);
    CHECK_INT(shown(BODY), 0);
    start_a_puzzle_with_the_soul_on_its_start_core();
    run_ticks(1);
    machine.film_frame_is_on = 1;
    run_ticks(1);
    CHECK_INT(shown(BODY), 0);
    machine.film_frame_is_on = 0;
    run_ticks(FADE_IN_TICKS * 2);
    CHECK_INT(shown(BODY), 0);
}

static void test_missiles_body_follows_the_same_rule(void)
{
    start_a_puzzle_with_the_soul_on_its_start_core();
    machine.objects[START_CORE].actor.class_id = SCRIPT_CLASS_GMK_SOUL_DEAD_MISSILE;
    machine.objects[BODY].actor.class_id = SCRIPT_CLASS_HUM_PAST_DEAD_MISSILE;
    machine.soul.active_object = LAMP;
    run_ticks(1);
    CHECK_INT(shown(BODY), 0);
    start_a_puzzle_with_the_soul_on_its_start_core();
    machine.objects[START_CORE].actor.class_id = SCRIPT_CLASS_GMK_SOUL_DEAD_MISSILE;
    machine.objects[BODY].actor.class_id = SCRIPT_CLASS_HUM_PAST_DEAD_MISSILE;
    run_ticks(1);
    CHECK_INT(shown(BODY), SCRIPT_GHOST_COPY_LEVEL_FULL);
}

static void test_the_body_and_the_core_show_for_a_moment_and_return_with_the_next(void)
{
    start_a_puzzle_with_the_soul_on_its_start_core();
    run_ticks(200);
    CHECK_INT(shown(BODY), SCRIPT_GHOST_COPY_LEVEL_FULL);
    script_ghost_copies_show_for_a_moment(&machine);
    run_ticks(MOMENT_TICKS - 1);
    CHECK_INT(shown(BODY), SCRIPT_GHOST_COPY_LEVEL_FULL);
    run_ticks(FALL_TICKS / 2);
    CHECK(shown(BODY) > 10);
    CHECK(shown(BODY) < 20);
    CHECK_INT(shown(START_CORE), shown(BODY));
    run_ticks(FALL_TICKS);
    CHECK_INT(shown(BODY), 0);
    CHECK_INT(shown(START_CORE), 0);
    script_ghost_copies_show_for_a_moment(&machine);
    run_ticks(1);
    CHECK_INT(shown(BODY), SCRIPT_GHOST_COPY_LEVEL_FULL);
    CHECK_INT(shown(START_CORE), SCRIPT_GHOST_COPY_LEVEL_FULL);
}

static void test_the_trick_time_banner_starts_the_moment_and_a_plain_mark_does_not(void)
{
    start_a_puzzle_with_the_soul_on_its_start_core();
    run_ticks(1);
    script_soul_start_player_mark(&machine);
    run_ticks(MOMENT_TICKS + FALL_TICKS);
    CHECK_INT(shown(BODY), SCRIPT_GHOST_COPY_LEVEL_FULL);
    machine.eyecatch_ticks_left = 1;
    machine.eyecatch_marks_the_core = 1;
    (void)script_soul_step_eyecatch(&machine);
    run_ticks(MOMENT_TICKS + FALL_TICKS);
    CHECK_INT(shown(BODY), 0);
    script_soul_start_player_mark(&machine);
    run_ticks(1);
    CHECK_INT(shown(BODY), 0);
    script_machine_set_swirl_with_effect(&machine, 1, 1);
    script_machine_set_swirl_with_effect(&machine, 0, 1);
    run_ticks(1);
    CHECK_INT(shown(BODY), SCRIPT_GHOST_COPY_LEVEL_FULL);
}

static void test_a_paused_world_keeps_the_body_shown(void)
{
    start_a_puzzle_with_the_soul_on_its_start_core();
    run_ticks(1);
    script_ghost_copies_show_for_a_moment(&machine);
    machine.pause_bit = 1;
    run_ticks(MOMENT_TICKS + FALL_TICKS);
    CHECK_INT(shown(BODY), SCRIPT_GHOST_COPY_LEVEL_FULL);
    machine.soul.active_object = LAMP;
    run_ticks(HOLD_TICKS + VANISH_TICKS + 1);
    CHECK_INT(shown(BODY), 0);
    machine.pause_bit = 0;
    script_ghost_copies_show_for_a_moment(&machine);
    run_ticks(1);
    CHECK_INT(shown(BODY), 0);
}

static void test_a_body_lies_over_every_object_at_any_level(void)
{
    int level;

    for (level = 0; level <= 15; level++) {
        CHECK(script_class_layer(SCRIPT_CLASS_HUM_PAST_DEAD, 10, 200) > script_class_layer(SCRIPT_CLASS_GMK_COMMON_DEAD, level, 0));
        CHECK(script_class_layer(SCRIPT_CLASS_HUM_PAST_DEAD_MISSILE, level, 200) > script_class_layer(SCRIPT_CLASS_HUMAN, 0, 0));
    }
    CHECK(script_class_layer(SCRIPT_CLASS_HUMAN, 5, 9) > script_class_layer(SCRIPT_CLASS_HUMAN, 6, 0));
    CHECK(script_class_layer(SCRIPT_CLASS_HUMAN, 5, 8) > script_class_layer(SCRIPT_CLASS_HUMAN, 5, 9));
}

static void test_a_script_fades_a_body_that_shows_and_leaves_a_hidden_one(void)
{
    start_a_puzzle_with_the_soul_on_its_start_core();
    run_ticks(1);
    script_soul_run_command(&machine, "Exception", "FadeoutPastDead");
    run_ticks(MOMENT_TICKS - 1);
    CHECK_INT(shown(BODY), SCRIPT_GHOST_COPY_LEVEL_FULL);
    run_ticks(FALL_TICKS + 1);
    CHECK_INT(shown(BODY), 0);
    CHECK_INT(shown(START_CORE), 0);
    script_soul_run_command(&machine, "Exception", "FadeoutPastDead");
    run_ticks(1);
    CHECK_INT(shown(BODY), 0);
}

int main(void)
{
    test_a_script_fades_a_body_that_shows_and_leaves_a_hidden_one();
    test_the_trick_time_banner_starts_the_moment_and_a_plain_mark_does_not();
    test_the_body_and_the_core_show_for_a_moment_and_return_with_the_next();
    test_a_paused_world_keeps_the_body_shown();
    test_a_body_lies_over_every_object_at_any_level();
    test_a_past_dead_body_shows_a_full_copy_and_never_draws_itself();
    test_a_body_shown_again_fades_its_copy_back_in();
    test_leaving_the_start_core_holds_then_fades_the_body_and_the_core();
    test_a_start_core_and_body_show_before_the_soul_lands_and_retire_on_another_core();
    test_body_declared_before_its_start_core_fades_when_the_soul_leaves();
    test_a_retry_that_starts_the_soul_on_another_core_shows_no_body();
    test_a_film_frame_puts_the_body_away_for_good();
    test_missiles_body_follows_the_same_rule();
    return test_finish("unit/ghost_copy");
}
