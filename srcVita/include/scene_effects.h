#ifndef SCENE_EFFECTS_H
#define SCENE_EFFECTS_H

#include "asset_name.h"
#include "spotlight_mask.h"

#define SCENE_BEAM_MAX SPOTLIGHT_MASK_TRIANGLE_MAX
#define SCENE_WHITE_WIPE_FULL_SIZE 8.0f

struct scene_ramp {
    float value;
    float start;
    float target;
    unsigned long long elapsed_us;
    unsigned long long total_us;
};

struct scene_beam {
    char name[ASSET_NAME_MAX];
    struct scene_ramp apex_x;
    struct scene_ramp apex_y;
    struct scene_ramp base_x;
    struct scene_ramp base_y;
    struct scene_ramp half_width;
    struct scene_ramp cover_alpha;
    int is_on_the_screen;
    int in_use;
};

struct scene_effects {
    struct scene_beam beams[SCENE_BEAM_MAX];
    int mask_is_on;
    int mask_uses_cover_alpha;
    int mask_is_opaque;
    float mask_fade_alpha;
    int mask_fade_is_white;
    int iris_is_on;
    int iris_is_on_the_screen;
    int iris_waits_for_the_living_view;
    struct scene_ramp iris_x;
    struct scene_ramp iris_y;
    struct scene_ramp iris_radius;
    struct scene_ramp iris_alpha;
    struct scene_ramp brightness;
    struct scene_ramp flash_level;
    struct scene_ramp grey_level;
    float white_wipe_size;
    float white_wipe_alpha;
    struct scene_ramp dissolve_progress;
    float dissolve_end_zoom;
    int dissolve_is_on;
};

void scene_effects_reset(struct scene_effects *effects);
void scene_effects_advance(struct scene_effects *effects, unsigned long long elapsed_us);
void scene_effects_create_beam(struct scene_effects *effects, const char *name, float apex_x, float apex_y, float base_x, float base_y, float half_width);
void scene_effects_pin_beam(struct scene_effects *effects, const char *name, int is_on_the_screen);
void scene_effects_animate_beam(struct scene_effects *effects, const char *name, float base_x, float base_y, float half_width, int ticks);
void scene_effects_move_beam_apex(struct scene_effects *effects, const char *name, float apex_x, float apex_y, int ticks);
void scene_effects_ramp_beam_cover(struct scene_effects *effects, const char *name, float cover_alpha, int ticks);
void scene_effects_delete_beam(struct scene_effects *effects, const char *name);
void scene_effects_set_cover_mask(struct scene_effects *effects, int should_be_on, int is_opaque, float fade_alpha, int fade_is_white);
float scene_effects_strongest_beam_cover(const struct scene_effects *effects);
float scene_effects_cover_amount(const struct scene_effects *effects);
void scene_effects_set_mask(struct scene_effects *effects, int should_be_on);
void scene_effects_stop_iris(struct scene_effects *effects);
void scene_effects_set_flash(struct scene_effects *effects, float level);
void scene_effects_set_white_wipe(struct scene_effects *effects, float size, float alpha);
void scene_effects_set_grey(struct scene_effects *effects, float level);
void scene_effects_fade_to_grey(struct scene_effects *effects, int ticks);
const struct scene_beam *scene_effects_find_beam(const struct scene_effects *effects, const char *name);
void scene_effects_start_iris(struct scene_effects *effects, float x, float y, float radius, int ticks);
void scene_effects_create_iris(struct scene_effects *effects, float x, float y, float radius, float alpha);
void scene_effects_ramp_iris_radius(struct scene_effects *effects, float radius, int ticks);
void scene_effects_ramp_iris_alpha(struct scene_effects *effects, float alpha, int ticks);
void scene_effects_place_iris(struct scene_effects *effects, float x, float y);
void scene_effects_pin_iris(struct scene_effects *effects, int is_on_the_screen);
void scene_effects_move_iris(struct scene_effects *effects, float x, float y, int ticks);
void scene_effects_dim_to(struct scene_effects *effects, float brightness, int ticks);
void scene_effects_flash(struct scene_effects *effects, float brightness, int ticks);
void scene_effects_start_dissolve(struct scene_effects *effects, float end_zoom, int ticks);

#endif
