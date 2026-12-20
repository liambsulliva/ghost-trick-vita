#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "ds_units.h"
#include "script_machine.h"

#define SOUND_KIND_NONE 0
#define SOUND_KIND_REFUSED 33
#define PLACED_AGAIN_EVERY 4
#define FULL_VOLUME_WITHIN 0x40
#define VOLUME_DROPS_SLOWLY_PAST 0x140
#define SILENT_PAST 0x800
#define PAN_STARTS_AT 0x20
#define PAN_IS_FULL_AT 0x120
#define PAN_FAR_LEFT -0x40
#define PAN_FAR_RIGHT 0x3f

//* bit 1 of the fourth field of native's sound table, data_02080e84
static const short kinds_heard_in_a_halted_world[] = { 21, 22, 23, 24, 27, 134, 171, 377 };

static int length_of(int x, int y)
{
    return (int)sqrt((double)x * x + (double)y * y);
}

static int volume_at(int distance)
{
    int near_volume;
    int far_volume;

    if (distance <= FULL_VOLUME_WITHIN) {
        return SCRIPT_SOUND_VOLUME_FULL;
    }
    if (distance > SILENT_PAST) {
        return 0;
    }
    near_volume = VOLUME_DROPS_SLOWLY_PAST - distance;
    far_volume = (SILENT_PAST - distance) >> 5;
    return near_volume > far_volume ? near_volume : far_volume;
}

static int pan_at(int across, int down)
{
    long long share;
    int length;
    int pull;

    length = length_of(across, down);
    share = length > 0 ? llabs((long long)across * NATIVE_FIXED_ONE / length) : NATIVE_FIXED_ONE;
    pull = (int)((across * share) >> 12);
    if (pull < -PAN_IS_FULL_AT) {
        return PAN_FAR_LEFT;
    }
    if (pull < -PAN_STARTS_AT) {
        return (pull >> 2) + 8;
    }
    if (pull < PAN_STARTS_AT) {
        return 0;
    }
    return pull < PAN_IS_FULL_AT ? (pull >> 2) - 8 : PAN_FAR_RIGHT;
}

static void hear_from_the_camera(const struct script_machine *machine, int x, int y, int *volume, int *pan)
{
    int across;
    int down;

    across = x - (machine->camera_x - machine->world_origin_x) - DS_VIEW_WIDTH / 2;
    down = y - (machine->camera_y - machine->world_origin_y);
    *volume = volume_at(length_of(across, down - DS_VIEW_HEIGHT / 2));
    *pan = pan_at(across, down * 2 - DS_VIEW_HEIGHT / 2);
}

static int kind_is_heard_in_a_halted_world(int kind)
{
    unsigned int index;

    for (index = 0; index < sizeof(kinds_heard_in_a_halted_world) / sizeof(kinds_heard_in_a_halted_world[0]); index++) {
        if (kinds_heard_in_a_halted_world[index] == kind) {
            return 1;
        }
    }
    return 0;
}

static struct script_sound *slot_for_a_sound(struct script_machine *machine)
{
    struct script_sound *oldest;
    int index;

    oldest = &machine->sounds[0];
    for (index = 0; index < SCRIPT_SOUND_MAX; index++) {
        if (machine->sounds[index].id == 0) {
            return &machine->sounds[index];
        }
        if (machine->sounds[index].id < oldest->id) {
            oldest = &machine->sounds[index];
        }
    }
    return oldest;
}

static struct script_sound *start_sound(struct script_machine *machine, int kind, const char *tag, int volume, int pan, int fade_in_ticks)
{
    struct script_sound_start start;
    struct script_sound *sound;
    unsigned int id;

    if (kind == SOUND_KIND_NONE || kind == SOUND_KIND_REFUSED || machine->outputs->sound_started == NULL) {
        return NULL;
    }
    start.kind = kind;
    start.tag = tag != NULL ? tag : "";
    start.volume = volume;
    start.pan = pan;
    start.fade_in_ticks = fade_in_ticks;
    id = machine->outputs->sound_started(&start);
    if (id == 0) {
        return NULL;
    }
    sound = slot_for_a_sound(machine);
    memset(sound, 0, sizeof(*sound));
    sound->id = id;
    sound->volume = volume;
    sound->pan = pan;
    sound->stays_in_a_halted_world = kind_is_heard_in_a_halted_world(kind);
    return sound;
}

