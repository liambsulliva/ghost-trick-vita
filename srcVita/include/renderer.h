#ifndef RENDERER_H
#define RENDERER_H

#define RENDERER_WIDTH 960
#define RENDERER_HEIGHT 544
#define RENDERER_NO_TEXTURE 0

typedef unsigned int renderer_texture;

enum renderer_compressed_format {
    RENDERER_COMPRESSED_DXT5,
    RENDERER_COMPRESSED_DXT1
};

struct renderer_rect {
    float x;
    float y;
    float width;
    float height;
};

struct renderer_color {
    float red;
    float green;
    float blue;
    float alpha;
};

int renderer_init(void);
void renderer_shutdown(void);
void renderer_begin_frame(struct renderer_color clear_color);
void renderer_end_frame(void);
renderer_texture renderer_texture_create(const unsigned char *rgba_pixels, int width, int height);
renderer_texture renderer_texture_create_compressed(const unsigned char *blocks, unsigned int block_bytes, int width, int height, enum renderer_compressed_format format);
renderer_texture renderer_texture_create_compressed_empty(int width, int height, enum renderer_compressed_format format, void **blocks_out);
void renderer_texture_fill_compressed(void *destination, const unsigned char *blocks, int width, int height, enum renderer_compressed_format format);
void renderer_texture_destroy(renderer_texture texture);
void renderer_texture_set_sharp(renderer_texture texture);
unsigned int renderer_live_texture_count(void);
//* a tint above 1 brightens what it draws up to white, and above 2 counts as 2
void renderer_draw_sprite(renderer_texture texture, struct renderer_rect screen_area, struct renderer_rect texture_area, struct renderer_color tint);
enum renderer_overlap {
    RENDERER_OVERLAP_BLENDS,
    RENDERER_OVERLAP_PAINTS_ONCE,
    RENDERER_OVERLAP_IS_COVERED
};

//* sprites that paint once share each pixel's first color, and one that covers lets the pixel be painted again
void renderer_set_overlap(enum renderer_overlap overlap);
//* between begin and end shapes blend as the DS 3D layer does, a pixel's first color goes in whole and its largest alpha stays, and the end lays them over the picture
int renderer_glass_begin(void);
void renderer_glass_end(void);
void renderer_glass_free(void);
void renderer_draw_beam(renderer_texture texture, float from_x, float from_y, float to_x, float to_y, float half_width, struct renderer_color tint);
void renderer_draw_flat_sprite(renderer_texture texture, struct renderer_rect screen_area, struct renderer_rect texture_area, struct renderer_color color);
struct renderer_vertex {
    float x;
    float y;
    float u;
    float v;
};

//* takes a tint above 1 as renderer_draw_sprite does
void renderer_draw_triangles(renderer_texture texture, const struct renderer_vertex *corners, int triangle_count, struct renderer_color tint);
void renderer_draw_filled_rect(struct renderer_rect screen_area, struct renderer_color color);
void renderer_draw_filled_rects(const struct renderer_rect *screen_areas, int count, struct renderer_color color);
int renderer_snapshot_begin(void);
void renderer_snapshot_end(void);
void renderer_draw_snapshot(struct renderer_rect screen_area, float alpha);
//* the part is in fractions of the picture, from its top left
void renderer_draw_snapshot_part(struct renderer_rect screen_area, struct renderer_rect part, float alpha);
void renderer_set_vblanks_per_frame(int vblanks);
void renderer_set_vsync(int is_on);
void renderer_raise_contrast(void);
void renderer_raise_contrast_in(struct renderer_rect screen_area);
void renderer_draw_turned_snapshot(float center_x, float center_y, float half_width, float half_height, float degrees, float alpha);

#endif
