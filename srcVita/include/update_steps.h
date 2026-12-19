#ifndef UPDATE_STEPS_H
#define UPDATE_STEPS_H

#define UPDATE_STEPS_TEXT_MAX 256

enum update_step {
    UPDATE_STEP_INPUT,
    UPDATE_STEP_FILLS,
    UPDATE_STEP_TAKE,
    UPDATE_STEP_UPLOAD,
    UPDATE_STEP_READS,
    UPDATE_STEP_MENUS,
    UPDATE_STEP_READ_AHEAD,
    UPDATE_STEP_TICKS,
    UPDATE_STEP_REST,
    UPDATE_STEP_COUNT
};

#ifdef DEBUG_BUILD
void update_steps_begin(void);
//* adds the time since the last call to one step
void update_steps_end(enum update_step step);
void update_steps_format(char *text, unsigned int text_size);
#else
#define update_steps_begin() ((void)0)
#define update_steps_end(step) ((void)0)
#endif

#endif
