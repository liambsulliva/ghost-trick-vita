#include <stddef.h>
#include "bmp_image.h"
#include "file.h"
#include "memory.h"
#include "screen_capture.h"
#include "screen_copy.h"

static int write_bmp(const char *path, const struct screen_copy *screen)
{
    unsigned char *image;
    unsigned int row_size;
    unsigned int row;
    int write_result;

    row_size = bmp_row_size(screen->width);
    image = mem_alloc(bmp_file_size(screen->width, screen->height));
    if (image == NULL) {
        return SCREEN_CAPTURE_ERR_MEMORY;
    }
    bmp_write_header(image, screen->width, screen->height);
    for (row = 0; row < screen->height; row++) {
        bmp_write_row_from_rgba(&image[BMP_HEADER_SIZE + row * row_size], &screen->pixels[(screen->height - 1 - row) * screen->stride], screen->width);
    }
    write_result = file_write_whole(path, image, bmp_file_size(screen->width, screen->height));
    mem_free(image);
    return write_result == FILE_OK ? SCREEN_CAPTURE_OK : SCREEN_CAPTURE_ERR_WRITE;
}

int screen_capture_save_bmp(const char *path)
{
    struct screen_copy screen;
    void *block;
    int result;

    block = mem_alloc(SCREEN_COPY_BLOCK_BYTES);
    if (block == NULL) {
        return SCREEN_CAPTURE_ERR_MEMORY;
    }
    switch (screen_copy_displayed(block, &screen)) {
    case SCREEN_COPY_OK:
        result = write_bmp(path, &screen);
        break;
    case SCREEN_COPY_ERR_FORMAT:
        result = SCREEN_CAPTURE_ERR_FORMAT;
        break;
    case SCREEN_COPY_ERR_DISPLAY:
        result = SCREEN_CAPTURE_ERR_DISPLAY;
        break;
    default:
        result = SCREEN_CAPTURE_ERR_COPY;
        break;
    }
    mem_free(block);
    return result;
}
