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
#include "../../src/vita/renderer.c"
#include "fakes/fake_platform.h"
#include "test_support.h"

#define FAKE_RECORD_MAX 64
#define FAKE_TEXTURE_ID_MAX 64
#define FAKE_RENDER_TARGET_BYTES 1234
#define FREE_VIDEO_BYTES_BEFORE 100000000u
#define FREE_MAIN_BYTES_BEFORE 50000000u
#define VIDEO_BYTES_TAKEN 3133440u
#define MAIN_BYTES_TAKEN 4096u
#define HALF 0.5f
#define THREE_MIB (3u * 1024u * 1024u)
#define BYTES_PER_PIXEL_OF_VITAGL_DEPTH_BUFFER 4u
#define BYTES_PER_PIXEL_OF_RGB565 2u
#define BYTES_PER_PIXEL_OF_ANYTHING_ELSE 4u

struct texture_request {
    GLuint texture;
    GLint internal_format;
    GLsizei width;
    GLsizei height;
    GLenum format;
    GLenum type;
    const GLvoid *data;
};

struct draw_record {
    GLuint texture;
    GLuint framebuffer;
    GLenum equation;
    GLenum destination_factor;
    GLsizei viewport_width;
    GLsizei vertex_count;
    int stencil_is_on;
    int alpha_test_is_on;
    GLenum stencil_function;
    GLint stencil_reference;
    struct batch_vertex vertices[VERTICES_PER_QUAD];
};

struct clear_record {
    GLuint framebuffer;
    GLbitfield mask;
    GLclampf red;
    GLclampf green;
    GLclampf blue;
    GLclampf alpha;
};

static struct texture_request texture_requests[FAKE_RECORD_MAX];
static int texture_request_count;
static struct draw_record draws[FAKE_RECORD_MAX];
static int draw_count;
static struct clear_record clears[FAKE_RECORD_MAX];
static int clear_count;
static GLuint deleted_textures[FAKE_RECORD_MAX];
static int deleted_texture_count;
static const GLvoid *pixels_of_texture[FAKE_TEXTURE_ID_MAX];
static GLuint next_texture_id;
static GLuint bound_texture;
static GLuint bound_framebuffer;
static GLenum last_bind_target;
static int framebuffers_generated;
static int framebuffers_deleted;
static GLuint last_deleted_framebuffer;
static GLuint attached_texture;
static GLenum attached_to;
static GLenum attach_target;
static GLuint attached_on_framebuffer;
static int textures_with_no_pixels_fail;
static int vblank_waits;
static int blend_equation_count;
static GLenum blend_equation = GL_FUNC_ADD;
static GLenum destination_blend = GL_ONE_MINUS_SRC_ALPHA;
static GLsizei viewport_width = RENDERER_WIDTH;
static GLsizei viewport_height = RENDERER_HEIGHT;
static int device_stats_reads;
static int stencil_is_on;
static int alpha_test_is_on;
static GLenum stencil_function;
static GLint stencil_reference;
static GLenum stencil_on_pass;
static GLuint stencil_mask = 0xFFu;
static GLenum source_blend = GL_SRC_ALPHA;
static GLenum alpha_equation = GL_FUNC_ADD;
static int renderbuffers_deleted;
static GLuint stencil_attached_on;
static int framebuffers_are_incomplete;

//* one pixel under every quad, drawn by the rules of the GPU
struct one_pixel {
    float color[4];
    unsigned int stencil;
};
static struct one_pixel glass_pixel;
static GLenum alpha_function;
static GLfloat alpha_reference;
static GLint cleared_stencil = -1;
static SceGxmRenderTargetParams seen_target_params;
static const unsigned char some_pixels[4] = { 1, 2, 3, 4 };

void device_stats_read(struct device_stats *stats)
{
    memset(stats, 0, sizeof(*stats));
    stats->video_memory_free = FREE_VIDEO_BYTES_BEFORE - (device_stats_reads == 0 ? 0 : VIDEO_BYTES_TAKEN);
    stats->main_memory_free = FREE_MAIN_BYTES_BEFORE - (device_stats_reads == 0 ? 0 : MAIN_BYTES_TAKEN);
    device_stats_reads = device_stats_reads + 1;
}

int sceGxmGetRenderTargetMemSize(const SceGxmRenderTargetParams *params, unsigned int *driver_memory_size)
{
    seen_target_params = *params;
    *driver_memory_size = FAKE_RENDER_TARGET_BYTES;
    return 0;
}

GLboolean vglInitExtended(int pool_size, int width, int height, int ram_threshold, int msaa)
{
    (void)pool_size;
    (void)width;
    (void)height;
    (void)ram_threshold;
    (void)msaa;
    return GL_FALSE;
}

static int video_memory_left_at_start = -1;
static int main_memory_left_at_start = -1;

GLboolean vglInitWithCustomThreshold(int pool_size, int width, int height, int ram_threshold, int cdram_threshold, int phycont_threshold, int cdlg_threshold, int msaa)
{
    (void)pool_size;
    (void)width;
    (void)height;
    (void)phycont_threshold;
    (void)cdlg_threshold;
    (void)msaa;
    main_memory_left_at_start = ram_threshold;
    video_memory_left_at_start = cdram_threshold;
    return GL_FALSE;
}

struct swizzle_call {
    int bits;
    uint32_t width;
    uint32_t height;
    uint32_t stride;
    uint32_t tile_size;
};

static struct swizzle_call last_swizzle;

void SwizzleTexData128Bpp(uint8_t *destination, uint8_t *source, uint32_t x, uint32_t y, uint32_t width, uint32_t height, uint32_t stride, uint32_t tile_size)
{
    (void)destination;
    (void)source;
    (void)x;
    (void)y;
    last_swizzle.bits = 128;
    last_swizzle.width = width;
    last_swizzle.height = height;
    last_swizzle.stride = stride;
    last_swizzle.tile_size = tile_size;
}

