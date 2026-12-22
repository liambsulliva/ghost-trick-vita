#include <math.h>
#include <stdio.h>
#include <string.h>
#include "fate_meter.h"
#include "pause_people.h"
#include "pause_widgets.h"
#include "phone_book_plates.h"
#include "phone_book_wheel.h"
#include "ds_units.h"
#include "renderer.h"
#include "scene_stage.h"
#include "scene_view.h"
#include "script_ui_view.h"
#include "script_view.h"
#include "tap_balloon_shapes.h"
#include "texture_cache.h"

#define PLAYING_CLIP_MAX 4
#define CHOICE_TEXTURE "ui_choice_buttons"
#define CHOICE_SHEET_WIDTH 512.0f
#define CHOICE_SHEET_HEIGHT 236.0f
#define CHOICE_PLAIN_CELL_X 125.0f
#define CHOICE_PLAIN_CELL_Y 125.0f
#define CHOICE_PLAIN_CELL_SIZE 100.0f
#define CHOICE_MARKED_CELL_X 0.0f
#define CHOICE_MARKED_CELL_Y 117.0f
#define CHOICE_MARKED_CELL_SIZE 116.0f
//* the remaster's sheet holds this orange pair beside the black one it draws itself
#define CHOICE_ORANGE_PLAIN_CELL_X 8.0f
#define CHOICE_ORANGE_PLAIN_CELL_Y 8.0f
#define CHOICE_ORANGE_MARKED_CELL_X 117.0f
#define CHOICE_ORANGE_MARKED_CELL_Y 0.0f
#define CHOICE_CHECK_CELL_X 352.0f
#define CHOICE_CHECK_CELL_Y 1.0f
#define CHOICE_CHECK_CELL_SIZE 72.0f
#define CHOICE_CIRCLE_CELL_X 427.0f
#define CHOICE_CIRCLE_CELL_Y 13.0f
#define CHOICE_CIRCLE_CELL_SIZE 60.0f
#define CHOICE_CORNER_SHARE 0.3f
#define CHOICE_CORNER_PIXELS 26.0f
#define CHOICE_CENTRE_X 480.0f
#define CHOICE_CENTRE_Y 272.0f
#define CHOICE_ROW_PITCH_DS 42
#define CHOICE_FOUR_PANEL_LIFT_DS 32
#define CHOICE_LIFTED_FROM_COUNT 4
#define CHOICE_ICON_OFFSET_DS -92.0f
#define CHOICE_PANEL_WIDTH 600.0f
#define CHOICE_PANEL_HEIGHT 88.0f
#define CHOICE_MARKED_GROWTH 8.0f
#define CHOICE_CHECK_SIZE 62.0f
#define CHOICE_CIRCLE_SIZE 52.0f
#define CHOICE_TEXT_SHIFT 24.0f
#define CHOICE_TEXT_LIFT 5.0f
#define CHOICE_BACK_HINT_X 760.0f
#define CHOICE_BACK_HINT_Y 470.0f
#define SKIP_HINT_RIGHT 936.0f
#define SKIP_HINT_Y 512.0f
#define SKIP_HINT_GAP 8.0f
#define SKIP_HINT_GLYPH_HEIGHT 32.0f
#define CHOICE_GLYPH_SIZE 36.0f
#define CHOICE_GLYPH_GAP 10.0f
#define PHONE_BOOK_SHADE 0.6f
#define PHONE_BOOK_TITLE_Y 120.0f
#define PHONE_BOOK_READ_REACH 3
#define PHONE_BOOK_ROW_Y 240.0f
#define PHONE_BOOK_ROW_PITCH 96.0f
#define PHONE_BOOK_NOTICE_Y 480.0f
#define PHONE_BOOK_PLACES_EACH_SIDE 1
#define PHONE_BOOK_HINT_Y 420.0f
#define PHONE_BOOK_HINT_FROM_CENTRE 220.0f
#define PHONE_BOOK_GLYPH_SIZE 36.0f
#define PHONE_BOOK_GLYPH_GAP 10.0f
#define PHONE_BOOK_PLATE_SCALE 2.0f
#define PHONE_BOOK_WHEEL_CENTRE_Y 272.0f
#define PHONE_BOOK_ROW_AWAY_SCALE 3.25f
//* the DS screen's own pixels, and where its corner goes at twice the size
#define PHONE_WHEEL_LEFT 448.0f
#define PHONE_WHEEL_TOP 80.0f
#define PHONE_WHEEL_ROW_X 84.0f
#define PHONE_WHEEL_ROW_Y 84.0f
#define PHONE_WHEEL_ROW_LINE_X 16.0f
#define PHONE_WHEEL_FRAME_X 96.0f
#define PHONE_WHEEL_DIAL_X 260.0f
#define PHONE_WHEEL_ARROW_X 16.0f
#define PHONE_WHEEL_UP_Y 24.0f
#define PHONE_WHEEL_DOWN_Y 146.0f
#define PHONE_WHEEL_ARROW_LIT_TICKS 10
#define PHONE_WHEEL_DARK_TICKS 30.0f
#define PHONE_WHEEL_BAR_Y 520.0f
#define PHONE_WHEEL_HINT_EDGE 24.0f
#define PHONE_BOOK_WHEEL_TITLE_Y 72.0f
#define PHONE_BOOK_WHEEL_HINT_Y 472.0f
#define PHONE_TRACE_PANEL_WIDTH 400.0f
#define PHONE_TRACE_FIRST_PANEL_Y 232.0f
#define PHONE_TRACE_PANEL_PITCH 112.0f
#define PHONE_PROMPT_BAR "bar"
#define PHONE_NEW_NUMBER_PROMPT "new_number"
#define PHONE_TRACE_PROMPT "trace"
#define PHONE_WHERE_TO_PROMPT "where_to"
#define DEGREES_TO_RADIANS 0.017453293f
#define BAND_CENTER_Y 272.0f
#define BAND_STRIPE_COUNT 29
#define REVEAL_STRIP_COUNT 32
#define REVEAL_RAMP_WIDTH 250.0f
#define QUESTION_OPTION_COUNT 2
#define HOURGLASS_TEXTURE "ui_hourglass"
#define HOURGLASS_TEXTURE_WIDTH 480.0f
#define HOURGLASS_TEXTURE_HEIGHT 1024.0f
#define HOURGLASS_LEVEL_COUNT 6
#define HOURGLASS_TOP_BOTTOM_EDGE -146.0f
#define HOURGLASS_BOTTOM_BOTTOM_EDGE 466.0f
#define HOURGLASS_LAST_LEVEL 1
#define HOURGLASS_FUNNEL_HEIGHT 168.0f
#define HOURGLASS_FUNNEL_CLIP_AT_LAST 50.0f
#define HOURGLASS_STREAM_WIDTH 28.8f
#define HOURGLASS_STREAM_HEIGHT 441.5f
#define HOURGLASS_STREAM_SPACING 418.0f
#define HOURGLASS_STREAM_TOP 15.0f
#define HOURGLASS_STREAM_FADE_END 135.0f
#define HOURGLASS_STREAM_STRIP_COUNT 12
#define HOURGLASS_STREAM_UNITS_PER_TICK 3.4833f
#define WHOLE_HOURGLASS_TEXTURE "ds_hourglass"
#define WHOLE_HOURGLASS_ATLAS_WIDTH 896.0f
#define WHOLE_HOURGLASS_ATLAS_HEIGHT 280.0f
#define WHOLE_HOURGLASS_CELL_WIDTH 56.0f
#define WHOLE_HOURGLASS_CELL_HEIGHT 192.0f
#define WHOLE_HOURGLASS_FIRST_SAND 1
#define WHOLE_HOURGLASS_FIRST_FALLING 7
#define WHOLE_HOURGLASS_FALLING_LEVEL 2
#define WHOLE_HOURGLASS_QUARTERS 4
#define WHOLE_HOURGLASS_STREAM_X 22.0f
#define WHOLE_HOURGLASS_STREAM_Y 99.0f
#define WHOLE_HOURGLASS_STREAM_WIDTH 16.0f
#define WHOLE_HOURGLASS_STREAM_HEIGHT 88.0f
#define WHOLE_HOURGLASS_STREAM_FRAMES 8
#define WHOLE_HOURGLASS_STREAM_TICKS 4
//* a glass as tall as the DS screen is one the clips draw at scale 0.5
#define WHOLE_HOURGLASS_PIXELS (2.8125f / 0.5f)
#define SIDE_HOURGLASS_X 900.0f
#define SIDE_HOURGLASS_Y 272.0f
#define SIDE_HOURGLASS_SCALE 0.225f
#define SIDE_DIM 0.4f
#define SIDE_LABEL_TEXTURE "side_label"
#define SIDE_LABEL_X 60.0f
#define SIDE_LABEL_Y 272.0f
#define SIDE_LABEL_LENGTH 312.0f
#define SIDE_LABEL_THICKNESS 39.5f
#define SIDE_LABEL_ROTATION -90.0f

#define REWIND_ROCK_X 405.0f
#define REWIND_ROCK_WIDTH 150.0f
#define REWIND_ROCK_HEIGHT 900.0f
#define REWIND_FAR_SPEED 0.75f
#define REWIND_MID_SPEED 1.25f
#define REWIND_NEAR_SPEED 1.875f
#define REWIND_BUTTON_TEXTURE "ui_select_button"
#define REWIND_FAR_ROCKS_TEXTURE "rewind_rocks_far"
#define REWIND_MID_ROCKS_TEXTURE "rewind_rocks_mid"
#define REWIND_NEAR_ROCKS_TEXTURE "rewind_rocks_near"
#define REWIND_BUTTON_X 331.0f
#define REWIND_BUTTON_Y 238.75f
#define REWIND_BUTTON_WIDTH 298.0f
#define REWIND_BUTTON_HEIGHT 69.0f
#define REWIND_BUTTON_CORNER 20.0f
#define REWIND_BUTTON_CORNER_UV 0.345f
#define REWIND_SLIDE_PIXELS 330.0f
#define REWIND_PRESS_FLASH_TICKS 12
#define REWIND_PULSE_PERIOD 104
#define REWIND_PULSE_PHASE_SHIFT 20
#define REWIND_PULSE_DEPTH 0.3f
#define REWIND_PRESS_FADE_TICKS 30
#define REWIND_LABEL_WIDTH 210.0f
#define REWIND_LABEL_HEIGHT 36.0f
#define REWIND_LABEL_SHEET_Y 112.0f
#define REWIND_LABEL_SHEET_WIDTH 420.0f
#define REWIND_LABEL_SHEET_HEIGHT 72.0f
#define WHOLE_REWIND_TEXTURE "rewind_button"
#define WHOLE_REWIND_CELL_WIDTH 360.0f
#define WHOLE_REWIND_CELL_HEIGHT 112.5f
#define WHOLE_REWIND_STATES 2.0f
#define TOUCH_SLOP_PIXELS 6.0f
#define TAP_BALLOON_MAX 9
#define DEATH_CARD_NOON 1200
#define DEATH_CARD_ONE_HOUR 100
#define CARD_MINUTE_HAND "card_hand_minute"
#define HINT_BALLOON_SLOT 8
#define HINT_MARK_CELL_X 448.0f
#define HINT_MARK_CELL_Y 192.0f
#define HINT_MARK_CELL_SIZE 64.0f
#define HINT_MARK_SIZE 44.0f
#define HINT_MARK_LEFT_OF_MIDDLE 12.0f
#define TAP_ART_TEXTURE "ui_tap_balloon"
#define TAP_ART_WIDTH 512.0f
#define TAP_ART_HEIGHT 256.0f
#define TAP_OVAL_CELL_X 2.0f
#define TAP_OVAL_CELL_Y 2.0f
#define TAP_OVAL_CELL_WIDTH 225.0f
#define TAP_OVAL_CELL_HEIGHT 156.0f
#define TAP_OVAL_WITH_TAIL_CELL_HEIGHT 216.0f
#define TAP_OVAL_WIDTH 139.0f
#define TAP_OVAL_HEIGHT 74.0f
#define TAP_OVAL_WITH_TAIL_WIDTH 113.0f
#define TAP_OVAL_WITH_TAIL_HEIGHT 123.0f
#define TAP_OVAL_ABOVE_TAIL_HEIGHT (TAP_OVAL_WITH_TAIL_HEIGHT * TAP_OVAL_CELL_HEIGHT / TAP_OVAL_WITH_TAIL_CELL_HEIGHT)
#define TAP_MARK_CELL_X 230.0f
#define TAP_MARK_CELL_Y 113.0f
#define TAP_MARK_CELL_SIZE 46.0f
#define TAP_CHECK_CELL_X 230.0f
#define TAP_CHECK_CELL_Y 3.0f
#define TAP_CHECK_CELL_SIZE 108.0f
#define TAP_CHECK_SIZE 54.0f
#define TAP_INK_UNDER_A_CHECK 0.35f
#define TAP_BUBBLE_RIGHT_OF_MIDDLE 64.0f
#define TAP_BUBBLE_BELOW_MIDDLE 40.0f
#define TAP_BUBBLE_SIZE 12.0f
#define TAP_FLIGHT_FULL_SIZE 50.0f
#define TAP_START_ART_TEXTURE "ui_mark"
#define TAP_START_ART_WIDTH 512.0f
#define TAP_START_ART_HEIGHT 256.0f
#define TAP_START_ORB_CELL_X 2.0f
#define TAP_START_ORB_CELL_Y 2.0f
#define TAP_START_ORB_CELL_SIZE 192.0f
#define TAP_START_RING_CELL_X 197.0f
#define TAP_START_RING_CELL_Y 1.0f
#define TAP_START_RING_CELL_SIZE 182.0f
#define TAP_START_ORB_SIZE 96.0f
#define TAP_START_RING_SIZE 91.0f
#define TAP_START_RING_GROWTH 34.0f
#define TAP_START_GROW_TICKS 7.0f
#define TAP_START_FADES_AT 10.0f
#define TAP_START_ICON_FROM_MIDDLE 19.0f
#define NATIVE_TAP_TEXTURE "ds_tap_balloons"
#define NATIVE_TAP_COLUMNS 4.0f
#define NATIVE_TAP_COLUMN_PIXELS 64.0f
#define NATIVE_TAP_SHEET_HEIGHT 384.0f
#define NATIVE_TAP_DOTS_COLUMN 2
#define OUT_OF_REACH_BRIGHTNESS (16.0f / 31.0f)
#define TAP_MARKS_X 480.0f
#define TAP_MARKS_Y 52.5f
#define TAP_DOT_SIZE 12.0f
#define TAP_DOT_SPACING 28.5f
#define TAP_DOTS_ABOVE_MIDDLE 13.5f
#define HINT_BALLOON_ABOVE_ANCHOR 66.0f
#define TAP_CONTENT_SHOWS_AT 10
//* past the last opening record of both native tables and both PC openings
#define TAP_OPENED_BY_THEN 20
#define TAP_GLYPH_FADES_IN_AT 7
#define TAP_GLYPH_FADE_TICKS 4
#define TAP_MARKS_GLYPH_RIGHT_OF_MIDDLE 34.0f
#define TAP_DOTS_GLYPH_RIGHT_OF_MIDDLE 24.0f
#define TAP_MARKS_GLYPH_BELOW_MIDDLE 20.0f
#define TAP_DOTS_GLYPH_BELOW_MIDDLE 4.0f
#define TAP_SQUARE_GLYPH_X 80.0f
#define TAP_TRIANGLE_GLYPH_X 120.0f
#define TAP_GLYPH_CELL 40.0f
#define TAP_GLYPH_SIZE 28.0f
#define NARRATION_ARROW_TEXTURE "narration_arrow"
#define NARRATION_ARROW_X 459.0f
#define NARRATION_ARROW_Y 504.0f
#define NARRATION_ARROW_WIDTH 41.0f
#define NARRATION_ARROW_HEIGHT 19.5f
#define NARRATION_ARROW_BOB_TICKS 50
#define NARRATION_ARROW_BOB_PIXELS 5.0f
#define PILL_ART_TEXTURE "hud_button_art"
#define PILL_SHEET_TEXTURE "hud_sheet"
#define PILL_ART_SIZE 512.0f
#define PILL_SHEET_WIDTH 512.0f
#define PILL_SHEET_HEIGHT 256.0f
#define PILL_LABEL_CELL_WIDTH 160.0f
#define PILL_SLIDE_PIXELS_PER_STEP 11.25f
#define PILL_PRESSED_DROP 3.75f
#define PILL_PULSE_PERIOD 80
#define PILL_PULSE_DEPTH 0.2f
#define PILL_RING_HEIGHT 37.5f
#define PILL_RING_TEXELS 78.0f
#define PILL_RING_CELL_Y 101.0f
#define PILL_RING_PRESSED_CELL_Y 180.0f
#define PILL_RING_LEFT_CELL_X 161.0f
#define PILL_RING_MIDDLE_CELL_X 211.0f
#define PILL_RING_RIGHT_CELL_X 221.0f
#define PILL_RING_CAP_TEXELS 60.0f
#define PILL_RING_MIDDLE_TEXELS 20.0f
#define PILL_RING_CAP_WIDTH 28.86f
#define PILL_RING_THICKNESS 7.7f
#define PILL_FILL_TOP 7.7f
#define PILL_FILL_HEIGHT 18.3f
#define PILL_ICON_SIZE 38.25f
#define PILL_ICON_TEXELS 80.0f
#define LARGE_ICON_TEXELS 92.0f
#define CHARACTER_PILL_WIDTH 69.75f
#define CHARACTER_PILL_X (480.0f - CHARACTER_PILL_WIDTH / 2.0f)
#define PILL_LABEL_WIDTH 80.0f
#define PILL_LABEL_HEIGHT 32.0f
#define PILL_LABEL_NUDGE_Y -2.0f
#define PILL_GLYPH_SIZE 20.0f
#define PILL_GLYPH_NUDGE_Y -2.0f
#define PILL_BOTTOM_Y 494.0f
#define PILL_TOP_Y 12.5f
#define START_PILL_GAP 10.0f
#define START_GLYPH_WIDTH 36.0f
#define START_GLYPH_X 40.5f
#define START_GLYPH_MARGIN_RIGHT 9.25f
#define START_PILL_WIDTH (START_GLYPH_X + START_GLYPH_WIDTH + START_GLYPH_MARGIN_RIGHT)
#define START_FILL_LEFT 30.0f
#define START_FILL_RIGHT_MARGIN 28.75f
#define WHOLE_PILL_TEXTURE "hud_pills"
#define WHOLE_PILL_CELL_WIDTH 247.5f
#define WHOLE_PILL_CELL_HEIGHT 90.0f
#define WHOLE_PILL_SOURCE_WIDTH 88u
#define WHOLE_PILL_PRESS_STATES 2u
#define WHOLE_PILL_SCREEN_MARGIN 4.0f
#define WHOLE_PILL_LEFT_THIRD 320.0f
#define WHOLE_PILL_RIGHT_THIRD 640.0f
#define PAUSE_ICON_CELL_X 0.0f
#define PAUSE_ICON_CELL_Y 421.0f
#define PAUSE_ICON_Y (-1.0f)

