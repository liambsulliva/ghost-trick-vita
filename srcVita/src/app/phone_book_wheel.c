#include "phone_book_wheel.h"

#define ROWS_ENTER_SPEED 8.0f
#define DIAL_ENTER_SPEED 12.0f
#define FRAME_START_AWAY -384.0f
#define FRAME_SPEED 12.0f
#define FRAME_LEAVE_SPEED 18.0f
#define BAR_START_AWAY 40.0f
#define ARROWS_START_AWAY -40.0f
#define SLIDE_WAIT_TICKS 5
#define SLIDE_SPEED 3.0f
#define SLOTS 5
#define ROW_FADE_TICKS 8
#define DIAL_STEP_DEGREES 30.0f
#define DIAL_TURN_DEGREES 7.03125f
#define DIAL_TICKS_EACH_TURN 2
//* native func_02038220 takes 10 ticks a step, and func_0203833c lights the row 6 ticks later
#define SCROLL_TICKS 16
#define FLIP_WAIT_TICKS 20
#define FLIP_STEPS 10
#define FLIP_TICKS_EACH_STEP 2
#define FLIP_FIRST_STEP_SHOWN 2

//* native func_02039414
static const float slot_x[SLOTS] = { 0.0f, 8.0f, 20.0f, 36.0f, 80.0f };
static const float slot_y[SLOTS] = { 0.0f, 32.0f, 60.0f, 88.0f, 116.0f };

static float least(float first, float second)
{
    return first < second ? first : second;
}

//* native func_02039074 moves the rows
static float away_at(float start_away, float enter_speed, int enter_age, int leave_age, float leave_speed)
{
    float sign;
    float left;

    if (enter_age < 0) {
        return start_away;
    }
    sign = start_away < 0.0f ? -1.0f : 1.0f;
    if (leave_age > 0) {
        return sign * least((float)leave_age * leave_speed, start_away * sign);
    }
    left = start_away * sign - (float)enter_age * enter_speed;
    return left > 0.0f ? sign * left : 0.0f;
}

float phone_wheel_rows_away(int enter_age, int leave_age, int leave_speed)
{
    return away_at(PHONE_WHEEL_ROWS_START_AWAY, ROWS_ENTER_SPEED, enter_age, leave_age, (float)leave_speed);
}

float phone_wheel_dial_away(int enter_age, int leave_age, int leave_speed)
{
    return away_at(PHONE_WHEEL_ROWS_START_AWAY, DIAL_ENTER_SPEED, enter_age, leave_age, (float)leave_speed);
}

float phone_wheel_frame_away(int enter_age, int leave_age)
{
    return away_at(FRAME_START_AWAY, FRAME_SPEED, enter_age, leave_age, FRAME_LEAVE_SPEED);
}

static float slide_at(float start_away, int enter_age, int leave_age)
{
    return away_at(start_away, SLIDE_SPEED, enter_age - SLIDE_WAIT_TICKS, leave_age, SLIDE_SPEED);
}

float phone_wheel_bar_away(int enter_age, int leave_age)
{
    return slide_at(BAR_START_AWAY, enter_age, leave_age);
}

float phone_wheel_arrows_away(int enter_age, int leave_age)
{
    return slide_at(ARROWS_START_AWAY, enter_age, leave_age);
}

static float slot_of(const float *slots, int offset)
{
    int reach;

    reach = offset < 0 ? -offset : offset;
    return slots[reach < SLOTS ? reach : SLOTS - 1];
}

//* native func_020397a0 takes the full stride until less than 3 pixels are left, then one pixel a tick
static float approach(float from, float to, float stride, int age)
{
    float gap;
    float sign;
    int tick;

    gap = to - from;
    sign = gap < 0.0f ? -1.0f : 1.0f;
    gap = gap * sign;
    for (tick = 0; tick < age && gap > 0.0f; tick++) {
        gap = gap - (gap < 3.0f ? 1.0f : stride);
    }
    return to - (gap > 0.0f ? gap : 0.0f) * sign;
}

float phone_wheel_row_spot(int offset, int steps, int age, float *x, float *y)
{
    float shown;
    int from;
    int reach;
    int reach_before;

    from = age >= SCROLL_TICKS ? offset : offset + steps;
    *x = approach(slot_of(slot_x, from), slot_of(slot_x, offset), 2.0f, age);
    *y = approach(slot_of(slot_y, from) * (from < 0 ? -1.0f : 1.0f), slot_of(slot_y, offset) * (offset < 0 ? -1.0f : 1.0f), 4.0f, age);
    reach = offset < 0 ? -offset : offset;
    reach_before = from < 0 ? -from : from;
    shown = least((float)age / ROW_FADE_TICKS, 1.0f);
    if (reach > PHONE_WHEEL_REACH) {
        return reach_before > PHONE_WHEEL_REACH ? 0.0f : 1.0f - shown;
    }
    return reach_before > PHONE_WHEEL_REACH ? shown : 1.0f;
}

float phone_wheel_dial_degrees(int steps, int last_step, int age)
{
    float turned;

    turned = least((float)(age / DIAL_TICKS_EACH_TURN) * DIAL_TURN_DEGREES, DIAL_STEP_DEGREES);
    return (float)steps * DIAL_STEP_DEGREES - (float)last_step * (DIAL_STEP_DEGREES - turned);
}

int phone_wheel_scroll_is_over(int age)
{
    return age >= SCROLL_TICKS;
}

float phone_wheel_flip_height(int age, int is_rename)
{
    int step;

    if (is_rename && age < FLIP_WAIT_TICKS) {
        return 1.0f;
    }
    step = age < FLIP_WAIT_TICKS ? 0 : (age - FLIP_WAIT_TICKS) / FLIP_TICKS_EACH_STEP;
    if (is_rename) {
        if (step < FLIP_STEPS) {
            return 1.0f - (float)step / FLIP_STEPS;
        }
        step = step - FLIP_STEPS;
    }
    if (step < FLIP_FIRST_STEP_SHOWN && !is_rename) {
        return 0.0f;
    }
    return least((float)step / FLIP_STEPS, 1.0f);
}

//* native func_020399c8 swaps the name when the old one has shrunk away
int phone_wheel_rename_is_past_the_swap(int age)
{
    return age >= FLIP_WAIT_TICKS + FLIP_STEPS * FLIP_TICKS_EACH_STEP;
}
