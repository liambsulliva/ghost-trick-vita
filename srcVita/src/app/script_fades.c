#include <string.h>
#include "script_machine.h"
#include "ds_units.h"

#define FADE_IN_KIND SCRIPT_FADE_IN_KIND
#define FADE_OUT_KIND SCRIPT_FADE_OUT_KIND
#define WHITE_IN_KIND 2
#define RETRY_FADE_IN_FRAMES 15
#define WHITE_OUT_KIND 3
#define LEVEL_FULL 0x100000
#define LEVEL_FULL_WHOLE 256
#define LOW_BRIGHTNESS_FOR_HALF_STRENGTH 8
#define SHORT_FRAMES_FOR_HALF_STRENGTH 12
#define FULL_SCALE SCRIPT_FADE_FULL_SCALE
#define HALF_SCALE 0x80
#define MASK_FIXED_BITS 12
#define MASK_FIXED_ONE (1 << MASK_FIXED_BITS)

enum movie_end {
    MOVIE_ENDS_WHITE,
    MOVIE_ENDS_BLACK,
    MOVIE_ENDS_BLACK_AND_DROPS_THE_MASK,
    MOVIE_ENDS_ON_A_WHITE_MASK
};

struct movie_class_end {
    unsigned int class_id;
    enum movie_end end;
};

// end hooks of the native movie classes, vtable slot 12
static const struct movie_class_end movie_class_ends[] = {
    { SCRIPT_MOVIE_CLASS_ROLLBACK, MOVIE_ENDS_WHITE }, // pGameMainMovieRollback
    { SCRIPT_MOVIE_CLASS_ROLLBACK_SHORT, MOVIE_ENDS_WHITE }, // pGameMainMovieRollbackShort
    { 0x763c72f1u, MOVIE_ENDS_WHITE }, // pGameMainMovieRollbackMissile
    { SCRIPT_MOVIE_CLASS_ROLLBACK_FINAL, MOVIE_ENDS_WHITE }, // pGameMainMovieRollbackFinal
    { 0x7b0ddf0fu, MOVIE_ENDS_WHITE }, // pGameMainMovieForward
    { 0x14f605fbu, MOVIE_ENDS_WHITE }, // pGameMainMovieMeteor
    { 0x1e1ed2e0u, MOVIE_ENDS_WHITE }, // pGameMainMovieMeteorSepia
    { 0x03084241u, MOVIE_ENDS_WHITE }, // pGameMainMovieMeteorShort
    { 0x41ee4e1eu, MOVIE_ENDS_BLACK_AND_DROPS_THE_MASK }, // pGameMainMovieTelephone
    { 0x7a432165u, MOVIE_ENDS_BLACK }, // pGameMainMovieTorpedoNear
    { 0x05009c07u, MOVIE_ENDS_BLACK }, // pGameMainMovieRoomShoot
    { 0x4b535d93u, MOVIE_ENDS_BLACK }, // pGameMainMovieSubmarine
    { 0x3ec931d8u, MOVIE_ENDS_BLACK }, // pGameMainMovieSubmarineShort
    // native fades these three for 30 ticks, but the remaster's torpedo and pod frames already fade
    { 0x244eee54u, MOVIE_ENDS_BLACK }, // pGameMainMovieSubmarineTilt
    { 0x2e50609fu, MOVIE_ENDS_BLACK }, // pGameMainMovieTorpedo
    { 0x5712045du, MOVIE_ENDS_BLACK }, // pGameMainMovieEscapePod
    { 0x7070bcc2u, MOVIE_ENDS_ON_A_WHITE_MASK }, // pGameMainMovieTrackDemo
};

int script_fade_brightness(const struct script_fade *fade)
{
    int whole;

    whole = fade->level >> 12;
    switch (fade->kind) {
    case FADE_IN_KIND:
        return whole != 0 ? -((whole * NATIVE_BRIGHTNESS_SCALE + 255) >> 8) : 0;
    case FADE_OUT_KIND:
        whole = LEVEL_FULL_WHOLE - whole;
        return whole != 0 ? -((whole * NATIVE_BRIGHTNESS_SCALE + 255) >> 8) : 0;
    case WHITE_IN_KIND:
        return (whole * NATIVE_BRIGHTNESS_SCALE) >> 8;
    default:
        whole = LEVEL_FULL_WHOLE - whole;
        return (whole * NATIVE_BRIGHTNESS_SCALE) >> 8;
    }
}

