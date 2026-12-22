#include <math.h>
#include <string.h>
#include <stddef.h>
#include "class_effects.h"
#include "phone_split.h"
#include "script_machine.h"
#include "ds_units.h"

#define FATE_LEVEL_FULL 5
#define BEAM_MODE_COVER_ALPHA 8u
#define BEAM_CREATE_COVER_ALPHA_WORD 13
#define BEAM_CREATE_PLACE_WORD 15
#define BEAM_CREATE_LAYER_WORD 16
#define BEAM_PLACE_BYTE_MASK 0xffu
#define BEAM_PLACE_IN_THE_WORLD 0u
#define FIXED_POINT_BITS 12
#define RADIUS_UNITS_TO_PIXELS (3.0f / 128.0f)
#define BEAM_MODE_WIDTH 1
#define BEAM_MODE_APEX 2
#define BEAM_MODE_BASE 4
#define IRIS_MODE_RADIUS 1u
#define IRIS_MODE_CENTRE 2u
#define IRIS_MODE_ALPHA 4u
#define IRIS_MODE_PLACE 8u
#define IRIS_MODE_NODE 16u
#define IRIS_CREATE_PLACE_WORD 9
#define IRIS_CREATE_NODE_WORD 10
#define IRIS_CREATE_GHOST_VIEW_WORD 12
#define IRIS_PLACE_BYTE_MASK 0xffu
#define IRIS_PLACE_MOST_AS_A_BYTE 0xffu
#define IRIS_NODE_FIRST_FIXED_VALUE 0x1000u
#define LIGHT_X_WITH_NO_SOUL_CORE (-1024.0f)
#define LIGHT_ALPHA_FRACTION_BITS 12
#define KEEP_CAMERA_AXIS 0xffffu
#define CAMERA_CUT_SPEED 0x3e8000
#define BACKGROUND_TARGET "BG"
#define SELF_TARGET_MARK '?'
#define FRAMING_FARTHEST_FROM_CORE 120
#define FRAMING_ABOVE_THE_MIDDLE 20
#define SHAKE_DIRECTION_COUNT 8
#define SHAKE_TICKS_PER_DIRECTION 4
#define SHAKE_LEVEL_SCALED_MOST 3

static const signed char shake_directions[SHAKE_DIRECTION_COUNT][2] = {
    { 1, 0 }, { 0, 1 }, { 1, 1 }, { -1, 0 }, { 0, -1 }, { -1, -1 }, { -1, 1 }, { 1, -1 }
};
#define RADIANS_TO_DEGREES 57.29578f
#define DEGREES_PER_TURN 360.0f
#define ANGLE_UNITS_PER_TURN 65536.0f
#define CAMERA_BAND_UNUSED 0xffff
#define CAMERA_BAND_SNAP_MARGIN 16
#define CAMERA_BAND_SNAP_MOST 4
#define SOUL_CAMERA_RETURN_SPEED_FIXED 0x4000
#define CAMERA_HOME_SPEED_FIXED 0x10000
#define BALLOON_PAN_SPEED_FIXED 0x10000
#define CAMERA_END_ARG "end"
#define CAMERA_HOME_END_ARG "custom cancel"
#define NO_CAMERA_HOME 0xffffu
#define CORE_PAN_LEFT_OF_THE_CORE 128
#define CORE_PAN_ABOVE_THE_CORE 96

static int signed_word(unsigned int word)
{
    return word >= 0x8000u ? (int)word - 0x10000 : (int)word;
}

static float fixed_to_float(unsigned int value)
{
    return (float)(int)value / ((float)NATIVE_FIXED_ONE);
}

static float radius_to_pixels(unsigned int value)
{
    return (float)value * RADIUS_UNITS_TO_PIXELS;
}

void script_machine_node_position(const struct script_object *object, int node, float *x, float *y)
{
    float node_x;
    float node_y;

    node_x = 0.0f;
    node_y = 0.0f;
    if (node == SCRIPT_FIRST_CORE_NODE && object->actor.has_core) {
        node_x = (float)object->actor.core_x;
        node_y = (float)object->actor.core_y;
    } else if (node == SCRIPT_FIRST_CORE_NODE + 1 && object->actor.has_second_core) {
        node_x = (float)object->actor.second_core_x;
        node_y = (float)object->actor.second_core_y;
    } else if (node >= 0 && node < SCRIPT_ACTOR_POINT_MAX) {
        node_x = (float)object->actor.points[node][0];
        node_y = (float)object->actor.points[node][1];
    }
    *x = (float)object->actor.x + node_x;
    *y = (float)object->actor.y + node_y;
}

static void forget_the_anchor_of(struct script_machine *machine, const char *name)
{
    int index;

    for (index = 0; index < SCRIPT_ANCHORED_EFFECT_MAX; index++) {
        if (machine->anchored_effects[index].name != NULL && (strcmp(name, "*") == 0 || strcmp(machine->anchored_effects[index].name, name) == 0)) {
            machine->anchored_effects[index].name = NULL;
        }
    }
}

float script_machine_turn_degrees(unsigned int word)
{
    return (float)(word & 0xffffu) * DEGREES_PER_TURN / ANGLE_UNITS_PER_TURN;
}

//* native func_02066574 turns against the clock by the effect's own angle, and a mirrored effect the other way round
static float turn_of_effect(float own_degrees, float aim_degrees, int is_mirrored)
{
    return is_mirrored ? own_degrees - aim_degrees : aim_degrees - own_degrees;
}

//* native func_02052ad8 gives these to the new sprite alone, so effects that share a name keep their own
static void set_up_effect(struct script_machine *machine, const char *name, const struct script_effect_setup *setup)
{
    if (machine->outputs->effect_set_up != NULL) {
        machine->outputs->effect_set_up(name, setup);
    }
}

static void anchor_effect(struct script_machine *machine, const struct script_object *object, const char *name, const struct script_effect_hold *hold, float offset_x, float offset_y)
{
    int index;

    for (index = 0; index < SCRIPT_ANCHORED_EFFECT_MAX; index++) {
        struct script_anchored_effect *anchored;

        anchored = &machine->anchored_effects[index];
        if (anchored->name == NULL) {
            anchored->name = name;
            anchored->object_index = (int)(object - machine->objects);
            anchored->node = hold->node;
            anchored->aim_node = hold->aim_node;
            anchored->offset_x = offset_x;
            anchored->offset_y = offset_y;
            anchored->own_degrees = hold->own_degrees;
            anchored->is_mirrored = hold->is_mirrored;
            return;
        }
    }
}

