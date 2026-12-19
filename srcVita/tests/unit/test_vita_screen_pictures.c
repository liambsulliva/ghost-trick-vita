#include <setjmp.h>
#include <stdint.h>
#include "../../src/vita/screen_copy.c"
#include "../../src/vita/screen_capture.c"
#include "../../src/vita/screen_burst.c"
#include "fakes/fake_platform.h"
#include "test_support.h"

#define WIDTH 960u
#define HEIGHT 544u
#define PADDED_PITCH 1024u
#define SOURCE_BYTES (PADDED_PITCH * HEIGHT * 4u)
#define WINDOW_MAX (8u * (32u + 480u * 272u * 2u))
#define PICTURE_BYTES (32u + 480u * 272u * 2u)
#define DMA_US 3000u
#define BMP_PATH "captures/one.bmp"
#define FILE_ID 7
#define THREAD_ID 8
#define SEMA_ID 9
#define UNREADABLE_DISPLAY ((void *)(uintptr_t)4096u)

static unsigned char display[SOURCE_BYTES];
static unsigned char window[WINDOW_MAX];
static unsigned int window_bytes;
static int window_closed;
static int dma_calls;
static int dma_result;
static unsigned int display_width = WIDTH;
static unsigned int display_height = HEIGHT;
static unsigned int display_pitch = PADDED_PITCH;
static unsigned int display_format = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
static int display_result;
static int signals;
static SceKernelThreadEntry writer_entry;
static jmp_buf writer_is_idle;

int sceDisplayGetFrameBuf(SceDisplayFrameBuf *frame_buffer, int sync)
{
    CHECK_INT(sync, SCE_DISPLAY_SETBUF_NEXTFRAME);
    CHECK_INT(frame_buffer->size, sizeof(*frame_buffer));
    //! an address the processor cannot read, so a direct load of display memory crashes the test
    frame_buffer->base = UNREADABLE_DISPLAY;
    frame_buffer->pitch = display_pitch;
    frame_buffer->pixelformat = display_format;
    frame_buffer->width = display_width;
    frame_buffer->height = display_height;
    return display_result;
}

int sceDmacMemcpy(void *destination, const void *source, unsigned int size)
{
    dma_calls = dma_calls + 1;
    CHECK(source == UNREADABLE_DISPLAY);
    CHECK_INT((uintptr_t)destination % SCREEN_COPY_ALIGNMENT, 0);
    CHECK_INT(size, display_pitch * display_height * 4u);
    fake_clock_advance_us(DMA_US);
    if (dma_result >= 0) {
        memcpy(destination, display, size);
    }
    return dma_result;
}

SceUID sceKernelCreateSema(const char *name, unsigned int attributes, int first, int most, void *option)
{
    (void)name;
    (void)attributes;
    (void)first;
    (void)most;
    (void)option;
    return SEMA_ID;
}

int sceKernelWaitSema(SceUID semaphore, int count, unsigned int *timeout)
{
    (void)semaphore;
    (void)timeout;
    if (signals < count) {
        longjmp(writer_is_idle, 1);
    }
    signals = signals - count;
    return 0;
}

int sceKernelSignalSema(SceUID semaphore, int count)
{
    (void)semaphore;
    signals = signals + count;
    return 0;
}

SceUID sceKernelCreateThread(const char *name, SceKernelThreadEntry entry, int priority, SceSize stack, unsigned int attributes, int cpu_mask, const void *option)
{
    (void)name;
    (void)priority;
    (void)stack;
    (void)attributes;
    (void)cpu_mask;
    (void)option;
    writer_entry = entry;
    return THREAD_ID;
}

int sceKernelStartThread(SceUID thread, SceSize size, void *arguments)
{
    (void)thread;
    (void)size;
    (void)arguments;
    return 0;
}

int sceKernelDelayThread(unsigned int delay)
{
    (void)delay;
    return 0;
}

int sceIoOpen(const char *path, int flags, int mode)
{
    (void)path;
    (void)flags;
    (void)mode;
    window_bytes = 0;
    window_closed = 0;
    return FILE_ID;
}

int sceIoClose(int file)
{
    CHECK_INT(file, FILE_ID);
    window_closed = 1;
    return 0;
}

int sceIoWrite(int file, const void *data, unsigned int size)
{
    CHECK_INT(file, FILE_ID);
    if (window_bytes + size > sizeof(window)) {
        CHECK(0);
        return -1;
    }
    memcpy(&window[window_bytes], data, size);
    window_bytes = window_bytes + size;
    return (int)size;
}

