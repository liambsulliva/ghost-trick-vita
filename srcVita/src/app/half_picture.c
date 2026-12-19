#include "half_picture.h"

#define SOURCE_BYTES_PER_PIXEL 4u

void half_picture_from_rgba(unsigned char *destination, const unsigned char *source, unsigned int source_stride, unsigned int width, unsigned int height)
{
    const unsigned char *pixel;
    unsigned int color;
    unsigned int row;
    unsigned int column;

    for (row = 0; row < height; row++) {
        pixel = &source[row * HALF_PICTURE_SOURCE_PIXELS * source_stride];
        for (column = 0; column < width; column++) {
            color = ((unsigned int)(pixel[0] >> 3) << 11) | ((unsigned int)(pixel[1] >> 2) << 5) | (unsigned int)(pixel[2] >> 3);
            destination[0] = (unsigned char)(color & 0xffu);
            destination[1] = (unsigned char)(color >> 8);
            destination = &destination[HALF_PICTURE_BYTES_PER_PIXEL];
            pixel = &pixel[HALF_PICTURE_SOURCE_PIXELS * SOURCE_BYTES_PER_PIXEL];
        }
    }
}