static void move_an_anchored_effect(struct script_machine *machine, const struct script_anchored_effect *anchored)
{
    const struct script_object *object;
    float x;
    float y;
    float aim_degrees;

    object = &machine->objects[anchored->object_index];
    script_machine_node_position(object, anchored->node, &x, &y);
    x = x + anchored->offset_x;
    y = y + anchored->offset_y;
    aim_degrees = 0.0f;
    if (anchored->aim_node >= 0) {
        float aim_x;
        float aim_y;

        script_machine_node_position(object, anchored->aim_node, &aim_x, &aim_y);
        aim_degrees = atan2f(aim_y - y, aim_x - x) * RADIANS_TO_DEGREES;
    }
    if (machine->outputs->effect_moved != NULL) {
        machine->outputs->effect_moved(anchored->name, x, y, aim_degrees);
    }
    if (machine->outputs->effect_turned != NULL) {
        int is_mirrored;

        is_mirrored = anchored->is_mirrored != object->actor.is_flipped;
        machine->outputs->effect_turned(anchored->name, turn_of_effect(anchored->own_degrees, aim_degrees, is_mirrored), is_mirrored);
    }
}

void script_machine_move_anchored_effects(struct script_machine *machine)
{
    int index;

    for (index = 0; index < SCRIPT_ANCHORED_EFFECT_MAX; index++) {
        if (machine->anchored_effects[index].name != NULL) {
            move_an_anchored_effect(machine, &machine->anchored_effects[index]);
        }
    }
}

//* native func_02007cd4 places the effects of a motion table, and turns over only the ones that let go of their actor
void script_machine_spawn_table_effect(struct script_machine *machine, struct script_object *object, int effect_id, float offset_x, float offset_y, const char *name, const struct script_effect_hold *hold)
{
    struct script_effect_setup setup = { .level = CLASS_EFFECT_DEFAULT_LEVEL, .scale_x = 1.0f, .scale_y = 1.0f };
    int is_flipped;
    float x;
    float y;

    if (machine->outputs->effect_spawned == NULL || name == NULL) {
        return;
    }
    is_flipped = object->actor.is_flipped != 0;
    script_machine_node_position(object, hold->node >= 0 ? hold->node : 0, &x, &y);
    x = x + (is_flipped && hold->node < 0 ? -offset_x : offset_x);
    forget_the_anchor_of(machine, name);
    machine->outputs->effect_spawned(effect_id, name, x, y + offset_y);
    setup.is_mirrored = hold->is_mirrored != is_flipped;
    setup.degrees = turn_of_effect(hold->own_degrees, 0.0f, setup.is_mirrored);
    set_up_effect(machine, name, &setup);
    if (hold->node >= 0) {
        anchor_effect(machine, object, name, hold, offset_x, offset_y);
    }
}

//* only uTelephoneChangeEffect reads these two words as the side it opens from and how it places the old room
static void spawn_phone_split(struct script_machine *machine, const unsigned int *words, const char *name, float x, float y)
{
    struct phone_split_request request;

    if (machine->outputs->phone_split_spawned == NULL) {
        return;
    }
    request.x = x;
    request.y = y;
    request.opens_from_the_right = words[13] != 0;
    request.places_the_picture = words[12] != 0;
    request.keeps_the_picture = words[0] == PHONE_SPLIT_THAT_KEEPS_THE_OLD_ROOM;
    machine->outputs->phone_split_spawned((int)words[0], name, &request);
}

static void spawn_effect(struct script_machine *machine, struct script_vm *vm, const unsigned int *words)
{
    const struct script_object *object;
    struct script_effect_hold hold;
    struct script_effect_setup setup;
    const char *name;
    float x;
    float y;
    float offset_x;
    float offset_y;
    int has_actor;
    int holds_on;

    name = script_machine_string(machine, vm, words[9]);
    if (name == NULL) {
        return;
    }
    offset_x = fixed_to_float(script_machine_u32(words, 1));
    offset_y = fixed_to_float(script_machine_u32(words, 3));
    x = offset_x;
    y = offset_y;
    object = script_machine_current_object(machine, vm);
    has_actor = object != NULL && object->actor.exists;
    hold.node = has_actor ? signed_word(words[10]) : -1;
    hold.aim_node = signed_word(words[11]);
    hold.own_degrees = script_machine_turn_degrees(words[12]);
    hold.is_mirrored = words[13] != 0;
    holds_on = hold.node >= 0 && words[15] == 0;
    if (hold.node >= 0) {
        script_machine_node_position(object, hold.node, &x, &y);
        x = x + (object->actor.is_flipped && !holds_on ? -offset_x : offset_x);
        y = y + offset_y;
    }
    script_soul_effect_spawned(machine, (int)words[0], name, x, y, signed_word(words[12]));
    if (machine->outputs->effect_spawned == NULL) {
        return;
    }
    forget_the_anchor_of(machine, name);
    machine->outputs->effect_spawned((int)words[0], name, x, y);
    setup.is_mirrored = holds_on ? hold.is_mirrored != object->actor.is_flipped : hold.is_mirrored;
    setup.degrees = turn_of_effect(hold.own_degrees, 0.0f, setup.is_mirrored);
    setup.level = signed_word(words[14]);
    setup.is_flipped = has_actor ? object->actor.is_flipped : 0;
    setup.scale_x = fixed_to_float(script_machine_u32(words, 5));
    setup.scale_y = fixed_to_float(script_machine_u32(words, 7));
    setup.runs_in_a_halted_world = signed_word(words[16]) > 0;
    set_up_effect(machine, name, &setup);
    if (words[0] == PHONE_SPLIT_THAT_KEEPS_THE_OLD_ROOM || words[0] == PHONE_SPLIT_THAT_DROPS_THE_OLD_ROOM) {
        spawn_phone_split(machine, words, name, x, y);
    }
    if (holds_on) {
        anchor_effect(machine, object, name, &hold, offset_x, offset_y);
    }
}

static void delete_effect(struct script_machine *machine, struct script_vm *vm, const unsigned int *words)
{
    const char *name;

    name = script_machine_string(machine, vm, words[0]);
    if (name != NULL) {
        script_pills_effect_deleted(machine, name);
        script_soul_effect_deleted(machine, name);
        forget_the_anchor_of(machine, name);
    }
    if (name != NULL && machine->outputs->effect_deleted != NULL) {
        machine->outputs->effect_deleted(name);
    }
}

static float cover_alpha_of(unsigned int fixed_alpha)
{
    return (float)(fixed_alpha >> FIXED_POINT_BITS) / ((float)NATIVE_ALPHA_FULL);
}

