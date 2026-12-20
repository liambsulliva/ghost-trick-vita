#include <math.h>
#include "fakes/fake_renderer.h"
#include "ds_units.h"
#include "scene_effects.h"
#include "scene_stage.h"
#include "scene_view.h"
#include "test_support.h"

#define LIGHT_RADIUS 20.0f
#define DS_SCREEN_MIDDLE_X 128.0f
#define DS_SCREEN_MIDDLE_Y 96.0f
#define A_CAMERA_X 300.0f
#define A_CAMERA_Y 150.0f
#define BEAM_HALF_WIDTH 80.0f
#define NARROW_ROOM_WIDTH 288.0f
#define NARROW_ROOM_CAMERA_X 32.0f
#define NOT_DRAWN (-10000.0f)

static float light_centre_x;
static float light_centre_y;

static void draw_and_find_the_light(void)
{
    int index;

    fake_renderer_clear_draws();
    scene_view_draw_light_circles(scene_stage_view());
    light_centre_x = NOT_DRAWN;
    light_centre_y = NOT_DRAWN;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        const struct fake_draw *draw;

        draw = fake_renderer_draw(index);
        if (!draw->is_filled_rect && !draw->is_rect_batch && draw->screen_area.width == LIGHT_RADIUS * 2.0f * VITA_PIXELS_PER_DS_PIXEL) {
            light_centre_x = draw->screen_area.x + draw->screen_area.width / 2.0f;
            light_centre_y = draw->screen_area.y + draw->screen_area.height / 2.0f;
        }
    }
}

static void set_up_a_light_at_the_ds_screen_middle(void)
{
    fake_renderer_reset();
    scene_view_start();
    scene_stage_reset();
    scene_effects_create_iris(scene_stage_effects(), "light", DS_SCREEN_MIDDLE_X, DS_SCREEN_MIDDLE_Y, LIGHT_RADIUS, 1.0f, 0);
}

static void test_a_pinned_light_stays_put_when_the_camera_moves(void)
{
    set_up_a_light_at_the_ds_screen_middle();
    scene_effects_pin_iris(scene_stage_effects(), "light", 1);
    scene_stage_set_camera(0.0f, 0.0f);
    draw_and_find_the_light();
    CHECK(light_centre_x == (float)RENDERER_WIDTH / 2.0f);
    CHECK(light_centre_y == (float)RENDERER_HEIGHT / 2.0f);
    scene_stage_set_camera(A_CAMERA_X, A_CAMERA_Y);
    draw_and_find_the_light();
    CHECK(light_centre_x == (float)RENDERER_WIDTH / 2.0f);
    CHECK(light_centre_y == (float)RENDERER_HEIGHT / 2.0f);
    scene_view_stop();
}

static void test_a_pinned_light_stays_on_its_art_at_the_edge_of_a_narrow_room(void)
{
    float in_the_world;

    set_up_a_light_at_the_ds_screen_middle();
    scene_stage_add_plate("room_83", 0.0f, 0.0f, NARROW_ROOM_WIDTH, 432.0f);
    scene_stage_set_camera(NARROW_ROOM_CAMERA_X, 240.0f);
    scene_effects_create_iris(scene_stage_effects(), "light", NARROW_ROOM_CAMERA_X + DS_SCREEN_MIDDLE_X, DS_SCREEN_MIDDLE_Y, LIGHT_RADIUS, 1.0f, 0);
    draw_and_find_the_light();
    in_the_world = light_centre_x;
    scene_effects_create_iris(scene_stage_effects(), "light", DS_SCREEN_MIDDLE_X, DS_SCREEN_MIDDLE_Y, LIGHT_RADIUS, 1.0f, 0);
    scene_effects_pin_iris(scene_stage_effects(), "light", 1);
    draw_and_find_the_light();
    CHECK(light_centre_x != NOT_DRAWN);
    CHECK(fabsf(light_centre_x - in_the_world) < 0.01f);
    scene_view_stop();
}

