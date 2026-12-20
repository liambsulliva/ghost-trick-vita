#ifndef DARK_COVER_H
#define DARK_COVER_H

#define DARK_COVER_WIDTH 480
#define DARK_COVER_HEIGHT 272
#define DARK_COVER_SHAPE_MAX 32
#define DARK_COVER_FULL_LEVEL 31.0f

enum dark_shape_kind {
    DARK_SHAPE_RECT,
    DARK_SHAPE_CIRCLE,
    DARK_SHAPE_CONE,
    DARK_SHAPE_DOOR
};

//* lengths are cover pixels and levels run from 0 to 31 as the DS counts them
struct dark_shape {
    enum dark_shape_kind kind;
    float level;
    float left;
    float top;
    float right;
    float bottom;
    float x;
    float y;
    float radius_x;
    float radius_y;
    float cosine;
    float sine;
    float length;
    float start_width;
    float end_width;
    float end_roundness;
    int has_glow;
};

struct dark_cover {
    struct dark_shape shapes[DARK_COVER_SHAPE_MAX];
    int shape_count;
    struct dark_shape drawn_shapes[DARK_COVER_SHAPE_MAX];
    int drawn_shape_count;
    unsigned char pixels[DARK_COVER_WIDTH * DARK_COVER_HEIGHT * 2];
    unsigned char is_lit[DARK_COVER_WIDTH * DARK_COVER_HEIGHT];
};

void dark_cover_begin(struct dark_cover *cover);
struct dark_shape *dark_cover_add(struct dark_cover *cover, enum dark_shape_kind kind, float level);
int dark_cover_finish(struct dark_cover *cover);
float dark_cover_circle_share(float distance_share, float level);

#endif
