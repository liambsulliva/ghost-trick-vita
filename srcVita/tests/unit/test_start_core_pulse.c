#include <stdio.h>
#include <string.h>
#include "fakes/fake_platform.h"
#include "fakes/fake_reader.h"
#include "fakes/fake_renderer.h"
#include "fakes/fake_texture_files.h"
#include "scene_stage.h"
#include "script_classes.h"
#include "script_machine.h"
#include "script_tables.h"
#include "script_view.h"
#include "texture_cache.h"
#include "test_support.h"

#define START_CORE 0
#define LAMP 1
#define PERIOD 75
#define TICKS_UNTIL_GONE 200
#define CHECK_NEAR(actual, expected, slack) CHECK((actual) - (expected) < (slack) && (expected) - (actual) < (slack))

static struct script_machine machine;
static struct script_tables tables;
static float opacity_told;
static int pulse_calls;

static void on_pulse(float x, float y, float opacity)
{
    (void)x;
    (void)y;
    opacity_told = opacity;
    pulse_calls = pulse_calls + 1;
}

static const struct script_outputs outputs = { .soul_start_pulsed = on_pulse };

static void place(int index, const char *name, unsigned int class_id)
{
    machine.objects[index].name = name;
    machine.objects[index].main_vm.has_ended = 1;
    machine.objects[index].actor.exists = 1;
    machine.objects[index].actor.is_visible = 1;
    machine.objects[index].actor.has_core = 1;
    machine.objects[index].actor.class_id = class_id;
}

static void tick(void)
{
    script_machine_tick(&machine);
}

static void start_a_rescue(unsigned int class_id)
{
    script_machine_init(&machine, &outputs, SCRIPT_TIMING_REMASTER, NULL);
    machine.object_count = 2;
    place(START_CORE, "souldead", class_id);
    place(LAMP, "lamp", SCRIPT_CLASS_GMK_COMMON_DEAD);
    script_soul_set_first_core(&machine, START_CORE, 0);
    opacity_told = -1.0f;
    tick();
}

static void check_it_glows_through_the_talk_and_both_worlds(unsigned int class_id)
{
    int index;

    start_a_rescue(class_id);
    CHECK_NEAR(opacity_told, 1.0f, 0.01f);
    machine.pause_bit = 1;
    machine.talk_is_open = 1;
    machine.talk.phase = SCRIPT_TALK_WAITING;
    for (index = 0; index < 3 * PERIOD; index++) {
        tick();
        CHECK_NEAR(opacity_told, 1.0f, 0.01f);
    }
    machine.pause_bit = 0;
    machine.talk_is_open = 0;
    machine.talk.phase = SCRIPT_TALK_CLOSED;
    machine.soul.is_on = 1;
    tick();
    CHECK_NEAR(opacity_told, 1.0f, 0.01f);
    machine.swirl_is_on = 1;
    tick();
    CHECK_NEAR(opacity_told, 0.0f, 0.01f);
    machine.swirl_is_on = 0;
    tick();
    CHECK_NEAR(opacity_told, 1.0f, 0.01f);
}

static void test_it_fades_once_the_soul_leaves(void)
{
    int index;

    start_a_rescue(SCRIPT_CLASS_GMK_SOUL_DEAD);
    script_soul_set_first_core(&machine, LAMP, 0);
    tick();
    CHECK_NEAR(opacity_told, 1.0f, 0.01f);
    for (index = 0; index < TICKS_UNTIL_GONE; index++) {
        tick();
    }
    CHECK_NEAR(opacity_told, 0.0f, 0.01f);
}

static void test_a_start_core_the_soul_never_held_stays_dark(void)
{
    script_machine_init(&machine, &outputs, SCRIPT_TIMING_REMASTER, NULL);
    machine.object_count = 2;
    place(START_CORE, "souldead", SCRIPT_CLASS_GMK_SOUL_DEAD);
    place(LAMP, "lamp", SCRIPT_CLASS_GMK_COMMON_DEAD);
    script_soul_set_first_core(&machine, LAMP, 0);
    tick();
    CHECK_NEAR(opacity_told, 0.0f, 0.01f);
}

