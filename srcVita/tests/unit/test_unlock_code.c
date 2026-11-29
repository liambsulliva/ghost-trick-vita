#include "input.h"
#include "test_support.h"
#include "unlock_code.h"

static const unsigned int directions[] = { INPUT_UP, INPUT_UP, INPUT_DOWN, INPUT_DOWN, INPUT_LEFT, INPUT_RIGHT, INPUT_LEFT, INPUT_RIGHT };

static void press_directions(void)
{
    unsigned int index;

    for (index = 0; index < sizeof(directions) / sizeof(directions[0]); index++) {
        CHECK_INT(unlock_code_take(directions[index]), UNLOCK_CODE_PASSES);
    }
}

static void test_the_code_opens_once_and_holds_back_its_last_two_presses(void)
{
    unlock_code_forget();
    CHECK(!unlock_code_is_entered());
    press_directions();
    CHECK_INT(unlock_code_take(INPUT_CIRCLE), UNLOCK_CODE_HOLDS);
    CHECK(!unlock_code_is_entered());
    CHECK_INT(unlock_code_take(INPUT_CROSS), UNLOCK_CODE_ENTERED);
    CHECK(unlock_code_is_entered());
    press_directions();
    CHECK_INT(unlock_code_take(INPUT_CIRCLE), UNLOCK_CODE_PASSES);
    CHECK_INT(unlock_code_take(INPUT_CROSS), UNLOCK_CODE_PASSES);
    CHECK(unlock_code_is_entered());
}

static void test_frames_without_a_press_do_not_break_the_code(void)
{
    unlock_code_forget();
    CHECK_INT(unlock_code_take(INPUT_UP), UNLOCK_CODE_PASSES);
    CHECK_INT(unlock_code_take(0), UNLOCK_CODE_PASSES);
    CHECK_INT(unlock_code_take(INPUT_UP), UNLOCK_CODE_PASSES);
    CHECK_INT(unlock_code_take(INPUT_DOWN), UNLOCK_CODE_PASSES);
    CHECK_INT(unlock_code_take(INPUT_DOWN), UNLOCK_CODE_PASSES);
    CHECK_INT(unlock_code_take(INPUT_LEFT), UNLOCK_CODE_PASSES);
    CHECK_INT(unlock_code_take(INPUT_RIGHT), UNLOCK_CODE_PASSES);
    CHECK_INT(unlock_code_take(INPUT_LEFT), UNLOCK_CODE_PASSES);
    CHECK_INT(unlock_code_take(INPUT_RIGHT), UNLOCK_CODE_PASSES);
    CHECK_INT(unlock_code_take(INPUT_CIRCLE), UNLOCK_CODE_HOLDS);
    CHECK_INT(unlock_code_take(INPUT_CROSS), UNLOCK_CODE_ENTERED);
}

static void test_a_wrong_press_starts_over_but_keeps_a_matching_tail(void)
{
    unlock_code_forget();
    CHECK_INT(unlock_code_take(INPUT_UP), UNLOCK_CODE_PASSES);
    CHECK_INT(unlock_code_take(INPUT_UP), UNLOCK_CODE_PASSES);
    CHECK_INT(unlock_code_take(INPUT_UP), UNLOCK_CODE_PASSES);
    CHECK_INT(unlock_code_take(INPUT_DOWN), UNLOCK_CODE_PASSES);
    CHECK_INT(unlock_code_take(INPUT_DOWN), UNLOCK_CODE_PASSES);
    CHECK_INT(unlock_code_take(INPUT_LEFT), UNLOCK_CODE_PASSES);
    CHECK_INT(unlock_code_take(INPUT_RIGHT), UNLOCK_CODE_PASSES);
    CHECK_INT(unlock_code_take(INPUT_LEFT), UNLOCK_CODE_PASSES);
    CHECK_INT(unlock_code_take(INPUT_RIGHT), UNLOCK_CODE_PASSES);
    CHECK_INT(unlock_code_take(INPUT_CROSS), UNLOCK_CODE_PASSES);
    CHECK(!unlock_code_is_entered());
    press_directions();
    CHECK_INT(unlock_code_take(INPUT_CIRCLE), UNLOCK_CODE_HOLDS);
    CHECK_INT(unlock_code_take(INPUT_CIRCLE), UNLOCK_CODE_PASSES);
    CHECK_INT(unlock_code_take(INPUT_CROSS), UNLOCK_CODE_PASSES);
    CHECK(!unlock_code_is_entered());
}

static void test_two_buttons_in_one_frame_are_not_a_step(void)
{
    unlock_code_forget();
    press_directions();
    CHECK_INT(unlock_code_take(INPUT_CIRCLE | INPUT_CROSS), UNLOCK_CODE_PASSES);
    CHECK(!unlock_code_is_entered());
}

int main(void)
{
    test_the_code_opens_once_and_holds_back_its_last_two_presses();
    test_frames_without_a_press_do_not_break_the_code();
    test_a_wrong_press_starts_over_but_keeps_a_matching_tail();
    test_two_buttons_in_one_frame_are_not_a_step();
    unlock_code_forget();
    return test_finish("unit/unlock_code");
}