void SwizzleTexData64Bpp(uint8_t *destination, uint8_t *source, uint32_t x, uint32_t y, uint32_t width, uint32_t height, uint32_t stride, uint32_t tile_size)
{
    (void)destination;
    (void)source;
    (void)x;
    (void)y;
    last_swizzle.bits = 64;
    last_swizzle.width = width;
    last_swizzle.height = height;
    last_swizzle.stride = stride;
    last_swizzle.tile_size = tile_size;
}

void vglSwapBuffers(GLboolean has_commondialog)
{
    (void)has_commondialog;
}

void *vglGetTexDataPointer(GLenum target)
{
    (void)target;
    if (textures_with_no_pixels_fail && pixels_of_texture[bound_texture] == NULL) {
        return NULL;
    }
    return (void *)some_pixels;
}

GLenum glGetError(void)
{
    return GL_NO_ERROR;
}

void glViewport(GLint x, GLint y, GLsizei width, GLsizei height)
{
    (void)x;
    (void)y;
    viewport_width = width;
    viewport_height = height;
}

void glBlendEquation(GLenum mode)
{
    blend_equation = mode;
    alpha_equation = mode;
    blend_equation_count = blend_equation_count + 1;
}

void glBlendEquationSeparate(GLenum color_mode, GLenum alpha_mode)
{
    blend_equation = color_mode;
    alpha_equation = alpha_mode;
}

void glGenRenderbuffers(GLsizei count, GLuint *renderbuffers)
{
    (void)count;
    renderbuffers[0] = 700;
}

void glDeleteRenderbuffers(GLsizei count, const GLuint *renderbuffers)
{
    (void)count;
    CHECK_INT(renderbuffers[0], 700);
    renderbuffers_deleted = renderbuffers_deleted + 1;
}

void glBindRenderbuffer(GLenum target, GLuint renderbuffer)
{
    CHECK(target == GL_RENDERBUFFER && renderbuffer == 700);
}

void glRenderbufferStorage(GLenum target, GLenum internal_format, GLsizei width, GLsizei height)
{
    CHECK(target == GL_RENDERBUFFER && internal_format == GL_DEPTH24_STENCIL8);
    CHECK(width == RENDERER_WIDTH && height == RENDERER_HEIGHT);
}

void glFramebufferRenderbuffer(GLenum target, GLenum attachment, GLenum renderbuffer_target, GLuint renderbuffer)
{
    CHECK(target == GL_FRAMEBUFFER && attachment == GL_DEPTH_STENCIL_ATTACHMENT && renderbuffer_target == GL_RENDERBUFFER && renderbuffer == 700);
    stencil_attached_on = bound_framebuffer;
}

GLenum glCheckFramebufferStatus(GLenum target)
{
    CHECK(target == GL_FRAMEBUFFER);
    return framebuffers_are_incomplete ? 0 : GL_FRAMEBUFFER_COMPLETE;
}

static int vcount;

int sceDisplayGetVcount(void)
{
    return vcount & 0xFFFF;
}

int sceDisplayWaitVblankStart(void)
{
    vblank_waits = vblank_waits + 1;
    vcount = vcount + 1;
    return 0;
}

static int vgl_waits_for_vblank = 1;

void vglWaitVblankStart(GLboolean enable)
{
    vgl_waits_for_vblank = enable == GL_TRUE;
}

void glMatrixMode(GLenum mode)
{
    (void)mode;
}

void glLoadIdentity(void)
{
}

void glOrtho(GLdouble left, GLdouble right, GLdouble bottom, GLdouble top, GLdouble near_value, GLdouble far_value)
{
    (void)left;
    (void)right;
    (void)bottom;
    (void)top;
    (void)near_value;
    (void)far_value;
}

static void switch_test(GLenum capability, int is_on)
{
    if (capability == GL_STENCIL_TEST) {
        stencil_is_on = is_on;
    }
    if (capability == GL_ALPHA_TEST) {
        alpha_test_is_on = is_on;
    }
}

void glDisable(GLenum capability)
{
    switch_test(capability, 0);
}

void glEnable(GLenum capability)
{
    switch_test(capability, 1);
}

void glAlphaFunc(GLenum function, GLfloat reference)
{
    alpha_function = function;
    alpha_reference = reference;
}

void glStencilFunc(GLenum function, GLint reference, GLuint mask)
{
    CHECK(mask == 0xFFu || bound_framebuffer == stencil_attached_on);
    stencil_mask = mask;
    stencil_function = function;
    stencil_reference = reference;
}

void glStencilOp(GLenum stencil_fail, GLenum depth_fail, GLenum depth_pass)
{
    CHECK(stencil_fail == GL_KEEP && depth_fail == GL_KEEP);
    stencil_on_pass = depth_pass;
}

void glClearStencil(GLint value)
{
    cleared_stencil = value;
}

void glBlendFunc(GLenum source_factor, GLenum destination_factor)
{
    source_blend = source_factor;
    destination_blend = destination_factor;
}

void glEnableClientState(GLenum array)
{
    (void)array;
}

void glClearColor(GLclampf red, GLclampf green, GLclampf blue, GLclampf alpha)
{
    clears[clear_count].red = red;
    clears[clear_count].green = green;
    clears[clear_count].blue = blue;
    clears[clear_count].alpha = alpha;
}

void glClear(GLbitfield mask)
{
    clears[clear_count].mask = mask;
    clears[clear_count].framebuffer = bound_framebuffer;
    clear_count = clear_count + 1;
    memset(&glass_pixel, 0, sizeof(glass_pixel));
}

void glVertexPointer(GLint size, GLenum type, GLsizei stride, const GLvoid *pointer)
{
    (void)size;
    (void)type;
    (void)stride;
    (void)pointer;
}

void glTexCoordPointer(GLint size, GLenum type, GLsizei stride, const GLvoid *pointer)
{
    (void)size;
    (void)type;
    (void)stride;
    (void)pointer;
}

