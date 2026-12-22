#include "fate_meter.h"
#include "test_support.h"

static void test_one_level_fills_up_in_native_s_ticks(void)
{
    static const struct {
        int from;
        int to;
        int moves_from;
        int moves_until;
        int ticks;
    } rises[] = { { 1, 2, 35, 115, 151 }, { 2, 3, 60, 140, 176 }, { 3, 4, 35, 115, 151 }, { 4, 5, 35, 100, 151 } };
    static const int firsts[] = { 0x00, 0x18, 0x2f, 0x47, 0x5c };
    unsigned int index;

    for (index = 0; index < sizeof(rises) / sizeof(rises[0]); index++) {
        int tick;
        int from;
        int to;

        from = rises[index].from;
        to = rises[index].to;
        CHECK_INT(fate_meter_ticks(from, to), rises[index].ticks);
        CHECK_INT(fate_meter_look_at(from, to, 0).movie_frame, firsts[from - 1]);
        for (tick = 0; tick < rises[index].moves_from; tick++) {
            CHECK(fate_meter_look_at(from, to, tick).movie_frame < firsts[from]);
        }
        for (tick = rises[index].moves_from; tick <= rises[index].moves_until; tick++) {
            CHECK_INT(fate_meter_look_at(from, to, tick).movie_frame, firsts[to - 1] - 1 - (rises[index].moves_until - tick + 4) / 5);
        }
        for (tick = rises[index].moves_until + 5; tick < rises[index].ticks; tick++) {
            CHECK(fate_meter_look_at(from, to, tick).movie_frame >= firsts[to - 1]);
        }
    }
}

static void test_the_glass_fades_in_and_out_over_32_ticks(void)
{
    CHECK(fate_meter_look_at(1, 2, -1).alpha == 0.0f);
    CHECK(fate_meter_look_at(1, 2, 0).alpha == 0.0f);
    CHECK(fate_meter_look_at(1, 2, 8).alpha == 0.25f);
    CHECK(fate_meter_look_at(1, 2, 32).alpha == 1.0f);
    CHECK(fate_meter_look_at(1, 2, 118).alpha == 1.0f);
    CHECK(fate_meter_look_at(1, 2, 134).alpha == 0.5f);
    CHECK(fate_meter_look_at(1, 2, 150).alpha == 0.0f);
    CHECK(fate_meter_look_at(2, 3, 143).alpha == 1.0f);
}

static void test_a_level_that_does_not_rise_only_loops(void)
{
    int level;
    int tick;

    for (level = 1; level <= 5; level++) {
        CHECK_INT(fate_meter_ticks(level, level), 151);
        CHECK_INT(fate_meter_ticks(5, level), 151);
        for (tick = 0; tick < 151; tick++) {
            CHECK_INT(fate_meter_look_at(5, level, tick).movie_frame, fate_meter_look_at(level, level, tick).movie_frame);
        }
    }
    CHECK_INT(fate_meter_look_at(1, 1, 34).movie_frame, 6);
    CHECK_INT(fate_meter_look_at(1, 1, 35).movie_frame, 0);
}

static void test_several_levels_run_on_without_a_pause(void)
{
    CHECK(fate_meter_ticks(1, 5) > fate_meter_ticks(1, 3));
    CHECK(fate_meter_ticks(1, 3) > fate_meter_ticks(1, 2));
    CHECK_INT(fate_meter_look_at(1, 3, 114).movie_frame, 0x16);
    CHECK_INT(fate_meter_look_at(1, 3, 115).movie_frame, 0x1f);
    CHECK(fate_meter_look_at(0, 5, fate_meter_ticks(0, 5) - 2).movie_frame >= 0x5c);
    CHECK_INT(fate_meter_ticks(0, 9), fate_meter_ticks(1, 5));
}

int main(void)
{
    test_one_level_fills_up_in_native_s_ticks();
    test_the_glass_fades_in_and_out_over_32_ticks();
    test_a_level_that_does_not_rise_only_loops();
    test_several_levels_run_on_without_a_pause();
    return test_finish("unit/fate_meter");
}
