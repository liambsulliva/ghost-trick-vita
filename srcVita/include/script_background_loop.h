#ifndef SCRIPT_BACKGROUND_LOOP_H
#define SCRIPT_BACKGROUND_LOOP_H

struct script_machine;

#define SCRIPT_BACKGROUND_LOOP_WIDTH 256

void script_background_loop_set(struct script_machine *machine, int is_on);
void script_background_loop_hide_lights(struct script_machine *machine, int should_hide);
void script_background_loop_report_light(struct script_machine *machine, int unit);
void script_background_loop_step(struct script_machine *machine);

#endif
