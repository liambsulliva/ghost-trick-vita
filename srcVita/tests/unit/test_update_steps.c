#include "update_steps.h"
#include "fakes/fake_platform.h"
#include "fakes/fake_reader.h"
#include "test_support.h"
#include "texture_cache.h"

static void spend(enum update_step step, unsigned long long us)
{
    fake_clock_advance_us(us);
    update_steps_end(step);
}

static void test_each_step_keeps_its_own_time_until_the_next_update(void)
{
    char text[UPDATE_STEPS_TEXT_MAX];

    fake_clock_set_us(1000);
    fake_clock_set_tick_per_read_us(0);
    update_steps_begin();
    spend(UPDATE_STEP_INPUT, 1);
    spend(UPDATE_STEP_FILLS, 2);
    spend(UPDATE_STEP_TAKE, 30);
    spend(UPDATE_STEP_UPLOAD, 4);
    spend(UPDATE_STEP_TAKE, 3);
    spend(UPDATE_STEP_READS, 5);
    spend(UPDATE_STEP_MENUS, 6);
    spend(UPDATE_STEP_READ_AHEAD, 7);
    spend(UPDATE_STEP_TICKS, 8);
    spend(UPDATE_STEP_REST, 9);
    update_steps_format(text, sizeof(text));
    CHECK_HAS_TEXT(text, "input_us=1 fills_us=2 take_us=33 upload_us=4 reads_us=5 menus_us=6 read_ahead_us=7 ticks_us=8 rest_us=9");
    update_steps_begin();
    update_steps_format(text, sizeof(text));
    CHECK_HAS_TEXT(text, "take_us=0 ");
}

static void test_the_texture_step_charges_a_wait_before_it_to_fills(void)
{
    char text[UPDATE_STEPS_TEXT_MAX];

    update_steps_begin();
    fake_clock_advance_us(220000);
    texture_cache_upload_finished_reads(1);
    update_steps_format(text, sizeof(text));
    CHECK_HAS_TEXT(text, "input_us=0 fills_us=220000 take_us=0 ");
}

int main(void)
{
    fake_reader_reset();
    test_each_step_keeps_its_own_time_until_the_next_update();
    test_the_texture_step_charges_a_wait_before_it_to_fills();
    return test_finish("unit/update_steps");
}