static void create_beam(struct script_machine *machine, struct script_vm *vm, const unsigned int *words)
{
    const char *name;

    name = script_machine_string(machine, vm, words[0]);
    if (name != NULL && machine->outputs->beam_created != NULL) {
        machine->outputs->beam_created(name, fixed_to_float(script_machine_u32(words, 1)), fixed_to_float(script_machine_u32(words, 3)), fixed_to_float(script_machine_u32(words, 5)), fixed_to_float(script_machine_u32(words, 7)), radius_to_pixels(script_machine_u32(words, 9)), cover_alpha_of(script_machine_u32(words, BEAM_CREATE_COVER_ALPHA_WORD)));
    }
    if (name != NULL && machine->outputs->beam_pinned != NULL) {
        machine->outputs->beam_pinned(name, (words[BEAM_CREATE_PLACE_WORD] & BEAM_PLACE_BYTE_MASK) != BEAM_PLACE_IN_THE_WORLD);
    }
    if (name != NULL && machine->outputs->beam_layered != NULL) {
        machine->outputs->beam_layered(name, signed_word(words[BEAM_CREATE_LAYER_WORD]));
    }
}

static void ramp_beam(struct script_machine *machine, struct script_vm *vm, const unsigned int *words)
{
    const char *name;
    unsigned int mode;
    int ticks;

    name = script_machine_string(machine, vm, words[0]);
    if (name == NULL) {
        return;
    }
    ticks = (int)script_machine_u32(words, 5);
    mode = script_machine_u32(words, 7);
    if (mode == BEAM_MODE_WIDTH) {
        if (machine->outputs->beam_width_ramped != NULL) {
            machine->outputs->beam_width_ramped(name, radius_to_pixels(script_machine_u32(words, 1)), ticks);
        }
    } else if (mode == BEAM_MODE_BASE) {
        if (machine->outputs->beam_base_ramped != NULL) {
            machine->outputs->beam_base_ramped(name, fixed_to_float(script_machine_u32(words, 1)), fixed_to_float(script_machine_u32(words, 3)), ticks);
        }
    } else if (mode == BEAM_MODE_APEX) {
        if (machine->outputs->beam_apex_ramped != NULL) {
            machine->outputs->beam_apex_ramped(name, fixed_to_float(script_machine_u32(words, 1)), fixed_to_float(script_machine_u32(words, 3)), ticks);
        }
    } else if (mode == BEAM_MODE_COVER_ALPHA) {
        if (machine->outputs->beam_cover_ramped != NULL) {
            machine->outputs->beam_cover_ramped(name, cover_alpha_of(script_machine_u32(words, 1)), ticks);
        }
    }
}

static void delete_beam(struct script_machine *machine, struct script_vm *vm, const unsigned int *words)
{
    const char *name;

    name = script_machine_string(machine, vm, words[0]);
    if (name != NULL && machine->outputs->beam_deleted != NULL) {
        machine->outputs->beam_deleted(name);
    }
}

static float light_alpha(unsigned int fixed_alpha)
{
    return (float)(fixed_alpha >> LIGHT_ALPHA_FRACTION_BITS) / ((float)NATIVE_ALPHA_FULL);
}

static struct script_light *light_named(struct script_machine *machine, const char *name, int should_add)
{
    struct script_light *free_light;
    int index;

    free_light = NULL;
    for (index = 0; index < SCRIPT_LIGHT_MAX; index++) {
        if (machine->lights[index].name == NULL) {
            if (free_light == NULL) {
                free_light = &machine->lights[index];
            }
        } else if (strcmp(machine->lights[index].name, name) == 0) {
            return &machine->lights[index];
        }
    }
    if (!should_add || free_light == NULL) {
        return NULL;
    }
    free_light->name = name;
    free_light->place = SCRIPT_LIGHT_IN_THE_WORLD;
    free_light->object_index = SCRIPT_LIGHT_NO_OWNER;
    free_light->node = -1;
    return free_light;
}

static int object_index_of(const struct script_machine *machine, const struct script_object *object)
{
    return object == NULL ? SCRIPT_LIGHT_NO_OWNER : (int)(object - machine->objects);
}

static int light_follows_something(const struct script_light *light)
{
    return light->place == SCRIPT_LIGHT_ON_THE_SOUL_CORE || (light->object_index != SCRIPT_LIGHT_NO_OWNER && light->node >= 0);
}

static void place_light(struct script_machine *machine, const struct script_light *light)
{
    float x;
    float y;

    if (machine->outputs->iris_pinned != NULL) {
        machine->outputs->iris_pinned(light->name, light->place == SCRIPT_LIGHT_ON_THE_SCREEN);
    }
    if (machine->outputs->iris_placed == NULL || !light_follows_something(light)) {
        return;
    }
    x = 0.0f;
    y = 0.0f;
    if (light->place == SCRIPT_LIGHT_ON_THE_SOUL_CORE) {
        int soul_slot;
        int soul_object;

        soul_object = script_soul_core_the_scripts_see(machine, &soul_slot);
        if (soul_object >= 0 && machine->objects[soul_object].actor.exists) {
            script_machine_node_position(&machine->objects[soul_object], SCRIPT_FIRST_CORE_NODE + soul_slot, &x, &y);
        } else {
            x = LIGHT_X_WITH_NO_SOUL_CORE;
        }
    } else if (light->object_index != SCRIPT_LIGHT_NO_OWNER && light->node >= 0) {
        const struct script_object *owner;

        owner = &machine->objects[light->object_index];
        if (owner->is_deleted || !owner->actor.exists) {
            return;
        }
        script_machine_node_position(owner, light->node, &x, &y);
    }
    machine->outputs->iris_placed(light->name, x, y);
}

void script_machine_move_lights(struct script_machine *machine)
{
    int index;

    for (index = 0; index < SCRIPT_LIGHT_MAX; index++) {
        if (machine->lights[index].name != NULL && light_follows_something(&machine->lights[index])) {
            place_light(machine, &machine->lights[index]);
        }
    }
}

static void create_iris(struct script_machine *machine, struct script_vm *vm, const unsigned int *words)
{
    struct script_light *light;
    const char *name;

    name = script_machine_string(machine, vm, words[0]);
    if (name == NULL) {
        return;
    }
    if (machine->outputs->iris_created != NULL) {
        machine->outputs->iris_created(name, fixed_to_float(script_machine_u32(words, 1)), fixed_to_float(script_machine_u32(words, 3)), radius_to_pixels(script_machine_u32(words, 5)), light_alpha(script_machine_u32(words, 7)), words[IRIS_CREATE_GHOST_VIEW_WORD] != 0);
    }
    light = light_named(machine, name, 1);
    if (light == NULL) {
        script_machine_note(machine, vm, "too_many_lights", name);
        return;
    }
    light->place = (int)(words[IRIS_CREATE_PLACE_WORD] & IRIS_PLACE_BYTE_MASK);
    light->node = signed_word(words[IRIS_CREATE_NODE_WORD]);
    light->object_index = light->node >= 0 ? object_index_of(machine, script_machine_current_object(machine, vm)) : SCRIPT_LIGHT_NO_OWNER;
    place_light(machine, light);
}

