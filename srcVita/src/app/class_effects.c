#include <math.h>
#include <stddef.h>
#include <string.h>
#include "class_effects.h"
#include "ds_units.h"

#define HALF_A_DS_SCREEN 128.0f
#define DEGREES_TO_RADIANS 0.017453293f
#define FIXED_SCALE 4096.0f
#define LANTERN_BASE_RADIUS 64.0f
#define LANTERN_PULSE_CENTER 0x0a29
#define LANTERN_PULSE_STEP 0x3d
#define LANTERN_PULSE_SWING 0x3d000
#define CHANDELIER_DARK_TOP 0x19000
#define CHANDELIER_DARK_LOW 0xc000
#define CHANDELIER_DARK_STEP 0x340
#define CHANDELIER_SIDE_SHIFT 10.0f
#define HELMET_LIGHT_LENGTH 40.0f
#define HELMET_START_WIDTH 6.0f
#define HELMET_BEAM_RADIUS 600
#define BEAM_UNITS_PER_PIXEL 32
#define BEAM_END_SCALE 0.5f
#define TORCH_GLOW_RADIUS 32.0f
#define ELECTRIC_TORCH_START_WIDTH 10.0f
#define DOOR_LIGHT_HEIGHT 104.0f
#define SMOKE_SPAWN_PERIOD 8
#define SMOKE_ALPHA_TOP 0x10000
#define SMOKE_ALPHA_RISE 0x800
#define SMOKE_ALPHA_FALL 0x100
#define SMOKE_INITIAL_SIZE 0x19a
#define SMOKE_CURTAIN_FULL 0x40000
#define SMOKE_CURTAIN_STEP 0x200
#define WATER_POINT_COUNT 17
#define WATER_POINT_SPACING 16.0f
#define WINK_CYCLE_TICKS 40

struct room_rect {
    float left;
    float top;
    float right;
    float bottom;
    float level;
};

struct door_phase {
    int ticks[4];
    int width[4];
};

static const struct class_effect_spec specs[] = {
    { 5, CLASS_EFFECT_PLAIN_BURST, 31, 0 },
    { 6, CLASS_EFFECT_PLAIN_BURST, 31, 1 },
    { 8, CLASS_EFFECT_PLAIN_BURST, 31, 2 },
    { 9, CLASS_EFFECT_PLAIN_BURST, 31, 2 },
    { 42, CLASS_EFFECT_PLAIN_BURST, 31, 3 },
    { 43, CLASS_EFFECT_PLAIN_BURST, 31, 3 },
    { 50, CLASS_EFFECT_DRAWN_ELSEWHERE, 0, 0 },
    { 54, CLASS_EFFECT_DRAWN_ELSEWHERE, 0, 1 },
    { 55, CLASS_EFFECT_LANTERN, 31, 0 },
    { 56, CLASS_EFFECT_ELECTRIC_TORCH, 18, 0 },
    { 57, CLASS_EFFECT_GOGGLES, 31, 0 },
    { 59, CLASS_EFFECT_DRAWN_ELSEWHERE, 0, 0 },
    { 61, CLASS_EFFECT_PLAIN_BURST, 31, 4 },
    { 62, CLASS_EFFECT_PLAIN_BURST, 31, 5 },
    { 64, CLASS_EFFECT_DOOR_LIGHT, 26, 0 },
    { 65, CLASS_EFFECT_DOOR_LIGHT, 26, 1 },
    { 99, CLASS_EFFECT_DRAWN_ELSEWHERE, 0, 0 },
    { 100, CLASS_EFFECT_DRAWN_ELSEWHERE, 0, 0 },
    { 101, CLASS_EFFECT_DRAWN_ELSEWHERE, 0, 0 },
    { 102, CLASS_EFFECT_DRAWN_ELSEWHERE, 0, 0 },
    { 118, CLASS_EFFECT_LANTERN_IN_ROOM, 26, 0 },
    { 119, CLASS_EFFECT_DARK_ROOMS, 26, 0 },
    { 146, CLASS_EFFECT_HELMET_LIGHT, 26, 0 },
    { 147, CLASS_EFFECT_HELMET_LIGHT, 26, 1 },
    { 148, CLASS_EFFECT_TORCH_GLOW, 16, 0 },
    { 149, CLASS_EFFECT_LANTERN_WINKING, 31, 0 },
    { 150, CLASS_EFFECT_DARK_LEFT_HALF, 18, 0 },
    { 151, CLASS_EFFECT_DARK_SCREEN, 31, 0 },
    { 165, CLASS_EFFECT_SMOKE, 31, 0 },
    { 166, CLASS_EFFECT_SMOKE_CURTAIN, 31, 0 },
    { 167, CLASS_EFFECT_SMOKE_CURTAIN, 31, 1 },
    { 168, CLASS_EFFECT_SMOKE_CURTAIN, 31, 2 },
    { 191, CLASS_EFFECT_CHANDELIER, 25, 0 },
    { 192, CLASS_EFFECT_LANTERN_DIMMING, 25, 0 },
    { 193, CLASS_EFFECT_DARK_CHANDELIER, 25, 0 },
    { 207, CLASS_EFFECT_PLAIN_BURST, 31, 6 },
    { 227, CLASS_EFFECT_LANTERN, 31, 0 },
    { 228, CLASS_EFFECT_DARK_SCREEN, 24, 0 },
    { 229, CLASS_EFFECT_DARK_SCREEN, 31, 1 },
    { 242, CLASS_EFFECT_DRAWN_ELSEWHERE, 0, 0 },
    { 243, CLASS_EFFECT_DRAWN_ELSEWHERE, 0, 0 },
    { 270, CLASS_EFFECT_WATER, 16, 0 }
};

