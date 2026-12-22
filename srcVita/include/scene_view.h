#ifndef SCENE_VIEW_H
#define SCENE_VIEW_H

#include "renderer.h"
#include "scene_stage.h"
#include "ds_units.h"

#define SCENE_VIEW_DS_SCREEN_WIDTH ((float)DS_VIEW_WIDTH)
#define SCENE_VIEW_DS_SCREEN_HEIGHT ((float)DS_VIEW_HEIGHT)
#define SCENE_VIEW_WIDTH_IN_DS_PIXELS ((float)RENDERER_WIDTH / VITA_PIXELS_PER_DS_PIXEL)
#define SCENE_VIEW_HEIGHT_IN_DS_PIXELS ((float)RENDERER_HEIGHT / VITA_PIXELS_PER_DS_PIXEL)
#define SCENE_VIEW_CARD_WIDTH 720.0f
#define SCENE_VIEW_CARD_HEIGHT 540.0f
#define SCENE_VIEW_DISSOLVE_ANCHOR_X ((float)RENDERER_WIDTH / 2.0f)
#define SCENE_VIEW_DISSOLVE_ANCHOR_Y (((float)RENDERER_HEIGHT + SCENE_VIEW_DS_SCREEN_HEIGHT * VITA_PIXELS_PER_DS_PIXEL) / 2.0f)

struct scene_view_circle {
    float center_x;
    float center_y;
    float radius;
};

void scene_view_start(void);
void scene_view_stop(void);
int scene_view_visible_art_is_loading(const struct scene_stage *stage);
void scene_view_screen_to_world(const struct scene_stage *stage, float screen_x, float screen_y, float *x, float *y);
void scene_view_world_to_screen(const struct scene_stage *stage, float x, float y, float *screen_x, float *screen_y);
//* where the room's art is on the screen, with black around it
struct renderer_rect scene_view_art_on_screen(const struct scene_stage *stage);
//* covers again whatever an effect of the room drew past its art
void scene_view_draw_black_around_art(const struct scene_stage *stage);
float scene_view_narration_offset(const struct scene_stage *stage);
void scene_view_forget_held_poses(void);
struct renderer_color scene_view_color_at_level(int level);
struct renderer_color scene_view_color_of_art(const char *texture_name, struct renderer_color color);
void scene_view_draw_world(const struct scene_stage *stage);
void scene_view_draw_light_circles(const struct scene_stage *stage);
int scene_view_soul_is_over_the_beams(const struct scene_stage *stage);
void scene_view_draw_beams(const struct scene_stage *stage);
int scene_view_light_circles(const struct scene_stage *stage, struct scene_view_circle *circles);
void scene_view_draw_covers(const struct scene_stage *stage);
//* the black or white a script lays over the picture, for a still drawn above the world
void scene_view_draw_scripted_cover(const struct scene_effects *effects);
int scene_view_light_reaches_the_film(const struct scene_effects *effects);
void scene_view_draw_brightness(const struct scene_stage *stage);
int scene_view_snapshot_stage(const struct scene_stage *stage);

#endif
