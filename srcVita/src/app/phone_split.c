#include "phone_split.h"
#include "ds_units.h"
#include "renderer.h"

#define SCREEN_MIDDLE_Y 272.0f
#define SLIDE_FIRST_AGE_AFTER_BELTS_OPEN 32
#define SLIDE_FIRST_AGE_WITH_BELTS_ON 15
#define SLIDE_STEPS 16
#define DOOR_STEPS 16
#define DOOR_STEP_PX 16.875f
#define CENTER_FIRST_X (-22.5f)
#define CENTER_STEP_PX 31.40625f
#define DOOR_GAP_FROM_CENTER 11.25f
#define STRIP_HALF_WIDTH 22.5f
#define CAP_HALF_WIDTH 45.0f
#define SIDE_COLUMN_WIDTH 120.0f
#define HALF_A_DS_SCREEN 128.0f

static int clamped(int value, int lowest, int highest)
{
    if (value < lowest) {
        return lowest;
    }
    return value > highest ? highest : value;
}

void phone_split_plan(const struct phone_split_request *request, float camera_x, float ds_screen_left_px, struct phone_split_spawn *spawn)
{
    float panel_left;
    float slide;
    float drop;

    panel_left = request->opens_from_the_right ? 0.0f : HALF_A_DS_SCREEN;
    drop = 0.0f;
    if (request->places_the_picture) {
        slide = camera_x - (request->x - panel_left);
        drop = -request->y;
    } else if (request->y != 0.0f) {
        slide = camera_x - (request->y - panel_left);
    } else {
        slide = request->x;
    }
    spawn->slide_px = slide * VITA_PIXELS_PER_DS_PIXEL + SIDE_COLUMN_WIDTH - ds_screen_left_px;
    spawn->drop_px = drop * VITA_PIXELS_PER_DS_PIXEL;
    spawn->opens_from_the_right = request->opens_from_the_right;
    spawn->keeps_the_picture = request->keeps_the_picture;
}

static void turn_the_panels_round(struct phone_split_layout *layout)
{
    layout->center_x = (float)RENDERER_WIDTH - layout->center_x;
    layout->door_left = (float)RENDERER_WIDTH - layout->door_right;
    layout->door_right = (float)RENDERER_WIDTH;
    layout->picture_left = 0.0f;
    layout->picture_right = layout->center_x;
}

void phone_split_layout_at(int age, int signal_age, int belts_were_on, const struct phone_split_spawn *spawn, struct phone_split_layout *layout)
{
    int slide_first_age;
    int slide_step;
    int door_step;

    slide_first_age = belts_were_on ? SLIDE_FIRST_AGE_WITH_BELTS_ON : SLIDE_FIRST_AGE_AFTER_BELTS_OPEN;
    layout->panels_are_up = age >= slide_first_age;
    slide_step = clamped(age - slide_first_age, 0, SLIDE_STEPS);
    door_step = signal_age == PHONE_SPLIT_NOT_SIGNALLED ? 0 : clamped(age - signal_age, 0, DOOR_STEPS);
    layout->capture_is_shown = layout->panels_are_up && (signal_age == PHONE_SPLIT_NOT_SIGNALLED || spawn->keeps_the_picture);
    layout->capture_x = spawn->slide_px * (float)slide_step / (float)SLIDE_STEPS;
    layout->capture_y = spawn->drop_px * (float)slide_step / (float)SLIDE_STEPS;
    layout->center_x = CENTER_FIRST_X + CENTER_STEP_PX * (float)slide_step;
    layout->side_column_width = SIDE_COLUMN_WIDTH * (float)slide_step / (float)SLIDE_STEPS;
    layout->top_door_bottom = SCREEN_MIDDLE_Y - DOOR_STEP_PX * (float)door_step;
    layout->bottom_door_top = SCREEN_MIDDLE_Y + DOOR_STEP_PX * (float)door_step;
    layout->door_left = 0.0f;
    layout->door_right = layout->center_x - DOOR_GAP_FROM_CENTER;
    layout->picture_left = layout->center_x;
    layout->picture_right = (float)RENDERER_WIDTH;
    if (spawn->opens_from_the_right) {
        turn_the_panels_round(layout);
    }
    layout->strip_left = layout->center_x - STRIP_HALF_WIDTH;
    layout->strip_right = layout->center_x + STRIP_HALF_WIDTH;
    layout->cap_left = layout->center_x - CAP_HALF_WIDTH;
    layout->cap_right = layout->center_x + CAP_HALF_WIDTH;
}
