#include <string.h>
#include "class_effects.h"
#include "dark_cover.h"
#include "script_machine.h"
#include "script_phone_book.h"
#include "test_support.h"

static struct dark_cover cover;
static struct script_machine test_machine;
static int soul_vision_calls;
static int last_soul_vision_on;

static void record_soul_vision(int is_on, int with_effect)
{
    (void)with_effect;
    soul_vision_calls = soul_vision_calls + 1;
    last_soul_vision_on = is_on;
}

static void test_every_undrawn_effect_id_has_a_spec(void)
{
    static const int ids[] = {
        5, 6, 8, 9, 42, 43, 50, 54, 55, 56, 57, 59, 61, 62, 64, 65,
        99, 100, 101, 102, 118, 119, 146, 147, 148, 149, 150, 151,
        165, 166, 167, 168, 191, 192, 193, 207, 227, 228, 229, 242, 243, 270
    };
    int index;

    for (index = 0; index < (int)(sizeof(ids) / sizeof(ids[0])); index++) {
        CHECK(class_effects_find(ids[index]) != NULL);
    }
    CHECK(class_effects_find(9999) == NULL);
}

static void test_dark_cover_lights_a_circle_inside_darkness(void)
{
    struct class_effect dark;
    struct class_effect lantern;
    const struct class_effect *list[2];
    struct class_effect_view view;
    int center;
    int corner;

    class_effect_start(&dark, class_effects_find(151), 0.0f, 0.0f);
    class_effect_start(&lantern, class_effects_find(227), 128.0f, 96.0f);
    list[0] = &dark;
    list[1] = &lantern;
    view.center_x = 240.0f;
    view.center_y = 136.0f;
    view.camera_x = 128.0f;
    view.camera_y = 96.0f;
    view.pixels_per_unit = 1.0f;
    view.ds_screen_left = 0.0f;
    cover.drawn_shape_count = -1;
    class_effects_darken(&cover, list, 2, &view);
    CHECK_INT(dark_cover_finish(&cover), 1);
    CHECK_INT(dark_cover_finish(&cover), 0);
    center = (136 * DARK_COVER_WIDTH + 240) * 4;
    corner = (4 * DARK_COVER_WIDTH + 4) * 4;
    CHECK_INT(cover.rgba[center + 3], 0);
    CHECK_INT(cover.rgba[corner + 3], 255);
    CHECK_INT(cover.rgba[corner], 0);
    CHECK_INT(cover.rgba[corner + 1], 0);
    CHECK_INT(cover.rgba[corner + 2], 0);
    lantern.x += 100.0f;
    class_effects_darken(&cover, list, 2, &view);
    CHECK_INT(dark_cover_finish(&cover), 1);
    CHECK_INT(cover.rgba[center + 3], 255);
    CHECK_INT(cover.rgba[center + 100 * 4 + 3], 0);
}

static void test_aligned_light_matches_a_quarter_turn_with_swapped_radii(void)
{
    static unsigned char aligned[sizeof(cover.rgba)];
    struct dark_shape *light;

    dark_cover_begin(&cover);
    dark_cover_add(&cover, DARK_SHAPE_RECT, DARK_COVER_FULL_LEVEL);
    light = dark_cover_add(&cover, DARK_SHAPE_CIRCLE, 24.0f);
    light->x = 42.25f;
    light->y = 233.5f;
    light->radius_x = 84.5f;
    light->radius_y = 49.75f;
    light->left = 13.0f;
    CHECK_INT(dark_cover_finish(&cover), 1);
    memcpy(aligned, cover.rgba, sizeof(aligned));
    light->sine = 1.0f;
    light->cosine = 0.0f;
    light->radius_x = 49.75f;
    light->radius_y = 84.5f;
    CHECK_INT(dark_cover_finish(&cover), 1);
    CHECK_INT(memcmp(aligned, cover.rgba, sizeof(aligned)), 0);
}

static void test_light_spans_include_the_edges_and_clip_at_the_screen(void)
{
    struct dark_shape *light;
    int x;
    int y;

    dark_cover_begin(&cover);
    light = dark_cover_add(&cover, DARK_SHAPE_DOOR, DARK_COVER_FULL_LEVEL);
    light->x = 24.5f;
    light->y = 20.5f;
    light->length = 32.0f;
    light->radius_x = -32.0f;
    CHECK_INT(dark_cover_finish(&cover), 1);
    for (y = 0; y <= 21; y++) {
        for (x = 0; x <= 25; x++) {
            CHECK_INT(cover.is_lit[y * DARK_COVER_WIDTH + x], x <= 24 && y <= 20 && x + y >= 12);
        }
    }
    dark_cover_begin(&cover);
    light = dark_cover_add(&cover, DARK_SHAPE_CONE, DARK_COVER_FULL_LEVEL);
    light->x = 450.5f;
    light->y = 242.5f;
    light->sine = 0.6f;
    light->cosine = 0.8f;
    light->length = 76.0f;
    light->start_width = 10.0f;
    light->end_width = 54.0f;
    light->end_roundness = 0.5f;
    CHECK_INT(dark_cover_finish(&cover), 1);
    for (x = 1; x < 30; x++) {
        y = 242 + (3 * x) / 4;
        CHECK(cover.is_lit[y * DARK_COVER_WIDTH + 450 + x]);
    }
    CHECK(!cover.is_lit[242 * DARK_COVER_WIDTH + 440]);
}

