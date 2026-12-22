#include <math.h>
#include <stdio.h>
#include <string.h>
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

//* a movie is drawn as pieces and leaves the plain area empty
static struct renderer_rect area_of(const struct fake_draw *draw)
{
    return draw->screen_area.width > 0.0f ? draw->screen_area : draw->first_piece;
}

static int is_black_from(const struct fake_draw *draw, float left, float right)
{
    return draw->is_filled_rect && draw->color.red == 0.0f && draw->color.green == 0.0f && draw->color.blue == 0.0f && draw->color.alpha == 1.0f
        && fabsf(draw->screen_area.x - left) < 0.1f && fabsf(draw->screen_area.x + draw->screen_area.width - right) < 0.1f;
}

static float widest_drawn(void)
{
    float widest;
    int index;

    widest = 0.0f;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        if (!fake_renderer_draw(index)->is_filled_rect) {
            widest = fmaxf(widest, area_of(fake_renderer_draw(index)).width);
        }
    }
    return widest;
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
            uncovered = uncovered | (area_of(draw).x < ROOM_LEFT - 0.1f ? 1 : 0) | (area_of(draw).x + area_of(draw).width > ROOM_RIGHT + 0.1f ? 2 : 0);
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

//* 134 and 135 are the water under the prison floor
static void test_no_movie_shows_beside_a_narrow_room(void)
{
    static const int movies[] = { 134, 135 };
    char text[256];
    int index;

    for (index = 0; index < 2; index++) {
        start_a_narrow_room(index);
        fake_files_add_rgba_texture("tex/fx_wide_00.gtex", 8, 8);
        texture_cache_load_now("fx_wide_00");
        snprintf(text, sizeof(text), "fxmovie wide 1 1 0 -1 1\nfxjump 0 0 0 0\nfxpiece 0 0 0 1 1 0 0 1 1\nfxframe 0 1 -300 -20 300 -20 300 20 -300 20\neffect %d movie wide 0 1 0 0\n", movies[index]);
        CHECK(script_tables_read_effects(&tables, text, (unsigned int)strlen(text)));
        script_view_effect_spawned(script_tables_find_effect(&tables, movies[index]), "wide", 0.0f, 40.0f);
        fake_renderer_clear_draws();
        script_view_draw_on_world();
        CHECK(widest_drawn() > ROOM_RIGHT - ROOM_LEFT + 1.0f);
        CHECK_INT(draws_past_the_room_stay_uncovered(), 0);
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

//* the torpedo room ends just below the top of the screen, and its sea runs past that edge
static void test_the_repaint_leaves_the_top_and_bottom_of_a_wide_room_alone(void)
{
    start_a_narrow_room(0);
    scene_stage_reset();
    scene_stage_add_plate("room", 0.0f, 0.0f, 480.0f, 180.0f);
    fake_renderer_clear_draws();
    scene_view_draw_black_beside_art(scene_stage_view());
    CHECK_INT(fake_renderer_draw_count(), 0);
}

int main(void)
{
    test_the_repaint_leaves_the_top_and_bottom_of_a_wide_room_alone();
    test_no_class_effect_shows_beside_a_narrow_room();
    test_no_movie_shows_beside_a_narrow_room();
    test_the_water_reaches_both_edges_of_the_room();
    fake_files_reset();
    return test_finish("unit/effects_stop_at_the_room");
}
