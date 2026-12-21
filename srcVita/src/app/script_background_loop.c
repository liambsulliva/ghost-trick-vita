#include <stddef.h>
#include "script_background_loop.h"
#include "script_classes.h"
#include "script_machine.h"

#define PICTURE_PIXELS_PER_TICK 5
#define LAST_POSITION (SCRIPT_BACKGROUND_LOOP_WIDTH - 1)

void script_background_loop_set(struct script_machine *machine, int is_on)
{
    machine->background_loops = is_on;
}

void script_background_loop_report_light(struct script_machine *machine, int unit)
{
    const struct script_free_unit *light;

    light = &machine->free_units[unit];
    if (machine->outputs != NULL && machine->outputs->free_unit_changed != NULL) {
        machine->outputs->free_unit_changed(unit, light->in_use && !light->is_hidden, light->actor.class_id, (float)light->scroll, 0.0f, 0.0f);
    }
}

//* native ops 0x96 to 0x99 call the base object's hide and show (slots 11 and 10) on what is not a scripted object
void script_background_loop_hide_lights(struct script_machine *machine, int should_hide)
{
    int unit;

    for (unit = 0; unit < SCRIPT_FREE_UNIT_MAX; unit++) {
        if (machine->free_units[unit].in_use && script_class_light_pixels_per_tick(machine->free_units[unit].actor.class_id) > 0) {
            machine->free_units[unit].is_hidden = should_hide;
            script_background_loop_report_light(machine, unit);
        }
    }
}

//* native func_0200f1e0 moves the picture and func_02055948 the lights, and both start over instead of carrying the rest
void script_background_loop_step(struct script_machine *machine)
{
    int unit;

    if (!machine->background_loops || machine->soul.is_on || script_machine_world_is_halted(machine)) {
        return;
    }
    machine->background_loop_position = machine->background_loop_position - PICTURE_PIXELS_PER_TICK;
    if (machine->background_loop_position < 0) {
        machine->background_loop_position = LAST_POSITION;
    }
    if (machine->outputs != NULL && machine->outputs->background_loop_moved != NULL) {
        machine->outputs->background_loop_moved(machine->background_loop_position);
    }
    for (unit = 0; unit < SCRIPT_FREE_UNIT_MAX; unit++) {
        struct script_free_unit *light;
        int speed;

        light = &machine->free_units[unit];
        speed = script_class_light_pixels_per_tick(light->actor.class_id);
        if (!light->in_use || speed == 0) {
            continue;
        }
        light->scroll = light->scroll + speed;
        if (light->scroll > LAST_POSITION) {
            light->scroll = 0;
        }
        script_background_loop_report_light(machine, unit);
    }
}
