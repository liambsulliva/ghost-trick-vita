#include <math.h>
#include <stdint.h>
#include <string.h>
#include <psp2/display.h>
#include <psp2/gxm.h>
#include <vitaGL.h>
#include "device_stats.h"
#include "renderer.h"
#include "run_log.h"

#define RENDERER_POOL_SIZE 0x800000
#define RENDERER_MAIN_MEMORY_LEFT_FOR_APP 0x1000000
#define RENDERER_VIDEO_MEMORY_LEFT_FOR_RECORDER 0x800000
//* what vglInitExtended leaves for common dialogs
#define RENDERER_MEMORY_LEFT_FOR_DIALOGS 0x8C6000
#define BATCH_QUAD_MAX 1024
#define STENCIL_ALL_BITS 0xFF
#define VERTICES_PER_QUAD 6
#define DEGREES_TO_RADIANS 0.017453293f
#define CONTRAST_FLOOR 0.06f
#define CONTRAST_GAIN 0.3f
#define VCOUNT_MASK 0xFFFF
#define STENCIL_PAINTED 1
#define STENCIL_PERSON 2
#define LOG_FOR_TOOLS_GLASS_TARGET "renderer glass_target ok=%d video_bytes=%d main_bytes=%d"
#define LOG_FOR_TOOLS_SNAPSHOT_TARGET "renderer snapshot_target ok=%d video_bytes=%d main_bytes=%d render_target_bytes=%u"

struct batch_vertex {
    float x;
    float y;
    float u;
    float v;
    float red;
    float green;
    float blue;
    float alpha;
};

static struct batch_vertex batch_vertices[BATCH_QUAD_MAX * VERTICES_PER_QUAD];
static int batch_quad_count;
static renderer_texture batch_texture;
static renderer_texture white_texture;
static int batch_is_flat;
static enum renderer_overlap batch_overlap;
static renderer_texture snapshot_texture;
static GLuint snapshot_framebuffer;
static GLuint framebuffer_in_use;
static renderer_texture glass_texture;
static GLuint glass_framebuffer;
static GLuint glass_stencil;
static GLuint framebuffer_under_the_glass;
static int glass_has_failed;
static int glass_is_on;
static int is_adding_light;
static unsigned int live_texture_count;
static int vblanks_per_frame = 1;
static int vcount_at_last_frame;

static void paint_the_untouched_pixels(void)
{
    glBlendFunc(GL_ONE, GL_ZERO);
    glStencilFunc(GL_NOTEQUAL, batch_overlap == RENDERER_OVERLAP_PAINTS_ONCE ? STENCIL_PAINTED | STENCIL_PERSON : STENCIL_PAINTED, STENCIL_PAINTED);
    glDrawArrays(GL_TRIANGLES, 0, batch_quad_count * VERTICES_PER_QUAD);
}

//* painting an untouched pixel again changes nothing, because a color blended with itself stays and so does the larger of two equal alphas
static void draw_batch_on_the_glass(void)
{
    if (!is_adding_light) {
        paint_the_untouched_pixels();
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }
    glBlendEquationSeparate(GL_FUNC_ADD, GL_MAX);
    if (batch_overlap == RENDERER_OVERLAP_PAINTS_ONCE) {
        glStencilFunc(GL_NOTEQUAL, STENCIL_PAINTED | STENCIL_PERSON, STENCIL_PERSON);
    } else {
        glStencilFunc(GL_ALWAYS, STENCIL_PAINTED, STENCIL_PAINTED);
    }
    glDrawArrays(GL_TRIANGLES, 0, batch_quad_count * VERTICES_PER_QUAD);
    glBlendEquation(GL_FUNC_ADD);
}

static void flush_batch(void)
{
    if (batch_quad_count == 0) {
        return;
    }
    glBindTexture(GL_TEXTURE_2D, batch_texture);
    glVertexPointer(2, GL_FLOAT, sizeof(struct batch_vertex), &batch_vertices[0].x);
    glTexCoordPointer(2, GL_FLOAT, sizeof(struct batch_vertex), &batch_vertices[0].u);
    glColorPointer(4, GL_FLOAT, sizeof(struct batch_vertex), &batch_vertices[0].red);
    if (glass_is_on) {
        draw_batch_on_the_glass();
    } else {
        glDrawArrays(GL_TRIANGLES, 0, batch_quad_count * VERTICES_PER_QUAD);
    }
    batch_quad_count = 0;
}

