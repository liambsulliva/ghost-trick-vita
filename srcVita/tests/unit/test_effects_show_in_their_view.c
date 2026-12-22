#include <stdio.h>
#include <math.h>
#include <string.h>
#include "fakes/fake_platform.h"
#include "fakes/fake_reader.h"
#include "fakes/fake_renderer.h"
#include "fakes/fake_texture_files.h"
#include "class_effects.h"
#include "dark_cover.h"
#include "scene_effects.h"
#include "scene_stage.h"
#include "scene_view.h"
#include "script_tables.h"
#include "script_view.h"
#include "texture_cache.h"
#include "test_support.h"

#define PAGE_SIDE 8
#define GLOW_SIDE 24
#define FLAME_SIDE 40
#define LINE_SIDE 24
#define LIVING_WORLD 1
#define GHOST_VIEW 2
#define BOTH_VIEWS 3
#define CLOSED 0.0f
#define OPEN 40.0f

static struct script_tables tables;

static int the_page_is_drawn(int soul_is_on)
{
    int index;

    script_view_soul_changed(soul_is_on, 0);
    fake_renderer_clear_draws();
    script_view_draw_on_world();
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        if (fake_renderer_texture_width(fake_renderer_draw(index)->texture) == PAGE_SIDE) {
            return 1;
        }
    }
    return 0;
}

static int views_that_draw(int effect_id)
{
    char text[256];

    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_files_add_rgba_texture("assets/textures/fx_light_00.gtex", PAGE_SIDE, PAGE_SIDE);
    fake_files_add_rgba_texture("assets/textures/fx_light_00" TEXTURE_CACHE_GRAYSCALE_SUFFIX ".gtex", PAGE_SIDE, PAGE_SIDE);
    fake_files_add_rgba_texture("assets/textures/soul_spokes.gtex", 4, 4);
    texture_cache_init("assets/textures", TEXTURE_CACHE_DEFAULT_BUDGET_BYTES);
    texture_cache_load_now("fx_light_00");
    texture_cache_load_now("fx_light_00" TEXTURE_CACHE_GRAYSCALE_SUFFIX);
    scene_stage_reset();
    scene_stage_set_camera(0.0f, 0.0f);
    scene_view_start();
    script_tables_clear(&tables);
    snprintf(text, sizeof(text), "fxmovie light 1 1 0 -1 1\nfxjump 0 0 0 0\nfxpiece 0 0 0 1 1 0 0 1 1\nfxframe 0 1 -8 -8 8 -8 8 8 -8 8\neffect %d movie light 0 1 0 0\n", effect_id);
    CHECK(script_tables_read_effects(&tables, text, (unsigned int)strlen(text)));
    script_view_start(&tables);
    script_view_effect_spawned(script_tables_find_effect(&tables, effect_id), "light", 120.0f, 112.0f);
    return (the_page_is_drawn(0) ? LIVING_WORLD : 0) + (the_page_is_drawn(1) ? GHOST_VIEW : 0);
}

static const struct fake_draw *page_draw(void)
{
    int index;

    fake_renderer_clear_draws();
    script_view_draw_on_world();
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        if (fake_renderer_texture_width(fake_renderer_draw(index)->texture) == PAGE_SIDE) {
            return fake_renderer_draw(index);
        }
    }
    return NULL;
}

static renderer_texture page_drawn(void)
{
    const struct fake_draw *draw;

    draw = page_draw();
    return draw != NULL ? draw->texture : 0;
}

static void check_the_paint_in_the_ghost_view(int effect_id, int takes_the_ghost_color)
{
    static const int ghosts[] = { SCENE_GHOST_CICEL, SCENE_GHOST_MISSILE, SCENE_GHOST_BOSS };
    renderer_texture in_color;
    renderer_texture in_grey;
    int index;

    CHECK_INT(views_that_draw(effect_id), BOTH_VIEWS);
    in_color = texture_cache_load_now("fx_light_00")->texture;
    in_grey = texture_cache_load_now("fx_light_00" TEXTURE_CACHE_GRAYSCALE_SUFFIX)->texture;
    script_view_soul_changed(0, 0);
    CHECK(page_drawn() == in_color);
    script_view_soul_changed(1, 0);
    for (index = 0; index < 3; index++) {
        const struct fake_draw *draw;
        float strongest;

        scene_stage_set_soul_ghost(ghosts[index]);
        draw = page_draw();
        CHECK(draw != NULL && draw->texture == (takes_the_ghost_color ? in_grey : in_color));
        if (draw == NULL) {
            continue;
        }
        strongest = index == 0 ? draw->color.red : (index == 1 ? draw->color.green : draw->color.blue);
        CHECK(strongest == 1.0f);
        CHECK((draw->color.red + draw->color.green + draw->color.blue == 1.0f) == takes_the_ghost_color);
    }
    scene_stage_set_soul_ghost(SCENE_GHOST_CICEL);
}