void glColorPointer(GLint size, GLenum type, GLsizei stride, const GLvoid *pointer)
{
    (void)size;
    (void)type;
    (void)stride;
    (void)pointer;
}

static float share_of(GLenum factor, float alpha)
{
    switch (factor) {
    case GL_ZERO:
        return 0.0f;
    case GL_ONE:
        return 1.0f;
    case GL_SRC_ALPHA:
        return alpha;
    default:
        CHECK(factor == GL_ONE_MINUS_SRC_ALPHA);
        return 1.0f - alpha;
    }
}

static void draw_on_the_glass_pixel(const struct batch_vertex *vertex)
{
    const float source[4] = { vertex->red, vertex->green, vertex->blue, vertex->alpha };
    int channel;

    CHECK(stencil_is_on && alpha_test_is_on && stencil_on_pass == GL_REPLACE && blend_equation == GL_FUNC_ADD);
    if (vertex->alpha <= 0.0f || (stencil_function == GL_NOTEQUAL && ((unsigned int)stencil_reference & stencil_mask) == (glass_pixel.stencil & stencil_mask))) {
        return;
    }
    glass_pixel.stencil = (unsigned int)stencil_reference;
    for (channel = 0; channel < 4; channel++) {
        float mixed;

        mixed = source[channel] * share_of(source_blend, vertex->alpha) + glass_pixel.color[channel] * share_of(destination_blend, vertex->alpha);
        glass_pixel.color[channel] = channel == 3 && alpha_equation == GL_MAX ? fmaxf(source[channel], glass_pixel.color[channel]) : fminf(mixed, 1.0f);
    }
}

void glDrawArrays(GLenum mode, GLint first, GLsizei count)
{
    int vertex;

    if (stencil_attached_on != 0 && bound_framebuffer == stencil_attached_on) {
        for (vertex = 0; vertex < count; vertex += VERTICES_PER_QUAD) {
            draw_on_the_glass_pixel(&batch_vertices[vertex]);
        }
    }
    (void)mode;
    (void)first;
    draws[draw_count].texture = bound_texture;
    draws[draw_count].framebuffer = bound_framebuffer;
    draws[draw_count].equation = blend_equation;
    draws[draw_count].destination_factor = destination_blend;
    draws[draw_count].viewport_width = viewport_width;
    draws[draw_count].vertex_count = count;
    draws[draw_count].stencil_is_on = stencil_is_on;
    draws[draw_count].alpha_test_is_on = alpha_test_is_on;
    draws[draw_count].stencil_function = stencil_function;
    draws[draw_count].stencil_reference = stencil_reference;
    memcpy(draws[draw_count].vertices, batch_vertices, sizeof(draws[draw_count].vertices));
    draw_count = draw_count + 1;
}

void glGenTextures(GLsizei count, GLuint *textures)
{
    (void)count;
    next_texture_id = next_texture_id + 1;
    textures[0] = next_texture_id;
}

void glDeleteTextures(GLsizei count, const GLuint *textures)
{
    (void)count;
    deleted_textures[deleted_texture_count] = textures[0];
    deleted_texture_count = deleted_texture_count + 1;
}

void glBindTexture(GLenum target, GLuint texture)
{
    (void)target;
    bound_texture = texture;
}

static GLint min_filters[64];
static GLint mag_filters[64];

void glTexParameteri(GLenum target, GLenum name, GLint value)
{
    (void)target;
    if (bound_texture < 64u && name == GL_TEXTURE_MIN_FILTER) {
        min_filters[bound_texture] = value;
    }
    if (bound_texture < 64u && name == GL_TEXTURE_MAG_FILTER) {
        mag_filters[bound_texture] = value;
    }
}

void glTexImage2D(GLenum target, GLint level, GLint internal_format, GLsizei width, GLsizei height, GLint border, GLenum format, GLenum type, const GLvoid *data)
{
    (void)target;
    (void)level;
    (void)border;
    texture_requests[texture_request_count].texture = bound_texture;
    texture_requests[texture_request_count].internal_format = internal_format;
    texture_requests[texture_request_count].width = width;
    texture_requests[texture_request_count].height = height;
    texture_requests[texture_request_count].format = format;
    texture_requests[texture_request_count].type = type;
    texture_requests[texture_request_count].data = data;
    texture_request_count = texture_request_count + 1;
    pixels_of_texture[bound_texture] = data;
}

void glCompressedTexImage2D(GLenum target, GLint level, GLenum internal_format, GLsizei width, GLsizei height, GLint border, GLsizei size, const GLvoid *data)
{
    (void)target;
    (void)level;
    (void)internal_format;
    (void)width;
    (void)height;
    (void)border;
    (void)size;
    pixels_of_texture[bound_texture] = data;
}

void glGenFramebuffers(GLsizei count, GLuint *framebuffers)
{
    (void)count;
    framebuffers_generated = framebuffers_generated + 1;
    framebuffers[0] = 500 + (GLuint)framebuffers_generated;
}

void glDeleteFramebuffers(GLsizei count, const GLuint *framebuffers)
{
    (void)count;
    framebuffers_deleted = framebuffers_deleted + 1;
    last_deleted_framebuffer = framebuffers[0];
}

void glBindFramebuffer(GLenum target, GLuint framebuffer)
{
    last_bind_target = target;
    bound_framebuffer = framebuffer;
}

void glFramebufferTexture2D(GLenum target, GLenum attachment, GLenum texture_target, GLuint texture, GLint level)
{
    (void)texture_target;
    (void)level;
    attach_target = target;
    attached_to = attachment;
    attached_texture = texture;
    attached_on_framebuffer = bound_framebuffer;
}

static struct renderer_rect rect_of(float x, float y, float width, float height)
{
    struct renderer_rect rect;

    rect.x = x;
    rect.y = y;
    rect.width = width;
    rect.height = height;
    return rect;
}