static void set_vertex(struct batch_vertex *vertex, float x, float y, float u, float v, struct renderer_color tint)
{
    vertex->x = x;
    vertex->y = y;
    vertex->u = u;
    vertex->v = v;
    vertex->red = tint.red;
    vertex->green = tint.green;
    vertex->blue = tint.blue;
    vertex->alpha = tint.alpha;
}

static void set_up_screen_space_drawing(void)
{
    glViewport(0, 0, RENDERER_WIDTH, RENDERER_HEIGHT);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, RENDERER_WIDTH, RENDERER_HEIGHT, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
}

static GLuint start_new_texture(void)
{
    GLuint texture;

    flush_batch();
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return texture;
}

void renderer_texture_set_sharp(renderer_texture texture)
{
    flush_batch();
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
}

static renderer_texture finish_new_texture(GLuint texture)
{
    if (glGetError() != GL_NO_ERROR || vglGetTexDataPointer(GL_TEXTURE_2D) == NULL) {
        glDeleteTextures(1, &texture);
        return RENDERER_NO_TEXTURE;
    }
    live_texture_count = live_texture_count + 1u;
    return texture;
}

static void clear_bound_target_to_black(void)
{
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
}

static unsigned int snapshot_render_target_bytes(void)
{
    SceGxmRenderTargetParams params;
    unsigned int bytes;

    memset(&params, 0, sizeof(params));
    params.width = RENDERER_WIDTH;
    params.height = RENDERER_HEIGHT;
    params.scenesPerFrame = 1;
    params.multisampleMode = SCE_GXM_MULTISAMPLE_NONE;
    params.driverMemBlock = -1;
    bytes = 0;
    sceGxmGetRenderTargetMemSize(&params, &bytes);
    return bytes;
}

static void create_snapshot_target(void)
{
    struct device_stats before;
    struct device_stats after;
    GLuint texture;

    device_stats_read(&before);
    texture = start_new_texture();
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, RENDERER_WIDTH, RENDERER_HEIGHT, 0, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, NULL);
    snapshot_texture = finish_new_texture(texture);
    if (snapshot_texture != RENDERER_NO_TEXTURE) {
        glGenFramebuffers(1, &snapshot_framebuffer);
        glBindFramebuffer(GL_FRAMEBUFFER, snapshot_framebuffer);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, snapshot_texture, 0);
        clear_bound_target_to_black();
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }
    device_stats_read(&after);
    run_log_write(LOG_FOR_TOOLS_SNAPSHOT_TARGET, snapshot_texture != RENDERER_NO_TEXTURE, (int)(before.video_memory_free - after.video_memory_free), (int)(before.main_memory_free - after.main_memory_free), snapshot_render_target_bytes());
}

static void bind_target(GLuint framebuffer, int width, int height)
{
    flush_batch();
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glViewport(0, 0, width, height);
    framebuffer_in_use = framebuffer;
}

int renderer_init(void)
{
    static const unsigned char white_pixel[4] = { 255, 255, 255, 255 };
    GLboolean resolution_fell_back;

#ifdef DEBUG_BUILD
    resolution_fell_back = vglInitWithCustomThreshold(RENDERER_POOL_SIZE, RENDERER_WIDTH, RENDERER_HEIGHT, RENDERER_MAIN_MEMORY_LEFT_FOR_APP, RENDERER_VIDEO_MEMORY_LEFT_FOR_RECORDER, 0, RENDERER_MEMORY_LEFT_FOR_DIALOGS, SCE_GXM_MULTISAMPLE_NONE);
#else
    resolution_fell_back = vglInitExtended(RENDERER_POOL_SIZE, RENDERER_WIDTH, RENDERER_HEIGHT, RENDERER_MAIN_MEMORY_LEFT_FOR_APP, SCE_GXM_MULTISAMPLE_NONE);
#endif
    set_up_screen_space_drawing();
    white_texture = renderer_texture_create(white_pixel, 1, 1);
    create_snapshot_target();
    return !resolution_fell_back;
}

void renderer_shutdown(void)
{
    renderer_glass_free();
    if (snapshot_framebuffer != 0) {
        glDeleteFramebuffers(1, &snapshot_framebuffer);
        renderer_texture_destroy(snapshot_texture);
    }
    renderer_texture_destroy(white_texture);
}