static void test_the_marked_effects_take_the_color_of_the_ghost(void)
{
    static const int marked[] = { 0xce, 0xf4, 0xf5, 0xf6, 0x100 };
    unsigned int index;

    for (index = 0; index < sizeof(marked) / sizeof(marked[0]); index++) {
        check_the_paint_in_the_ghost_view(marked[index], 1);
    }
    check_the_paint_in_the_ghost_view(1, 0);
    check_the_paint_in_the_ghost_view(13, 0);
}

static void test_only_an_effect_made_after_the_filter_ends_has_colors(void)
{
    renderer_texture in_color;
    renderer_texture in_grey;

    CHECK_INT(views_that_draw(1), BOTH_VIEWS);
    in_color = texture_cache_load_now("fx_light_00")->texture;
    in_grey = texture_cache_load_now("fx_light_00" TEXTURE_CACHE_GRAYSCALE_SUFFIX)->texture;
    script_view_soul_changed(0, 0);
    scene_stage_set_mono_mode(1);
    scene_stage_spare_new_art_from_grey();
    CHECK(page_drawn() == in_grey);
    script_view_effect_deleted("light");
    script_view_effect_spawned(script_tables_find_effect(&tables, 1), "light", 120.0f, 112.0f);
    CHECK(page_drawn() == in_color);
    scene_stage_set_mono_mode(1);
    CHECK(page_drawn() == in_grey);
    scene_stage_spare_new_art_from_grey();
    CHECK(page_drawn() == in_grey);
}

static int draw_index(int is_the_darkness)
{
    int index;

    for (index = 0; index < fake_renderer_draw_count(); index++) {
        const struct fake_draw *draw;

        draw = fake_renderer_draw(index);
        if (is_the_darkness ? draw->is_rect_batch : fake_renderer_texture_width(draw->texture) == PAGE_SIDE) {
            return index;
        }
    }
    return -1;
}

static void put_up_a_beam(int effect_id, int layer, float half_width)
{
    int views;

    views = views_that_draw(effect_id);
    script_view_soul_changed((views & GHOST_VIEW) != 0, 0);
    scene_effects_create_beam(scene_stage_effects(), "spot", 128.0f, 0.0f, 128.0f, 180.0f, half_width);
    scene_effects_layer_beam(scene_stage_effects(), "spot", layer);
    scene_effects_ramp_beam_cover(scene_stage_effects(), "spot", 1.0f, 0);
    scene_effects_set_cover_mask(scene_stage_effects(), 1, 0, 0.0f, 0);
    fake_renderer_clear_draws();
}

static int darkness_count(void)
{
    int count;
    int index;

    count = 0;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        count = count + (fake_renderer_draw(index)->is_rect_batch ? 1 : 0);
    }
    return count;
}

static void check_the_effect_and_a_beam(int effect_id, int layer, float half_width, int is_over_the_dark)
{
    int is_ds_art;

    for (is_ds_art = 0; is_ds_art < 2; is_ds_art++) {
        put_up_a_beam(effect_id, layer, half_width);
        texture_cache_use_sharp_art(is_ds_art);
        script_view_draw_on_world();
        scene_view_draw_covers(scene_stage_view());
        texture_cache_use_sharp_art(0);
        CHECK_INT(darkness_count(), 1);
        CHECK(draw_index(0) >= 0 && draw_index(1) >= 0);
        CHECK_INT(draw_index(0) > draw_index(1), is_over_the_dark);
    }
}

