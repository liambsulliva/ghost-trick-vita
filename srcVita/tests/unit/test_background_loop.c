#include <math.h>
#include <string.h>
#include "animation_library.h"
#include "fakes/fake_platform.h"
#include "fakes/fake_reader.h"
#include "fakes/fake_renderer.h"
#include "fakes/fake_texture_files.h"
#include "scene_stage.h"
#include "scene_view.h"
#include "script_background_loop.h"
#include "script_bridge.h"
#include "script_classes.h"
#include "script_machine.h"
#include "test_support.h"
#include "texture_cache.h"

#define VIEW_WIDTH 960.0f
#define PIXELS_PER_DS_PIXEL 2.8125f
#define MARGIN_BESIDE_THE_DS_SCREEN 120.0f
#define EVERY_OBJECT_OFFSET 2
#define LAMP_OFFSET 4
#define OP_MAKE_UNIT 0x82
#define OP_FREEZE 0x96
#define OP_UNFREEZE 0x97

static struct script_machine machine;
static struct script_source source;
static struct script_vm vm;
static unsigned char bytes[SCRIPT_FILE_HEADER_SIZE + 2 + 10];
static const char strings[] = "\0\0*\0lamp\0\0";
static int picture_moves;
static int picture_position;
static int light_is_shown[2];
static int light_x[2];

static const unsigned int make_a[2] = { SCRIPT_CLASS_EFFECT_NEON_A & 0xffffu, SCRIPT_CLASS_EFFECT_NEON_A >> 16 };
static const unsigned int make_b[2] = { SCRIPT_CLASS_EFFECT_NEON_B & 0xffffu, SCRIPT_CLASS_EFFECT_NEON_B >> 16 };
static const unsigned int every_object[1] = { EVERY_OBJECT_OFFSET };
static const unsigned int only_the_lamp[1] = { LAMP_OFFSET };

static void on_background_loop(int position)
{
    picture_moves = picture_moves + 1;
    picture_position = position;
}

static void on_unit(int index, int in_use, unsigned int class_id, float x, float y, float depth)
{
    (void)class_id;
    (void)y;
    (void)depth;
    light_is_shown[index] = in_use;
    light_x[index] = (int)x;
}

static const struct script_outputs outputs = { .background_loop_moved = on_background_loop, .free_unit_changed = on_unit };

static void start_the_drive(void)
{
    memset(bytes, 0, sizeof(bytes));
    memcpy(bytes, "1LMG", 4);
    bytes[0x08] = 2;
    bytes[0x0c] = sizeof(strings) - 1;
    memcpy(&bytes[SCRIPT_FILE_HEADER_SIZE + 2], strings, sizeof(strings) - 1);
    memset(&source, 0, sizeof(source));
    CHECK_INT(script_file_open(&source.file, bytes, sizeof(bytes)), SCRIPT_FILE_OK);
    script_machine_init(&machine, &outputs, SCRIPT_TIMING_REMASTER, NULL);
    memset(&vm, 0, sizeof(vm));
    vm.selected_object = SCRIPT_NO_SELECTION;
    vm.source = &source;
    picture_moves = 0;
    script_soul_run_command(&machine, "Exception", "BgLoopOn");
    script_ops_actor_run(&machine, &vm, OP_MAKE_UNIT, make_a);
    script_ops_actor_run(&machine, &vm, OP_MAKE_UNIT, make_b);
}

static void run_ticks(int count)
{
    int tick;

    for (tick = 0; tick < count; tick++) {
        script_background_loop_step(&machine);
    }
}

static void test_the_picture_and_the_lights_move_at_native_speeds(void)
{
    start_the_drive();
    CHECK_INT(light_is_shown[0], 1);
    CHECK_INT(light_x[0], 0);
    run_ticks(1);
    CHECK_INT(picture_position, 255);
    run_ticks(8);
    CHECK_INT(picture_position, 215);
    CHECK_INT(light_x[0], 63);
    CHECK_INT(light_x[1], 81);
    run_ticks(27);
    CHECK_INT(light_x[0], 252);
    run_ticks(1);
    CHECK_INT(light_x[0], 0);
}

static void check_nothing_moves(void)
{
    int moves;
    int x;

    moves = picture_moves;
    x = light_x[0];
    run_ticks(5);
    CHECK_INT(picture_moves, moves);
    CHECK_INT(light_x[0], x);
}

static void test_everything_holds_when_the_loop_is_off_or_the_world_is(void)
{
    start_the_drive();
    run_ticks(3);
    machine.pause_bit = 1;
    check_nothing_moves();
    machine.pause_bit = 0;
    machine.soul.is_on = 1;
    check_nothing_moves();
    machine.soul.is_on = 0;
    script_soul_run_command(&machine, "Exception", "BgLoopOff");
    check_nothing_moves();
    CHECK_INT(light_is_shown[0], 1);
}