struct tap_balloon {
    int is_open;
    int kind;
    int age_ticks;
    int closing_ticks;
    float anchor_x;
    float anchor_y;
    int tap_group;
    enum script_tap_balloon_entry entry;
    int was_heard;
    int is_out_of_reach;
    int flight_ticks;
    float core_x;
    float core_y;
};

struct pill_sheet_cell {
    float x;
    float y;
    float width;
    float height;
};

struct pill_layout {
    float x;
    float y;
    float width;
    int is_at_bottom;
    float fill_left;
    float fill_right;
    float icon_x;
    float icon_y;
    float icon_cell_x;
    float icon_cell_y;
    const struct pill_sheet_cell *label;
    float label_center_x;
    const struct pill_sheet_cell *glyph;
    float glyph_x;
    float glyph_width;
    float icon_texels;
};

static const struct pill_sheet_cell glyph_cross = { 0.0f, 0.0f, 40.0f, 40.0f };
static const struct pill_sheet_cell glyph_l = { 160.0f, 0.0f, 40.0f, 40.0f };
static const struct pill_sheet_cell glyph_r = { 200.0f, 0.0f, 40.0f, 40.0f };
static const struct pill_sheet_cell glyph_triangle = { 120.0f, 0.0f, 40.0f, 40.0f };
static const struct pill_sheet_cell glyph_select = { 312.0f, 0.0f, 84.0f, 40.0f };
static const struct pill_sheet_cell glyph_start = { 240.0f, 0.0f, 72.0f, 40.0f };
static const struct pill_sheet_cell label_ghost = { 0.0f, 48.0f, 160.0f, 64.0f };
static const struct pill_sheet_cell label_trick = { 160.0f, 48.0f, 160.0f, 64.0f };
static const struct pill_sheet_cell label_back = { 320.0f, 48.0f, 160.0f, 64.0f };
static const struct pill_sheet_cell label_swap = { 0.0f, 192.0f, 224.0f, 64.0f };
static const struct pill_sheet_cell label_unlock = { 224.0f, 192.0f, 224.0f, 64.0f };

static const struct pill_layout pill_layouts[SCRIPT_PILL_COUNT] = {
    [SCRIPT_PILL_GHOST] = { 9.75f, PILL_BOTTOM_Y, 201.0f, 1, 29.25f, 165.0f, 163.5f, -2.25f, 0.0f, 101.0f, &label_ghost, 96.4f, &glyph_l, 9.5f, PILL_GLYPH_SIZE, 0.0f },
    [SCRIPT_PILL_BACK] = { 9.75f, PILL_BOTTOM_Y, 139.5f, 1, 29.25f, 132.0f, 0.0f, 0.0f, -1.0f, 0.0f, &label_back, 80.25f, &glyph_l, 9.5f, PILL_GLYPH_SIZE, 0.0f },
    [SCRIPT_PILL_TRICK] = { 750.75f, PILL_BOTTOM_Y, 199.5f, 1, 33.75f, 169.5f, -2.25f, -1.5f, 80.0f, 101.0f, &label_trick, 103.1f, &glyph_cross, 170.0f, PILL_GLYPH_SIZE, 0.0f },
    [SCRIPT_PILL_HOURGLASS] = { 880.5f, PILL_TOP_Y, 69.75f, 0, 30.0f, 41.0f, 0.0f, -1.0f, 0.0f, 181.0f, NULL, 0.0f, &glyph_r, 40.5f, PILL_GLYPH_SIZE, 0.0f },
    [SCRIPT_PILL_NOTEBOOK] = { 9.75f, PILL_TOP_Y, 86.0f, 0, 41.0f, 50.0f, 47.75f, -1.0f, 80.0f, 181.0f, NULL, 0.0f, &glyph_select, 4.0f, 42.0f, 0.0f },
    [SCRIPT_PILL_JOWD] = { CHARACTER_PILL_X, PILL_BOTTOM_Y, CHARACTER_PILL_WIDTH, 1, 30.0f, 41.0f, 0.0f, -1.0f, 0.0f, 261.0f, NULL, 0.0f, &glyph_triangle, 40.5f, PILL_GLYPH_SIZE, 0.0f },
    [SCRIPT_PILL_MISSILE] = { CHARACTER_PILL_X, PILL_BOTTOM_Y, CHARACTER_PILL_WIDTH, 1, 30.0f, 41.0f, 0.0f, -1.0f, 321.0f, 0.0f, NULL, 0.0f, &glyph_triangle, 40.5f, PILL_GLYPH_SIZE, LARGE_ICON_TEXELS },
    [SCRIPT_PILL_EXCHANGE] = { 750.75f, PILL_BOTTOM_Y, 199.5f, 1, 33.75f, 169.5f, 0.0f, 0.0f, -1.0f, 0.0f, &label_swap, 103.1f, &glyph_cross, 170.0f, PILL_GLYPH_SIZE, 0.0f },
    [SCRIPT_PILL_UNLOCK] = { 9.75f, PILL_BOTTOM_Y, 170.0f, 1, 29.25f, 162.5f, 0.0f, 0.0f, -1.0f, 0.0f, &label_unlock, 95.5f, &glyph_l, 9.5f, PILL_GLYPH_SIZE, 0.0f },
    [SCRIPT_PILL_CICEL] = { CHARACTER_PILL_X, PILL_BOTTOM_Y, CHARACTER_PILL_WIDTH, 1, 30.0f, 41.0f, 0.0f, -1.0f, 322.0f, 88.0f, NULL, 0.0f, &glyph_triangle, 40.5f, PILL_GLYPH_SIZE, LARGE_ICON_TEXELS },
};

struct hourglass_cell {
    float x;
    float y;
    float width;
    float height;
    float gui_width;
    float gui_height;
    float gui_top;
    float alpha;
    int flips_y;
};

struct playing_clip {
    const struct ui_clip *clip;
    int age_ticks;
    int length_ticks;
    int level_from;
    int level_to;
    int card_place;
    int card_clock;
};

static const struct renderer_color white = { 1.0f, 1.0f, 1.0f, 1.0f };
static int arrow_age_ticks;
static int death_card_place;
static int death_card_clock;
static int start_press_ticks;
static struct tap_balloon tap_balloons[TAP_BALLOON_MAX];

static const struct hourglass_cell glass_cells[] = {
    { 258.0f, 3.0f, 210.0f, 32.0f, 210.0f, 32.0f, 467.0f, 0.5f, 1 },
    { 259.0f, 33.0f, 210.0f, 1.0f, 210.0f, 319.0f, 148.0f, 0.5f, 0 },
    { 258.0f, 33.0f, 210.0f, 120.0f, 210.0f, 120.0f, 28.0f, 0.5f, 1 },
    { 258.0f, 152.0f, 210.0f, 1.0f, 210.0f, 55.0f, -27.0f, 0.5f, 0 },
    { 258.0f, 33.0f, 210.0f, 120.0f, 210.0f, 120.0f, -147.0f, 0.5f, 0 },
    { 259.0f, 33.0f, 210.0f, 1.0f, 210.0f, 320.0f, -467.0f, 0.5f, 0 },
    { 258.0f, 3.0f, 210.0f, 32.0f, 210.0f, 32.0f, -499.0f, 0.5f, 0 },
};

static const struct hourglass_cell outline_cells[] = {
    { 3.0f, 359.0f, 250.0f, 54.0f, 250.0f, 54.0f, 466.0f, 1.0f, 0 },
    { 3.0f, 359.0f, 250.0f, 1.0f, 250.0f, 302.0f, 164.0f, 1.0f, 0 },
    { 3.0f, 211.0f, 250.0f, 148.0f, 250.0f, 148.0f, 16.0f, 1.0f, 0 },
    { 3.0f, 210.0f, 250.0f, 1.0f, 250.0f, 32.0f, -16.0f, 1.0f, 0 },
    { 3.0f, 79.0f, 250.0f, 132.0f, 250.0f, 132.0f, -148.0f, 1.0f, 0 },
    { 3.0f, 82.0f, 250.0f, 1.0f, 250.0f, 294.0f, -442.0f, 1.0f, 0 },
    { 3.0f, 2.0f, 250.0f, 80.0f, 250.0f, 80.0f, -522.0f, 1.0f, 0 },
};

static const float top_sand_heights[HOURGLASS_LEVEL_COUNT] = { 0.0f, 0.0f, 0.0f, 70.0f, 140.0f, 210.0f };
static const float bottom_sand_heights[HOURGLASS_LEVEL_COUNT] = { 280.0f, 245.0f, 210.0f, 140.0f, 70.0f, 0.0f };
static const float stream_end_starts[HOURGLASS_LEVEL_COUNT] = { 0.0f, 135.0f, 160.0f, 160.0f, 230.0f, 300.0f };
static const float stream_end_lengths[HOURGLASS_LEVEL_COUNT] = { 0.0f, 15.0f, 25.0f, 100.0f, 100.0f, 100.0f };

static const struct script_tables *tables;
static struct playing_clip playing[PLAYING_CLIP_MAX];
static struct script_hud_view hud;
static float stream_phase;
static int whole_stream_ticks;

static void advance_tap_balloons(void);
static int the_picture_is_covered(void);

static void script_ui_view_clear(void)
{
    memset(playing, 0, sizeof(playing));
    memset(tap_balloons, 0, sizeof(tap_balloons));
    memset(&hud, 0, sizeof(hud));
    stream_phase = 0.0f;
    whole_stream_ticks = 0;
    start_press_ticks = 0;
}

void script_ui_view_stop_clips(void)
{
    memset(playing, 0, sizeof(playing));
}

void script_ui_view_start(const struct script_tables *new_tables)
{
    tables = new_tables;
    script_ui_view_clear();
}

void script_ui_view_set_death_card_line(int place, int clock)
{
    death_card_place = place;
    death_card_clock = clock;
}

void script_ui_view_clip_started(const char *name, int level_from, int level_to)
{
    const struct ui_clip *clip;
    int index;

    clip = tables != NULL ? ui_clips_find(&tables->ui_clips, name) : NULL;
    if (clip == NULL) {
        return;
    }
    for (index = 0; index < PLAYING_CLIP_MAX; index++) {
        if (playing[index].clip == NULL) {
            playing[index].clip = clip;
            playing[index].age_ticks = 0;
            playing[index].level_from = level_from;
            playing[index].level_to = level_to;
            playing[index].length_ticks = ui_clips_ticks(&tables->ui_clips, clip, level_from, level_to);
            playing[index].card_place = death_card_place;
            playing[index].card_clock = death_card_clock;
            return;
        }
    }
}

void script_ui_view_hud_changed(const struct script_hud_view *view)
{
    int distance;

    hud = *view;
    if (hud.phone_book_count == 0 || hud.phone_book_is_traced || phone_book_plates_is_loaded()) {
        return;
    }
    for (distance = 0; distance <= PHONE_BOOK_READ_REACH && distance * 2 <= hud.phone_book_count; distance++) {
        int before;
        int after;

        before = (hud.phone_book_cursor + hud.phone_book_count - distance) % hud.phone_book_count;
        after = (hud.phone_book_cursor + distance) % hud.phone_book_count;
        pause_people_read_phone_row(hud.phone_book_places[before], hud.phone_book_note_levels[before]);
        if (after != before) {
            pause_people_read_phone_row(hud.phone_book_places[after], hud.phone_book_note_levels[after]);
        }
    }
    if (hud.phone_book_next_level) {
        pause_people_read_phone_row(hud.phone_book_places[hud.phone_book_cursor], hud.phone_book_next_level);
    }
}

static int element_has_a_texture(const struct ui_element *element)
{
    return element->kind != UI_ELEMENT_CARD_PART && element->kind != UI_ELEMENT_FATE_METER && element->texture_name[0] != '\0' && strcmp(element->texture_name, UI_CLIP_NO_TEXTURE) != 0;
}

static void keep_every_clip_texture_resident(void)
{
    int index;

    if (tables == NULL) {
        return;
    }
    for (index = 0; index < tables->ui_clips.element_count; index++) {
        if (element_has_a_texture(&tables->ui_clips.elements[index])) {
            (void)texture_cache_use_or_start_loading(tables->ui_clips.elements[index].texture_name);
        }
    }
}

static void keep_the_interface_art_resident(void)
{
    static const char *const resident_textures[] = { CHOICE_TEXTURE, SIDE_LABEL_TEXTURE, REWIND_BUTTON_TEXTURE, REWIND_FAR_ROCKS_TEXTURE, REWIND_MID_ROCKS_TEXTURE, REWIND_NEAR_ROCKS_TEXTURE, TAP_ART_TEXTURE, NARRATION_ARROW_TEXTURE, PILL_SHEET_TEXTURE };
    size_t index;

    for (index = 0; index < sizeof(resident_textures) / sizeof(resident_textures[0]); index++) {
        (void)texture_cache_use_or_start_loading(resident_textures[index]);
    }
    (void)texture_cache_use_or_start_loading(texture_cache_sharp_art_is_on() ? WHOLE_PILL_TEXTURE : PILL_ART_TEXTURE);
    (void)texture_cache_use_or_start_loading(texture_cache_sharp_art_is_on() ? WHOLE_HOURGLASS_TEXTURE : HOURGLASS_TEXTURE);
    if (texture_cache_sharp_art_is_on()) {
        (void)texture_cache_use_or_start_loading(NATIVE_TAP_TEXTURE);
    }
    keep_every_clip_texture_resident();
}

