#include <string.h>
#include "animation_library.h"
#include "fakes/fake_platform.h"
#include "fakes/fake_reader.h"
#include "fakes/fake_renderer.h"
#include "fakes/fake_texture_files.h"
#include "scene_stage.h"
#include "scene_view.h"
#include "script_machine.h"
#include "texture_cache.h"
#include "test_support.h"

#define OP_SCREEN_FILTER 0x13
#define GRAY 1
#define NO_FILTER 0

static struct script_machine machine;
static int filter_told;

static void on_filter(int mode) { filter_told = mode; }

static int ds_art;

static int ds_art_is_on(void) { return ds_art; }

static const struct script_outputs outputs = { .screen_filter_changed = on_filter, .ds_art_is_on = ds_art_is_on };

static const char lying_body[] =
    "animation t_body\n"
    "loops 0\n"
    "frame body_00 4 -10 -40 20 40 0 0 1 1\n";

static void set_filter(unsigned int mode)
{
    struct script_vm vm;
    unsigned int words[4] = { mode, 0, 0, 0 };

    memset(&vm, 0, sizeof(vm));
    script_ops_view_run(&machine, &vm, OP_SCREEN_FILTER, words);
    CHECK_INT(filter_told, (int)mode);
}

static void start_a_gray_film(void)
{
    script_machine_init(&machine, &outputs, SCRIPT_TIMING_REMASTER, NULL);
    machine.object_count = 2;
    machine.objects[0].name = "cicel";
    machine.objects[0].actor.exists = 1;
    machine.objects[1].name = "killer";
    machine.objects[1].actor.exists = 1;
    set_filter(GRAY);
}

static void test_the_color_test_restores_only_sissel(void)
{
    start_a_gray_film();
    CHECK_INT(machine.objects[0].actor.keeps_its_colors, 0);
    script_soul_run_command(&machine, "Exception", "ColorTest");
    CHECK_INT(machine.objects[0].actor.keeps_its_colors, 1);
    CHECK_INT(machine.objects[1].actor.keeps_its_colors, 0);
    set_filter(NO_FILTER);
    CHECK_INT(machine.objects[0].actor.keeps_its_colors, 1);
    CHECK_INT(machine.objects[1].actor.keeps_its_colors, 0);
    script_motion_reload_the_colors(&machine, "killer");
    CHECK_INT(machine.objects[1].actor.keeps_its_colors, 1);
    set_filter(GRAY);
    CHECK_INT(machine.objects[0].actor.keeps_its_colors, 0);
    CHECK_INT(machine.objects[1].actor.keeps_its_colors, 0);
}

static void test_the_ds_set_spares_nothing_once_the_filter_is_off(void)
{
    ds_art = 1;
    start_a_gray_film();
    script_soul_run_command(&machine, "Exception", "ColorTest");
    CHECK_INT(machine.objects[0].actor.keeps_its_colors, 1);
    set_filter(NO_FILTER);
    CHECK_INT(machine.objects[0].actor.keeps_its_colors, 0);
    CHECK_INT(machine.new_art_keeps_its_colors, 0);
    ds_art = 0;
}

static void test_an_actor_reloads_in_color_only_after_the_mode_reset(void)
{
    start_a_gray_film();
    script_motion_reload_the_colors(&machine, "killer");
    CHECK_INT(machine.objects[1].actor.keeps_its_colors, 0);
    script_soul_run_command(&machine, "Exception", "ObjColorModeReset");
    CHECK_INT(machine.objects[1].actor.keeps_its_colors, 0);
    script_motion_reload_the_colors(&machine, "killer");
    CHECK_INT(machine.objects[1].actor.keeps_its_colors, 1);
    CHECK_INT(machine.objects[0].actor.keeps_its_colors, 0);
    set_filter(GRAY);
    CHECK_INT(machine.objects[1].actor.keeps_its_colors, 0);
}

