#include <stdio.h>
#include <string.h>
#include <psp2/io/fcntl.h>
#include <psp2/kernel/threadmgr.h>
#include "clock.h"
#include "file.h"
#include "half_picture.h"
#include "memory.h"
#include "run_log.h"
#include "screen_burst.h"
#include "screen_copy.h"

#define BURST_FOLDER_NAME FILE_DATA_FOLDER "/captures/burst"
#define BURST_WINDOW_FILE BURST_FOLDER_NAME "/window.bin"
#define BURST_MAGIC "GTB3"
#define BURST_HEADER_SIZE 32u
#define BURST_NO_ROUTE_STEP 0xffffffffu
#define BURST_LARGEST_WIDTH (SCREEN_COPY_LARGEST_WIDTH / HALF_PICTURE_SOURCE_PIXELS)
#define BURST_LARGEST_HEIGHT (SCREEN_COPY_LARGEST_HEIGHT / HALF_PICTURE_SOURCE_PIXELS)
#define BURST_LARGEST_PICTURE (BURST_HEADER_SIZE + BURST_LARGEST_WIDTH * BURST_LARGEST_HEIGHT * HALF_PICTURE_BYTES_PER_PIXEL)
#define BURST_US_BETWEEN_FRAMES 200000ull
#define BURST_SHORTEST_US_BETWEEN_FRAMES 33000ull
#define US_PER_MS 1000ull
#define BURST_QUEUE_LENGTH 4u
#define BURST_WRITER_PRIORITY 0x10000100
#define BURST_WRITER_STACK 0x4000
#define BURST_FILE_MODE 0777
#define US_PER_SECOND 1000000ull

struct burst_frame {
    void *block;
    struct screen_copy screen;
    unsigned char header[BURST_HEADER_SIZE];
};

static struct burst_frame frames[BURST_QUEUE_LENGTH];
static unsigned char *picture;
static SceUID pictures_waiting;
static SceUID window_file;
static volatile unsigned int pictures_copied;
static volatile unsigned int pictures_written;
static volatile int window_should_close;
static volatile unsigned int longest_convert_us;
static int is_ready;
static int is_on;
static unsigned int session;
static unsigned int dropped;
static unsigned int failed;
static unsigned long long started_us;
static unsigned long long stops_at_us;
static unsigned long long last_copy_us;
static unsigned long long longest_copy_us;
static unsigned long long us_between_pictures = BURST_US_BETWEEN_FRAMES;
static unsigned int game_tick;
static unsigned int game_acted_route_step = BURST_NO_ROUTE_STEP;
static unsigned int game_ticks_since_route_action;

static void write_u32(unsigned char *bytes, unsigned int value)
{
    bytes[0] = (unsigned char)(value & 0xffu);
    bytes[1] = (unsigned char)((value >> 8) & 0xffu);
    bytes[2] = (unsigned char)((value >> 16) & 0xffu);
    bytes[3] = (unsigned char)(value >> 24);
}

static void write_picture(const struct burst_frame *frame)
{
    unsigned long long began_us;
    unsigned int convert_us;
    unsigned int width;
    unsigned int height;

    began_us = clock_now_us();
    width = frame->screen.width / HALF_PICTURE_SOURCE_PIXELS;
    height = frame->screen.height / HALF_PICTURE_SOURCE_PIXELS;
    memcpy(picture, frame->header, BURST_HEADER_SIZE);
    half_picture_from_rgba(&picture[BURST_HEADER_SIZE], frame->screen.pixels, frame->screen.stride, width, height);
    convert_us = (unsigned int)(clock_now_us() - began_us);
    if (convert_us > longest_convert_us) {
        longest_convert_us = convert_us;
    }
    sceIoWrite(window_file, picture, BURST_HEADER_SIZE + width * height * HALF_PICTURE_BYTES_PER_PIXEL);
}

static int write_waiting_pictures(SceSize argument_size, void *arguments)
{
    (void)argument_size;
    (void)arguments;
    for (;;) {
        sceKernelWaitSema(pictures_waiting, 1, NULL);
        if (pictures_written != pictures_copied) {
            write_picture(&frames[pictures_written % BURST_QUEUE_LENGTH]);
            pictures_written = pictures_written + 1;
        } else if (window_should_close) {
            sceIoClose(window_file);
            window_file = -1;
            window_should_close = 0;
        }
    }
    return 0;
}

