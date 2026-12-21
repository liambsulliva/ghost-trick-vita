#include <stdlib.h>
#include <string.h>
#include "fakes/fake_platform.h"
#include "held_memory.h"
#include "memory.h"
#include "test_support.h"

#define ONE_MIB (1024u * 1024u)
#define LOADS_IN_A_LONG_SESSION 20000
#define LARGEST_BAKED_CLIP_BYTES 3053824u

static void set_up(void)
{
    held_memory_forget();
    fake_memory_reset();
    CHECK(held_memory_reserve());
}

static void tear_down(void)
{
    held_memory_forget();
    CHECK_INT(fake_memory_blocks_in_use(), 0);
    fake_memory_reset();
}

static void test_large_files_load_when_the_general_heap_is_in_pieces(void)
{
    unsigned char *track;
    unsigned char *next_track;
    unsigned char *bundle;

    set_up();
    fake_memory_set_largest_block(64u * 1024u);
    track = held_memory_take(HELD_TRACK, 14323987u);
    next_track = held_memory_take(HELD_NEXT_TRACK, 14323987u);
    bundle = held_memory_take(HELD_SCRIPT_FILE, 1465856u);
    CHECK(track != NULL);
    CHECK(next_track != NULL && next_track != track);
    CHECK(bundle != NULL);
    CHECK(held_memory_take(HELD_TRACK, 4u * ONE_MIB) == NULL);
    held_memory_give_back(track);
    CHECK(held_memory_take(HELD_TRACK, 4u * ONE_MIB) == track);
    held_memory_give_back(track);
    held_memory_give_back(next_track);
    held_memory_give_back(bundle);
    tear_down();
}

static void test_a_file_too_large_for_its_block_comes_from_the_heap(void)
{
    unsigned char *track;

    set_up();
    track = held_memory_take(HELD_TRACK, HELD_TRACK_BYTES + 1u);
    CHECK(track != NULL);
    CHECK(held_memory_take(HELD_TRACK, 1) != track);
    held_memory_give_back(track);
    tear_down();
}

static void test_clips_never_overlap_and_a_long_clip_fits_after_hours_of_loads(void)
{
    unsigned char *clips[HELD_CLIP_MAX];
    unsigned int sizes[HELD_CLIP_MAX];
    int count;
    int load;
    int failures;

    set_up();
    srand(7);
    count = 0;
    failures = 0;
    for (load = 0; load < LOADS_IN_A_LONG_SESSION; load++) {
        unsigned int size;
        unsigned char *clip;

        size = load % 50 == 0 ? LARGEST_BAKED_CLIP_BYTES : 4096u + (unsigned int)rand() % 900000u;
        clip = held_memory_take_clip(size);
        while (clip == NULL && count > 0) {
            CHECK_INT(clips[0][0], clips[0][sizes[0] - 1]);
            held_memory_give_back_clip(clips[0]);
            count = count - 1;
            memmove(&clips[0], &clips[1], (size_t)count * sizeof(clips[0]));
            memmove(&sizes[0], &sizes[1], (size_t)count * sizeof(sizes[0]));
            clip = held_memory_take_clip(size);
        }
        if (clip == NULL) {
            failures = failures + 1;
            continue;
        }
        clip[0] = (unsigned char)load;
        clip[size - 1] = (unsigned char)load;
        clips[count] = clip;
        sizes[count] = size;
        count = count + 1;
    }
    CHECK_INT(failures, 0);
    tear_down();
}

int main(void)
{
    test_large_files_load_when_the_general_heap_is_in_pieces();
    test_a_file_too_large_for_its_block_comes_from_the_heap();
    test_clips_never_overlap_and_a_long_clip_fits_after_hours_of_loads();
    return test_finish("unit/held_memory");
}
