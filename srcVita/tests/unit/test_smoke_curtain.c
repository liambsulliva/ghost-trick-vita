#include <math.h>
#include "class_effects.h"
#include "fake_platform.h"
#include "fake_reader.h"
#include "fake_renderer.h"
#include "fake_texture_files.h"
#include "scene_stage.h"
#include "scene_view.h"
#include "script_tables.h"
#include "script_view.h"
#include "test_support.h"
#include "texture_cache.h"

#define GROWING_CURTAIN 166
#define FULL_CURTAIN 167
#define LEFT_HALF_CURTAIN 168
#define TICKS_TO_HALF_SIZE 256
#define FADE_ROWS 32
#define ROOM_LEFT 120.0f
#define ROOM_TOP 2.0f
#define ROOM_WIDTH 720.0f
#define FULL_HEIGHT 360.0f

static struct script_tables tables;

static void start_the_curtain(int effect_id, int ticks)
{
    int tick;

    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    texture_cache_init("assets/textures", TEXTURE_CACHE_DEFAULT_BUDGET_BYTES);
    scene_stage_reset();
    scene_stage_set_camera(0.0f, 0.0f);
    scene_view_start();
    script_tables_clear(&tables);
    script_view_start(&tables);
    script_view_class_effect_spawned(class_effects_find(effect_id), "smoke", 0.0f, 0.0f);
    for (tick = 0; tick < ticks; tick++) {
        script_view_advance();
    }
    fake_renderer_clear_draws();
    script_view_draw_on_world();
}

static const struct fake_draw *the_smoke(void)
{
    const struct fake_draw *smoke = fake_renderer_draw(0);

    CHECK(fake_renderer_draw_count() > 0 && !smoke->is_filled_rect);
    return smoke;
}

static void check_area(const struct fake_draw *draw, float width, float height)
{
    CHECK(fabsf(draw->screen_area.x - ROOM_LEFT) < 0.1f);
    CHECK(fabsf(draw->screen_area.y - ROOM_TOP) < 0.1f);
    CHECK(fabsf(draw->screen_area.width - width) < 0.1f);
    CHECK(fabsf(draw->screen_area.height - height) < 0.1f);
}

static void test_the_smoke_is_thick_at_the_ceiling_and_clear_below(void)
{
    start_the_curtain(FULL_CURTAIN, 1);
    check_area(the_smoke(), ROOM_WIDTH, FULL_HEIGHT);
    CHECK(the_smoke()->texture_area.y < 0.05f);
    CHECK(the_smoke()->texture_area.y + the_smoke()->texture_area.height > 0.95f);
    CHECK(fake_renderer_newest_texture_alpha(0, 0) > 245);
    CHECK(fake_renderer_newest_texture_alpha(0, FADE_ROWS / 2) < 130);
    CHECK(fake_renderer_newest_texture_alpha(0, FADE_ROWS - 1) < 10);
}

static void test_growing_smoke_comes_down_from_the_ceiling(void)
{
    start_the_curtain(GROWING_CURTAIN, TICKS_TO_HALF_SIZE);
    check_area(the_smoke(), ROOM_WIDTH, FULL_HEIGHT / 2.0f);
    CHECK(fabsf(the_smoke()->texture_area.y - 0.5f) < 0.02f);
}

static void test_smoke_in_a_call_stays_in_the_left_panel(void)
{
    start_the_curtain(LEFT_HALF_CURTAIN, 1);
    check_area(the_smoke(), ROOM_WIDTH / 2.0f, FULL_HEIGHT);
}

int main(void)
{
    test_the_smoke_is_thick_at_the_ceiling_and_clear_below();
    test_growing_smoke_comes_down_from_the_ceiling();
    test_smoke_in_a_call_stays_in_the_left_panel();
    return test_finish("unit/smoke_curtain");
}