static void test_a_shake_moves_the_world_and_not_a_pinned_light(void)
{
    float pinned_x;
    float pinned_y;
    float world_x;
    float world_y;

    set_up_a_light_at_the_ds_screen_middle();
    scene_stage_add_plate("room_83", 0.0f, 0.0f, NARROW_ROOM_WIDTH, 192.0f);
    draw_and_find_the_light();
    world_x = light_centre_x;
    world_y = light_centre_y;
    scene_stage_shake_camera(2.0f, 4.0f);
    draw_and_find_the_light();
    CHECK(fabsf(world_x - light_centre_x - 2.0f * VITA_PIXELS_PER_DS_PIXEL) < 0.01f);
    CHECK(fabsf(world_y - light_centre_y - 4.0f * VITA_PIXELS_PER_DS_PIXEL) < 0.01f);
    scene_stage_shake_camera(0.0f, 0.0f);
    scene_effects_pin_iris(scene_stage_effects(), "light", 1);
    draw_and_find_the_light();
    pinned_x = light_centre_x;
    pinned_y = light_centre_y;
    CHECK(pinned_x != NOT_DRAWN);
    scene_stage_shake_camera(2.0f, 4.0f);
    draw_and_find_the_light();
    CHECK(light_centre_x == pinned_x);
    CHECK(light_centre_y == pinned_y);
    scene_view_stop();
}

static void test_a_light_in_the_world_moves_with_the_camera(void)
{
    float first_x;

    set_up_a_light_at_the_ds_screen_middle();
    scene_stage_set_camera(0.0f, 0.0f);
    draw_and_find_the_light();
    first_x = light_centre_x;
    CHECK(first_x != NOT_DRAWN);
    scene_stage_set_camera(A_CAMERA_X, A_CAMERA_Y);
    draw_and_find_the_light();
    CHECK(light_centre_x != NOT_DRAWN);
    CHECK(light_centre_x != first_x);
    scene_view_stop();
}

static int the_drawn_area_is_the_screen(void)
{
    float area;
    int index;
    int part;

    area = 0.0f;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        const struct fake_draw *draw;

        draw = fake_renderer_draw(index);
        if (draw->is_rect_batch) {
            CHECK(draw->color.red == 0.0f && draw->color.green == 0.0f && draw->color.blue == 0.0f && draw->color.alpha == 1.0f);
            for (part = 0; part < draw->batched_rect_count; part++) {
                area = area + fake_renderer_batched_rects(draw)[part].width * fake_renderer_batched_rects(draw)[part].height;
            }
        } else if (!draw->is_filled_rect) {
            area = area + draw->screen_area.width * draw->screen_area.height;
        }
    }
    return area > (float)RENDERER_WIDTH * RENDERER_HEIGHT - 2.0f && area < (float)RENDERER_WIDTH * RENDERER_HEIGHT + 2.0f;
}

static int sprites_drawn(void)
{
    int count;
    int index;

    count = 0;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        count = count + (!fake_renderer_draw(index)->is_filled_rect && !fake_renderer_draw(index)->is_rect_batch);
    }
    return count;
}

static void draw_two_lights(float apart_x, float apart_y)
{
    set_up_a_light_at_the_ds_screen_middle();
    scene_stage_set_camera(0.0f, 0.0f);
    scene_effects_create_iris(scene_stage_effects(), "other", DS_SCREEN_MIDDLE_X + apart_x, DS_SCREEN_MIDDLE_Y + apart_y, LIGHT_RADIUS, 1.0f, 0);
    draw_and_find_the_light();
}

static void test_two_lights_each_open_the_dark(void)
{
    draw_two_lights(LIGHT_RADIUS * 2.5f, 0.0f);
    CHECK_INT(sprites_drawn(), 2);
    CHECK(the_drawn_area_is_the_screen());
    scene_view_stop();
}

static void test_lights_with_crossing_squares_cover_each_pixel_once(void)
{
    draw_two_lights(LIGHT_RADIUS * 1.5f, LIGHT_RADIUS * 1.5f);
    CHECK(sprites_drawn() > 2);
    CHECK(the_drawn_area_is_the_screen());
    scene_view_stop();
}

static float covered_width_of_the_middle_row(const struct fake_draw *draw)
{
    const struct renderer_rect *rects;
    float covered;
    int index;

    rects = fake_renderer_batched_rects(draw);
    covered = 0.0f;
    for (index = 0; index < draw->batched_rect_count; index++) {
        if (rects[index].y <= RENDERER_HEIGHT / 2.0f && rects[index].y + rects[index].height > RENDERER_HEIGHT / 2.0f) {
            covered = covered + rects[index].width;
        }
    }
    return covered;
}

static float lit_width_of_the_middle_row(void)
{
    int index;

    fake_renderer_clear_draws();
    scene_view_draw_covers(scene_stage_view());
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        if (fake_renderer_draw(index)->is_rect_batch) {
            return (float)RENDERER_WIDTH - covered_width_of_the_middle_row(fake_renderer_draw(index));
        }
    }
    return NOT_DRAWN;
}

