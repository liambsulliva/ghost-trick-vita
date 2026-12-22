#include <math.h>
#include <stdio.h>
#include <string.h>
#include "animation.h"
#include "iris_pattern.h"
#include "native_depth.h"
#include "renderer.h"
#include "run_log.h"
#include "scene_effects.h"

#define SCENE_FILE_IRIS_NAME ""
//* native func_02062510 takes 0x200 of 0x1000 a tick off a circle that a larger one touches
#define IRIS_MERGE_TICKS 8.0f
#define FAINTEST_COVER_ALPHA (1.0f / 31.0f)

static void ramp_begin(struct scene_ramp *ramp, float target, int ticks)
{
    ramp->start = ramp->value;
    ramp->target = target;
    ramp->elapsed_us = 0;
    ramp->total_us = (unsigned long long)ticks * MICROSECONDS_PER_TICK;
    if (ramp->total_us == 0) {
        ramp->value = target;
    }
}

static void ramp_advance(struct scene_ramp *ramp, unsigned long long elapsed_us)
{
    if (ramp->total_us == 0) {
        return;
    }
    ramp->elapsed_us = ramp->elapsed_us + elapsed_us;
    if (ramp->elapsed_us >= ramp->total_us) {
        ramp->value = ramp->target;
        ramp->total_us = 0;
        return;
    }
    ramp->value = ramp->start + (ramp->target - ramp->start) * ((float)ramp->elapsed_us / (float)ramp->total_us);
}

static void ramp_set(struct scene_ramp *ramp, float value)
{
    ramp->value = value;
    ramp->total_us = 0;
}

static struct scene_beam *find_beam(struct scene_effects *effects, const char *name)
{
    int index;

    for (index = 0; index < SCENE_BEAM_MAX; index++) {
        if (effects->beams[index].in_use && strcmp(effects->beams[index].name, name) == 0) {
            return &effects->beams[index];
        }
    }
    return NULL;
}

static struct scene_beam *find_free_beam(struct scene_effects *effects)
{
    int index;

    for (index = 0; index < SCENE_BEAM_MAX; index++) {
        if (!effects->beams[index].in_use) {
            return &effects->beams[index];
        }
    }
    return NULL;
}

static struct scene_iris *find_iris(struct scene_effects *effects, const char *name)
{
    int index;

    for (index = 0; index < SCENE_IRIS_MAX; index++) {
        if (effects->irises[index].in_use && strcmp(effects->irises[index].name, name) == 0) {
            return &effects->irises[index];
        }
    }
    return NULL;
}

static struct scene_iris *add_iris(struct scene_effects *effects, const char *name)
{
    int index;

    for (index = 0; index < SCENE_IRIS_MAX; index++) {
        struct scene_iris *iris;

        iris = &effects->irises[index];
        if (!iris->in_use) {
            memset(iris, 0, sizeof(*iris));
            snprintf(iris->name, sizeof(iris->name), "%s", name);
            iris->in_use = 1;
            iris->share_of_radius = 1.0f;
            return iris;
        }
    }
    run_log_write("scene too_many_irises name=%s", name);
    return NULL;
}

int scene_effects_any_iris(const struct scene_effects *effects)
{
    int index;

    for (index = 0; index < SCENE_IRIS_MAX; index++) {
        if (effects->irises[index].in_use) {
            return 1;
        }
    }
    return 0;
}

//* native func_02062510 draws a circle in the ghost view only when op 0xbe's last word set its keep byte
int scene_effects_iris_is_drawn(const struct scene_effects *effects, const struct scene_iris *iris)
{
    return iris->in_use && (iris->shows_in_the_ghost_view || !effects->ghost_view_is_up);
}

float scene_effects_iris_radius(const struct scene_iris *iris)
{
    return iris->radius.value * iris->share_of_radius;
}

