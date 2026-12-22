#ifndef CLASS_EFFECTS_H
#define CLASS_EFFECTS_H

#include "dark_cover.h"

#define CLASS_EFFECT_TRAIL_POINTS 32
#define CLASS_EFFECT_SMOKE_PUFFS 32
#define CLASS_EFFECT_DEFAULT_LEVEL (-1)

enum class_effect_kind {
    CLASS_EFFECT_DARK_SCREEN,
    CLASS_EFFECT_DARK_LEFT_HALF,
    CLASS_EFFECT_DARK_ROOMS,
    CLASS_EFFECT_DARK_CHANDELIER,
    CLASS_EFFECT_LANTERN,
    CLASS_EFFECT_LANTERN_IN_ROOM,
    CLASS_EFFECT_LANTERN_WINKING,
    CLASS_EFFECT_LANTERN_DIMMING,
    CLASS_EFFECT_CHANDELIER,
    CLASS_EFFECT_HELMET_LIGHT,
    CLASS_EFFECT_TORCH_GLOW,
    CLASS_EFFECT_ELECTRIC_TORCH,
    CLASS_EFFECT_DOOR_LIGHT,
    CLASS_EFFECT_GOGGLES,
    CLASS_EFFECT_SMOKE,
    CLASS_EFFECT_SMOKE_CURTAIN,
    CLASS_EFFECT_WATER,
    CLASS_EFFECT_PLAIN_BURST,
    CLASS_EFFECT_DRAWN_ELSEWHERE
};

struct class_effect_spec {
    int id;
    enum class_effect_kind kind;
    int default_level;
    int variant;
};

struct class_effect_puff {
    int is_alive;
    int is_growing;
    int x;
    int y;
    int speed_x;
    int speed_y;
    int size;
    int growth;
    int alpha;
};

//* positions are DS pixels with y down, other numbers keep the units of the native classes
struct class_effect {
    const struct class_effect_spec *spec;
    float x;
    float y;
    float aim_degrees;
    float scale_x;
    float scale_y;
    int level;
    int is_flipped;
    int status;
    int reached_status;
    int is_signalled;
    int is_over;
    int ticks;
    int key;
    int key_ticks;
    int radius;
    int radius_speed;
    int alpha;
    int width;
    int pulse;
    int pulse_step;
    unsigned int random;
    float trail_x[CLASS_EFFECT_TRAIL_POINTS];
    float trail_y[CLASS_EFFECT_TRAIL_POINTS];
    struct class_effect_puff puffs[CLASS_EFFECT_SMOKE_PUFFS];
};

struct class_effect_water_point {
    float x;
    float y;
};

struct class_effect_view {
    float center_x;
    float center_y;
    float camera_x;
    float camera_y;
    float pixels_per_unit;
    float ds_screen_left;
};

const struct class_effect_spec *class_effects_find(int id);
void class_effect_start(struct class_effect *effect, const struct class_effect_spec *spec, float x, float y);
void class_effect_set_level(struct class_effect *effect, int level, int is_flipped);
void class_effect_step(struct class_effect *effect, int world_is_paused, int steps_while_paused);
void class_effect_dim_with(struct class_effect *lantern, const struct class_effect *darkness);
void class_effects_darken(struct dark_cover *cover, const struct class_effect *const *effects, int count, const struct class_effect_view *view);
int class_effect_is_dark_or_light(const struct class_effect *effect);
int class_effect_water_surface(const struct class_effect *effect, float screen_x, float screen_y, float pixels_per_unit, float screen_width, struct class_effect_water_point *points, int most);

#endif
