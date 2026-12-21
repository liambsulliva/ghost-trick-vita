#include <string.h>
#include "fakes/fake_platform.h"
#include "fakes/fake_reader.h"
#include "fakes/fake_renderer.h"
#include "fakes/fake_texture_files.h"
#include "scene_stage.h"
#include "scene_view.h"
#include "script_bridge.h"
#include "script_tables.h"
#include "script_view.h"
#include "telephone_lights.h"
#include "texture_cache.h"
#include "test_support.h"

#define CORE 0x74c365b4u
#define LINE_RIGHT 0x19062b66u
#define LINE_LEFT 0x30176a2bu
#define LINE_DOWN 0x03a43754u
#define LINE_UP 0x39fde920u
#define TICKS_ON_THE_FLOOR 25
#define TICKS_TO_THE_PHONE 21
#define PAGE_SIDE 8

static const struct telephone_view ghost_view = { .left = 100.0f, .top = 50.0f, .width = 300.0f, .height = 192.0f, .ghost_view_is_up = 1 };
static const struct telephone_view living_view = { .left = 100.0f, .top = 50.0f, .width = 300.0f, .height = 192.0f };
static const struct telephone_view missile_view = { .left = 100.0f, .top = 50.0f, .width = 300.0f, .height = 192.0f, .ghost_view_is_up = 1, .ghost_is_missile = 1 };
static struct telephone_light light;
static struct telephone_bar bars[TELEPHONE_LIGHT_BAR_MAX];
static struct script_tables tables;

static void step(const struct telephone_view *view, int ticks)
{
    int tick;

    for (tick = 0; tick < ticks; tick++) {
        telephone_light_step(&light, view);
    }
}

static void start(unsigned int class_id, float x, float y, float depth)
{
    telephone_light_start(&light, class_id);
    telephone_light_place(&light, x, y, depth);
}

static void check_bar(int index, float x, float y, float width, float height)
{
    CHECK(bars[index].x == x);
    CHECK(bars[index].y == y);
    CHECK(bars[index].width == width);
    CHECK(bars[index].height == height);
}

static void check_ball(float x, float y)
{
    float ball_x;
    float ball_y;

    telephone_light_ball(&light, &living_view, &ball_x, &ball_y);
    CHECK(ball_x == x);
    CHECK(ball_y == y);
}

static void test_a_call_runs_along_the_floor_and_climbs_to_the_phone(void)
{
    start(CORE, 300.0f, 110.0f, 28.0f);
    CHECK_INT(telephone_light_bars(&light, &living_view, bars), 0);
    step(&living_view, 1);
    check_ball(419.0f, 213.0f);
    step(&living_view, TICKS_ON_THE_FLOOR - 2);
    CHECK_INT(light.stage, TELEPHONE_CALL_RUNS_ALONG_THE_FLOOR);
    step(&living_view, 1);
    CHECK_INT(light.stage, TELEPHONE_CALL_CLIMBS_TO_THE_PHONE);
    check_ball(300.0f, 213.0f);
    step(&living_view, 1);
    CHECK_INT(telephone_light_bars(&light, &living_view, bars), 2);
    check_bar(0, 300.0f, 213.0f, 124.0f, 2.0f);
    check_bar(1, 300.0f, 208.0f, 2.0f, 5.0f);
    CHECK(bars[0].red < 0.2f && bars[0].green == 1.0f && bars[0].blue == 1.0f && bars[0].alpha == 1.0f);
    step(&living_view, TICKS_TO_THE_PHONE - 1);
    CHECK_INT(light.stage, TELEPHONE_CALL_FADES);
    check_ball(300.0f, 110.0f);
    step(&living_view, 1);
    CHECK_INT(telephone_light_bars(&light, &living_view, bars), 2);
    CHECK(bars[0].alpha == 28.0f / 31.0f);
    CHECK(bars[1].alpha == 28.0f / 31.0f);
    step(&living_view, 9);
    CHECK_INT(telephone_light_bars(&light, &living_view, bars), 2);
    step(&living_view, 1);
    CHECK_INT(telephone_light_bars(&light, &living_view, bars), 0);
    check_ball(300.0f, 110.0f);
}