static int a_larger_iris_touches(const struct scene_effects *effects, const struct scene_iris *iris)
{
    int index;

    for (index = 0; index < SCENE_IRIS_MAX; index++) {
        const struct scene_iris *other;
        float away_x;
        float away_y;
        float reach;

        other = &effects->irises[index];
        if (other == iris || !other->in_use || other->is_on_the_screen != iris->is_on_the_screen || other->alpha.value <= 0.0f || other->radius.value < iris->radius.value) {
            continue;
        }
        away_x = other->x.value - iris->x.value;
        away_y = other->y.value - iris->y.value;
        reach = other->radius.value + iris->radius.value;
        if (away_x * away_x + away_y * away_y < reach * reach) {
            return 1;
        }
    }
    return 0;
}

static void advance_irises(struct scene_effects *effects, unsigned long long elapsed_us)
{
    float step;
    int index;

    step = (float)elapsed_us / (float)MICROSECONDS_PER_TICK / IRIS_MERGE_TICKS;
    for (index = 0; index < SCENE_IRIS_MAX; index++) {
        if (effects->irises[index].in_use) {
            ramp_advance(&effects->irises[index].x, elapsed_us);
            ramp_advance(&effects->irises[index].y, elapsed_us);
            ramp_advance(&effects->irises[index].radius, elapsed_us);
            ramp_advance(&effects->irises[index].alpha, elapsed_us);
        }
    }
    for (index = 0; index < SCENE_IRIS_MAX; index++) {
        struct scene_iris *iris;

        iris = &effects->irises[index];
        if (!iris->in_use || iris->radius.value <= 0.0f || iris->alpha.value <= 0.0f) {
            continue;
        }
        iris->share_of_radius = iris->share_of_radius + (a_larger_iris_touches(effects, iris) ? -step : step);
        iris->share_of_radius = iris->share_of_radius < 0.0f ? 0.0f : iris->share_of_radius > 1.0f ? 1.0f : iris->share_of_radius;
    }
}

void scene_effects_reset(struct scene_effects *effects)
{
    memset(effects, 0, sizeof(*effects));
    ramp_set(&effects->brightness, 1.0f);
}

void scene_effects_advance(struct scene_effects *effects, unsigned long long elapsed_us)
{
    int index;

    for (index = 0; index < SCENE_BEAM_MAX; index++) {
        if (effects->beams[index].in_use) {
            ramp_advance(&effects->beams[index].apex_x, elapsed_us);
            ramp_advance(&effects->beams[index].apex_y, elapsed_us);
            ramp_advance(&effects->beams[index].base_x, elapsed_us);
            ramp_advance(&effects->beams[index].base_y, elapsed_us);
            ramp_advance(&effects->beams[index].half_width, elapsed_us);
            ramp_advance(&effects->beams[index].cover_alpha, elapsed_us);
        }
    }
    advance_irises(effects, elapsed_us);
    ramp_advance(&effects->brightness, elapsed_us);
    ramp_advance(&effects->flash_level, elapsed_us);
    ramp_advance(&effects->grey_level, elapsed_us);
    ramp_advance(&effects->dissolve_progress, elapsed_us);
    if (effects->dissolve_progress.value >= 1.0f) {
        effects->dissolve_is_on = 0;
    }
}

void scene_effects_create_beam(struct scene_effects *effects, const char *name, float apex_x, float apex_y, float base_x, float base_y, float half_width)
{
    struct scene_beam *beam;

    beam = find_beam(effects, name);
    if (beam == NULL) {
        beam = find_free_beam(effects);
    }
    if (beam == NULL) {
        run_log_write("scene too_many_beams name=%s", name);
        return;
    }
    snprintf(beam->name, sizeof(beam->name), "%s", name);
    ramp_set(&beam->apex_x, apex_x);
    ramp_set(&beam->apex_y, apex_y);
    ramp_set(&beam->base_x, base_x);
    ramp_set(&beam->base_y, base_y);
    ramp_set(&beam->cover_alpha, 1.0f);
    ramp_set(&beam->half_width, half_width);
    beam->is_on_the_screen = 0;
    beam->dark_depth = NATIVE_DEPTH_BEAM_DARK;
    beam->in_use = 1;
}

