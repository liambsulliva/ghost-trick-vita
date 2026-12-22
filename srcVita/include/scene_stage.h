#ifndef SCENE_STAGE_H
#define SCENE_STAGE_H

#include "animation.h"
#include "asset_name.h"
#include "scene_effects.h"
#include "scene_layers.h"

#define SCENE_PLATE_MAX 16
#define SCENE_GHOST_CICEL 0
#define SCENE_GHOST_MISSILE 1
#define SCENE_GHOST_BOSS 2
#define SCENE_OBJECT_MAX 128
#define SCENE_LAYER_OVER_THE_FADES 8192

struct scene_plate {
    char texture_name[ASSET_NAME_MAX];
    char soul_texture_name[ASSET_NAME_MAX];
    char missile_texture_name[ASSET_NAME_MAX];
    char boss_texture_name[ASSET_NAME_MAX];
    float x;
    float y;
    float width;
    float height;
};

#define SCENE_COLOR_LEVEL_NORMAL 256
#define SCENE_COLOR_FILTER_ALARM 9
#define SCENE_NO_GHOST_COPY (-1)
#define SCENE_GHOST_COPY_LEVEL_FULL 31

//* the numbers soul.txt gives a look
enum scene_soul_paint {
    SCENE_SOUL_PAINT_ART,
    SCENE_SOUL_PAINT_FLAT,
    SCENE_SOUL_PAINT_BRIGHTNESS
};

struct scene_object {
    char name[ASSET_NAME_MAX];
    struct animation_player player;
    float x;
    float y;
    int layer;
    int is_flipped;
    int in_use;
    int hides_in_living_view;
    int hides_in_soul_view;
    int has_soul_tint;
    float soul_red;
    float soul_green;
    float soul_blue;
    float soul_alpha;
    int soul_paint;
    int soul_turns_with_ghost;
    int is_outlined;
    float outline_red;
    float outline_green;
    float outline_blue;
    int color_level;
    int color_filter;
    int keeps_its_colors;
    int ghost_copy_level;
    float flash_alpha;
    float repeat_width;
};

struct scene_stage {
    struct scene_plate plates[SCENE_PLATE_MAX];
    int plate_count;
    struct scene_object objects[SCENE_OBJECT_MAX];
    float camera_x;
    float camera_y;
    float shake_x;
    float shake_y;
    float object_origin_x;
    float object_origin_y;
    float fade_amount;
    int soul_mode_is_on;
    int soul_ghost;
    int mono_mode_is_on;
    int camera_tone_is_on;
    int new_art_keeps_its_colors;
    int greys_begun;
    int world_is_covered;
    int background_color_level;
    int background_loops;
    float background_loop_position;
    char card_texture[ASSET_NAME_MAX];
    struct scene_effects effects;
    struct scene_layers layers;
};

void scene_stage_reset(void);
const struct scene_stage *scene_stage_view(void);
struct scene_effects *scene_stage_effects(void);
struct scene_layers *scene_stage_layers(void);
void scene_stage_clear_room(void);
void scene_stage_clear_plates(void);
void scene_stage_add_plate(const char *texture_name, float x, float y, float width, float height);
void scene_stage_set_last_plate_soul_texture(const char *texture_name);
void scene_stage_set_last_plate_ghost_textures(const char *missile_texture_name, const char *boss_texture_name);
void scene_stage_set_soul_ghost(int ghost);
int scene_stage_soul_ghost(void);
void scene_stage_set_soul_mode(int is_on);
void scene_stage_set_mono_mode(int is_on);
void scene_stage_set_camera_tone(void);
void scene_stage_fade_to_mono(int ticks);
int scene_stage_is_all_grey(void);
void scene_stage_spare_new_art_from_grey(void);
int scene_stage_grey_new_art_is_spared(void);
void scene_stage_set_world_covered(int is_on);
void scene_stage_set_object_flipped(const char *object_name, int is_flipped);
void scene_stage_set_object_soul_tint(const char *object_name, float red, float green, float blue, float alpha, int paint, int turns_with_ghost);
void scene_stage_set_object_color_level(const char *object_name, int level);
void scene_stage_set_object_color_filter(const char *object_name, int filter);
void scene_stage_clear_object_soul_tint(const char *object_name);
void scene_stage_outline_object(const char *object_name, float red, float green, float blue);
void scene_stage_clear_outlines(void);
void scene_stage_set_object_keeps_its_colors(const char *object_name, int is_on);
void scene_stage_set_object_ghost_copy(const char *object_name, int level);
void scene_stage_set_object_flash(const char *object_name, float alpha);
void scene_stage_set_background_color_level(int level);
void scene_stage_set_background_loop(float position);
void scene_stage_set_object_repeat(const char *object_name, float width);
int scene_stage_set_object(const char *object_name, const char *animation_name, float x, float y, int layer, int is_flipped);
void scene_stage_remove_object(const char *object_name);
void scene_stage_place_object(const char *object_name, const char *animation_name, float x, float y, int layer, int frame_index);
void scene_stage_set_camera(float x, float y);
void scene_stage_shake_camera(float x, float y);
void scene_stage_set_object_origin(float x, float y);
void scene_stage_set_object_views(const char *object_name, int shows_in_living_view, int shows_in_soul_view);
void scene_stage_show_card(const char *texture_name);
void scene_stage_hide_card(void);
void scene_stage_set_fade(float fade_amount);
float scene_stage_cover_amount(void);
void scene_stage_advance_objects(unsigned long long elapsed_us);
void scene_stage_log_coverage(void);
void scene_stage_request_animation_textures(const struct animation *animation);
int scene_stage_plays_animation(const struct animation *animation);

#endif