static void test_a_palette_reload_in_the_same_tick_sees_the_reset(void)
{
    static const unsigned char strings[] = "GameApp\0Exception\0ObjColorModeReset\0killer";
    enum {
        exception = sizeof("GameApp"),
        reset = exception + sizeof("Exception"),
        actor = reset + sizeof("ObjColorModeReset")
    };
    static unsigned char code[] = {
        0x1d, 0, 0, 0, exception, 0, reset, 0,
        0xaf, 0, actor, 0,
        0x2f, 0, 1, 0
    };
    struct script_file *file;

    start_a_gray_film();
    machine.objects[0].is_sleeping = 1;
    machine.objects[1].is_sleeping = 1;
    file = &machine.sources[0].file;
    file->code = code;
    file->word_count = sizeof(code) / SCRIPT_FILE_BYTES_PER_WORD;
    file->strings = strings;
    file->string_size = sizeof(strings);
    machine.runner.kind = SCRIPT_VM_RUNNER;
    machine.runner.source = &machine.sources[0];
    machine.has_runner = 1;
    script_machine_tick(&machine);
    CHECK_INT(machine.objects[1].actor.keeps_its_colors, 1);
    CHECK_INT(machine.objects[0].actor.keeps_its_colors, 0);
}

static void test_screen_still_holds_later_handlers_and_objects_for_the_tick(void)
{
    static const unsigned char strings[] = "GameApp\0Exception\0ObjColorModeReset\0killer\0other";
    enum {
        exception = sizeof("GameApp"),
        reset = exception + sizeof("Exception"),
        actor_killer = reset + sizeof("ObjColorModeReset"),
        actor_other = actor_killer + sizeof("killer"),
        handler_1_pc = 15,
        handler_2_pc = 20
    };
    static unsigned char code[] = {
        0x2f, 0, 2, 0,
        0xf3, 0, 1, 0,
        0x2f, 0, 2, 0,
        0xf3, 0, 1, 0,
        0x2f, 0, 2, 0,
        0x1d, 0, 0, 0, exception, 0, reset, 0,
        0x13, 0x01,
        0x2f, 0, 8, 0,
        0xaf, 0, actor_killer, 0,
        0x13, 0x01,
        0x2f, 0, 8, 0,
        0xaf, 0, actor_other, 0,
        0x13, 0x01
    };
    struct script_file *file;
    int tick;

    script_machine_init(&machine, &outputs, SCRIPT_TIMING_REMASTER, NULL);
    file = &machine.sources[0].file;
    file->code = code;
    file->word_count = sizeof(code) / SCRIPT_FILE_BYTES_PER_WORD;
    file->strings = strings;
    file->string_size = sizeof(strings);
    machine.object_count = 4;

    machine.objects[0].name = "stage";
    machine.objects[0].main_vm.has_ended = 1;
    machine.objects[0].idle_handler = SCRIPT_NO_SELECTION;
    machine.objects[0].handler_count = 2;
    machine.objects[0].handlers[0].is_busy = 1;
    machine.objects[0].handlers[0].vm.kind = SCRIPT_VM_HANDLER;
    machine.objects[0].handlers[0].vm.owner = &machine.objects[0];
    machine.objects[0].handlers[0].vm.source = &machine.sources[0];
    machine.objects[0].handlers[0].vm.selected_object = SCRIPT_NO_SELECTION;
    machine.objects[0].handlers[0].vm.pc = 0;
    machine.objects[0].handlers[0].vm.start_pc = 0;
    machine.objects[0].handlers[1].is_busy = 1;
    machine.objects[0].handlers[1].vm.kind = SCRIPT_VM_HANDLER;
    machine.objects[0].handlers[1].vm.owner = &machine.objects[0];
    machine.objects[0].handlers[1].vm.source = &machine.sources[0];
    machine.objects[0].handlers[1].vm.selected_object = SCRIPT_NO_SELECTION;
    machine.objects[0].handlers[1].vm.pc = handler_1_pc;
    machine.objects[0].handlers[1].vm.start_pc = handler_1_pc;

    machine.objects[1].name = "killer";
    machine.objects[1].actor.exists = 1;
    machine.objects[1].is_sleeping = 1;

    machine.objects[2].name = "other";
    machine.objects[2].actor.exists = 1;
    machine.objects[2].main_vm.has_ended = 1;
    machine.objects[2].main_vm.pause_class = PAUSE_CLASS_FREE;
    machine.objects[2].idle_handler = SCRIPT_NO_SELECTION;
    machine.objects[2].handler_count = 1;
    machine.objects[2].handlers[0].is_busy = 1;
    machine.objects[2].handlers[0].vm.kind = SCRIPT_VM_HANDLER;
    machine.objects[2].handlers[0].vm.owner = &machine.objects[2];
    machine.objects[2].handlers[0].vm.source = &machine.sources[0];
    machine.objects[2].handlers[0].vm.selected_object = SCRIPT_NO_SELECTION;
    machine.objects[2].handlers[0].vm.pc = handler_2_pc;
    machine.objects[2].handlers[0].vm.start_pc = handler_2_pc;

    machine.objects[3].name = "bystander";
    machine.objects[3].actor.exists = 1;
    machine.objects[3].is_sleeping = 1;

    set_filter(GRAY);
    for (tick = 0; tick < 4; tick++) {
        script_machine_tick(&machine);
    }
    CHECK_INT(machine.screen_still_hold, 1);
    CHECK_INT(script_machine_vm_is_paused(&machine, &machine.objects[0].handlers[1].vm), 1);
    CHECK_INT(script_machine_vm_is_paused(&machine, &machine.objects[2].handlers[0].vm), 1);
    script_machine_tick(&machine);
    CHECK_INT(machine.screen_still_hold, 0);
    for (tick = 5; tick < 11; tick++) {
        script_machine_tick(&machine);
    }
    CHECK_INT(machine.objects[1].actor.keeps_its_colors, 0);
    CHECK_INT(machine.objects[2].actor.keeps_its_colors, 0);
    CHECK_INT(machine.objects[0].handlers[1].is_busy, 1);
    CHECK_INT(machine.objects[2].handlers[0].is_busy, 1);
    script_machine_tick(&machine);
    CHECK_INT(machine.objects[1].actor.keeps_its_colors, 1);
    CHECK_INT(machine.objects[2].actor.keeps_its_colors, 1);
    CHECK_INT(machine.objects[3].actor.keeps_its_colors, 0);
    CHECK_INT(machine.objects[0].handlers[1].is_busy, 0);
    CHECK_INT(machine.objects[2].handlers[0].is_busy, 0);
}