void scene_effects_pin_beam(struct scene_effects *effects, const char *name, int is_on_the_screen)
{
    struct scene_beam *beam;

    beam = find_beam(effects, name);
    if (beam != NULL) {
        beam->is_on_the_screen = is_on_the_screen;
    }
}

//* native table data_0209dcfc for the last word of op 0xbb, func_020634d8 gives it to the black sheet around the light
void scene_effects_layer_beam(struct scene_effects *effects, const char *name, int layer)
{
    static const int depths[] = { NATIVE_DEPTH_BEAM_DARK, 0x610, 0x440, 0x550, 0x461 };
    const int last_layer = (int)(sizeof(depths) / sizeof(depths[0])) - 1;
    struct scene_beam *beam;

    beam = find_beam(effects, name);
    if (beam != NULL) {
        beam->dark_depth = depths[layer < 0 ? 0 : (layer > last_layer ? last_layer : layer)];
    }
}

void scene_effects_animate_beam(struct scene_effects *effects, const char *name, float base_x, float base_y, float half_width, int ticks)
{
    struct scene_beam *beam;

    beam = find_beam(effects, name);
    if (beam == NULL) {
        run_log_write("scene beam_missing name=%s", name);
        return;
    }
    ramp_begin(&beam->base_x, base_x, ticks);
    ramp_begin(&beam->base_y, base_y, ticks);
    ramp_begin(&beam->half_width, half_width, ticks);
}

void scene_effects_move_beam_apex(struct scene_effects *effects, const char *name, float apex_x, float apex_y, int ticks)
{
    struct scene_beam *beam;

    beam = find_beam(effects, name);
    if (beam == NULL) {
        run_log_write("scene beam_missing name=%s", name);
        return;
    }
    ramp_begin(&beam->apex_x, apex_x, ticks);
    ramp_begin(&beam->apex_y, apex_y, ticks);
}

void scene_effects_ramp_beam_cover(struct scene_effects *effects, const char *name, float cover_alpha, int ticks)
{
    struct scene_beam *beam;

    beam = find_beam(effects, name);
    if (beam == NULL) {
        run_log_write("scene beam_missing name=%s", name);
        return;
    }
    ramp_begin(&beam->cover_alpha, cover_alpha, ticks);
}

int scene_effects_beam_is_open(const struct scene_beam *beam)
{
    return beam->in_use && beam->half_width.value > 0.0f && beam->cover_alpha.value >= FAINTEST_COVER_ALPHA;
}

static int any_beam_is_open(const struct scene_effects *effects)
{
    int index;

    for (index = 0; index < SCENE_BEAM_MAX; index++) {
        if (scene_effects_beam_is_open(&effects->beams[index])) {
            return 1;
        }
    }
    return 0;
}

static int beam_has_a_dark(const struct scene_beam *beam)
{
    return beam->in_use && beam->cover_alpha.value >= FAINTEST_COVER_ALPHA;
}

//* a closed beam lights nothing and its black sheet covers the whole room (native func_02061de0)
int scene_effects_any_beam_dark(const struct scene_effects *effects)
{
    int index;

    for (index = 0; index < SCENE_BEAM_MAX; index++) {
        if (beam_has_a_dark(&effects->beams[index])) {
            return 1;
        }
    }
    return 0;
}

//* all beams share one mask, so the front one decides
int scene_effects_beam_dark_depth(const struct scene_effects *effects)
{
    int depth;
    int index;

    depth = NATIVE_DEPTH_WATER;
    for (index = 0; index < SCENE_BEAM_MAX; index++) {
        if (beam_has_a_dark(&effects->beams[index]) && native_depth_is_in_front(effects->beams[index].dark_depth, depth)) {
            depth = effects->beams[index].dark_depth;
        }
    }
    return depth;
}

static float iris_cover_amount(const struct scene_effects *effects)
{
    float strongest;
    int index;

    strongest = 0.0f;
    for (index = 0; index < SCENE_IRIS_MAX; index++) {
        if (!scene_effects_iris_is_drawn(effects, &effects->irises[index])) {
            continue;
        }
        if (scene_effects_iris_radius(&effects->irises[index]) > 0.0f) {
            return 0.0f;
        }
        strongest = effects->irises[index].alpha.value > strongest ? effects->irises[index].alpha.value : strongest;
    }
    return strongest;
}