//* native table data_0209bad0 for uLanternLightSt03_01 (func_0204d9a4)
static const int wink_scale_x[10] = {
    0x800, 0x555, 0x2aa, 0x0, 0x2aa, 0x555, 0x800, 0x0, 0x200, 0x400
};

//* native table data_0209bafc for uChandelierLightSt05_01 (func_0204cbd0)
static const int chandelier_table[4][3] = {
    { 0x8cd, 0x8cd, -0x1d000 },
    { 0x8cd, 0xb75, -0x15000 },
    { 0x8cd, 0xfcd, -0x8000 },
    { 0x8cd, 0x1278, 0x0 }
};

//* native tables data_0209baa0..data_0209bac0 for uDoorOpenLight (func_0204db84, func_0204dc94)
static const struct door_phase door_open_phases[2] = {
    { { 40, 0, 0, 0 }, { 96, 0, 0, 0 } },
    { { 14, 28, 0, 0 }, { 6, 90, 0, 0 } }
};

static const struct door_phase door_close_phases[2] = {
    { { 40, 0, 0, 0 }, { 96, 0, 0, 0 } },
    { { 40, 0, 0, 0 }, { 96, 0, 0, 0 } }
};

//* native boxes from uLanternLightBlackSt02_01 (func_0204c798) relative to effect position
static const struct room_rect st02_dark_rects[4] = {
    { -185.0f, -75.0f, 191.0f, 80.0f, 26.0f },
    { -220.0f, -60.0f, -185.0f, 80.0f, 26.0f },
    { 191.0f, -59.0f, 219.0f, 80.0f, 26.0f },
    { 219.0f, -26.0f, 222.0f, 80.0f, 26.0f }
};

//* native boxes from uTorchLightBlackSt03_01 (func_0204d414, func_0204d770) in world DS pixels
static const struct room_rect st03_dark_rects[6] = {
    { 272.0f, 148.0f, 604.0f, 328.0f, 26.0f },
    { 255.0f, 171.0f, 272.0f, 328.0f, 26.0f },
    { 604.0f, 172.0f, 628.0f, 328.0f, 26.0f },
    { 4.0f, 184.0f, 249.0f, 328.0f, 26.0f },
    { 648.0f, 168.0f, 902.0f, 328.0f, 16.0f },
    { 0.0f, 0.0f, 912.0f, 108.0f, 26.0f }
};

