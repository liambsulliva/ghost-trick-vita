#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fakes/fake_platform.h"
#include "fakes/fake_reader.h"
#include "fakes/fake_renderer.h"
#include "fakes/fake_texture_files.h"
#include "scene_stage.h"
#include "scene_view.h"
#include "script_tables.h"
#include "script_view.h"
#include "texture_cache.h"
#include "test_support.h"

#define CHANNELS 4
#define PAGE_MOST 16
#define GTEX_HEADER_SIZE 20
#define PATH_MOST 1024
#define FAKE_SIDE 8
#define SCREEN_PIXELS (RENDERER_WIDTH * RENDERER_HEIGHT)
#define CELL_WIDTH 100
#define CELL_HEIGHT 70
#define TILE_SIDE 32
#define PAGE_WIDTH 1024
#define PAGE_HEIGHT 256
#define IN_THE_ROOM 248
#define ON_THE_SCREEN 42
//* more than the coarsest grid can move a corner, and far less than one pixel
#define SAMPLE_SLACK 0.07f

struct page {
    int width;
    int height;
    unsigned char *pixels;
    renderer_texture texture;
};

struct movie_set {
    struct script_tables tables;
    struct page pages[PAGE_MOST];
    int page_count;
    const char *name;
};

struct tally {
    long inked;
    long see_through;
    long moved_a_texel;
    long lines;
};

static struct movie_set whole;
static struct movie_set tiled;
static const struct movie_set *drawn;
static double grid;
static float screen[SCREEN_PIXELS][3];
static float wanted[SCREEN_PIXELS][3];
static float nudged[SCREEN_PIXELS][3];
static unsigned char inks[SCREEN_PIXELS];
static unsigned char wanted_inks[SCREEN_PIXELS];
static const float backdrop[3] = { 0.4f, 0.2f, 0.7f };

static double on_the_grid(float value)
{
    return grid > 0.0 ? floor((double)value * grid + 0.5) / grid : (double)value;
}

static double side_of(const double *from, const double *to, double x, double y)
{
    return (to[0] - from[0]) * (y - from[1]) - (to[1] - from[1]) * (x - from[0]);
}

static int is_inside(double side, const double *from, const double *to)
{
    if (side != 0.0) {
        return side > 0.0;
    }
    return to[1] < from[1] || (to[1] == from[1] && to[0] > from[0]);
}

static void draw_pixel(const struct page *page, int place, float u, float v, float alpha)
{
    const unsigned char *texel;
    float ink;
    int x;
    int y;
    int channel;

    x = (int)floorf(u * (float)page->width);
    y = (int)floorf(v * (float)page->height);
    x = x < 0 ? 0 : (x >= page->width ? page->width - 1 : x);
    y = y < 0 ? 0 : (y >= page->height ? page->height - 1 : y);
    texel = &page->pixels[(y * page->width + x) * CHANNELS];
    if (texel[3] == 0) {
        return;
    }
    ink = (float)texel[3] / 255.0f * alpha;
    for (channel = 0; channel < 3; channel++) {
        screen[place][channel] = (float)texel[channel] / 255.0f * ink + screen[place][channel] * (1.0f - ink);
    }
    inks[place] = texel[3];
}

