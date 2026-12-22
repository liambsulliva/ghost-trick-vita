#include <stdio.h>
#include <string.h>
#include "animation_library.h"
#include "fakes/fake_platform.h"
#include "fakes/fake_reader.h"
#include "fakes/fake_renderer.h"
#include "fakes/fake_texture_files.h"
#include "page_tiles.h"
#include "scene_stage.h"
#include "scene_view.h"
#include "script_tables.h"
#include "script_view.h"
#include "test_support.h"
#include "texture_cache.h"

#define PAGE_SIDE 8
#define BRIGHT_LEVEL 400
#define DIM_LEVEL 140
#define BRIGHT_TINT (400.0f / 256.0f)
#define DIM_TINT (140.0f / 256.0f)
#define LIT_FLAME "flame_00" TEXTURE_CACHE_LEVEL_MARK "400" TEXTURE_CACHE_GRAYSCALE_SUFFIX
#define GREY_FLAME "flame_00" TEXTURE_CACHE_GRAYSCALE_SUFFIX
#define LIT_PAGE "fx_rope_00" TEXTURE_CACHE_LEVEL_MARK "400" TEXTURE_CACHE_GRAYSCALE_SUFFIX
#define GREY_PAGE "fx_rope_00" TEXTURE_CACHE_GRAYSCALE_SUFFIX

static struct script_tables tables;

static const char flame_animation[] =
    "animation t_flame\n"
    "loops 0\n"
    "frame flame_00 4 -10 -40 20 40 0 0 1 1\n";

static void set_up(int is_ds_art)
{
    static const char effects[] = "fxmovie rope 1 1 0 -1 1\nfxjump 0 0 0 0\nfxpiece 0 0 0 1 1 0 0 1 1\nfxframe 0 1 -8 -8 8 -8 8 8 -8 8\neffect 113 movie rope 0 1 0 0\n";

    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_files_add_rgba_texture("tex/flame_00.gtex", 2, 2);
    fake_files_add_rgba_texture("tex/fx_rope_00.gtex", PAGE_SIDE, PAGE_SIDE);
    fake_files_add("anims/t_flame.anim", (const unsigned char *)flame_animation, sizeof(flame_animation) - 1);
    texture_cache_init("tex", 1u << 20);
    texture_cache_use_sharp_art(is_ds_art);
    page_tiles_clear();
    animation_library_init("anims");
    scene_stage_reset();
    scene_view_forget_held_poses();
    scene_stage_set_camera(128.0f, 96.0f);
    script_tables_clear(&tables);
    CHECK(script_tables_read_effects(&tables, effects, (unsigned int)strlen(effects)));
    script_view_start(&tables);
    script_view_soul_changed(0, 0);
}

static void check_a_draw(void (*draw_all)(void), const char *name, float shade)
{
    const struct cached_texture *wanted;
    int index;

    wanted = texture_cache_load_now(name);
    CHECK(wanted != NULL && wanted->state == CACHED_TEXTURE_READY);
    fake_renderer_clear_draws();
    draw_all();
    for (index = 0; wanted != NULL && index < fake_renderer_draw_count(); index++) {
        const struct fake_draw *draw = fake_renderer_draw(index);

        if (draw->texture == wanted->texture) {
            CHECK(draw->color.red == shade);
            CHECK(draw->color.green == shade);
            CHECK(draw->color.blue == shade);
            CHECK(draw->color.alpha == 1.0f);
            return;
        }
    }
    printf("nothing drew %s\n", name);
    CHECK(0);
}

static void draw_the_world(void)
{
    scene_view_draw_world(scene_stage_view());
}

static void check_the_flame(int is_ds_art, int level, int is_grey, const char *name, float shade)
{
    set_up(is_ds_art);
    scene_stage_place_object("candle", "t_flame", 120.0f, 120.0f, 1, 0);
    scene_stage_set_object_color_level("candle", level);
    scene_stage_set_mono_mode(is_grey);
    check_a_draw(draw_the_world, name, shade);
    animation_library_clear();
}

static void test_a_raised_object_shines_in_both_sets(void)
{
    check_the_flame(0, BRIGHT_LEVEL, 1, GREY_FLAME, BRIGHT_TINT);
    check_the_flame(1, BRIGHT_LEVEL, 1, LIT_FLAME, 1.0f);
    check_the_flame(0, BRIGHT_LEVEL, 0, "flame_00", BRIGHT_TINT);
    check_the_flame(1, BRIGHT_LEVEL, 0, "flame_00", BRIGHT_TINT);
}

