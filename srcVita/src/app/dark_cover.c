#include <math.h>
#include <string.h>
#include "dark_cover.h"

#define BYTES_PER_PIXEL 4
#define FULL_BYTE 255.0f
#define CONE_RIBS 16
#define HALF_TURN 3.14159265f
#define GLOW_REACH 0.5f
#define DOOR_LIT_SHARE 0.5f
#define LENGTH_LEAST 0.001f

struct corner {
    float x;
    float y;
    float value;
};

void dark_cover_begin(struct dark_cover *cover)
{
    cover->shape_count = 0;
}

struct dark_shape *dark_cover_add(struct dark_cover *cover, enum dark_shape_kind kind, float level)
{
    struct dark_shape *shape;

    if (cover->shape_count >= DARK_COVER_SHAPE_MAX) {
        return NULL;
    }
    shape = &cover->shapes[cover->shape_count];
    cover->shape_count = cover->shape_count + 1;
    memset(shape, 0, sizeof(*shape));
    shape->kind = kind;
    shape->level = level;
    shape->left = 0.0f;
    shape->top = 0.0f;
    shape->right = (float)DARK_COVER_WIDTH;
    shape->bottom = (float)DARK_COVER_HEIGHT;
    shape->cosine = 1.0f;
    return shape;
}

static float circle_share(float distance_share, float level)
{
    float share;

    share = (distance_share * (DARK_COVER_FULL_LEVEL + level) - DARK_COVER_FULL_LEVEL) / DARK_COVER_FULL_LEVEL;
    return share > 0.0f ? share : 0.0f;
}

static int clamped(float value, int most)
{
    if (value <= 0.0f) {
        return 0;
    }
    return value >= (float)most ? most : (int)value;
}

static unsigned char byte_of(float share)
{
    if (share <= 0.0f) {
        return 0;
    }
    return share >= 1.0f ? (unsigned char)FULL_BYTE : (unsigned char)(share * FULL_BYTE + 0.5f);
}

static void light_pixel(struct dark_cover *cover, int x, int y, float black, float white)
{
    float alpha;
    unsigned char *rgba;
    int pixel;

    pixel = y * DARK_COVER_WIDTH + x;
    if (cover->is_lit[pixel]) {
        return;
    }
    cover->is_lit[pixel] = 1;
    alpha = 1.0f - (1.0f - black) * (1.0f - white);
    rgba = &cover->rgba[pixel * BYTES_PER_PIXEL];
    if (white > 0.0f && alpha > 0.0f) {
        rgba[0] = byte_of(white / alpha);
        rgba[1] = rgba[0];
        rgba[2] = rgba[0];
    }
    rgba[3] = byte_of(alpha);
}

static void darken_rect(struct dark_cover *cover, const struct dark_shape *shape)
{
    unsigned char alpha;
    int left;
    int right;
    int bottom;
    int x;
    int y;

    alpha = byte_of(shape->level / DARK_COVER_FULL_LEVEL);
    left = clamped(shape->left + 0.5f, DARK_COVER_WIDTH);
    right = clamped(shape->right + 0.5f, DARK_COVER_WIDTH);
    bottom = clamped(shape->bottom + 0.5f, DARK_COVER_HEIGHT);
    for (y = clamped(shape->top + 0.5f, DARK_COVER_HEIGHT); y < bottom; y++) {
        for (x = left; x < right; x++) {
            unsigned char *pixel;

            pixel = &cover->rgba[(y * DARK_COVER_WIDTH + x) * BYTES_PER_PIXEL];
            if (pixel[3] < alpha) {
                pixel[3] = alpha;
            }
        }
    }
}

