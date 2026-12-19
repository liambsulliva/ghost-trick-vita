#ifndef HALF_PICTURE_H
#define HALF_PICTURE_H

#define HALF_PICTURE_BYTES_PER_PIXEL 2u
#define HALF_PICTURE_SOURCE_PIXELS 2u

void half_picture_from_rgba(unsigned char *destination, const unsigned char *source, unsigned int source_stride, unsigned int width, unsigned int height);

#endif