static void test_hiding_every_object_hides_the_lights_too(void)
{
    start_the_drive();
    script_ops_actor_run(&machine, &vm, OP_FREEZE, only_the_lamp);
    CHECK_INT(light_is_shown[0], 1);
    script_ops_actor_run(&machine, &vm, OP_FREEZE, every_object);
    CHECK_INT(light_is_shown[0], 0);
    run_ticks(2);
    CHECK_INT(light_is_shown[0], 0);
    CHECK_INT(light_is_shown[1], 0);
    script_ops_actor_run(&machine, &vm, OP_UNFREEZE, every_object);
    CHECK_INT(light_is_shown[0], 1);
}

static const char neon[] = "animation neon_a\nloops 0\nframe lights 4 -128 -96 256 192 0 0 1 1\n";

static void draw_the_stage(void)
{
    int round;

    scene_view_draw_world(scene_stage_view());
    for (round = 0; round < 8; round++) {
        fake_reader_release_reads(64);
        texture_cache_upload_finished_reads(64);
        texture_cache_begin_frame();
    }
    fake_renderer_clear_draws();
    scene_view_draw_world(scene_stage_view());
}

static int pieces_drawn(float width, float *first_left, float *last_right)
{
    int index;
    int count;

    count = 0;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        const struct fake_draw *draw;

        draw = fake_renderer_draw(index);
        if (draw->is_filled_rect || fabsf(draw->screen_area.width - width * PIXELS_PER_DS_PIXEL) > 0.01f) {
            continue;
        }
        if (count > 0) {
            CHECK(fabsf(draw->screen_area.x - *last_right) < 0.01f);
        } else {
            *first_left = draw->screen_area.x;
        }
        *last_right = draw->screen_area.x + draw->screen_area.width;
        count = count + 1;
    }
    return count;
}

static void start_the_stage(void)
{
    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_files_add_rgba_texture("tex/city.gtex", 2, 2);
    fake_files_add_rgba_texture("tex/lights.gtex", 2, 2);
    fake_files_add("anims/neon_a.anim", (const unsigned char *)neon, sizeof(neon) - 1);
    texture_cache_init("tex", 1u << 20);
    animation_library_init("anims");
    scene_stage_reset();
    scene_view_forget_held_poses();
    scene_stage_add_plate("city", 0.0f, 0.0f, 512.0f, 192.0f);
    scene_stage_set_camera(0.0f, 0.0f);
}

static void test_the_picture_and_the_lights_cover_the_wide_screen_at_every_position(void)
{
    float left;
    float right;
    int position;

    start_the_stage();
    for (position = 0; position <= 255; position = position + 5) {
        scene_stage_set_background_loop((float)position);
        script_bridge_outputs()->free_unit_changed(0, 1, SCRIPT_CLASS_EFFECT_NEON_A, (float)position, 0.0f, 0.0f);
        draw_the_stage();
        CHECK(pieces_drawn(512.0f, &left, &right) > 0);
        CHECK(left <= 0.0f && right >= VIEW_WIDTH);
        CHECK(pieces_drawn(256.0f, &left, &right) > 0);
        CHECK(left <= 0.0f && right >= VIEW_WIDTH);
        CHECK(fabsf(fmodf(left - MARGIN_BESIDE_THE_DS_SCREEN - (float)position * PIXELS_PER_DS_PIXEL, 256.0f * PIXELS_PER_DS_PIXEL)) < 0.1f
            || fabsf(fmodf(left - MARGIN_BESIDE_THE_DS_SCREEN - (float)position * PIXELS_PER_DS_PIXEL, 256.0f * PIXELS_PER_DS_PIXEL)) > 256.0f * PIXELS_PER_DS_PIXEL - 0.1f);
    }
}

static void test_the_lights_stay_out_of_the_ghost_view_and_the_next_room_holds_still(void)
{
    float left;
    float right;

    start_the_stage();
    scene_stage_set_background_loop(100.0f);
    script_bridge_outputs()->free_unit_changed(0, 1, SCRIPT_CLASS_EFFECT_NEON_A, 0.0f, 0.0f, 0.0f);
    scene_stage_set_soul_mode(1);
    draw_the_stage();
    CHECK_INT(pieces_drawn(256.0f, &left, &right), 0);
    scene_stage_set_soul_mode(0);
    draw_the_stage();
    CHECK(pieces_drawn(256.0f, &left, &right) > 0);
    script_bridge_outputs()->free_unit_changed(0, 0, SCRIPT_CLASS_EFFECT_NEON_A, 0.0f, 0.0f, 0.0f);
    scene_stage_clear_plates();
    scene_stage_add_plate("city", 0.0f, 0.0f, 512.0f, 192.0f);
    draw_the_stage();
    CHECK_INT(pieces_drawn(256.0f, &left, &right), 0);
    CHECK_INT(pieces_drawn(512.0f, &left, &right), 1);
    CHECK(fabsf(left) < 0.01f);
}

int main(void)
{
    test_the_picture_and_the_lights_move_at_native_speeds();
    test_everything_holds_when_the_loop_is_off_or_the_world_is();
    test_hiding_every_object_hides_the_lights_too();
    test_the_picture_and_the_lights_cover_the_wide_screen_at_every_position();
    test_the_lights_stay_out_of_the_ghost_view_and_the_next_room_holds_still();
    animation_library_clear();
    fake_files_reset();
    return test_finish("unit/background_loop");
}