static void test_a_line_turns_once_on_its_way_to_the_edge(void)
{
    start(LINE_RIGHT, 200.0f, 110.0f, 80.0f);
    step(&living_view, 3);
    CHECK_INT(telephone_light_bars(&light, &living_view, bars), 0);
    step(&ghost_view, 1);
    CHECK_INT(telephone_light_bars(&light, &ghost_view, bars), 3);
    check_bar(0, 200.0f, 110.0f, 2.0f, 80.0f);
    check_bar(1, 200.0f, 190.0f, 200.0f, 2.0f);
    check_bar(2, 404.0f, 190.0f, 2.0f, 2.0f);
    start(LINE_LEFT, 200.0f, 110.0f, 80.0f);
    step(&ghost_view, 1);
    telephone_light_bars(&light, &ghost_view, bars);
    check_bar(0, 200.0f, 110.0f, 2.0f, 80.0f);
    check_bar(1, 100.0f, 190.0f, 102.0f, 2.0f);
    check_bar(2, 96.0f, 190.0f, 2.0f, 2.0f);
    start(LINE_DOWN, 200.0f, 110.0f, 80.0f);
    step(&ghost_view, 1);
    telephone_light_bars(&light, &ghost_view, bars);
    check_bar(0, 200.0f, 110.0f, 80.0f, 2.0f);
    check_bar(1, 280.0f, 110.0f, 2.0f, 132.0f);
    check_bar(2, 280.0f, 246.0f, 2.0f, 2.0f);
    start(LINE_UP, 200.0f, 110.0f, 80.0f);
    step(&ghost_view, 1);
    telephone_light_bars(&light, &ghost_view, bars);
    check_bar(0, 200.0f, 110.0f, 80.0f, 2.0f);
    check_bar(1, 280.0f, 50.0f, 2.0f, 62.0f);
    check_bar(2, 280.0f, 46.0f, 2.0f, 2.0f);
}

static void check_the_trail_of(unsigned int class_id)
{
    float last_x;
    float last_y;
    int tick;
    int dot;
    int starts;

    start(class_id, 200.0f, 110.0f, 80.0f);
    starts = 0;
    last_x = 0.0f;
    last_y = 0.0f;
    for (tick = 0; tick < 1000 && starts < 3; tick++) {
        step(&ghost_view, 1);
        CHECK_INT(telephone_light_bars(&light, &ghost_view, bars), 2 + (tick + 1 < TELEPHONE_TRAIL_DOTS ? tick + 1 : TELEPHONE_TRAIL_DOTS));
        if (tick > 0) {
            CHECK(bars[3].x == last_x && bars[3].y == last_y);
        }
        if (bars[2].x < 100.0f || bars[2].x > 400.0f || bars[2].y < 50.0f || bars[2].y > 242.0f) {
            starts = tick == 0 || last_x != bars[2].x || last_y != bars[2].y ? starts + (tick == 0 || (last_x >= 200.0f && last_x < 204.0f && last_y >= 110.0f && last_y < 114.0f)) : starts;
        }
        last_x = bars[2].x;
        last_y = bars[2].y;
    }
    CHECK_INT(starts, 3);
    CHECK(bars[2].alpha == 4.0f / 31.0f);
    CHECK(bars[2 + 6].alpha == 28.0f / 31.0f);
    CHECK(bars[2 + 7].alpha == 1.0f);
    CHECK(bars[2 + 14].alpha == 4.0f / 31.0f);
    for (dot = 0; dot < TELEPHONE_TRAIL_DOTS; dot++) {
        CHECK(bars[2 + dot].red == 1.0f && bars[2 + dot].green == 0.0f);
    }
}

static void test_the_glow_breathes_and_takes_the_ghost_s_color(void)
{
    float least;
    float most;
    int tick;

    start(LINE_RIGHT, 200.0f, 110.0f, 80.0f);
    least = 1.0f;
    most = 0.0f;
    for (tick = 0; tick < 200; tick++) {
        step(&ghost_view, 1);
        telephone_light_bars(&light, &ghost_view, bars);
        least = bars[0].red < least ? bars[0].red : least;
        most = bars[0].red > most ? bars[0].red : most;
        CHECK(bars[0].alpha == bars[0].red && bars[1].red == bars[0].red && bars[0].green == 0.0f);
    }
    CHECK(least == 16.0f / 31.0f);
    CHECK(most == 1.0f);
    telephone_light_bars(&light, &missile_view, bars);
    CHECK(bars[0].red == 0.0f && bars[0].green > 0.5f && bars[5].red == 0.0f && bars[5].green == 1.0f);
    step(&living_view, 1);
    step(&ghost_view, 1);
    CHECK_INT(telephone_light_bars(&light, &ghost_view, bars), 3);
}

static int balls_drawn(void)
{
    int index;
    int count;

    fake_renderer_clear_draws();
    script_view_draw_on_world();
    count = 0;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        count = count + (!fake_renderer_draw(index)->is_filled_rect && fake_renderer_texture_width(fake_renderer_draw(index)->texture) == PAGE_SIDE);
    }
    return count;
}

static int rects_drawn(void)
{
    int index;
    int count;

    count = 0;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        count = count + (fake_renderer_draw(index)->is_filled_rect != 0);
    }
    return count;
}

