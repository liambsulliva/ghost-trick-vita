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
#include "script_ui_view.h"
#include "script_view.h"
#include "texture_cache.h"
#include "test_support.h"

#define PAGE_SIDE 8
#define LABEL_SIDE 16
#define CLOCK 0x2b
#define CLOCK_FACE 0x2a

static struct script_tables tables;

static const struct fake_draw *draw_from_a_texture_as_wide_as(int side)
{
    int index;

    for (index = 0; index < fake_renderer_draw_count(); index++) {
        if (fake_renderer_texture_width(fake_renderer_draw(index)->texture) == side) {
            return fake_renderer_draw(index);
        }
    }
    return NULL;
}

static void spawn(int effect_id, int half_width, int half_height, float x, float y, float camera_x, float camera_y)
{
    char text[256];

    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_files_add_rgba_texture("assets/textures/fx_light_00.gtex", PAGE_SIDE, PAGE_SIDE);
    fake_files_add_rgba_texture("assets/textures/side_label.gtex", LABEL_SIDE, LABEL_SIDE);
    texture_cache_init("assets/textures", TEXTURE_CACHE_DEFAULT_BUDGET_BYTES);
    texture_cache_load_now("fx_light_00");
    texture_cache_load_now("side_label");
    scene_stage_reset();
    scene_stage_set_camera(camera_x, camera_y);
    scene_view_start();
    script_tables_clear(&tables);
    snprintf(text, sizeof(text), "fxmovie light 1 1 0 -1 1\nfxjump 0 0 0 0\nfxpiece 0 0 0 1 1 0 0 1 1\nfxframe 0 1 %d %d %d %d %d %d %d %d\neffect %d movie light 0 1 0 0\n", -half_width, -half_height, half_width, -half_height, half_width, half_height, -half_width, half_height, effect_id);
    CHECK(script_tables_read_effects(&tables, text, (unsigned int)strlen(text)));
    script_view_start(&tables);
    script_ui_view_start(&tables);
    script_view_effect_spawned(script_tables_find_effect(&tables, effect_id), "light", x, y);
}

static struct renderer_rect area_drawn(void)
{
    struct renderer_rect nowhere = { 0.0f, 0.0f, 0.0f, 0.0f };
    const struct fake_draw *draw;

    fake_renderer_clear_draws();
    script_view_draw_on_world();
    draw = draw_from_a_texture_as_wide_as(PAGE_SIDE);
    CHECK(draw != NULL);
    return draw != NULL ? draw->screen_area : nowhere;
}

static void check_area(struct renderer_rect area, float x, float y, float width, float height)
{
    CHECK(fabsf(area.x - x) < 0.01f);
    CHECK(fabsf(area.y - y) < 0.01f);
    CHECK(fabsf(area.width - width) < 0.01f);
    CHECK(fabsf(area.height - height) < 0.01f);
}

static void test_the_camera_never_moves_an_effect_on_the_screen(void)
{
    static const int on_the_screen[] = { 0x5, 0xa, 0xb, 0xc, 0xd, 0xe, 0x2a, 0x2b, 0x3c, 0x3f, 0x55, 0x7f, 0xf0 };
    static const int in_the_room[] = { 0x4, 0x6, 0x9, 0xf, 0x2c, 0x3d, 0x3e, 0x54, 0xcf, 0xf1 };
    struct renderer_rect before;
    unsigned int index;

    for (index = 0; index < sizeof(on_the_screen) / sizeof(on_the_screen[0]); index++) {
        spawn(on_the_screen[index], 8, 8, 16.0f, -32.0f, 0.0f, 0.0f);
        check_area(area_drawn(), 480.0f + 8.0f * 2.8125f, 272.0f + 24.0f * 2.8125f, 45.0f, 45.0f);
        spawn(on_the_screen[index], 8, 8, 16.0f, -32.0f, 300.0f, 120.0f);
        check_area(area_drawn(), 480.0f + 8.0f * 2.8125f, 272.0f + 24.0f * 2.8125f, 45.0f, 45.0f);
    }
    for (index = 0; index < sizeof(in_the_room) / sizeof(in_the_room[0]); index++) {
        spawn(in_the_room[index], 8, 8, 160.0f, 100.0f, 0.0f, 0.0f);
        before = area_drawn();
        spawn(in_the_room[index], 8, 8, 160.0f, 100.0f, 40.0f, 0.0f);
        check_area(area_drawn(), before.x - 40.0f * 2.8125f, before.y, 45.0f, 45.0f);
    }
}

