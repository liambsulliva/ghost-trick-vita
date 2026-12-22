#include <math.h>
#include <string.h>
#include "fakes/fake_platform.h"
#include "fakes/fake_renderer.h"
#include "fakes/fake_reader.h"
#include "fakes/fake_texture_files.h"
#include "ds_units.h"
#include "scene_stage.h"
#include "scene_view.h"
#include "script_tables.h"
#include "script_view.h"
#include "texture_cache.h"
#include "test_support.h"

static struct script_tables tables;

static void finish_every_read(void)
{
    int round;

    for (round = 0; round < 64; round++) {
        fake_reader_release_reads(64);
        texture_cache_upload_finished_reads(64);
        texture_cache_begin_frame();
    }
}

static renderer_texture loaded(const char *name)
{
    const struct cached_texture *texture;

    texture = texture_cache_use_or_start_loading(name);
    finish_every_read();
    texture = texture_cache_use_or_start_loading(name);
    CHECK(texture != NULL && texture->state == CACHED_TEXTURE_READY);
    return texture != NULL ? texture->texture : 0;
}

static int draws_of(renderer_texture texture)
{
    int count;
    int index;

    count = 0;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        if (fake_renderer_draw(index)->texture == texture) {
            count = count + 1;
        }
    }
    return count;
}

static void start_in_the_ghost_view_on_a_dead_core(void)
{
    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_files_add_rgba_texture("tex/soul_glow.gtex", 2, 2);
    fake_files_add_rgba_texture("tex/soul_orb.gtex", 2, 2);
    texture_cache_init("tex", 1u << 20);
    script_tables_clear(&tables);
    script_view_start(&tables);
    script_view_soul_changed(1, 0);
    script_view_cursor_moved(1, 100.0f, 100.0f, 100.0f, 100.0f, 0);
}

static void draw_with_a_core_marked(void)
{
    script_view_core_marked(0, 0, 100.0f, 100.0f, 1, 1.0f);
    script_view_core_marked(1, 0, 200.0f, 120.0f, 0, 1.0f);
    fake_renderer_clear_draws();
    script_view_draw_on_world();
}

static void test_the_ghost_view_draws_its_cores_without_the_swirl(void)
{
    renderer_texture glow;
    renderer_texture orb;

    start_in_the_ghost_view_on_a_dead_core();
    glow = loaded("soul_glow");
    orb = loaded("soul_orb");
    draw_with_a_core_marked();
    CHECK_INT(draws_of(glow), 3);
    CHECK(draws_of(orb) >= 3);
}

static void test_the_swirl_hides_every_part_of_the_ghost_view(void)
{
    renderer_texture glow;
    renderer_texture orb;

    start_in_the_ghost_view_on_a_dead_core();
    glow = loaded("soul_glow");
    orb = loaded("soul_orb");
    script_view_swirl_changed(1);
    draw_with_a_core_marked();
    CHECK_INT(draws_of(glow), 0);
    CHECK_INT(draws_of(orb), 0);
    script_view_swirl_changed(0);
    draw_with_a_core_marked();
    CHECK_INT(draws_of(glow), 3);
}

static void test_the_ds_soul_shows_its_core_orb_over_its_cloud(void)
{
    renderer_texture blob;
    renderer_texture orb;
    int last_blob;
    int last_orb;
    int index;
    int tick;

    start_in_the_ghost_view_on_a_dead_core();
    fake_files_add_rgba_texture("tex/soul_blob.gtex", 2, 2);
    texture_cache_use_sharp_art(1);
    blob = loaded("soul_blob");
    orb = loaded("soul_orb");
    loaded("soul_glow");
    for (tick = 0; tick < 40; tick++) {
        script_view_advance();
    }
    fake_renderer_clear_draws();
    script_view_draw_on_world();
    last_blob = -1;
    last_orb = -1;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        const struct fake_draw *draw;

        draw = fake_renderer_draw(index);
        if (draw->texture == blob) {
            last_blob = index;
        } else if (draw->texture == orb) {
            last_orb = index;
        }
    }
    CHECK(last_blob >= 0);
    CHECK(last_orb > last_blob);
    texture_cache_use_sharp_art(0);
}

