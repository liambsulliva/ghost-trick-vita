#include "input.h"
#include "unlock_code.h"

/* The DS's B and A are the port's back and confirm, CIRCLE and CROSS. The menu never sees those two presses, so the code does not close or pick anything. */
static const unsigned int code[UNLOCK_CODE_LENGTH] = { INPUT_UP, INPUT_UP, INPUT_DOWN, INPUT_DOWN, INPUT_LEFT, INPUT_RIGHT, INPUT_LEFT, INPUT_RIGHT, INPUT_CIRCLE, INPUT_CROSS };

#define FIRST_HELD_PRESS 9

static unsigned int recent[UNLOCK_CODE_LENGTH];
static int recent_count;
static int is_entered;

static int code_begins_with_recent_tail(int length)
{
    int index;

    for (index = 0; index < length; index++) {
        if (recent[recent_count - length + index] != code[index]) {
            return 0;
        }
    }
    return 1;
}

static int matched_length(void)
{
    int length;

    for (length = recent_count; length > 0; length--) {
        if (code_begins_with_recent_tail(length)) {
            return length;
        }
    }
    return 0;
}

static void remember(unsigned int pressed)
{
    int index;

    if (recent_count == UNLOCK_CODE_LENGTH) {
        for (index = 1; index < UNLOCK_CODE_LENGTH; index++) {
            recent[index - 1] = recent[index];
        }
        recent_count = recent_count - 1;
    }
    recent[recent_count] = pressed;
    recent_count = recent_count + 1;
}

int unlock_code_take(unsigned int pressed)
{
    int matched;

    if (is_entered || pressed == 0) {
        return UNLOCK_CODE_PASSES;
    }
    remember(pressed);
    matched = matched_length();
    if (matched == UNLOCK_CODE_LENGTH) {
        is_entered = 1;
        return UNLOCK_CODE_ENTERED;
    }
    return matched >= FIRST_HELD_PRESS ? UNLOCK_CODE_HOLDS : UNLOCK_CODE_PASSES;
}

int unlock_code_is_entered(void)
{
    return is_entered;
}

void unlock_code_forget(void)
{
    recent_count = 0;
    is_entered = 0;
}