static void ramp_iris(struct script_machine *machine, struct script_vm *vm, const unsigned int *words)
{
    struct script_light *light;
    const char *name;
    unsigned int mode;
    unsigned int value;
    int ticks;

    name = script_machine_string(machine, vm, words[0]);
    if (name == NULL) {
        return;
    }
    mode = script_machine_u32(words, 7);
    value = script_machine_u32(words, 1);
    ticks = script_machine_u32(words, 5) == 0u ? 1 : (int)script_machine_u32(words, 5);
    switch (mode) {
    case IRIS_MODE_RADIUS:
        if (machine->outputs->iris_radius_ramped != NULL) {
            machine->outputs->iris_radius_ramped(name, radius_to_pixels(value), ticks);
        }
        break;
    case IRIS_MODE_CENTRE:
        if (machine->outputs->iris_moved != NULL) {
            machine->outputs->iris_moved(name, fixed_to_float(value), fixed_to_float(script_machine_u32(words, 3)), ticks);
        }
        break;
    case IRIS_MODE_ALPHA:
        if (machine->outputs->iris_alpha_ramped != NULL) {
            machine->outputs->iris_alpha_ramped(name, light_alpha(value), ticks);
        }
        break;
    case IRIS_MODE_PLACE:
    case IRIS_MODE_NODE:
        light = light_named(machine, name, 0);
        if (light == NULL) {
            break;
        }
        if (mode == IRIS_MODE_PLACE) {
            light->place = (int)((value > IRIS_PLACE_MOST_AS_A_BYTE ? value >> FIXED_POINT_BITS : value) & IRIS_PLACE_BYTE_MASK);
        } else {
            light->node = signed_word(value >= IRIS_NODE_FIRST_FIXED_VALUE ? value >> FIXED_POINT_BITS : value);
            light->object_index = object_index_of(machine, script_machine_current_object(machine, vm));
        }
        place_light(machine, light);
        break;
    default:
        break;
    }
}

static void delete_iris(struct script_machine *machine, struct script_vm *vm, const unsigned int *words)
{
    const char *name;

    name = script_machine_string(machine, vm, words[0]);
    if (name != NULL) {
        struct script_light *light;

        light = light_named(machine, name, 0);
        if (light != NULL) {
            light->name = NULL;
        }
    }
    if (name != NULL && machine->outputs->iris_deleted != NULL) {
        machine->outputs->iris_deleted(name);
    }
}

static int clamped_axis(int value, int room_size, int view_size)
{
    int largest;

    if (room_size <= 0) {
        return value;
    }
    largest = room_size > view_size ? room_size - view_size : 0;
    if (value > largest) {
        return largest;
    }
    return value < 0 ? 0 : value;
}

static int clamped_x(const struct script_machine *machine, int x)
{
    return clamped_axis(x, machine->room >= 0 && machine->room < SCRIPT_ROOM_ID_MAX ? machine->room_bounds[machine->room].width : 0, DS_VIEW_WIDTH);
}

static int clamped_y(const struct script_machine *machine, int y)
{
    return clamped_axis(y, machine->room >= 0 && machine->room < SCRIPT_ROOM_ID_MAX ? machine->room_bounds[machine->room].height : 0, DS_VIEW_HEIGHT);
}

static void reset_camera_bands(struct script_machine *machine)
{
    int index;

    for (index = 0; index < SCRIPT_CAMERA_BAND_MAX; index++) {
        machine->camera_band_keys[index] = CAMERA_BAND_UNUSED;
        machine->camera_band_values[index] = CAMERA_BAND_UNUSED;
    }
}

static void set_camera_band(struct script_machine *machine, int key, int value)
{
    int index;
    int later;

    for (index = 0; index < SCRIPT_CAMERA_BAND_MAX; index++) {
        if (machine->camera_band_keys[index] == key) {
            machine->camera_band_values[index] = value;
            return;
        }
        if (machine->camera_band_keys[index] > key) {
            for (later = SCRIPT_CAMERA_BAND_MAX - 1; later > index; later--) {
                machine->camera_band_keys[later] = machine->camera_band_keys[later - 1];
                machine->camera_band_values[later] = machine->camera_band_values[later - 1];
            }
            machine->camera_band_keys[index] = key;
            machine->camera_band_values[index] = value;
            return;
        }
    }
}

static int band_holding(const struct script_machine *machine, int object_y)
{
    int index;

    for (index = 0; index < SCRIPT_CAMERA_BAND_MAX; index++) {
        if (machine->camera_band_keys[index] > object_y && machine->camera_band_values[index] < object_y) {
            return index;
        }
    }
    return -1;
}

int script_machine_camera_band_snap(const struct script_machine *machine, int object_y)
{
    int band;
    int wanted_bottom;
    int bottom;
    int step;

    if (machine->camera_snap_is_off) {
        return 0;
    }
    band = band_holding(machine, object_y);
    if (band < 0 || machine->camera_band_keys[band] - CAMERA_BAND_SNAP_MARGIN < object_y) {
        return 0;
    }
    wanted_bottom = machine->camera_band_keys[band] + machine->world_origin_y;
    bottom = machine->camera_y + DS_VIEW_HEIGHT;
    step = wanted_bottom - bottom;
    if (step > CAMERA_BAND_SNAP_MOST) {
        return CAMERA_BAND_SNAP_MOST;
    }
    return step < -CAMERA_BAND_SNAP_MOST ? -CAMERA_BAND_SNAP_MOST : step;
}

static void load_room(struct script_machine *machine, const unsigned int *words)
{
    machine->room = (int)words[0];
    machine->room_was_just_loaded = 1;
    machine->pan_is_active = 0;
    reset_camera_bands(machine);
    if (machine->room >= 0 && machine->room < SCRIPT_ROOM_ID_MAX) {
        const struct script_room_bounds *bounds;
        int index;

        bounds = &machine->room_bounds[machine->room];
        for (index = 0; index < bounds->band_count; index++) {
            set_camera_band(machine, bounds->band_keys[index], bounds->band_values[index]);
        }
    }
    if (words[1] != KEEP_CAMERA_AXIS) {
        machine->camera_x = machine->world_origin_x + signed_word(words[1]);
    }
    if (words[2] != KEEP_CAMERA_AXIS) {
        machine->camera_y = machine->world_origin_y + signed_word(words[2]);
    }
    machine->camera_x = clamped_x(machine, machine->camera_x);
    machine->camera_y = clamped_y(machine, machine->camera_y);
    if (machine->swirl_is_black) {
        script_machine_set_swirl(machine, 0);
    }
    if (machine->outputs->room_loaded != NULL) {
        machine->outputs->room_loaded((int)words[0], machine->camera_x, machine->camera_y);
    }
}