static struct renderer_color white_at(float alpha)
{
    struct renderer_color color;

    color.red = 1.0f;
    color.green = 1.0f;
    color.blue = 1.0f;
    color.alpha = alpha;
    return color;
}

static const struct texture_request *request_of_the_target(void)
{
    int index;

    for (index = 0; index < texture_request_count; index++) {
        if (texture_requests[index].data == NULL) {
            return &texture_requests[index];
        }
    }
    return NULL;
}

static void forget_everything(void)
{
    texture_request_count = 0;
    real_renderer_glass_free();
    renderbuffers_deleted = 0;
    draw_count = 0;
    clear_count = 0;
    deleted_texture_count = 0;
    next_texture_id = 0;
    bound_texture = 0;
    bound_framebuffer = 0;
    last_bind_target = 0;
    framebuffers_generated = 0;
    framebuffers_deleted = 0;
    last_deleted_framebuffer = 0;
    attached_texture = 0;
    attached_to = 0;
    attach_target = 0;
    attached_on_framebuffer = 0;
    textures_with_no_pixels_fail = 0;
    device_stats_reads = 0;
    memset(&seen_target_params, 0, sizeof(seen_target_params));
    memset(pixels_of_texture, 0, sizeof(pixels_of_texture));
    snapshot_framebuffer = 0;
    snapshot_texture = RENDERER_NO_TEXTURE;
    vblanks_per_frame = 1;
    vblank_waits = 0;
    vcount = 0;
    vcount_at_last_frame = 0;
    blend_equation_count = 0;
    blend_equation = GL_FUNC_ADD;
    viewport_width = RENDERER_WIDTH;
    viewport_height = RENDERER_HEIGHT;
    batch_quad_count = 0;
    batch_texture = RENDERER_NO_TEXTURE;
    fake_files_reset();
    fake_clock_set_us(0);
    run_log_open("run.log");
}

static void start_renderer(void)
{
    forget_everything();
    real_renderer_init();
}

static void test_the_target_is_one_rgb565_texture_the_size_of_the_screen(void)
{
    const struct texture_request *request;

    start_renderer();
    CHECK_INT(framebuffers_generated, 1);
    request = request_of_the_target();
    CHECK(request != NULL);
    CHECK_INT(request->width, RENDERER_WIDTH);
    CHECK_INT(request->height, RENDERER_HEIGHT);
    CHECK_INT(request->internal_format, GL_RGB);
    CHECK_INT(request->format, GL_RGB);
    CHECK_INT(request->type, GL_UNSIGNED_SHORT_5_6_5);
    CHECK_INT(attach_target, GL_FRAMEBUFFER);
    CHECK_INT(attached_to, GL_COLOR_ATTACHMENT0);
    CHECK_INT(attached_texture, request->texture);
    CHECK_INT(attached_on_framebuffer, 501);
}

static void test_the_target_costs_under_three_mib_of_video_memory(void)
{
    const struct texture_request *request;
    unsigned int pixels;
    unsigned int color_bytes;
    unsigned int depth_bytes;

    start_renderer();
    request = request_of_the_target();
    CHECK(request != NULL);
    pixels = (unsigned int)request->width * (unsigned int)request->height;
    color_bytes = pixels * (request->type == GL_UNSIGNED_SHORT_5_6_5 ? BYTES_PER_PIXEL_OF_RGB565 : BYTES_PER_PIXEL_OF_ANYTHING_ELSE);
    depth_bytes = pixels * BYTES_PER_PIXEL_OF_VITAGL_DEPTH_BUFFER;
    CHECK_INT(color_bytes + depth_bytes, VIDEO_BYTES_TAKEN);
    CHECK(color_bytes + depth_bytes < THREE_MIB);
}

static void test_the_debug_build_leaves_eight_mib_of_video_memory_for_the_recorder(void)
{
    start_renderer();
    CHECK_INT(video_memory_left_at_start, 8 * 1024 * 1024);
    CHECK_INT(main_memory_left_at_start, 16 * 1024 * 1024);
}

static void test_starting_clears_the_target_so_its_first_use_holds_no_old_memory(void)
{
    start_renderer();
    CHECK_INT(clear_count, 1);
    CHECK_INT(clears[0].framebuffer, 501);
    CHECK_INT(clears[0].mask, GL_COLOR_BUFFER_BIT);
    CHECK(clears[0].red == 0.0f && clears[0].green == 0.0f && clears[0].blue == 0.0f && clears[0].alpha == 1.0f);
    CHECK_INT(bound_framebuffer, 0);
}

static void test_the_log_says_what_the_target_took(void)
{
    unsigned int size;

    start_renderer();
    CHECK_HAS_TEXT((const char *)fake_files_contents("run.log", &size), "renderer snapshot_target ok=1 video_bytes=3133440 main_bytes=4096 render_target_bytes=1234");
    CHECK_INT(seen_target_params.width, RENDERER_WIDTH);
    CHECK_INT(seen_target_params.height, RENDERER_HEIGHT);
    CHECK_INT(seen_target_params.scenesPerFrame, 1);
    CHECK_INT(seen_target_params.multisampleMode, SCE_GXM_MULTISAMPLE_NONE);
    CHECK_INT(seen_target_params.driverMemBlock, -1);
}

static void test_a_snapshot_goes_to_the_target_and_drawing_then_returns_to_the_screen(void)
{
    start_renderer();
    real_renderer_begin_frame(white_at(1.0f));
    real_renderer_draw_filled_rect(rect_of(1.0f, 2.0f, 3.0f, 4.0f), white_at(1.0f));
    CHECK_INT(draw_count, 0);
    CHECK(real_renderer_snapshot_begin());
    CHECK_INT(draw_count, 1);
    CHECK_INT(draws[0].framebuffer, 0);
    CHECK_INT(bound_framebuffer, 501);
    CHECK_INT(last_bind_target, GL_FRAMEBUFFER);
    real_renderer_draw_filled_rect(rect_of(5.0f, 6.0f, 7.0f, 8.0f), white_at(1.0f));
    CHECK_INT(draw_count, 1);
    real_renderer_snapshot_end();
    CHECK_INT(draw_count, 2);
    CHECK_INT(draws[1].framebuffer, 501);
    CHECK(draws[1].vertices[0].x == 5.0f);
    CHECK_INT(bound_framebuffer, 0);
    CHECK_INT(last_bind_target, GL_FRAMEBUFFER);
}

