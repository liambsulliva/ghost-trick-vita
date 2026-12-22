#include <string.h>
#include "ds_units.h"
#include "script_input.h"
#include "script_machine.h"
#include "test_support.h"

#define STEPS_FOR_A_PILL_TO_SLIDE_IN 40
#define CANCEL_SOUND 3
#define VIEW_START_X 40
#define VIEW_END_X 200
#define ROOM_WIDTH 1024
#define ROOM_HEIGHT 192

static struct script_machine machine;
static struct script_input pad;
static int sound_count;
static int last_sound;
static struct script_hud_view last_view;

static void on_sound(int kind)
{
    sound_count = sound_count + 1;
    last_sound = kind;
}

static void on_hud(const struct script_hud_view *view)
{
    last_view = *view;
}

static const struct script_outputs outputs = { .sound_played = on_sound, .hud_changed = on_hud };

static int cancel_messages(void)
{
    const struct script_object *listener;
    int count;
    int index;

    listener = &machine.objects[0];
    count = 0;
    for (index = 0; index < (int)listener->message_count; index++) {
        count = count + (strcmp(listener->messages[index].verb, "CANCEL") == 0 && strcmp(listener->messages[index].arg, "CALL") == 0);
    }
    return count;
}

static void run_steps(int steps)
{
    int step;

    for (step = 0; step < steps; step++) {
        machine.tick = machine.tick + 1;
        script_soul_step_before_tasks(&machine);
    }
}

static void press_button(unsigned int button)
{
    struct input_state frame;

    memset(&frame, 0, sizeof(frame));
    frame.pressed = button;
    script_input_frame(&pad, &machine, &frame);
    script_soul_step_before_tasks(&machine);
}

static void start_a_scene_the_player_only_watches(void)
{
    script_machine_init(&machine, &outputs, SCRIPT_TIMING_REMASTER, NULL);
    script_input_reset(&pad);
    machine.room = 0;
    machine.room_bounds[0].width = ROOM_WIDTH;
    machine.room_bounds[0].height = ROOM_HEIGHT;
    machine.object_count = 1;
    machine.objects[0].name = "tape";
    machine.objects[0].actor.exists = 1;
    machine.mode_byte = SCRIPT_MODE_DEMO;
    machine.pause_bit = 0;
    script_soul_run_command(&machine, "Button", "All:Off");
    sound_count = 0;
}

static void check_a_press_cancels_once(unsigned int button)
{
    start_a_scene_the_player_only_watches();
    press_button(button);
    CHECK_INT(sound_count, 0);
    script_soul_run_command(&machine, "Button", "Cancel:On");
    run_steps(STEPS_FOR_A_PILL_TO_SLIDE_IN);
    CHECK(script_pills_is_up(&machine, SCRIPT_PILL_BACK));
    press_button(button);
    CHECK_INT(sound_count, 1);
    CHECK_INT(last_sound, CANCEL_SOUND);
    CHECK_INT(cancel_messages(), 0);
    run_steps(SCRIPT_PILL_PRESS_TICKS + 1);
    CHECK_INT(cancel_messages(), 1);
    press_button(button);
    run_steps(STEPS_FOR_A_PILL_TO_SLIDE_IN);
    CHECK_INT(sound_count, 1);
    CHECK_INT(cancel_messages(), 1);
    CHECK(!machine.soul.is_on);
    script_soul_run_command(&machine, "Button", "Cancel:Off");
    run_steps(STEPS_FOR_A_PILL_TO_SLIDE_IN);
    CHECK_INT(machine.soul.pills[SCRIPT_PILL_BACK].state, 0);
}

static void test_the_ghost_buttons_cancel_a_scene_that_offers_it(void)
{
    check_a_press_cancels_once(INPUT_L);
    check_a_press_cancels_once(INPUT_CIRCLE);
}

static void test_the_button_shows_over_a_film_until_the_screen_is_black(void)
{
    start_a_scene_the_player_only_watches();
    machine.film_frame_is_on = 1;
    run_steps(1);
    CHECK(last_view.picture_is_hidden);
    script_soul_run_command(&machine, "Button", "Cancel:On");
    run_steps(STEPS_FOR_A_PILL_TO_SLIDE_IN);
    CHECK(!last_view.picture_is_hidden);
    CHECK(last_view.pills[SCRIPT_PILL_BACK].is_on_screen);
    CHECK(!last_view.pause_is_offered);
    machine.reported_brightness = -NATIVE_BRIGHTNESS_SCALE;
    run_steps(1);
    CHECK(last_view.picture_is_hidden);
}

static int the_camera_moves_when_the_view_closes(const char *command)
{
    script_soul_run_command(&machine, "CustomSoulVision", "Start");
    run_steps(STEPS_FOR_A_PILL_TO_SLIDE_IN);
    if (command != NULL) {
        script_soul_run_command(&machine, "CustomSoulVision", command);
    }
    machine.camera_x = VIEW_END_X;
    machine.pan_is_active = 0;
    script_soul_run_command(&machine, "CustomSoulVision", "ReturnDemo");
    return machine.pan_is_active;
}

static void test_a_view_can_keep_the_camera_where_it_is_when_it_closes(void)
{
    start_a_scene_the_player_only_watches();
    machine.camera_x = VIEW_START_X;
    script_soul_set_first_core(&machine, 0, 0);
    CHECK_INT(the_camera_moves_when_the_view_closes("CancelCameraHosei"), 0);
    CHECK_INT(machine.camera_x, VIEW_END_X);
    run_steps(STEPS_FOR_A_PILL_TO_SLIDE_IN);
    machine.camera_x = VIEW_START_X;
    CHECK_INT(the_camera_moves_when_the_view_closes(NULL), 1);
}

int main(void)
{
    test_the_ghost_buttons_cancel_a_scene_that_offers_it();
    test_the_button_shows_over_a_film_until_the_screen_is_black();
    test_a_view_can_keep_the_camera_where_it_is_when_it_closes();
    return test_finish("unit/cancel_button");
}