void script_ui_view_advance(void)
{
    int index;

    arrow_age_ticks = arrow_age_ticks + 1;
    if (start_press_ticks > 0) {
        start_press_ticks = start_press_ticks - 1;
    }
    keep_the_interface_art_resident();
    advance_tap_balloons();
    for (index = 0; index < PLAYING_CLIP_MAX; index++) {
        if (playing[index].clip != NULL) {
            playing[index].age_ticks = playing[index].age_ticks + 1;
            if (playing[index].age_ticks > playing[index].length_ticks) {
                playing[index].clip = NULL;
            }
        }
    }
    if (hud.world_is_running) {
        whole_stream_ticks = (whole_stream_ticks + 1) % (WHOLE_HOURGLASS_STREAM_FRAMES * WHOLE_HOURGLASS_STREAM_TICKS);
        stream_phase = stream_phase + HOURGLASS_STREAM_UNITS_PER_TICK;
        if (stream_phase >= HOURGLASS_STREAM_SPACING) {
            stream_phase = stream_phase - HOURGLASS_STREAM_SPACING;
        }
    } else {
        stream_phase = 0.0f;
    }
}

static const struct cached_texture *ready_texture(const char *name)
{
    const struct cached_texture *texture;

    texture = texture_cache_use_or_start_loading(name);
    return texture != NULL && texture->state == CACHED_TEXTURE_READY ? texture : NULL;
}

static struct renderer_rect whole_texture(void)
{
    struct renderer_rect area;

    area.x = 0.0f;
    area.y = 0.0f;
    area.width = 1.0f;
    area.height = 1.0f;
    return area;
}

static struct renderer_rect centered_area(float x, float y, float width, float height)
{
    struct renderer_rect area;

    area.x = x - width / 2.0f;
    area.y = y - height / 2.0f;
    area.width = width;
    area.height = height;
    return area;
}

static void draw_turned_sprite(renderer_texture texture, float x, float y, float width, float height, float degrees, struct renderer_color tint)
{
    float along_x;
    float along_y;

    along_x = cosf(degrees * DEGREES_TO_RADIANS) * width / 2.0f;
    along_y = sinf(degrees * DEGREES_TO_RADIANS) * width / 2.0f;
    renderer_draw_beam(texture, x - along_x, y - along_y, x + along_x, y + along_y, height / 2.0f, tint);
}

static void draw_stretched_cell(const struct cached_texture *texture, const struct hourglass_cell *cell, float center_x, float center_y, float scale, struct renderer_color tint)
{
    struct renderer_rect area;
    struct renderer_rect part;

    area.x = center_x - cell->gui_width * scale / 2.0f;
    area.y = center_y + cell->gui_top * scale;
    area.width = cell->gui_width * scale;
    area.height = cell->gui_height * scale;
    part.x = cell->x / HOURGLASS_TEXTURE_WIDTH;
    part.width = cell->width / HOURGLASS_TEXTURE_WIDTH;
    part.y = (cell->flips_y ? cell->y + cell->height : cell->y) / HOURGLASS_TEXTURE_HEIGHT;
    part.height = (cell->flips_y ? -cell->height : cell->height) / HOURGLASS_TEXTURE_HEIGHT;
    tint.alpha = tint.alpha * cell->alpha;
    renderer_draw_sprite(texture->texture, area, part, tint);
}

static float lerp(float from, float to, float progress)
{
    return from + (to - from) * progress;
}

static int clamped_level(int level)
{
    if (level < 0) {
        return 0;
    }
    return level >= HOURGLASS_LEVEL_COUNT ? HOURGLASS_LEVEL_COUNT - 1 : level;
}

static void draw_sand_part(const struct cached_texture *texture, float cell_x, float cell_y, float cell_height, float gui_top, float gui_height, float center_x, float center_y, float scale, struct renderer_color tint)
{
    struct hourglass_cell cell;

    cell.x = cell_x;
    cell.y = cell_y;
    cell.width = 206.0f;
    cell.height = cell_height;
    cell.gui_width = 206.0f;
    cell.gui_height = gui_height;
    cell.gui_top = gui_top;
    cell.alpha = 1.0f;
    cell.flips_y = 0;
    draw_stretched_cell(texture, &cell, center_x, center_y, scale, tint);
}

static float stream_opacity(float gui_y, float end_start, float end_length)
{
    if (gui_y < HOURGLASS_STREAM_TOP || gui_y > end_start + end_length) {
        return 0.0f;
    }
    if (gui_y < HOURGLASS_STREAM_FADE_END) {
        return (gui_y - HOURGLASS_STREAM_TOP) / (HOURGLASS_STREAM_FADE_END - HOURGLASS_STREAM_TOP);
    }
    if (gui_y > end_start && end_length > 0.0f) {
        return 1.0f - (gui_y - end_start) / end_length;
    }
    return 1.0f;
}

static void draw_stream(const struct cached_texture *texture, float center_x, float center_y, float scale, float end_start, float end_length, float phase, struct renderer_color tint)
{
    float strip_height;
    int strip;

    strip_height = (end_start + end_length - HOURGLASS_STREAM_TOP) / (float)HOURGLASS_STREAM_STRIP_COUNT;
    for (strip = 0; strip < HOURGLASS_STREAM_STRIP_COUNT; strip++) {
        struct renderer_rect area;
        struct renderer_rect part;
        struct renderer_color strip_tint;
        float gui_y;
        float along;

        gui_y = HOURGLASS_STREAM_TOP + (float)strip * strip_height;
        along = fmodf(gui_y - phase + HOURGLASS_STREAM_SPACING * 4.0f, HOURGLASS_STREAM_SPACING);
        area.x = center_x - HOURGLASS_STREAM_WIDTH * scale / 2.0f;
        area.y = center_y + gui_y * scale;
        area.width = HOURGLASS_STREAM_WIDTH * scale;
        area.height = strip_height * scale;
        part.x = 434.0f / HOURGLASS_TEXTURE_WIDTH;
        part.width = 36.0f / HOURGLASS_TEXTURE_WIDTH;
        part.y = (470.0f + along / HOURGLASS_STREAM_HEIGHT * 552.0f) / HOURGLASS_TEXTURE_HEIGHT;
        part.height = (strip_height / HOURGLASS_STREAM_HEIGHT * 552.0f) / HOURGLASS_TEXTURE_HEIGHT;
        strip_tint = tint;
        strip_tint.alpha = tint.alpha * stream_opacity(gui_y + strip_height / 2.0f, end_start, end_length);
        if (strip_tint.alpha > 0.0f) {
            renderer_draw_sprite(texture->texture, area, part, strip_tint);
        }
    }
}

static void draw_whole_hourglass_part(const struct cached_texture *texture, float cell_x, float cell_y, float width, float height, float x, float y, float center_x, float center_y, float scale, struct renderer_color tint)
{
    struct renderer_rect area;
    struct renderer_rect part;

    area.x = center_x + (x - WHOLE_HOURGLASS_CELL_WIDTH / 2.0f) * scale;
    area.y = center_y + (y - WHOLE_HOURGLASS_CELL_HEIGHT / 2.0f) * scale;
    area.width = width * scale;
    area.height = height * scale;
    part.x = cell_x / WHOLE_HOURGLASS_ATLAS_WIDTH;
    part.y = cell_y / WHOLE_HOURGLASS_ATLAS_HEIGHT;
    part.width = width / WHOLE_HOURGLASS_ATLAS_WIDTH;
    part.height = height / WHOLE_HOURGLASS_ATLAS_HEIGHT;
    renderer_draw_sprite(texture->texture, area, part, tint);
}

static void draw_whole_hourglass_cell(const struct cached_texture *texture, int cell, float center_x, float center_y, float scale, struct renderer_color tint)
{
    draw_whole_hourglass_part(texture, (float)cell * WHOLE_HOURGLASS_CELL_WIDTH, 0.0f, WHOLE_HOURGLASS_CELL_WIDTH, WHOLE_HOURGLASS_CELL_HEIGHT, 0.0f, 0.0f, center_x, center_y, scale, tint);
}

//* func_02041220 stacks the glass, the stream and the sand, and func_02057fa4 has frames between two levels
static void draw_whole_hourglass(float center_x, float center_y, float scale, float level, struct renderer_color tint)
{
    const struct cached_texture *texture;
    int quarters;
    int whole_level;

    texture = ready_texture(WHOLE_HOURGLASS_TEXTURE);
    if (texture == NULL || tint.alpha <= 0.0f) {
        return;
    }
    scale = scale * WHOLE_HOURGLASS_PIXELS;
    quarters = (int)(level * (float)WHOLE_HOURGLASS_QUARTERS + 0.5f) - WHOLE_HOURGLASS_FALLING_LEVEL * WHOLE_HOURGLASS_QUARTERS;
    if (quarters > 0 && quarters % WHOLE_HOURGLASS_QUARTERS != 0) {
        draw_whole_hourglass_cell(texture, WHOLE_HOURGLASS_FIRST_FALLING + quarters - 1 - quarters / WHOLE_HOURGLASS_QUARTERS, center_x, center_y, scale, tint);
        return;
    }
    whole_level = (int)(level + 0.5f);
    draw_whole_hourglass_cell(texture, 0, center_x, center_y, scale, tint);
    if (whole_level > 0) {
        draw_whole_hourglass_part(texture, (float)(whole_stream_ticks / WHOLE_HOURGLASS_STREAM_TICKS) * WHOLE_HOURGLASS_STREAM_WIDTH, WHOLE_HOURGLASS_CELL_HEIGHT, WHOLE_HOURGLASS_STREAM_WIDTH, WHOLE_HOURGLASS_STREAM_HEIGHT, WHOLE_HOURGLASS_STREAM_X, WHOLE_HOURGLASS_STREAM_Y, center_x, center_y, scale, tint);
    }
    draw_whole_hourglass_cell(texture, WHOLE_HOURGLASS_FIRST_SAND + whole_level, center_x, center_y, scale, tint);
}

static void draw_hourglass(float center_x, float center_y, float scale, int level_from, int level_to, float progress, float phase, struct renderer_color tint)
{
    const struct cached_texture *texture;
    float top_height;
    float bottom_height;
    float end_start;
    float end_length;
    float funnel_clip;
    unsigned int index;

    level_from = clamped_level(level_from);
    level_to = clamped_level(level_to);
    if (texture_cache_sharp_art_is_on()) {
        draw_whole_hourglass(center_x, center_y, scale, lerp((float)level_from, (float)level_to, progress), tint);
        return;
    }
    texture = ready_texture(HOURGLASS_TEXTURE);
    if (texture == NULL || tint.alpha <= 0.0f) {
        return;
    }
    top_height = lerp(top_sand_heights[level_from], top_sand_heights[level_to], progress);
    bottom_height = lerp(bottom_sand_heights[level_from], bottom_sand_heights[level_to], progress);
    end_start = lerp(stream_end_starts[level_from], stream_end_starts[level_to], progress);
    end_length = lerp(stream_end_lengths[level_from], stream_end_lengths[level_to], progress);
    funnel_clip = lerp(level_from <= HOURGLASS_LAST_LEVEL ? HOURGLASS_FUNNEL_CLIP_AT_LAST : 0.0f, level_to <= HOURGLASS_LAST_LEVEL ? HOURGLASS_FUNNEL_CLIP_AT_LAST : 0.0f, progress);
    for (index = 0; index < sizeof(glass_cells) / sizeof(glass_cells[0]); index++) {
        draw_stretched_cell(texture, &glass_cells[index], center_x, center_y, scale, tint);
    }
    if (level_from > 0 || level_to > 0) {
        draw_stream(texture, center_x, center_y, scale, end_start, end_length, phase, tint);
    }
    draw_sand_part(texture, 259.0f, 434.0f, 32.0f, HOURGLASS_BOTTOM_BOTTOM_EDGE, 32.0f, center_x, center_y, scale, tint);
    draw_sand_part(texture, 259.0f, 433.0f, 1.0f, HOURGLASS_BOTTOM_BOTTOM_EDGE - bottom_height, bottom_height, center_x, center_y, scale, tint);
    draw_sand_part(texture, 259.0f, 365.0f, 68.0f, HOURGLASS_BOTTOM_BOTTOM_EDGE - bottom_height - 68.0f, 68.0f, center_x, center_y, scale, tint);
    if (level_from > 0 || level_to > 0) {
        draw_sand_part(texture, 259.0f, 193.0f + funnel_clip, HOURGLASS_FUNNEL_HEIGHT - funnel_clip, HOURGLASS_TOP_BOTTOM_EDGE + funnel_clip, HOURGLASS_FUNNEL_HEIGHT - funnel_clip, center_x, center_y, scale, tint);
    }
    if (top_height > 0.0f) {
        draw_sand_part(texture, 259.0f, 193.0f, 1.0f, HOURGLASS_TOP_BOTTOM_EDGE - top_height, top_height, center_x, center_y, scale, tint);
        draw_sand_part(texture, 259.0f, 159.0f, 36.0f, HOURGLASS_TOP_BOTTOM_EDGE - top_height - 36.0f, 36.0f, center_x, center_y, scale, tint);
    }
    for (index = 0; index < sizeof(outline_cells) / sizeof(outline_cells[0]); index++) {
        draw_stretched_cell(texture, &outline_cells[index], center_x, center_y, scale, tint);
    }
}

static void draw_band(float scale_y, struct renderer_color color)
{
    struct renderer_rect area;
    int stripe;

    area.x = 0.0f;
    area.width = (float)RENDERER_WIDTH;
    area.y = BAND_CENTER_Y - 112.0f * scale_y;
    area.height = 23.0f * scale_y;
    renderer_draw_filled_rect(area, color);
    for (stripe = 0; stripe < BAND_STRIPE_COUNT; stripe++) {
        area.y = BAND_CENTER_Y + scale_y * (-84.5f + 6.0f * (float)stripe) - 1.5f * scale_y;
        area.height = 3.0f * scale_y;
        renderer_draw_filled_rect(area, color);
    }
    area.y = BAND_CENTER_Y + 88.0f * scale_y;
    area.height = 23.0f * scale_y;
    renderer_draw_filled_rect(area, color);
}

static float window_opacity(float x, float window_start)
{
    if (x < window_start - REVEAL_RAMP_WIDTH || x > window_start + REVEAL_RAMP_WIDTH * 2.0f) {
        return 0.0f;
    }
    if (x < window_start) {
        return (x - (window_start - REVEAL_RAMP_WIDTH)) / REVEAL_RAMP_WIDTH;
    }
    if (x > window_start + REVEAL_RAMP_WIDTH) {
        return 1.0f - (x - (window_start + REVEAL_RAMP_WIDTH)) / REVEAL_RAMP_WIDTH;
    }
    return 1.0f;
}

static void draw_reveal(const struct cached_texture *texture, float x, float y, float width, float height, float window_start, float alpha)
{
    int strip;

    for (strip = 0; strip < REVEAL_STRIP_COUNT; strip++) {
        struct renderer_rect area;
        struct renderer_rect part;
        struct renderer_color tint;
        float fraction;
        float step;

        step = 1.0f / (float)REVEAL_STRIP_COUNT;
        fraction = (float)strip * step;
        area.x = x - width / 2.0f + fraction * width;
        area.y = y - height / 2.0f;
        area.width = step * width;
        area.height = height;
        part.x = fraction;
        part.y = 0.0f;
        part.width = step;
        part.height = 1.0f;
        tint = white;
        tint.alpha = alpha * window_opacity(area.x + area.width / 2.0f, window_start);
        if (tint.alpha > 0.0f) {
            renderer_draw_sprite(texture->texture, area, part, tint);
        }
    }
}

//* the label for each place number op 0x75 can set, from data_0209b7b4
static int death_card_place_label(int place)
{
    static const unsigned char labels[] = { 0, 0, 2, 3, 0, 9, 0, 0, 0, 0, 0, 0, 5, 0, 0, 1, 0, 0, 6, 0, 0, 7, 4, 8, 8 };

    return place >= 0 && place < (int)sizeof(labels) ? labels[place] : 0;
}