static void test_each_target_gets_a_viewport_of_its_own_size(void)
{
    start_renderer();
    viewport_width = 1;
    viewport_height = 1;
    CHECK(real_renderer_snapshot_begin());
    CHECK_INT(viewport_width, RENDERER_WIDTH);
    CHECK_INT(viewport_height, RENDERER_HEIGHT);
    viewport_width = 1;
    viewport_height = 1;
    real_renderer_snapshot_end();
    CHECK_INT(viewport_width, RENDERER_WIDTH);
    CHECK_INT(viewport_height, RENDERER_HEIGHT);
}

static void test_a_turned_snapshot_keeps_its_alpha_and_turns_about_its_middle(void)
{
    const struct draw_record *draw;

    start_renderer();
    real_renderer_begin_frame(white_at(1.0f));
    real_renderer_draw_turned_snapshot(100.0f, 200.0f, 30.0f, 10.0f, 0.0f, 0.25f);
    real_renderer_end_frame();
    CHECK_INT(draw_count, 1);
    draw = &draws[0];
    CHECK_INT(draw->texture, request_of_the_target()->texture);
    CHECK(draw->vertices[0].x == 70.0f && draw->vertices[0].y == 190.0f);
    CHECK(draw->vertices[4].x == 130.0f && draw->vertices[4].y == 210.0f);
    CHECK(draw->vertices[0].alpha == 0.25f && draw->vertices[4].alpha == 0.25f);
}

static void test_every_snapshot_starts_from_black(void)
{
    start_renderer();
    clear_count = 0;
    glClearColor(1.0f, 1.0f, 1.0f, 1.0f);
    CHECK(real_renderer_snapshot_begin());
    CHECK_INT(clear_count, 1);
    CHECK_INT(clears[0].framebuffer, 501);
    CHECK(clears[0].red == 0.0f && clears[0].green == 0.0f && clears[0].blue == 0.0f && clears[0].alpha == 1.0f);
    real_renderer_snapshot_end();
}

static void test_taking_snapshots_never_makes_another_texture_or_target(void)
{
    int textures_made;
    int round;

    start_renderer();
    textures_made = (int)next_texture_id;
    for (round = 0; round < 5; round++) {
        CHECK(real_renderer_snapshot_begin());
        real_renderer_snapshot_end();
    }
    CHECK_INT(next_texture_id, textures_made);
    CHECK_INT(texture_request_count, 2);
    CHECK_INT(framebuffers_generated, 1);
}

static void test_the_snapshot_is_drawn_from_its_texture_with_the_rows_turned_over(void)
{
    const struct draw_record *draw;

    start_renderer();
    real_renderer_begin_frame(white_at(1.0f));
    real_renderer_draw_snapshot(rect_of(-10.0f, -20.0f, 1000.0f, 600.0f), 0.25f);
    real_renderer_end_frame();
    CHECK_INT(draw_count, 1);
    draw = &draws[0];
    CHECK_INT(draw->framebuffer, 0);
    CHECK_INT(draw->texture, request_of_the_target()->texture);
    CHECK(draw->vertices[0].x == -10.0f && draw->vertices[0].y == -20.0f);
    CHECK(draw->vertices[0].u == 0.0f && draw->vertices[0].v == 1.0f);
    CHECK(draw->vertices[4].x == 990.0f && draw->vertices[4].y == 580.0f);
    CHECK(draw->vertices[4].u == 1.0f && draw->vertices[4].v == 0.0f);
    CHECK(draw->vertices[0].red == 1.0f && draw->vertices[0].green == 1.0f && draw->vertices[0].blue == 1.0f);
    CHECK(draw->vertices[0].alpha == 0.25f);
}

static void test_a_part_of_the_snapshot_is_cut_from_its_top_left(void)
{
    const struct draw_record *draw;

    start_renderer();
    real_renderer_begin_frame(white_at(1.0f));
    real_renderer_draw_snapshot_part(rect_of(480.0f, 0.0f, 480.0f, 544.0f), rect_of(0.25f, 0.125f, 0.5f, 0.75f), 1.0f);
    real_renderer_end_frame();
    CHECK_INT(draw_count, 1);
    draw = &draws[0];
    CHECK(draw->vertices[0].u == 0.25f && draw->vertices[0].v == 0.875f);
    CHECK(draw->vertices[4].u == 0.75f && draw->vertices[4].v == 0.125f);
}

static void test_with_no_texture_there_is_no_target_and_a_snapshot_is_refused(void)
{
    unsigned int size;

    forget_everything();
    textures_with_no_pixels_fail = 1;
    real_renderer_init();
    CHECK_INT(framebuffers_generated, 0);
    CHECK(!real_renderer_snapshot_begin());
    CHECK_INT(bound_framebuffer, 0);
    CHECK_INT(clear_count, 0);
    CHECK_HAS_TEXT((const char *)fake_files_contents("run.log", &size), "renderer snapshot_target ok=0");
}

static void draw_a_square_that(enum renderer_overlap overlap)
{
    real_renderer_set_overlap(overlap);
    real_renderer_draw_filled_rect(rect_of(0.0f, 0.0f, 10.0f, 10.0f), white_at(HALF));
}