static void let_the_writer_run(void)
{
    if (setjmp(writer_is_idle) == 0) {
        writer_entry(0, NULL);
    }
}

static void fill_display(unsigned int seed)
{
    unsigned int index;

    for (index = 0; index < sizeof(display); index++) {
        display[index] = (unsigned char)((index * 37u + index / 4093u + seed) & 0xffu);
    }
}

static unsigned int u32_at(const unsigned char *bytes)
{
    return bytes[0] | ((unsigned int)bytes[1] << 8) | ((unsigned int)bytes[2] << 16) | ((unsigned int)bytes[3] << 24);
}

static int picture_is_the_display(const unsigned char *pixels)
{
    unsigned int x;
    unsigned int y;

    for (y = 0; y < display_height / 2u; y++) {
        for (x = 0; x < display_width / 2u; x++) {
            const unsigned char *source = &display[(y * 2u * display_pitch + x * 2u) * 4u];
            unsigned int color = ((source[0] & 0xf8u) << 8) | ((source[1] & 0xfcu) << 3) | (source[2] >> 3);

            if (pixels[0] != (color & 0xffu) || pixels[1] != color >> 8) {
                return 0;
            }
            pixels = pixels + 2;
        }
    }
    return 1;
}

static void end_burst(void)
{
    screen_burst_run_for_seconds(0, 0);
    let_the_writer_run();
    CHECK_INT(window_closed, 1);
}

static void test_nothing_touches_the_display_while_no_burst_runs(void)
{
    dma_calls = 0;
    CHECK_INT(screen_burst_note_frame_and_say_if_it_ended(), 0);
    CHECK_INT(dma_calls, 0);
    CHECK_INT(signals, 0);
}

static void test_a_picture_keeps_the_frame_it_was_taken_from(void)
{
    unsigned long long began_us;

    fake_clock_set_us(1000000);
    fill_display(0);
    screen_burst_run_for_seconds(12, 800);
    screen_burst_note_game_time(500, 23, 480);
    fake_clock_advance_us(5000);
    dma_calls = 0;
    began_us = fake_clock_peek_us();
    CHECK_INT(screen_burst_note_frame_and_say_if_it_ended(), 0);
    CHECK_INT(dma_calls, 1);
    CHECK_INT(fake_clock_peek_us() - began_us, DMA_US);
    CHECK_INT(window_bytes, 0);

    fill_display(99);
    screen_burst_note_game_time(501, 24, 501);
    let_the_writer_run();
    fill_display(0);
    CHECK_INT(window_bytes, PICTURE_BYTES);
    CHECK(memcmp(window, "GTB3", 4) == 0);
    CHECK_INT(u32_at(&window[4]), 1000000);
    CHECK_INT(u32_at(&window[8]), 0);
    CHECK_INT(u32_at(&window[12]), 5);
    CHECK_INT(u32_at(&window[16]), 480u | (272u << 16));
    CHECK_INT(u32_at(&window[20]), 500);
    CHECK_INT(u32_at(&window[24]), 23);
    CHECK_INT(u32_at(&window[28]), 20);
    CHECK(picture_is_the_display(&window[32]));
    end_burst();
}

static void test_pictures_keep_their_spacing_and_a_full_queue_drops_frames(void)
{
    unsigned int index;

    screen_burst_run_for_seconds(12, 800);
    dma_calls = 0;
    screen_burst_note_frame_and_say_if_it_ended();
    screen_burst_note_frame_and_say_if_it_ended();
    CHECK_INT(dma_calls, 1);
    for (index = 1; index < 6; index++) {
        fake_clock_advance_us(800000);
        screen_burst_note_frame_and_say_if_it_ended();
    }
    CHECK_INT(dma_calls, 4);
    CHECK_INT(dropped, 2);
    let_the_writer_run();
    CHECK_INT(window_bytes, 4u * PICTURE_BYTES);
    for (index = 0; index < 4; index++) {
        CHECK_INT(u32_at(&window[index * PICTURE_BYTES + 8u]), index);
        CHECK(picture_is_the_display(&window[index * PICTURE_BYTES + 32u]));
    }
    screen_burst_note_frame_and_say_if_it_ended();
    CHECK_INT(dma_calls, 5);
    end_burst();
    CHECK_INT(window_bytes, 5u * PICTURE_BYTES);
}