void renderer_begin_frame(struct renderer_color clear_color)
{
    glClearColor(clear_color.red, clear_color.green, clear_color.blue, clear_color.alpha);
    glClear(GL_COLOR_BUFFER_BIT);
    batch_quad_count = 0;
    batch_texture = RENDERER_NO_TEXTURE;
}

void renderer_end_frame(void)
{
    int passed;

    flush_batch();
    vglSwapBuffers(GL_FALSE);
    if (vblanks_per_frame == 1) {
        return;
    }
    //* the swap only queues the picture and vitaGL waits for the vblank on its own thread, so a cap waits here for what is left of the frame
    for (passed = (sceDisplayGetVcount() - vcount_at_last_frame) & VCOUNT_MASK; passed < vblanks_per_frame; passed++) {
        sceDisplayWaitVblankStart();
    }
    vcount_at_last_frame = sceDisplayGetVcount();
}

void renderer_set_vblanks_per_frame(int vblanks)
{
    vblanks_per_frame = vblanks < 1 ? 1 : vblanks;
}

void renderer_set_vsync(int is_on)
{
    vglWaitVblankStart(is_on ? GL_TRUE : GL_FALSE);
}

renderer_texture renderer_texture_create(const unsigned char *rgba_pixels, int width, int height)
{
    GLuint texture;

    texture = start_new_texture();
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba_pixels);
    return finish_new_texture(texture);
}

renderer_texture renderer_texture_create_compressed(const unsigned char *blocks, unsigned int block_bytes, int width, int height, enum renderer_compressed_format format)
{
    GLuint texture;
    GLenum gl_format;

    gl_format = GL_COMPRESSED_RGBA_S3TC_DXT5_EXT;
    if (format == RENDERER_COMPRESSED_DXT1) {
        gl_format = GL_COMPRESSED_RGB_S3TC_DXT1_EXT;
    }
    texture = start_new_texture();
    glCompressedTexImage2D(GL_TEXTURE_2D, 0, gl_format, width, height, 0, block_bytes, blocks);
    return finish_new_texture(texture);
}

void SwizzleTexData128Bpp(uint8_t *destination, uint8_t *source, uint32_t x, uint32_t y, uint32_t width, uint32_t height, uint32_t stride, uint32_t tile_size);
void SwizzleTexData64Bpp(uint8_t *destination, uint8_t *source, uint32_t x, uint32_t y, uint32_t width, uint32_t height, uint32_t stride, uint32_t tile_size);

static GLenum compressed_gl_format(enum renderer_compressed_format format)
{
    return format == RENDERER_COMPRESSED_DXT1 ? GL_COMPRESSED_RGB_S3TC_DXT1_EXT : GL_COMPRESSED_RGBA_S3TC_DXT5_EXT;
}

static uint32_t power_of_two_at_least(uint32_t value)
{
    uint32_t power;

    power = 1u;
    while (power < value) {
        power = power << 1;
    }
    return power;
}

renderer_texture renderer_texture_create_compressed_empty(int width, int height, enum renderer_compressed_format format, void **blocks_out)
{
    GLuint texture;
    renderer_texture made;

    *blocks_out = NULL;
    texture = start_new_texture();
    glCompressedTexImage2D(GL_TEXTURE_2D, 0, compressed_gl_format(format), width, height, 0, 0, NULL);
    made = finish_new_texture(texture);
    if (made != RENDERER_NO_TEXTURE) {
        *blocks_out = vglGetTexDataPointer(GL_TEXTURE_2D);
    }
    return made;
}

void renderer_texture_fill_compressed(void *destination, const unsigned char *blocks, int width, int height, enum renderer_compressed_format format)
{
    uint32_t block_columns;
    uint32_t block_rows;
    uint32_t tile_blocks;

    block_columns = ((uint32_t)width + 3u) / 4u;
    block_rows = ((uint32_t)height + 3u) / 4u;
    tile_blocks = power_of_two_at_least((uint32_t)width);
    if (power_of_two_at_least((uint32_t)height) < tile_blocks) {
        tile_blocks = power_of_two_at_least((uint32_t)height);
    }
    tile_blocks = (tile_blocks + 3u) / 4u;
    if (format == RENDERER_COMPRESSED_DXT1) {
        SwizzleTexData64Bpp(destination, (uint8_t *)blocks, 0, 0, block_columns, block_rows, block_columns, tile_blocks);
        return;
    }
    SwizzleTexData128Bpp(destination, (uint8_t *)blocks, 0, 0, block_columns, block_rows, block_columns, tile_blocks);
}