static void test_sprites_that_paint_once_mark_the_stencil_and_a_cover_wipes_the_mark(void)
{
    int frame;

    start_renderer();
    for (frame = 0; frame < 2; frame++) {
        draw_count = 0;
        clear_count = 0;
        real_renderer_begin_frame(white_at(1.0f));
        draw_a_square_that(RENDERER_OVERLAP_BLENDS);
        draw_a_square_that(RENDERER_OVERLAP_PAINTS_ONCE);
        draw_a_square_that(RENDERER_OVERLAP_PAINTS_ONCE);
        draw_a_square_that(RENDERER_OVERLAP_IS_COVERED);
        draw_a_square_that(RENDERER_OVERLAP_PAINTS_ONCE);
        draw_a_square_that(RENDERER_OVERLAP_BLENDS);
        real_renderer_end_frame();
        CHECK_INT(draw_count, 5);
        CHECK(!draws[0].stencil_is_on && !draws[0].alpha_test_is_on);
        CHECK_INT(draws[1].vertex_count, 2 * VERTICES_PER_QUAD);
        CHECK(draws[1].stencil_is_on && draws[1].alpha_test_is_on);
        CHECK(draws[1].stencil_function == GL_NOTEQUAL && draws[1].stencil_reference == 1);
        CHECK(draws[2].stencil_is_on && draws[2].stencil_function == GL_ALWAYS && draws[2].stencil_reference == 0);
        CHECK(draws[3].stencil_function == GL_NOTEQUAL && draws[3].stencil_reference == 1);
        CHECK(!draws[4].stencil_is_on && !draws[4].alpha_test_is_on);
        CHECK(stencil_on_pass == GL_REPLACE);
        CHECK(alpha_function == GL_GREATER && alpha_reference == 0.0f);
        CHECK_INT(clear_count, 2);
        CHECK_INT(clears[1].mask, GL_STENCIL_BUFFER_BIT);
        CHECK_INT(cleared_stencil, 0);
    }
}

struct glass_shape {
    float color;
    float alpha;
    enum renderer_overlap overlap;
};

static void draw_shapes(const struct glass_shape *shapes, int count)
{
    int index;

    for (index = 0; index < count; index++) {
        real_renderer_set_overlap(shapes[index].overlap);
        real_renderer_draw_filled_rect(rect_of(0.0f, 0.0f, 10.0f, 10.0f), (struct renderer_color){ shapes[index].color, 0.0f, 0.0f, shapes[index].alpha });
    }
}

static void check_glass(const struct glass_shape *shapes, int count, float color, float alpha)
{
    draw_count = 0;
    real_renderer_begin_frame(white_at(1.0f));
    CHECK(real_renderer_glass_begin());
    CHECK_INT(bound_framebuffer, stencil_attached_on);
    draw_shapes(shapes, count);
    real_renderer_glass_end();
    CHECK_INT(bound_framebuffer, 0);
    CHECK(!stencil_is_on && !alpha_test_is_on);
    real_renderer_end_frame();
    CHECK(fabsf(glass_pixel.color[0] - color) < 0.0001f);
    CHECK(fabsf(glass_pixel.color[3] - alpha) < 0.0001f);
    CHECK_INT(draws[draw_count - 1].framebuffer, 0);
    CHECK_INT(draws[draw_count - 1].texture, glass_texture);
    CHECK(draws[draw_count - 1].vertices[0].v == 1.0f && draws[draw_count - 1].vertices[4].v == 0.0f);
    CHECK(draws[draw_count - 1].destination_factor == GL_ONE_MINUS_SRC_ALPHA && draws[draw_count - 1].equation == GL_FUNC_ADD);
}

static void test_the_glass_blends_as_the_ds_3d_layer_does(void)
{
    static const struct glass_shape water_in_the_dark[] = { { 0.8f, 0.5f, RENDERER_OVERLAP_BLENDS }, { 0.0f, 0.6f, RENDERER_OVERLAP_BLENDS } };
    static const struct glass_shape two_sheets[] = { { 0.0f, 0.6f, RENDERER_OVERLAP_BLENDS }, { 0.0f, 0.4f, RENDERER_OVERLAP_BLENDS } };
    static const struct glass_shape people[] = { { 0.8f, 0.5f, RENDERER_OVERLAP_PAINTS_ONCE }, { 0.4f, 0.5f, RENDERER_OVERLAP_PAINTS_ONCE }, { 0.0f, 0.25f, RENDERER_OVERLAP_BLENDS } };
    static const struct glass_shape apart[] = { { 0.8f, 0.5f, RENDERER_OVERLAP_PAINTS_ONCE }, { 0.2f, 1.0f, RENDERER_OVERLAP_IS_COVERED }, { 0.4f, 0.5f, RENDERER_OVERLAP_PAINTS_ONCE } };
    static const struct glass_shape person_on_water[] = { { 0.8f, 0.5f, RENDERER_OVERLAP_BLENDS }, { 0.4f, 0.5f, RENDERER_OVERLAP_PAINTS_ONCE } };

    start_renderer();
    check_glass(water_in_the_dark, 1, 0.8f, 0.5f);
    check_glass(water_in_the_dark, 2, 0.8f * 0.4f, 0.6f);
    check_glass(two_sheets, 2, 0.0f, 0.6f);
    check_glass(people, 3, 0.8f * 0.75f, 0.5f);
    check_glass(apart, 3, 0.3f, 1.0f);
    check_glass(person_on_water, 2, 0.6f, 0.5f);
    CHECK_INT(framebuffers_generated, 2);
}

static void test_an_ordinary_frame_draws_as_before_after_the_glass(void)
{
    start_renderer();
    CHECK(real_renderer_glass_begin());
    CHECK(real_renderer_glass_begin());
    real_renderer_glass_end();
    real_renderer_glass_end();
    draw_count = 0;
    real_renderer_begin_frame(white_at(1.0f));
    draw_a_square_that(RENDERER_OVERLAP_BLENDS);
    real_renderer_end_frame();
    CHECK_INT(draw_count, 1);
    CHECK(!draws[0].stencil_is_on && draws[0].framebuffer == 0);
    CHECK_INT(framebuffers_generated, 2);
    real_renderer_glass_free();
    CHECK_INT(renderbuffers_deleted, 1);
    CHECK_INT(framebuffers_deleted, 1);
}