//* native writes 12 for the hour at midnight and noon and leaves a leading zero out, func_02047bc8 and func_02047e88
static int name_card_part(const char *part, const struct playing_clip *clip, char *name, size_t name_size)
{
    static const char *const digit_parts[] = { "hour_tens", "hour_units", "minute_tens", "minute_units" };
    static const int digit_steps[] = { 1000, 100, 10, 1 };
    int clock;
    int is_afternoon;
    int digit;
    size_t index;

    clock = clip->card_clock;
    is_afternoon = clock >= DEATH_CARD_NOON;
    if (is_afternoon) {
        clock = clock - DEATH_CARD_NOON;
    }
    if (clock < DEATH_CARD_ONE_HOUR) {
        clock = clock + DEATH_CARD_NOON;
    }
    if (strcmp(part, "place") == 0) {
        snprintf(name, name_size, "card_place_%d", death_card_place_label(clip->card_place));
        return 1;
    }
    if (strcmp(part, "meridiem") == 0) {
        snprintf(name, name_size, "%s", is_afternoon ? "card_pm" : "card_am");
        return 1;
    }
    for (index = 0; index < sizeof(digit_parts) / sizeof(digit_parts[0]); index++) {
        if (strcmp(part, digit_parts[index]) == 0) {
            digit = clock / digit_steps[index] % 10;
            snprintf(name, name_size, "card_digit_%d", digit);
            return index > 0 || digit > 0;
        }
    }
    return 0;
}

//* native func_0204776c sets both hands from the clock once, and nothing turns them after
static float card_hand_turn(const char *hand, int clock)
{
    float minutes;

    minutes = (float)(clock % DEATH_CARD_ONE_HOUR);
    if (strcmp(hand, CARD_MINUTE_HAND) == 0) {
        return minutes * 6.0f;
    }
    return (float)(clock / DEATH_CARD_ONE_HOUR % 12) * 30.0f + minutes * 0.5f;
}

static int draw_element(const struct ui_element *element, const struct playing_clip *clip, float frame, float opacity)
{
    const struct ui_clips *clips;
    struct renderer_color tint;
    const struct cached_texture *texture;
    const char *texture_name;
    char card_part_name[ASSET_NAME_MAX];
    float x;
    float y;
    float width;
    float height;
    float rotation;

    clips = &tables->ui_clips;
    tint.red = element->red;
    tint.green = element->green;
    tint.blue = element->blue;
    tint.alpha = opacity * ui_element_value(clips, element, UI_PROP_ALPHA, frame, 1.0f);
    texture_name = element->texture_name;
    if (element->kind == UI_ELEMENT_CARD_PART) {
        if (!name_card_part(element->texture_name, clip, card_part_name, sizeof(card_part_name))) {
            return 0;
        }
        texture_name = card_part_name;
        (void)texture_cache_use_or_start_loading(texture_name);
    }
    if (tint.alpha <= 0.0f) {
        return 0;
    }
    x = ui_element_value(clips, element, UI_PROP_X, frame, 0.0f);
    y = ui_element_value(clips, element, UI_PROP_Y, frame, 0.0f);
    width = ui_element_value(clips, element, UI_PROP_WIDTH, frame, 0.0f);
    height = ui_element_value(clips, element, UI_PROP_HEIGHT, frame, 0.0f);
    rotation = ui_element_value(clips, element, UI_PROP_ROTATION, frame, 0.0f);
    if (element->kind == UI_ELEMENT_CARD_HAND) {
        float reach;

        reach = ui_element_value(clips, element, UI_PROP_WINDOW, frame, 0.0f);
        rotation = card_hand_turn(element->texture_name, clip->card_clock);
        x = x + reach * sinf(rotation * DEGREES_TO_RADIANS);
        y = y - reach * cosf(rotation * DEGREES_TO_RADIANS);
    }
    switch (element->kind) {
    case UI_ELEMENT_RECT:
        renderer_draw_filled_rect(centered_area(x, y, width, height), tint);
        break;
    case UI_ELEMENT_BAND:
        draw_band(height, tint);
        break;
    case UI_ELEMENT_HOURGLASS:
        draw_hourglass(x, y, width, clip->level_from, clip->level_to, ui_element_value(clips, element, UI_PROP_WINDOW, frame, 1.0f), 0.0f, tint);
        break;
    case UI_ELEMENT_REVEAL:
        texture = ready_texture(element->texture_name);
        if (texture == NULL) {
            return 0;
        }
        draw_reveal(texture, x, y, width, height, ui_element_value(clips, element, UI_PROP_WINDOW, frame, 0.0f), tint.alpha);
        break;
    default:
        texture = ready_texture(texture_name);
        if (texture == NULL) {
            return 0;
        }
        if (rotation != 0.0f) {
            draw_turned_sprite(texture->texture, x, y, width, height, rotation, tint);
        } else {
            renderer_draw_sprite(texture->texture, centered_area(x, y, width, height), whole_texture(), tint);
        }
        break;
    }
    return 1;
}

static int draw_fate_meter(const struct ui_element *element, const struct playing_clip *clip, float frame)
{
    const struct ui_clip *movie;
    struct fate_meter_look look;
    int drawn;
    int index;

    movie = ui_clips_find(&tables->ui_clips, element->texture_name);
    look = fate_meter_look_at(clip->level_from, clip->level_to, (int)(frame - ui_element_value(&tables->ui_clips, element, UI_PROP_WINDOW, frame, 0.0f)));
    drawn = 0;
    if (movie == NULL || look.alpha <= 0.0f) {
        return 0;
    }
    for (index = 0; index < movie->element_count; index++) {
        drawn = drawn + draw_element(&tables->ui_clips.elements[movie->first_element + index], clip, (float)look.movie_frame, look.alpha);
    }
    return drawn;
}

static int draw_clip_element(const struct ui_element *element, const struct playing_clip *clip)
{
    float frame;

    //* native func_0202d06c draws a movie's first frame on the tick it starts, and the PC countdown opens on its half size hourglass
    frame = (float)(clip->age_ticks - 1);
    return element->kind == UI_ELEMENT_FATE_METER ? draw_fate_meter(element, clip, frame) : draw_element(element, clip, frame, 1.0f);
}

static void draw_side_hud(void)
{
    const struct scene_stage *stage;
    const struct cached_texture *label;
    struct renderer_color tint;
    float cover;
    float dim;

    stage = scene_stage_view();
    cover = stage->card_texture[0] != '\0' ? stage->fade_amount : scene_stage_cover_amount();
    cover = 1.0f - (1.0f - cover) * (1.0f - script_view_clock_cover_amount());
    if (!hud.side_is_on || hud.swirl_is_on || cover >= 1.0f) {
        return;
    }
    dim = hud.world_is_running ? 1.0f : SIDE_DIM;
    tint.red = dim;
    tint.green = dim;
    tint.blue = dim;
    tint.alpha = 1.0f - cover;
    label = ready_texture(SIDE_LABEL_TEXTURE);
    if (label != NULL) {
        draw_turned_sprite(label->texture, SIDE_LABEL_X, SIDE_LABEL_Y, SIDE_LABEL_LENGTH, SIDE_LABEL_THICKNESS, SIDE_LABEL_ROTATION, tint);
    }
    if (hud.side_hourglass_is_out && stage->card_texture[0] == '\0') {
        draw_hourglass(SIDE_HOURGLASS_X, SIDE_HOURGLASS_Y, SIDE_HOURGLASS_SCALE, hud.fate_level, hud.fate_level, 1.0f, stream_phase, tint);
    }
}

static void draw_rock_layer(const char *name, float pixels_per_tick, float alpha)
{
    const struct cached_texture *rocks;
    struct renderer_rect area;
    struct renderer_color tint;
    float scroll;

    rocks = ready_texture(name);
    if (rocks == NULL) {
        return;
    }
    scroll = fmodf((float)hud.rewind_select_ticks * pixels_per_tick, REWIND_ROCK_HEIGHT);
    tint = white;
    tint.alpha = alpha;
    area.x = REWIND_ROCK_X;
    area.width = REWIND_ROCK_WIDTH;
    area.height = REWIND_ROCK_HEIGHT;
    area.y = -scroll;
    renderer_draw_sprite(rocks->texture, area, whole_texture(), tint);
    area.y = area.y + REWIND_ROCK_HEIGHT;
    renderer_draw_sprite(rocks->texture, area, whole_texture(), tint);
}

static void draw_slice(const struct cached_texture *art, float x, float y, float width, float height, float u, float v, float cell_width, float cell_height, struct renderer_color tint)
{
    struct renderer_rect area;
    struct renderer_rect part;

    area.x = x;
    area.y = y;
    area.width = width;
    area.height = height;
    part.x = u;
    part.y = v;
    part.width = cell_width;
    part.height = cell_height;
    renderer_draw_sprite(art->texture, area, part, tint);
}

//* measured on PC, straight down for half the period and straight back up
static float pulse_brightness(int ticks, int period, float depth)
{
    int from_the_top;

    from_the_top = ticks % period;
    if (from_the_top > period / 2) {
        from_the_top = period - from_the_top;
    }
    return 1.0f - depth * (float)from_the_top / (float)(period / 2);
}

static void draw_select_button(float x, float y, float alpha, float brightness)
{
    const struct cached_texture *art;
    struct renderer_color tint;
    float corner;
    float inner;
    float far_x;
    float far_y;

    art = ready_texture(REWIND_BUTTON_TEXTURE);
    if (art == NULL) {
        return;
    }
    tint.red = brightness;
    tint.green = brightness;
    tint.blue = brightness;
    tint.alpha = alpha;
    corner = REWIND_BUTTON_CORNER;
    inner = REWIND_BUTTON_CORNER_UV;
    far_x = x + REWIND_BUTTON_WIDTH - corner;
    far_y = y + REWIND_BUTTON_HEIGHT - corner;
    draw_slice(art, x, y, corner, corner, 0.0f, 0.0f, inner, inner, tint);
    draw_slice(art, x + corner, y, REWIND_BUTTON_WIDTH - corner * 2.0f, corner, inner, 0.0f, 1.0f - inner * 2.0f, inner, tint);
    draw_slice(art, far_x, y, corner, corner, 1.0f - inner, 0.0f, inner, inner, tint);
    draw_slice(art, x, y + corner, corner, REWIND_BUTTON_HEIGHT - corner * 2.0f, 0.0f, inner, inner, 1.0f - inner * 2.0f, tint);
    draw_slice(art, x + corner, y + corner, REWIND_BUTTON_WIDTH - corner * 2.0f, REWIND_BUTTON_HEIGHT - corner * 2.0f, inner, inner, 1.0f - inner * 2.0f, 1.0f - inner * 2.0f, tint);
    draw_slice(art, far_x, y + corner, corner, REWIND_BUTTON_HEIGHT - corner * 2.0f, 1.0f - inner, inner, inner, 1.0f - inner * 2.0f, tint);
    draw_slice(art, x, far_y, corner, corner, 0.0f, 1.0f - inner, inner, inner, tint);
    draw_slice(art, x + corner, far_y, REWIND_BUTTON_WIDTH - corner * 2.0f, corner, inner, 1.0f - inner, 1.0f - inner * 2.0f, inner, tint);
    draw_slice(art, far_x, far_y, corner, corner, 1.0f - inner, 1.0f - inner, inner, inner, tint);
}

static void draw_rewind_select(void)
{
    const struct cached_texture *sheet;
    struct renderer_rect area;
    struct renderer_color tint;
    float alpha;
    float slide;
    float brightness;
    float button_x;
    int is_pressed;

    if (hud.rewind_select_ticks == 0) {
        return;
    }
    alpha = 1.0f;
    brightness = pulse_brightness(hud.rewind_select_ticks + REWIND_PULSE_PHASE_SHIFT, REWIND_PULSE_PERIOD, REWIND_PULSE_DEPTH);
    is_pressed = hud.rewind_press_ticks > 0 && hud.rewind_press_ticks < REWIND_PRESS_FLASH_TICKS;
    if (hud.rewind_press_ticks > 0) {
        brightness = 1.0f;
        alpha = 1.0f - (float)hud.rewind_press_ticks / (float)REWIND_PRESS_FADE_TICKS;
        if (alpha < 0.0f) {
            alpha = 0.0f;
        }
    }
    draw_rock_layer(REWIND_FAR_ROCKS_TEXTURE, REWIND_FAR_SPEED, alpha);
    draw_rock_layer(REWIND_MID_ROCKS_TEXTURE, REWIND_MID_SPEED, alpha);
    draw_rock_layer(REWIND_NEAR_ROCKS_TEXTURE, REWIND_NEAR_SPEED, alpha);
    slide = 1.0f - (float)hud.rewind_select_ticks / (float)SCRIPT_REWIND_SLIDE_TICKS;
    if (slide < 0.0f) {
        slide = 0.0f;
    }
    button_x = REWIND_BUTTON_X + slide * REWIND_SLIDE_PIXELS;
    if (texture_cache_sharp_art_is_on()) {
        const struct cached_texture *whole;
        struct renderer_rect part;

        whole = ready_texture(WHOLE_REWIND_TEXTURE);
        if (whole == NULL) {
            return;
        }
        area.width = WHOLE_REWIND_CELL_WIDTH;
        area.height = WHOLE_REWIND_CELL_HEIGHT;
        area.x = button_x + (REWIND_BUTTON_WIDTH - area.width) / 2.0f;
        area.y = REWIND_BUTTON_Y + (REWIND_BUTTON_HEIGHT - area.height) / 2.0f;
        part.x = 0.0f;
        part.y = is_pressed ? 1.0f / WHOLE_REWIND_STATES : 0.0f;
        part.width = 1.0f;
        part.height = 1.0f / WHOLE_REWIND_STATES;
        tint = white;
        tint.alpha = alpha;
        renderer_draw_sprite(whole->texture, area, part, tint);
        return;
    }
    draw_select_button(button_x, REWIND_BUTTON_Y, alpha, brightness);
    sheet = ready_texture(PILL_SHEET_TEXTURE);
    if (sheet != NULL) {
        struct renderer_rect part;

        area.x = button_x + (REWIND_BUTTON_WIDTH - REWIND_LABEL_WIDTH) / 2.0f;
        area.y = REWIND_BUTTON_Y + (REWIND_BUTTON_HEIGHT - REWIND_LABEL_HEIGHT) / 2.0f;
        area.width = REWIND_LABEL_WIDTH;
        area.height = REWIND_LABEL_HEIGHT;
        part.x = 0.0f;
        part.y = REWIND_LABEL_SHEET_Y / PILL_SHEET_HEIGHT;
        part.width = REWIND_LABEL_SHEET_WIDTH / PILL_SHEET_WIDTH;
        part.height = REWIND_LABEL_SHEET_HEIGHT / PILL_SHEET_HEIGHT;
        tint = white;
        tint.alpha = alpha;
        renderer_draw_sprite(sheet->texture, area, part, tint);
    }
}

static void draw_tap_balloon_art(const struct cached_texture *art, float x, float y, float width, float height, float cell_x, float cell_y, float cell_width, float cell_height, struct renderer_color tint)
{
    draw_slice(art, x - width / 2.0f, y - height / 2.0f, width, height, cell_x / TAP_ART_WIDTH, cell_y / TAP_ART_HEIGHT, cell_width / TAP_ART_WIDTH, cell_height / TAP_ART_HEIGHT, tint);
}

static void tap_balloon_center(const struct tap_balloon *balloon, float *x, float *y)
{
    if (balloon->kind == SCRIPT_BALLOON_KIND_TAP_MARKS) {
        *x = TAP_MARKS_X;
        *y = TAP_MARKS_Y;
        return;
    }
    scene_view_world_to_screen(scene_stage_view(), balloon->anchor_x, balloon->anchor_y, x, y);
    if (balloon->kind == SCRIPT_BALLOON_KIND_TAP_HINT) {
        *y = *y - HINT_BALLOON_ABOVE_ANCHOR;
    }
}

static int is_flying(const struct tap_balloon *balloon)
{
    return (balloon->entry == SCRIPT_TAP_BALLOON_FLIES_FROM_THE_PILL || balloon->entry == SCRIPT_TAP_BALLOON_FLIES_FROM_THE_CORE) && balloon->flight_ticks < SCRIPT_TAP_BALLOON_FLIGHT_TICKS;
}

static int pictures_shown(const struct tap_balloon *balloon)
{
    int ticks;

    ticks = balloon->closing_ticks > 0 ? balloon->closing_ticks : balloon->age_ticks;
    return ticks > 0 ? ticks - 1 : 0;
}

