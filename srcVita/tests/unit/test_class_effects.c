#include "class_effects.h"
#include "dark_cover.h"
#include "test_support.h"

static struct dark_cover cover;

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
    cover.drawn_shape_count = -1;
    class_effects_darken(&cover, list, 2, &view);
    CHECK_INT(dark_cover_finish(&cover), 1);
    CHECK_INT(dark_cover_finish(&cover), 0);
    center = (136 * DARK_COVER_WIDTH + 240) * 2;
    corner = (4 * DARK_COVER_WIDTH + 4) * 2;
    CHECK_INT(cover.pixels[center + 1], 0);
    CHECK_INT(cover.pixels[corner + 1], 255);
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

int main(void)
{
    test_every_undrawn_effect_id_has_a_spec();
    test_dark_cover_lights_a_circle_inside_darkness();
    test_smoke_and_door_light_finish_after_signal();
    return test_finish("unit/class_effects");
}