static void test_a_glass_that_cannot_be_made_is_refused_once_and_the_frame_goes_on(void)
{
    start_renderer();
    framebuffers_are_incomplete = 1;
    CHECK(!real_renderer_glass_begin());
    CHECK(!real_renderer_glass_begin());
    CHECK_INT(framebuffers_generated, 2);
    CHECK_INT(framebuffers_deleted, 1);
    CHECK_INT(bound_framebuffer, 0);
    draw_count = 0;
    real_renderer_begin_frame(white_at(1.0f));
    draw_a_square_that(RENDERER_OVERLAP_BLENDS);
    real_renderer_glass_end();
    real_renderer_end_frame();
    CHECK_INT(draw_count, 1);
    CHECK_INT(draws[0].framebuffer, 0);
    framebuffers_are_incomplete = 0;
}

static void test_shutting_down_deletes_the_target_and_its_texture(void)
{
    GLuint target_texture;

    start_renderer();
    target_texture = request_of_the_target()->texture;
    real_renderer_shutdown();
    CHECK_INT(framebuffers_deleted, 1);
    CHECK_INT(last_deleted_framebuffer, 501);
    CHECK_INT(deleted_texture_count, 2);
    CHECK_INT(deleted_textures[0], target_texture);
}

static void test_shutting_down_with_no_target_deletes_only_the_white_texture(void)
{
    forget_everything();
    textures_with_no_pixels_fail = 1;
    real_renderer_init();
    deleted_texture_count = 0;
    real_renderer_shutdown();
    CHECK_INT(framebuffers_deleted, 0);
    CHECK_INT(deleted_texture_count, 1);
}

static void test_a_30_fps_cap_waits_out_two_vblanks_each_frame_because_the_swap_waits_for_none(void)
{
    start_renderer();
    real_renderer_end_frame();
    CHECK_INT(vblank_waits, 0);
    real_renderer_set_vblanks_per_frame(2);
    real_renderer_end_frame();
    CHECK_INT(vblank_waits, 2);
    real_renderer_end_frame();
    CHECK_INT(vblank_waits, 4);
    real_renderer_set_vblanks_per_frame(1);
    real_renderer_end_frame();
    CHECK_INT(vblank_waits, 4);
}

static int waits_after_drawing_for(int vblanks)
{
    int waits_before;

    waits_before = vblank_waits;
    vcount = vcount + vblanks;
    real_renderer_end_frame();
    return vblank_waits - waits_before;
}

static void test_a_capped_frame_that_draws_past_a_vblank_waits_only_for_the_rest(void)
{
    start_renderer();
    real_renderer_set_vblanks_per_frame(2);
    CHECK_INT(waits_after_drawing_for(0), 2);
    CHECK_INT(waits_after_drawing_for(1), 1);
    CHECK_INT(waits_after_drawing_for(1), 1);
    CHECK_INT(waits_after_drawing_for(2), 0);
    CHECK_INT(waits_after_drawing_for(5), 0);
    CHECK_INT(waits_after_drawing_for(0), 2);
}

static void test_the_cap_holds_when_the_vblank_count_wraps(void)
{
    start_renderer();
    real_renderer_set_vblanks_per_frame(2);
    vcount = 0xFFFF;
    real_renderer_end_frame();
    CHECK_INT(waits_after_drawing_for(1), 1);
    CHECK_INT(vcount, 0x10001);
    CHECK_INT(waits_after_drawing_for(0), 2);
}

static void test_vsync_off_stops_vitagl_waiting_for_the_vblank(void)
{
    start_renderer();
    real_renderer_set_vsync(0);
    CHECK_INT(vgl_waits_for_vblank, 0);
    real_renderer_set_vsync(1);
    CHECK_INT(vgl_waits_for_vblank, 1);
}

static void test_a_sharp_texture_samples_its_nearest_texel(void)
{
    static const unsigned char pixels[16] = { 0 };
    renderer_texture smooth;
    renderer_texture sharp;

    start_renderer();
    smooth = real_renderer_texture_create(pixels, 2, 2);
    sharp = real_renderer_texture_create(pixels, 2, 2);
    real_renderer_texture_set_sharp(sharp);
    CHECK(smooth < 64u && sharp < 64u);
    CHECK_INT(min_filters[smooth], GL_LINEAR);
    CHECK_INT(mag_filters[smooth], GL_LINEAR);
    CHECK_INT(min_filters[sharp], GL_NEAREST);
    CHECK_INT(mag_filters[sharp], GL_NEAREST);
}

static void test_high_contrast_lowers_the_floor_then_scales_and_puts_blending_back(void)
{
    start_renderer();
    real_renderer_begin_frame(white_at(1.0f));
    real_renderer_raise_contrast();
    CHECK_INT(draw_count, 2);
    CHECK_INT(draws[0].equation, GL_FUNC_REVERSE_SUBTRACT);
    CHECK_INT(draws[1].equation, GL_FUNC_ADD);
    CHECK(draws[0].vertices[4].x == (float)RENDERER_WIDTH && draws[0].vertices[4].y == (float)RENDERER_HEIGHT);
    CHECK_INT(blend_equation, GL_FUNC_ADD);
}

static struct renderer_color tint_of(float red, float green, float blue, float alpha)
{
    struct renderer_color color;

    color.red = red;
    color.green = green;
    color.blue = blue;
    color.alpha = alpha;
    return color;
}

static void check_the_vertex(const struct draw_record *draw, struct renderer_color color)
{
    const struct batch_vertex *vertex = &draw->vertices[0];

    CHECK(vertex->red == color.red);
    CHECK(vertex->green == color.green);
    CHECK(vertex->blue == color.blue);
    CHECK(vertex->alpha == color.alpha);
}