static void start_of_the_flight(const struct tap_balloon *balloon, float *x, float *y)
{
    if (balloon->entry == SCRIPT_TAP_BALLOON_FLIES_FROM_THE_CORE) {
        scene_view_world_to_screen(scene_stage_view(), balloon->core_x, balloon->core_y, x, y);
        return;
    }
    *x = pill_layouts[SCRIPT_PILL_TRICK].x + pill_layouts[SCRIPT_PILL_TRICK].icon_x + TAP_START_ICON_FROM_MIDDLE;
    *y = pill_layouts[SCRIPT_PILL_TRICK].y + pill_layouts[SCRIPT_PILL_TRICK].icon_y + TAP_START_ICON_FROM_MIDDLE;
}

static void draw_start_art(const struct cached_texture *art, float x, float y, float size, float cell_x, float cell_y, float cell_size, float opacity)
{
    struct renderer_color tint;

    tint = white;
    tint.alpha = opacity;
    draw_slice(art, x - size / 2.0f, y - size / 2.0f, size, size, cell_x / TAP_START_ART_WIDTH, cell_y / TAP_START_ART_HEIGHT, cell_size / TAP_START_ART_WIDTH, cell_size / TAP_START_ART_HEIGHT, tint);
}

//* native func_02045a78 leaves a glow and a ring where the balloon takes off, sized from the PC video at 1315.8 s
static void draw_the_start_of_the_flight(const struct tap_balloon *balloon)
{
    const struct cached_texture *art;
    float ticks;
    float grown;
    float faded;
    float x;
    float y;

    art = ready_texture(TAP_START_ART_TEXTURE);
    if (art == NULL) {
        return;
    }
    ticks = (float)balloon->flight_ticks;
    grown = ticks < TAP_START_GROW_TICKS ? ticks / TAP_START_GROW_TICKS : 1.0f;
    faded = ticks > TAP_START_FADES_AT ? (ticks - TAP_START_FADES_AT) / ((float)SCRIPT_TAP_BALLOON_FLIGHT_TICKS - TAP_START_FADES_AT) : 0.0f;
    start_of_the_flight(balloon, &x, &y);
    draw_start_art(art, x, y, TAP_START_RING_SIZE * (0.5f + grown / 2.0f) + TAP_START_RING_GROWTH * faded, TAP_START_RING_CELL_X, TAP_START_RING_CELL_Y, TAP_START_RING_CELL_SIZE, grown * (1.0f - faded));
    draw_start_art(art, x, y, TAP_START_ORB_SIZE * grown, TAP_START_ORB_CELL_X, TAP_START_ORB_CELL_Y, TAP_START_ORB_CELL_SIZE, grown * (1.0f - faded));
}

static void place_in_flight(const struct tap_balloon *balloon, float *x, float *y)
{
    float start_x;
    float start_y;
    float along;

    start_of_the_flight(balloon, &start_x, &start_y);
    along = tap_balloon_share_of_the_flight(balloon->flight_ticks);
    *x = start_x + (TAP_MARKS_X - start_x) * along;
    *y = start_y + (TAP_MARKS_Y - start_y) * along;
}

//* native func_020451ec gives a balloon out of reach the color 0x10 of 0x1f, and the PC shows the same grey at 4693 s
static struct renderer_color tap_balloon_tint(const struct tap_balloon *balloon)
{
    struct renderer_color tint;

    tint = white;
    if (balloon->is_out_of_reach) {
        tint.red = OUT_OF_REACH_BRIGHTNESS;
        tint.green = OUT_OF_REACH_BRIGHTNESS;
        tint.blue = OUT_OF_REACH_BRIGHTNESS;
    }
    return tint;
}

static void draw_native_tap_picture(const struct cached_texture *sheet, const struct tap_balloon *balloon, float x, float y, struct tap_balloon_picture picture, float scale)
{
    float width;
    float height;
    int column;

    column = (balloon->kind == SCRIPT_BALLOON_KIND_TAP_MARKS ? 0 : NATIVE_TAP_DOTS_COLUMN) + (balloon->was_heard ? 1 : 0);
    width = NATIVE_TAP_COLUMN_PIXELS * VITA_PIXELS_PER_DS_PIXEL * scale;
    height = (float)picture.rows * VITA_PIXELS_PER_DS_PIXEL * scale;
    draw_slice(sheet, x - width / 2.0f, y - height / 2.0f, width, height, (float)column / NATIVE_TAP_COLUMNS, (float)picture.row / NATIVE_TAP_SHEET_HEIGHT, 1.0f / NATIVE_TAP_COLUMNS, (float)picture.rows / NATIVE_TAP_SHEET_HEIGHT, tap_balloon_tint(balloon));
}

static void draw_native_tap_balloon(const struct cached_texture *sheet, const struct tap_balloon *balloon)
{
    struct tap_balloon_picture picture;
    float x;
    float y;

    if (is_flying(balloon)) {
        place_in_flight(balloon, &x, &y);
        draw_native_tap_picture(sheet, balloon, x, y, tap_balloon_native_picture_in_flight(balloon->flight_ticks - 1), tap_balloon_native_scale_in_flight(balloon->flight_ticks));
        return;
    }
    tap_balloon_center(balloon, &x, &y);
    if (tap_balloon_native_picture(balloon->kind == SCRIPT_BALLOON_KIND_TAP_MARKS, balloon->closing_ticks > 0, pictures_shown(balloon), &picture)) {
        draw_native_tap_picture(sheet, balloon, x, y, picture, 1.0f);
    }
}

static void draw_tap_check(const struct cached_texture *art, const struct tap_balloon *balloon, float x, float y, float width_scale, float height_scale)
{
    if (balloon->was_heard) {
        draw_tap_balloon_art(art, x, y, TAP_CHECK_SIZE * width_scale, TAP_CHECK_SIZE * height_scale, TAP_CHECK_CELL_X, TAP_CHECK_CELL_Y, TAP_CHECK_CELL_SIZE, TAP_CHECK_CELL_SIZE, white);
    }
}

static void draw_tap_ink(const struct cached_texture *art, float x, float y, const struct tap_balloon_shape *shape, float opacity)
{
    struct renderer_color black;
    int index;

    memset(&black, 0, sizeof(black));
    black.alpha = opacity;
    for (index = -1; index <= 1 && shape->ink_width > 0.0f; index++) {
        if (shape->ink_is_crosses) {
            draw_tap_balloon_art(art, x + (float)index * shape->ink_gap, y, shape->ink_width, shape->ink_height, TAP_MARK_CELL_X, TAP_MARK_CELL_Y, TAP_MARK_CELL_SIZE, TAP_MARK_CELL_SIZE, black);
        } else {
            draw_tap_balloon_art(art, x + (float)index * shape->ink_gap, y, shape->ink_width, shape->ink_height, TAP_OVAL_CELL_X, TAP_OVAL_CELL_Y, TAP_OVAL_CELL_WIDTH, TAP_OVAL_CELL_HEIGHT, black);
        }
    }
}

static void draw_tap_glyph(const struct cached_texture *sheet, float x, float y, int shows_square, float opacity)
{
    struct renderer_rect glyph;
    struct renderer_rect part;
    struct renderer_color tint;

    glyph.x = x;
    glyph.y = y;
    glyph.width = TAP_GLYPH_SIZE;
    glyph.height = TAP_GLYPH_SIZE;
    part.x = (shows_square ? TAP_SQUARE_GLYPH_X : TAP_TRIANGLE_GLYPH_X) / PILL_SHEET_WIDTH;
    part.y = 0.0f;
    part.width = TAP_GLYPH_CELL / PILL_SHEET_WIDTH;
    part.height = TAP_GLYPH_CELL / PILL_SHEET_HEIGHT;
    tint = white;
    tint.alpha = opacity;
    renderer_draw_sprite(sheet->texture, glyph, part, tint);
}

static void draw_marks_balloon(const struct cached_texture *art, const struct cached_texture *sheet, const struct tap_balloon *balloon)
{
    struct tap_balloon_shape shape;
    float opacity;
    float size;
    float x;
    float y;

    if (is_flying(balloon)) {
        place_in_flight(balloon, &x, &y);
        size = TAP_FLIGHT_FULL_SIZE * tap_balloon_share_of_the_flight(balloon->flight_ticks);
        draw_tap_balloon_art(art, x, y, size, size, TAP_OVAL_CELL_X, TAP_OVAL_CELL_Y, TAP_OVAL_CELL_WIDTH, TAP_OVAL_CELL_HEIGHT, white);
        return;
    }
    tap_balloon_center(balloon, &x, &y);
    if (balloon->closing_ticks == 0) {
        shape = tap_balloon_marks_shape(pictures_shown(balloon));
    } else if (!tap_balloon_marks_closing_shape(pictures_shown(balloon), &shape)) {
        return;
    }
    draw_tap_balloon_art(art, x, y, shape.width, shape.height, TAP_OVAL_CELL_X, TAP_OVAL_CELL_Y, TAP_OVAL_CELL_WIDTH, TAP_OVAL_CELL_HEIGHT, white);
    //* the DS set has no glyph sheet, and its balloon picture already holds the dots
    if (sheet == NULL) {
        return;
    }
    draw_tap_ink(art, x, y, &shape, balloon->was_heard ? TAP_INK_UNDER_A_CHECK : 1.0f);
    draw_tap_check(art, balloon, x, y, shape.width / TAP_OVAL_WIDTH, shape.height / TAP_OVAL_HEIGHT);
    if (balloon->closing_ticks > 0 || balloon->age_ticks <= TAP_GLYPH_FADES_IN_AT) {
        return;
    }
    if (tap_balloon_marks_have_opened(pictures_shown(balloon))) {
        draw_tap_balloon_art(art, x + TAP_BUBBLE_RIGHT_OF_MIDDLE, y + TAP_BUBBLE_BELOW_MIDDLE, TAP_BUBBLE_SIZE, TAP_BUBBLE_SIZE, TAP_OVAL_CELL_X, TAP_OVAL_CELL_Y, TAP_OVAL_CELL_WIDTH, TAP_OVAL_CELL_HEIGHT, white);
    }
    opacity = (float)(balloon->age_ticks - TAP_GLYPH_FADES_IN_AT) / (float)TAP_GLYPH_FADE_TICKS;
    draw_tap_glyph(sheet, x + TAP_MARKS_GLYPH_RIGHT_OF_MIDDLE, y + TAP_MARKS_GLYPH_BELOW_MIDDLE, 1, opacity < 1.0f ? opacity : 1.0f);
}

static void draw_hint_mark(const struct cached_texture *sheet, float x, float y)
{
    struct renderer_rect glyph;
    struct renderer_rect part;

    glyph.x = x - HINT_MARK_LEFT_OF_MIDDLE - HINT_MARK_SIZE / 2.0f;
    glyph.y = y - TAP_DOTS_ABOVE_MIDDLE - HINT_MARK_SIZE / 2.0f;
    glyph.width = HINT_MARK_SIZE;
    glyph.height = HINT_MARK_SIZE;
    part.x = HINT_MARK_CELL_X / PILL_SHEET_WIDTH;
    part.y = HINT_MARK_CELL_Y / PILL_SHEET_HEIGHT;
    part.width = HINT_MARK_CELL_SIZE / PILL_SHEET_WIDTH;
    part.height = HINT_MARK_CELL_SIZE / PILL_SHEET_HEIGHT;
    renderer_draw_sprite(sheet->texture, glyph, part, white);
}

static void draw_dots_balloon(const struct cached_texture *art, const struct cached_texture *sheet, const struct tap_balloon *balloon)
{
    struct tap_balloon_shape dots;
    float width_scale;
    float height_scale;
    float x;
    float y;
    int is_a_hint;
    int is_closing;

    is_a_hint = balloon->kind == SCRIPT_BALLOON_KIND_TAP_HINT;
    is_closing = balloon->closing_ticks > 0;
    if (!is_closing) {
        tap_balloon_dots_scale(balloon->age_ticks, &width_scale, &height_scale);
    } else if (!tap_balloon_dots_closing_scale(pictures_shown(balloon), &width_scale, &height_scale)) {
        return;
    }
    tap_balloon_center(balloon, &x, &y);
    draw_tap_balloon_art(art, x, y, TAP_OVAL_WITH_TAIL_WIDTH * width_scale, TAP_OVAL_WITH_TAIL_HEIGHT * height_scale, TAP_OVAL_CELL_X, TAP_OVAL_CELL_Y, TAP_OVAL_CELL_WIDTH, TAP_OVAL_WITH_TAIL_CELL_HEIGHT, tap_balloon_tint(balloon));
    if (sheet == NULL || balloon->age_ticks < TAP_CONTENT_SHOWS_AT || (is_a_hint && is_closing)) {
        return;
    }
    if (is_a_hint) {
        draw_hint_mark(sheet, x, y);
    } else {
        dots.ink_is_crosses = 0;
        dots.ink_width = TAP_DOT_SIZE * width_scale;
        dots.ink_height = TAP_DOT_SIZE * height_scale;
        dots.ink_gap = TAP_DOT_SPACING * width_scale;
        if (!balloon->was_heard) {
            draw_tap_ink(art, x, y - TAP_DOTS_ABOVE_MIDDLE * height_scale, &dots, 1.0f);
        }
        draw_tap_check(art, balloon, x, y - TAP_DOTS_ABOVE_MIDDLE * height_scale, width_scale, height_scale);
    }
    if (!is_closing) {
        draw_tap_glyph(sheet, x + TAP_DOTS_GLYPH_RIGHT_OF_MIDDLE, y + TAP_DOTS_GLYPH_BELOW_MIDDLE, is_a_hint && balloon->tap_group == SCRIPT_TAP_GROUP_RIGHT, 1.0f);
    }
}

static void draw_tap_balloon(const struct tap_balloon *balloon)
{
    const struct cached_texture *native_sheet;
    const struct cached_texture *art;
    const struct cached_texture *sheet;

    if (is_flying(balloon)) {
        draw_the_start_of_the_flight(balloon);
    }
    //* native has no hint balloon, so the port's own keeps the plain picture
    native_sheet = texture_cache_sharp_art_is_on() && balloon->kind != SCRIPT_BALLOON_KIND_TAP_HINT ? ready_texture(NATIVE_TAP_TEXTURE) : NULL;
    if (native_sheet != NULL) {
        draw_native_tap_balloon(native_sheet, balloon);
        return;
    }
    art = ready_texture(TAP_ART_TEXTURE);
    if (art == NULL) {
        return;
    }
    sheet = ready_texture(PILL_SHEET_TEXTURE);
    if (balloon->kind == SCRIPT_BALLOON_KIND_TAP_MARKS) {
        draw_marks_balloon(art, sheet, balloon);
    } else {
        draw_dots_balloon(art, sheet, balloon);
    }
}

static void draw_tap_balloons(void)
{
    int index;

    if (hud.soul_view_is_on || !hud.tap_balloons_are_live || the_picture_is_covered()) {
        return;
    }
    for (index = 0; index < TAP_BALLOON_MAX; index++) {
        if (tap_balloons[index].is_open && (tap_balloons[index].age_ticks > 0 || tap_balloons[index].flight_ticks > 0)) {
            draw_tap_balloon(&tap_balloons[index]);
        }
    }
}

static int point_is_in_box(float x, float y, float left, float top, float width, float height)
{
    return x >= left - TOUCH_SLOP_PIXELS && x <= left + width + TOUCH_SLOP_PIXELS && y >= top - TOUCH_SLOP_PIXELS && y <= top + height + TOUCH_SLOP_PIXELS;
}

static int the_picture_is_covered(void)
{
    return hud.phone_book_is_up || scene_stage_view()->card_texture[0] != '\0' || scene_stage_cover_amount() >= 1.0f;
}

static const char *const question_lines[SCRIPT_QUESTION_KIND_COUNT] = {
    [SCRIPT_QUESTION_ROLLBACK] = "row.rollback_ask"
};

static void fill_the_question_dialog(struct pause_dialog *dialog)
{
    memset(dialog, 0, sizeof(*dialog));
    dialog->is_open = hud.question_is_up;
    if ((unsigned int)hud.question_kind < (unsigned int)SCRIPT_QUESTION_KIND_COUNT && question_lines[hud.question_kind] != NULL) {
        dialog->line_count = 1;
        dialog->lines[0] = question_lines[hud.question_kind];
    }
    dialog->option_count = QUESTION_OPTION_COUNT;
    dialog->options[SCRIPT_QUESTION_OPTION_YES] = "row.yes";
    dialog->options[SCRIPT_QUESTION_OPTION_NO] = "row.no";
    dialog->selected = hud.question_cursor;
}

