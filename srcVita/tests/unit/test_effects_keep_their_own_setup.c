#include <math.h>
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
#define STEAM 259
#define FLASH_THAT_IGNORES_THE_HALT 0x6
#define LIGHT_THAT_HIDES 0xeb
#define SMOKE_CURTAIN 166
#define SMOKE_CURTAIN_WHOLE 167
#define SMOKE_CURTAIN_LEFT_HALF 168
#define MORE_THAN_THE_VIEW_HOLDS 40
#define FRAMES 10
#define DRAWS_MAX 8

struct drawn_effect {
    float width;
    float middle_x;
    int alpha_tenths;
};

static struct script_tables tables;
static struct drawn_effect drawn[DRAWS_MAX];
static int drawn_count;

static void on_triangles(renderer_texture texture, const struct renderer_vertex *corners, int triangle_count, struct renderer_color tint)
{
    float left;
    float right;
    int index;

    if (drawn_count >= DRAWS_MAX || fake_renderer_texture_width(texture) != PAGE_SIDE) {
        return;
    }
    left = corners[0].x;
    right = corners[0].x;
    for (index = 1; index < triangle_count * 3; index++) {
        left = fminf(left, corners[index].x);
        right = fmaxf(right, corners[index].x);
    }
    drawn[drawn_count].width = right - left;
    drawn[drawn_count].middle_x = (left + right) / 2.0f;
    drawn[drawn_count].alpha_tenths = (int)(tint.alpha * 10.0f + 0.5f);
    drawn_count = drawn_count + 1;
}

static void open_a_room(void)
{
    char text[1024];
    int length;
    int frame;

    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_renderer_watch_triangles(on_triangles);
    fake_files_add_rgba_texture("assets/textures/fx_puff_00.gtex", PAGE_SIDE, PAGE_SIDE);
    texture_cache_init("assets/textures", TEXTURE_CACHE_DEFAULT_BUDGET_BYTES);
    texture_cache_load_now("fx_puff_00");
    scene_stage_reset();
    scene_stage_set_camera(0.0f, 0.0f);
    scene_view_start();
    script_tables_clear(&tables);
    length = snprintf(text, sizeof(text), "fxmovie puff 1 0 0 -1 1\nfxpiece 0 0 0 1 1 0 0 1 1\n");
    for (frame = 0; frame < FRAMES; frame++) {
        length = length + snprintf(text + length, sizeof(text) - (size_t)length, "fxframe 0 1 0 -8 16 -8 16 8 0 8 %.1f\n", 1.0 - 0.1 * frame);
    }
    length = length + snprintf(text + length, sizeof(text) - (size_t)length, "effect %d movie puff 0 1 0 0 0\neffect %d movie puff 0 1 0 0 0\neffect %d movie puff 0 1 0 0 0\n", STEAM, FLASH_THAT_IGNORES_THE_HALT, LIGHT_THAT_HIDES);
    CHECK(script_tables_read_effects(&tables, text, (unsigned int)length));
    script_view_start(&tables);
}

static void spawn(int id, float degrees, float scale, int runs_in_a_halted_world)
{
    struct script_effect_setup setup = { .degrees = degrees, .level = CLASS_EFFECT_DEFAULT_LEVEL, .scale_x = scale, .scale_y = scale, .runs_in_a_halted_world = runs_in_a_halted_world };

    script_view_effect_spawned(script_tables_find_effect(&tables, id), "steam", 120.0f, 112.0f);
    script_view_effect_set_up("steam", &setup);
}

static void draw_the_room(void)
{
    drawn_count = 0;
    script_view_draw_on_world();
}

static int alpha_after(int ticks)
{
    while (ticks-- > 0) {
        script_view_advance();
    }
    draw_the_room();
    return drawn_count > 0 ? drawn[0].alpha_tenths : 0;
}

static void test_jets_that_share_a_name_keep_their_own_size_and_turn(void)
{
    open_a_room();
    spawn(STEAM, 0.0f, 2.0f, 0);
    spawn(STEAM, 180.0f, 1.0f, 0);
    draw_the_room();
    CHECK_INT(drawn_count, 2);
    CHECK(fabsf(drawn[0].width - 2.0f * drawn[1].width) < 0.1f);
    CHECK(drawn[0].middle_x > drawn[1].middle_x);
    script_view_effect_scaled("steam", 3.0f, 3.0f);
    draw_the_room();
    CHECK(fabsf(drawn[0].width - drawn[1].width) < 0.1f);
}