static void light_aligned_circle(struct dark_cover *cover, const struct dark_shape *shape, int left, int right, int top, int bottom)
{
    float across_squared[DARK_COVER_WIDTH];
    int x;
    int y;

    for (x = left; x < right; x++) {
        float across;

        across = ((float)x + 0.5f - shape->x) / shape->radius_x;
        across_squared[x] = across * across;
    }
    for (y = top; y < bottom; y++) {
        float down;
        float down_squared;

        down = ((float)y + 0.5f - shape->y) / shape->radius_y;
        down_squared = down * down;
        for (x = left; x < right; x++) {
            float squared;

            squared = across_squared[x] + down_squared;
            if (squared <= 1.0f) {
                light_pixel(cover, x, y, circle_share(sqrtf(squared), shape->level), 0.0f);
            }
        }
    }
}

static void light_circle(struct dark_cover *cover, const struct dark_shape *shape)
{
    float reach;
    int left;
    int right;
    int top;
    int bottom;
    int x;
    int y;

    if (shape->radius_x <= 0.0f || shape->radius_y <= 0.0f) {
        return;
    }
    reach = shape->radius_x > shape->radius_y ? shape->radius_x : shape->radius_y;
    left = clamped(fmaxf(shape->x - reach, shape->left), DARK_COVER_WIDTH);
    right = clamped(fminf(shape->x + reach + 1.0f, shape->right), DARK_COVER_WIDTH);
    top = clamped(fmaxf(shape->y - reach, shape->top), DARK_COVER_HEIGHT);
    bottom = clamped(fminf(shape->y + reach + 1.0f, shape->bottom), DARK_COVER_HEIGHT);
    if (shape->sine == 0.0f && shape->cosine == 1.0f) {
        light_aligned_circle(cover, shape, left, right, top, bottom);
        return;
    }
    for (y = top; y < bottom; y++) {
        for (x = left; x < right; x++) {
            float across;
            float down;
            float along_x;
            float along_y;
            float squared;

            across = (float)x + 0.5f - shape->x;
            down = (float)y + 0.5f - shape->y;
            along_x = (across * shape->cosine + down * shape->sine) / shape->radius_x;
            along_y = (down * shape->cosine - across * shape->sine) / shape->radius_y;
            squared = along_x * along_x + along_y * along_y;
            if (squared <= 1.0f) {
                light_pixel(cover, x, y, circle_share(sqrtf(squared), shape->level), 0.0f);
            }
        }
    }
}

static float door_alpha(float share)
{
    return share < DOOR_LIT_SHARE ? 1.0f - share / DOOR_LIT_SHARE : 0.0f;
}

static void include_light_edge(const struct corner *a, const struct corner *b, float y, float *left, float *right)
{
    float x;

    if ((y < a->y && y < b->y) || (y > a->y && y > b->y) || a->y == b->y) {
        return;
    }
    x = a->x + (b->x - a->x) * ((y - a->y) / (b->y - a->y));
    if (x < *left) {
        *left = x;
    }
    if (x > *right) {
        *right = x;
    }
}

static void light_triangle(struct dark_cover *cover, const struct dark_shape *shape, const struct corner *a, const struct corner *b, const struct corner *c)
{
    float area;
    int left;
    int right;
    int bottom;
    int x;
    int y;

    area = (b->x - a->x) * (c->y - a->y) - (b->y - a->y) * (c->x - a->x);
    if (fabsf(area) < LENGTH_LEAST) {
        return;
    }
    bottom = clamped(fmaxf(a->y, fmaxf(b->y, c->y)) + 1.0f, DARK_COVER_HEIGHT);
    for (y = clamped(fminf(a->y, fminf(b->y, c->y)), DARK_COVER_HEIGHT); y < bottom; y++) {
        float center_y;
        float first;
        float last;

        center_y = (float)y + 0.5f;
        first = DARK_COVER_WIDTH;
        last = 0.0f;
        include_light_edge(a, b, center_y, &first, &last);
        include_light_edge(b, c, center_y, &first, &last);
        include_light_edge(c, a, center_y, &first, &last);
        //* leave the boundary pixels to the triangle test
        left = clamped(first - 1.0f, DARK_COVER_WIDTH);
        right = clamped(last + 2.0f, DARK_COVER_WIDTH);
        for (x = left; x < right; x++) {
            float center_x;
            float share_b;
            float share_c;
            float value;
            float black;
            float white;

            center_x = (float)x + 0.5f;
            share_b = ((center_x - a->x) * (c->y - a->y) - (center_y - a->y) * (c->x - a->x)) / area;
            share_c = ((b->x - a->x) * (center_y - a->y) - (b->y - a->y) * (center_x - a->x)) / area;
            if (share_b < 0.0f || share_c < 0.0f || share_b + share_c > 1.0f) {
                continue;
            }
            value = a->value + (b->value - a->value) * share_b + (c->value - a->value) * share_c;
            black = shape->level / DARK_COVER_FULL_LEVEL * (shape->kind == DARK_SHAPE_DOOR ? door_alpha(value) : value);
            white = shape->has_glow && value < GLOW_REACH ? 1.0f - value / GLOW_REACH : 0.0f;
            light_pixel(cover, x, y, black, white);
        }
    }
}