void renderer_texture_destroy(renderer_texture texture)
{
    GLuint gl_texture;

    flush_batch();
    gl_texture = texture;
    glDeleteTextures(1, &gl_texture);
    if (live_texture_count > 0u) {
        live_texture_count = live_texture_count - 1u;
    }
}

unsigned int renderer_live_texture_count(void)
{
    return live_texture_count;
}

static void set_flat_drawing(int is_flat)
{
    if (batch_is_flat == is_flat) {
        return;
    }
    flush_batch();
    batch_is_flat = is_flat;
    if (!is_flat) {
        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
        return;
    }
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE);
    glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_RGB, GL_REPLACE);
    glTexEnvi(GL_TEXTURE_ENV, GL_SRC0_RGB, GL_PRIMARY_COLOR);
    glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_RGB, GL_SRC_COLOR);
    glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_ALPHA, GL_MODULATE);
    glTexEnvi(GL_TEXTURE_ENV, GL_SRC0_ALPHA, GL_TEXTURE);
    glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_ALPHA, GL_SRC_ALPHA);
    glTexEnvi(GL_TEXTURE_ENV, GL_SRC1_ALPHA, GL_PRIMARY_COLOR);
    glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND1_ALPHA, GL_SRC_ALPHA);
}

//* the stencil holds 1 where a see-through sprite has painted, and the alpha test keeps a sprite's clear texels out of it
void renderer_set_overlap(enum renderer_overlap overlap)
{
    if (batch_overlap == overlap) {
        return;
    }
    flush_batch();
    if (glass_is_on) {
        batch_overlap = overlap;
        return;
    }
    if (overlap == RENDERER_OVERLAP_BLENDS) {
        glDisable(GL_STENCIL_TEST);
        glDisable(GL_ALPHA_TEST);
        batch_overlap = overlap;
        return;
    }
    if (batch_overlap == RENDERER_OVERLAP_BLENDS) {
        glClearStencil(0);
        glClear(GL_STENCIL_BUFFER_BIT);
        glEnable(GL_STENCIL_TEST);
        glEnable(GL_ALPHA_TEST);
        glAlphaFunc(GL_GREATER, 0.0f);
        glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
    }
    if (overlap == RENDERER_OVERLAP_PAINTS_ONCE) {
        glStencilFunc(GL_NOTEQUAL, 1, STENCIL_ALL_BITS);
    } else {
        glStencilFunc(GL_ALWAYS, 0, STENCIL_ALL_BITS);
    }
    batch_overlap = overlap;
}

static float light_above_full(float channel)
{
    return channel <= 1.0f ? 0.0f : (channel >= 2.0f ? 1.0f : channel - 1.0f);
}

//* a vertex color stops at 1, so the light above it is drawn again on top
static int split_bright_tint(struct renderer_color *tint, struct renderer_color *light)
{
    if (tint->red <= 1.0f && tint->green <= 1.0f && tint->blue <= 1.0f) {
        return 0;
    }
    light->red = light_above_full(tint->red);
    light->green = light_above_full(tint->green);
    light->blue = light_above_full(tint->blue);
    light->alpha = tint->alpha;
    tint->red = tint->red > 1.0f ? 1.0f : tint->red;
    tint->green = tint->green > 1.0f ? 1.0f : tint->green;
    tint->blue = tint->blue > 1.0f ? 1.0f : tint->blue;
    return 1;
}

static void begin_adding_light(void)
{
    flush_batch();
    is_adding_light = 1;
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
}