static float mask_cover_amount(const struct scene_effects *effects)
{
    if (scene_effects_any_iris(effects)) {
        return iris_cover_amount(effects);
    }
    if (!effects->mask_is_on || any_beam_is_open(effects)) {
        return 0.0f;
    }
    if (!effects->mask_uses_cover_alpha || (effects->mask_is_opaque && !effects->dissolve_is_on)) {
        return 1.0f;
    }
    return scene_effects_strongest_beam_cover(effects);
}

static float script_fade_amount(const struct scene_effects *effects)
{
    return effects->mask_is_on && effects->mask_uses_cover_alpha ? effects->mask_fade_alpha : 0.0f;
}

//* how much of the whole picture flat colors hide, where a beam or an open iris cuts the dark but not a script's own fade
float scene_effects_cover_amount(const struct scene_effects *effects)
{
    float wipe_cover;

    wipe_cover = effects->white_wipe_alpha * white_wipe_cover_at(effects->white_wipe_size, hypotf(RENDERER_WIDTH, RENDERER_HEIGHT) / 2.0f);
    return 1.0f - (1.0f - mask_cover_amount(effects)) * (1.0f - script_fade_amount(effects)) * (1.0f - effects->flash_level.value) * (1.0f - wipe_cover);
}

void scene_effects_set_cover_mask(struct scene_effects *effects, int should_be_on, int is_opaque, float fade_alpha, int fade_is_white)
{
    effects->mask_is_on = should_be_on;
    effects->mask_uses_cover_alpha = 1;
    effects->mask_is_opaque = is_opaque;
    effects->mask_fade_alpha = fade_alpha;
    effects->mask_fade_is_white = fade_is_white;
}

float scene_effects_strongest_beam_cover(const struct scene_effects *effects)
{
    float strongest;
    int index;

    strongest = 0.0f;
    for (index = 0; index < SCENE_BEAM_MAX; index++) {
        if (effects->beams[index].in_use && effects->beams[index].cover_alpha.value > strongest) {
            strongest = effects->beams[index].cover_alpha.value;
        }
    }
    return strongest;
}

void scene_effects_delete_beam(struct scene_effects *effects, const char *name)
{
    struct scene_beam *beam;

    beam = find_beam(effects, name);
    if (beam != NULL) {
        beam->in_use = 0;
    }
}

void scene_effects_set_mask(struct scene_effects *effects, int should_be_on)
{
    effects->mask_is_on = should_be_on;
    memset(effects->irises, 0, sizeof(effects->irises));
}

void scene_effects_delete_iris(struct scene_effects *effects, const char *name)
{
    struct scene_iris *iris;

    iris = find_iris(effects, name);
    if (iris != NULL) {
        iris->in_use = 0;
    }
}

void scene_effects_set_flash(struct scene_effects *effects, float level)
{
    ramp_set(&effects->flash_level, level);
}

void scene_effects_set_white_wipe(struct scene_effects *effects, float size, float alpha)
{
    effects->white_wipe_size = size;
    effects->white_wipe_alpha = alpha;
}

void scene_effects_set_grey(struct scene_effects *effects, float level)
{
    ramp_set(&effects->grey_level, level);
}

void scene_effects_fade_to_grey(struct scene_effects *effects, int ticks)
{
    ramp_begin(&effects->grey_level, 1.0f, ticks);
}

const struct scene_beam *scene_effects_find_beam(const struct scene_effects *effects, const char *name)
{
    int index;

    for (index = 0; index < SCENE_BEAM_MAX; index++) {
        if (effects->beams[index].in_use && strcmp(effects->beams[index].name, name) == 0) {
            return &effects->beams[index];
        }
    }
    return NULL;
}

