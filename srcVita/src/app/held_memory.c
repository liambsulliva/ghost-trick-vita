#include <stddef.h>
#include "file.h"
#include "held_memory.h"
#include "memory.h"
#include "run_log.h"

#define CLIP_ALIGN_BYTES 64u

struct fixed_block {
    unsigned char *data;
    unsigned int size;
    volatile int is_taken;
};

struct clip_span {
    unsigned int start;
    unsigned int size;
};

static struct fixed_block blocks[HELD_BLOCK_COUNT] = {
    [HELD_TRACK] = { NULL, HELD_TRACK_BYTES, 0 },
    [HELD_NEXT_TRACK] = { NULL, HELD_TRACK_BYTES, 0 },
    [HELD_SOUND_FILE] = { NULL, HELD_SOUND_FILE_BYTES, 0 },
    [HELD_SCRIPT_FILE] = { NULL, HELD_SCRIPT_FILE_BYTES, 0 }
};

static unsigned char *clips_data;
static struct clip_span clip_spans[HELD_CLIP_MAX];
static int clip_span_count;

int held_memory_reserve(void)
{
    int index;
    int has_all;

    has_all = 1;
    for (index = 0; index < HELD_BLOCK_COUNT; index++) {
        if (blocks[index].data == NULL) {
            blocks[index].data = mem_alloc(blocks[index].size);
            blocks[index].is_taken = 0;
        }
        has_all = has_all && blocks[index].data != NULL;
    }
    if (clips_data == NULL) {
        clips_data = mem_alloc(HELD_CLIPS_BYTES);
        clip_span_count = 0;
    }
    return has_all && clips_data != NULL;
}

void held_memory_forget(void)
{
    int index;

    for (index = 0; index < HELD_BLOCK_COUNT; index++) {
        mem_free(blocks[index].data);
        blocks[index].data = NULL;
        blocks[index].is_taken = 0;
    }
    mem_free(clips_data);
    clips_data = NULL;
    clip_span_count = 0;
}

unsigned char *held_memory_take(enum held_block block, unsigned int size)
{
    struct fixed_block *fixed;

    fixed = &blocks[block];
    if (fixed->data != NULL && size <= fixed->size && __sync_bool_compare_and_swap(&fixed->is_taken, 0, 1)) {
        return fixed->data;
    }
    if (fixed->data != NULL) {
        run_log_write("memory held_block_missed block=%d bytes=%u block_bytes=%u taken=%d", (int)block, size, fixed->size, fixed->is_taken);
    }
    return mem_alloc(size);
}

void held_memory_give_back(unsigned char *data)
{
    int index;

    for (index = 0; data != NULL && index < HELD_BLOCK_COUNT; index++) {
        if (blocks[index].data == data) {
            __sync_synchronize();
            blocks[index].is_taken = 0;
            return;
        }
    }
    mem_free(data);
}

static unsigned char *make_held_buffer(void *context, unsigned int size)
{
    return held_memory_take(*(const enum held_block *)context, size);
}

static void give_back_held_buffer(void *context, unsigned char *buffer)
{
    (void)context;
    held_memory_give_back(buffer);
}

int held_memory_read_file(enum held_block block, const char *path, unsigned char **data, unsigned int *size)
{
    struct file_buffers buffers;
    unsigned long long open_us;

    buffers.make = make_held_buffer;
    buffers.give_back = give_back_held_buffer;
    buffers.context = &block;
    return file_read_whole_into(path, &buffers, data, size, &open_us);
}

static void insert_span(int index, unsigned int start, unsigned int size)
{
    int moved;

    for (moved = clip_span_count; moved > index; moved--) {
        clip_spans[moved] = clip_spans[moved - 1];
    }
    clip_spans[index].start = start;
    clip_spans[index].size = size;
    clip_span_count = clip_span_count + 1;
}

// best fit, so long clips keep finding long gaps
void *held_memory_take_clip(unsigned int size)
{
    unsigned int rounded;
    unsigned int gap_start;
    unsigned int best_start;
    unsigned int best_gap;
    int best_index;
    int index;

    if (clips_data == NULL) {
        return mem_alloc(size);
    }
    if (size == 0 || size > HELD_CLIPS_BYTES || clip_span_count >= HELD_CLIP_MAX) {
        return NULL;
    }
    rounded = (size + CLIP_ALIGN_BYTES - 1u) / CLIP_ALIGN_BYTES * CLIP_ALIGN_BYTES;
    best_index = -1;
    best_start = 0;
    best_gap = 0;
    gap_start = 0;
    for (index = 0; index <= clip_span_count; index++) {
        unsigned int gap_end;

        gap_end = index < clip_span_count ? clip_spans[index].start : HELD_CLIPS_BYTES;
        if (gap_end - gap_start >= rounded && (best_index < 0 || gap_end - gap_start < best_gap)) {
            best_index = index;
            best_start = gap_start;
            best_gap = gap_end - gap_start;
        }
        if (index < clip_span_count) {
            gap_start = clip_spans[index].start + clip_spans[index].size;
        }
    }
    if (best_index < 0) {
        return NULL;
    }
    insert_span(best_index, best_start, rounded);
    return clips_data + best_start;
}

void held_memory_give_back_clip(void *clip)
{
    int index;

    if (clip == NULL || clips_data == NULL) {
        mem_free(clip);
        return;
    }
    for (index = 0; index < clip_span_count; index++) {
        if (clips_data + clip_spans[index].start == (unsigned char *)clip) {
            clip_span_count = clip_span_count - 1;
            for (; index < clip_span_count; index++) {
                clip_spans[index] = clip_spans[index + 1];
            }
            return;
        }
    }
}