static void end_adding_light(void)
{
    flush_batch();
    is_adding_light = 0;
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

static void queue_sprite(renderer_texture texture, struct renderer_rect screen_area, struct renderer_rect texture_area, struct renderer_color tint)
{
    struct batch_vertex *quad;
    float left;
    float right;
    float top;
    float bottom;
    float u_left;
    float u_right;
    float v_top;
    float v_bottom;

    if (texture != batch_texture || batch_quad_count == BATCH_QUAD_MAX) {
        flush_batch();
        batch_texture = texture;
    }
    left = screen_area.x;
    right = screen_area.x + screen_area.width;
    top = screen_area.y;
    bottom = screen_area.y + screen_area.height;
    u_left = texture_area.x;
    u_right = texture_area.x + texture_area.width;
    v_top = texture_area.y;
    v_bottom = texture_area.y + texture_area.height;

    quad = &batch_vertices[batch_quad_count * VERTICES_PER_QUAD];
    set_vertex(&quad[0], left, top, u_left, v_top, tint);
    set_vertex(&quad[1], right, top, u_right, v_top, tint);
    set_vertex(&quad[2], left, bottom, u_left, v_bottom, tint);
    set_vertex(&quad[3], right, top, u_right, v_top, tint);
    set_vertex(&quad[4], right, bottom, u_right, v_bottom, tint);
    set_vertex(&quad[5], left, bottom, u_left, v_bottom, tint);
    batch_quad_count = batch_quad_count + 1;
}

void renderer_draw_sprite(renderer_texture texture, struct renderer_rect screen_area, struct renderer_rect texture_area, struct renderer_color tint)
{
    struct renderer_color light;
    int is_bright;

    is_bright = split_bright_tint(&tint, &light);
    set_flat_drawing(0);
    queue_sprite(texture, screen_area, texture_area, tint);
    if (is_bright) {
        begin_adding_light();
        queue_sprite(texture, screen_area, texture_area, light);
        end_adding_light();
    }
}

void renderer_draw_beam(renderer_texture texture, float from_x, float from_y, float to_x, float to_y, float half_width, struct renderer_color tint)
{
    struct batch_vertex *quad;
    float length;
    float side_x;
    float side_y;

    length = sqrtf((to_x - from_x) * (to_x - from_x) + (to_y - from_y) * (to_y - from_y));
    if (length < 1.0f) {
        return;
    }
    set_flat_drawing(0);
    if (texture != batch_texture || batch_quad_count == BATCH_QUAD_MAX) {
        flush_batch();
        batch_texture = texture;
    }
    side_x = -(to_y - from_y) / length * half_width;
    side_y = (to_x - from_x) / length * half_width;
    quad = &batch_vertices[batch_quad_count * VERTICES_PER_QUAD];
    set_vertex(&quad[0], from_x - side_x, from_y - side_y, 0.0f, 0.0f, tint);
    set_vertex(&quad[1], to_x - side_x, to_y - side_y, 1.0f, 0.0f, tint);
    set_vertex(&quad[2], from_x + side_x, from_y + side_y, 0.0f, 1.0f, tint);
    set_vertex(&quad[3], to_x - side_x, to_y - side_y, 1.0f, 0.0f, tint);
    set_vertex(&quad[4], to_x + side_x, to_y + side_y, 1.0f, 1.0f, tint);
    set_vertex(&quad[5], from_x + side_x, from_y + side_y, 0.0f, 1.0f, tint);
    batch_quad_count = batch_quad_count + 1;
}

static void queue_triangles(renderer_texture texture, const struct renderer_vertex *corners, int triangle_count, struct renderer_color tint)
{
    int index;

    for (index = 0; index < triangle_count; index++) {
        const struct renderer_vertex *triangle;
        struct batch_vertex *quad;
        int corner;

        if (texture != batch_texture || batch_quad_count == BATCH_QUAD_MAX) {
            flush_batch();
            batch_texture = texture;
        }
        triangle = &corners[index * 3];
        quad = &batch_vertices[batch_quad_count * VERTICES_PER_QUAD];
        for (corner = 0; corner < VERTICES_PER_QUAD; corner++) {
            const struct renderer_vertex *source;

            source = &triangle[corner < 3 ? corner : 2];
            set_vertex(&quad[corner], source->x, source->y, source->u, source->v, tint);
        }
        batch_quad_count = batch_quad_count + 1;
    }
}

void renderer_draw_triangles(renderer_texture texture, const struct renderer_vertex *corners, int triangle_count, struct renderer_color tint)
{
    struct renderer_color light;
    int is_bright;

    is_bright = split_bright_tint(&tint, &light);
    set_flat_drawing(0);
    queue_triangles(texture, corners, triangle_count, tint);
    if (is_bright) {
        begin_adding_light();
        queue_triangles(texture, corners, triangle_count, light);
        end_adding_light();
    }
}

void renderer_draw_flat_sprite(renderer_texture texture, struct renderer_rect screen_area, struct renderer_rect texture_area, struct renderer_color color)
{
    set_flat_drawing(1);
    queue_sprite(texture, screen_area, texture_area, color);
}

void renderer_draw_filled_rect(struct renderer_rect screen_area, struct renderer_color color)
{
    struct renderer_rect whole_texture;

    whole_texture.x = 0.0f;
    whole_texture.y = 0.0f;
    whole_texture.width = 1.0f;
    whole_texture.height = 1.0f;
    renderer_draw_sprite(white_texture, screen_area, whole_texture, color);
}

void renderer_draw_filled_rects(const struct renderer_rect *screen_areas, int count, struct renderer_color color)
{
    int index;

    for (index = 0; index < count; index++) {
        renderer_draw_filled_rect(screen_areas[index], color);
    }
}

int renderer_snapshot_begin(void)
{
    if (snapshot_framebuffer == 0) {
        return 0;
    }
    bind_target(snapshot_framebuffer, RENDERER_WIDTH, RENDERER_HEIGHT);
    clear_bound_target_to_black();
    return 1;
}

void renderer_snapshot_end(void)
{
    bind_target(0, RENDERER_WIDTH, RENDERER_HEIGHT);
}

void renderer_glass_free(void)
{
    if (glass_framebuffer != 0) {
        glDeleteFramebuffers(1, &glass_framebuffer);
        glDeleteRenderbuffers(1, &glass_stencil);
        renderer_texture_destroy(glass_texture);
        glass_framebuffer = 0;
    }
    glass_has_failed = 0;
}

static void create_glass_target(void)
{
    struct device_stats before;
    struct device_stats after;
    GLuint texture;
    int is_ready;

    device_stats_read(&before);
    texture = start_new_texture();
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, RENDERER_WIDTH, RENDERER_HEIGHT, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glass_texture = finish_new_texture(texture);
    is_ready = glass_texture != RENDERER_NO_TEXTURE;
    if (is_ready) {
        glGenFramebuffers(1, &glass_framebuffer);
        glBindFramebuffer(GL_FRAMEBUFFER, glass_framebuffer);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, glass_texture, 0);
        glGenRenderbuffers(1, &glass_stencil);
        glBindRenderbuffer(GL_RENDERBUFFER, glass_stencil);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, RENDERER_WIDTH, RENDERER_HEIGHT);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, glass_stencil);
        is_ready = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        glBindFramebuffer(GL_FRAMEBUFFER, framebuffer_in_use);
    }
    if (!is_ready) {
        renderer_glass_free();
        glass_has_failed = 1;
    }
    device_stats_read(&after);
    run_log_write(LOG_FOR_TOOLS_GLASS_TARGET, is_ready, (int)(before.video_memory_free - after.video_memory_free), (int)(before.main_memory_free - after.main_memory_free));
}