static void test_a_movie_as_big_as_the_ds_screen_fills_the_wide_view(void)
{
    spawn(0x7f, 128, 96, 0.0f, 0.0f, 300.0f, 120.0f);
    check_area(area_drawn(), 0.0f, 272.0f - 360.0f, 960.0f, 720.0f);
    spawn(0x7f, 118, 96, 0.0f, 0.0f, 300.0f, 120.0f);
    check_area(area_drawn(), 480.0f - 118.0f * 2.8125f, 2.0f, 236.0f * 2.8125f, 540.0f);
    spawn(0x7f, 128, 79, 0.0f, 0.0f, 300.0f, 120.0f);
    check_area(area_drawn(), 120.0f, 272.0f - 79.0f * 2.8125f, 720.0f, 158.0f * 2.8125f);
    spawn(0x3d, 128, 96, 128.0f, 96.0f, 0.0f, 0.0f);
    CHECK(fabsf(area_drawn().width - 720.0f) < 0.01f);
}

static void read_a_movie(int effect_id, const char *frames, float x)
{
    char text[512];

    spawn(effect_id, 8, 8, x, 0.0f, 300.0f, 120.0f);
    script_tables_clear(&tables);
    snprintf(text, sizeof(text), "fxmovie light 1 1 0 -1 1\nfxpiece 0 0 0 1 1 0 0 1 1\n%seffect %d movie light 0 1 0 0\n", frames, effect_id);
    CHECK(script_tables_read_effects(&tables, text, (unsigned int)strlen(text)));
    script_view_start(&tables);
    script_view_effect_spawned(script_tables_find_effect(&tables, effect_id), "light", x, 0.0f);
}

static void test_static_drawn_as_two_halves_fills_the_wide_view(void)
{
    const char *left_half = "fxframe 0 1 -128 -96 0 -96 0 96 -128 96\n";

    read_a_movie(0x3c, left_half, 0.0f);
    check_area(area_drawn(), 0.0f, 272.0f - 360.0f, 480.0f, 720.0f);
    read_a_movie(0x3c, left_half, 128.0f);
    check_area(area_drawn(), 480.0f, 272.0f - 360.0f, 480.0f, 720.0f);
}

static void test_every_frame_of_a_movie_has_one_size(void)
{
    float narrowest = 9999.0f;
    float widest = 0.0f;
    int tick;

    read_a_movie(0x2a, "fxframe 0 1 -84 -100 121 -100 121 90 -84 90\nfxframe 0 1 -142 -163 143 -163 143 123 -142 123\n", 0.0f);
    for (tick = 0; tick < 4; tick++) {
        narrowest = fminf(narrowest, area_drawn().width);
        widest = fmaxf(widest, area_drawn().width);
        script_view_advance();
    }
    CHECK(fabsf(narrowest - 205.0f * 3.75f) < 0.01f);
    CHECK(fabsf(widest - 285.0f * 3.75f) < 0.01f);
}

static float side_label_opacity(void)
{
    const struct fake_draw *draw;

    fake_renderer_clear_draws();
    script_ui_view_draw_under_talk();
    script_ui_view_draw();
    draw = draw_from_a_texture_as_wide_as(LABEL_SIDE);
    return draw != NULL ? draw->color.alpha : 0.0f;
}