static unsigned int next_random(struct class_effect *effect)
{
    effect->random = effect->random * 1664525u + 1013904223u;
    return effect->random >> 8;
}

const struct class_effect_spec *class_effects_find(int id)
{
    int index;

    for (index = 0; index < (int)(sizeof(specs) / sizeof(specs[0])); index++) {
        if (specs[index].id == id) {
            return &specs[index];
        }
    }
    return NULL;
}

int class_effect_is_dark_or_light(const struct class_effect *effect)
{
    if (effect == NULL || effect->spec == NULL) {
        return 0;
    }
    switch (effect->spec->kind) {
    case CLASS_EFFECT_DARK_SCREEN:
    case CLASS_EFFECT_DARK_LEFT_HALF:
    case CLASS_EFFECT_DARK_ROOMS:
    case CLASS_EFFECT_DARK_CHANDELIER:
    case CLASS_EFFECT_LANTERN:
    case CLASS_EFFECT_LANTERN_IN_ROOM:
    case CLASS_EFFECT_LANTERN_WINKING:
    case CLASS_EFFECT_LANTERN_DIMMING:
    case CLASS_EFFECT_CHANDELIER:
    case CLASS_EFFECT_HELMET_LIGHT:
    case CLASS_EFFECT_TORCH_GLOW:
    case CLASS_EFFECT_ELECTRIC_TORCH:
    case CLASS_EFFECT_DOOR_LIGHT:
        return 1;
    default:
        return 0;
    }
}

void class_effect_start(struct class_effect *effect, const struct class_effect_spec *spec, float x, float y)
{
    int index;

    memset(effect, 0, sizeof(*effect));
    effect->spec = spec;
    effect->x = x;
    effect->y = y;
    effect->scale_x = 1.0f;
    effect->scale_y = 1.0f;
    effect->level = spec != NULL ? spec->default_level : 0;
    effect->pulse = LANTERN_PULSE_CENTER;
    effect->pulse_step = LANTERN_PULSE_STEP;
    effect->radius = CHANDELIER_DARK_TOP;
    effect->random = (unsigned int)(spec != NULL ? spec->id * 2654435761u : 1u) ^ 0x5a17u;
    if (spec == NULL) {
        return;
    }
    if (spec->kind == CLASS_EFFECT_GOGGLES) {
        effect->pulse = 0;
        effect->pulse_step = 1;
        effect->alpha = 6;
        for (index = 0; index < CLASS_EFFECT_TRAIL_POINTS; index++) {
            effect->trail_x[index] = x;
            effect->trail_y[index] = y;
        }
    } else if (spec->kind == CLASS_EFFECT_SMOKE_CURTAIN) {
        effect->width = spec->variant == 0 ? 0 : SMOKE_CURTAIN_FULL;
    }
}

void class_effect_set_level(struct class_effect *effect, int level, int is_flipped)
{
    if (effect == NULL || effect->spec == NULL) {
        return;
    }
    effect->is_flipped = is_flipped ? 1 : 0;
    if (level >= 0 && level <= 31) {
        effect->level = level;
    } else {
        effect->level = effect->spec->default_level;
    }
}

static void step_lantern_pulse(struct class_effect *effect)
{
    int speed;
    int swing;

    speed = (int)(effect->scale_x * FIXED_SCALE + 0.5f);
    if (speed <= 0) {
        return;
    }
    swing = LANTERN_PULSE_SWING / speed;
    if (swing < 1) {
        swing = 1;
    }
    effect->pulse = effect->pulse + effect->pulse_step;
    if (effect->pulse > LANTERN_PULSE_CENTER + swing) {
        effect->pulse = LANTERN_PULSE_CENTER + swing;
        effect->pulse_step = -swing;
    } else if (effect->pulse < LANTERN_PULSE_CENTER - swing) {
        effect->pulse = LANTERN_PULSE_CENTER - swing;
        effect->pulse_step = swing;
    }
}

