#include "held_memory.h"
#include "memory.h"
#include "read_buffer.h"
#include "test_support.h"
#include "texture_cache.h"

static void test_the_heap_grows_by_the_reserved_read_block_and_keeps_its_general_room(void)
{
    CHECK(MEMORY_HEAP_BYTES >= MEMORY_GENERAL_HEAP_BYTES + READ_BUFFER_RESERVED_BYTES - 64u + HELD_TRACK_BYTES);
    CHECK(MEMORY_GENERAL_HEAP_BYTES >= 112u * 1024u * 1024u);
}

static void test_the_second_song_leaves_the_picture_budget_alone(void)
{
    static const unsigned int free_bytes_with_one_song = 76073808u + 169292944u;

    CHECK_INT(texture_cache_budget_for_free_memory(free_bytes_with_one_song - MEMORY_NEXT_TRACK_BYTES), 148897760);
}

int main(void)
{
    test_the_second_song_leaves_the_picture_budget_alone();
    test_the_heap_grows_by_the_reserved_read_block_and_keeps_its_general_room();
    return test_finish("unit/memory_plan");
}
