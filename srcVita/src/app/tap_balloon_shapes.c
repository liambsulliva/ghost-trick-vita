#include "tap_balloon_shapes.h"

#define COUNT_OF(table) ((int)(sizeof(table) / sizeof((table)[0])))
#define NEXT_ONE -1
#define THE_END -2
#define FIRST_MARKS_CLOSING_RECORD 6
#define FIRST_MARKS_FLYING_RECORD 9
#define FIRST_DOTS_CLOSING_RECORD 5
#define FLIGHT_STEP 0x52
#define FLIGHT_LENGTH 0x1000
#define SCALE_AT_TAKE_OFF 0x4cd
#define SCALE_OVERSHOOT 0x333
#define SCALE_STEP 0x29
#define SCALE_TARGET_STEP 0x52
#define SCALE_TARGET_MOST 0xb33
#define PC_PIXELS(value) ((value) * 0.75f)
#define CROSS_WIDTH PC_PIXELS(33.3f)
#define CROSS_HEIGHT PC_PIXELS(30.0f)
#define CROSS_GAP PC_PIXELS(48.0f)
#define MARKS_WIDTH PC_PIXELS(182.0f)
#define MARKS_HEIGHT PC_PIXELS(98.0f)
#define MARKS_SWELL_TICKS 32
#define MARKS_SWELL_WIDTH 0.1f
#define MARKS_SWELL_HEIGHT -0.06f
#define CROSS_SWELL_WIDTH 0.03f
#define CROSS_SWELL_HEIGHT -0.1f
#define DOTS_KEY_COUNT 5
#define DOTS_OPENED_AT 20
#define DOTS_WOBBLE_TICKS 40
#define DOTS_WOBBLE_KEY_COUNT 5

struct record {
    int next;
    int ticks;
    int row;
    int rows;
};

//* native's table at 0x0209b594, and a record shows one tick longer than its count
static const struct record marks_records[] = {
    { NEXT_ONE, 4, 0x00, 0x20 }, { NEXT_ONE, 4, 0x20, 0x20 }, { NEXT_ONE, 4, 0x40, 0x20 }, { 5, 4, 0x60, 0x28 }, { NEXT_ONE, 8, 0x60, 0x28 }, { 4, 8, 0x88, 0x28 },
    { NEXT_ONE, 6, 0xb0, 0x20 }, { NEXT_ONE, 6, 0xd0, 0x20 }, { THE_END, 6, 0xf0, 0x20 }, { NEXT_ONE, 4, 0x110, 0x20 }, { 9, 4, 0x130, 0x20 }
};

//* native's table at 0x0209b534
static const struct record dots_records[] = {
    { NEXT_ONE, 6, 0x40, 0x40 }, { NEXT_ONE, 6, 0x80, 0x40 }, { NEXT_ONE, 18, 0xc0, 0x40 }, { NEXT_ONE, 6, 0x100, 0x40 }, { 2, 6, 0x140, 0x40 },
    { NEXT_ONE, 6, 0x40, 0x40 }, { NEXT_ONE, 6, 0x80, 0x40 }, { THE_END, 6, 0x00, 0x40 }
};

//* measured on the PC video from 3914.5 s, one row a frame
static const struct tap_balloon_shape marks_opening[] = {
    { PC_PIXELS(88.0f), PC_PIXELS(63.0f), 0, PC_PIXELS(3.6f), PC_PIXELS(7.0f), PC_PIXELS(18.7f) },
    { PC_PIXELS(109.0f), PC_PIXELS(60.0f), 0, PC_PIXELS(5.6f), PC_PIXELS(5.0f), PC_PIXELS(23.7f) },
    { PC_PIXELS(130.0f), PC_PIXELS(58.0f), 0, PC_PIXELS(8.0f), PC_PIXELS(3.0f), PC_PIXELS(28.0f) },
    { PC_PIXELS(115.0f), PC_PIXELS(79.0f), 0, PC_PIXELS(8.0f), PC_PIXELS(5.0f), PC_PIXELS(25.0f) },
    { PC_PIXELS(102.0f), PC_PIXELS(102.0f), 0, PC_PIXELS(8.0f), PC_PIXELS(7.0f), PC_PIXELS(22.8f) },
    { PC_PIXELS(90.0f), PC_PIXELS(124.0f), 0, PC_PIXELS(7.7f), PC_PIXELS(10.0f), PC_PIXELS(20.0f) },
    { PC_PIXELS(114.0f), PC_PIXELS(116.0f), 0, PC_PIXELS(7.7f), PC_PIXELS(10.0f), PC_PIXELS(23.0f) },
    { PC_PIXELS(138.0f), PC_PIXELS(107.0f), 0, PC_PIXELS(7.7f), PC_PIXELS(10.0f), PC_PIXELS(25.0f) },
    { PC_PIXELS(164.0f), PC_PIXELS(99.0f), 1, CROSS_WIDTH * 0.61f, CROSS_HEIGHT * 0.71f, CROSS_GAP * 0.61f },
    { PC_PIXELS(173.0f), PC_PIXELS(98.5f), 1, CROSS_WIDTH * 0.81f, CROSS_HEIGHT * 0.89f, CROSS_GAP * 0.81f }
};