static float lit_width_under_a_camera_away_from_the_beam(int is_on_the_screen)
{
    fake_renderer_reset();
    scene_view_start();
    scene_stage_reset();
    scene_effects_create_beam(scene_stage_effects(), "spot", 127.0f, -50.0f, 127.0f, 172.0f, BEAM_HALF_WIDTH);
    scene_effects_pin_beam(scene_stage_effects(), "spot", is_on_the_screen);
    scene_effects_set_mask(scene_stage_effects(), 1);
    scene_stage_set_camera(268.0f, 0.0f);
    return lit_width_of_the_middle_row();
}

static void test_a_pinned_beam_lights_the_screen_wherever_the_camera_is(void)
{
    float pinned;

    pinned = lit_width_under_a_camera_away_from_the_beam(1);
    CHECK(pinned > BEAM_HALF_WIDTH * VITA_PIXELS_PER_DS_PIXEL);
    CHECK(lit_width_under_a_camera_away_from_the_beam(0) < pinned / 2.0f);
    scene_view_stop();
}

static void test_a_beam_faded_to_nothing_opens_no_other_beam_s_dark(void)
{
    float alone;

    alone = lit_width_under_a_camera_away_from_the_beam(1);
    scene_effects_create_beam(scene_stage_effects(), "old", 40.0f, -50.0f, 40.0f, 172.0f, BEAM_HALF_WIDTH);
    scene_effects_pin_beam(scene_stage_effects(), "old", 1);
    CHECK(lit_width_of_the_middle_row() > alone);
    scene_effects_ramp_beam_cover(scene_stage_effects(), "old", 0.0f, 0);
    CHECK(lit_width_of_the_middle_row() == alone);
    scene_view_stop();
}

static int the_last_draw_covers_the_screen_with(float red, float alpha)
{
    const struct fake_draw *draw;

    fake_renderer_clear_draws();
    scene_view_draw_covers(scene_stage_view());
    draw = fake_renderer_draw(fake_renderer_draw_count() - 1);
    return draw->is_filled_rect && draw->screen_area.width == RENDERER_WIDTH && draw->screen_area.height == RENDERER_HEIGHT && draw->color.red == red && draw->color.alpha == alpha;
}

static void test_a_script_fade_covers_what_a_light_leaves_open(void)
{
    (void)lit_width_under_a_camera_away_from_the_beam(1);
    CHECK(!the_last_draw_covers_the_screen_with(0.0f, 1.0f));
    scene_effects_set_cover_mask(scene_stage_effects(), 1, 0, 1.0f, 0);
    CHECK(the_last_draw_covers_the_screen_with(0.0f, 1.0f));
    scene_effects_set_cover_mask(scene_stage_effects(), 1, 0, 0.5f, 1);
    CHECK(the_last_draw_covers_the_screen_with(1.0f, 0.5f));
    scene_view_stop();
    set_up_a_light_at_the_ds_screen_middle();
    scene_effects_set_cover_mask(scene_stage_effects(), 1, 0, 1.0f, 0);
    CHECK(the_last_draw_covers_the_screen_with(0.0f, 1.0f));
    scene_view_stop();
}

static void test_a_beam_s_dark_is_black_at_the_beam_s_own_strength(void)
{
    const struct fake_draw *dark;
    int index;

    (void)lit_width_under_a_camera_away_from_the_beam(1);
    scene_effects_set_cover_mask(scene_stage_effects(), 1, 0, 0.0f, 0);
    scene_effects_ramp_beam_cover(scene_stage_effects(), "spot", 0.5f, 0);
    (void)lit_width_of_the_middle_row();
    dark = NULL;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        dark = fake_renderer_draw(index)->is_rect_batch ? fake_renderer_draw(index) : dark;
    }
    CHECK(dark != NULL && dark->color.red == 0.0f && dark->color.green == 0.0f && dark->color.blue == 0.0f && dark->color.alpha == 0.5f);
    scene_view_stop();
}

int main(void)
{
    test_a_beam_s_dark_is_black_at_the_beam_s_own_strength();
    test_a_beam_faded_to_nothing_opens_no_other_beam_s_dark();
    test_a_script_fade_covers_what_a_light_leaves_open();
    test_two_lights_each_open_the_dark();
    test_lights_with_crossing_squares_cover_each_pixel_once();
    test_a_pinned_beam_lights_the_screen_wherever_the_camera_is();
    test_a_pinned_light_stays_put_when_the_camera_moves();
    test_a_pinned_light_stays_on_its_art_at_the_edge_of_a_narrow_room();
    test_a_shake_moves_the_world_and_not_a_pinned_light();
    test_a_light_in_the_world_moves_with_the_camera();
    return test_finish("unit/pinned_light_draw");
}
