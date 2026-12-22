#define renderer_init real_renderer_init
#define renderer_shutdown real_renderer_shutdown
#define renderer_begin_frame real_renderer_begin_frame
#define renderer_end_frame real_renderer_end_frame
#define renderer_texture_create real_renderer_texture_create
#define renderer_texture_create_compressed real_renderer_texture_create_compressed
#define renderer_texture_create_compressed_empty real_renderer_texture_create_compressed_empty
#define renderer_texture_fill_compressed real_renderer_texture_fill_compressed
#define renderer_texture_destroy real_renderer_texture_destroy
#define renderer_texture_set_sharp real_renderer_texture_set_sharp
#define renderer_live_texture_count real_renderer_live_texture_count
#define renderer_draw_sprite real_renderer_draw_sprite
#define renderer_draw_flat_sprite real_renderer_draw_flat_sprite
#define renderer_draw_beam real_renderer_draw_beam
#define renderer_draw_filled_rect real_renderer_draw_filled_rect
#define renderer_draw_filled_rects real_renderer_draw_filled_rects
#define renderer_snapshot_begin real_renderer_snapshot_begin
#define renderer_snapshot_end real_renderer_snapshot_end
#define renderer_draw_snapshot real_renderer_draw_snapshot
#define renderer_draw_snapshot_part real_renderer_draw_snapshot_part
#define renderer_draw_turned_snapshot real_renderer_draw_turned_snapshot
#define renderer_draw_triangles real_renderer_draw_triangles
#define renderer_set_vblanks_per_frame real_renderer_set_vblanks_per_frame
#define renderer_set_vsync real_renderer_set_vsync
#define renderer_set_overlap real_renderer_set_overlap
#define renderer_glass_begin real_renderer_glass_begin
#define renderer_glass_end real_renderer_glass_end
#define renderer_glass_free real_renderer_glass_free
#define renderer_raise_contrast real_renderer_raise_contrast
#define renderer_raise_contrast_in real_renderer_raise_contrast_in
#include "../host/host_renderer.c"
#include "test_support.h"

#define HALF 0.5f

static const struct renderer_color black = { 0.0f, 0.0f, 0.0f, 1.0f };
static const struct renderer_color half_white = { 1.0f, 1.0f, 1.0f, HALF };

static int pixels_with(float level)
{
    int count;
    int index;

    count = 0;
    for (index = 0; index < RENDERER_WIDTH * RENDERER_HEIGHT; index++) {
        count = count + (screen[index * CHANNELS] == level);
    }
    return count;
}

static int pixels_filled_once_and_never_twice(void)
{
    int once;

    once = pixels_with(HALF);
    CHECK_INT(once + pixels_with(0.0f), RENDERER_WIDTH * RENDERER_HEIGHT);
    return once;
}

static int centres_between(float start, float end)
{
    return (int)ceilf(end - 0.5f) - (int)ceilf(start - 0.5f);
}

static void test_a_quad_fills_every_pixel_once(void)
{
    int step;

    for (step = 0; step < 40; step++) {
        struct renderer_rect area = { 20.0f + 0.3f * (float)step, 10.0f + 0.7f * (float)step, 420.0f + 0.9f * (float)step, 420.0f + 0.9f * (float)step };

        renderer_begin_frame(black);
        renderer_draw_filled_rect(area, half_white);
        CHECK_INT(pixels_filled_once_and_never_twice(), centres_between(area.x, area.x + area.width) * centres_between(area.y, area.y + area.height));
    }
}

static void test_tiles_side_by_side_leave_no_line_between_them(void)
{
    const struct renderer_rect tiles[] = {
        { 100.5f, 50.5f, 32.0f, 32.0f }, { 132.5f, 50.5f, 32.0f, 32.0f }, { 100.5f, 82.5f, 32.0f, 32.0f }, { 132.5f, 82.5f, 32.0f, 32.0f },
    };

    renderer_begin_frame(black);
    renderer_draw_filled_rects(tiles, 4, half_white);
    CHECK_INT(pixels_filled_once_and_never_twice(), 64 * 64);
}

static void test_a_turned_quad_has_no_hole_and_no_pixel_twice(void)
{
    static const struct renderer_vertex corners[] = {
        { .x = 480.0f, .y = 72.0f }, { .x = 680.0f, .y = 272.0f }, { .x = 280.0f, .y = 272.0f },
        { .x = 680.0f, .y = 272.0f }, { .x = 480.0f, .y = 472.0f }, { .x = 280.0f, .y = 272.0f },
    };
    int x;
    int y;

    renderer_begin_frame(black);
    renderer_draw_triangles(RENDERER_NO_TEXTURE, corners, 2, half_white);
    (void)pixels_filled_once_and_never_twice();
    for (y = 80; y < 464; y++) {
        for (x = 280; x < 680; x++) {
            if (abs(x - 480) + abs(y - 272) < 196) {
                CHECK(screen[(y * RENDERER_WIDTH + x) * CHANNELS] == HALF);
            }
        }
    }
}

static void test_the_order_of_the_corners_does_not_matter(void)
{
    static const struct renderer_vertex forward[] = { { .x = 10.0f, .y = 10.0f }, { .x = 90.0f, .y = 10.0f }, { .x = 10.0f, .y = 90.0f } };
    static const struct renderer_vertex backward[] = { { .x = 10.0f, .y = 10.0f }, { .x = 10.0f, .y = 90.0f }, { .x = 90.0f, .y = 10.0f } };
    int count;

    renderer_begin_frame(black);
    renderer_draw_triangles(RENDERER_NO_TEXTURE, forward, 1, half_white);
    count = pixels_filled_once_and_never_twice();
    CHECK(count > 0);
    renderer_begin_frame(black);
    renderer_draw_triangles(RENDERER_NO_TEXTURE, backward, 1, half_white);
    CHECK_INT(pixels_filled_once_and_never_twice(), count);
}