static void test_the_darkness_of_a_room_covers_the_effects_behind_it(void)
{
    static const struct {
        int effect_id;
        int is_over_the_dark;
    } rows[] = { { 1, 1 }, { 6, 0 }, { 0x27, 1 }, { 0x86, 0 }, { 0x87, 0 }, { 0xa2, 1 }, { 0xf4, 0 } };
    unsigned int row;
    int is_ds_art;

    for (row = 0; row < sizeof(rows) / sizeof(rows[0]); row++) {
        for (is_ds_art = 0; is_ds_art < 2; is_ds_art++) {
            int cover;
            int index;

            CHECK(views_that_draw(rows[row].effect_id) & LIVING_WORLD);
            script_view_soul_changed(0, 0);
            script_view_class_effect_spawned(class_effects_find(151), "dark", 0.0f, 0.0f);
            texture_cache_use_sharp_art(is_ds_art);
            fake_renderer_clear_draws();
            script_view_draw_on_world();
            texture_cache_use_sharp_art(0);
            cover = -1;
            for (index = 0; index < fake_renderer_draw_count(); index++) {
                cover = fake_renderer_texture_width(fake_renderer_draw(index)->texture) == DARK_COVER_WIDTH ? index : cover;
            }
            CHECK(cover >= 0 && draw_index(0) >= 0);
            CHECK_INT(draw_index(0) > cover, rows[row].is_over_the_dark);
        }
    }
}

static int draws_before_the_spokes;

static void note_the_spokes(renderer_texture texture, const struct renderer_vertex *corners, int triangle_count, struct renderer_color tint)
{
    (void)corners;
    (void)triangle_count;
    (void)tint;
    if (texture == texture_cache_load_now("soul_spokes")->texture) {
        draws_before_the_spokes = fake_renderer_draw_count();
    }
}

static void test_the_dark_of_a_beam_and_an_effect_follow_their_native_keys(void)
{
    static const int dark_keys[] = { 0x550, 0x610, 0x440, 0x550, 0x461 };
    static const struct {
        int effect_id;
        int key;
    } rows[] = {
        { 1, 0x4a0 }, { 5, 0xf0 }, { 6, 0x800 }, { 13, 0 }, { 0x1e, 0x920 }, { 0x1f, 0x920 }, { 0x20, 0x400 }, { 0x101, 0x920 },
        { 0xce, 0x920 }, { 0xf4, 0x9a0 }, { 0xf5, 0x980 }, { 0xf6, 0x940 }, { 0x100, 0x920 },
        { 0x0e, 0x480 }, { 0x27, 0x5f0 }, { 0x55, 0x530 }, { 0x86, 0x800 }, { 0x108, 0x530 }
    };
    unsigned int index;
    int layer;

    for (index = 0; index < sizeof(rows) / sizeof(rows[0]); index++) {
        CHECK_INT(script_effect_depth(rows[index].effect_id), rows[index].key);
        for (layer = 0; layer < 5; layer++) {
            check_the_effect_and_a_beam(rows[index].effect_id, layer, OPEN, rows[index].key < dark_keys[layer]);
            check_the_effect_and_a_beam(rows[index].effect_id, layer, CLOSED, rows[index].key < dark_keys[layer]);
        }
    }
}

static void open_the_ghost_view_beside_a_beam(int layer, float half_width)
{
    put_up_a_beam(0x101, layer, half_width);
    (void)texture_cache_load_now("soul_spokes");
    script_view_soul_changed(0, 0);
    script_view_soul_changed(1, 1);
    script_view_advance();
    script_view_advance();
    fake_renderer_watch_triangles(note_the_spokes);
    fake_renderer_clear_draws();
    draws_before_the_spokes = -1;
    script_view_draw_on_world();
}