static int get_ready(void)
{
    SceUID writer;
    unsigned int index;

    if (is_ready) {
        return 1;
    }
    file_make_folder(BURST_FOLDER_NAME);
    for (index = 0; index < BURST_QUEUE_LENGTH; index++) {
        if (frames[index].block == NULL) {
            frames[index].block = mem_alloc(SCREEN_COPY_BLOCK_BYTES);
        }
        if (frames[index].block == NULL) {
            run_log_write("burst not_ready reason=out_of_memory picture=%u bytes=%u", index, SCREEN_COPY_BLOCK_BYTES);
            return 0;
        }
    }
    if (picture == NULL) {
        picture = mem_alloc(BURST_LARGEST_PICTURE);
    }
    if (picture == NULL) {
        run_log_write("burst not_ready reason=out_of_memory bytes=%u", BURST_LARGEST_PICTURE);
        return 0;
    }
    if (pictures_waiting <= 0) {
        pictures_waiting = sceKernelCreateSema("burst_waiting", 0, 0, BURST_QUEUE_LENGTH + 1, NULL);
    }
    if (pictures_waiting < 0) {
        run_log_write("burst not_ready reason=semaphore code=%d", pictures_waiting);
        return 0;
    }
    writer = sceKernelCreateThread("burst_writer", write_waiting_pictures, BURST_WRITER_PRIORITY, BURST_WRITER_STACK, 0, SCE_KERNEL_CPU_MASK_USER_1, NULL);
    if (writer < 0 || sceKernelStartThread(writer, 0, NULL) < 0) {
        run_log_write("burst not_ready reason=writer code=%d", writer);
        return 0;
    }
    is_ready = 1;
    return 1;
}

void screen_burst_note_game_time(unsigned int tick, int acted_route_step, unsigned int route_action_began_at)
{
    game_tick = tick;
    game_acted_route_step = acted_route_step < 0 ? BURST_NO_ROUTE_STEP : (unsigned int)acted_route_step;
    game_ticks_since_route_action = acted_route_step < 0 || tick < route_action_began_at ? 0u : tick - route_action_began_at;
}

void screen_burst_reserve_memory(void)
{
    run_log_write("burst reserved ok=%d", get_ready());
}

static void stop_burst(void)
{
    if (is_on) {
        run_log_write("burst off pictures=%u dropped=%u failed=%u longest_copy_us=%llu longest_convert_us=%u", pictures_copied, dropped, failed, longest_copy_us, longest_convert_us);
        window_should_close = 1;
        sceKernelSignalSema(pictures_waiting, 1);
    }
    is_on = 0;
}

void screen_burst_run_for_seconds(int seconds, int ms_between_pictures)
{
    if (seconds <= 0) {
        stop_burst();
        return;
    }
    us_between_pictures = BURST_US_BETWEEN_FRAMES;
    if (ms_between_pictures > 0) {
        us_between_pictures = (unsigned long long)ms_between_pictures * US_PER_MS;
    }
    if (us_between_pictures < BURST_SHORTEST_US_BETWEEN_FRAMES) {
        us_between_pictures = BURST_SHORTEST_US_BETWEEN_FRAMES;
    }
    if (is_on) {
        stops_at_us = clock_now_us() + (unsigned long long)seconds * US_PER_SECOND;
        return;
    }
    if (!get_ready()) {
        run_log_write("burst refused");
        return;
    }
    while (window_should_close || pictures_written != pictures_copied) {
        sceKernelDelayThread(1000);
    }
    window_file = sceIoOpen(BURST_WINDOW_FILE, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, BURST_FILE_MODE);
    if (window_file < 0) {
        run_log_write("burst refused open=%d", window_file);
        return;
    }
    pictures_copied = 0;
    pictures_written = 0;
    dropped = 0;
    failed = 0;
    longest_copy_us = 0;
    longest_convert_us = 0;
    started_us = clock_now_us();
    stops_at_us = started_us + (unsigned long long)seconds * US_PER_SECOND;
    last_copy_us = 0;
    session = (unsigned int)started_us;
    is_on = 1;
    run_log_write("burst on session=%u us_between=%llu", session, us_between_pictures);
}

int screen_burst_note_frame_and_say_if_it_ended(void)
{
    struct burst_frame *frame;
    unsigned long long now_us;
    unsigned long long copy_us;
    unsigned int width;
    unsigned int height;

    if (!is_on) {
        return 0;
    }
    now_us = clock_now_us();
    if (now_us >= stops_at_us) {
        stop_burst();
        return 1;
    }
    if (last_copy_us != 0 && now_us - last_copy_us < us_between_pictures) {
        return 0;
    }
    if (pictures_copied - pictures_written >= BURST_QUEUE_LENGTH) {
        dropped = dropped + 1;
        return 0;
    }
    frame = &frames[pictures_copied % BURST_QUEUE_LENGTH];
    if (screen_copy_displayed(frame->block, &frame->screen) != SCREEN_COPY_OK) {
        failed = failed + 1;
        return 0;
    }
    last_copy_us = now_us;
    width = frame->screen.width / HALF_PICTURE_SOURCE_PIXELS;
    height = frame->screen.height / HALF_PICTURE_SOURCE_PIXELS;
    memcpy(frame->header, BURST_MAGIC, 4);
    write_u32(&frame->header[4], session);
    write_u32(&frame->header[8], pictures_copied);
    write_u32(&frame->header[12], (unsigned int)((now_us - started_us) / 1000ull));
    write_u32(&frame->header[16], width | (height << 16));
    write_u32(&frame->header[20], game_tick);
    write_u32(&frame->header[24], game_acted_route_step);
    write_u32(&frame->header[28], game_ticks_since_route_action);
    pictures_copied = pictures_copied + 1;
    sceKernelSignalSema(pictures_waiting, 1);
    copy_us = clock_now_us() - now_us;
    if (copy_us > longest_copy_us) {
        longest_copy_us = copy_us;
    }
    return 0;
}