static void cut_camera(struct script_machine *machine, const unsigned int *words)
{
    machine->pan_is_active = 0;
    machine->camera_x = clamped_x(machine, machine->world_origin_x + signed_word(words[0]));
    machine->camera_y = clamped_y(machine, machine->world_origin_y + signed_word(words[1]));
    if (machine->outputs->camera_cut != NULL) {
        machine->outputs->camera_cut(machine->camera_x, machine->camera_y);
    }
}

static void begin_pan_that_ends_with(struct script_machine *machine, int target_x, int target_y, int speed_fixed, int sends_hosei_end, const char *end_arg)
{
    int delta_x;
    int delta_y;
    int longest;
    int ticks;

    target_x = clamped_x(machine, target_x);
    target_y = clamped_y(machine, target_y);
    delta_x = target_x - machine->camera_x;
    delta_y = target_y - machine->camera_y;
    if (speed_fixed >= CAMERA_CUT_SPEED || (delta_x == 0 && delta_y == 0)) {
        machine->camera_x = target_x;
        machine->camera_y = target_y;
        machine->pan_is_active = 0;
        if (machine->outputs->camera_moved != NULL) {
            machine->outputs->camera_moved(target_x, target_y);
        }
        script_machine_send(machine, "*", "camera", end_arg);
        if (sends_hosei_end) {
            script_machine_send(machine, "*", "SYSTEM", "hosei end");
        }
        return;
    }
    if (speed_fixed <= 0) {
        speed_fixed = NATIVE_FIXED_ONE;
    }
    longest = delta_x < 0 ? -delta_x : delta_x;
    if ((delta_y < 0 ? -delta_y : delta_y) > longest) {
        longest = delta_y < 0 ? -delta_y : delta_y;
    }
    ticks = (longest * NATIVE_FIXED_ONE) / speed_fixed;
    if (ticks < 1) {
        ticks = 1;
    }
    machine->pan_is_active = 1;
    machine->pan_moves_during_the_pause = machine->pause_bit;
    machine->pan_ticks_left = ticks;
    machine->pan_x_fixed = machine->camera_x * NATIVE_FIXED_ONE;
    machine->pan_y_fixed = machine->camera_y * NATIVE_FIXED_ONE;
    machine->pan_step_x_fixed = delta_x * NATIVE_FIXED_ONE / ticks;
    machine->pan_step_y_fixed = delta_y * NATIVE_FIXED_ONE / ticks;
    machine->pan_target_x = target_x;
    machine->pan_target_y = target_y;
    machine->pan_sends_hosei_end = sends_hosei_end;
    machine->pan_end_arg = end_arg;
}

static void begin_pan(struct script_machine *machine, int target_x, int target_y, int speed_fixed, int sends_hosei_end)
{
    begin_pan_that_ends_with(machine, target_x, target_y, speed_fixed, sends_hosei_end, CAMERA_END_ARG);
}

static void pan_to_position(struct script_machine *machine, const unsigned int *words)
{
    int target_x;
    int target_y;

    target_x = words[0] == KEEP_CAMERA_AXIS ? machine->camera_x : machine->world_origin_x + signed_word(words[0]);
    target_y = words[1] == KEEP_CAMERA_AXIS ? machine->camera_y : machine->world_origin_y + signed_word(words[1]);
    begin_pan(machine, target_x, target_y, (int)script_machine_u32(words, 2), 0);
}

static void pan_to_object(struct script_machine *machine, struct script_vm *vm, const unsigned int *words)
{
    const char *name;
    const struct script_object *object;
    float node_x;
    float node_y;
    int target_x;
    int target_y;
    int soul_object;
    int soul_slot;
    int takes_the_soul_core;

    name = script_machine_string(machine, vm, words[0]);
    if (name == NULL) {
        return;
    }
    //* native func_02028170 reads ? as the script's own object, and func_0200faa4 takes the soul's core for node -1
    object = name[0] == SELF_TARGET_MARK ? script_machine_current_object(machine, vm) : script_machine_find_object(machine, name);
    soul_object = script_soul_core_the_scripts_see(machine, &soul_slot);
    takes_the_soul_core = object != NULL && signed_word(words[1]) < 0 && soul_object >= 0;
    if (object == NULL || (!object->actor.exists && !takes_the_soul_core)) {
        script_machine_send(machine, "*", "SYSTEM", "hosei end");
        return;
    }
    if (takes_the_soul_core) {
        script_machine_node_position(&machine->objects[soul_object], SCRIPT_FIRST_CORE_NODE + soul_slot, &node_x, &node_y);
    } else {
        script_machine_node_position(object, signed_word(words[1]), &node_x, &node_y);
    }
    target_x = signed_word(words[2]) < 0 ? machine->camera_x : machine->world_origin_x + (int)node_x - signed_word(words[2]);
    target_y = signed_word(words[3]) < 0 ? machine->camera_y : machine->world_origin_y + (int)node_y - signed_word(words[3]);
    begin_pan(machine, target_x, target_y, (int)script_machine_u32(words, 4), 1);
}

static int camera_top_for_the_core(const struct script_machine *machine, int core_y)
{
    int band;
    int top;

    band = band_holding(machine, core_y);
    top = band >= 0 ? machine->camera_band_keys[band] - DS_VIEW_HEIGHT : core_y - CORE_PAN_ABOVE_THE_CORE;
    return top < 0 ? 0 : top;
}

void script_machine_pan_to_the_soul_core(struct script_machine *machine, int speed_fixed)
{
    float core_x;
    float core_y;
    int soul_object;
    int soul_slot;

    soul_object = script_soul_core_the_scripts_see(machine, &soul_slot);
    if (soul_object < 0 || soul_object >= machine->object_count) {
        return;
    }
    script_machine_node_position(&machine->objects[soul_object], SCRIPT_FIRST_CORE_NODE + soul_slot, &core_x, &core_y);
    begin_pan(machine, machine->world_origin_x + (int)core_x - CORE_PAN_LEFT_OF_THE_CORE, machine->world_origin_y + camera_top_for_the_core(machine, (int)core_y), speed_fixed, 1);
}

static void follow_the_current_actor(struct script_machine *machine, const struct script_vm *vm)
{
    const struct script_object *object;

    object = script_machine_current_object(machine, vm);
    if (object != NULL && object->actor.exists) {
        machine->camera_follow_object = (int)(object - machine->objects);
    }
}