static void test_the_spokes_stay_behind_only_the_beams_in_front_of_them(void)
{
    static const float half_widths[] = { OPEN, CLOSED };
    int index;

    for (index = 0; index < 2; index++) {
        open_the_ghost_view_beside_a_beam(4, half_widths[index]);
        CHECK(draws_before_the_spokes >= 0 && draws_before_the_spokes <= draw_index(1));
        draws_before_the_spokes = -1;
        script_view_draw_on_covers();
        CHECK_INT(draws_before_the_spokes, -1);
    }
    open_the_ghost_view_beside_a_beam(0, OPEN);
    CHECK_INT(draws_before_the_spokes, -1);
    script_view_draw_on_covers();
    CHECK(draws_before_the_spokes > draw_index(1));
    //* a beam that is faded out has no dark left to hide them
    open_the_ghost_view_beside_a_beam(4, CLOSED);
    scene_effects_ramp_beam_cover(scene_stage_effects(), "spot", 0.0f, 0);
    draws_before_the_spokes = -1;
    script_view_draw_on_world();
    CHECK_INT(draws_before_the_spokes, -1);
    script_view_draw_on_covers();
    CHECK(draws_before_the_spokes >= 0);
    scene_effects_delete_beam(scene_stage_effects(), "spot");
    scene_effects_set_cover_mask(scene_stage_effects(), 0, 0, 0.0f, 0);
    draws_before_the_spokes = -1;
    script_view_draw_on_world();
    CHECK_INT(draws_before_the_spokes, -1);
    script_view_draw_on_covers();
    CHECK(draws_before_the_spokes >= 0);
    fake_renderer_watch_triangles(NULL);
}

//* the lines of the ghost view cover the screen and keep a texture id from before the reset
static int is_a_small_draw_this_wide(const struct fake_draw *draw, int width)
{
    return fake_renderer_texture_width(draw->texture) == width && draw->screen_area.width < (float)RENDERER_WIDTH;
}

static int first_draw_this_wide(int width)
{
    int index;

    for (index = 0; index < fake_renderer_draw_count(); index++) {
        if (is_a_small_draw_this_wide(fake_renderer_draw(index), width)) {
            return index;
        }
    }
    return -1;
}

static int last_draw_this_wide(int width)
{
    int index;

    for (index = fake_renderer_draw_count() - 1; index >= 0; index--) {
        if (is_a_small_draw_this_wide(fake_renderer_draw(index), width)) {
            return index;
        }
    }
    return -1;
}

static void draw_a_core_and_a_flame_beside_a_beam(int is_ds_art, int is_in_front, int layer, float half_width)
{
    struct script_ghost_flame flame = { .ghost = SCRIPT_GHOST_CICEL, .is_shown = 1, .is_active = 1, .is_in_front = is_in_front };
    struct soul_chain chain;
    int tick;

    put_up_a_beam(0x20, layer, half_width);
    fake_files_add_rgba_texture("assets/textures/soul_glow.gtex", GLOW_SIDE, GLOW_SIDE);
    fake_files_add_rgba_texture("assets/textures/soul_blob.gtex", FLAME_SIDE, FLAME_SIDE);
    (void)texture_cache_load_now("soul_glow");
    (void)texture_cache_load_now("soul_blob");
    texture_cache_use_sharp_art(is_ds_art);
    script_view_cursor_moved(1, 100.0f, 100.0f, 100.0f, 100.0f, SCRIPT_SOUL_RESTING);
    script_view_flame_changed(&flame);
    soul_chain_rest_at(&chain, 100.0f, 100.0f);
    script_view_chain_moved(&chain, 0);
    for (tick = 0; tick < 30; tick++) {
        script_view_advance();
    }
    script_view_core_marked(0, 0, 10.0f, 150.0f, 0, 1.0f);
    fake_renderer_clear_draws();
    script_view_draw_on_world();
    scene_view_draw_covers(scene_stage_view());
    texture_cache_use_sharp_art(0);
    CHECK_INT(darkness_count(), 1);
    CHECK(first_draw_this_wide(GLOW_SIDE) >= 0 && draw_index(0) >= 0);
}

static void test_a_spotlight_covers_the_soul_until_a_script_brings_it_forward(void)
{
    float half_width;
    int is_ds_art;
    int step;

    for (step = 0; step < 4; step++) {
        is_ds_art = step & 1;
        half_width = step < 2 ? OPEN : CLOSED;
        draw_a_core_and_a_flame_beside_a_beam(is_ds_art, 0, 0, half_width);
        CHECK(!is_ds_art || first_draw_this_wide(GLOW_SIDE) < last_draw_this_wide(GLOW_SIDE));
        CHECK(last_draw_this_wide(GLOW_SIDE) < draw_index(1));
        CHECK(is_ds_art || last_draw_this_wide(FLAME_SIDE) < draw_index(1));
        draw_a_core_and_a_flame_beside_a_beam(is_ds_art, 1, 4, half_width);
        CHECK(first_draw_this_wide(GLOW_SIDE) < draw_index(1) && draw_index(1) < draw_index(0));
        CHECK(is_ds_art ? last_draw_this_wide(GLOW_SIDE) > draw_index(0) : first_draw_this_wide(FLAME_SIDE) > draw_index(0));
    }
}

