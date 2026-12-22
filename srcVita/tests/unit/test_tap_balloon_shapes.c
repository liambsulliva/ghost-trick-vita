#include "tap_balloon_shapes.h"
#include "test_support.h"

#define MARKS 1
#define DOTS 0
#define OPENING 0
#define CLOSING 1

static int row_at(int is_marks, int is_closing, int ticks)
{
    struct tap_balloon_picture picture;

    return tap_balloon_native_picture(is_marks, is_closing, ticks, &picture) ? picture.row : -1;
}

static void test_the_right_balloon_follows_native_s_records(void)
{
    struct tap_balloon_picture picture;

    CHECK_INT(row_at(MARKS, OPENING, 0), 0x00);
    CHECK_INT(row_at(MARKS, OPENING, 4), 0x00);
    CHECK_INT(row_at(MARKS, OPENING, 5), 0x20);
    CHECK_INT(row_at(MARKS, OPENING, 10), 0x40);
    CHECK_INT(row_at(MARKS, OPENING, 15), 0x60);
    CHECK_INT(row_at(MARKS, OPENING, 20), 0x88);
    CHECK_INT(row_at(MARKS, OPENING, 28), 0x88);
    CHECK_INT(row_at(MARKS, OPENING, 29), 0x60);
    CHECK_INT(row_at(MARKS, OPENING, 38), 0x88);
    CHECK_INT(row_at(MARKS, CLOSING, 0), 0xb0);
    CHECK_INT(row_at(MARKS, CLOSING, 7), 0xd0);
    CHECK_INT(row_at(MARKS, CLOSING, 20), 0xf0);
    CHECK_INT(row_at(MARKS, CLOSING, 21), -1);
    CHECK(tap_balloon_native_picture(MARKS, OPENING, 20, &picture));
    CHECK_INT(picture.rows, 0x28);
    CHECK_INT(tap_balloon_native_picture_in_flight(0).row, 0x110);
    CHECK_INT(tap_balloon_native_picture_in_flight(5).row, 0x130);
    CHECK_INT(tap_balloon_native_picture_in_flight(10).row, 0x110);
}

static void test_the_left_balloon_follows_native_s_records(void)
{
    CHECK_INT(row_at(DOTS, OPENING, 0), 0x40);
    CHECK_INT(row_at(DOTS, OPENING, 7), 0x80);
    CHECK_INT(row_at(DOTS, OPENING, 14), 0xc0);
    CHECK_INT(row_at(DOTS, OPENING, 32), 0xc0);
    CHECK_INT(row_at(DOTS, OPENING, 33), 0x100);
    CHECK_INT(row_at(DOTS, OPENING, 40), 0x140);
    CHECK_INT(row_at(DOTS, OPENING, 47), 0xc0);
    CHECK_INT(row_at(DOTS, CLOSING, 0), 0x40);
    CHECK_INT(row_at(DOTS, CLOSING, 14), 0x00);
    CHECK_INT(row_at(DOTS, CLOSING, 21), -1);
}

static void test_the_flight_grows_native_s_way_and_lands_on_tick_50(void)
{
    CHECK_INT((int)(tap_balloon_native_scale_in_flight(1) * 4096.0f + 0.5f), 0x4cd);
    CHECK_INT((int)(tap_balloon_native_scale_in_flight(2) * 4096.0f + 0.5f), 0x4f6);
    CHECK_INT((int)(tap_balloon_native_scale_in_flight(3) * 4096.0f + 0.5f), 0x51f);
    CHECK(tap_balloon_native_scale_in_flight(50) >= 0.69f && tap_balloon_native_scale_in_flight(50) <= 0.91f);
    CHECK(tap_balloon_share_of_the_flight(49) < 1.0f);
    CHECK(tap_balloon_share_of_the_flight(50) >= 1.0f);
    CHECK(tap_balloon_share_of_the_flight(25) > 0.49f && tap_balloon_share_of_the_flight(25) < 0.51f);
}

static void test_the_remastered_shapes_open_rest_and_close(void)
{
    struct tap_balloon_shape first;
    struct tap_balloon_shape still;
    struct tap_balloon_shape swollen;
    struct tap_balloon_shape shape;
    float width_scale;
    float height_scale;

    first = tap_balloon_marks_shape(0);
    still = tap_balloon_marks_shape(10);
    swollen = tap_balloon_marks_shape(26);
    CHECK(!first.ink_is_crosses);
    CHECK(still.ink_is_crosses && first.width < still.width);
    CHECK(!tap_balloon_marks_have_opened(9) && tap_balloon_marks_have_opened(10));
    CHECK(swollen.width > still.width && swollen.height < still.height);
    CHECK(tap_balloon_marks_shape(42).width == still.width);
    CHECK(tap_balloon_marks_closing_shape(9, &shape));
    CHECK(!tap_balloon_marks_closing_shape(10, &shape));
    tap_balloon_dots_scale(20, &width_scale, &height_scale);
    CHECK(width_scale == 1.0f && height_scale == 1.0f);
    tap_balloon_dots_scale(52, &width_scale, &height_scale);
    CHECK(width_scale > 1.04f && height_scale < 0.93f);
    CHECK(tap_balloon_dots_closing_scale(9, &width_scale, &height_scale));
    CHECK(!tap_balloon_dots_closing_scale(10, &width_scale, &height_scale));
}

int main(void)
{
    test_the_right_balloon_follows_native_s_records();
    test_the_left_balloon_follows_native_s_records();
    test_the_flight_grows_native_s_way_and_lands_on_tick_50();
    test_the_remastered_shapes_open_rest_and_close();
    return test_finish("unit/tap_balloon_shapes");
}