static void test_beam_dimensions_use_native_radii_and_lengths(void)
{
    struct class_effect torch;
    struct class_effect helmet;
    const struct class_effect *lights[] = { &torch, &helmet };
    struct class_effect_view view = { 0, 0, 0, 0, 1.5f, 0 };

    class_effect_start(&torch, class_effects_find(56), 20.0f, 80.0f);
    class_effect_start(&helmet, class_effects_find(146), 20.0f, 10.0f);
    torch.aim_degrees = 180.0f;
    torch.scale_x = 72.0f;
    torch.scale_y = 76.0f;
    class_effects_darken(&cover, lights, 2, &view);
    CHECK_INT(cover.shape_count, 2);
    CHECK(cover.shapes[0].length == 114.0f);
    CHECK(cover.shapes[0].end_width == 81.0f);
    CHECK(cover.shapes[1].length == 60.0f);
    CHECK(cover.shapes[1].end_width == 21.09375f);
    CHECK_INT(dark_cover_finish(&cover), 1);
    CHECK(cover.is_lit[120 * DARK_COVER_WIDTH + 100]);
    CHECK(!cover.is_lit[120 * DARK_COVER_WIDTH + 200]);
    torch.scale_x = 40.0f;
    torch.scale_y = 50.0f;
    class_effects_darken(&cover, lights, 2, &view);
    CHECK(cover.shapes[0].length == 75.0f);
    CHECK(cover.shapes[0].end_width == 45.0f);
}

static void test_the_torch_shines_away_from_its_second_anchor_and_the_helmet_toward_it(void)
{
    struct class_effect torch;
    struct class_effect helmet;
    struct class_effect chandelier;
    const struct class_effect *lights[] = { &torch, &helmet, &chandelier };
    struct class_effect_view view = { 0, 0, 0, 0, 1.0f, 0 };

    class_effect_start(&torch, class_effects_find(56), 128.0f, 80.0f);
    class_effect_start(&helmet, class_effects_find(146), 128.0f, 80.0f);
    class_effect_start(&chandelier, class_effects_find(191), 128.0f, 80.0f);
    torch.scale_x = 72.0f;
    torch.scale_y = 76.0f;
    class_effects_darken(&cover, lights, 3, &view);
    CHECK_INT(cover.shape_count, 3);
    CHECK(cover.shapes[0].cosine < -0.99f);
    CHECK(cover.shapes[1].cosine > 0.99f);
    CHECK(cover.shapes[2].cosine > 0.99f);
    helmet.is_flipped = 1;
    class_effects_darken(&cover, lights, 3, &view);
    CHECK(cover.shapes[1].cosine < -0.99f);
}

static void test_smoke_and_door_light_finish_after_signal(void)
{
    struct class_effect smoke;
    struct class_effect door;
    int tick;

    class_effect_start(&smoke, class_effects_find(165), 100.0f, 100.0f);
    for (tick = 0; tick < 20; tick++) {
        class_effect_step(&smoke, 0, 1);
    }
    smoke.is_signalled = 1;
    for (tick = 0; tick < 300 && !smoke.is_over; tick++) {
        class_effect_step(&smoke, 0, 1);
    }
    CHECK_INT(smoke.is_over, 1);

    class_effect_start(&door, class_effects_find(64), 100.0f, 100.0f);
    for (tick = 0; tick < 45; tick++) {
        class_effect_step(&door, 0, 1);
    }
    CHECK(door.width > 0);
    door.is_signalled = 1;
    door.key = 0;
    door.key_ticks = 0;
    for (tick = 0; tick < 60 && !door.is_over; tick++) {
        class_effect_step(&door, 0, 1);
    }
    CHECK_INT(door.is_over, 1);
}

static void test_timeleap_break_keeps_vortex_and_phone_cancel_restores_color(void)
{
    struct script_outputs outputs = { 0 };

    outputs.soul_vision_changed = record_soul_vision;
    soul_vision_calls = 0;
    last_soul_vision_on = 1;
    script_machine_init(&test_machine, &outputs, SCRIPT_TIMING_REMASTER, NULL);
    script_machine_set_swirl(&test_machine, 1);
    CHECK_INT(test_machine.swirl_is_on, 1);
    test_machine.mode_byte = SCRIPT_MODE_NORMAL;
    script_soul_run_command(&test_machine, "Timeleap", "BREAK");
    CHECK_INT(test_machine.swirl_is_on, 1);
    CHECK(!script_balloons_are_live(&test_machine));
    script_machine_tick(&test_machine);
    CHECK_INT(test_machine.mode_byte, SCRIPT_MODE_DEMO);

    test_machine.phone_view_is_on = 1;
    script_phone_book_open(&test_machine, 0, 2);
    test_machine.tick = test_machine.tick + SCRIPT_PHONE_BOOK_WAITS_FOR_THE_FLASH_TICKS;
    test_machine.auto_press = SCRIPT_AUTO_FAST;
    script_phone_book_stay_here(&test_machine);
    test_machine.auto_press = SCRIPT_AUTO_OFF;
    CHECK_INT(test_machine.phone_view_is_on, 0);
    CHECK_INT(soul_vision_calls, 1);
    CHECK_INT(last_soul_vision_on, 0);
}

int main(void)
{
    test_every_undrawn_effect_id_has_a_spec();
    test_dark_cover_lights_a_circle_inside_darkness();
    test_aligned_light_matches_a_quarter_turn_with_swapped_radii();
    test_light_spans_include_the_edges_and_clip_at_the_screen();
    test_beam_dimensions_use_native_radii_and_lengths();
    test_the_torch_shines_away_from_its_second_anchor_and_the_helmet_toward_it();
    test_smoke_and_door_light_finish_after_signal();
    test_timeleap_break_keeps_vortex_and_phone_cancel_restores_color();
    return test_finish("unit/class_effects");
}