static const struct fake_draw *draw_at(float center_x, renderer_texture texture)
{
    int index;

    for (index = fake_renderer_draw_count() - 1; index >= 0; index--) {
        const struct fake_draw *draw;
        float away;

        draw = fake_renderer_draw(index);
        away = draw->screen_area.x + draw->screen_area.width / 2.0f - center_x;
        if (draw->texture == texture && away > -1.0f && away < 1.0f) {
            return draw;
        }
    }
    return NULL;
}

static void test_a_core_has_native_size_and_only_its_solid_middle_on_the_ds(void)
{
    const struct fake_draw *draw;
    renderer_texture blob;
    renderer_texture glow;
    renderer_texture orb;
    float screen_x;
    float screen_y;

    start_in_the_ghost_view_on_a_dead_core();
    fake_files_add_rgba_texture("tex/soul_blob.gtex", 2, 2);
    blob = loaded("soul_blob");
    glow = loaded("soul_glow");
    orb = loaded("soul_orb");
    scene_view_world_to_screen(scene_stage_view(), 200.0f, 120.0f, &screen_x, &screen_y);
    draw_with_a_core_marked();
    draw = draw_at(screen_x, glow);
    CHECK(draw != NULL && fabsf(draw->screen_area.width - 22.4f * VITA_PIXELS_PER_DS_PIXEL) < 0.01f);
    draw = draw_at(screen_x, orb);
    CHECK(draw != NULL && draw->screen_area.width == 16.0f * VITA_PIXELS_PER_DS_PIXEL);
    texture_cache_use_sharp_art(1);
    blob = loaded("soul_blob");
    glow = loaded("soul_glow");
    orb = loaded("soul_orb");
    draw_with_a_core_marked();
    CHECK(draw_at(screen_x, orb) == NULL);
    draw = draw_at(screen_x, blob);
    CHECK(draw != NULL && draw->is_flat);
    texture_cache_use_sharp_art(0);
}

static void test_every_glow_swings_between_native_alphas_and_keeps_its_size(void)
{
    float alphas[84];
    float screen_x;
    float screen_y;
    renderer_texture glow;
    int tick;
    int at_the_top;

    start_in_the_ghost_view_on_a_dead_core();
    glow = loaded("soul_glow");
    scene_view_world_to_screen(scene_stage_view(), 200.0f, 120.0f, &screen_x, &screen_y);
    at_the_top = 0;
    for (tick = 0; tick < 84; tick++) {
        const struct fake_draw *draw;

        script_view_advance();
        draw_with_a_core_marked();
        draw = draw_at(screen_x, glow);
        CHECK(draw != NULL);
        alphas[tick] = draw == NULL ? 0.0f : draw->color.alpha * 31.0f;
        CHECK(alphas[tick] > 23.99f && alphas[tick] < 31.01f);
        CHECK(draw != NULL && fabsf(draw->screen_area.width - 22.4f * VITA_PIXELS_PER_DS_PIXEL) < 0.01f);
        CHECK(tick == 0 || fabsf(alphas[tick] - alphas[tick - 1]) < 1.01f);
        CHECK(tick < 42 || fabsf(alphas[tick] - alphas[tick - 42]) < 0.01f);
        at_the_top = at_the_top + (alphas[tick] > 30.5f);
    }
    CHECK_INT(at_the_top, 2);
}

int main(void)
{
    test_a_core_has_native_size_and_only_its_solid_middle_on_the_ds();
    test_the_ghost_view_draws_its_cores_without_the_swirl();
    test_the_swirl_hides_every_part_of_the_ghost_view();
    test_the_ds_soul_shows_its_core_orb_over_its_cloud();
    test_every_glow_swings_between_native_alphas_and_keeps_its_size();
    fake_files_reset();
    return test_finish("unit/swirl_hides_soul_view");
}
