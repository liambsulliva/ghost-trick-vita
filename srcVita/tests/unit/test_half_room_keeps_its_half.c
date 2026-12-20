#include <math.h>
#include "fakes/fake_platform.h"
#include "fakes/fake_reader.h"
#include "fakes/fake_renderer.h"
#include "fakes/fake_texture_files.h"
#include "scene_stage.h"
#include "scene_view.h"
#include "test_support.h"
#include "texture_cache.h"

#define PICTURE_LEFT 120.0f
#define PICTURE_WIDTH 720.0f

static void start_with_a_plate_under_a_camera(float x, float width, float camera_y)
{
    int round;

    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_files_add_rgba_texture("tex/lab.gtex", 2, 2);
    texture_cache_init("tex", 1u << 20);
    scene_stage_reset();
    scene_stage_add_plate("lab", x, 0.0f, width, 192.0f);
    scene_stage_set_camera(0.0f, camera_y);
    texture_cache_use_or_start_loading("lab");
    for (round = 0; round < 8; round++) {
        fake_reader_release_reads(64);
        texture_cache_upload_finished_reads(64);
        texture_cache_begin_frame();
    }
    fake_renderer_clear_draws();
    scene_view_draw_world(scene_stage_view());
}

static void start_with_a_plate(float x, float width)
{
    start_with_a_plate_under_a_camera(x, width, 0.0f);
}

static float left_of_the_lab(void)
{
    int index;

    for (index = 0; index < fake_renderer_draw_count(); index++) {
        if (!fake_renderer_draw(index)->is_filled_rect) {
            return fake_renderer_draw(index)->screen_area.x;
        }
    }
    CHECK(0);
    return 0.0f;
}

static float top_of_the_lab(void)
{
    int index;

    for (index = 0; index < fake_renderer_draw_count(); index++) {
        if (!fake_renderer_draw(index)->is_filled_rect) {
            return fake_renderer_draw(index)->screen_area.y;
        }
    }
    CHECK(0);
    return 0.0f;
}

static void test_a_camera_below_the_art_moves_the_picture_up(void)
{
    float top;

    start_with_a_plate_under_a_camera(0.0f, 256.0f, 0.0f);
    top = top_of_the_lab();
    start_with_a_plate_under_a_camera(0.0f, 256.0f, 24.0f);
    CHECK(fabsf(top - top_of_the_lab() - 24.0f * VITA_PIXELS_PER_DS_PIXEL) < 0.01f);
}

static void check_a_shake_moves_the_picture(float camera_y, float shake_x, float shake_y)
{
    float left;
    float top;

    start_with_a_plate_under_a_camera(0.0f, 256.0f, camera_y);
    left = left_of_the_lab();
    top = top_of_the_lab();
    fake_renderer_clear_draws();
    scene_stage_shake_camera(shake_x, shake_y);
    scene_view_draw_world(scene_stage_view());
    CHECK(fabsf(left - left_of_the_lab() - shake_x * VITA_PIXELS_PER_DS_PIXEL) < 0.01f);
    CHECK(fabsf(top - top_of_the_lab() - shake_y * VITA_PIXELS_PER_DS_PIXEL) < 0.01f);
}

static void test_a_shake_moves_the_picture_by_the_same_amount_each_way(void)
{
    static const float camera_rows[] = { 0.0f, 24.0f };
    unsigned int row;

    for (row = 0; row < sizeof(camera_rows) / sizeof(camera_rows[0]); row++) {
        check_a_shake_moves_the_picture(camera_rows[row], 0.0f, 4.0f);
        check_a_shake_moves_the_picture(camera_rows[row], 0.0f, -4.0f);
        check_a_shake_moves_the_picture(camera_rows[row], 2.0f, 0.0f);
        check_a_shake_moves_the_picture(camera_rows[row], -2.0f, 0.0f);
    }
}

static void check_the_lab_is_drawn_at(float x, float width)
{
    int index;

    for (index = 0; index < fake_renderer_draw_count(); index++) {
        if (!fake_renderer_draw(index)->is_filled_rect) {
            CHECK(fabsf(fake_renderer_draw(index)->screen_area.x - (x)) < 0.01f);
            CHECK(fabsf(fake_renderer_draw(index)->screen_area.width - (width)) < 0.01f);
            return;
        }
    }
    CHECK(0);
}

int main(void)
{
    start_with_a_plate(128.0f, 128.0f);
    check_the_lab_is_drawn_at(PICTURE_LEFT + PICTURE_WIDTH / 2.0f, PICTURE_WIDTH / 2.0f);
    start_with_a_plate(0.0f, 128.0f);
    check_the_lab_is_drawn_at(PICTURE_LEFT, PICTURE_WIDTH / 2.0f);
    start_with_a_plate(0.0f, 256.0f);
    check_the_lab_is_drawn_at(PICTURE_LEFT, PICTURE_WIDTH);
    test_a_camera_below_the_art_moves_the_picture_up();
    test_a_shake_moves_the_picture_by_the_same_amount_each_way();
    scene_stage_reset();
    fake_files_reset();
    return test_finish("unit/half_room_keeps_its_half");
}
