#include <stdlib.h>
#include "renderer.h"

static unsigned int next_texture = 1;
static unsigned int live_textures;
static unsigned char *fill_target;

int renderer_init(void)
{
    return 1;
}

void renderer_shutdown(void)
{
}

void renderer_begin_frame(struct renderer_color clear_color)
{
    (void)clear_color;
}

void renderer_end_frame(void)
{
}

renderer_texture renderer_texture_create(const unsigned char *rgba_pixels, int width, int height)
{
    (void)rgba_pixels;
    (void)width;
    (void)height;
    live_textures = live_textures + 1;
    next_texture = next_texture + 1;
    return next_texture;
}

renderer_texture renderer_texture_create_compressed(const unsigned char *blocks, unsigned int block_bytes, int width, int height, enum renderer_compressed_format format)
{
    (void)blocks;
    (void)block_bytes;
    (void)width;
    (void)height;
    (void)format;
    live_textures = live_textures + 1;
    next_texture = next_texture + 1;
    return next_texture;
}

renderer_texture renderer_texture_create_compressed_empty(int width, int height, enum renderer_compressed_format format, void **blocks_out)
{
    (void)width;
    (void)height;
    (void)format;
    if (fill_target == NULL) {
        fill_target = malloc(16);
    }
    *blocks_out = fill_target;
    live_textures = live_textures + 1;
    next_texture = next_texture + 1;
    return next_texture;
}

void renderer_texture_fill_compressed(void *destination, const unsigned char *blocks, int width, int height, enum renderer_compressed_format format)
{
    (void)destination;
    (void)blocks;
    (void)width;
    (void)height;
    (void)format;
}

void renderer_texture_destroy(renderer_texture texture)
{
    (void)texture;
    live_textures = live_textures - 1;
}

void renderer_texture_set_sharp(renderer_texture texture)
{
    (void)texture;
}

unsigned int renderer_live_texture_count(void)
{
    return live_textures;
}

void renderer_draw_sprite(renderer_texture texture, struct renderer_rect screen_area, struct renderer_rect texture_area, struct renderer_color tint)
{
    (void)texture;
    (void)screen_area;
    (void)texture_area;
    (void)tint;
}

void renderer_draw_beam(renderer_texture texture, float from_x, float from_y, float to_x, float to_y, float half_width, struct renderer_color tint)
{
    (void)texture;
    (void)from_x;
    (void)from_y;
    (void)to_x;
    (void)to_y;
    (void)half_width;
    (void)tint;
}

int renderer_glass_begin(void)
{
    return 1;
}

void renderer_glass_end(void)
{
}

void renderer_glass_free(void)
{
}

void renderer_set_overlap(enum renderer_overlap overlap)
{
    (void)overlap;
}

void renderer_draw_flat_sprite(renderer_texture texture, struct renderer_rect screen_area, struct renderer_rect texture_area, struct renderer_color color)
{
    (void)texture;
    (void)screen_area;
    (void)texture_area;
    (void)color;
}

void renderer_draw_triangles(renderer_texture texture, const struct renderer_vertex *corners, int triangle_count, struct renderer_color tint)
{
    (void)texture;
    (void)corners;
    (void)triangle_count;
    (void)tint;
}

void renderer_draw_filled_rect(struct renderer_rect screen_area, struct renderer_color color)
{
    (void)screen_area;
    (void)color;
}

void renderer_draw_filled_rects(const struct renderer_rect *screen_areas, int count, struct renderer_color color)
{
    (void)screen_areas;
    (void)count;
    (void)color;
}

int renderer_snapshot_begin(void)
{
    return 1;
}

void renderer_snapshot_end(void)
{
}

void renderer_draw_snapshot(struct renderer_rect screen_area, float alpha)
{
    (void)screen_area;
    (void)alpha;
}

void renderer_draw_snapshot_part(struct renderer_rect screen_area, struct renderer_rect part, float alpha)
{
    (void)screen_area;
    (void)part;
    (void)alpha;
}

void renderer_set_vblanks_per_frame(int vblanks)
{
    (void)vblanks;
}

void renderer_set_vsync(int is_on)
{
    (void)is_on;
}

void renderer_raise_contrast(void)
{
}

void renderer_raise_contrast_in(struct renderer_rect screen_area)
{
    (void)screen_area;
}

void renderer_draw_turned_snapshot(float center_x, float center_y, float half_width, float half_height, float degrees, float alpha)
{
    (void)center_x;
    (void)center_y;
    (void)half_width;
    (void)half_height;
    (void)degrees;
    (void)alpha;
}