static void frame_the_core_and_the_followed_actor(struct script_machine *machine, const unsigned int *words)
{
    float core_x;
    float core_y;
    float followed_x;
    float followed_y;
    int middle_x;
    int target_y;
    int speed;
    int soul_object;
    int soul_slot;

    soul_object = script_soul_core_the_scripts_see(machine, &soul_slot);
    if (soul_object < 0 || machine->camera_follow_object == SCRIPT_NO_SELECTION || !machine->objects[machine->camera_follow_object].actor.exists) {
        return;
    }
    script_machine_node_position(&machine->objects[soul_object], SCRIPT_FIRST_CORE_NODE + soul_slot, &core_x, &core_y);
    script_machine_node_position(&machine->objects[machine->camera_follow_object], 0, &followed_x, &followed_y);
    middle_x = (int)((core_x + followed_x) / 2.0f);
    if ((float)middle_x - core_x > FRAMING_FARTHEST_FROM_CORE || core_x - (float)middle_x > FRAMING_FARTHEST_FROM_CORE) {
        return;
    }
    speed = (int)script_machine_u32(words, 0);
    target_y = machine->camera_y;
    if (speed < 0) {
        target_y = machine->world_origin_y + (int)((core_y + followed_y) / 2.0f) - DS_VIEW_HEIGHT / 2 - FRAMING_ABOVE_THE_MIDDLE;
        speed = -speed;
    }
    begin_pan(machine, machine->world_origin_x + middle_x - DS_VIEW_WIDTH / 2, target_y, speed, 0);
}

void script_machine_set_world_origin(struct script_machine *machine, int x, int y)
{
    machine->world_origin_x = x;
    machine->world_origin_y = y;
    if (machine->outputs->world_origin_changed != NULL) {
        machine->outputs->world_origin_changed(x, y);
    }
}

void script_machine_pan_camera_back_to(struct script_machine *machine, int x, int y)
{
    begin_pan(machine, x, y, SOUL_CAMERA_RETURN_SPEED_FIXED, 0);
}

void script_machine_pan_camera_to_balloon_owner(struct script_machine *machine, const struct script_object *owner)
{
    float node_x;
    float node_y;

    script_machine_node_position(owner, 0, &node_x, &node_y);
    begin_pan(machine, machine->world_origin_x + (int)node_x - CORE_PAN_LEFT_OF_THE_CORE, machine->world_origin_y + camera_top_for_the_core(machine, (int)node_y), BALLOON_PAN_SPEED_FIXED, 0);
}

int script_machine_pan_camera_home(struct script_machine *machine)
{
    if (!machine->camera_home_is_set) {
        return 0;
    }
    begin_pan_that_ends_with(machine, machine->camera_home_x, machine->camera_home_y, CAMERA_HOME_SPEED_FIXED, 0, CAMERA_HOME_END_ARG);
    return 1;
}

static void set_camera_home(struct script_machine *machine, const unsigned int *words)
{
    if (words[0] == NO_CAMERA_HOME || words[1] == NO_CAMERA_HOME) {
        machine->camera_home_is_set = 0;
        return;
    }
    machine->camera_home_is_set = 1;
    machine->camera_home_x = signed_word(words[0]);
    machine->camera_home_y = signed_word(words[1]);
}

static void restore_the_saved_camera(struct script_machine *machine)
{
    machine->pan_is_active = 0;
    machine->camera_x = clamped_x(machine, machine->script_saved_camera_x + machine->world_origin_x);
    machine->camera_y = clamped_y(machine, machine->script_saved_camera_y + machine->world_origin_y);
    if (machine->outputs->camera_cut != NULL) {
        machine->outputs->camera_cut(machine->camera_x, machine->camera_y);
    }
}

void script_machine_nearest_camera(const struct script_machine *machine, int *x, int *y)
{
    *x = clamped_x(machine, *x);
    *y = clamped_y(machine, *y);
}

int script_machine_camera_can_scroll(const struct script_machine *machine, int delta_x, int delta_y)
{
    return clamped_x(machine, machine->camera_x + delta_x) != machine->camera_x || clamped_y(machine, machine->camera_y + delta_y) != machine->camera_y;
}

void script_machine_scroll_camera(struct script_machine *machine, int delta_x, int delta_y)
{
    machine->camera_x = clamped_x(machine, machine->camera_x + delta_x);
    machine->camera_y = clamped_y(machine, machine->camera_y + delta_y);
    if (machine->outputs->camera_moved != NULL) {
        machine->outputs->camera_moved(machine->camera_x, machine->camera_y);
    }
}

static unsigned int next_shake_direction(struct script_machine *machine)
{
    machine->shake_random = machine->shake_random * 1103515245u + 12345u;
    return (machine->shake_random >> 16) % SHAKE_DIRECTION_COUNT;
}

static int shake_scale(int level)
{
    return level >= 1 && level <= SHAKE_LEVEL_SCALED_MOST ? level + 1 : 1;
}

static int step_shake(struct script_machine *machine)
{
    int old_x;
    int old_y;
    unsigned int direction;

    old_x = machine->shake_offset_x;
    old_y = machine->shake_offset_y;
    if (machine->shake_ticks_left <= 0) {
        machine->shake_offset_x = 0;
        machine->shake_offset_y = 0;
    } else {
        machine->shake_ticks_left = machine->shake_ticks_left - 1;
        if (machine->shake_ticks_left == 0) {
            machine->shake_offset_x = 0;
            machine->shake_offset_y = 0;
        } else if (machine->shake_ticks_left % SHAKE_TICKS_PER_DIRECTION == 0) {
            direction = next_shake_direction(machine);
            machine->shake_offset_x = shake_directions[direction][0] * shake_scale(machine->shake_level);
            machine->shake_offset_y = shake_directions[direction][1] * shake_scale(machine->shake_level);
        }
    }
    return machine->shake_offset_x != old_x || machine->shake_offset_y != old_y;
}

static void show_camera(struct script_machine *machine)
{
    if (machine->outputs->camera_moved != NULL) {
        machine->outputs->camera_moved(machine->camera_x, machine->camera_y);
    }
    if (machine->outputs->camera_shaken != NULL) {
        machine->outputs->camera_shaken(machine->shake_offset_x, machine->shake_offset_y);
    }
}

static void place_the_ending_picture(struct script_machine *machine, int x_fixed, int y_fixed)
{
    struct script_ending_picture *picture;

    picture = &machine->ending_picture;
    picture->x_fixed = x_fixed;
    picture->y_fixed = y_fixed;
    picture->ticks_left = 0;
}

static void show_the_ending_picture(struct script_machine *machine, const unsigned int *words)
{
    machine->ending_picture.is_shown = 1;
    machine->ending_picture.id = (int)words[0];
    place_the_ending_picture(machine, signed_word(words[1]) * NATIVE_FIXED_ONE, signed_word(words[2]) * NATIVE_FIXED_ONE);
}

static int fixed_distance(int from, int to)
{
    return to < from ? from - to : to - from;
}

