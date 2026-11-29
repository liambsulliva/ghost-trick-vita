#ifndef UNLOCK_CODE_H
#define UNLOCK_CODE_H

#define UNLOCK_CODE_LENGTH 10

enum unlock_code_result {
    UNLOCK_CODE_PASSES,
    UNLOCK_CODE_HOLDS,
    UNLOCK_CODE_ENTERED
};

int unlock_code_take(unsigned int pressed);
int unlock_code_is_entered(void);
void unlock_code_forget(void);

#endif
