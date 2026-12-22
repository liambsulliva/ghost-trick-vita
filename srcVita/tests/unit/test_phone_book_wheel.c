#include "phone_book_wheel.h"
#include "test_support.h"

static void test_the_parts_come_in_and_leave_at_their_own_speeds(void)
{
    CHECK(phone_wheel_rows_away(PHONE_WHEEL_NOT_YET, 0, 18) == 250.0f);
    CHECK(phone_wheel_rows_away(0, 0, 18) == 250.0f);
    CHECK(phone_wheel_rows_away(10, 0, 18) == 170.0f);
    CHECK(phone_wheel_rows_away(32, 0, 18) == 0.0f);
    CHECK(phone_wheel_rows_away(PHONE_WHEEL_SETTLED, 5, 12) == 60.0f);
    CHECK(phone_wheel_rows_away(PHONE_WHEEL_SETTLED, 90, 18) == 250.0f);
    CHECK(phone_wheel_dial_away(10, 0, 18) == 130.0f);
    CHECK(phone_wheel_dial_away(21, 0, 18) == 0.0f);
    CHECK(phone_wheel_frame_away(0, 0) == -384.0f);
    CHECK(phone_wheel_frame_away(10, 0) == -264.0f);
    CHECK(phone_wheel_frame_away(32, 0) == 0.0f);
    CHECK(phone_wheel_frame_away(PHONE_WHEEL_SETTLED, 10) == -180.0f);
}

static void test_the_bar_and_the_arrows_wait_before_they_slide(void)
{
    CHECK(phone_wheel_bar_away(PHONE_WHEEL_NOT_YET, 0) == 40.0f);
    CHECK(phone_wheel_bar_away(5, 0) == 40.0f);
    CHECK(phone_wheel_bar_away(6, 0) == 37.0f);
    CHECK(phone_wheel_bar_away(19, 0) == 0.0f);
    CHECK(phone_wheel_bar_away(PHONE_WHEEL_SETTLED, 2) == 6.0f);
    CHECK(phone_wheel_arrows_away(PHONE_WHEEL_NOT_YET, 0) == -40.0f);
    CHECK(phone_wheel_arrows_away(7, 0) == -34.0f);
    CHECK(phone_wheel_arrows_away(PHONE_WHEEL_SETTLED, 14) == -40.0f);
}

static void test_a_turn_moves_each_row_from_its_old_place(void)
{
    float x;
    float y;

    CHECK(phone_wheel_row_spot(0, 1, PHONE_WHEEL_SETTLED, &x, &y) == 1.0f && x == 0.0f && y == 0.0f);
    CHECK(phone_wheel_row_spot(-2, 0, PHONE_WHEEL_SETTLED, &x, &y) == 1.0f && x == 20.0f && y == -60.0f);
    CHECK(phone_wheel_row_spot(3, 0, PHONE_WHEEL_SETTLED, &x, &y) == 0.0f);
    CHECK(phone_wheel_row_spot(0, 1, 0, &x, &y) == 1.0f && x == 8.0f && y == 32.0f);
    CHECK(phone_wheel_row_spot(0, 1, 2, &x, &y) == 1.0f && x == 4.0f && y == 24.0f);
    CHECK(phone_wheel_row_spot(0, 1, 4, &x, &y) == 1.0f && x == 1.0f && y == 16.0f);
    CHECK(phone_wheel_row_spot(0, 1, 8, &x, &y) == 1.0f && x == 0.0f && y == 0.0f);
    CHECK(phone_wheel_row_spot(-1, 1, 1, &x, &y) == 1.0f && x == 2.0f && y == -4.0f);
    CHECK(phone_wheel_row_spot(2, 1, 4, &x, &y) == 0.5f);
    CHECK(phone_wheel_row_spot(-3, 1, 2, &x, &y) == 0.75f);
    CHECK(!phone_wheel_scroll_is_over(15));
    CHECK(phone_wheel_scroll_is_over(16));
}

static void test_the_dial_turns_one_hole_a_step(void)
{
    CHECK(phone_wheel_dial_degrees(0, 0, PHONE_WHEEL_SETTLED) == 0.0f);
    CHECK(phone_wheel_dial_degrees(1, 1, 0) == 0.0f);
    CHECK(phone_wheel_dial_degrees(1, 1, 2) == 7.03125f);
    CHECK(phone_wheel_dial_degrees(1, 1, 10) == 30.0f);
    CHECK(phone_wheel_dial_degrees(-2, -1, 0) == -30.0f);
    CHECK(phone_wheel_dial_degrees(-2, -1, 10) == -60.0f);
}

static void test_a_plate_flips_in_after_its_wait(void)
{
    CHECK(phone_wheel_flip_height(-12, 0) == 0.0f);
    CHECK(phone_wheel_flip_height(23, 0) == 0.0f);
    CHECK(phone_wheel_flip_height(24, 0) == 0.2f);
    CHECK(phone_wheel_flip_height(40, 0) == 1.0f);
    CHECK(phone_wheel_flip_height(PHONE_WHEEL_SETTLED, 0) == 1.0f);
    CHECK(phone_wheel_flip_height(-12, 1) == 1.0f);
    CHECK(phone_wheel_flip_height(30, 1) == 0.5f);
    CHECK(phone_wheel_flip_height(40, 1) == 0.0f);
    CHECK(phone_wheel_flip_height(50, 1) == 0.5f);
    CHECK(phone_wheel_flip_height(60, 1) == 1.0f);
    CHECK(!phone_wheel_rename_is_past_the_swap(39));
    CHECK(phone_wheel_rename_is_past_the_swap(40));
}

int main(void)
{
    test_the_parts_come_in_and_leave_at_their_own_speeds();
    test_the_bar_and_the_arrows_wait_before_they_slide();
    test_a_turn_moves_each_row_from_its_old_place();
    test_the_dial_turns_one_hole_a_step();
    test_a_plate_flips_in_after_its_wait();
    return test_finish("unit/phone_book_wheel");
}
