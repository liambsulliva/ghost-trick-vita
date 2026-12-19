#include <stdint.h>
#include <string.h>
#include <psp2/display.h>
#include <psp2/kernel/dmac.h>
#include "screen_copy.h"

//! call from the game thread, the renderer reuses the displayed buffer once the next frame starts
int screen_copy_displayed(void *block, struct screen_copy *copy)
{
    SceDisplayFrameBuf frame_buffer;
    unsigned char *pixels;

    memset(&frame_buffer, 0, sizeof(frame_buffer));
    frame_buffer.size = sizeof(frame_buffer);
    if (sceDisplayGetFrameBuf(&frame_buffer, SCE_DISPLAY_SETBUF_NEXTFRAME) < 0 || frame_buffer.base == NULL) {
        return SCREEN_COPY_ERR_DISPLAY;
    }
    if (frame_buffer.pixelformat != SCE_DISPLAY_PIXELFORMAT_A8B8G8R8) {
        return SCREEN_COPY_ERR_FORMAT;
    }
    if (frame_buffer.width > SCREEN_COPY_LARGEST_WIDTH || frame_buffer.height > SCREEN_COPY_LARGEST_HEIGHT || frame_buffer.pitch > SCREEN_COPY_LARGEST_PITCH) {
        return SCREEN_COPY_ERR_SIZE;
    }
    // keep the DMA off cache lines that hold other heap blocks
    pixels = (unsigned char *)(((uintptr_t)block + SCREEN_COPY_ALIGNMENT - 1) & ~(uintptr_t)(SCREEN_COPY_ALIGNMENT - 1));
    copy->pixels = pixels;
    copy->stride = (unsigned int)frame_buffer.pitch * SCREEN_COPY_BYTES_PER_PIXEL;
    copy->width = frame_buffer.width;
    copy->height = frame_buffer.height;
    if (sceDmacMemcpy(pixels, frame_buffer.base, copy->stride * copy->height) < 0) {
        return SCREEN_COPY_ERR_DMA;
    }
    return SCREEN_COPY_OK;
}
