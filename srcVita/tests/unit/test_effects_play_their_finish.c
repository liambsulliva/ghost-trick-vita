#include <stdio.h>
#include <string.h>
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

#define PAGE_SIDE 8
#define MORE_THAN_EVERY_SLOT 200
#define SHOWN_FRAME "fxframe 0 1 -8 -8 8 -8 8 8 -8 8"
#define MOVIE_HEADER "fxmovie body 1 2 0 -1 1\nfxjump 1 1 0 0\n"
#define MOVIE_FRAMES "fxpiece 0 0 0 1 1 0 0 1 1\n" SHOWN_FRAME "\n" SHOWN_FRAME "\n" SHOWN_FRAME " 0.75\n" SHOWN_FRAME " 0.25\n"
#define EFFECT_ROW "effect 116 movie body 0 1 0 0 0\n"

#define TWO_LEVELS "fxmovie body 1 0 0 -1 1\nfxpiece 0 0 0 1 1 0 0 1 1\n" SHOWN_FRAME " 0.75\n" SHOWN_FRAME " 0.25\n" EFFECT_ROW
#define RING_FOR_THREE_TICKS "effect 4 ring soul_glow 3 1 100 100\n"

static struct script_tables tables;

static void show_the_body(const char *finish_row)
{
    char text[512];

    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_files_add_rgba_texture("assets/textures/fx_body_00.gtex", PAGE_SIDE, PAGE_SIDE);
    texture_cache_init("assets/textures", TEXTURE_CACHE_DEFAULT_BUDGET_BYTES);
    texture_cache_load_now("fx_body_00");
    scene_stage_reset();
    scene_stage_set_camera(0.0f, 0.0f);
    scene_view_start();
    script_tables_clear(&tables);
    snprintf(text, sizeof(text), "%s%s%s%s", MOVIE_HEADER, finish_row, MOVIE_FRAMES, EFFECT_ROW);
    CHECK(script_tables_read_effects(&tables, text, (unsigned int)strlen(text)));
    script_view_start(&tables);
    script_view_effect_spawned(script_tables_find_effect(&tables, 116), "slab", 120.0f, 112.0f);
}

static int drawn_alpha_thousandths(void)
{
    int index;

    fake_renderer_clear_draws();
    script_view_draw_on_world();
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        if (fake_renderer_texture_width(fake_renderer_draw(index)->texture) == PAGE_SIDE) {
            return (int)(fake_renderer_draw(index)->color.alpha * 1000.0f + 0.5f);
        }
    }
    return 0;
}

static void run_ticks(int ticks)
{
    while (ticks-- > 0) {
        script_view_advance();
    }
}

static void test_a_deleted_effect_plays_its_finish_and_goes(void)
{
    show_the_body("fxfinish 2 3\n");
    run_ticks(20);
    CHECK_INT(drawn_alpha_thousandths(), 1000);
    script_view_effect_deleted("slab");
    run_ticks(1);
    CHECK_INT(drawn_alpha_thousandths(), 1000);
    run_ticks(1);
    CHECK_INT(drawn_alpha_thousandths(), 750);
    run_ticks(1);
    CHECK_INT(drawn_alpha_thousandths(), 750);
    run_ticks(1);
    CHECK_INT(drawn_alpha_thousandths(), 250);
    run_ticks(1);
    CHECK_INT(drawn_alpha_thousandths(), 0);
}

//* native func_02066564 sets the close bit on every delete, and func_0202dfc8 jumps to the finish each time it finds it
static void test_a_second_delete_starts_the_finish_again(void)
{
    show_the_body("fxfinish 2 3\n");
    script_view_effect_deleted("slab");
    run_ticks(4);
    CHECK_INT(drawn_alpha_thousandths(), 250);
    script_view_effect_deleted("slab");
    run_ticks(1);
    CHECK_INT(drawn_alpha_thousandths(), 0);
    show_the_body("fxfinish 2 3\n");
    script_view_effect_deleted("slab");
    run_ticks(3);
    CHECK_INT(drawn_alpha_thousandths(), 750);
    script_view_effect_deleted("slab");
    run_ticks(3);
    CHECK_INT(drawn_alpha_thousandths(), 750);
    run_ticks(1);
    CHECK_INT(drawn_alpha_thousandths(), 250);
    run_ticks(1);
    CHECK_INT(drawn_alpha_thousandths(), 0);
    script_view_effect_deleted("slab");
    CHECK_INT(drawn_alpha_thousandths(), 0);
}

