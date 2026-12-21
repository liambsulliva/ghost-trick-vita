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
#define LIVING_WORLD 1
#define GHOST_VIEW 2
#define BOTH_VIEWS 3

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
        CHECK((draw->color.red + draw->color.green + draw->color.blue < 1.5f) == takes_the_ghost_color);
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
    test_only_an_effect_made_after_the_filter_ends_has_colors();
    fake_files_reset();
    return test_finish("unit/effects_show_in_their_view");
}