//* one triangle by the fill rule a GPU follows, so a pixel on a shared edge belongs to one side only
static void fill(const struct page *page, const struct renderer_vertex *corners, float alpha)
{
    const struct renderer_vertex *order[3];
    double at[3][2];
    double area;
    int first[2];
    int last[2];
    int axis;
    int index;
    int x;
    int y;

    for (index = 0; index < 3; index++) {
        order[index] = &corners[index];
        at[index][0] = on_the_grid(corners[index].x);
        at[index][1] = on_the_grid(corners[index].y);
    }
    area = side_of(at[0], at[1], at[2][0], at[2][1]);
    if (area == 0.0) {
        return;
    }
    if (area < 0.0) {
        order[1] = &corners[2];
        order[2] = &corners[1];
        for (axis = 0; axis < 2; axis++) {
            double kept = at[1][axis];

            at[1][axis] = at[2][axis];
            at[2][axis] = kept;
        }
        area = -area;
    }
    for (axis = 0; axis < 2; axis++) {
        int most = axis == 0 ? RENDERER_WIDTH : RENDERER_HEIGHT;

        first[axis] = (int)floor(fmin(at[0][axis], fmin(at[1][axis], at[2][axis])));
        last[axis] = (int)ceil(fmax(at[0][axis], fmax(at[1][axis], at[2][axis])));
        first[axis] = first[axis] < 0 ? 0 : first[axis];
        last[axis] = last[axis] > most ? most : last[axis];
    }
    for (y = first[1]; y < last[1]; y++) {
        for (x = first[0]; x < last[0]; x++) {
            double sides[3];
            float shares[3];

            sides[0] = side_of(at[1], at[2], x + 0.5, y + 0.5);
            sides[1] = side_of(at[2], at[0], x + 0.5, y + 0.5);
            sides[2] = side_of(at[0], at[1], x + 0.5, y + 0.5);
            if (!is_inside(sides[0], at[1], at[2]) || !is_inside(sides[1], at[2], at[0]) || !is_inside(sides[2], at[0], at[1])) {
                continue;
            }
            for (index = 0; index < 3; index++) {
                shares[index] = (float)(sides[index] / area);
            }
            draw_pixel(page, y * RENDERER_WIDTH + x, shares[0] * order[0]->u + shares[1] * order[1]->u + shares[2] * order[2]->u, shares[0] * order[0]->v + shares[1] * order[1]->v + shares[2] * order[2]->v, alpha);
        }
    }
}

static void on_triangles(renderer_texture texture, const struct renderer_vertex *corners, int triangle_count, struct renderer_color tint)
{
    int page;
    int index;

    for (page = 0; page < drawn->page_count; page++) {
        if (drawn->pages[page].texture == texture) {
            for (index = 0; index < triangle_count; index++) {
                fill(&drawn->pages[page], &corners[index * 3], tint.alpha);
            }
            return;
        }
    }
    CHECK(!"a triangle uses a page of the movie");
}

static void start_the_art(void)
{
    struct movie_set *sets[] = { &whole, &tiled };
    char path[PATH_MOST];
    int set;
    int page;

    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    texture_cache_init("assets/textures", TEXTURE_CACHE_DEFAULT_BUDGET_BYTES);
    for (set = 0; set < 2; set++) {
        for (page = 0; page < sets[set]->page_count; page++) {
            snprintf(path, sizeof(path), "assets/textures/fx_%s_%02d.gtex", sets[set]->name, page);
            fake_files_add_rgba_texture(path, FAKE_SIDE, FAKE_SIDE);
            snprintf(path, sizeof(path), "fx_%s_%02d", sets[set]->name, page);
            texture_cache_load_now(path);
            sets[set]->pages[page].texture = texture_cache_use_or_start_loading(path)->texture;
        }
    }
    scene_stage_reset();
    scene_view_start();
    fake_renderer_watch_triangles(on_triangles);
}

struct placing {
    int id;
    float x;
    float y;
    float degrees;
    float scale;
    int is_mirrored;
    int is_faded;
};

static void draw(const struct movie_set *set, const struct placing *placing, int frame)
{
    const struct script_effect_row *row;
    int place;

    drawn = set;
    for (place = 0; place < SCREEN_PIXELS; place++) {
        memcpy(screen[place], backdrop, sizeof(backdrop));
    }
    memset(inks, 0, sizeof(inks));
    script_view_start(&set->tables);
    row = script_tables_find_effect(&set->tables, placing->id);
    script_view_effect_spawned(row, "fx", placing->x, placing->y);
    script_view_effect_turned("fx", placing->degrees, placing->is_mirrored);
    script_view_effect_scaled("fx", placing->scale, placing->scale);
    script_view_effect_seeked("fx", (int)((float)frame * script_tables_find_fx_movie(&set->tables, set->name)->ticks_per_frame));
    if (placing->is_faded) {
        script_view_effect_fade_out_started("fx", 2);
        script_view_advance();
    }
    fake_renderer_clear_draws();
    script_view_draw_on_world();
}

static int is_the_same(const float *one, const float *other)
{
    return fabsf(one[0] - other[0]) < 0.002f && fabsf(one[1] - other[1]) < 0.002f && fabsf(one[2] - other[2]) < 0.002f;
}