int script_ui_view_question_option_at(float x, float y)
{
    struct pause_dialog dialog;
    int option;

    fill_the_question_dialog(&dialog);
    option = pause_dialog_option_at(&dialog, x, y);
    return option == PAUSE_DIALOG_NOTHING ? -1 : option;
}

static void draw_the_question(void)
{
    struct pause_dialog dialog;

    if (!hud.question_is_up || hud.picture_is_hidden) {
        return;
    }
    fill_the_question_dialog(&dialog);
    pause_dialog_draw(&dialog, 0.0f);
}

int script_ui_view_shows_swap(void)
{
    return hud.pills[SCRIPT_PILL_EXCHANGE].is_on_screen;
}

int script_ui_view_pill_at(float x, float y)
{
    int index;

    if (hud.is_hidden_for_movie || hud.picture_is_hidden || the_picture_is_covered()) {
        return -1;
    }
    for (index = 0; index < SCRIPT_PILL_COUNT; index++) {
        const struct script_pill_view *pill;

        pill = &hud.pills[index];
        if (pill->is_on_screen && pill->slide_step == SCRIPT_PILL_SLIDE_STEPS && !pill->is_pressed && point_is_in_box(x, y, pill_layouts[index].x, pill_layouts[index].y, pill_layouts[index].width, PILL_RING_HEIGHT)) {
            return index;
        }
    }
    return -1;
}

int script_ui_view_tap_balloon_kind_at(float x, float y)
{
    int index;

    if (hud.soul_view_is_on || !hud.tap_balloons_are_live || the_picture_is_covered()) {
        return 0;
    }
    for (index = 0; index < TAP_BALLOON_MAX; index++) {
        const struct tap_balloon *balloon;
        float center_x;
        float center_y;
        int is_hit;

        balloon = &tap_balloons[index];
        if (!balloon->is_open || balloon->closing_ticks > 0 || is_flying(balloon)) {
            continue;
        }
        tap_balloon_center(balloon, &center_x, &center_y);
        if (balloon->kind == SCRIPT_BALLOON_KIND_TAP_MARKS) {
            is_hit = point_is_in_box(x, y, center_x - TAP_OVAL_WIDTH / 2.0f, center_y - TAP_OVAL_HEIGHT / 2.0f, TAP_OVAL_WIDTH, TAP_OVAL_HEIGHT);
        } else {
            is_hit = point_is_in_box(x, y, center_x - TAP_OVAL_WITH_TAIL_WIDTH / 2.0f, center_y - TAP_OVAL_WITH_TAIL_HEIGHT / 2.0f, TAP_OVAL_WITH_TAIL_WIDTH, TAP_OVAL_ABOVE_TAIL_HEIGHT);
        }
        if (is_hit) {
            return balloon->kind;
        }
    }
    return 0;
}

int script_ui_view_rewind_button_is_at(float x, float y)
{
    return hud.rewind_select_ticks > 0 && point_is_in_box(x, y, REWIND_BUTTON_X, REWIND_BUTTON_Y, REWIND_BUTTON_WIDTH, REWIND_BUTTON_HEIGHT);
}

void script_ui_view_tap_balloon_opened(int slot, int kind, float anchor_x, float anchor_y)
{
    if (slot < 0 || slot >= TAP_BALLOON_MAX) {
        return;
    }
    memset(&tap_balloons[slot], 0, sizeof(tap_balloons[slot]));
    tap_balloons[slot].is_open = 1;
    tap_balloons[slot].kind = kind;
    tap_balloons[slot].entry = SCRIPT_TAP_BALLOON_OPENS;
    tap_balloons[slot].anchor_x = anchor_x;
    tap_balloons[slot].anchor_y = anchor_y;
}

void script_ui_view_tap_balloon_look(int slot, const struct script_tap_balloon_look *look)
{
    struct tap_balloon *balloon;

    if (slot < 0 || slot >= TAP_BALLOON_MAX) {
        return;
    }
    balloon = &tap_balloons[slot];
    balloon->entry = look->entry;
    balloon->was_heard = look->was_heard;
    balloon->is_out_of_reach = look->is_out_of_reach;
    balloon->core_x = look->core_x;
    balloon->core_y = look->core_y;
    if (look->entry == SCRIPT_TAP_BALLOON_HIDDEN) {
        balloon->is_open = 0;
    } else if (look->entry == SCRIPT_TAP_BALLOON_COMES_BACK) {
        balloon->age_ticks = TAP_OPENED_BY_THEN;
    }
}

//* native func_020453fc refuses a tap past the DS screen, and the port's picture is wider, so any part of the balloon in it counts
int script_ui_view_tap_balloon_can_be_seen(float anchor_x, float anchor_y)
{
    float half;
    float x;
    float y;

    half = NATIVE_TAP_COLUMN_PIXELS * VITA_PIXELS_PER_DS_PIXEL / 2.0f;
    scene_view_world_to_screen(scene_stage_view(), anchor_x, anchor_y, &x, &y);
    return x > -half && x < (float)RENDERER_WIDTH + half && y > -half && y < (float)RENDERER_HEIGHT + half;
}

void script_ui_view_tap_balloon_moved(int slot, float anchor_x, float anchor_y)
{
    if (slot < 0 || slot >= TAP_BALLOON_MAX) {
        return;
    }
    tap_balloons[slot].anchor_x = anchor_x;
    tap_balloons[slot].anchor_y = anchor_y;
}

void script_ui_view_hint_changed(const struct script_hint_view *view)
{
    struct tap_balloon *balloon;

    balloon = &tap_balloons[HINT_BALLOON_SLOT];
    if (!view->bubble_is_up) {
        script_ui_view_tap_balloon_closed(HINT_BALLOON_SLOT);
        return;
    }
    if (!balloon->is_open || balloon->closing_ticks > 0) {
        script_ui_view_tap_balloon_opened(HINT_BALLOON_SLOT, SCRIPT_BALLOON_KIND_TAP_HINT, view->bubble_x, view->bubble_y);
    }
    balloon->anchor_x = view->bubble_x;
    balloon->anchor_y = view->bubble_y;
    balloon->tap_group = view->bubble_tap_group;
}

void script_ui_view_tap_balloon_closed(int slot)
{
    if (slot >= 0 && slot < TAP_BALLOON_MAX && tap_balloons[slot].is_open && tap_balloons[slot].closing_ticks == 0) {
        tap_balloons[slot].closing_ticks = 1;
    }
}

static void advance_tap_balloons(void)
{
    int index;

    for (index = 0; index < TAP_BALLOON_MAX; index++) {
        struct tap_balloon *balloon;

        balloon = &tap_balloons[index];
        if (!balloon->is_open || (!hud.world_is_running && balloon->closing_ticks == 0) || (is_flying(balloon) && !hud.tap_balloons_are_live)) {
            continue;
        }
        if (balloon->closing_ticks > 0) {
            balloon->closing_ticks = balloon->closing_ticks + 1;
            balloon->is_open = balloon->closing_ticks <= SCRIPT_TAP_BALLOON_CLOSE_TICKS;
        } else if (is_flying(balloon)) {
            balloon->flight_ticks = balloon->flight_ticks + 1;
        } else {
            balloon->age_ticks = balloon->age_ticks + 1;
        }
    }
}

static void draw_narration_arrow(void)
{
    const struct cached_texture *arrow;
    struct renderer_rect area;
    int phase;

    if (!hud.narration_arrow_is_on) {
        arrow_age_ticks = 0;
        return;
    }
    arrow = ready_texture(NARRATION_ARROW_TEXTURE);
    if (arrow == NULL) {
        return;
    }
    phase = (arrow_age_ticks > 0 ? arrow_age_ticks - 1 : 0) % NARRATION_ARROW_BOB_TICKS;
    if (phase > NARRATION_ARROW_BOB_TICKS / 2) {
        phase = NARRATION_ARROW_BOB_TICKS - phase;
    }
    area.x = NARRATION_ARROW_X + scene_view_narration_offset(scene_stage_view());
    area.y = NARRATION_ARROW_Y + (float)phase / (float)(NARRATION_ARROW_BOB_TICKS / 2) * NARRATION_ARROW_BOB_PIXELS;
    area.width = NARRATION_ARROW_WIDTH;
    area.height = NARRATION_ARROW_HEIGHT;
    renderer_draw_sprite(arrow->texture, area, whole_texture(), white);
}

//* presets of the package's guicolorpreset.gcp, and a pressed pill doesn't pulse
static struct renderer_color pill_fill(const struct script_pill_view *view)
{
    static const struct renderer_color pressed_orange = { 1.0f, 128.0f / 255.0f, 0.0f, 1.0f };
    static const struct renderer_color sissels_red = { 245.0f / 255.0f, 0.0f, 0.0f, 1.0f };
    static const struct renderer_color missiles_green = { 0.0f, 230.0f / 255.0f, 0.0f, 1.0f };
    struct renderer_color fill;
    float brightness;

    if (view->is_pressed) {
        return pressed_orange;
    }
    fill = view->is_missiles ? missiles_green : sissels_red;
    brightness = pulse_brightness(hud.pulse_ticks, PILL_PULSE_PERIOD, PILL_PULSE_DEPTH);
    fill.red = fill.red * brightness;
    fill.green = fill.green * brightness;
    return fill;
}

static void draw_art_cell(const struct cached_texture *art, float x, float y, float width, float height, float cell_x, float cell_y, float cell_width, float cell_height)
{
    struct renderer_rect area;
    struct renderer_rect part;

    area.x = x;
    area.y = y;
    area.width = width;
    area.height = height;
    part.x = cell_x / PILL_ART_SIZE;
    part.y = cell_y / PILL_ART_SIZE;
    part.width = cell_width / PILL_ART_SIZE;
    part.height = cell_height / PILL_ART_SIZE;
    renderer_draw_sprite(art->texture, area, part, white);
}

static void draw_sheet_cell(const struct cached_texture *sheet, const struct pill_sheet_cell *cell, float x, float y, float width, float height)
{
    struct renderer_rect area;
    struct renderer_rect part;

    area.x = x;
    area.y = y;
    area.width = width;
    area.height = height;
    part.x = cell->x / PILL_SHEET_WIDTH;
    part.y = cell->y / PILL_SHEET_HEIGHT;
    part.width = cell->width / PILL_SHEET_WIDTH;
    part.height = cell->height / PILL_SHEET_HEIGHT;
    renderer_draw_sprite(sheet->texture, area, part, white);
}

static float pill_screen_y(const struct pill_layout *layout, int slide_step)
{
    float away;

    away = (float)(SCRIPT_PILL_SLIDE_STEPS - slide_step) * PILL_SLIDE_PIXELS_PER_STEP;
    return layout->is_at_bottom ? layout->y + away : layout->y - away;
}

static void draw_pill(const struct pill_layout *layout, const struct script_pill_view *view, const struct cached_texture *art, const struct cached_texture *sheet)
{
    struct renderer_rect fill;
    float x;
    float y;
    float ring_cell_y;

    x = layout->x;
    y = pill_screen_y(layout, view->slide_step) + (view->is_pressed ? PILL_PRESSED_DROP : 0.0f);
    ring_cell_y = view->is_pressed ? PILL_RING_PRESSED_CELL_Y : PILL_RING_CELL_Y;
    fill.x = x + PILL_RING_THICKNESS;
    fill.y = y + PILL_FILL_TOP;
    fill.width = layout->width - PILL_RING_THICKNESS * 2.0f;
    fill.height = PILL_FILL_HEIGHT;
    renderer_draw_filled_rect(fill, white);
    fill.x = x + layout->fill_left;
    fill.width = layout->fill_right - layout->fill_left;
    renderer_draw_filled_rect(fill, pill_fill(view));
    draw_art_cell(art, x, y, PILL_RING_CAP_WIDTH, PILL_RING_HEIGHT, PILL_RING_LEFT_CELL_X, ring_cell_y, PILL_RING_CAP_TEXELS, PILL_RING_TEXELS);
    draw_art_cell(art, x + PILL_RING_CAP_WIDTH, y, layout->width - PILL_RING_CAP_WIDTH * 2.0f, PILL_RING_HEIGHT, PILL_RING_MIDDLE_CELL_X, ring_cell_y, PILL_RING_MIDDLE_TEXELS, PILL_RING_TEXELS);
    draw_art_cell(art, x + layout->width - PILL_RING_CAP_WIDTH, y, PILL_RING_CAP_WIDTH, PILL_RING_HEIGHT, PILL_RING_RIGHT_CELL_X, ring_cell_y, PILL_RING_CAP_TEXELS, PILL_RING_TEXELS);
    if (layout->icon_cell_x >= 0.0f) {
        draw_art_cell(art, x + layout->icon_x, y + layout->icon_y, PILL_ICON_SIZE, PILL_ICON_SIZE, layout->icon_cell_x, layout->icon_cell_y, layout->icon_texels > 0.0f ? layout->icon_texels : PILL_ICON_TEXELS, layout->icon_texels > 0.0f ? layout->icon_texels : PILL_ICON_TEXELS);
    }
    if (layout->label != NULL) {
        float label_width;

        label_width = PILL_LABEL_WIDTH * layout->label->width / PILL_LABEL_CELL_WIDTH;
        draw_sheet_cell(sheet, layout->label, x + layout->label_center_x - label_width / 2.0f, y + PILL_RING_HEIGHT / 2.0f - PILL_LABEL_HEIGHT / 2.0f + PILL_LABEL_NUDGE_Y, label_width, PILL_LABEL_HEIGHT);
    }
    draw_sheet_cell(sheet, layout->glyph, x + layout->glyph_x, y + PILL_RING_HEIGHT / 2.0f - PILL_GLYPH_SIZE / 2.0f + PILL_GLYPH_NUDGE_Y, layout->glyph_width, PILL_GLYPH_SIZE);
}

static void draw_whole_pill(int index, const struct pill_layout *layout, const struct script_pill_view *view, const struct cached_texture *whole)
{
    struct renderer_rect area;
    struct renderer_rect part;
    unsigned int columns;
    unsigned int column;
    float middle;
    float slide;

    middle = layout->x + layout->width / 2.0f;
    slide = pill_screen_y(layout, view->slide_step) - layout->y + (view->is_pressed ? PILL_PRESSED_DROP : 0.0f);
    area.width = WHOLE_PILL_CELL_WIDTH;
    area.height = WHOLE_PILL_CELL_HEIGHT;
    area.x = middle - area.width / 2.0f;
    if (middle < WHOLE_PILL_LEFT_THIRD) {
        area.x = layout->x;
    } else if (middle > WHOLE_PILL_RIGHT_THIRD) {
        area.x = layout->x + layout->width - area.width;
    }
    area.y = (layout->is_at_bottom ? (float)RENDERER_HEIGHT - WHOLE_PILL_SCREEN_MARGIN - area.height : WHOLE_PILL_SCREEN_MARGIN) + slide;
    columns = whole->width / WHOLE_PILL_SOURCE_WIDTH;
    if (columns < WHOLE_PILL_PRESS_STATES) {
        return;
    }
    column = view->is_pressed ? 1u : 0u;
    if (view->is_missiles && columns >= 2u * WHOLE_PILL_PRESS_STATES) {
        column += WHOLE_PILL_PRESS_STATES;
    }
    part.x = (float)column / (float)columns;
    part.y = (float)index / (float)SCRIPT_PILL_COUNT;
    part.width = 1.0f / (float)columns;
    part.height = 1.0f / (float)SCRIPT_PILL_COUNT;
    renderer_draw_sprite(whole->texture, area, part, white);
}

static void draw_pills(void)
{
    const struct cached_texture *art;
    const struct cached_texture *sheet;
    int index;

    if (texture_cache_sharp_art_is_on()) {
        const struct cached_texture *whole;

        whole = ready_texture(WHOLE_PILL_TEXTURE);
        if (whole != NULL) {
            for (index = 0; index < SCRIPT_PILL_COUNT; index++) {
                if (hud.pills[index].is_on_screen) {
                    draw_whole_pill(index, &pill_layouts[index], &hud.pills[index], whole);
                }
            }
        }
        return;
    }
    art = ready_texture(PILL_ART_TEXTURE);
    sheet = ready_texture(PILL_SHEET_TEXTURE);
    if (art == NULL || sheet == NULL) {
        return;
    }
    for (index = 0; index < SCRIPT_PILL_COUNT; index++) {
        if (hud.pills[index].is_on_screen) {
            draw_pill(&pill_layouts[index], &hud.pills[index], art, sheet);
        }
    }
}