static void show_the_side_label(void)
{
    struct script_hud_view view;

    memset(&view, 0, sizeof(view));
    view.side_is_on = 1;
    view.world_is_running = 1;
    script_ui_view_hud_changed(&view);
}

static void test_the_clock_covers_the_side_label_until_it_fades(void)
{
    spawn(0x7f, 128, 96, 0.0f, 0.0f, 0.0f, 0.0f);
    show_the_side_label();
    CHECK(side_label_opacity() == 1.0f);
    spawn(CLOCK, 128, 96, 0.0f, 0.0f, 0.0f, 0.0f);
    show_the_side_label();
    CHECK(side_label_opacity() == 0.0f);
    script_view_effect_fade_out_started("light", 4);
    script_view_advance();
    CHECK(side_label_opacity() == 0.0f);
    script_view_advance();
    CHECK(fabsf(side_label_opacity() - 0.25f) < 0.01f);
    script_view_effect_deleted("light");
    script_view_advance();
    script_view_advance();
    CHECK(side_label_opacity() == 1.0f);
}

static void spawn_named(int effect_id, const char *name)
{
    script_view_effect_spawned(script_tables_find_effect(&tables, effect_id), name, 0.0f, 0.0f);
}

static void check_the_order(int first_spawned, int second_spawned, float first_drawn_width, float second_drawn_width)
{
    static const char *text = "fxmovie face 1 1 0 -1 1\nfxpiece 0 0 0 1 1 0 0 1 1\nfxframe 0 1 -8 -8 8 -8 8 8 -8 8\neffect 42 movie face 0 1 0 0\nfxmovie rays 1 1 0 -1 1\nfxpiece 0 0 0 1 1 0 0 1 1\nfxframe 0 1 -16 -8 16 -8 16 8 -16 8\neffect 43 movie rays 0 1 0 0\neffect 60 movie rays 0 1 0 0\n";
    float widths[2] = { 0.0f, 0.0f };
    int found = 0;
    int index;

    spawn(CLOCK_FACE, 8, 8, 0.0f, 0.0f, 0.0f, 0.0f);
    fake_files_add_rgba_texture("assets/textures/fx_face_00.gtex", PAGE_SIDE, PAGE_SIDE);
    fake_files_add_rgba_texture("assets/textures/fx_rays_00.gtex", PAGE_SIDE, PAGE_SIDE);
    texture_cache_load_now("fx_face_00");
    texture_cache_load_now("fx_rays_00");
    script_tables_clear(&tables);
    CHECK(script_tables_read_effects(&tables, text, (unsigned int)strlen(text)));
    script_view_start(&tables);
    spawn_named(first_spawned, "first");
    spawn_named(second_spawned, "second");
    fake_renderer_clear_draws();
    script_view_draw_on_world();
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        if (fake_renderer_texture_width(fake_renderer_draw(index)->texture) == PAGE_SIDE && found < 2) {
            widths[found] = fake_renderer_draw(index)->screen_area.width;
            found++;
        }
    }
    CHECK_INT(found, 2);
    CHECK(fabsf(widths[0] - first_drawn_width) < 0.01f);
    CHECK(fabsf(widths[1] - second_drawn_width) < 0.01f);
}

static void test_the_clock_face_covers_its_rays_in_either_order(void)
{
    check_the_order(CLOCK_FACE, CLOCK, 90.0f, 45.0f);
    check_the_order(CLOCK, CLOCK_FACE, 90.0f, 45.0f);
}

int main(void)
{
    test_the_camera_never_moves_an_effect_on_the_screen();
    test_a_movie_as_big_as_the_ds_screen_fills_the_wide_view();
    test_static_drawn_as_two_halves_fills_the_wide_view();
    test_every_frame_of_a_movie_has_one_size();
    test_the_clock_covers_the_side_label_until_it_fades();
    test_the_clock_face_covers_its_rays_in_either_order();
    fake_files_reset();
    return test_finish("unit/effects_stay_on_the_screen");
}