int renderer_glass_begin(void)
{
    if (glass_is_on) {
        return 1;
    }
    flush_batch();
    if (glass_framebuffer == 0 && !glass_has_failed) {
        create_glass_target();
    }
    if (glass_framebuffer == 0) {
        return 0;
    }
    framebuffer_under_the_glass = framebuffer_in_use;
    bind_target(glass_framebuffer, RENDERER_WIDTH, RENDERER_HEIGHT);
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClearStencil(0);
    glClear(GL_COLOR_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    glEnable(GL_STENCIL_TEST);
    glEnable(GL_ALPHA_TEST);
    glAlphaFunc(GL_GREATER, 0.0f);
    glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
    glass_is_on = 1;
    return 1;
}

void renderer_glass_end(void)
{
    const struct renderer_rect screen = { 0.0f, 0.0f, (float)RENDERER_WIDTH, (float)RENDERER_HEIGHT };
    const struct renderer_rect stored_bottom_row_first = { 0.0f, 1.0f, 1.0f, -1.0f };
    const struct renderer_color as_it_is = { 1.0f, 1.0f, 1.0f, 1.0f };

    if (!glass_is_on) {
        return;
    }
    bind_target(framebuffer_under_the_glass, RENDERER_WIDTH, RENDERER_HEIGHT);
    glass_is_on = 0;
    batch_overlap = RENDERER_OVERLAP_BLENDS;
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_ALPHA_TEST);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    renderer_draw_sprite(glass_texture, screen, stored_bottom_row_first, as_it_is);
}