//* measured on the PC video from 566.8 s and 7994.7 s
static const struct tap_balloon_shape marks_closing[] = {
    { PC_PIXELS(172.0f), PC_PIXELS(91.0f), 1, CROSS_WIDTH * 0.88f, CROSS_HEIGHT * 0.9f, CROSS_GAP * 0.88f },
    { PC_PIXELS(162.0f), PC_PIXELS(78.0f), 1, CROSS_WIDTH * 0.77f, CROSS_HEIGHT * 0.75f, CROSS_GAP * 0.77f },
    { PC_PIXELS(152.0f), PC_PIXELS(65.0f), 1, CROSS_WIDTH * 0.66f, CROSS_HEIGHT * 0.6f, CROSS_GAP * 0.66f },
    { PC_PIXELS(142.0f), PC_PIXELS(52.0f), 1, CROSS_WIDTH * 0.55f, CROSS_HEIGHT * 0.47f, CROSS_GAP * 0.55f },
    { PC_PIXELS(132.0f), PC_PIXELS(40.0f), 1, CROSS_WIDTH * 0.44f, CROSS_HEIGHT * 0.32f, CROSS_GAP * 0.44f },
    { PC_PIXELS(112.0f), PC_PIXELS(55.0f), 0, PC_PIXELS(5.0f), PC_PIXELS(8.0f), PC_PIXELS(21.5f) },
    { PC_PIXELS(92.0f), PC_PIXELS(71.0f), 0, PC_PIXELS(4.0f), PC_PIXELS(7.0f), PC_PIXELS(18.0f) },
    { PC_PIXELS(72.0f), PC_PIXELS(86.0f), 0, PC_PIXELS(5.0f), PC_PIXELS(7.0f), PC_PIXELS(12.5f) },
    { PC_PIXELS(48.0f), PC_PIXELS(79.0f), 0, PC_PIXELS(5.0f), PC_PIXELS(7.0f), PC_PIXELS(8.5f) },
    { PC_PIXELS(24.0f), PC_PIXELS(73.0f), 0, 0.0f, 0.0f, 0.0f }
};

static const float dots_opening_ticks[DOTS_KEY_COUNT] = { 0.0f, 5.0f, 10.0f, 15.0f, 19.0f };
static const float dots_opening_widths[DOTS_KEY_COUNT] = { 1.24f, 0.66f, 1.24f, 0.77f, 1.0f };
static const float dots_opening_heights[DOTS_KEY_COUNT] = { 0.0f, 1.42f, 0.64f, 1.21f, 1.0f };

//* measured on the PC video from 6058 s, a still balloon that stretches once every 40 frames
static const float dots_wobble_ticks[DOTS_WOBBLE_KEY_COUNT] = { 0.0f, 27.0f, 32.0f, 37.0f, 40.0f };
static const float dots_wobble_widths[DOTS_WOBBLE_KEY_COUNT] = { 1.0f, 1.0f, 1.048f, 0.986f, 1.0f };
static const float dots_wobble_heights[DOTS_WOBBLE_KEY_COUNT] = { 1.0f, 1.0f, 0.918f, 1.044f, 1.0f };

//* measured on the PC video from 6062.5 s
static const float dots_closing[][2] = { { 0.84f, 1.19f }, { 0.66f, 1.42f }, { 0.78f, 1.22f }, { 0.9f, 1.13f }, { 1.0f, 0.92f }, { 1.14f, 0.76f }, { 1.24f, 0.57f }, { 0.87f, 0.48f }, { 0.49f, 0.37f }, { 0.11f, 0.25f } };

static int picture_after(const struct record *records, int index, int ticks, struct tap_balloon_picture *picture)
{
    while (ticks > records[index].ticks) {
        ticks = ticks - records[index].ticks - 1;
        if (records[index].next == THE_END) {
            return 0;
        }
        index = records[index].next == NEXT_ONE ? index + 1 : records[index].next;
    }
    picture->row = records[index].row;
    picture->rows = records[index].rows;
    return 1;
}