static float u_at_the_tip;
static float u_past_the_tip;
static float cap_length;

static void note_the_line(renderer_texture texture, const struct renderer_vertex *corners, int triangle_count, struct renderer_color tint)
{
    (void)tint;
    if (fake_renderer_texture_width(texture) == LINE_SIDE && triangle_count == (SOUL_CHAIN_POINTS + 1) * 2) {
        const struct renderer_vertex *last;

        last = &corners[(triangle_count - 2) * 3];
        u_at_the_tip = last[0].u;
        u_past_the_tip = last[1].u;
        cap_length = last[1].x - last[0].x;
    }
}

static void draw_a_line_with_links_this_long(int is_ds_art, float link)
{
    struct soul_chain chain;
    int joint;

    (void)views_that_draw(0x20);
    script_view_soul_changed(1, 0);
    fake_files_add_rgba_texture("assets/textures/soul_beam.gtex", LINE_SIDE, LINE_SIDE);
    (void)texture_cache_load_now("soul_beam");
    texture_cache_use_sharp_art(is_ds_art);
    soul_chain_rest_at(&chain, 100.0f, 100.0f);
    for (joint = 0; joint < SOUL_CHAIN_POINTS; joint++) {
        chain.x[joint] = 100.0f + (float)joint * link;
    }
    chain.state = SOUL_CHAIN_AIMING;
    script_view_cursor_moved(1, 100.0f, 100.0f, 100.0f, 100.0f, SCRIPT_SOUL_BEAM);
    script_view_chain_moved(&chain, 1);
    u_at_the_tip = 0.0f;
    fake_renderer_watch_triangles(note_the_line);
    script_view_draw_on_world();
    fake_renderer_watch_triangles(NULL);
    texture_cache_use_sharp_art(0);
}

static int flat_draws_of_the_flame(int ticks_connected)
{
    struct script_ghost_flame flame = { .ghost = SCRIPT_GHOST_CICEL, .is_shown = 1, .is_active = 1 };
    struct soul_chain chain;
    int count;
    int index;

    (void)views_that_draw(0x20);
    script_view_soul_changed(1, 0);
    fake_files_add_rgba_texture("assets/textures/soul_blob.gtex", FLAME_SIDE, FLAME_SIDE);
    (void)texture_cache_load_now("soul_blob");
    script_view_flame_changed(&flame);
    soul_chain_rest_at(&chain, 100.0f, 100.0f);
    soul_chain_connect(&chain, 160.0f, 100.0f);
    for (index = 0; index < ticks_connected; index++) {
        soul_chain_step(&chain);
    }
    script_view_cursor_moved(1, 100.0f, 100.0f, 160.0f, 100.0f, SCRIPT_SOUL_LIGHTNING);
    script_view_chain_moved(&chain, 0);
    for (index = 0; index < 30; index++) {
        script_view_advance();
    }
    fake_renderer_clear_draws();
    script_view_draw_on_world();
    count = 0;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        const struct fake_draw *draw = fake_renderer_draw(index);

        count += draw->is_flat && draw->color.green > draw->color.red && draw->color.blue == 0.0f;
    }
    return count;
}

static int discs_left_of(float world_x)
{
    float screen_x;
    float screen_y;
    int count;
    int index;

    scene_view_world_to_screen(scene_stage_view(), world_x, 100.0f, &screen_x, &screen_y);
    fake_renderer_clear_draws();
    script_view_draw_on_world();
    count = 0;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        const struct fake_draw *draw = fake_renderer_draw(index);

        count += draw->screen_area.width < 200.0f && draw->texture == texture_cache_load_now("soul_blob")->texture && draw->screen_area.x + draw->screen_area.width / 2.0f < screen_x;
    }
    return count;
}