static void slide_the_ending_picture(struct script_machine *machine, const unsigned int *words)
{
    struct script_ending_picture *picture;
    int speed_fixed;
    int longest;

    picture = &machine->ending_picture;
    speed_fixed = (int)script_machine_u32(words, 2);
    if (speed_fixed <= 0) {
        speed_fixed = NATIVE_FIXED_ONE;
    }
    picture->target_x_fixed = 0;
    picture->target_y_fixed = 0;
    longest = fixed_distance(picture->x_fixed, picture->target_x_fixed);
    if (fixed_distance(picture->y_fixed, picture->target_y_fixed) > longest) {
        longest = fixed_distance(picture->y_fixed, picture->target_y_fixed);
    }
    picture->ticks_left = longest / speed_fixed;
    if (picture->ticks_left < 1) {
        place_the_ending_picture(machine, picture->target_x_fixed, picture->target_y_fixed);
        return;
    }
    picture->step_x_fixed = (picture->target_x_fixed - picture->x_fixed) / picture->ticks_left;
    picture->step_y_fixed = (picture->target_y_fixed - picture->y_fixed) / picture->ticks_left;
}

static void step_the_ending_picture(struct script_machine *machine)
{
    struct script_ending_picture *picture;

    picture = &machine->ending_picture;
    if (picture->ticks_left <= 0) {
        return;
    }
    picture->ticks_left = picture->ticks_left - 1;
    picture->x_fixed = picture->x_fixed + picture->step_x_fixed;
    picture->y_fixed = picture->y_fixed + picture->step_y_fixed;
    if (picture->ticks_left == 0) {
        picture->x_fixed = picture->target_x_fixed;
        picture->y_fixed = picture->target_y_fixed;
    }
}

void script_machine_update_camera(struct script_machine *machine)
{
    int shake_moved;

    step_the_ending_picture(machine);
    shake_moved = step_shake(machine);
    if (shake_moved && machine->outputs->talk_window_shaken != NULL) {
        machine->outputs->talk_window_shaken(machine->shake_moves_the_window ? machine->shake_offset_x : 0, machine->shake_moves_the_window ? machine->shake_offset_y : 0);
    }
    if (!machine->pan_is_active || (machine->pause_bit && !machine->pan_moves_during_the_pause && !machine->soul.is_on)) {
        if (shake_moved) {
            show_camera(machine);
        }
        return;
    }
    machine->pan_ticks_left = machine->pan_ticks_left - 1;
    machine->pan_x_fixed = machine->pan_x_fixed + machine->pan_step_x_fixed;
    machine->pan_y_fixed = machine->pan_y_fixed + machine->pan_step_y_fixed;
    machine->camera_x = machine->pan_x_fixed / NATIVE_FIXED_ONE;
    machine->camera_y = machine->pan_y_fixed / NATIVE_FIXED_ONE;
    if (machine->pan_ticks_left <= 0) {
        machine->camera_x = machine->pan_target_x;
        machine->camera_y = machine->pan_target_y;
        machine->pan_is_active = 0;
        script_machine_send(machine, "*", "camera", machine->pan_end_arg != NULL ? machine->pan_end_arg : CAMERA_END_ARG);
        if (machine->pan_sends_hosei_end) {
            script_machine_send(machine, "*", "SYSTEM", "hosei end");
        }
    }
    show_camera(machine);
}

static void set_color_level(struct script_machine *machine, struct script_vm *vm, const unsigned int *words)
{
    const char *name;
    struct script_object *object;
    int level;
    int index;

    name = script_machine_string(machine, vm, words[0]);
    level = (int)words[1];
    if (name == NULL) {
        return;
    }
    if (strcmp(name, BACKGROUND_TARGET) == 0) {
        machine->background_color_level = level;
        if (machine->outputs->background_color_level_changed != NULL) {
            machine->outputs->background_color_level_changed(level);
        }
        return;
    }
    if (name[0] == SELF_TARGET_MARK) {
        object = script_machine_current_object(machine, vm);
        if (object != NULL) {
            object->actor.color_level = level;
        }
        return;
    }
    for (index = 0; index < machine->object_count; index++) {
        if (script_machine_name_matches_target(machine->objects[index].name, name)) {
            machine->objects[index].actor.color_level = level;
        }
    }
    if (machine->outputs->effect_color_level_changed != NULL) {
        machine->outputs->effect_color_level_changed(name, level);
    }
}

static void set_color_filter(struct script_machine *machine, struct script_vm *vm, const unsigned int *words)
{
    const char *name;
    struct script_object *object;
    int filter;
    int index;

    name = script_machine_string(machine, vm, words[0]);
    if (name == NULL) {
        return;
    }
    filter = (words[1] & 0xffu) == SCRIPT_COLOR_FILTER_ALARM ? SCRIPT_COLOR_FILTER_ALARM : SCRIPT_COLOR_FILTER_NONE;
    if (name[0] == SELF_TARGET_MARK) {
        object = script_machine_current_object(machine, vm);
        if (object != NULL) {
            object->actor.color_filter = filter;
        }
        return;
    }
    for (index = 0; index < machine->object_count; index++) {
        if (script_machine_name_matches_target(machine->objects[index].name, name)) {
            machine->objects[index].actor.color_filter = filter;
        }
    }
}

static void run_effect_shape_op(struct script_machine *machine, struct script_vm *vm, unsigned int op, const unsigned int *words)
{
    const char *name;

    name = script_machine_string(machine, vm, words[0]);
    if (name == NULL) {
        return;
    }
    if (op == 0xb4) {
        forget_the_anchor_of(machine, name);
        if (machine->outputs->effect_placed != NULL) {
            machine->outputs->effect_placed(name, fixed_to_float(script_machine_u32(words, 1)), fixed_to_float(script_machine_u32(words, 3)));
        }
    } else if (op == 0xb5) {
        if (machine->outputs->effect_seeked != NULL) {
            machine->outputs->effect_seeked(name, (int)words[1]);
        }
    } else if (op == 0xb6) {
        if (machine->outputs->effect_scaled != NULL) {
            machine->outputs->effect_scaled(name, fixed_to_float(script_machine_u32(words, 1)), fixed_to_float(script_machine_u32(words, 3)));
        }
    } else if (machine->outputs->effect_scale_ramp_started != NULL) {
        machine->outputs->effect_scale_ramp_started(name, signed_word(words[1]), fixed_to_float(script_machine_u32(words, 2)), fixed_to_float(script_machine_u32(words, 4)));
    }
}

enum script_step_result script_ops_view_run(struct script_machine *machine, struct script_vm *vm, unsigned int op, const unsigned int *words)
{
    unsigned int next_word;
    unsigned int length_with_force;