void scene_effects_start_iris(struct scene_effects *effects, float x, float y, float radius, int ticks)
{
    if (find_iris(effects, SCENE_FILE_IRIS_NAME) == NULL) {
        scene_effects_create_iris(effects, SCENE_FILE_IRIS_NAME, x, y, 0.0f, 1.0f, 0);
    }
    scene_effects_place_iris(effects, SCENE_FILE_IRIS_NAME, x, y);
    scene_effects_ramp_iris_radius(effects, SCENE_FILE_IRIS_NAME, radius, ticks);
}

void scene_effects_create_iris(struct scene_effects *effects, const char *name, float x, float y, float radius, float alpha, int shows_in_the_ghost_view)
{
    struct scene_iris *iris;

    scene_effects_delete_iris(effects, name);
    iris = add_iris(effects, name);
    if (iris == NULL) {
        return;
    }
    ramp_set(&iris->x, x);
    ramp_set(&iris->y, y);
    ramp_set(&iris->radius, radius);
    ramp_set(&iris->alpha, alpha);
    iris->shows_in_the_ghost_view = shows_in_the_ghost_view;
}

void scene_effects_ramp_iris_radius(struct scene_effects *effects, const char *name, float radius, int ticks)
{
    struct scene_iris *iris;

    iris = find_iris(effects, name);
    if (iris != NULL) {
        ramp_begin(&iris->radius, radius, ticks);
    }
}

void scene_effects_ramp_iris_alpha(struct scene_effects *effects, const char *name, float alpha, int ticks)
{
    struct scene_iris *iris;

    iris = find_iris(effects, name);
    if (iris != NULL) {
        ramp_begin(&iris->alpha, alpha, ticks);
    }
}

void scene_effects_place_iris(struct scene_effects *effects, const char *name, float x, float y)
{
    struct scene_iris *iris;

    iris = find_iris(effects, name);
    if (iris != NULL) {
        ramp_set(&iris->x, x);
        ramp_set(&iris->y, y);
    }
}

void scene_effects_pin_iris(struct scene_effects *effects, const char *name, int is_on_the_screen)
{
    struct scene_iris *iris;

    iris = find_iris(effects, name);
    if (iris != NULL) {
        iris->is_on_the_screen = is_on_the_screen;
    }
}

void scene_effects_move_iris(struct scene_effects *effects, const char *name, float x, float y, int ticks)
{
    struct scene_iris *iris;

    iris = find_iris(effects, name);
    if (iris != NULL) {
        ramp_begin(&iris->x, x, ticks);
        ramp_begin(&iris->y, y, ticks);
    }
}

void scene_effects_dim_to(struct scene_effects *effects, float brightness, int ticks)
{
    ramp_begin(&effects->brightness, brightness, ticks);
}

void scene_effects_flash(struct scene_effects *effects, float brightness, int ticks)
{
    ramp_set(&effects->flash_level, brightness);
    ramp_begin(&effects->flash_level, 0.0f, ticks);
}

void scene_effects_start_dissolve(struct scene_effects *effects, float end_zoom, int ticks)
{
    effects->dissolve_is_on = 1;
    effects->dissolve_end_zoom = end_zoom;
    ramp_set(&effects->dissolve_progress, 0.0f);
    ramp_begin(&effects->dissolve_progress, 1.0f, ticks);
}

static int is_see_through(float alpha)
{
    return alpha > 0.0f && alpha < 1.0f;
}

int scene_effects_see_through_sheet_count(const struct scene_effects *effects)
{
    int has_an_iris;
    int count;
    int index;

    has_an_iris = 0;
    for (index = 0; index < SCENE_IRIS_MAX; index++) {
        has_an_iris = has_an_iris || (scene_effects_iris_is_drawn(effects, &effects->irises[index]) && is_see_through(effects->irises[index].alpha.value));
    }
    count = has_an_iris + is_see_through(1.0f - effects->brightness.value);
    if (effects->mask_is_on && effects->mask_uses_cover_alpha) {
        count = count + is_see_through(effects->mask_fade_alpha);
        count = count + (!effects->mask_is_opaque && !scene_effects_any_iris(effects) && is_see_through(scene_effects_strongest_beam_cover(effects)));
    }
    return count;
}
