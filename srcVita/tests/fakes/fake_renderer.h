#ifndef FAKE_RENDERER_H
#define FAKE_RENDERER_H

#include "renderer.h"

#define FAKE_DRAW_MAX 4096
#define FAKE_BATCHED_RECT_MAX 16384

struct fake_draw {
    renderer_texture texture;
    int is_filled_rect;
    int is_rect_batch;
    int batched_rect_count;
    int first_batched_rect;
    struct renderer_rect screen_area;
    struct renderer_rect texture_area;
    struct renderer_rect first_piece;
    struct renderer_color color;
    int is_snapshot;
    int is_contrast;
    int is_flat;
    enum renderer_overlap overlap;
    int is_on_the_glass;
};

typedef void (*fake_triangle_watcher)(renderer_texture texture, const struct renderer_vertex *corners, int triangle_count, struct renderer_color tint);

void fake_renderer_reset(void);
void fake_renderer_watch_triangles(fake_triangle_watcher watcher);
void fake_renderer_clear_draws(void);
int fake_renderer_draw_count(void);
enum renderer_overlap fake_renderer_overlap(void);
int fake_renderer_glass_is_on(void);
int fake_renderer_glass_begin_count(void);
const struct fake_draw *fake_renderer_draw(int index);
const struct renderer_rect *fake_renderer_batched_rects(const struct fake_draw *draw);
int fake_renderer_textures_alive(void);
int fake_renderer_textures_created(void);
int fake_renderer_texture_width(renderer_texture texture);
int fake_renderer_newest_texture_alpha(int x, int y);
void fake_renderer_fail_uploads(int should_fail);
int fake_renderer_texture_is_filled(renderer_texture texture);
int fake_renderer_unfilled_draws(void);
int fake_renderer_texture_is_alive(renderer_texture texture);
int fake_renderer_texture_is_sharp(renderer_texture texture);
void fake_renderer_fail_snapshots(int should_fail);
int fake_renderer_snapshots_taken(void);
int fake_renderer_snapshot_is_open(void);
int fake_renderer_snapshot_draw_count(void);
const struct fake_draw *fake_renderer_snapshot_draw(int index);

int fake_renderer_vblanks_per_frame(void);
int fake_renderer_vsync_is_on(void);

#endif