    switch (op) {
    case 0x14:
        set_color_filter(machine, vm, words);
        break;
    case 0xb4:
    case 0xb5:
    case 0xb6:
    case 0xb7:
        run_effect_shape_op(machine, vm, op, words);
        break;
    case 0xf7:
        set_color_level(machine, vm, words);
        break;
    case 0xa:
        if (machine->fade_count > 0) {
            return SCRIPT_STEP_MOVED_THEN_YIELD;
        }
        break;
    case 0x11:
    case 0x12:
        if (machine->outputs->mask_fade_color_changed != NULL) {
            machine->outputs->mask_fade_color_changed(1);
        }
        script_fades_set_mask(machine, op == 0x11 ? 0 : NATIVE_ALPHA_FULL, (int)words[0]);
        break;
    case 0xcb:
        machine->camera_snap_is_off = 0;
        break;
    case 0xcc:
        machine->camera_snap_is_off = 1;
        machine->camera_follow_object = SCRIPT_NO_SELECTION;
        break;
    case 0xc9:
        follow_the_current_actor(machine, vm);
        break;
    case 0xca:
        frame_the_core_and_the_followed_actor(machine, words);
        break;
    case 0xd5:
        set_camera_band(machine, signed_word(words[0]), signed_word(words[1]));
        break;
    case 0xd6:
        reset_camera_bands(machine);
        break;
    case 0x13:
        script_motion_set_screen_filter(machine, (int)(words[0] & 7));
        break;
    case 0x2a:
        machine->shake_level = (int)words[0];
        machine->shake_ticks_left = (int)words[1];
        break;
    case 0x2b:
        script_fades_add(machine, vm, 2, 4);
        break;
    case 0xc7:
        pan_to_position(machine, words);
        break;
    case 0xcd:
        script_machine_pan_to_the_soul_core(machine, (int)script_machine_u32(words, 0));
        break;
    case 0xce:
        pan_to_object(machine, vm, words);
        break;
    case 0xcf:
        if (machine->pan_is_active) {
            return SCRIPT_STEP_MOVED_THEN_YIELD;
        }
        break;
    case 0xd0:
        machine->pan_is_active = 0;
        break;
    case 0xd1:
        machine->script_saved_camera_x = machine->camera_x;
        machine->script_saved_camera_y = machine->camera_y;
        break;
    case 0xd2:
        restore_the_saved_camera(machine);
        break;
    case 0xd3:
        set_camera_home(machine, words);
        break;
    case 0xd7:
        script_machine_scroll_camera(machine, signed_word(words[0]) - machine->world_origin_x, signed_word(words[1]) - machine->world_origin_y);
        script_machine_set_world_origin(machine, signed_word(words[0]), signed_word(words[1]));
        break;
    case 0xb:
    case 0xc:
    case 0xd:
    case 0xe:
        script_fades_add(machine, vm, (int)op - 0xb, (int)words[0]);
        break;
    case 0xf:
        script_fades_set_mask(machine, 0, (int)words[0]);
        break;
    case 0x10:
        script_fades_set_mask(machine, NATIVE_ALPHA_FULL, (int)words[0]);
        break;
    case 0xb0:
        spawn_effect(machine, vm, words);
        break;
    case 0xb1:
        delete_effect(machine, vm, words);
        break;
    case 0xb3:
        if (script_machine_string(machine, vm, words[0]) != NULL && machine->outputs->effect_status_set != NULL) {
            machine->outputs->effect_status_set(script_machine_string(machine, vm, words[0]), (int)words[1]);
        }
        break;
    case 0xb9:
        if (script_machine_string(machine, vm, words[0]) != NULL && machine->outputs->effect_fade_out_started != NULL) {
            machine->outputs->effect_fade_out_started(script_machine_string(machine, vm, words[0]), signed_word(words[1]));
        }
        break;
    case 0xba:
        if (script_machine_string(machine, vm, words[0]) != NULL && machine->outputs->effect_stepping_changed != NULL) {
            machine->outputs->effect_stepping_changed(script_machine_string(machine, vm, words[0]), words[1] != 0);
        }
        break;
    case 0x6f:
    case 0x70:
    case 0x71:
    case 0x72:
        machine->film_frame_is_on = op == 0x6f || op == 0x71;
        if (machine->film_frame_is_on) {
            script_pills_hide_at_once(machine);
        }
        if (machine->outputs->film_frame_changed != NULL) {
            machine->outputs->film_frame_changed(machine->film_frame_is_on, op == 0x71 || op == 0x72);
        }
        break;
    case 0xb2:
        if (script_machine_string(machine, vm, words[0]) != NULL) {
            script_soul_effect_signalled(machine, script_machine_string(machine, vm, words[0]));
            if (machine->outputs->effect_signalled != NULL) {
                machine->outputs->effect_signalled(script_machine_string(machine, vm, words[0]));
            }
        }
        break;
    case 0xd8:
        script_soul_set_countdown(machine, (int)words[0]);
        break;
    case 0xd9:
        script_soul_set_countdown_interval(machine, signed_word(words[0]));
        break;
    case 0x102:
        script_soul_set_fate_level(machine, FATE_LEVEL_FULL);
        script_soul_bring_out_the_side_hourglass(machine);
        break;
    case 0x103:
        script_soul_set_fate_level(machine, (int)words[0]);
        script_soul_bring_out_the_side_hourglass(machine);
        break;
    case 0x104:
        script_soul_set_fate_level(machine, machine->fate_level + 1);
        script_soul_bring_out_the_side_hourglass(machine);
        break;
    case 0x105:
        script_soul_set_fate_level(machine, machine->fate_level - 1);
        script_soul_bring_out_the_side_hourglass(machine);
        break;
    case 0xbb:
        create_beam(machine, vm, words);
        break;
    case 0xbc:
        ramp_beam(machine, vm, words);
        break;
    case 0xbd:
        delete_beam(machine, vm, words);
        break;
    case 0xbe:
        create_iris(machine, vm, words);
        break;
    case 0xbf:
        ramp_iris(machine, vm, words);
        break;
    case 0xc0:
        delete_iris(machine, vm, words);
        break;
    case 0xc1:
        load_room(machine, words);
        length_with_force = 4;
        if (script_file_read_word(&vm->source->file, vm->pc + 4, &next_word) == SCRIPT_FILE_OK && next_word == 0xc3) {
            length_with_force = 5;
        }
        vm->pc = vm->pc + length_with_force;
        return SCRIPT_STEP_MOVED_THEN_YIELD;
    case 0xc8:
        cut_camera(machine, words);
        break;
    case 0xc5:
        show_the_ending_picture(machine, words);
        return SCRIPT_STEP_NEXT_THEN_YIELD;
    case 0xc6:
        machine->ending_picture.is_shown = 1;
        place_the_ending_picture(machine, signed_word(words[0]) * NATIVE_FIXED_ONE, signed_word(words[1]) * NATIVE_FIXED_ONE);
        break;
    case 0xd4:
        slide_the_ending_picture(machine, words);
        break;
    default:
        break;
    }
    return SCRIPT_STEP_NEXT;
}
