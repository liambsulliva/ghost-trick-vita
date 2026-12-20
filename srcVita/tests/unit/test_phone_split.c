#include "phone_split.h"
#include "test_support.h"

#define SLIDE_PX 236.25f
#define TENTHS 10.0f

static const struct phone_split_spawn from_the_left = { SLIDE_PX, 0.0f, 0, 0 };
static const struct phone_split_spawn from_the_right = { SLIDE_PX, 0.0f, 1, 0 };
static const struct phone_split_spawn keeps_the_picture = { SLIDE_PX, 0.0f, 0, 1 };

static int tenths(float value)
{
    return (int)(value * TENTHS + (value < 0.0f ? -0.5f : 0.5f));
}

static void test_the_panels_wait_for_the_belts_to_slide_in(void)
{
    struct phone_split_layout layout;

    phone_split_layout_at(31, PHONE_SPLIT_NOT_SIGNALLED, 0, &from_the_left, &layout);
    CHECK_INT(layout.panels_are_up, 0);
}

static void test_the_capture_slides_right_while_the_divider_reaches_the_middle(void)
{
    struct phone_split_layout layout;

    phone_split_layout_at(32, PHONE_SPLIT_NOT_SIGNALLED, 0, &from_the_left, &layout);
    CHECK_INT(layout.capture_is_shown, 1);
    CHECK_INT(tenths(layout.capture_x), 0);
    CHECK_INT(tenths(layout.center_x), -225);
    phone_split_layout_at(48, PHONE_SPLIT_NOT_SIGNALLED, 0, &from_the_left, &layout);
    CHECK_INT(tenths(layout.capture_x), 2363);
    CHECK_INT(tenths(layout.center_x), 4800);
    CHECK_INT(tenths(layout.side_column_width), 1200);
    phone_split_layout_at(90, PHONE_SPLIT_NOT_SIGNALLED, 0, &from_the_left, &layout);
    CHECK_INT(tenths(layout.center_x), 4800);
}

static void test_the_door_opens_from_the_signal_and_the_capture_goes(void)
{
    struct phone_split_layout layout;

    phone_split_layout_at(51, 51, 0, &from_the_left, &layout);
    CHECK_INT(layout.capture_is_shown, 0);
    CHECK_INT(tenths(layout.top_door_bottom), 2720);
    CHECK_INT(tenths(layout.bottom_door_top), 2720);
    phone_split_layout_at(59, 51, 0, &from_the_left, &layout);
    CHECK_INT(tenths(layout.top_door_bottom), 1370);
    CHECK_INT(tenths(layout.bottom_door_top), 4070);
    phone_split_layout_at(200, 51, 0, &from_the_left, &layout);
    CHECK_INT(tenths(layout.top_door_bottom), 20);
    CHECK_INT(tenths(layout.bottom_door_top), 5420);
}

static void test_belts_already_on_start_the_slide_sooner(void)
{
    struct phone_split_layout layout;

    phone_split_layout_at(15, PHONE_SPLIT_NOT_SIGNALLED, 1, &from_the_left, &layout);
    CHECK_INT(layout.panels_are_up, 1);
}

static void test_a_call_from_the_right_is_the_mirror_image(void)
{
    struct phone_split_layout layout;

    phone_split_layout_at(48, PHONE_SPLIT_NOT_SIGNALLED, 0, &from_the_left, &layout);
    CHECK_INT(tenths(layout.door_left), 0);
    CHECK_INT(tenths(layout.door_right), 4688);
    CHECK_INT(tenths(layout.picture_left), 4800);
    CHECK_INT(tenths(layout.picture_right), 9600);
    phone_split_layout_at(40, PHONE_SPLIT_NOT_SIGNALLED, 0, &from_the_right, &layout);
    CHECK_INT(tenths(layout.center_x), 7313);
    CHECK_INT(tenths(layout.strip_left), 7088);
    CHECK_INT(tenths(layout.door_left), 7425);
    CHECK_INT(tenths(layout.door_right), 9600);
    CHECK_INT(tenths(layout.picture_left), 0);
    CHECK_INT(tenths(layout.picture_right), 7313);
}

static void test_only_one_of_the_two_effects_keeps_the_old_room(void)
{
    struct phone_split_layout layout;

    phone_split_layout_at(300, 51, 0, &keeps_the_picture, &layout);
    CHECK_INT(layout.capture_is_shown, 1);
    CHECK_INT(tenths(layout.capture_x), 2363);
    phone_split_layout_at(300, 51, 0, &from_the_left, &layout);
    CHECK_INT(layout.capture_is_shown, 0);
    phone_split_layout_at(31, PHONE_SPLIT_NOT_SIGNALLED, 0, &keeps_the_picture, &layout);
    CHECK_INT(layout.capture_is_shown, 0);
}

static int planned_slide(float x, float y, int opens_from_the_right, int places_the_picture, struct phone_split_spawn *spawn)
{
    struct phone_split_request request;

    request.x = x;
    request.y = y;
    request.opens_from_the_right = opens_from_the_right;
    request.places_the_picture = places_the_picture;
    request.keeps_the_picture = 1;
    phone_split_plan(&request, 10.0f, 120.0f, spawn);
    CHECK_INT(spawn->opens_from_the_right, opens_from_the_right);
    CHECK_INT(spawn->keeps_the_picture, 1);
    return tenths(spawn->slide_px / 2.8125f);
}

static void test_the_picture_slides_as_far_as_native_moves_it(void)
{
    struct phone_split_spawn spawn;
    struct phone_split_layout layout;

    CHECK_INT(planned_slide(84.0f, 0.0f, 0, 0, &spawn), 840);
    CHECK_INT(planned_slide(84.0f, 0.0f, 1, 0, &spawn), 840);
    CHECK_INT(planned_slide(0.0f, 64.0f, 0, 0, &spawn), 740);
    CHECK_INT(planned_slide(0.0f, 64.0f, 1, 0, &spawn), -540);
    CHECK_INT(tenths(spawn.drop_px), 0);
    CHECK_INT(planned_slide(48.0f, -16.0f, 1, 1, &spawn), -380);
    CHECK_INT(planned_slide(48.0f, -16.0f, 0, 1, &spawn), 900);
    CHECK_INT(tenths(spawn.drop_px), 450);
    phone_split_layout_at(40, PHONE_SPLIT_NOT_SIGNALLED, 0, &spawn, &layout);
    CHECK_INT(tenths(layout.capture_y), 225);
}

static void test_the_picture_slides_further_when_the_rooms_edge_held_the_view_back(void)
{
    struct phone_split_request request = { 0.0f, 64.0f, 0, 0, 1 };
    struct phone_split_spawn spawn;

    phone_split_plan(&request, 10.0f, 30.0f, &spawn);
    CHECK_INT(tenths(spawn.slide_px), 2981);
}

int main(void)
{
    test_a_call_from_the_right_is_the_mirror_image();
    test_only_one_of_the_two_effects_keeps_the_old_room();
    test_the_picture_slides_as_far_as_native_moves_it();
    test_the_picture_slides_further_when_the_rooms_edge_held_the_view_back();
    test_the_panels_wait_for_the_belts_to_slide_in();
    test_the_capture_slides_right_while_the_divider_reaches_the_middle();
    test_the_door_opens_from_the_signal_and_the_capture_goes();
    test_belts_already_on_start_the_slide_sooner();
    return test_finish("unit/phone_split");
}