static void draw_one(int is_triangles, renderer_texture texture, struct renderer_color tint)
{
    static const struct renderer_vertex corners[3] = { { 0.0f, 0.0f, 0.0f, 0.0f }, { 8.0f, 0.0f, 1.0f, 0.0f }, { 0.0f, 8.0f, 0.0f, 1.0f } };

    start_renderer();
    real_renderer_begin_frame(white_at(1.0f));
    if (is_triangles) {
        real_renderer_draw_triangles(texture, corners, 1, tint);
    } else {
        real_renderer_draw_sprite(texture, rect_of(0.0f, 0.0f, 8.0f, 8.0f), rect_of(0.0f, 0.0f, 1.0f, 1.0f), tint);
    }
    flush_batch();
}

static void check_the_light_above_full(int is_triangles)
{
    draw_one(is_triangles, 9, tint_of(1.5f, 0.5f, 1.25f, 0.5f));
    CHECK_INT(draw_count, 2);
    CHECK_INT(draws[0].destination_factor, GL_ONE_MINUS_SRC_ALPHA);
    check_the_vertex(&draws[0], tint_of(1.0f, 0.5f, 1.0f, 0.5f));
    CHECK_INT(draws[1].destination_factor, GL_ONE);
    CHECK_INT(draws[1].texture, 9);
    CHECK_INT(draws[1].vertex_count, draws[0].vertex_count);
    check_the_vertex(&draws[1], tint_of(0.5f, 0.0f, 0.25f, 0.5f));
    CHECK_INT(destination_blend, GL_ONE_MINUS_SRC_ALPHA);
    draw_one(is_triangles, 9, tint_of(3.0f, 1.0f, 1.0f, 1.0f));
    check_the_vertex(&draws[1], tint_of(1.0f, 0.0f, 0.0f, 1.0f));
    draw_one(is_triangles, 9, tint_of(1.0f, 1.0f, 1.0f, 1.0f));
    CHECK_INT(draw_count, 1);
}

static void test_a_tint_above_full_adds_its_light_on_top(void)
{
    check_the_light_above_full(0);
    check_the_light_above_full(1);
}

static void test_an_empty_compressed_texture_is_filled_with_the_swizzle_vitagl_uses(void)
{
    unsigned char blocks[16];
    void *destination;
    renderer_texture texture;

    texture = real_renderer_texture_create_compressed_empty(2048, 1772, RENDERER_COMPRESSED_DXT5, &destination);
    CHECK(texture != RENDERER_NO_TEXTURE);
    CHECK(destination != NULL);
    real_renderer_texture_fill_compressed(destination, blocks, 2048, 1772, RENDERER_COMPRESSED_DXT5);
    CHECK_INT(last_swizzle.bits, 128);
    CHECK_INT((int)last_swizzle.width, 512);
    CHECK_INT((int)last_swizzle.height, 443);
    CHECK_INT((int)last_swizzle.stride, 512);
    CHECK_INT((int)last_swizzle.tile_size, 512);
    real_renderer_texture_fill_compressed(destination, blocks, 1024, 300, RENDERER_COMPRESSED_DXT1);
    CHECK_INT(last_swizzle.bits, 64);
    CHECK_INT((int)last_swizzle.width, 256);
    CHECK_INT((int)last_swizzle.height, 75);
    CHECK_INT((int)last_swizzle.stride, 256);
    CHECK_INT((int)last_swizzle.tile_size, 128);
    real_renderer_texture_destroy(texture);
}

int main(void)
{
    test_an_empty_compressed_texture_is_filled_with_the_swizzle_vitagl_uses();
    test_a_30_fps_cap_waits_out_two_vblanks_each_frame_because_the_swap_waits_for_none();
    test_a_capped_frame_that_draws_past_a_vblank_waits_only_for_the_rest();
    test_the_cap_holds_when_the_vblank_count_wraps();
    test_vsync_off_stops_vitagl_waiting_for_the_vblank();
    test_a_sharp_texture_samples_its_nearest_texel();
    test_high_contrast_lowers_the_floor_then_scales_and_puts_blending_back();
    test_a_tint_above_full_adds_its_light_on_top();
    test_the_target_is_one_rgb565_texture_the_size_of_the_screen();
    test_the_target_costs_under_three_mib_of_video_memory();
    test_the_debug_build_leaves_eight_mib_of_video_memory_for_the_recorder();
    test_starting_clears_the_target_so_its_first_use_holds_no_old_memory();
    test_the_log_says_what_the_target_took();
    test_a_snapshot_goes_to_the_target_and_drawing_then_returns_to_the_screen();
    test_every_snapshot_starts_from_black();
    test_each_target_gets_a_viewport_of_its_own_size();
    test_a_turned_snapshot_keeps_its_alpha_and_turns_about_its_middle();
    test_taking_snapshots_never_makes_another_texture_or_target();
    test_the_snapshot_is_drawn_from_its_texture_with_the_rows_turned_over();
    test_a_part_of_the_snapshot_is_cut_from_its_top_left();
    test_with_no_texture_there_is_no_target_and_a_snapshot_is_refused();
    test_sprites_that_paint_once_mark_the_stencil_and_a_cover_wipes_the_mark();
    test_the_glass_blends_as_the_ds_3d_layer_does();
    test_an_ordinary_frame_draws_as_before_after_the_glass();
    test_a_glass_that_cannot_be_made_is_refused_once_and_the_frame_goes_on();
    test_shutting_down_deletes_the_target_and_its_texture();
    test_shutting_down_with_no_target_deletes_only_the_white_texture();
    fake_files_reset();
    return test_finish("unit/vita_renderer");
}

void glTexEnvi(GLenum target, GLenum name, GLint value)
{
    (void)target;
    (void)name;
    (void)value;
}