static void step_dimming_level(struct class_effect *effect)
{
    if (effect->status < effect->reached_status) {
        effect->radius = effect->radius + CHANDELIER_DARK_STEP;
        if (effect->radius > CHANDELIER_DARK_TOP) {
            effect->radius = CHANDELIER_DARK_TOP;
            effect->reached_status = effect->status;
        }
    } else if (effect->status > effect->reached_status) {
        effect->radius = effect->radius - CHANDELIER_DARK_STEP;
        if (effect->radius < CHANDELIER_DARK_LOW) {
            effect->radius = CHANDELIER_DARK_LOW;
            effect->reached_status = effect->status;
        }
    }
    effect->level = effect->radius >> 12;
}

static void step_door_light(struct class_effect *effect)
{
    const struct door_phase *phase;
    int variant;
    int duration;

    variant = effect->spec->variant > 0 ? 1 : 0;
    phase = effect->is_signalled ? &door_close_phases[variant] : &door_open_phases[variant];
    if (effect->key < 0 || effect->key >= 4) {
        return;
    }
    duration = phase->ticks[effect->key];
    if (duration > 0) {
        int delta;

        delta = (phase->width[effect->key] << 12) / duration;
        effect->width = effect->is_signalled ? effect->width - delta : effect->width + delta;
        if (effect->width < 0) {
            effect->width = 0;
        }
    }
    effect->key_ticks = effect->key_ticks + 1;
    if (effect->key_ticks > duration) {
        if (effect->key < 3) {
            effect->key = effect->key + 1;
            effect->key_ticks = 0;
        } else if (effect->is_signalled) {
            effect->is_over = 1;
        }
    }
}

static void step_goggles(struct class_effect *effect)
{
    int value;
    int index;

    effect->pulse = effect->pulse + effect->pulse_step;
    if (effect->pulse < 0) {
        effect->pulse = 0;
        effect->pulse_step = 1;
    } else if (effect->pulse > 2) {
        effect->pulse = 2;
        effect->pulse_step = -1;
    }
    value = effect->pulse > 1 ? 1 : effect->pulse;
    effect->alpha = value * 25 + 6;
    for (index = 0; index < CLASS_EFFECT_TRAIL_POINTS - 1; index++) {
        effect->trail_x[index] = effect->trail_x[index + 1];
        effect->trail_y[index] = effect->trail_y[index + 1];
    }
    effect->trail_x[CLASS_EFFECT_TRAIL_POINTS - 1] = effect->x;
    effect->trail_y[CLASS_EFFECT_TRAIL_POINTS - 1] = effect->y;
}

static void step_smoke(struct class_effect *effect)
{
    int spawned;
    int alive;
    int index;

    spawned = 0;
    alive = 0;
    for (index = 0; index < CLASS_EFFECT_SMOKE_PUFFS; index++) {
        struct class_effect_puff *puff;

        puff = &effect->puffs[index];
        if (!puff->is_alive) {
            if (!spawned && effect->ticks == 0 && !effect->is_signalled) {
                puff->is_alive = 1;
                puff->is_growing = 1;
                puff->x = (int)(effect->x * FIXED_SCALE);
                puff->y = (int)(effect->y * FIXED_SCALE);
                puff->speed_x = -(int)(next_random(effect) & 0x7ffu);
                puff->speed_y = -(int)((next_random(effect) & 0x7d0u) + 0xbb8u);
                puff->size = SMOKE_INITIAL_SIZE;
                puff->growth = (int)((next_random(effect) & 0x3fu) + 0x3fu);
                puff->alpha = 0;
                spawned = 1;
                alive = 1;
            }
            continue;
        }
        puff->x = puff->x + puff->speed_x;
        puff->y = puff->y + puff->speed_y;
        puff->size = puff->size + puff->growth;
        puff->speed_y = (puff->speed_y * 0xfd7) >> 12;
        puff->growth = (puff->growth * 0xe14) >> 12;
        if (puff->growth < 0x10) {
            puff->growth = 0;
        }
        if (puff->is_growing) {
            puff->alpha = puff->alpha + SMOKE_ALPHA_RISE;
            if (puff->alpha >= SMOKE_ALPHA_TOP) {
                puff->is_growing = 0;
            }
        } else {
            puff->alpha = puff->alpha - SMOKE_ALPHA_FALL;
        }
        if (puff->alpha < 0) {
            puff->is_alive = 0;
        } else {
            alive = 1;
        }
    }
    effect->ticks = effect->ticks + 1;
    if (effect->ticks > SMOKE_SPAWN_PERIOD) {
        effect->ticks = 0;
    }
    if (effect->is_signalled && !alive) {
        effect->is_over = 1;
    }
}