void script_fades_add(struct script_machine *machine, const struct script_vm *vm, int kind, int frames)
{
    int scale;

    if (machine->fade_count >= SCRIPT_FADE_MAX) {
        script_machine_note(machine, vm, "too_many_fades", "");
        return;
    }
    if (kind == FADE_IN_KIND && machine->brightness > 0) {
        kind = WHITE_IN_KIND;
    } else if (kind == WHITE_IN_KIND && machine->brightness < 0) {
        kind = FADE_IN_KIND;
    }
    scale = FULL_SCALE;
    if (kind == WHITE_IN_KIND && machine->brightness <= LOW_BRIGHTNESS_FOR_HALF_STRENGTH && frames < SHORT_FRAMES_FOR_HALF_STRENGTH) {
        scale = HALF_SCALE;
    }
    script_fade_start(&machine->fades[machine->fade_count], kind, frames, scale);
    machine->fade_count = machine->fade_count + 1;
}

void script_fade_start(struct script_fade *fade, int kind, int frames, int scale)
{
    fade->kind = kind;
    fade->level = frames == 0 ? 0 : (LEVEL_FULL / FULL_SCALE) * scale;
    fade->step = frames == 0 ? 0 : fade->level / frames;
}

int script_fade_step(struct script_fade *fade)
{
    int brightness;

    brightness = script_fade_brightness(fade);
    if (fade->level != 0) {
        fade->level = fade->level - fade->step;
        if (fade->level < 0) {
            fade->level = 0;
        }
    }
    return brightness;
}

void script_fades_end_mask(struct script_machine *machine)
{
    machine->mask_fade_is_alive = 0;
    machine->mask_fade_alpha = 0;
    machine->mask_fade_fixed = 0;
    machine->mask_fade_frames = 0;
}

void script_fades_set_mask(struct script_machine *machine, int target_alpha, int frames)
{
    int difference;

    if (!machine->mask_fade_is_alive) {
        machine->mask_fade_is_alive = 1;
        machine->mask_fade_alpha = 0;
        machine->mask_fade_fixed = 0;
    }
    if (frames == 0) {
        frames = 1;
    }
    difference = (target_alpha - machine->mask_fade_alpha) * MASK_FIXED_ONE;
    machine->mask_fade_frames = frames;
    machine->mask_fade_target = target_alpha;
    machine->mask_fade_step = difference / frames;
}

static void leave_the_screen_as(struct script_machine *machine, enum movie_end end)
{
    if (machine->fade_count == 0) {
        machine->brightness = 0;
    }
    switch (end) {
    case MOVIE_ENDS_WHITE:
        machine->brightness = NATIVE_BRIGHTNESS_SCALE;
        break;
    case MOVIE_ENDS_BLACK:
        machine->brightness = -NATIVE_BRIGHTNESS_SCALE;
        break;
    case MOVIE_ENDS_BLACK_AND_DROPS_THE_MASK:
        machine->brightness = -NATIVE_BRIGHTNESS_SCALE;
        script_fades_end_mask(machine);
        break;
    case MOVIE_ENDS_ON_A_WHITE_MASK:
        if (machine->outputs->mask_fade_color_changed != NULL) {
            machine->outputs->mask_fade_color_changed(1);
        }
        script_fades_set_mask(machine, NATIVE_ALPHA_FULL, 0);
        break;
    }
}

//* holds the color a finished movie leaves on the screen until a script fades it
void script_fades_end_a_movie(struct script_machine *machine, unsigned int class_id)
{
    unsigned int index;

    for (index = 0; index < sizeof(movie_class_ends) / sizeof(movie_class_ends[0]); index++) {
        if (movie_class_ends[index].class_id == class_id) {
            leave_the_screen_as(machine, movie_class_ends[index].end);
            return;
        }
    }
}

