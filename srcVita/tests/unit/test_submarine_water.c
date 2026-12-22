#include <string.h>
#include "class_effects.h"
#include "ds_units.h"
#include "fakes/fake_platform.h"
#include "fakes/fake_reader.h"
#include "fakes/fake_renderer.h"
#include "scene_stage.h"
#include "script_bridge.h"
#include "script_tables.h"
#include "script_view.h"
#include "texture_cache.h"
#include "test_support.h"

#define MOST_CORNERS 256

static struct script_tables tables;
static struct renderer_vertex water[MOST_CORNERS];
static int triangle_count;
static int draws_before_the_water;

static void keep_the_water(renderer_texture texture, const struct renderer_vertex *corners, int count, struct renderer_color tint)
{
    (void)texture;
    (void)tint;
    if (count * 3 <= MOST_CORNERS) {
        memcpy(water, corners, (size_t)(count * 3) * sizeof(*corners));
        triangle_count = count;
        draws_before_the_water = fake_renderer_draw_count();
    }
}

static void show_the_water(int is_ds_art)
{
    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    texture_cache_init("tex", 1u << 20);
    texture_cache_use_sharp_art(is_ds_art);
    script_tables_clear(&tables);
    scene_stage_reset();
    script_view_start(&tables);
    script_bridge_start(&tables);
    script_bridge_outputs()->effect_spawned(270, "water", 0.0f, 40.0f);
    script_bridge_outputs()->effect_spawned(151, "dark", 0.0f, 0.0f);
    script_view_advance();
    triangle_count = 0;
    fake_renderer_watch_triangles(keep_the_water);
    fake_renderer_clear_draws();
    script_view_draw_on_world();
    fake_renderer_watch_triangles(NULL);
}

static int draws_with_art(void)
{
    int count = 0;
    int index;

    for (index = 0; index < fake_renderer_draw_count(); index++) {
        count += !fake_renderer_draw(index)->is_filled_rect;
    }
    return count;
}

static void test_the_strip_covers_the_screen_once(void)
{
    int index;

    show_the_water(1);
    CHECK(triangle_count > 0 && triangle_count % 2 == 0);
    CHECK(water[0].x <= 0.0f);
    CHECK(water[triangle_count * 3 - 1].x >= (float)RENDERER_WIDTH);
    for (index = 6; index < triangle_count * 3; index += 6) {
        CHECK(water[index].x == water[index - 5].x && water[index].y == water[index - 5].y);
        CHECK(water[index + 2].x == water[index - 1].x && water[index + 2].y == water[index - 1].y);
    }
    CHECK(water[2].y == (float)RENDERER_HEIGHT);
    CHECK(water[0].v < water[2].v);
}

static void test_the_darkness_covers_the_water_only_in_the_remaster(void)
{
    show_the_water(0);
    CHECK(triangle_count > 0);
    CHECK_INT(draws_before_the_water, 0);
    CHECK_INT(draws_with_art(), 2);
    show_the_water(1);
    CHECK(triangle_count > 0);
    CHECK_INT(draws_before_the_water, 1);
    CHECK_INT(draws_with_art(), 2);
}

static void test_the_waves_stay_in_place_when_the_camera_moves(void)
{
    struct class_effect effect;
    struct class_effect_water_point still[24];
    struct class_effect_water_point moved[24];
    int count;
    int index;

    class_effect_start(&effect, class_effects_find(270), 0.0f, 0.0f);
    for (index = 0; index < 17; index++) {
        effect.trail_x[index] = (float)index;
    }
    count = class_effect_water_surface(&effect, 480.0f, 300.0f, 3.0f, 960.0f, still, 24);
    CHECK(count > 20 && still[0].x <= 0.0f && still[count - 1].x >= 960.0f);
    count = class_effect_water_surface(&effect, 480.0f - 48.0f, 300.0f, 3.0f, 960.0f, moved, 24);
    for (index = 1; index < count; index++) {
        CHECK(moved[index - 1].x == still[index].x - 48.0f || moved[index].x == still[index].x - 48.0f);
        CHECK(moved[index].x - moved[index - 1].x == 48.0f);
        CHECK(moved[index - 1].x != still[index].x - 48.0f || moved[index - 1].y == still[index].y);
    }
}

static void test_a_ripple_starts_at_the_height_the_script_gives(void)
{
    struct class_effect effect;
    int tick;
    int index;
    float rise = 0.0f;

    class_effect_start(&effect, class_effects_find(270), 0.0f, 0.0f);
    effect.scale_y = 3.0f;
    for (tick = 0; tick < 2000 && rise == 0.0f; tick++) {
        class_effect_step(&effect, 0, 0);
        for (index = 0; index < 17; index++) {
            rise = effect.trail_y[index] > rise ? effect.trail_y[index] : rise;
        }
    }
    CHECK(rise == 3.0f * 63.0f / 64.0f);
}

int main(void)
{
    test_the_strip_covers_the_screen_once();
    test_the_darkness_covers_the_water_only_in_the_remaster();
    test_the_waves_stay_in_place_when_the_camera_moves();
    test_a_ripple_starts_at_the_height_the_script_gives();
    fake_files_reset();
    return test_finish("unit/submarine_water");
}