static struct script_sound *start_sound_in_the_world(struct script_machine *machine, int kind, const char *tag, int x, int y)
{
    struct script_sound *sound;
    int volume;
    int pan;

    hear_from_the_camera(machine, x, y, &volume, &pan);
    sound = start_sound(machine, kind, tag, volume, pan, 0);
    if (sound != NULL) {
        sound->is_in_the_world = 1;
        sound->x = x;
        sound->y = y;
        sound->ticks_until_placed = PLACED_AGAIN_EVERY;
    }
    return sound;
}

static void actor_node_position(const struct script_actor *actor, int node, int *x, int *y)
{
    *x = actor->x;
    *y = actor->y;
    if (node == SCRIPT_FIRST_CORE_NODE && actor->has_core) {
        *x = *x + actor->core_x;
        *y = *y + actor->core_y;
    } else if (node == SCRIPT_FIRST_CORE_NODE + 1 && actor->has_second_core) {
        *x = *x + actor->second_core_x;
        *y = *y + actor->second_core_y;
    } else if (node >= 0 && node < SCRIPT_ACTOR_POINT_MAX) {
        *x = *x + actor->points[node][0];
        *y = *y + actor->points[node][1];
    }
}

void script_sounds_play(struct script_machine *machine, int kind, const char *tag, int volume, int fade_in_ticks)
{
    start_sound(machine, kind, tag, volume, 0, fade_in_ticks);
}

void script_sounds_play_at(struct script_machine *machine, int kind, const char *tag, int x, int y)
{
    start_sound_in_the_world(machine, kind, tag, x, y);
}

void script_sounds_play_on(struct script_machine *machine, int kind, const char *tag, const struct script_actor *actor, int node)
{
    struct script_sound *sound;
    int x;
    int y;

    actor_node_position(actor, node, &x, &y);
    sound = start_sound_in_the_world(machine, kind, tag, x, y);
    if (sound != NULL) {
        sound->actor = actor;
        sound->node = node;
    }
}

void script_sounds_let_go_of_actors(struct script_machine *machine)
{
    int index;

    for (index = 0; index < SCRIPT_SOUND_MAX; index++) {
        machine->sounds[index].actor = NULL;
    }
}

static int world_is_halted(const struct script_machine *machine)
{
    return machine->pause_bit && machine->mode_byte != SCRIPT_MODE_NARRATION && machine->movie_ticks_left == 0;
}

static void place_again(struct script_machine *machine, struct script_sound *sound)
{
    int volume;
    int pan;

    sound->ticks_until_placed = sound->ticks_until_placed - 1;
    if (sound->ticks_until_placed > 0) {
        return;
    }
    sound->ticks_until_placed = PLACED_AGAIN_EVERY;
    if (sound->actor != NULL && sound->actor->exists) {
        actor_node_position(sound->actor, sound->node, &sound->x, &sound->y);
    }
    hear_from_the_camera(machine, sound->x, sound->y, &volume, &pan);
    if (volume == sound->volume && pan == sound->pan) {
        return;
    }
    sound->volume = volume;
    sound->pan = pan;
    if (machine->outputs->sound_placed != NULL) {
        machine->outputs->sound_placed(sound->id, volume, pan);
    }
}

void script_sounds_step(struct script_machine *machine)
{
    struct script_sound *sound;
    int should_be_muted;
    int index;

    for (index = 0; index < SCRIPT_SOUND_MAX; index++) {
        sound = &machine->sounds[index];
        if (sound->id == 0) {
            continue;
        }
        if (machine->outputs->sound_is_live != NULL && !machine->outputs->sound_is_live(sound->id)) {
            sound->id = 0;
            continue;
        }
        should_be_muted = !sound->stays_in_a_halted_world && world_is_halted(machine);
        if (should_be_muted != sound->is_muted) {
            sound->is_muted = should_be_muted;
            if (machine->outputs->sound_muted != NULL) {
                machine->outputs->sound_muted(sound->id, should_be_muted);
            }
        }
        if (sound->is_in_the_world) {
            place_again(machine, sound);
        }
    }
}