//* native func_02032018 opens a scene that starts on full black with func_020521d4 over 15 frames
void script_fades_open_a_retry(struct script_machine *machine)
{
    machine->fade_count = 0;
    machine->brightness = -NATIVE_BRIGHTNESS_SCALE;
    script_fades_add(machine, NULL, FADE_IN_KIND, RETRY_FADE_IN_FRAMES);
}

static void update_mask_fade(struct script_machine *machine)
{
    if (!machine->mask_fade_is_alive || machine->mask_fade_frames <= 0) {
        return;
    }
    machine->mask_fade_frames = machine->mask_fade_frames - 1;
    if (machine->mask_fade_frames == 0) {
        machine->mask_fade_alpha = machine->mask_fade_target;
        machine->mask_fade_fixed = machine->mask_fade_target * MASK_FIXED_ONE;
        if (machine->mask_fade_alpha <= 0) {
            machine->mask_fade_is_alive = 0;
        }
        return;
    }
    machine->mask_fade_fixed = machine->mask_fade_fixed + machine->mask_fade_step;
    machine->mask_fade_alpha = machine->mask_fade_fixed >> MASK_FIXED_BITS;
}

static void update_brightness(struct script_machine *machine)
{
    int kept;
    int index;

    kept = 0;
    for (index = 0; index < machine->fade_count; index++) {
        struct script_fade fade;

        fade = machine->fades[index];
        if (fade.level == 0) {
            machine->brightness = script_fade_brightness(&fade);
            continue;
        }
        machine->brightness = script_fade_step(&fade);
        machine->fades[kept] = fade;
        kept = kept + 1;
    }
    machine->fade_count = kept;
}

static void report_the_talk_plate(const struct script_machine *machine)
{
    if (machine->outputs->talk_plate_changed != NULL) {
        machine->outputs->talk_plate_changed(machine->talk_plate_is_up, machine->talk_plate_is_up ? (float)machine->talk_plate_ticks_left / (float)machine->talk_plate_frames : 0.0f);
    }
}

//* a white plate that fades over a black one, func_020185a0
void script_fades_raise_the_talk_plate(struct script_machine *machine, int frames)
{
    machine->talk_plate_is_up = 1;
    machine->talk_plate_frames = frames;
    machine->talk_plate_ticks_left = frames;
    report_the_talk_plate(machine);
}

void script_fades_drop_the_talk_plate(struct script_machine *machine)
{
    if (machine->talk_plate_is_up) {
        machine->talk_plate_is_up = 0;
        report_the_talk_plate(machine);
    }
}

static void step_the_talk_plate(struct script_machine *machine)
{
    if (machine->talk_plate_is_up && machine->talk_plate_ticks_left > 0) {
        machine->talk_plate_ticks_left = machine->talk_plate_ticks_left - 1;
        report_the_talk_plate(machine);
    }
}

void script_fades_update(struct script_machine *machine)
{
    int brightness;

    update_mask_fade(machine);
    step_the_talk_plate(machine);
    update_brightness(machine);
    brightness = machine->brightness;
    if (machine->soul.white_wipe_alpha > 0.0f && brightness < 0) {
        brightness = 0;
    }
    if (brightness != machine->reported_brightness) {
        machine->reported_brightness = brightness;
        if (brightness <= -NATIVE_BRIGHTNESS_SCALE) {
            script_fades_drop_the_talk_plate(machine);
        }
        if (machine->outputs->brightness_changed != NULL) {
            machine->outputs->brightness_changed(brightness);
        }
    }
    if (machine->mask_fade_is_alive != machine->reported_mask_fade_is_alive || machine->mask_fade_alpha != machine->reported_mask_fade_alpha) {
        machine->reported_mask_fade_is_alive = machine->mask_fade_is_alive;
        machine->reported_mask_fade_alpha = machine->mask_fade_alpha;
        if (machine->outputs->mask_fade_changed != NULL) {
            machine->outputs->mask_fade_changed(machine->mask_fade_is_alive, machine->mask_fade_alpha);
        }
    }
}