static void finish_every_read(void)
{
    int round;

    for (round = 0; round < 64; round++) {
        fake_reader_release_reads(64);
        texture_cache_upload_finished_reads(64);
        texture_cache_begin_frame();
    }
}

static renderer_texture texture_drawn(void)
{
    scene_view_draw_world(scene_stage_view());
    finish_every_read();
    fake_renderer_clear_draws();
    scene_view_draw_world(scene_stage_view());
    CHECK(fake_renderer_draw_count() > 0);
    return fake_renderer_draw(0)->texture;
}

static void test_the_stage_draws_the_kept_colors(void)
{
    renderer_texture in_color;

    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_files_add_rgba_texture("tex/body_00.gtex", 2, 2);
    fake_files_add("anims/t_body.anim", (const unsigned char *)lying_body, sizeof(lying_body) - 1);
    texture_cache_init("tex", 1u << 20);
    animation_library_init("anims");
    scene_stage_reset();
    scene_view_forget_held_poses();
    scene_stage_set_camera(128.0f, 96.0f);
    scene_stage_place_object("cicel", "t_body", 120.0f, 120.0f, 1, 0);
    in_color = texture_drawn();
    scene_stage_set_mono_mode(1);
    CHECK(texture_drawn() != in_color);
    scene_stage_set_object_keeps_its_colors("cicel", 1);
    CHECK(texture_drawn() == in_color);
    scene_stage_set_object_keeps_its_colors("cicel", 0);
    CHECK(texture_drawn() != in_color);
    animation_library_clear();
}

int main(void)
{
    test_the_color_test_restores_only_sissel();
    test_the_ds_set_spares_nothing_once_the_filter_is_off();
    test_an_actor_reloads_in_color_only_after_the_mode_reset();
    test_a_palette_reload_in_the_same_tick_sees_the_reset();
    test_screen_still_holds_later_handlers_and_objects_for_the_tick();
    test_the_stage_draws_the_kept_colors();
    fake_files_reset();
    return test_finish("unit/colors_kept_under_the_gray_filter");
}