static void step_smoke_curtain(struct class_effect *effect)
{
    if (effect->is_signalled) {
        effect->width = effect->width - SMOKE_CURTAIN_STEP;
        if (effect->width < 0) {
            effect->width = 0;
            effect->is_over = 1;
        }
        return;
    }
    effect->width = effect->width + SMOKE_CURTAIN_STEP;
    if (effect->width > SMOKE_CURTAIN_FULL) {
        effect->width = SMOKE_CURTAIN_FULL;
    }
}

static void step_water(struct class_effect *effect)
{
    float next_pos[WATER_POINT_COUNT];
    int index;

    if ((next_random(effect) & 0x3fu) == 0u) {
        int slot;

        slot = (int)(next_random(effect) % (unsigned int)WATER_POINT_COUNT);
        effect->trail_y[slot] = effect->scale_y;
    }
    for (index = 0; index < WATER_POINT_COUNT; index++) {
        float prev;
        float next;
        float cur;
        float vel;

        prev = effect->trail_x[index > 0 ? index - 1 : WATER_POINT_COUNT - 1];
        next = effect->trail_x[index < WATER_POINT_COUNT - 1 ? index + 1 : 0];
        cur = effect->trail_x[index];
        vel = (effect->trail_y[index] - cur / 512.0f) * (63.0f / 64.0f);
        effect->trail_y[index] = vel;
        next_pos[index] = (prev + next + (cur + vel) * 2.0f) * 0.25f;
    }
    for (index = 0; index < WATER_POINT_COUNT; index++) {
        effect->trail_x[index] = next_pos[index];
    }
}

void class_effect_step(struct class_effect *effect, int world_is_paused, int steps_while_paused)
{
    if (effect == NULL || effect->spec == NULL || effect->is_over) {
        return;
    }
    if (world_is_paused && !steps_while_paused) {
        return;
    }
    switch (effect->spec->kind) {
    case CLASS_EFFECT_LANTERN:
    case CLASS_EFFECT_LANTERN_IN_ROOM:
        step_lantern_pulse(effect);
        break;
    case CLASS_EFFECT_LANTERN_WINKING:
        effect->ticks = effect->ticks + 1;
        if (effect->ticks >= WINK_CYCLE_TICKS) {
            effect->ticks = 0;
        }
        break;
    case CLASS_EFFECT_LANTERN_DIMMING:
        step_dimming_level(effect);
        step_lantern_pulse(effect);
        break;
    case CLASS_EFFECT_DARK_CHANDELIER:
        step_dimming_level(effect);
        break;
    case CLASS_EFFECT_CHANDELIER:
        if (effect->status != effect->reached_status) {
            if (effect->status == 4) {
                effect->radius = effect->radius - CHANDELIER_DARK_STEP;
                if (effect->radius <= CHANDELIER_DARK_LOW) {
                    effect->radius = CHANDELIER_DARK_LOW;
                    effect->reached_status = effect->status;
                }
            } else {
                effect->reached_status = effect->status;
            }
            effect->level = effect->radius >> 12;
        }
        step_lantern_pulse(effect);
        break;
    case CLASS_EFFECT_DOOR_LIGHT:
        step_door_light(effect);
        break;
    case CLASS_EFFECT_GOGGLES:
        step_goggles(effect);
        break;
    case CLASS_EFFECT_SMOKE:
        step_smoke(effect);
        break;
    case CLASS_EFFECT_SMOKE_CURTAIN:
        step_smoke_curtain(effect);
        break;
    case CLASS_EFFECT_WATER:
        step_water(effect);
        break;
    case CLASS_EFFECT_PLAIN_BURST:
        effect->ticks = effect->ticks + 1;
        if (effect->spec->variant != 3 && effect->ticks >= 70) {
            effect->is_over = 1;
        }
        break;
    default:
        break;
    }
}

