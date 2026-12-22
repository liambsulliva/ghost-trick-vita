#include <math.h>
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
#define BEAM_SIDE 16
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
    check_the_area(-480.0f, -88.0f, 960.0f, 720.0f);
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

static void test_a_movie_reads_the_requested_side_even_when_it_draws_its_own_mirror(void)
{
    static const char text[] =
        "fxmovie light 1 0 0 -1 1\n"
        "fxjump 0 1 3 0\nfxjump 0 2 3 1\n"
        "fxpiece 0 0 0 1 1 0 0 1 1\n"
        "fxframe 0 0 0 0 0 0 0 0 0 0\n"
        "fxframe 0 1 0 0 4 0 4 4 0 4\n"
        "fxframe 0 1 0 0 8 0 8 4 0 4\n"
        "effect 123 movie light 0 1 0 0\n";

    spawn(0x7b, "0 0 8 0 8 4 0 4", 120.0f, 112.0f);
    script_tables_clear(&tables);
    CHECK(script_tables_read_effects(&tables, text, sizeof(text) - 1));
    script_view_start(&tables);
    script_view_effect_spawned(script_tables_find_effect(&tables, 0x7b), "light", 120.0f, 112.0f);
    script_view_effect_turned("light", 0.0f, 1);
    script_view_advance();
    script_view_advance();
    CHECK_INT((int)(fake_renderer_draw(place_of_the_page())->first_piece.width * 10.0f), 225);
    script_view_effect_seeked("light", 1);
    script_view_advance();
    CHECK_INT((int)(fake_renderer_draw(place_of_the_page())->first_piece.width * 10.0f), 225);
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

static void test_possession_sparks_keep_every_page_loaded_in_ds_mode_without_core_marks(void)
{
    static const char movie[] =
        "fxmovie deadtricklight 1 0 0 -1 2\n"
        "fxpiece 0 0 0 1 1 0 0 1 1\n"
        "fxpiece 1 0 0 1 1 0 0 1 1\n"
        "fxframe 0 0 0 0 0 0 0 0 0 0\n"
        "fxframe 0 1 -4 -4 4 -4 4 4 -4 4\n"
        "fxframe 1 1 -4 -4 4 -4 4 4 -4 4\n";

    spawn(IN_THE_WORLD, "0 0 8 0 8 8 0 8", 120.0f, 112.0f);
    texture_cache_use_sharp_art(1);
    fake_files_add_rgba_texture("assets/textures/fx_deadtricklight_00.gtex", PAGE_SIDE, PAGE_SIDE);
    fake_files_add_rgba_texture("assets/textures/fx_deadtricklight_01.gtex", PAGE_SIDE, PAGE_SIDE);
    fake_reader_hold_reads(1);
    script_tables_clear(&tables);
    CHECK(script_tables_read_effects(&tables, movie, (unsigned int)strlen(movie)));
    script_view_start(&tables);
    script_view_soul_changed(1, 0);
    script_view_cursor_moved(0, 0.0f, 0.0f, 0.0f, 0.0f, 0);
    script_view_soul_sparks_changed(1, 120.0f, 112.0f);
    fake_renderer_clear_draws();
    script_view_draw_on_world();
    CHECK_INT(fake_reader_pending_count(), 2);
    CHECK_TEXT(fake_reader_pending_path(0), "assets/textures/fx_deadtricklight_00.gtex");
    CHECK_TEXT(fake_reader_pending_path(1), "assets/textures/fx_deadtricklight_01.gtex");
    fake_reader_release_reads(2);
    texture_cache_upload_finished_reads(64);
    fake_reader_hold_reads(0);
    script_view_soul_sparks_changed(2, 120.0f, 112.0f);
    CHECK_INT((int)(fake_renderer_draw(place_of_the_page())->first_piece.width * 10.0f), 225);
    script_view_soul_sparks_changed(3, 120.0f, 112.0f);
    CHECK_INT((int)(fake_renderer_draw(place_of_the_page())->first_piece.height * 10.0f), 225);
    texture_cache_use_sharp_art(0);
}

static int count_draws_of(int texture_width)
{
    int index;
    int count;

    count = 0;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        count = count + (fake_renderer_texture_width(fake_renderer_draw(index)->texture) == texture_width);
    }
    return count;
}

static int count_rings(void)
{
    int index;
    int count;

    count = 0;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        const struct renderer_rect *area;

        area = &fake_renderer_draw(index)->screen_area;
        count = count + (fake_renderer_texture_width(fake_renderer_draw(index)->texture) == 1 && area->width < (float)RENDERER_WIDTH);
    }
    return count;
}

static void check_the_strands(struct renderer_rect *widest)
{
    int index;
    int strand;

    fake_renderer_clear_draws();
    script_view_draw_on_world();
    strand = 0;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        const struct fake_draw *draw;
        float width;

        draw = fake_renderer_draw(index);
        if (fake_renderer_texture_width(draw->texture) != BEAM_SIDE) {
            continue;
        }
        strand = strand + 1;
        width = sqrtf(draw->first_piece.width * draw->first_piece.width + draw->first_piece.height * draw->first_piece.height);
        CHECK_INT((int)(width * 6.0f + 0.5f), 36 * strand);
        CHECK(draw->color.red == 1.0f && draw->color.green == 1.0f && draw->color.blue == 0.0f);
        CHECK(draw->screen_area.width > 90.0f * PIXELS_PER_DS_PIXEL && draw->screen_area.width < 130.0f * PIXELS_PER_DS_PIXEL);
        *widest = draw->screen_area;
    }
    CHECK_INT(strand, 3);
}