static void put_the_soul_at(float x)
{
    struct soul_chain chain;

    soul_chain_rest_at(&chain, x, 100.0f);
    script_view_cursor_moved(1, x, 100.0f, x, 100.0f, SCRIPT_SOUL_RESTING);
    script_view_chain_moved(&chain, 0);
}

static void test_a_new_view_makes_no_disc_where_the_soul_was(void)
{
    struct script_ghost_flame flame = { .ghost = SCRIPT_GHOST_CICEL, .is_shown = 1, .is_active = 1 };
    int tick;

    (void)views_that_draw(0x20);
    fake_files_add_rgba_texture("assets/textures/soul_blob.gtex", FLAME_SIDE, FLAME_SIDE);
    (void)texture_cache_load_now("soul_blob");
    script_view_soul_changed(0, 0);
    script_view_soul_changed(1, 0);
    script_view_flame_changed(&flame);
    put_the_soul_at(40.0f);
    for (tick = 0; tick < 20; tick++) {
        script_view_advance();
        put_the_soul_at(200.0f);
        CHECK_INT(discs_left_of(150.0f), 0);
    }
    CHECK(discs_left_of(400.0f) > 0);
    script_view_soul_changed(0, 0);
    script_view_soul_changed(1, 0);
    CHECK_INT(discs_left_of(400.0f), 0);
}

static void test_the_flame_is_lime_on_the_tick_the_line_connects(void)
{
    CHECK(flat_draws_of_the_flame(0) > 5);
    CHECK_INT(flat_draws_of_the_flame(1), 0);
}

static void test_the_soft_end_of_the_line_covers_its_last_link_on_pc_and_its_cap_on_ds(void)
{
    draw_a_line_with_links_this_long(1, 12.0f);
    CHECK(fabsf(u_at_the_tip - 56.0f / 64.0f) < 0.001f);
    CHECK(fabsf(u_past_the_tip - 1.0f) < 0.001f);
    draw_a_line_with_links_this_long(0, 12.0f);
    CHECK(fabsf(u_at_the_tip - (49.0f + 15.0f * 12.0f / 16.0f) / 64.0f) < 0.001f);
    CHECK(fabsf(u_past_the_tip - 1.0f) < 0.001f);
    CHECK(fabsf(cap_length - 4.0f * VITA_PIXELS_PER_DS_PIXEL) < 0.01f);
    draw_a_line_with_links_this_long(0, 4.0f);
    CHECK(fabsf(u_at_the_tip - (49.0f + 7.5f) / 64.0f) < 0.001f);
}

int main(void)
{
    static const int ghost_only[] = { 0x1e, 0x1f, 0x20, 0x101 };
    static const int in_both[] = { 1, 6, 13, 0xce, 0xf4, 0xf5, 0xf6, 0x100 };
    static const int living_only[] = { 14, 0x1d, 0x21, 116, 0xf7, 0xff, 0x102 };
    unsigned int index;

    for (index = 0; index < sizeof(ghost_only) / sizeof(ghost_only[0]); index++) {
        CHECK_INT(views_that_draw(ghost_only[index]), GHOST_VIEW);
    }
    for (index = 0; index < sizeof(in_both) / sizeof(in_both[0]); index++) {
        CHECK_INT(views_that_draw(in_both[index]), BOTH_VIEWS);
    }
    for (index = 0; index < sizeof(living_only) / sizeof(living_only[0]); index++) {
        CHECK_INT(views_that_draw(living_only[index]), LIVING_WORLD);
    }
    test_the_marked_effects_take_the_color_of_the_ghost();
    test_the_dark_of_a_beam_and_an_effect_follow_their_native_keys();
    test_the_darkness_of_a_room_covers_the_effects_behind_it();
    test_the_spokes_stay_behind_only_the_beams_in_front_of_them();
    test_a_spotlight_covers_the_soul_until_a_script_brings_it_forward();
    test_the_soft_end_of_the_line_covers_its_last_link_on_pc_and_its_cap_on_ds();
    test_the_flame_is_lime_on_the_tick_the_line_connects();
    test_a_new_view_makes_no_disc_where_the_soul_was();
    test_only_an_effect_made_after_the_filter_ends_has_colors();
    fake_files_reset();
    return test_finish("unit/effects_show_in_their_view");
}