//* a pixel centre on a texel's edge may show the texel on either side, and anything else is a gap or an overlap
static void compare(const struct placing *placing, int frame, struct tally *tally)
{
    static unsigned char is_open[SCREEN_PIXELS];
    static float tiles[SCREEN_PIXELS][3];
    struct placing beside;
    int open_count;
    int place;
    int step;

    draw(&whole, placing, frame);
    memcpy(wanted, screen, sizeof(wanted));
    memcpy(wanted_inks, inks, sizeof(inks));
    draw(&tiled, placing, frame);
    memcpy(tiles, screen, sizeof(tiles));
    open_count = 0;
    for (place = 0; place < SCREEN_PIXELS; place++) {
        tally->inked = tally->inked + (wanted_inks[place] > 0);
        tally->see_through = tally->see_through + (wanted_inks[place] > 0 && (wanted_inks[place] < 255 || placing->is_faded));
        is_open[place] = !is_the_same(tiles[place], wanted[place]);
        open_count = open_count + is_open[place];
    }
    tally->moved_a_texel = tally->moved_a_texel + open_count;
    for (step = 0; step < 9 && open_count > 0; step++) {
        beside = *placing;
        beside.x = beside.x + (float)(step % 3 - 1) * SAMPLE_SLACK / VITA_PIXELS_PER_DS_PIXEL;
        beside.y = beside.y + (float)(step / 3 - 1) * SAMPLE_SLACK / VITA_PIXELS_PER_DS_PIXEL;
        draw(&whole, &beside, frame);
        memcpy(nudged, screen, sizeof(nudged));
        for (place = 0; place < SCREEN_PIXELS; place++) {
            if (is_open[place] && is_the_same(tiles[place], nudged[place])) {
                is_open[place] = 0;
                open_count = open_count - 1;
            }
        }
    }
    tally->lines = tally->lines + open_count;
    tally->moved_a_texel = tally->moved_a_texel - open_count;
}

static const double grids[] = { 0.0, 16.0, 256.0 };
static const float shares_of_a_pixel[][2] = { { 0.0f, 0.0f }, { 0.5f, 0.25f }, { 0.3333f, 0.6667f }, { 0.0625f, 0.9375f }, { 0.1777f, 0.0002f } };

static struct tally compare_everywhere(int id, float x, float y, const struct placing *look, int frame_count)
{
    struct placing placing;
    struct tally tally;
    unsigned int spot;
    unsigned int kind;
    int frame;

    memset(&tally, 0, sizeof(tally));
    for (kind = 0; kind < sizeof(grids) / sizeof(grids[0]); kind++) {
        grid = grids[kind];
        for (spot = 0; spot < sizeof(shares_of_a_pixel) / sizeof(shares_of_a_pixel[0]); spot++) {
            placing = *look;
            placing.id = id;
            placing.x = x + shares_of_a_pixel[spot][0];
            placing.y = y + shares_of_a_pixel[spot][1];
            for (frame = 0; frame < frame_count; frame++) {
                compare(&placing, frame, &tally);
            }
        }
    }
    return tally;
}

static unsigned int next_random(void)
{
    static unsigned int state = 540u;

    state = state * 1103515245u + 12345u;
    return (state >> 16) & 0x7fffu;
}

static void new_page(struct movie_set *set, int width, int height)
{
    set->pages[0].width = width;
    set->pages[0].height = height;
    set->pages[0].pixels = calloc((size_t)width * (size_t)height, CHANNELS);
    set->page_count = 1;
}

static void paint_the_cell(void)
{
    static const unsigned char alphas[] = { 0, 255, 128, 200 };
    unsigned char *texel;
    int index;

    whole.name = "whole";
    new_page(&whole, CELL_WIDTH, CELL_HEIGHT);
    for (index = 0; index < CELL_WIDTH * CELL_HEIGHT; index++) {
        texel = &whole.pages[0].pixels[index * CHANNELS];
        texel[0] = (unsigned char)(next_random() & 255u);
        texel[1] = (unsigned char)(next_random() & 255u);
        texel[2] = (unsigned char)(next_random() & 255u);
        texel[3] = alphas[index / CELL_WIDTH < 40 ? 2 : next_random() % 4u];
    }
}

static int has_ink(int left, int top, int right, int bottom)
{
    int x;
    int y;

    for (y = top; y < bottom; y++) {
        for (x = left; x < right; x++) {
            if (whole.pages[0].pixels[(y * CELL_WIDTH + x) * CHANNELS + 3] > 0) {
                return 1;
            }
        }
    }
    return 0;
}

