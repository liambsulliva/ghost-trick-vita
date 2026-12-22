#include <string.h>
#include "class_effects.h"
#include "dark_cover.h"
#include "fake_platform.h"
#include "fake_reader.h"
#include "fake_renderer.h"
#include "fake_texture_files.h"
#include "scene_effects.h"
#include "scene_stage.h"
#include "scene_view.h"
#include "script_tables.h"
#include "script_view.h"
#include "test_support.h"
#include "texture_cache.h"

#define BLACK_DARKNESS 151
#define DARK_HALF 229
#define CHANDELIER_DARKNESS 193
#define LAMP_IN_THE_DARK 192
#define LAMP_RADIUS 64.0f
#define TICKS_TO_LIGHT_UP 70
#define CHANDELIER_IS_LIT 1
#define NIGHT_GOGGLES 57
#define DOOR_LIGHT 64
#define LANTERN 227
#define DOOR_LIGHT_OPENS_FOR_TICKS 45
#define OFF_THE_MIDDLE 60.0f
#define SOUL_GLOW "soul_glow"
#define MIDDLE_X 128.0f
#define MIDDLE_Y 96.0f
#define RADIUS 20.0f
#define FULL_ALPHA 255
#define CIRCLE_TEXTURE_WIDTH 256
#define GOGGLES_MARK_WIDTH 20.0f

static struct script_tables tables;

static void set_up_a_dark_room(void)
{
    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_files_add_rgba_texture("assets/textures/" SOUL_GLOW ".gtex", 8, 8);
    texture_cache_init("assets/textures", TEXTURE_CACHE_DEFAULT_BUDGET_BYTES);
    texture_cache_load_now(SOUL_GLOW);
    scene_stage_reset();
    scene_stage_set_camera(0.0f, 0.0f);
    scene_view_start();
    script_tables_clear(&tables);
    script_view_start(&tables);
    script_view_class_effect_spawned(class_effects_find(BLACK_DARKNESS), "dark", 0.0f, 0.0f);
}

static void add_a_circle(const char *name, float x, float radius)
{
    scene_effects_create_iris(scene_stage_effects(), name, x, MIDDLE_Y, radius, 1.0f, 0);
}

static int darkness_at(float world_x, float world_y)
{
    float x;
    float y;

    scene_view_world_to_screen(scene_stage_view(), world_x, world_y, &x, &y);
    return fake_renderer_newest_texture_alpha((int)(x * DARK_COVER_WIDTH / RENDERER_WIDTH), (int)(y * DARK_COVER_HEIGHT / RENDERER_HEIGHT));
}

static void turn_the_light_on(int id, float x, float y)
{
    int tick;

    script_view_class_effect_spawned(class_effects_find(id), "light", x, y);
    for (tick = 0; tick < DOOR_LIGHT_OPENS_FOR_TICKS; tick++) {
        script_view_advance();
    }
}

static void draw_the_room(void)
{
    fake_renderer_clear_draws();
    script_view_draw_on_world();
}

static int last_draw_of(int texture_width, float drawn_width)
{
    int found;
    int index;

    found = -1;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        const struct fake_draw *draw;

        draw = fake_renderer_draw(index);
        if (!draw->is_filled_rect && !draw->is_rect_batch && (texture_width == 0 || fake_renderer_texture_width(draw->texture) == texture_width) && (drawn_width == 0.0f || draw->screen_area.width == drawn_width)) {
            found = index;
        }
    }
    return found;
}

static void test_every_circle_opens_the_darkness(void)
{
    set_up_a_dark_room();
    draw_the_room();
    CHECK_INT(darkness_at(MIDDLE_X, MIDDLE_Y), FULL_ALPHA);
    add_a_circle("first", MIDDLE_X, RADIUS);
    add_a_circle("second", MIDDLE_X + RADIUS * 4.0f, RADIUS);
    add_a_circle("closed", MIDDLE_X - RADIUS * 4.0f, 0.0f);
    draw_the_room();
    CHECK_INT(darkness_at(MIDDLE_X, MIDDLE_Y), 0);
    CHECK_INT(darkness_at(MIDDLE_X + RADIUS * 4.0f, MIDDLE_Y), 0);
    CHECK_INT(darkness_at(MIDDLE_X + RADIUS * 2.0f, MIDDLE_Y), FULL_ALPHA);
    CHECK_INT(darkness_at(MIDDLE_X - RADIUS * 4.0f, MIDDLE_Y), FULL_ALPHA);
    CHECK_INT(darkness_at(MIDDLE_X, MIDDLE_Y + RADIUS * 1.2f), FULL_ALPHA);
}

static void test_the_goggles_show_over_the_circle_s_black(void)
{
    int circle;
    int goggles;

    set_up_a_dark_room();
    add_a_circle("first", MIDDLE_X, RADIUS);
    script_view_class_effect_spawned(class_effects_find(NIGHT_GOGGLES), "goggles", MIDDLE_X, MIDDLE_Y);
    draw_the_room();
    circle = last_draw_of(CIRCLE_TEXTURE_WIDTH, 0.0f);
    goggles = last_draw_of(0, GOGGLES_MARK_WIDTH);
    CHECK(circle >= 0);
    CHECK(goggles > circle);
}

