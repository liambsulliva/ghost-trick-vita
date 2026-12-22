#include <math.h>
#include <stdio.h>
#include "class_effects.h"
#include "fakes/fake_platform.h"
#include "fakes/fake_reader.h"
#include "fakes/fake_renderer.h"
#include "fakes/fake_texture_files.h"
#include "scene_stage.h"
#include "scene_view.h"
#include "script_bridge.h"
#include "script_tables.h"
#include "script_view.h"
#include "texture_cache.h"
#include "test_support.h"

#define ROOM_LEFT 120.0f
#define ROOM_RIGHT 840.0f
#define LAST_EFFECT_ID 300
#define WATER 270

static struct script_tables tables;

static void start_a_narrow_room(int is_ds_art)
{
    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_files_add_rgba_texture("tex/soul_glow.gtex", 8, 8);
    texture_cache_init("tex", 1u << 20);
    texture_cache_use_sharp_art(is_ds_art);
    texture_cache_load_now("soul_glow");
    script_tables_clear(&tables);
    scene_stage_reset();
    scene_stage_set_camera(0.0f, 0.0f);
    script_view_start(&tables);
    script_bridge_start(&tables);
    scene_stage_add_plate("room", 0.0f, 0.0f, 256.0f, 192.0f);
}

static int is_black_from(const struct fake_draw *draw, float left, float right)
{
    return draw->is_filled_rect && draw->color.red == 0.0f && draw->color.green == 0.0f && draw->color.blue == 0.0f && draw->color.alpha == 1.0f
        && fabsf(draw->screen_area.x - left) < 0.1f && fabsf(draw->screen_area.x + draw->screen_area.width - right) < 0.1f;
}

static int draws_past_the_room_stay_uncovered(void)
{
    int uncovered;
    int index;

    uncovered = 0;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        const struct fake_draw *draw;

        draw = fake_renderer_draw(index);
        if (is_black_from(draw, 0.0f, ROOM_LEFT)) {
            uncovered = uncovered & 2;
        } else if (is_black_from(draw, ROOM_RIGHT, (float)RENDERER_WIDTH)) {
            uncovered = uncovered & 1;
        } else {
            uncovered = uncovered | (draw->screen_area.x < ROOM_LEFT - 0.1f ? 1 : 0) | (draw->screen_area.x + draw->screen_area.width > ROOM_RIGHT + 0.1f ? 2 : 0);
        }
    }
    return uncovered;
}

static void test_no_class_effect_shows_beside_a_narrow_room(void)
{
    int is_ds_art;
    int id;
    int tick;

    for (is_ds_art = 0; is_ds_art < 2; is_ds_art++) {
        for (id = 0; id <= LAST_EFFECT_ID; id++) {
            if (class_effects_find(id) == NULL) {
                continue;
            }
            start_a_narrow_room(is_ds_art);
            script_bridge_outputs()->effect_spawned(id, "effect", 0.0f, 40.0f);
            for (tick = 0; tick < 30; tick++) {
                script_view_advance();
            }
            fake_renderer_clear_draws();
            script_view_draw_on_world();
            CHECK_INT(draws_past_the_room_stay_uncovered() ? id : 0, 0);
        }
    }
}

static void test_the_water_reaches_both_edges_of_the_room(void)
{
    int index;
    int widest;

    start_a_narrow_room(0);
    script_bridge_outputs()->effect_spawned(WATER, "water", 0.0f, 40.0f);
    script_view_advance();
    fake_renderer_clear_draws();
    script_view_draw_on_world();
    widest = 0;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        const struct fake_draw *draw;

        draw = fake_renderer_draw(index);
        widest = widest || (!draw->is_filled_rect && draw->screen_area.x <= ROOM_LEFT && draw->screen_area.x + draw->screen_area.width >= ROOM_RIGHT);
    }
    CHECK(widest);
}

int main(void)
{
    test_no_class_effect_shows_beside_a_narrow_room();
    test_the_water_reaches_both_edges_of_the_room();
    fake_files_reset();
    return test_finish("unit/effects_stop_at_the_room");
}