void renderer_raise_contrast(void)
{
    struct renderer_rect screen;

    screen.x = 0.0f;
    screen.y = 0.0f;
    screen.width = (float)RENDERER_WIDTH;
    screen.height = (float)RENDERER_HEIGHT;
    renderer_raise_contrast_in(screen);
}

void renderer_raise_contrast_in(struct renderer_rect screen)
{
    struct renderer_color shade;

    shade.alpha = 1.0f;
    flush_batch();
    glBlendEquation(GL_FUNC_REVERSE_SUBTRACT);
    glBlendFunc(GL_ONE, GL_ONE);
    shade.red = CONTRAST_FLOOR;
    shade.green = CONTRAST_FLOOR;
    shade.blue = CONTRAST_FLOOR;
    renderer_draw_filled_rect(screen, shade);
    flush_batch();
    glBlendEquation(GL_FUNC_ADD);
    glBlendFunc(GL_DST_COLOR, GL_ONE);
    shade.red = CONTRAST_GAIN;
    shade.green = CONTRAST_GAIN;
    shade.blue = CONTRAST_GAIN;
    renderer_draw_filled_rect(screen, shade);
    flush_batch();
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

void renderer_draw_turned_snapshot(float center_x, float center_y, float half_width, float half_height, float degrees, float alpha)
{
    struct batch_vertex *quad;
    struct renderer_color tint;
    float radians;
    float across_x;
    float across_y;
    float down_x;
    float down_y;

    set_flat_drawing(0);
    if (snapshot_texture != batch_texture || batch_quad_count == BATCH_QUAD_MAX) {
        flush_batch();
        batch_texture = snapshot_texture;
    }
    tint.red = 1.0f;
    tint.green = 1.0f;
    tint.blue = 1.0f;
    tint.alpha = alpha;
    radians = degrees * DEGREES_TO_RADIANS;
    across_x = cosf(radians) * half_width;
    across_y = sinf(radians) * half_width;
    down_x = -sinf(radians) * half_height;
    down_y = cosf(radians) * half_height;
    quad = &batch_vertices[batch_quad_count * VERTICES_PER_QUAD];
    set_vertex(&quad[0], center_x - across_x - down_x, center_y - across_y - down_y, 0.0f, 1.0f, tint);
    set_vertex(&quad[1], center_x + across_x - down_x, center_y + across_y - down_y, 1.0f, 1.0f, tint);
    set_vertex(&quad[2], center_x - across_x + down_x, center_y - across_y + down_y, 0.0f, 0.0f, tint);
    set_vertex(&quad[3], center_x + across_x - down_x, center_y + across_y - down_y, 1.0f, 1.0f, tint);
    set_vertex(&quad[4], center_x + across_x + down_x, center_y + across_y + down_y, 1.0f, 0.0f, tint);
    set_vertex(&quad[5], center_x - across_x + down_x, center_y - across_y + down_y, 0.0f, 0.0f, tint);
    batch_quad_count = batch_quad_count + 1;
}

void renderer_draw_snapshot(struct renderer_rect screen_area, float alpha)
{
    struct renderer_rect whole;

    whole.x = 0.0f;
    whole.y = 0.0f;
    whole.width = 1.0f;
    whole.height = 1.0f;
    renderer_draw_snapshot_part(screen_area, whole, alpha);
}

void renderer_draw_snapshot_part(struct renderer_rect screen_area, struct renderer_rect part, float alpha)
{
    struct renderer_rect texture_stored_bottom_row_first;
    struct renderer_color tint;

    texture_stored_bottom_row_first.x = part.x;
    texture_stored_bottom_row_first.y = 1.0f - part.y;
    texture_stored_bottom_row_first.width = part.width;
    texture_stored_bottom_row_first.height = -part.height;
    tint.red = 1.0f;
    tint.green = 1.0f;
    tint.blue = 1.0f;
    tint.alpha = alpha;
    renderer_draw_sprite(snapshot_texture, screen_area, texture_stored_bottom_row_first, tint);
}
