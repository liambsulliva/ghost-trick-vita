#include <stdio.h>
#include <string.h>
#include "fakes/fake_platform.h"
#include "fakes/fake_reader.h"
#include "fakes/fake_renderer.h"
#include "fakes/fake_texture_files.h"
#include "scene_stage.h"
#include "scene_view.h"
#include "script_tables.h"
#include "script_view.h"
#include "texture_cache.h"
#include "test_support.h"

#define PAGE_SIDE 8
#define PIXELS_PER_DS_PIXEL 2.8125f
#define IN_THE_WORLD 14
#define STATIC_OVER_THE_SCREEN 10
#define MARK_ON_THE_SCREEN 0x7f
#define TICKS_UNTIL_THE_PANELS_REST 60

static struct script_tables tables;

static void spawn(int effect_id, const char *corners, float x, float y)
{
    char text[256];

    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_files_add_rgba_texture("assets/textures/fx_light_00.gtex", PAGE_SIDE, PAGE_SIDE);
    texture_cache_init("assets/textures", TEXTURE_CACHE_DEFAULT_BUDGET_BYTES);
    texture_cache_load_now("fx_light_00");
    scene_stage_reset();
    scene_stage_set_camera(64.0f, 32.0f);
    scene_view_start();
    script_tables_clear(&tables);
    snprintf(text, sizeof(text), "fxmovie light 1 1 0 -1 1\nfxjump 0 0 0 0\nfxpiece 0 0 0 1 1 0 0 1 1\nfxframe 0 1 %s\neffect %d movie light 0 1 0 0\n", corners, effect_id);
    CHECK(script_tables_read_effects(&tables, text, (unsigned int)strlen(text)));
    script_view_start(&tables);
    script_view_effect_spawned(script_tables_find_effect(&tables, effect_id), "light", x, y);
}

static int place_of_the_page(void)
{
    int index;

    fake_renderer_clear_draws();
    script_view_draw_on_world();
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        if (fake_renderer_texture_width(fake_renderer_draw(index)->texture) == PAGE_SIDE) {
            return index;
        }
    }
    CHECK(0);
    return 0;
}

static void check_the_area(float x, float y, float width, float height)
{
    const struct renderer_rect *area;

    area = &fake_renderer_draw(place_of_the_page())->first_piece;
    CHECK_INT((int)(area->x * 10.0f), (int)(x * 10.0f));
    CHECK_INT((int)(area->y * 10.0f), (int)(y * 10.0f));
    CHECK_INT((int)(area->width * 10.0f), (int)(width * 10.0f));
    CHECK_INT((int)(area->height * 10.0f), (int)(height * 10.0f));
}

static void test_static_fills_the_screen_wherever_the_camera_is(void)
{
    spawn(STATIC_OVER_THE_SCREEN, "-128 -96 128 -96 128 96 -128 96", 0.0f, 0.0f);
    check_the_area(0.0f, -88.0f, 960.0f, 720.0f);
    scene_stage_set_camera(0.0f, 0.0f);
    check_the_area(0.0f, -88.0f, 960.0f, 720.0f);
    spawn(STATIC_OVER_THE_SCREEN, "-128 -96 128 -96 128 96 -128 96", -128.0f, 0.0f);
    check_the_area(-360.0f, -88.0f, 960.0f, 720.0f);
}

static void test_a_small_one_keeps_its_shape_and_counts_up_from_the_middle(void)
{
    spawn(MARK_ON_THE_SCREEN, "0 0 8 0 8 8 0 8", 16.0f, 16.0f);
    check_the_area(480.0f + 16.0f * PIXELS_PER_DS_PIXEL, 272.0f - 16.0f * PIXELS_PER_DS_PIXEL, 8.0f * PIXELS_PER_DS_PIXEL, 8.0f * PIXELS_PER_DS_PIXEL);
}