static void test_a_fade_multiplies_the_alpha_of_the_frame(void)
{
    show_the_body("fxfinish 2 3\n");
    script_view_effect_deleted("slab");
    run_ticks(1);
    script_view_effect_fade_out_started("slab", 2);
    run_ticks(1);
    CHECK_INT(drawn_alpha_thousandths(), 750);
    run_ticks(1);
    CHECK_INT(drawn_alpha_thousandths(), 375);
    run_ticks(1);
    CHECK_INT(drawn_alpha_thousandths(), 0);
}

static void test_an_effect_with_no_finish_goes_at_once(void)
{
    show_the_body("");
    run_ticks(2);
    CHECK_INT(drawn_alpha_thousandths(), 1000);
    script_view_effect_deleted("slab");
    CHECK_INT(drawn_alpha_thousandths(), 0);
}

static float drawn_ring_width_after(int ticks)
{
    int index;

    run_ticks(ticks);
    fake_renderer_clear_draws();
    script_view_draw_on_world();
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        if (fake_renderer_texture_width(fake_renderer_draw(index)->texture) == PAGE_SIDE) {
            return fake_renderer_draw(index)->screen_area.width;
        }
    }
    return 0.0f;
}

static void test_an_effect_draws_its_first_frame_on_the_tick_it_spawns(void)
{
    show_the_body("");
    script_view_effect_deleted("slab");
    script_tables_clear(&tables);
    CHECK(script_tables_read_effects(&tables, TWO_LEVELS, (unsigned int)strlen(TWO_LEVELS)));
    script_view_start(&tables);
    script_view_effect_spawned(script_tables_find_effect(&tables, 116), "slab", 120.0f, 112.0f);
    run_ticks(1);
    CHECK_INT(drawn_alpha_thousandths(), 750);
    run_ticks(1);
    CHECK_INT(drawn_alpha_thousandths(), 250);
    run_ticks(1);
    CHECK_INT(drawn_alpha_thousandths(), 0);
}

static void test_a_ring_starts_at_its_smallest_and_lives_for_its_whole_count(void)
{
    show_the_body("");
    fake_files_add_rgba_texture("assets/textures/soul_glow.gtex", PAGE_SIDE, PAGE_SIDE);
    texture_cache_load_now("soul_glow");
    script_tables_clear(&tables);
    CHECK(script_tables_read_effects(&tables, RING_FOR_THREE_TICKS, (unsigned int)strlen(RING_FOR_THREE_TICKS)));
    script_view_start(&tables);
    script_view_effect_spawned(script_tables_find_effect(&tables, 4), "ring", 120.0f, 112.0f);
    CHECK_INT((int)(drawn_ring_width_after(1) * 10.0f + 0.5f), 750);
    CHECK(drawn_ring_width_after(1) > 75.0f);
    CHECK(drawn_ring_width_after(1) > 75.0f);
    CHECK(drawn_ring_width_after(1) == 0.0f);
}

static void test_movies_that_end_unseen_leave_room_for_the_next(void)
{
    int spawned;

    show_the_body("fxfinish 2 3\n");
    script_view_effect_deleted("slab");
    for (spawned = 0; spawned < MORE_THAN_EVERY_SLOT; spawned++) {
        script_view_effect_spawned(script_tables_find_effect(&tables, 116), "passing", 0.0f, 0.0f);
        script_view_effect_deleted("passing");
        run_ticks(5);
    }
    CHECK_INT(drawn_alpha_thousandths(), 0);
    script_view_effect_spawned(script_tables_find_effect(&tables, 116), "slab", 120.0f, 112.0f);
    CHECK_INT(drawn_alpha_thousandths(), 1000);
}

int main(void)
{
    test_a_deleted_effect_plays_its_finish_and_goes();
    test_a_second_delete_starts_the_finish_again();
    test_a_fade_multiplies_the_alpha_of_the_frame();
    test_an_effect_with_no_finish_goes_at_once();
    test_an_effect_draws_its_first_frame_on_the_tick_it_spawns();
    test_a_ring_starts_at_its_smallest_and_lives_for_its_whole_count();
    test_movies_that_end_unseen_leave_room_for_the_next();
    return test_finish("unit/effects_play_their_finish");
}