static float cover_x_of(const struct class_effect_view *view, float world_x)
{
    return view->center_x + (world_x - view->camera_x) * view->pixels_per_unit;
}

//* func_0204d0a0 hands the darkness's level to the lamp, or the lamp's glow would end in a dark ring
void class_effect_dim_with(struct class_effect *lantern, const struct class_effect *darkness)
{
    if (lantern->spec->kind == CLASS_EFFECT_LANTERN_DIMMING) {
        lantern->radius = darkness->radius;
        lantern->level = darkness->level;
    }
}

static float cover_y_of(const struct class_effect_view *view, float world_y)
{
    return view->center_y + (world_y - view->camera_y) * view->pixels_per_unit;
}

static void add_world_rect(struct dark_cover *cover, const struct class_effect_view *view, float left, float top, float right, float bottom, float level)
{
    struct dark_shape *shape;

    shape = dark_cover_add(cover, DARK_SHAPE_RECT, level);
    if (shape == NULL) {
        return;
    }
    shape->left = cover_x_of(view, left);
    shape->top = cover_y_of(view, top);
    shape->right = cover_x_of(view, right);
    shape->bottom = cover_y_of(view, bottom);
}

//* func_0204c5c4 makes this sheet half a screen wide, and func_02061e90 places it on the screen and not in the room
static void darken_half_the_screen(struct dark_shape *shape, const struct class_effect_view *view, float x)
{
    if (x > 0.0f) {
        shape->left = view->ds_screen_left + x * view->pixels_per_unit;
    }
    if (x + HALF_A_DS_SCREEN < (float)DS_VIEW_WIDTH) {
        shape->right = view->ds_screen_left + (x + HALF_A_DS_SCREEN) * view->pixels_per_unit;
    }
}

static void add_lantern_shape(struct dark_cover *cover, const struct class_effect *effect, const struct class_effect_view *view, float radius_x, float radius_y, float angle_rad, float level)
{
    struct dark_shape *shape;

    shape = dark_cover_add(cover, DARK_SHAPE_CIRCLE, level);
    if (shape == NULL) {
        return;
    }
    shape->x = cover_x_of(view, effect->x);
    shape->y = cover_y_of(view, effect->y);
    shape->radius_x = radius_x * view->pixels_per_unit;
    shape->radius_y = radius_y * view->pixels_per_unit;
    shape->cosine = cosf(angle_rad);
    shape->sine = sinf(angle_rad);
}

//* func_0204b774 joins points 16 units apart in the room, and the 17 heights repeat along it
int class_effect_water_surface(const struct class_effect *effect, float screen_x, float screen_y, float pixels_per_unit, float screen_width, struct class_effect_water_point *points, int most)
{
    int first;
    int count;

    first = (int)floorf((effect->x - screen_x / pixels_per_unit) / WATER_POINT_SPACING);
    for (count = 0; count < most; count++) {
        int slot;

        slot = (first + count) % WATER_POINT_COUNT;
        if (slot < 0) {
            slot += WATER_POINT_COUNT;
        }
        points[count].x = screen_x + ((float)(first + count) * WATER_POINT_SPACING - effect->x) * pixels_per_unit;
        points[count].y = screen_y - effect->trail_x[slot] * pixels_per_unit;
        if (points[count].x >= screen_width) {
            return count + 1;
        }
    }
    return count;
}