int tap_balloon_native_picture(int is_marks, int is_closing, int ticks, struct tap_balloon_picture *picture)
{
    if (is_marks) {
        return picture_after(marks_records, is_closing ? FIRST_MARKS_CLOSING_RECORD : 0, ticks, picture);
    }
    return picture_after(dots_records, is_closing ? FIRST_DOTS_CLOSING_RECORD : 0, ticks, picture);
}

struct tap_balloon_picture tap_balloon_native_picture_in_flight(int ticks)
{
    struct tap_balloon_picture picture = { 0, 0 };

    (void)picture_after(marks_records, FIRST_MARKS_FLYING_RECORD, ticks, &picture);
    return picture;
}

//* native func_02045ed4
float tap_balloon_native_scale_in_flight(int ticks)
{
    int scale;
    int target;
    int step;
    int tick;

    scale = SCALE_AT_TAKE_OFF;
    target = SCALE_AT_TAKE_OFF;
    step = SCALE_STEP;
    for (tick = 1; tick < ticks; tick++) {
        scale = scale + step;
        if (scale > target + SCALE_OVERSHOOT) {
            scale = target + SCALE_OVERSHOOT;
            step = -SCALE_STEP;
        }
        if (scale < target) {
            scale = target;
            step = SCALE_STEP;
        }
        target = target + SCALE_TARGET_STEP > SCALE_TARGET_MOST ? SCALE_TARGET_MOST : target + SCALE_TARGET_STEP;
    }
    return (float)scale / (float)FLIGHT_LENGTH;
}

float tap_balloon_share_of_the_flight(int ticks)
{
    int along;

    along = ticks * FLIGHT_STEP;
    return along > FLIGHT_LENGTH ? 1.0f : (float)along / (float)FLIGHT_LENGTH;
}

int tap_balloon_marks_have_opened(int ticks)
{
    return ticks >= COUNT_OF(marks_opening);
}

struct tap_balloon_shape tap_balloon_marks_shape(int ticks)
{
    struct tap_balloon_shape shape = { MARKS_WIDTH, MARKS_HEIGHT, 1, CROSS_WIDTH, CROSS_HEIGHT, CROSS_GAP };
    int phase;
    float swell;

    if (!tap_balloon_marks_have_opened(ticks)) {
        return marks_opening[ticks];
    }
    phase = (ticks - COUNT_OF(marks_opening)) % MARKS_SWELL_TICKS;
    swell = (float)(phase * 2 > MARKS_SWELL_TICKS ? MARKS_SWELL_TICKS - phase : phase) / (float)(MARKS_SWELL_TICKS / 2);
    shape.width = shape.width * (1.0f + MARKS_SWELL_WIDTH * swell);
    shape.height = shape.height * (1.0f + MARKS_SWELL_HEIGHT * swell);
    shape.ink_width = shape.ink_width * (1.0f + CROSS_SWELL_WIDTH * swell);
    shape.ink_height = shape.ink_height * (1.0f + CROSS_SWELL_HEIGHT * swell);
    return shape;
}

int tap_balloon_marks_closing_shape(int ticks, struct tap_balloon_shape *shape)
{
    if (ticks >= COUNT_OF(marks_closing)) {
        return 0;
    }
    *shape = marks_closing[ticks];
    return 1;
}

static float keyed(const float *key_ticks, const float *values, int count, float ticks)
{
    int index;

    for (index = 0; index < count - 1; index++) {
        if (ticks <= key_ticks[index + 1]) {
            return values[index] + (values[index + 1] - values[index]) * (ticks - key_ticks[index]) / (key_ticks[index + 1] - key_ticks[index]);
        }
    }
    return values[count - 1];
}

void tap_balloon_dots_scale(int ticks, float *width_scale, float *height_scale)
{
    if (ticks < DOTS_OPENED_AT) {
        *width_scale = keyed(dots_opening_ticks, dots_opening_widths, DOTS_KEY_COUNT, (float)ticks);
        *height_scale = keyed(dots_opening_ticks, dots_opening_heights, DOTS_KEY_COUNT, (float)ticks);
        return;
    }
    ticks = (ticks - DOTS_OPENED_AT) % DOTS_WOBBLE_TICKS;
    *width_scale = keyed(dots_wobble_ticks, dots_wobble_widths, DOTS_WOBBLE_KEY_COUNT, (float)ticks);
    *height_scale = keyed(dots_wobble_ticks, dots_wobble_heights, DOTS_WOBBLE_KEY_COUNT, (float)ticks);
}

int tap_balloon_dots_closing_scale(int ticks, float *width_scale, float *height_scale)
{
    if (ticks >= COUNT_OF(dots_closing)) {
        return 0;
    }
    *width_scale = dots_closing[ticks][0];
    *height_scale = dots_closing[ticks][1];
    return 1;
}