static void test_an_effect_turns_over_and_round(void)
{
    const struct renderer_rect *area;
    float left;

    spawn(IN_THE_WORLD, "0 0 8 0 8 4 0 4", 120.0f, 112.0f);
    area = &fake_renderer_draw(place_of_the_page())->first_piece;
    left = area->x;
    CHECK_INT((int)(area->width * 10.0f), 225);
    script_view_effect_turned("light", 0.0f, 1);
    check_the_area(left, area->y, -8.0f * PIXELS_PER_DS_PIXEL, 4.0f * PIXELS_PER_DS_PIXEL);
    script_view_effect_turned("light", 90.0f, 0);
    area = &fake_renderer_draw(place_of_the_page())->first_piece;
    CHECK_INT((int)(area->width * 10.0f - 0.5f), -113);
    CHECK_INT((int)(area->height * 10.0f + 0.5f), 225);
}

static void test_the_notes_that_pick_their_own_side_stay_unmirrored(void)
{
    spawn(0x7b, "0 0 8 0 8 4 0 4", 120.0f, 112.0f);
    script_view_effect_turned("light", 0.0f, 1);
    CHECK(fake_renderer_draw(place_of_the_page())->first_piece.width > 0.0f);
}

static void test_static_covers_the_old_room_of_a_call(void)
{
    static struct script_effect_row row;
    struct phone_split_spawn split;
    int index;
    int page;

    spawn(STATIC_OVER_THE_SCREEN, "-128 -96 128 -96 128 96 -128 96", 0.0f, 0.0f);
    row.kind = SCRIPT_EFFECT_PHONE_SPLIT;
    memset(&split, 0, sizeof(split));
    split.slide_px = 240.0f;
    split.keeps_the_picture = 1;
    script_view_phone_split_spawned(&row, "phone", &split);
    for (index = 0; index < TICKS_UNTIL_THE_PANELS_REST; index++) {
        script_view_advance();
        if (script_view_wants_snapshot()) {
            script_view_snapshot_taken();
        }
    }
    page = place_of_the_page();
    for (index = 0; index < fake_renderer_draw_count() && !fake_renderer_draw(index)->is_snapshot; index++) {
    }
    CHECK(index < page);
}

static void test_the_sparks_of_a_corpse_draw_at_full_size_with_no_flame_out(void)
{
    static const char movie[] = "fxmovie deadtricklight 1 1 0 -1 1\nfxjump 0 0 0 0\nfxpiece 0 0 0 1 1 0 0 1 1\nfxframe 0 1 -4 -4 4 -4 4 4 -4 4\n";

    spawn(IN_THE_WORLD, "0 0 8 0 8 8 0 8", 120.0f, 112.0f);
    fake_files_add_rgba_texture("assets/textures/fx_deadtricklight_00.gtex", PAGE_SIDE, PAGE_SIDE);
    texture_cache_load_now("fx_deadtricklight_00");
    script_tables_clear(&tables);
    CHECK(script_tables_read_effects(&tables, movie, (unsigned int)strlen(movie)));
    script_view_start(&tables);
    script_view_soul_changed(1, 0);
    script_view_cursor_moved(0, 0.0f, 0.0f, 0.0f, 0.0f, 0);
    script_view_soul_sparks_changed(1, 120.0f, 112.0f);
    CHECK_INT((int)(fake_renderer_draw(place_of_the_page())->first_piece.width * 10.0f), 225);
    CHECK_INT((int)(fake_renderer_draw(place_of_the_page())->first_piece.height * 10.0f), 225);
}

int main(void)
{
    test_the_sparks_of_a_corpse_draw_at_full_size_with_no_flame_out();
    test_static_fills_the_screen_wherever_the_camera_is();
    test_a_small_one_keeps_its_shape_and_counts_up_from_the_middle();
    test_an_effect_turns_over_and_round();
    test_the_notes_that_pick_their_own_side_stay_unmirrored();
    test_static_covers_the_old_room_of_a_call();
    fake_files_reset();
    return test_finish("unit/effects_placed_on_the_screen");
}