static void test_it_glows_with_the_body_before_the_soul_core_is_assigned(void)
{
    int index;

    script_machine_init(&machine, &outputs, SCRIPT_TIMING_REMASTER, NULL);
    machine.object_count = 3;
    place(START_CORE, "souldead", SCRIPT_CLASS_GMK_SOUL_DEAD);
    place(LAMP, "lamp", SCRIPT_CLASS_GMK_COMMON_DEAD);
    place(2, "linnedead", SCRIPT_CLASS_HUM_PAST_DEAD);
    machine.objects[START_CORE].actor.is_visible = 0;
    opacity_told = -1.0f;
    tick();
    CHECK_NEAR(opacity_told, 0.0f, 0.01f);
    CHECK_INT(script_ghost_copy_shown_level(&machine.objects[2].actor.ghost_copy), SCRIPT_GHOST_COPY_LEVEL_FULL);

    machine.objects[START_CORE].actor.disabled_cores = 1;
    machine.objects[START_CORE].actor.is_visible = 1;
    tick();
    CHECK_NEAR(opacity_told, 0.0f, 0.01f);

    machine.objects[START_CORE].actor.disabled_cores = 0;
    tick();
    CHECK_NEAR(opacity_told, 1.0f, 0.01f);

    script_soul_set_first_core(&machine, START_CORE, 0);
    tick();
    CHECK_NEAR(opacity_told, 1.0f, 0.01f);
    CHECK_INT(script_ghost_copy_shown_level(&machine.objects[2].actor.ghost_copy), SCRIPT_GHOST_COPY_LEVEL_FULL);

    script_soul_set_first_core(&machine, LAMP, 0);
    for (index = 0; index < TICKS_UNTIL_GONE; index++) {
        tick();
    }
    CHECK_NEAR(opacity_told, 0.0f, 0.01f);
    CHECK_INT(script_ghost_copy_shown_level(&machine.objects[2].actor.ghost_copy), 0);

    script_machine_init(&machine, &outputs, SCRIPT_TIMING_REMASTER, NULL);
    machine.object_count = 3;
    place(START_CORE, "souldead", SCRIPT_CLASS_GMK_SOUL_DEAD);
    place(LAMP, "lamp", SCRIPT_CLASS_GMK_COMMON_DEAD);
    place(2, "linnedead", SCRIPT_CLASS_HUM_PAST_DEAD);
    snprintf(machine.soul_core_kept_for_the_retry, sizeof(machine.soul_core_kept_for_the_retry), "%s", "lamp");
    opacity_told = -1.0f;
    tick();
    CHECK_NEAR(opacity_told, 0.0f, 0.01f);
    CHECK_INT(script_ghost_copy_shown_level(&machine.objects[2].actor.ghost_copy), 0);
}

static void test_it_starts_at_full_after_init_and_keeps_pulsing_through_trick(void)
{
    int banner_ticks;

    script_machine_init(&machine, &outputs, SCRIPT_TIMING_REMASTER, NULL);
    machine.object_count = 3;
    place(START_CORE, "carcass", SCRIPT_CLASS_GMK_SOUL_DEAD);
    place(LAMP, "lamp", SCRIPT_CLASS_GMK_COMMON_DEAD);
    place(2, "carcass_silhouette", SCRIPT_CLASS_HUM_PAST_DEAD);
    machine.objects[START_CORE].actor.is_visible = 0;
    machine.game_start_at = 3;
    opacity_told = -1.0f;
    tick();
    CHECK_NEAR(opacity_told, 0.0f, 0.01f);
    machine.objects[START_CORE].actor.is_visible = 1;
    tick();
    CHECK_NEAR(opacity_told, 0.0f, 0.01f);

    machine.game_start_at = -1;
    script_soul_set_first_core(&machine, START_CORE, 0);
    tick();
    CHECK_INT(machine.objects[START_CORE].actor.ghost_copy.is_fading_in, 0);
    CHECK_INT(script_ghost_copy_shown_level(&machine.objects[START_CORE].actor.ghost_copy), SCRIPT_GHOST_COPY_LEVEL_FULL);
    CHECK_INT(script_ghost_copy_shown_level(&machine.objects[2].actor.ghost_copy), SCRIPT_GHOST_COPY_LEVEL_FULL);
    CHECK_NEAR(opacity_told, 1.0f, 0.01f);

    script_soul_run_command(&machine, "EyeCatch", "Trick");
    CHECK(machine.eyecatch_ticks_left > 0);
    banner_ticks = machine.eyecatch_ticks_left;
    pulse_calls = 0;
    while (machine.eyecatch_ticks_left > 0) {
        opacity_told = -1.0f;
        tick();
        CHECK_NEAR(opacity_told, 1.0f, 0.01f);
    }
    CHECK_INT(pulse_calls, banner_ticks);
}