static int ui_is_showing(void)
{
    int index;

    if (tables == NULL || !hud.pause_is_offered || hud.is_hidden_for_movie || hud.picture_is_hidden || the_picture_is_covered()) {
        return 0;
    }
    for (index = 0; index < SCRIPT_PILL_COUNT; index++) {
        if (hud.pills[index].is_on_screen) {
            return 1;
        }
    }
    return 0;
}

static void start_pill(struct pill_layout *layout, struct script_pill_view *view)
{
    const struct pill_layout *hourglass;
    int index;

    hourglass = &pill_layouts[SCRIPT_PILL_HOURGLASS];
    memset(layout, 0, sizeof(*layout));
    memset(view, 0, sizeof(*view));
    layout->width = START_PILL_WIDTH;
    layout->x = hud.pills[SCRIPT_PILL_HOURGLASS].is_on_screen ? hourglass->x - START_PILL_GAP - START_PILL_WIDTH : hourglass->x + hourglass->width - START_PILL_WIDTH;
    layout->y = PILL_TOP_Y;
    layout->fill_left = START_FILL_LEFT;
    layout->fill_right = START_PILL_WIDTH - START_FILL_RIGHT_MARGIN;
    layout->icon_y = PAUSE_ICON_Y;
    layout->icon_cell_x = PAUSE_ICON_CELL_X;
    layout->icon_cell_y = PAUSE_ICON_CELL_Y;
    layout->glyph = &glyph_start;
    layout->glyph_x = START_GLYPH_X;
    layout->glyph_width = START_GLYPH_WIDTH;
    for (index = 0; index < SCRIPT_PILL_COUNT; index++) {
        if (hud.pills[index].is_on_screen && hud.pills[index].slide_step > view->slide_step) {
            view->slide_step = hud.pills[index].slide_step;
        }
    }
    view->is_on_screen = 1;
    view->is_pressed = start_press_ticks > 0;
    view->is_missiles = hud.active_ghost == SCRIPT_GHOST_MISSILE;
}

void script_ui_view_press_start_button(void)
{
    if (ui_is_showing()) {
        start_press_ticks = SCRIPT_PILL_PRESS_TICKS;
    }
}

static void draw_start_pill(void)
{
    struct pill_layout layout;
    struct script_pill_view view;
    const struct cached_texture *art;
    const struct cached_texture *sheet;

    if (texture_cache_sharp_art_is_on()) {
        return;
    }
    art = ready_texture(PILL_ART_TEXTURE);
    sheet = ready_texture(PILL_SHEET_TEXTURE);
    if (art == NULL || sheet == NULL || !ui_is_showing()) {
        return;
    }
    start_pill(&layout, &view);
    draw_pill(&layout, &view, art, sheet);
}

int script_ui_view_start_button_is_at(float x, float y)
{
    struct pill_layout layout;
    struct script_pill_view view;

    if (!ui_is_showing()) {
        return 0;
    }
    start_pill(&layout, &view);
    return point_is_in_box(x, y, layout.x, layout.y, layout.width, PILL_RING_HEIGHT);
}

int script_ui_view_start_button_is_shown(void)
{
    return ui_is_showing();
}

static int clip_opens_with_a_backdrop(const struct ui_clip *clip)
{
    const struct ui_element *element;

    if (clip->element_count == 0) {
        return 0;
    }
    element = &tables->ui_clips.elements[clip->first_element];
    return element->kind == UI_ELEMENT_RECT && ui_element_value(&tables->ui_clips, element, UI_PROP_WIDTH, 0.0f, 0.0f) >= (float)RENDERER_WIDTH && ui_element_value(&tables->ui_clips, element, UI_PROP_HEIGHT, 0.0f, 0.0f) >= (float)RENDERER_HEIGHT;
}

int script_ui_view_draw_clip_backdrops(void)
{
    int index;
    int is_seen;

    is_seen = 0;
    if (tables == NULL) {
        return 0;
    }
    for (index = 0; index < PLAYING_CLIP_MAX; index++) {
        if (playing[index].clip != NULL && clip_opens_with_a_backdrop(playing[index].clip)) {
            const struct ui_element *backdrop;

            backdrop = &tables->ui_clips.elements[playing[index].clip->first_element];
            if (draw_clip_element(backdrop, &playing[index])) {
                is_seen = 1;
            }
        }
    }
    return is_seen;
}

void script_ui_view_draw_under_talk(void)
{
    if (tables == NULL) {
        return;
    }
    if (hud.is_hidden_for_movie && !hud.a_call_splits_the_screen) {
        return;
    }
    draw_side_hud();
}

static float draw_phone_book_hint(const char *glyph, const char *key, float left, float y)
{
    float width;

    width = pause_draw_glyph_from_left(glyph, left, y, PHONE_BOOK_GLYPH_SIZE, 1.0f);
    pause_draw_text(key, left + width + PHONE_BOOK_GLYPH_GAP, y, PAUSE_ANCHOR_LEFT, 1.0f);
    return width + PHONE_BOOK_GLYPH_GAP + pause_text_width(key);
}

static const char *const phone_trace_words[SCRIPT_PHONE_TRACE_CHOICES] = {
    [SCRIPT_PHONE_TRACE_GO_THERE] = "bar.go_there",
    [SCRIPT_PHONE_TRACE_STAY_HERE] = "bar.stay_here"
};

static struct phone_book_plate_spot phone_wheel_spot(float ds_x, float ds_y)
{
    struct phone_book_plate_spot spot;

    spot.x = PHONE_WHEEL_LEFT + ds_x * PHONE_BOOK_PLATE_SCALE;
    spot.y = PHONE_WHEEL_TOP + ds_y * PHONE_BOOK_PLATE_SCALE;
    spot.scale = PHONE_BOOK_PLATE_SCALE;
    spot.height = 1.0f;
    spot.alpha = 1.0f;
    return spot;
}

static float phone_rows_away(void)
{
    return phone_wheel_rows_away(hud.phone_wheel.enter_age, hud.phone_wheel.leave_age, hud.phone_wheel.leave_speed);
}

//* a set without the baked wheel shows its plates in the middle of the screen
static struct phone_book_plate_spot phone_row_spot(int offset)
{
    struct phone_book_plate_spot spot;
    float x;
    float y;
    float shown;

    shown = phone_wheel_row_spot(offset, hud.phone_wheel.scroll_steps, hud.phone_wheel.scroll_age, &x, &y);
    if (phone_book_plates_has_the_wheel()) {
        spot = phone_wheel_spot(PHONE_WHEEL_ROW_X + x + phone_rows_away(), PHONE_WHEEL_ROW_Y + y);
    } else {
        spot = phone_wheel_spot(0.0f, 0.0f);
        spot.x = (float)RENDERER_WIDTH / 2.0f + x * PHONE_BOOK_PLATE_SCALE + phone_rows_away() * PHONE_BOOK_ROW_AWAY_SCALE;
        spot.y = PHONE_BOOK_WHEEL_CENTRE_Y + y * PHONE_BOOK_PLATE_SCALE;
    }
    spot.alpha = shown;
    if (offset == 0) {
        spot.height = phone_wheel_flip_height(hud.phone_wheel.flip_age, hud.phone_wheel.flip_is_rename);
    }
    return spot;
}

static enum phone_book_plate_look phone_row_look(int index)
{
    if (index != hud.phone_book_cursor || !phone_wheel_scroll_is_over(hud.phone_wheel.scroll_age)) {
        return PHONE_BOOK_PLATE_RESTING;
    }
    if (!hud.phone_book_is_traced && hud.phone_book_places[index] == hud.phone_wheel.here) {
        return PHONE_BOOK_PLATE_GREY;
    }
    return hud.phone_wheel.is_touched ? PHONE_BOOK_PLATE_TOUCHED : PHONE_BOOK_PLATE_SELECTED;
}

static void draw_phone_rows(int is_lines)
{
    struct phone_book_plate_spot spot;
    int offset;
    int index;

    for (offset = -PHONE_WHEEL_REACH - 1; offset <= PHONE_WHEEL_REACH + 1; offset++) {
        index = hud.phone_book_cursor + offset;
        if (index < 0 || index >= hud.phone_book_count) {
            continue;
        }
        spot = phone_row_spot(offset);
        if (is_lines) {
            spot.x = spot.x + PHONE_WHEEL_ROW_LINE_X * PHONE_BOOK_PLATE_SCALE;
            spot.alpha = spot.height > 0.0f ? spot.alpha : 0.0f;
            spot.height = 1.0f;
            phone_book_plates_draw_part("row_line", &spot);
        } else if (hud.phone_book_is_traced) {
            phone_book_plates_draw_choice(index, phone_row_look(index), &spot);
        } else {
            phone_book_plates_draw(hud.phone_book_places[index], hud.phone_book_note_levels[index], phone_row_look(index), &spot);
        }
    }
}

static int phone_trace_plates_are_baked(void)
{
    return phone_book_plates_find_choice(SCRIPT_PHONE_TRACE_GO_THERE, PHONE_BOOK_PLATE_RESTING) != NULL && phone_book_plates_find_choice(SCRIPT_PHONE_TRACE_STAY_HERE, PHONE_BOOK_PLATE_RESTING) != NULL && phone_book_plates_find_prompt(PHONE_TRACE_PROMPT) != NULL;
}

static float phone_trace_panel_centre_y(int choice)
{
    return PHONE_TRACE_FIRST_PANEL_Y + (float)choice * PHONE_TRACE_PANEL_PITCH;
}

static int phone_trace_choice_box(int choice, struct renderer_rect *box)
{
    const struct phone_book_plate *plate;
    struct phone_book_plate_spot spot;

    if (choice < 0 || choice >= SCRIPT_PHONE_TRACE_CHOICES) {
        return 0;
    }
    if (!phone_trace_plates_are_baked()) {
        box->x = (float)RENDERER_WIDTH / 2.0f - PHONE_TRACE_PANEL_WIDTH / 2.0f + phone_rows_away() * PHONE_BOOK_ROW_AWAY_SCALE;
        box->y = phone_trace_panel_centre_y(choice) - CHOICE_PANEL_HEIGHT / 2.0f;
        box->width = PHONE_TRACE_PANEL_WIDTH;
        box->height = CHOICE_PANEL_HEIGHT;
        return 1;
    }
    plate = phone_book_plates_find_choice(choice, phone_row_look(choice));
    if (plate == NULL) {
        return 0;
    }
    spot = phone_row_spot(choice - hud.phone_book_cursor);
    box->x = spot.x + plate->left * spot.scale;
    box->y = spot.y + plate->top * spot.scale;
    box->width = plate->width * spot.scale;
    box->height = plate->height * spot.scale;
    return 1;
}

int script_ui_view_phone_choice_at(float x, float y)
{
    struct renderer_rect box;
    int choice;

    if (!hud.phone_book_is_up || !hud.phone_book_is_traced) {
        return -1;
    }
    for (choice = 0; choice < SCRIPT_PHONE_TRACE_CHOICES; choice++) {
        if (phone_trace_choice_box(choice, &box) && point_is_in_box(x, y, box.x, box.y, box.width, box.height)) {
            return choice;
        }
    }
    return -1;
}

static void draw_choice_button(const struct cached_texture *art, float x, float y, float width, float height, int is_marked);

//* native func_02037ac8 picks the words
static const char *phone_prompt_name(void)
{
    if (hud.phone_book_is_traced) {
        return PHONE_TRACE_PROMPT;
    }
    return hud.phone_book_shows_new_number ? PHONE_NEW_NUMBER_PROMPT : PHONE_WHERE_TO_PROMPT;
}

static void draw_phone_prompt(const char *name, float centre_x)
{
    const struct phone_book_plate *bar;
    float prompt_y;

    bar = phone_book_plates_find_prompt(PHONE_PROMPT_BAR);
    prompt_y = PHONE_BOOK_WHEEL_TITLE_Y;
    if (bar != NULL) {
        prompt_y = PHONE_BOOK_WHEEL_TITLE_Y - (bar->top + bar->height / 2.0f) * PHONE_BOOK_PLATE_SCALE;
        phone_book_plates_draw_prompt(PHONE_PROMPT_BAR, centre_x, prompt_y, PHONE_BOOK_PLATE_SCALE);
    }
    phone_book_plates_draw_prompt(name, centre_x, prompt_y, PHONE_BOOK_PLATE_SCALE);
}

static void draw_phone_trace_panels(float centre_x)
{
    const struct cached_texture *art;
    struct renderer_rect box;
    int choice;

    art = ready_texture(CHOICE_TEXTURE);
    if (hud.phone_wheel.bar_leave_age == 0) {
        pause_draw_text("bar.phone_trace_ask", centre_x, PHONE_BOOK_TITLE_Y, PAUSE_ANCHOR_CENTRE, 1.0f);
    }
    for (choice = 0; choice < SCRIPT_PHONE_TRACE_CHOICES; choice++) {
        if (!phone_trace_choice_box(choice, &box)) {
            continue;
        }
        if (art != NULL) {
            draw_choice_button(art, box.x, box.y, box.width, box.height, choice == hud.phone_book_cursor);
        } else {
            struct renderer_color fill;

            fill.red = choice == hud.phone_book_cursor ? 0.77f : 0.0f;
            fill.green = 0.0f;
            fill.blue = 0.0f;
            fill.alpha = 0.85f;
            renderer_draw_filled_rect(box, fill);
        }
        pause_draw_text(phone_trace_words[choice], box.x + box.width / 2.0f, box.y + box.height / 2.0f, PAUSE_ANCHOR_CENTRE, 1.0f);
    }
}

static void draw_phone_shade(float alpha)
{
    struct renderer_rect screen;
    struct renderer_color shade;

    screen.x = 0.0f;
    screen.y = 0.0f;
    screen.width = (float)RENDERER_WIDTH;
    screen.height = (float)RENDERER_HEIGHT;
    shade.red = 0.0f;
    shade.green = 0.0f;
    shade.blue = 0.0f;
    shade.alpha = alpha;
    renderer_draw_filled_rect(screen, shade);
}

static void draw_phone_wheel_bar(void)
{
    const struct phone_book_plate *bar;
    float bar_y;
    float hint_width;

    bar_y = PHONE_WHEEL_BAR_Y + phone_wheel_bar_away(hud.phone_wheel.bar_age, hud.phone_wheel.bar_leave_age) * PHONE_BOOK_PLATE_SCALE;
    bar = phone_book_plates_find_prompt(PHONE_PROMPT_BAR);
    if (bar == NULL || bar_y - bar->height >= (float)RENDERER_HEIGHT) {
        return;
    }
    phone_book_plates_draw_prompt_across(PHONE_PROMPT_BAR, bar_y, PHONE_BOOK_PLATE_SCALE);
    phone_book_plates_draw_prompt(phone_prompt_name(), (float)RENDERER_WIDTH / 2.0f, bar_y - (bar->top + bar->height / 2.0f) * PHONE_BOOK_PLATE_SCALE, PHONE_BOOK_PLATE_SCALE);
    if (hud.phone_book_is_update || hud.phone_wheel.arrow_age < 0) {
        return;
    }
    hint_width = PHONE_BOOK_GLYPH_SIZE + PHONE_BOOK_GLYPH_GAP + pause_text_width(hud.phone_book_is_traced ? "row.ok" : "bar.go_there");
    draw_phone_book_hint("cross", hud.phone_book_is_traced ? "row.ok" : "bar.go_there", (float)RENDERER_WIDTH - PHONE_WHEEL_HINT_EDGE - hint_width, bar_y);
    if (hud.phone_book_offers_stay) {
        draw_phone_book_hint("circle", "bar.stay_here", PHONE_WHEEL_HINT_EDGE, bar_y);
    }
}

static void draw_phone_wheel_arrow(const char *resting, const char *lit, int turns, float ds_y)
{
    struct phone_book_plate_spot spot;
    int is_lit;

    is_lit = hud.phone_wheel.dial_last_step == turns && hud.phone_wheel.scroll_age < PHONE_WHEEL_ARROW_LIT_TICKS;
    spot = phone_wheel_spot(0.0f, ds_y);
    spot.x = (PHONE_WHEEL_ARROW_X + phone_wheel_arrows_away(hud.phone_wheel.arrow_age, hud.phone_wheel.bar_leave_age)) * PHONE_BOOK_PLATE_SCALE;
    phone_book_plates_draw_part(is_lit ? lit : resting, &spot);
}