static void light_cone(struct dark_cover *cover, const struct dark_shape *shape)
{
    struct corner near_corner[2];
    struct corner far_corner[2];
    int rib;

    if (shape->length < LENGTH_LEAST) {
        return;
    }
    for (rib = 0; rib <= CONE_RIBS; rib++) {
        float angle;
        float across;
        float ahead;

        angle = ((float)rib / (float)CONE_RIBS - 0.5f) * HALF_TURN;
        across = sinf(angle) * shape->end_width;
        ahead = shape->length + cosf(angle) * shape->end_width * shape->end_roundness;
        far_corner[1].x = shape->x + shape->cosine * ahead - shape->sine * across;
        far_corner[1].y = shape->y + shape->sine * ahead + shape->cosine * across;
        far_corner[1].value = 1.0f;
        across = ((float)rib / (float)CONE_RIBS - 0.5f) * shape->start_width;
        near_corner[1].x = shape->x - shape->sine * across;
        near_corner[1].y = shape->y + shape->cosine * across;
        near_corner[1].value = 0.0f;
        if (rib > 0) {
            light_triangle(cover, shape, &near_corner[0], &far_corner[0], &far_corner[1]);
            light_triangle(cover, shape, &near_corner[0], &far_corner[1], &near_corner[1]);
        }
        near_corner[0] = near_corner[1];
        far_corner[0] = far_corner[1];
    }
}

static void light_door(struct dark_cover *cover, const struct dark_shape *shape)
{
    struct corner outer;
    struct corner top;
    struct corner foot;

    outer.x = shape->x + shape->radius_x;
    outer.y = shape->y;
    outer.value = 0.0f;
    top.x = shape->x;
    top.y = shape->y - shape->length;
    top.value = 0.0f;
    foot.x = shape->x;
    foot.y = shape->y;
    foot.value = 1.0f;
    light_triangle(cover, shape, &outer, &top, &foot);
}

int dark_cover_finish(struct dark_cover *cover)
{
    size_t used;
    int index;

    used = sizeof(cover->shapes[0]) * (size_t)cover->shape_count;
    if (cover->shape_count == cover->drawn_shape_count && memcmp(cover->shapes, cover->drawn_shapes, used) == 0) {
        return 0;
    }
    memcpy(cover->drawn_shapes, cover->shapes, used);
    cover->drawn_shape_count = cover->shape_count;
    memset(cover->rgba, 0, sizeof(cover->rgba));
    memset(cover->is_lit, 0, sizeof(cover->is_lit));
    for (index = 0; index < cover->shape_count; index++) {
        if (cover->shapes[index].kind == DARK_SHAPE_RECT) {
            darken_rect(cover, &cover->shapes[index]);
        }
    }
    for (index = 0; index < cover->shape_count; index++) {
        if (cover->shapes[index].kind == DARK_SHAPE_CIRCLE) {
            light_circle(cover, &cover->shapes[index]);
        } else if (cover->shapes[index].kind == DARK_SHAPE_CONE) {
            light_cone(cover, &cover->shapes[index]);
        } else if (cover->shapes[index].kind == DARK_SHAPE_DOOR) {
            light_door(cover, &cover->shapes[index]);
        }
    }
    return 1;
}