static void test_a_lowered_object_dims_in_both_sets(void)
{
    check_the_flame(0, DIM_LEVEL, 1, GREY_FLAME, DIM_TINT);
    check_the_flame(1, DIM_LEVEL, 1, GREY_FLAME, DIM_TINT);
}

static void check_the_rope(int is_ds_art, int level, int is_grey, const char *name, float shade)
{
    set_up(is_ds_art);
    script_view_effect_spawned(script_tables_find_effect(&tables, 113), "rope", 120.0f, 112.0f);
    script_view_effect_color_level_changed("rope", level);
    script_view_effect_color_level_changed("another", 0);
    scene_stage_set_mono_mode(is_grey);
    check_a_draw(script_view_draw_on_world, name, shade);
}

static void test_a_level_reaches_the_ds_effects_and_no_remastered_one(void)
{
    check_the_rope(1, BRIGHT_LEVEL, 1, LIT_PAGE, 1.0f);
    check_the_rope(1, BRIGHT_LEVEL, 0, "fx_rope_00", BRIGHT_TINT);
    check_the_rope(1, DIM_LEVEL, 1, GREY_PAGE, DIM_TINT);
    check_the_rope(0, BRIGHT_LEVEL, 1, GREY_PAGE, 1.0f);
    check_the_rope(0, DIM_LEVEL, 0, "fx_rope_00", 1.0f);
}

static void test_a_new_effect_starts_at_the_normal_level(void)
{
    set_up(1);
    script_view_effect_spawned(script_tables_find_effect(&tables, 113), "rope", 120.0f, 112.0f);
    script_view_effect_color_level_changed("rope", BRIGHT_LEVEL);
    script_view_effect_deleted("rope");
    script_view_effect_spawned(script_tables_find_effect(&tables, 113), "rope", 120.0f, 112.0f);
    check_a_draw(script_view_draw_on_world, "fx_rope_00", 1.0f);
}

static void test_the_grey_name_carries_a_raised_level_in_the_ds_set_only(void)
{
    static const char tiled_page[] = "tile big 2840 2600 big_t00 0 0 2840 2600 0 0 2840 2600\n";
    char long_name[ASSET_NAME_MAX];
    char name[ASSET_NAME_MAX];

    set_up(1);
    texture_cache_name_the_grey_art("flame_00", BRIGHT_LEVEL, name);
    CHECK_TEXT(name, LIT_FLAME);
    CHECK_INT(texture_cache_grayscale_level_of(name), BRIGHT_LEVEL);
    texture_cache_name_the_grey_art("flame_00", 256, name);
    CHECK_TEXT(name, GREY_FLAME);
    CHECK_INT(texture_cache_grayscale_level_of(name), 256);
    CHECK_INT(texture_cache_grayscale_level_of("flame_00"), 0);
    CHECK_INT(texture_cache_grayscale_level_of("room-lit_a" TEXTURE_CACHE_GRAYSCALE_SUFFIX), 256);
    page_tiles_read_text(tiled_page, (unsigned int)strlen(tiled_page));
    CHECK(page_tiles_find("big") != NULL);
    texture_cache_name_the_grey_art("big", BRIGHT_LEVEL, name);
    CHECK_TEXT(name, "big" TEXTURE_CACHE_GRAYSCALE_SUFFIX);
    memset(long_name, 'a', sizeof(long_name) - 1);
    long_name[sizeof(long_name) - 1] = '\0';
    texture_cache_name_the_grey_art(long_name, BRIGHT_LEVEL, name);
    CHECK_TEXT(name, long_name);
    texture_cache_use_sharp_art(0);
    texture_cache_name_the_grey_art("flame_00", BRIGHT_LEVEL, name);
    CHECK_TEXT(name, GREY_FLAME);
    page_tiles_clear();
}

int main(void)
{
    test_a_raised_object_shines_in_both_sets();
    test_a_lowered_object_dims_in_both_sets();
    test_a_level_reaches_the_ds_effects_and_no_remastered_one();
    test_a_new_effect_starts_at_the_normal_level();
    test_the_grey_name_carries_a_raised_level_in_the_ds_set_only();
    texture_cache_use_sharp_art(0);
    fake_files_reset();
    return test_finish("unit/bright_levels_over_grey");
}
