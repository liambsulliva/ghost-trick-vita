#include <math.h>
#include "iris_pattern.h"

struct wipe_alpha {
    float share_of_radius;
    float alpha;
};

//* the four mirrored quarters of cartridge movie 0x8f, read along the diagonal
static const struct wipe_alpha wipe_alphas[] = {
    { 0.0f, 31.0f }, { 0.31f, 31.0f }, { 0.42f, 27.0f }, { 0.51f, 22.0f }, { 0.6f, 16.0f }, { 0.69f, 10.0f }, { 0.77f, 5.0f }, { 0.91f, 2.0f }, { 1.0f, 0.0f },
};

static unsigned char alpha_at_distance(float distance_as_share_of_radius)
{
    float solidness;

    solidness = (distance_as_share_of_radius - IRIS_PATTERN_CLEAR_SHARE_OF_RADIUS) / (1.0f - IRIS_PATTERN_CLEAR_SHARE_OF_RADIUS);
    if (solidness <= 0.0f) {
        return 0;
    }
    if (solidness >= 1.0f) {
        return 255;
    }
    return (unsigned char)(solidness * 255.0f + 0.5f);
}

void iris_pattern_fill(unsigned char *rgba_pixels, int size)
{
    float middle;
    float solid_from;
    float from_middle_x;
    float from_middle_y;
    int index;
    int x;
    int y;

    middle = (float)size / 2.0f;
    solid_from = middle - 1.0f;
    for (y = 0; y < size; y++) {
        for (x = 0; x < size; x++) {
            index = (y * size + x) * 4;
            from_middle_x = (float)x + 0.5f - middle;
            from_middle_y = (float)y + 0.5f - middle;
            rgba_pixels[index] = 0;
            rgba_pixels[index + 1] = 0;
            rgba_pixels[index + 2] = 0;
            rgba_pixels[index + 3] = alpha_at_distance(sqrtf(from_middle_x * from_middle_x + from_middle_y * from_middle_y) / solid_from);
        }
    }
}

static float wipe_alpha_at(float share_of_radius)
{
    unsigned int index;

    for (index = 1; index < sizeof(wipe_alphas) / sizeof(wipe_alphas[0]); index++) {
        const struct wipe_alpha *inner;
        const struct wipe_alpha *outer;

        inner = &wipe_alphas[index - 1];
        outer = &wipe_alphas[index];
        if (share_of_radius <= outer->share_of_radius) {
            return inner->alpha + (outer->alpha - inner->alpha) * (share_of_radius - inner->share_of_radius) / (outer->share_of_radius - inner->share_of_radius);
        }
    }
    return 0.0f;
}

float white_wipe_cover_at(float size, float distance_px)
{
    if (size <= 0.0f) {
        return 0.0f;
    }
    return roundf(wipe_alpha_at(2.0f * distance_px / (size * WHITE_WIPE_DIAMETER_PX))) / 31.0f;
}

void white_wipe_pattern_fill(unsigned char *rgba_pixels, int size)
{
    float middle;
    int x;
    int y;

    middle = (float)size / 2.0f;
    for (y = 0; y < size; y++) {
        for (x = 0; x < size; x++) {
            unsigned char *pixel;

            pixel = &rgba_pixels[(y * size + x) * 4];
            pixel[0] = 255;
            pixel[1] = 255;
            pixel[2] = 255;
            pixel[3] = (unsigned char)(wipe_alpha_at(hypotf((float)x + 0.5f - middle, (float)y + 0.5f - middle) / middle) * 255.0f / 31.0f + 0.5f);
        }
    }
}