//* native func_02038848 and func_02037ac8 place the parts, drawn at the right of the wide screen so its edge still cuts the dial
static void draw_phone_wheel(void)
{
    const struct script_phone_wheel_view *wheel;
    struct phone_book_plate_spot frame;
    struct phone_book_plate_spot dial;
    float degrees;

    wheel = &hud.phone_wheel;
    draw_phone_rows(1);
    if (!wheel->frame_is_hidden) {
        frame = phone_wheel_spot(PHONE_WHEEL_FRAME_X + phone_wheel_frame_away(wheel->enter_age, wheel->leave_age), PHONE_WHEEL_ROW_Y);
        phone_book_plates_draw_part("frame", &frame);
    }
    draw_phone_rows(0);
    dial = phone_wheel_spot(PHONE_WHEEL_DIAL_X + phone_wheel_dial_away(wheel->enter_age, wheel->leave_age, wheel->leave_speed), PHONE_WHEEL_ROW_Y);
    degrees = phone_wheel_dial_degrees(wheel->dial_steps, wheel->dial_last_step, wheel->scroll_age);
    phone_book_plates_draw_part_turned("dial", dial.x, dial.y, dial.scale, degrees);
    phone_book_plates_draw_part_turned("dial_centre", dial.x, dial.y, dial.scale, degrees);
    draw_phone_wheel_arrow("up", "up_lit", -1, PHONE_WHEEL_UP_Y);
    draw_phone_wheel_arrow("down", "down_lit", 1, PHONE_WHEEL_DOWN_Y);
    draw_phone_wheel_bar();
}

static void draw_phone_list_without_the_wheel(void)
{
    float centre_x;
    float hint_y;
    int offset;
    int has_plates;

    centre_x = (float)RENDERER_WIDTH / 2.0f;
    has_plates = hud.phone_book_is_traced ? phone_trace_plates_are_baked() : phone_book_plates_is_loaded();
    if (has_plates) {
        if (hud.phone_wheel.bar_leave_age == 0 && phone_book_plates_find_prompt(phone_prompt_name()) != NULL) {
            draw_phone_prompt(phone_prompt_name(), centre_x);
        } else if (hud.phone_wheel.bar_leave_age == 0) {
            pause_draw_text("bar.phone_tab", centre_x, PHONE_BOOK_WHEEL_TITLE_Y, PAUSE_ANCHOR_CENTRE, 1.0f);
        }
        draw_phone_rows(0);
    } else if (hud.phone_book_is_traced) {
        draw_phone_trace_panels(centre_x);
    } else {
        if (hud.phone_wheel.bar_leave_age == 0) {
            pause_draw_text("bar.phone_tab", centre_x, PHONE_BOOK_WHEEL_TITLE_Y, PAUSE_ANCHOR_CENTRE, 1.0f);
        }
        for (offset = -PHONE_BOOK_PLACES_EACH_SIDE; offset <= PHONE_BOOK_PLACES_EACH_SIDE; offset++) {
            int index;

            index = hud.phone_book_cursor + offset;
            if (index < 0 || index >= hud.phone_book_count || (offset == 0 && phone_wheel_flip_height(hud.phone_wheel.flip_age, hud.phone_wheel.flip_is_rename) <= 0.0f)) {
                continue;
            }
            pause_people_draw_phone_row(hud.phone_book_places[index], hud.phone_book_note_levels[index], centre_x + phone_rows_away() * PHONE_BOOK_ROW_AWAY_SCALE, PHONE_BOOK_ROW_Y + (float)offset * PHONE_BOOK_ROW_PITCH, offset == 0);
        }
        //* the remaster shows the notice in the player's own list only, never after trace complete
        if (hud.phone_book_shows_new_number && !hud.phone_book_is_update && hud.phone_wheel.bar_leave_age == 0) {
            pause_draw_text("bar.new_number", centre_x, PHONE_BOOK_NOTICE_Y, PAUSE_ANCHOR_CENTRE, 1.0f);
        }
    }
    if (hud.phone_book_is_update || hud.phone_wheel.arrow_age < 0 || hud.phone_wheel.bar_leave_age > 0) {
        return;
    }
    hint_y = has_plates ? PHONE_BOOK_WHEEL_HINT_Y : PHONE_BOOK_HINT_Y;
    draw_phone_book_hint("cross", hud.phone_book_is_traced ? "row.ok" : "bar.go_there", centre_x - PHONE_BOOK_HINT_FROM_CENTRE, hint_y);
    if (hud.phone_book_offers_stay) {
        draw_phone_book_hint("circle", "bar.stay_here", centre_x + PHONE_BOOK_HINT_FROM_CENTRE / 4.0f, hint_y);
    }
}

static void draw_phone_book(void)
{
    float darkness;
    int has_wheel;

    darkness = (float)hud.phone_wheel.dark_ticks / PHONE_WHEEL_DARK_TICKS;
    if (!hud.phone_book_is_up && darkness <= 0.0f) {
        return;
    }
    has_wheel = phone_book_plates_has_the_wheel();
    if (!has_wheel && hud.phone_book_is_up) {
        draw_phone_shade(PHONE_BOOK_SHADE * (1.0f - phone_rows_away() / PHONE_WHEEL_ROWS_START_AWAY));
        draw_phone_list_without_the_wheel();
    }
    if (darkness > 0.0f) {
        draw_phone_shade(darkness < 1.0f ? darkness : 1.0f);
    }
    if (has_wheel) {
        phone_book_plates_draw_part_across("line", PHONE_WHEEL_TOP + PHONE_WHEEL_ROW_Y * PHONE_BOOK_PLATE_SCALE, PHONE_BOOK_PLATE_SCALE);
        if (hud.phone_book_is_up) {
            draw_phone_wheel();
        }
    }
}

static void draw_sheet_slice(const struct cached_texture *art, float x, float y, float width, float height, float cell_x, float cell_y, float cell_width, float cell_height, struct renderer_color tint)
{
    draw_slice(art, x, y, width, height, cell_x / CHOICE_SHEET_WIDTH, cell_y / CHOICE_SHEET_HEIGHT, cell_width / CHOICE_SHEET_WIDTH, cell_height / CHOICE_SHEET_HEIGHT, tint);
}

static void draw_stretched_button(const struct cached_texture *art, float x, float y, float width, float height, float cell_x, float cell_y, float cell_size)
{
    float corner;
    float cell_corner;
    float cell_middle;
    float columns_x[3];
    float columns_width[3];
    float rows_y[3];
    float rows_height[3];
    int column;
    int row;

    corner = CHOICE_CORNER_PIXELS;
    cell_corner = cell_size * CHOICE_CORNER_SHARE;
    cell_middle = cell_size - cell_corner * 2.0f;
    columns_x[0] = x;
    columns_x[1] = x + corner;
    columns_x[2] = x + width - corner;
    columns_width[0] = corner;
    columns_width[1] = width - corner * 2.0f;
    columns_width[2] = corner;
    rows_y[0] = y;
    rows_y[1] = y + corner;
    rows_y[2] = y + height - corner;
    rows_height[0] = corner;
    rows_height[1] = height - corner * 2.0f;
    rows_height[2] = corner;
    for (row = 0; row < 3; row++) {
        for (column = 0; column < 3; column++) {
            float u;
            float v;

            u = cell_x + (column == 0 ? 0.0f : (column == 1 ? cell_corner : cell_corner + cell_middle));
            v = cell_y + (row == 0 ? 0.0f : (row == 1 ? cell_corner : cell_corner + cell_middle));
            draw_sheet_slice(art, columns_x[column], rows_y[row], columns_width[column], rows_height[row], u, v, column == 1 ? cell_middle : cell_corner, row == 1 ? cell_middle : cell_corner, white);
        }
    }
}

static void draw_caption_glyph(const struct cached_texture *font, const struct script_talk_glyph *glyph, float x, float y)
{
    struct renderer_rect area;
    struct renderer_rect part;

    if (glyph->width == 0) {
        return;
    }
    area.x = x + (float)glyph->left;
    area.y = y + (float)glyph->top;
    area.width = (float)glyph->width;
    area.height = (float)glyph->height;
    part.x = (float)glyph->atlas_x / (float)font->width;
    part.y = (float)glyph->atlas_y / (float)font->height;
    part.width = (float)glyph->width / (float)font->width;
    part.height = (float)glyph->height / (float)font->height;
    renderer_draw_sprite(font->texture, area, part, white);
}

static float caption_line_width(const struct script_talk_book *book, const struct script_talk_line *line)
{
    float width;
    int index;

    width = 0.0f;
    for (index = 0; index < line->glyph_count; index++) {
        width = width + (float)book->glyphs[book->text[line->first_text + index] & SCRIPT_TALK_GLYPH_ID_MASK].advance;
    }
    return width;
}

static void draw_caption(const struct script_talk_book *book, const struct script_talk_message *caption, float centre_x, float centre_y)
{
    const struct cached_texture *font;
    const struct script_talk_page *page;
    const struct script_talk_line *first;
    const struct script_talk_line *last;
    float shift_y;
    int index;

    if (book == NULL || caption == NULL || caption->page_count == 0) {
        return;
    }
    font = ready_texture(book->font_texture);
    page = &book->pages[caption->first_page];
    if (font == NULL || page->line_count == 0) {
        return;
    }
    first = &book->lines[page->first_line];
    last = &book->lines[page->first_line + page->line_count - 1];
    shift_y = centre_y - ((float)(first->y + last->y) / 2.0f + book->ink_middle - CHOICE_TEXT_LIFT);
    for (index = 0; index < page->line_count; index++) {
        const struct script_talk_line *line;
        float x;
        int glyph;

        line = &book->lines[page->first_line + index];
        x = centre_x - caption_line_width(book, line) / 2.0f;
        for (glyph = 0; glyph < line->glyph_count; glyph++) {
            const struct script_talk_glyph *shape;

            shape = &book->glyphs[book->text[line->first_text + glyph] & SCRIPT_TALK_GLYPH_ID_MASK];
            draw_caption_glyph(font, shape, x, (float)line->y + shift_y);
            x = x + (float)shape->advance;
        }
    }
}

static void draw_choice_button(const struct cached_texture *art, float x, float y, float width, float height, int is_marked)
{
    int is_ds;

    is_ds = texture_cache_sharp_art_is_on();
    if (is_marked) {
        draw_stretched_button(art, x - CHOICE_MARKED_GROWTH, y - CHOICE_MARKED_GROWTH, width + CHOICE_MARKED_GROWTH * 2.0f, height + CHOICE_MARKED_GROWTH * 2.0f, is_ds ? CHOICE_MARKED_CELL_X : CHOICE_ORANGE_MARKED_CELL_X, is_ds ? CHOICE_MARKED_CELL_Y : CHOICE_ORANGE_MARKED_CELL_Y, CHOICE_MARKED_CELL_SIZE);
        return;
    }
    draw_stretched_button(art, x, y, width, height, is_ds ? CHOICE_PLAIN_CELL_X : CHOICE_ORANGE_PLAIN_CELL_X, is_ds ? CHOICE_PLAIN_CELL_Y : CHOICE_ORANGE_PLAIN_CELL_Y, CHOICE_PLAIN_CELL_SIZE);
}

static float choice_panel_centre_y(int row, int panel_count)
{
    int lift;

    lift = panel_count >= CHOICE_LIFTED_FROM_COUNT ? CHOICE_FOUR_PANEL_LIFT_DS : 0;
    return CHOICE_CENTRE_Y - (float)((1 - row) * CHOICE_ROW_PITCH_DS + lift) * VITA_PIXELS_PER_DS_PIXEL;
}

static void draw_choice_panel(const struct cached_texture *art, const struct script_choice_view *choice, int row)
{
    float centre_y;
    float left;
    float icon_x;

    centre_y = choice_panel_centre_y(row, choice->panel_count);
    left = CHOICE_CENTRE_X - CHOICE_PANEL_WIDTH / 2.0f;
    if (art != NULL) {
        draw_choice_button(art, left, centre_y - CHOICE_PANEL_HEIGHT / 2.0f, CHOICE_PANEL_WIDTH, CHOICE_PANEL_HEIGHT, row == choice->cursor);
        icon_x = CHOICE_CENTRE_X + CHOICE_ICON_OFFSET_DS * VITA_PIXELS_PER_DS_PIXEL;
        if (choice->was_chosen[row]) {
            draw_sheet_slice(art, icon_x - CHOICE_CHECK_SIZE / 2.0f, centre_y - CHOICE_CHECK_SIZE / 2.0f, CHOICE_CHECK_SIZE, CHOICE_CHECK_SIZE, CHOICE_CHECK_CELL_X, CHOICE_CHECK_CELL_Y, CHOICE_CHECK_CELL_SIZE, CHOICE_CHECK_CELL_SIZE, white);
        } else {
            draw_sheet_slice(art, icon_x - CHOICE_CIRCLE_SIZE / 2.0f, centre_y - CHOICE_CIRCLE_SIZE / 2.0f, CHOICE_CIRCLE_SIZE, CHOICE_CIRCLE_SIZE, CHOICE_CIRCLE_CELL_X, CHOICE_CIRCLE_CELL_Y, CHOICE_CIRCLE_CELL_SIZE, CHOICE_CIRCLE_CELL_SIZE, white);
        }
    } else {
        struct renderer_rect area;
        struct renderer_color fill;

        area.x = left;
        area.y = centre_y - CHOICE_PANEL_HEIGHT / 2.0f;
        area.width = CHOICE_PANEL_WIDTH;
        area.height = CHOICE_PANEL_HEIGHT;
        fill.red = row == choice->cursor ? 0.77f : 0.0f;
        fill.green = 0.0f;
        fill.blue = 0.0f;
        fill.alpha = 0.85f;
        renderer_draw_filled_rect(area, fill);
    }
    draw_caption(choice->book, choice->captions[row], CHOICE_CENTRE_X + CHOICE_TEXT_SHIFT, centre_y);
}

static void draw_choice(void)
{
    const struct cached_texture *art;
    int row;

    if (!hud.choice.is_open) {
        return;
    }
    art = ready_texture(CHOICE_TEXTURE);
    for (row = 0; row < hud.choice.panel_count && row < SCRIPT_CHOICE_PANEL_MAX; row++) {
        if (hud.choice.is_shown[row]) {
            draw_choice_panel(art, &hud.choice, row);
        }
    }
    if (hud.choice.cancel_is_offered) {
        float width;

        width = pause_draw_glyph_from_left("circle", CHOICE_BACK_HINT_X, CHOICE_BACK_HINT_Y, CHOICE_GLYPH_SIZE, 1.0f);
        pause_draw_text("bar.back", CHOICE_BACK_HINT_X + width + CHOICE_GLYPH_GAP, CHOICE_BACK_HINT_Y, PAUSE_ANCHOR_LEFT, 1.0f);
    }
}

static void draw_the_skip_hint(void)
{
    float text_left;

    if (!hud.movie_can_be_skipped) {
        return;
    }
    text_left = SKIP_HINT_RIGHT - pause_text_width("bar.skip");
    pause_draw_text("bar.skip", text_left, SKIP_HINT_Y, PAUSE_ANCHOR_LEFT, 1.0f);
    (void)pause_draw_glyph_from_left("start", text_left - SKIP_HINT_GAP - pause_glyph_width("start", SKIP_HINT_GLYPH_HEIGHT), SKIP_HINT_Y, SKIP_HINT_GLYPH_HEIGHT, 1.0f);
}

void script_ui_view_draw(void)
{
    int index;

    if (tables == NULL) {
        return;
    }
    if (!hud.is_hidden_for_movie) {
        draw_tap_balloons();
        draw_rewind_select();
        if (!hud.picture_is_hidden && !the_picture_is_covered()) {
            draw_pills();
            draw_start_pill();
        }
        draw_narration_arrow();
    }
    draw_phone_book();
    draw_choice();
    draw_the_question();
    draw_the_skip_hint();
    for (index = 0; index < PLAYING_CLIP_MAX; index++) {
        if (playing[index].clip != NULL) {
            int element;

            for (element = clip_opens_with_a_backdrop(playing[index].clip); element < playing[index].clip->element_count; element++) {
                draw_clip_element(&tables->ui_clips.elements[playing[index].clip->first_element + element], &playing[index]);
            }
        }
    }
}
