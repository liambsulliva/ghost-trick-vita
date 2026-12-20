#include <stdio.h>
#include <string.h>
#include "fakes/fake_platform.h"
#include "fakes/fake_reader.h"
#include "read_ahead.h"
#include "test_support.h"
#include "texture_cache.h"

#define SCRIPT_COUNT 4
#define LINES_PER_SCRIPT 800
#define TIMELINE_TEXT_MAX (SCRIPT_COUNT * (LINES_PER_SCRIPT + 2) * 32)

static char timeline_text[TIMELINE_TEXT_MAX];

static int pending_path_mentions(const char *name)
{
    int index;

    for (index = 0; index < fake_reader_pending_count(); index++) {
        if (strstr(fake_reader_pending_path(index), name) != NULL) {
            return 1;
        }
    }
    return 0;
}

static void write_timeline(void)
{
    unsigned int length;
    int script;
    int line;

    length = 0;
    for (script = 0; script < SCRIPT_COUNT; script++) {
        unsigned int base_tick;

        base_tick = (unsigned int)script * 20000u;
        length = length + (unsigned int)snprintf(&timeline_text[length], TIMELINE_TEXT_MAX - length, "scene %u scene%d\n", base_tick, script);
        for (line = 0; line < LINES_PER_SCRIPT; line++) {
            length = length + (unsigned int)snprintf(&timeline_text[length], TIMELINE_TEXT_MAX - length, "art %u page_%d_%d\n", base_tick + 1000u + (unsigned int)line * 10u, script, line);
        }
    }
}

static void set_up(void)
{
    fake_files_reset();
    fake_reader_reset();
    fake_reader_hold_reads(1);
    texture_cache_init("assets/textures", TEXTURE_CACHE_DEFAULT_BUDGET_BYTES);
    read_ahead_clear();
    write_timeline();
    CHECK_INT(read_ahead_use_timeline(timeline_text, (unsigned int)strlen(timeline_text)), SCRIPT_COUNT);
}

static void test_the_last_script_of_a_long_chain_keeps_its_plan(void)
{
    set_up();
    read_ahead_note_mark("script_begun", "scene3", 0);
    CHECK(read_ahead_step(1000) > 0);
    CHECK(pending_path_mentions("page_3_0"));
}

static void test_a_new_script_reads_only_its_own_plan(void)
{
    set_up();
    read_ahead_note_mark("script_begun", "scene1", 0);
    read_ahead_note_mark("script_begun", "scene2", 5000);
    CHECK(read_ahead_step(6000) > 0);
    CHECK(pending_path_mentions("page_2_0"));
    CHECK(!pending_path_mentions("page_1_"));
}

static void test_a_script_with_no_plan_reads_nothing(void)
{
    set_up();
    read_ahead_note_mark("script_begun", "scene0", 0);
    read_ahead_note_mark("script_begun", "unplanned", 100);
    CHECK_INT(read_ahead_step(1100), 0);
}

int main(void)
{
    test_the_last_script_of_a_long_chain_keeps_its_plan();
    test_a_new_script_reads_only_its_own_plan();
    test_a_script_with_no_plan_reads_nothing();
    return test_finish("unit/read_ahead_every_script");
}