static void test_the_swap_glow_moves_on_the_tick_after_it_starts(void)
{
    static const char movie[] = "fxmovie coreactionexchangecore 1 1 0 -1 1\nfxpiece 0 0 0 1 1 0 0 1 1\nfxframe 0 1 0 0 4 0 4 4 0 4\nfxframe 0 1 0 0 8 0 8 4 0 4\n";
    struct script_exchange_picture picture;

    spawn(IN_THE_WORLD, "0 0 8 0 8 8 0 8", 120.0f, 112.0f);
    fake_files_add_rgba_texture("assets/textures/fx_coreactionexchangecore_00.gtex", PAGE_SIDE, PAGE_SIDE);
    texture_cache_load_now("fx_coreactionexchangecore_00");
    script_tables_clear(&tables);
    CHECK(script_tables_read_effects(&tables, movie, (unsigned int)strlen(movie)));
    script_view_start(&tables);
    script_view_soul_changed(1, 0);
    script_view_cursor_moved(0, 0.0f, 0.0f, 0.0f, 0.0f, 0);
    memset(&picture, 0, sizeof(picture));
    picture.cores_glow = 1;
    script_view_exchange_changed(&picture);
    CHECK_INT((int)(fake_renderer_draw(place_of_the_page())->first_piece.width * 10.0f), 112);
    script_view_exchange_changed(&picture);
    CHECK_INT((int)(fake_renderer_draw(place_of_the_page())->first_piece.width * 10.0f), 225);
    memset(&picture, 0, sizeof(picture));
    script_view_exchange_changed(&picture);
}

static void test_a_linked_pair_is_joined_by_three_thin_strands_that_never_rest(void)
{
    static const char movie[] = "fxmovie coreactionexchangecore 1 1 0 -1 1\nfxjump 0 0 0 0\nfxfinish 1 2\nfxpiece 0 0 0 1 1 0 0 1 1\nfxframe 0 1 -4 -4 4 -4 4 4 -4 4\nfxframe 0 1 -4 -4 4 -4 4 4 -4 4\nfxframe 0 1 -4 -4 4 -4 4 4 -4 4\n";
    struct script_exchange_picture picture;
    struct renderer_rect first;
    struct renderer_rect second;

    spawn(IN_THE_WORLD, "0 0 8 0 8 8 0 8", 120.0f, 112.0f);
    fake_files_add_rgba_texture("assets/textures/fx_coreactionexchangecore_00.gtex", PAGE_SIDE, PAGE_SIDE);
    fake_files_add_rgba_texture("assets/textures/soul_beam.gtex", BEAM_SIDE, BEAM_SIDE);
    texture_cache_load_now("fx_coreactionexchangecore_00");
    texture_cache_load_now("soul_beam");
    script_tables_clear(&tables);
    CHECK(script_tables_read_effects(&tables, movie, (unsigned int)strlen(movie)));
    script_view_start(&tables);
    script_view_soul_changed(1, 0);
    script_view_cursor_moved(0, 0.0f, 0.0f, 0.0f, 0.0f, 0);
    memset(&picture, 0, sizeof(picture));
    picture.strands_are_out = 1;
    picture.rings_are_out = 1;
    picture.x[0] = 100.0f;
    picture.y[0] = 100.0f;
    picture.x[1] = 200.0f;
    picture.y[1] = 100.0f;
    picture.rings[0].radius = 36.0f;
    picture.rings[0].alpha = 1.0f;
    script_view_exchange_changed(&picture);
    check_the_strands(&first);
    CHECK_INT(count_rings(), 2);
    CHECK_INT(count_draws_of(PAGE_SIDE), 0);
    script_view_advance();
    check_the_strands(&second);
    CHECK(first.y != second.y || first.height != second.height);
    picture.rings_are_out = 0;
    picture.cores_glow = 1;
    script_view_exchange_changed(&picture);
    check_the_strands(&first);
    CHECK_INT(count_rings(), 0);
    CHECK_INT(count_draws_of(PAGE_SIDE), 2);
    memset(&picture, 0, sizeof(picture));
    script_view_exchange_changed(&picture);
    fake_renderer_clear_draws();
    script_view_draw_on_world();
    CHECK_INT(count_draws_of(BEAM_SIDE), 0);
    CHECK_INT(count_draws_of(PAGE_SIDE), 2);
    script_view_exchange_changed(&picture);
    script_view_exchange_changed(&picture);
    fake_renderer_clear_draws();
    script_view_draw_on_world();
    CHECK_INT(count_draws_of(PAGE_SIDE), 0);
}

int main(void)
{
    test_a_linked_pair_is_joined_by_three_thin_strands_that_never_rest();
    test_the_sparks_of_a_corpse_draw_at_full_size_with_no_flame_out();
    test_possession_sparks_keep_every_page_loaded_in_ds_mode_without_core_marks();
    test_static_fills_the_screen_wherever_the_camera_is();
    test_a_small_one_keeps_its_shape_and_counts_up_from_the_middle();
    test_an_effect_turns_over_and_round();
    test_the_notes_that_pick_their_own_side_stay_unmirrored();
    test_a_movie_reads_the_requested_side_even_when_it_draws_its_own_mirror();
    test_static_covers_the_old_room_of_a_call();
    fake_files_reset();
    test_the_swap_glow_moves_on_the_tick_after_it_starts();
    return test_finish("unit/effects_placed_on_the_screen");
}