static float width_drawn(const char *name)
{
    const struct cached_texture *entry;
    renderer_texture wanted;
    float widest;
    int index;

    entry = texture_cache_use_or_start_loading(name);
    CHECK(entry != NULL && entry->state == CACHED_TEXTURE_READY);
    if (entry == NULL || entry->state != CACHED_TEXTURE_READY) {
        return 0.0f;
    }
    wanted = entry->texture;
    fake_renderer_clear_draws();
    script_view_draw_on_world();
    widest = 0.0f;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        if (fake_renderer_draw(index)->texture == wanted && fake_renderer_draw(index)->screen_area.width > widest) {
            widest = fake_renderer_draw(index)->screen_area.width;
        }
    }
    return widest;
}

static void test_it_swells_and_sends_out_a_ring(void)
{
    float smallest;
    float first_ring;
    int index;

    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_files_add_rgba_texture("tex/soul_blob.gtex", 8, 8);
    fake_files_add_rgba_texture("tex/core_ring.gtex", 8, 8);
    texture_cache_init("tex", 1u << 20);
    scene_stage_reset();
    script_tables_clear(&tables);
    script_view_start(&tables);
    for (index = 0; index < 8; index++) {
        texture_cache_begin_frame();
        script_view_advance();
        texture_cache_upload_finished_reads(64);
    }
    script_view_soul_start_pulsed(100.0f, 100.0f, 0.0f);
    CHECK_NEAR(width_drawn("soul_blob"), 0.0f, 0.01f);
    script_view_soul_start_pulsed(100.0f, 100.0f, 1.0f);
    smallest = width_drawn("soul_blob");
    CHECK(smallest > 0.0f);
    CHECK_NEAR(width_drawn("core_ring"), 0.0f, 0.01f);
    for (index = 0; index < 21; index++) {
        script_view_soul_start_pulsed(100.0f, 100.0f, 1.0f);
    }
    first_ring = width_drawn("core_ring");
    CHECK(first_ring > 0.0f);
    for (index = 0; index < 15; index++) {
        script_view_soul_start_pulsed(100.0f, 100.0f, 1.0f);
    }
    CHECK(width_drawn("core_ring") > first_ring);
    CHECK_NEAR(width_drawn("soul_blob") / smallest, 56.0f / 41.0f, 0.01f);
    for (index = 36; index < PERIOD; index++) {
        script_view_soul_start_pulsed(100.0f, 100.0f, 1.0f);
    }
    CHECK_NEAR(width_drawn("soul_blob"), smallest, 0.01f);
}

int main(void)
{
    check_it_glows_through_the_talk_and_both_worlds(SCRIPT_CLASS_GMK_SOUL_DEAD);
    check_it_glows_through_the_talk_and_both_worlds(SCRIPT_CLASS_GMK_SOUL_DEAD_MISSILE);
    test_it_fades_once_the_soul_leaves();
    test_a_start_core_the_soul_never_held_stays_dark();
    test_it_glows_with_the_body_before_the_soul_core_is_assigned();
    test_it_starts_at_full_after_init_and_keeps_pulsing_through_trick();
    test_it_swells_and_sends_out_a_ring();
    fake_files_reset();
    return test_finish("unit/start_core_pulse");
}