static void test_the_burst_ends_on_time(void)
{
    screen_burst_run_for_seconds(1, 800);
    fake_clock_advance_us(1000000);
    CHECK_INT(screen_burst_note_frame_and_say_if_it_ended(), 1);
    CHECK_INT(screen_burst_note_frame_and_say_if_it_ended(), 0);
    let_the_writer_run();
    CHECK_INT(window_closed, 1);
}

static void test_a_failed_copy_writes_no_picture_and_is_counted(void)
{
    screen_burst_run_for_seconds(12, 800);
    dma_result = -1;
    screen_burst_note_frame_and_say_if_it_ended();
    CHECK_INT(failed, 1);
    let_the_writer_run();
    CHECK_INT(window_bytes, 0);
    dma_result = 0;
    screen_burst_note_frame_and_say_if_it_ended();
    let_the_writer_run();
    CHECK_INT(window_bytes, PICTURE_BYTES);
    end_burst();
}

static void test_a_screen_larger_than_the_block_is_refused(void)
{
    struct screen_copy copy;

    dma_calls = 0;
    display_pitch = PADDED_PITCH + 1u;
    CHECK_INT(screen_copy_displayed(frames[0].block, &copy), SCREEN_COPY_ERR_SIZE);
    display_pitch = PADDED_PITCH;
    display_width = WIDTH + 1u;
    CHECK_INT(screen_copy_displayed(frames[0].block, &copy), SCREEN_COPY_ERR_SIZE);
    display_width = WIDTH;
    display_height = HEIGHT + 1u;
    CHECK_INT(screen_copy_displayed(frames[0].block, &copy), SCREEN_COPY_ERR_SIZE);
    display_height = HEIGHT;
    CHECK_INT(dma_calls, 0);
}

static void test_a_screenshot_reads_the_display_through_one_copy(void)
{
    const unsigned char *image;
    const unsigned char *source;
    unsigned int size;
    unsigned int x;
    unsigned int y;
    int wrong;

    dma_calls = 0;
    CHECK_INT(screen_capture_save_bmp(BMP_PATH), SCREEN_CAPTURE_OK);
    CHECK_INT(dma_calls, 1);
    image = fake_files_contents(BMP_PATH, &size);
    CHECK_INT(size, bmp_file_size(WIDTH, HEIGHT));
    if (image == NULL) {
        CHECK(0);
        return;
    }
    wrong = 0;
    for (y = 0; y < HEIGHT; y++) {
        for (x = 0; x < WIDTH; x++) {
            const unsigned char *pixel = &image[BMP_HEADER_SIZE + (HEIGHT - 1u - y) * bmp_row_size(WIDTH) + x * 3u];

            source = &display[(y * PADDED_PITCH + x) * 4u];
            wrong = wrong + (pixel[0] != source[2] || pixel[1] != source[1] || pixel[2] != source[0]);
        }
    }
    CHECK_INT(wrong, 0);
}

static void test_a_failed_screenshot_says_why_and_frees_its_memory(void)
{
    int blocks;

    blocks = fake_memory_blocks_in_use();
    display_result = -1;
    CHECK_INT(screen_capture_save_bmp(BMP_PATH), SCREEN_CAPTURE_ERR_DISPLAY);
    display_result = 0;
    display_format = 1;
    CHECK_INT(screen_capture_save_bmp(BMP_PATH), SCREEN_CAPTURE_ERR_FORMAT);
    display_format = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
    dma_result = -1;
    CHECK_INT(screen_capture_save_bmp(BMP_PATH), SCREEN_CAPTURE_ERR_COPY);
    dma_result = 0;
    fake_memory_set_largest_block(1);
    CHECK_INT(screen_capture_save_bmp(BMP_PATH), SCREEN_CAPTURE_ERR_MEMORY);
    fake_memory_set_largest_block(0);
    CHECK_INT(fake_memory_blocks_in_use(), blocks);
}

int main(void)
{
    screen_burst_reserve_memory();
    test_nothing_touches_the_display_while_no_burst_runs();
    test_a_picture_keeps_the_frame_it_was_taken_from();
    test_pictures_keep_their_spacing_and_a_full_queue_drops_frames();
    test_the_burst_ends_on_time();
    test_a_failed_copy_writes_no_picture_and_is_counted();
    test_a_screen_larger_than_the_block_is_refused();
    test_a_screenshot_reads_the_display_through_one_copy();
    test_a_failed_screenshot_says_why_and_frees_its_memory();
    return test_finish("unit/vita_screen_pictures");
}