static void test_the_ghost_view_s_circles_go_over_its_marks(void)
{
    set_up_a_dark_room();
    scene_effects_create_iris(scene_stage_effects(), "kept", MIDDLE_X, MIDDLE_Y, RADIUS, 1.0f, 1);
    scene_stage_effects()->ghost_view_is_up = 1;
    draw_the_room();
    CHECK_INT(last_draw_of(CIRCLE_TEXTURE_WIDTH, 0.0f), -1);
    fake_renderer_clear_draws();
    scene_view_draw_covers(scene_stage_view());
    CHECK(last_draw_of(CIRCLE_TEXTURE_WIDTH, 0.0f) >= 0);
    scene_stage_effects()->ghost_view_is_up = 0;
    fake_renderer_clear_draws();
    scene_view_draw_covers(scene_stage_view());
    CHECK_INT(last_draw_of(CIRCLE_TEXTURE_WIDTH, 0.0f), -1);
}

static void test_a_light_opens_the_darkness_where_it_stands(void)
{
    static const float cameras[] = { 0.0f, 90.0f };
    int index;

    for (index = 0; index < 2; index++) {
        float x;

        x = cameras[index] + OFF_THE_MIDDLE;
        set_up_a_dark_room();
        scene_stage_set_camera(cameras[index], 0.0f);
        turn_the_light_on(LANTERN, x, OFF_THE_MIDDLE);
        draw_the_room();
        CHECK(darkness_at(x, OFF_THE_MIDDLE) < FULL_ALPHA);
        CHECK_INT(darkness_at(x + MIDDLE_X, OFF_THE_MIDDLE + MIDDLE_Y), FULL_ALPHA);
    }
}

static void test_a_door_s_light_falls_to_its_left(void)
{
    set_up_a_dark_room();
    turn_the_light_on(DOOR_LIGHT, MIDDLE_X, MIDDLE_Y);
    draw_the_room();
    CHECK(darkness_at(MIDDLE_X - 6.0f, MIDDLE_Y - 2.0f) < FULL_ALPHA);
    CHECK_INT(darkness_at(MIDDLE_X + 6.0f, MIDDLE_Y - 2.0f), FULL_ALPHA);
}

//* the minister's call spawns the dark half at x 128 while its objects stand 70 pixels left of the room
static void test_the_dark_half_stays_on_the_screen(void)
{
    static const float origins[] = { 0.0f, -70.0f };
    static const float cameras[] = { 0.0f, 30.0f };
    int index;

    for (index = 0; index < 2; index++) {
        float left;

        set_up_a_dark_room();
        script_view_effect_deleted("dark");
        scene_stage_set_object_origin(origins[index], 0.0f);
        scene_stage_set_camera(cameras[index], 0.0f);
        left = cameras[index] - origins[index];
        script_view_class_effect_spawned(class_effects_find(DARK_HALF), "half", MIDDLE_X, 0.0f);
        draw_the_room();
        CHECK_INT(darkness_at(left + 4.0f, MIDDLE_Y), 0);
        CHECK_INT(darkness_at(left + MIDDLE_X - 4.0f, MIDDLE_Y), 0);
        CHECK_INT(darkness_at(left + MIDDLE_X + 4.0f, MIDDLE_Y), FULL_ALPHA);
        CHECK_INT(fake_renderer_newest_texture_alpha(DARK_COVER_WIDTH - 1, 10), FULL_ALPHA);
        script_view_effect_deleted("half");
        script_view_class_effect_spawned(class_effects_find(DARK_HALF), "half", 0.0f, 0.0f);
        draw_the_room();
        CHECK_INT(fake_renderer_newest_texture_alpha(0, 10), FULL_ALPHA);
        CHECK_INT(darkness_at(left + MIDDLE_X - 4.0f, MIDDLE_Y), FULL_ALPHA);
        CHECK_INT(darkness_at(left + MIDDLE_X + 4.0f, MIDDLE_Y), 0);
    }
}

//* the glow's edge has to be as dark as the room around it, before and after the chandelier is lit
static void test_the_lamp_dims_with_the_room(void)
{
    int room;
    int tick;

    set_up_a_dark_room();
    script_view_effect_deleted("dark");
    script_view_class_effect_spawned(class_effects_find(CHANDELIER_DARKNESS), "room", 0.0f, 0.0f);
    script_view_class_effect_spawned(class_effects_find(LAMP_IN_THE_DARK), "lamp", MIDDLE_X, MIDDLE_Y);
    draw_the_room();
    room = darkness_at(4.0f, 4.0f);
    CHECK(room > 0);
    script_view_effect_status_set("room", CHANDELIER_IS_LIT);
    for (tick = 0; tick < TICKS_TO_LIGHT_UP; tick++) {
        float x;

        script_view_advance();
        draw_the_room();
        for (x = MIDDLE_X; x < MIDDLE_X + LAMP_RADIUS; x += 1.0f) {
            CHECK(darkness_at(x, MIDDLE_Y) <= darkness_at(4.0f, 4.0f));
        }
    }
    CHECK(darkness_at(4.0f, 4.0f) < room);
}

int main(void)
{
    test_the_lamp_dims_with_the_room();
    test_the_dark_half_stays_on_the_screen();
    test_a_light_opens_the_darkness_where_it_stands();
    test_a_door_s_light_falls_to_its_left();
    test_every_circle_opens_the_darkness();
    test_the_goggles_show_over_the_circle_s_black();
    test_the_ghost_view_s_circles_go_over_its_marks();
    return test_finish("unit/circles_open_the_darkness");
}