//* cut as pack_tiles in ds_effect_movies.py cuts, each tile trimmed to its ink with one pixel around it
static int cut_the_cell(char *text, int size, int gap)
{
    int count;
    int length;
    int left;
    int top;

    tiled.name = "tiled";
    new_page(&tiled, PAGE_WIDTH, PAGE_HEIGHT);
    count = 0;
    length = 0;
    for (top = 0; top < CELL_HEIGHT; top += TILE_SIDE) {
        for (left = 0; left < CELL_WIDTH; left += TILE_SIDE) {
            int x0 = left;
            int y0 = top;
            int x1 = left + TILE_SIDE < CELL_WIDTH ? left + TILE_SIDE : CELL_WIDTH;
            int y1 = top + TILE_SIDE < CELL_HEIGHT ? top + TILE_SIDE : CELL_HEIGHT;
            int page_x = (count % 8) * (TILE_SIDE + 2) + 1;
            int page_y = (count / 8) * (TILE_SIDE + 2) + 1;
            int x;
            int y;

            while (!has_ink(x0, y0, x0 + 1, y1)) {
                x0++;
            }
            while (!has_ink(x1 - 1, y0, x1, y1)) {
                x1--;
            }
            for (y = -1; y <= y1 - y0; y++) {
                for (x = -1; x <= x1 - x0; x++) {
                    if (x0 + x >= 0 && x0 + x < CELL_WIDTH && y0 + y >= 0 && y0 + y < CELL_HEIGHT) {
                        memcpy(&tiled.pages[0].pixels[((page_y + y) * PAGE_WIDTH + page_x + x) * CHANNELS], &whole.pages[0].pixels[((y0 + y) * CELL_WIDTH + x0 + x) * CHANNELS], CHANNELS);
                    }
                }
            }
            length += snprintf(&text[length], (size_t)(size - length), "fxpiece 0 %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f\n", (double)page_x / PAGE_WIDTH, (double)page_y / PAGE_HEIGHT, (double)(page_x + x1 - x0) / PAGE_WIDTH, (double)(page_y + y1 - y0) / PAGE_HEIGHT, (double)x0 / CELL_WIDTH, (double)y0 / CELL_HEIGHT, (double)(x1 - gap) / CELL_WIDTH, (double)y1 / CELL_HEIGHT);
            count++;
        }
    }
    return count;
}

static void read_rows(struct movie_set *set, const char *text)
{
    script_tables_clear(&set->tables);
    CHECK(script_tables_read_effects(&set->tables, text, (unsigned int)strlen(text)));
}

static void set_up_the_cell(int gap)
{
    static const char rows[] = "fxmovie %s 1 1 0 -1 1\n%sfxframe 0 %d -50 -35 50 -35 50 35 -50 35\neffect 248 movie %s 0 1 0 0\neffect 42 movie %s 0 1 0 0\n";
    char pieces[4096];
    char text[8192];
    int count;

    count = cut_the_cell(pieces, (int)sizeof(pieces), gap);
    snprintf(text, sizeof(text), rows, "tiled", pieces, count, "tiled", "tiled");
    read_rows(&tiled, text);
    snprintf(text, sizeof(text), rows, "whole", "fxpiece 0 0 0 1 1 0 0 1 1\n", 1, "whole", "whole");
    read_rows(&whole, text);
    start_the_art();
}

static const struct placing plain = { 0, 0.0f, 0.0f, 0.0f, 1.0f, 0, 0 };

static void test_tiles_draw_what_the_whole_cell_draws(void)
{
    static const struct placing looks[] = {
        { 0, 0.0f, 0.0f, 0.0f, 1.0f, 0, 0 },
        { 0, 0.0f, 0.0f, 0.0f, 1.0f, 1, 0 },
        { 0, 0.0f, 0.0f, 0.0f, 1.0f, 0, 1 },
        { 0, 0.0f, 0.0f, 0.0f, 1.3333f, 0, 0 },
        { 0, 0.0f, 0.0f, 30.0f, 1.0f, 0, 0 },
        { 0, 0.0f, 0.0f, 0.0f, 0.4375f, 0, 0 },
    };
    unsigned int look;

    set_up_the_cell(0);
    for (look = 0; look < sizeof(looks) / sizeof(looks[0]); look++) {
        struct tally tally;

        tally = compare_everywhere(IN_THE_ROOM, 120.0f, 90.0f, &looks[look], 1);
        CHECK(tally.see_through > 1000);
        CHECK_INT((int)tally.lines, 0);
        tally = compare_everywhere(ON_THE_SCREEN, 0.0f, 0.0f, &looks[look], 1);
        CHECK(tally.see_through > 1000);
        CHECK_INT((int)tally.lines, 0);
    }
}