static int a_line_is_fading(void)
{
    int index;

    for (index = 0; index < fake_renderer_draw_count(); index++) {
        if (fake_renderer_draw(index)->is_filled_rect && fake_renderer_draw(index)->color.alpha < 1.0f) {
            return 1;
        }
    }
    return 0;
}

static void test_the_ball_turns_into_a_ring_at_the_phone_and_goes(void)
{
    static const char movie[] = "fxmovie cmn_tell_coreeff01 1 1 0 -1 1\nfxjump 0 0 0 0\nfxfinish 1 2\nfxpiece 0 0 0 1 1 0 0 1 1\nfxframe 0 1 -4 -4 4 -4 4 4 -4 4\nfxframe 0 1 -4 -4 4 -4 4 4 -4 4\nfxframe 0 1 -4 -4 4 -4 4 4 -4 4\n";
    int tick;
    int ticks_with_a_ball;
    int ticks_with_a_ring;
    int rects_before;

    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_files_add_rgba_texture("assets/textures/fx_cmn_tell_coreeff01_00.gtex", PAGE_SIDE, PAGE_SIDE);
    texture_cache_init("assets/textures", TEXTURE_CACHE_DEFAULT_BUDGET_BYTES);
    texture_cache_load_now("fx_cmn_tell_coreeff01_00");
    scene_stage_reset();
    scene_stage_set_camera(0.0f, 0.0f);
    scene_view_start();
    script_tables_clear(&tables);
    CHECK(script_tables_read_effects(&tables, movie, (unsigned int)strlen(movie)));
    script_view_start(&tables);
    script_view_free_unit_changed(0, 1, CORE, 0.0f, 0.0f, 0.0f);
    script_view_free_unit_changed(0, 1, CORE, 120.0f, 40.0f, 28.0f);
    CHECK_INT(balls_drawn(), 0);
    ticks_with_a_ball = 0;
    ticks_with_a_ring = 0;
    for (tick = 0; tick < 200; tick++) {
        script_view_advance();
        ticks_with_a_ball = ticks_with_a_ball + balls_drawn();
        ticks_with_a_ring = ticks_with_a_ring + (a_line_is_fading() && balls_drawn() == 1);
        CHECK(tick > 0 || rects_drawn() == 2);
    }
    CHECK(ticks_with_a_ball > 40 && ticks_with_a_ball < 100);
    CHECK_INT(ticks_with_a_ring, 1);
    CHECK_INT(balls_drawn(), 0);
    CHECK_INT(rects_drawn(), 0);
    script_view_free_unit_changed(0, 0, CORE, 0.0f, 0.0f, 0.0f);
    script_view_free_unit_changed(0, 1, CORE, 120.0f, 40.0f, 28.0f);
    script_view_advance();
    CHECK_INT(balls_drawn(), 1);
    CHECK_INT(rects_drawn(), 2);
    script_view_free_unit_changed(1, 1, LINE_RIGHT, 120.0f, 40.0f, 28.0f);
    script_view_advance();
    balls_drawn();
    CHECK_INT(rects_drawn(), 2);
    script_view_free_unit_changed(1, 0, LINE_RIGHT, 0.0f, 0.0f, 0.0f);
    script_view_soul_changed(1, 0);
    CHECK_INT(balls_drawn(), 1);
    rects_before = rects_drawn();
    script_view_free_unit_changed(1, 1, LINE_RIGHT, 120.0f, 40.0f, 28.0f);
    script_view_advance();
    CHECK_INT(balls_drawn(), 1);
    CHECK_INT(rects_drawn(), rects_before + 3);
}

static void test_a_script_change_takes_the_lights_with_it(void)
{
    const struct script_outputs *outputs;

    fake_renderer_reset();
    script_tables_clear(&tables);
    script_bridge_start(&tables);
    scene_stage_reset();
    outputs = script_bridge_outputs();
    outputs->free_unit_changed(0, 1, CORE, 120.0f, 40.0f, 28.0f);
    script_view_advance();
    balls_drawn();
    CHECK_INT(rects_drawn(), 2);
    outputs->stage_cleared();
    script_view_advance();
    balls_drawn();
    CHECK_INT(rects_drawn(), 0);
}

int main(void)
{
    test_a_call_runs_along_the_floor_and_climbs_to_the_phone();
    test_a_line_turns_once_on_its_way_to_the_edge();
    check_the_trail_of(LINE_RIGHT);
    check_the_trail_of(LINE_LEFT);
    check_the_trail_of(LINE_DOWN);
    check_the_trail_of(LINE_UP);
    test_the_glow_breathes_and_takes_the_ghost_s_color();
    test_the_ball_turns_into_a_ring_at_the_phone_and_goes();
    test_a_script_change_takes_the_lights_with_it();
    fake_files_reset();
    return test_finish("unit/telephone_lights");
}
