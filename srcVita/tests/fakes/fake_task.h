#ifndef FAKE_TASK_H
#define FAKE_TASK_H

void fake_task_reset(void);
void fake_task_hold(int should_hold);
//* a finished task still counts as running for this many checks
void fake_task_look_busy(int checks);
int fake_task_is_pending(void);
void fake_task_run_pending(void);

#endif