static void test_a_movie_stands_still_while_the_world_is_halted(void)
{
    open_a_room();
    spawn(STEAM, 0.0f, 1.0f, 0);
    CHECK_INT(alpha_after(1), 10);
    CHECK_INT(alpha_after(1), 9);
    script_view_set_world_is_halted(1);
    CHECK_INT(alpha_after(5), 9);
    script_view_set_world_is_halted(0);
    CHECK_INT(alpha_after(2), 7);
}

static void test_a_fade_waits_with_its_movie(void)
{
    open_a_room();
    spawn(STEAM, 0.0f, 1.0f, 0);
    script_view_effect_fade_out_started("steam", 4);
    script_view_set_world_is_halted(1);
    CHECK_INT(alpha_after(6), 10);
    script_view_set_world_is_halted(0);
    CHECK_INT(alpha_after(1), 10);
    CHECK_INT(alpha_after(3), 2);
    CHECK_INT(alpha_after(1), 0);
}

static void test_the_script_and_a_short_list_keep_a_movie_running(void)
{
    open_a_room();
    spawn(STEAM, 0.0f, 1.0f, 1);
    script_view_set_world_is_halted(1);
    CHECK_INT(alpha_after(3), 8);
    open_a_room();
    spawn(FLASH_THAT_IGNORES_THE_HALT, 0.0f, 1.0f, 0);
    script_view_set_world_is_halted(1);
    CHECK_INT(alpha_after(3), 8);
}

static void test_one_light_leaves_the_picture_while_the_world_is_halted(void)
{
    open_a_room();
    spawn(LIGHT_THAT_HIDES, 0.0f, 1.0f, 1);
    script_view_set_world_is_halted(1);
    CHECK_INT(alpha_after(3), 0);
    script_view_set_world_is_halted(0);
    CHECK_INT(alpha_after(1), 10);
    CHECK_INT(alpha_after(1), 9);
}

static float curtain_height_after(int ticks)
{
    while (ticks-- > 0) {
        script_view_advance();
    }
    fake_renderer_clear_draws();
    script_view_draw_on_world();
    return fake_renderer_draw_count() > 0 ? fake_renderer_draw(0)->screen_area.height : 0.0f;
}

static void test_an_effect_without_a_movie_stands_still_too(void)
{
    float before;

    open_a_room();
    script_view_class_effect_spawned(class_effects_find(SMOKE_CURTAIN), "smoke", 0.0f, 0.0f);
    before = curtain_height_after(40);
    script_view_set_world_is_halted(1);
    CHECK(fabsf(curtain_height_after(40) - before) < 0.001f);
    script_view_set_world_is_halted(0);
    CHECK(fabsf(curtain_height_after(40) - before) > 0.001f);
}

static int curtains_as_wide_as(float width)
{
    int count;
    int index;

    fake_renderer_clear_draws();
    script_view_draw_on_world();
    count = 0;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        count = count + (fabsf(fake_renderer_draw(index)->screen_area.width - width) < 0.1f);
    }
    return count;
}

static void test_two_effects_without_a_movie_can_share_a_name(void)
{
    int index;

    open_a_room();
    scene_stage_add_plate("room", 0.0f, 0.0f, 480.0f, 192.0f);
    script_view_class_effect_spawned(class_effects_find(SMOKE_CURTAIN_WHOLE), "smoke", 0.0f, 0.0f);
    script_view_class_effect_spawned(class_effects_find(SMOKE_CURTAIN_LEFT_HALF), "smoke", 0.0f, 0.0f);
    script_view_advance();
    CHECK_INT(curtains_as_wide_as((float)RENDERER_WIDTH), 1);
    CHECK_INT(curtains_as_wide_as((float)RENDERER_WIDTH / 2.0f), 1);
    for (index = 0; index < MORE_THAN_THE_VIEW_HOLDS; index++) {
        script_view_class_effect_spawned(class_effects_find(SMOKE_CURTAIN_LEFT_HALF), "more", 0.0f, 0.0f);
    }
    CHECK_INT(curtains_as_wide_as((float)RENDERER_WIDTH), 1);
    script_view_effect_deleted("smoke");
    script_view_effect_deleted("more");
    CHECK_INT(curtains_as_wide_as((float)RENDERER_WIDTH), 0);
    CHECK_INT(curtains_as_wide_as((float)RENDERER_WIDTH / 2.0f), 0);
}

int main(void)
{
    test_two_effects_without_a_movie_can_share_a_name();
    test_jets_that_share_a_name_keep_their_own_size_and_turn();
    test_a_movie_stands_still_while_the_world_is_halted();
    test_a_fade_waits_with_its_movie();
    test_the_script_and_a_short_list_keep_a_movie_running();
    test_one_light_leaves_the_picture_while_the_world_is_halted();
    test_an_effect_without_a_movie_stands_still_too();
    return test_finish("unit/effects_keep_their_own_setup");
}
