#include <stdio.h>
#include <string.h>
#include "clock.h"
#include "update_steps.h"

static unsigned long long step_us[UPDATE_STEP_COUNT];
static unsigned long long last_step_ended_us;

void update_steps_begin(void)
{
    memset(step_us, 0, sizeof(step_us));
    last_step_ended_us = clock_now_us();
}

void update_steps_end(enum update_step step)
{
    unsigned long long now_us;

    now_us = clock_now_us();
    step_us[step] = step_us[step] + now_us - last_step_ended_us;
    last_step_ended_us = now_us;
}

void update_steps_format(char *text, unsigned int text_size)
{
    snprintf(text, text_size, "input_us=%llu fills_us=%llu take_us=%llu upload_us=%llu reads_us=%llu menus_us=%llu read_ahead_us=%llu ticks_us=%llu rest_us=%llu", step_us[UPDATE_STEP_INPUT], step_us[UPDATE_STEP_FILLS], step_us[UPDATE_STEP_TAKE], step_us[UPDATE_STEP_UPLOAD], step_us[UPDATE_STEP_READS], step_us[UPDATE_STEP_MENUS], step_us[UPDATE_STEP_READ_AHEAD], step_us[UPDATE_STEP_TICKS], step_us[UPDATE_STEP_REST]);
}
