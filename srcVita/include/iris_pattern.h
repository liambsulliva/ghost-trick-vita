#ifndef IRIS_PATTERN_H
#define IRIS_PATTERN_H

#include "ds_units.h"

#define IRIS_PATTERN_CLEAR_SHARE_OF_RADIUS 0.5f
//* native's quarter is 64 DS pixels, and the port's view is 1.23 times as far from its middle to a corner as the DS screen
#define WHITE_WIPE_DIAMETER_PX (128.0f * 1.23f * VITA_PIXELS_PER_DS_PIXEL)

float white_wipe_cover_at(float size, float distance_px);
void white_wipe_pattern_fill(unsigned char *rgba_pixels, int size);
void iris_pattern_fill(unsigned char *rgba_pixels, int size);

#endif