static float beam_end_width(int radius, const struct class_effect_view *view)
{
    //* func_0206363c projects the radius onto the 256 by 192 screen
    return (float)((radius * 3) >> 2) * view->pixels_per_unit / BEAM_UNITS_PER_PIXEL;
}

void class_effects_darken(struct dark_cover *cover, const struct class_effect *const *effects, int count, const struct class_effect_view *view)
{
    float base_dark;
    int index;
    int rect;

    dark_cover_begin(cover);
    base_dark = 0.0f;
    for (index = 0; index < count; index++) {
        const struct class_effect *effect;

        effect = effects[index];
        if (effect == NULL || effect->spec == NULL || effect->is_over) {
            continue;
        }
        if (effect->spec->kind == CLASS_EFFECT_DARK_LEFT_HALF && (float)effect->level > base_dark) {
            base_dark = (float)effect->level;
        }
    }
    for (index = 0; index < count; index++) {
        const struct class_effect *effect;
        struct dark_shape *shape;
        float pulse_scale;
        float angle;

        effect = effects[index];
        if (effect == NULL || effect->spec == NULL || effect->is_over) {
            continue;
        }
        switch (effect->spec->kind) {
        case CLASS_EFFECT_DARK_SCREEN:
            shape = dark_cover_add(cover, DARK_SHAPE_RECT, (float)effect->level);
            if (shape != NULL && effect->spec->variant == 1) {
                darken_half_the_screen(shape, view, effect->x);
            }
            break;
        case CLASS_EFFECT_DARK_CHANDELIER:
            dark_cover_add(cover, DARK_SHAPE_RECT, (float)effect->level);
            break;
        case CLASS_EFFECT_DARK_ROOMS:
            for (rect = 0; rect < 4; rect++) {
                add_world_rect(cover, view, effect->x + st02_dark_rects[rect].left, effect->y + st02_dark_rects[rect].top, effect->x + st02_dark_rects[rect].right, effect->y + st02_dark_rects[rect].bottom, (float)effect->level);
            }
            break;
        case CLASS_EFFECT_DARK_LEFT_HALF:
            dark_cover_add(cover, DARK_SHAPE_RECT, (float)effect->level);
            for (rect = 0; rect < 6; rect++) {
                add_world_rect(cover, view, st03_dark_rects[rect].left, st03_dark_rects[rect].top, st03_dark_rects[rect].right, st03_dark_rects[rect].bottom, st03_dark_rects[rect].level);
            }
            break;
        case CLASS_EFFECT_LANTERN:
        case CLASS_EFFECT_LANTERN_IN_ROOM:
        case CLASS_EFFECT_LANTERN_DIMMING:
            pulse_scale = (float)effect->pulse / FIXED_SCALE;
            add_lantern_shape(cover, effect, view, LANTERN_BASE_RADIUS * pulse_scale * effect->scale_x, LANTERN_BASE_RADIUS * pulse_scale * effect->scale_y, 0.0f, (float)effect->level);
            break;
        case CLASS_EFFECT_LANTERN_WINKING:
            pulse_scale = (float)wink_scale_x[(effect->ticks >> 2) % 10] / FIXED_SCALE;
            add_lantern_shape(cover, effect, view, LANTERN_BASE_RADIUS * pulse_scale * effect->scale_x, LANTERN_BASE_RADIUS * 0.25f * effect->scale_y, 0.0f, (float)effect->level);
            break;
        case CLASS_EFFECT_CHANDELIER: {
            int row;
            float sx;
            float sy;
            float shift;
            float cos_a;
            float sin_a;

            row = effect->status >= 0 && effect->status < 4 ? effect->status : 3;
            sx = ((float)chandelier_table[row][1] / FIXED_SCALE) * effect->scale_x;
            sy = ((float)chandelier_table[row][0] / FIXED_SCALE) * effect->scale_y;
            shift = (float)chandelier_table[row][2] / FIXED_SCALE;
            angle = effect->aim_degrees * DEGREES_TO_RADIANS;
            cos_a = cosf(angle);
            sin_a = sinf(angle);
            shape = dark_cover_add(cover, DARK_SHAPE_CIRCLE, (float)effect->level);
            if (shape != NULL) {
                pulse_scale = (float)effect->pulse / FIXED_SCALE;
                shape->x = cover_x_of(view, effect->x + shift * cos_a - CHANDELIER_SIDE_SHIFT * sin_a);
                shape->y = cover_y_of(view, effect->y + shift * sin_a + CHANDELIER_SIDE_SHIFT * cos_a);
                shape->radius_x = LANTERN_BASE_RADIUS * pulse_scale * sx;
                shape->radius_y = LANTERN_BASE_RADIUS * pulse_scale * sy;
                shape->cosine = cos_a;
                shape->sine = sin_a;
            }
            break;
        }
        case CLASS_EFFECT_HELMET_LIGHT:
            angle = (effect->aim_degrees + (effect->is_flipped ? 180.0f : 0.0f)) * DEGREES_TO_RADIANS;
            shape = dark_cover_add(cover, DARK_SHAPE_CONE, base_dark > 26.0f ? base_dark : 26.0f);
            if (shape != NULL) {
                shape->x = cover_x_of(view, effect->x);
                shape->y = cover_y_of(view, effect->y);
                shape->cosine = cosf(angle);
                shape->sine = sinf(angle);
                shape->length = HELMET_LIGHT_LENGTH * view->pixels_per_unit;
                shape->start_width = HELMET_START_WIDTH * view->pixels_per_unit;
                shape->end_width = beam_end_width(HELMET_BEAM_RADIUS, view);
                shape->end_roundness = BEAM_END_SCALE;
            }
            break;
        case CLASS_EFFECT_TORCH_GLOW:
            add_lantern_shape(cover, effect, view, TORCH_GLOW_RADIUS, TORCH_GLOW_RADIUS, 0.0f, base_dark > 16.0f ? base_dark : 16.0f);
            break;
        case CLASS_EFFECT_ELECTRIC_TORCH:
            //* func_0204dab0 points away from the second anchor, the helmet and the chandelier point at it
            angle = (effect->aim_degrees + 180.0f) * DEGREES_TO_RADIANS;
            shape = dark_cover_add(cover, DARK_SHAPE_CONE, (float)effect->level);
            if (shape != NULL) {
                shape->x = cover_x_of(view, effect->x);
                shape->y = cover_y_of(view, effect->y);
                shape->cosine = cosf(angle);
                shape->sine = sinf(angle);
                shape->length = effect->scale_y * view->pixels_per_unit;
                shape->start_width = ELECTRIC_TORCH_START_WIDTH * view->pixels_per_unit;
                shape->end_width = beam_end_width((int)(effect->scale_x * BEAM_UNITS_PER_PIXEL), view);
                shape->end_roundness = BEAM_END_SCALE;
                shape->has_glow = 1;
            }
            break;
        case CLASS_EFFECT_DOOR_LIGHT:
            shape = dark_cover_add(cover, DARK_SHAPE_DOOR, (float)effect->level);
            if (shape != NULL) {
                shape->x = cover_x_of(view, effect->x);
                shape->y = cover_y_of(view, effect->y);
                shape->radius_x = (effect->is_flipped ? 1.0f : -1.0f) * ((float)effect->width / FIXED_SCALE) * view->pixels_per_unit;
                shape->length = DOOR_LIGHT_HEIGHT * view->pixels_per_unit;
            }
            break;
        default:
            break;
        }
    }
}