static void draw_a_square(float x, enum renderer_overlap overlap, struct renderer_color color)
{
    renderer_set_overlap(overlap);
    renderer_draw_filled_rect((struct renderer_rect){ x, 0.0f, 20.0f, 20.0f }, color);
}

static float level_at(int x)
{
    return screen[(10 * RENDERER_WIDTH + x) * CHANNELS];
}

static void test_sprites_that_paint_once_share_one_layer_of_color(void)
{
    renderer_begin_frame(black);
    draw_a_square(0.0f, RENDERER_OVERLAP_BLENDS, half_white);
    draw_a_square(10.0f, RENDERER_OVERLAP_BLENDS, half_white);
    CHECK(level_at(5) == HALF && level_at(15) == 0.75f && level_at(25) == HALF);
    renderer_begin_frame(black);
    draw_a_square(0.0f, RENDERER_OVERLAP_PAINTS_ONCE, half_white);
    draw_a_square(10.0f, RENDERER_OVERLAP_PAINTS_ONCE, half_white);
    CHECK(level_at(5) == HALF && level_at(15) == HALF && level_at(25) == HALF);
    draw_a_square(10.0f, RENDERER_OVERLAP_IS_COVERED, black);
    draw_a_square(0.0f, RENDERER_OVERLAP_PAINTS_ONCE, half_white);
    CHECK(level_at(5) == HALF && level_at(15) == HALF && level_at(25) == 0.0f);
    renderer_set_overlap(RENDERER_OVERLAP_BLENDS);
    draw_a_square(0.0f, RENDERER_OVERLAP_PAINTS_ONCE, half_white);
    CHECK(level_at(5) == 0.75f);
    renderer_set_overlap(RENDERER_OVERLAP_BLENDS);
}

static void fill_the_blocks(unsigned char *blocks, int count, unsigned int color)
{
    int index;

    memset(blocks, 0, (size_t)count * DXT1_BLOCK_BYTES);
    for (index = 0; index < count; index++) {
        blocks[index * DXT1_BLOCK_BYTES] = (unsigned char)(color & 255u);
        blocks[index * DXT1_BLOCK_BYTES + 1] = (unsigned char)(color >> 8);
    }
}

//* the loader fills a texture that may have been drawn already
static void test_art_that_arrives_after_a_draw_shows(void)
{
    const struct renderer_rect area = { 0.0f, 0.0f, 6.0f, 6.0f };
    const struct renderer_rect whole = { 0.0f, 0.0f, 1.0f, 1.0f };
    const struct renderer_color white = { 1.0f, 1.0f, 1.0f, 1.0f };
    unsigned char blocks[4 * DXT1_BLOCK_BYTES];
    renderer_texture texture;
    void *destination;

    texture = renderer_texture_create_compressed_empty(6, 6, RENDERER_COMPRESSED_DXT1, &destination);
    fill_the_blocks(blocks, 4, 0xf800u);
    renderer_texture_fill_compressed(destination, blocks, 6, 6, RENDERER_COMPRESSED_DXT1);
    renderer_begin_frame(black);
    renderer_draw_sprite(texture, area, whole, white);
    CHECK_INT(pixels_with(1.0f), 36);
    fill_the_blocks(blocks, 3, 0x07e0u);
    renderer_texture_fill_compressed(destination, blocks, 6, 6, RENDERER_COMPRESSED_DXT1);
    renderer_begin_frame(black);
    renderer_draw_sprite(texture, area, whole, white);
    CHECK_INT(pixels_with(1.0f), 4);
    CHECK(screen[1] == 1.0f && screen[(5 * RENDERER_WIDTH + 5) * CHANNELS + 1] == 0.0f);
    renderer_texture_destroy(texture);
}

static void test_the_glass_blends_as_the_ds_3d_layer_does(void)
{
    static const struct renderer_color white_at_half = { 1.0f, 1.0f, 1.0f, 0.5f };
    static const struct renderer_color black_at_three_quarters = { 0.0f, 0.0f, 0.0f, 0.75f };

    renderer_begin_frame(half_white);
    renderer_draw_filled_rect((struct renderer_rect){ 0.0f, 0.0f, 100.0f, 20.0f }, (struct renderer_color){ 0.5f, 0.5f, 0.5f, 1.0f });
    CHECK(renderer_glass_begin());
    draw_a_square(0.0f, RENDERER_OVERLAP_BLENDS, white_at_half);
    draw_a_square(10.0f, RENDERER_OVERLAP_BLENDS, black_at_three_quarters);
    draw_a_square(20.0f, RENDERER_OVERLAP_BLENDS, black_at_three_quarters);
    renderer_glass_end();
    CHECK(level_at(5) == 0.75f);
    CHECK(level_at(15) == 0.25f * 0.75f + 0.5f * 0.25f);
    CHECK(level_at(25) == 0.125f);
    CHECK(level_at(35) == 0.125f);
    CHECK(level_at(45) == 0.5f);
}

int main(void)
{
    test_a_quad_fills_every_pixel_once();
    test_tiles_side_by_side_leave_no_line_between_them();
    test_a_turned_quad_has_no_hole_and_no_pixel_twice();
    test_the_order_of_the_corners_does_not_matter();
    test_sprites_that_paint_once_share_one_layer_of_color();
    test_art_that_arrives_after_a_draw_shows();
    test_the_glass_blends_as_the_ds_3d_layer_does();
    return test_finish("unit/host_renderer");
}