static void test_the_comparison_sees_a_gap_and_an_overlap(void)
{
    set_up_the_cell(1);
    CHECK(compare_everywhere(IN_THE_ROOM, 120.0f, 90.0f, &plain, 1).lines > 100);
    free(tiled.pages[0].pixels);
    set_up_the_cell(-1);
    CHECK(compare_everywhere(IN_THE_ROOM, 120.0f, 90.0f, &plain, 1).lines > 100);
}

static unsigned char *read_whole_file(const char *path, long *size)
{
    unsigned char *bytes;
    FILE *file;

    file = fopen(path, "rb");
    if (file == NULL) {
        return NULL;
    }
    fseek(file, 0, SEEK_END);
    *size = ftell(file);
    rewind(file);
    bytes = calloc(1, (size_t)*size + 1u);
    CHECK_INT((int)fread(bytes, 1, (size_t)*size, file), (int)*size);
    fclose(file);
    return bytes;
}

static void read_baked(struct movie_set *set, const char *folder, const char *name)
{
    char path[PATH_MOST];
    unsigned char *bytes;
    long size;

    set->name = name;
    snprintf(path, sizeof(path), "%s/%s.txt", folder, name);
    bytes = read_whole_file(path, &size);
    CHECK(bytes != NULL);
    read_rows(set, (const char *)bytes);
    CHECK_INT(set->tables.rows_dropped, 0);
    free(bytes);
    for (set->page_count = 0; set->page_count < PAGE_MOST; set->page_count++) {
        struct page *page = &set->pages[set->page_count];

        snprintf(path, sizeof(path), "%s/%s_%02d.gtex", folder, name, set->page_count);
        bytes = read_whole_file(path, &size);
        if (bytes == NULL) {
            break;
        }
        page->width = bytes[4] | (bytes[5] << 8);
        page->height = bytes[8] | (bytes[9] << 8);
        page->pixels = &bytes[GTEX_HEADER_SIZE];
        CHECK_INT((int)size, GTEX_HEADER_SIZE + page->width * page->height * CHANNELS);
    }
}

//* compare_effect_tiles.py passes a folder with one cartridge movie baked both ways, and where the script puts it
static int compare_a_baked_movie(char **arguments)
{
    struct placing look;
    struct tally tally;
    int frames;

    read_baked(&whole, arguments[1], "whole");
    read_baked(&tiled, arguments[1], "tiled");
    start_the_art();
    look = plain;
    look.degrees = strtof(arguments[5], NULL);
    scene_stage_set_camera(strtof(arguments[3], NULL) - 128.0f, strtof(arguments[4], NULL) - 96.0f);
    frames = script_tables_find_fx_movie(&whole.tables, "whole")->frame_count;
    tally = compare_everywhere(atoi(arguments[2]), strtof(arguments[3], NULL), strtof(arguments[4], NULL), &look, frames);
    printf("effect %s: %d frames, %ld inked pixels, %ld see-through, %ld took the texel beside, %ld in lines\n", arguments[2], frames, tally.inked, tally.see_through, tally.moved_a_texel, tally.lines);
    return tally.inked == 0 || tally.lines > 0;
}

int main(int argument_count, char **arguments)
{
    if (argument_count == 6) {
        return compare_a_baked_movie(arguments) || test_finish("tiles of one movie");
    }
    paint_the_cell();
    test_tiles_draw_what_the_whole_cell_draws();
    free(tiled.pages[0].pixels);
    test_the_comparison_sees_a_gap_and_an_overlap();
    free(tiled.pages[0].pixels);
    free(whole.pages[0].pixels);
    fake_renderer_watch_triangles(NULL);
    fake_files_reset();
    return test_finish("unit/tiled_effects_match_whole");
}
