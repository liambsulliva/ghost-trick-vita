#ifndef SCREEN_COPY_H
#define SCREEN_COPY_H

#define SCREEN_COPY_OK 0
#define SCREEN_COPY_ERR_DISPLAY -1
#define SCREEN_COPY_ERR_FORMAT -2
#define SCREEN_COPY_ERR_SIZE -3
#define SCREEN_COPY_ERR_DMA -4

#define SCREEN_COPY_LARGEST_WIDTH 960u
#define SCREEN_COPY_LARGEST_HEIGHT 544u
#define SCREEN_COPY_LARGEST_PITCH 1024u
#define SCREEN_COPY_BYTES_PER_PIXEL 4u
#define SCREEN_COPY_ALIGNMENT 64u
#define SCREEN_COPY_BLOCK_BYTES (SCREEN_COPY_LARGEST_PITCH * SCREEN_COPY_LARGEST_HEIGHT * SCREEN_COPY_BYTES_PER_PIXEL + SCREEN_COPY_ALIGNMENT)

struct screen_copy {
    const unsigned char *pixels;
    unsigned int stride;
    unsigned int width;
    unsigned int height;
};

int screen_copy_displayed(void *block, struct screen_copy *copy);

#endif
