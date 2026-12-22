#include "soul_cloud.h"
#include "test_support.h"

#define TICKS_FOR_A_PARTICLE_TO_LIVE_OUT 30
#define SOUL_X 100.0f
#define SOUL_Y 80.0f
#define LONGEST_RISE_DS_PIXELS 46.0f
#define LOWEST_START_DS_PIXELS 4.0f
#define WIDEST_SWAY_DS_PIXELS 12.0f
#define LARGEST_SIZE_DS_PIXELS 19.1f

static void test_an_off_cloud_shows_nothing(void)
{
    struct soul_cloud cloud;
    struct soul_cloud_particle particles[SOUL_CLOUD_PARTICLES];
    int tick;

    soul_cloud_reset(&cloud);
    for (tick = 0; tick < 10; tick++) {
        soul_cloud_step_at(&cloud, SOUL_X, SOUL_Y);
    }
    CHECK(soul_cloud_particles(&cloud, particles) == 0);
}

static void test_the_cloud_rises_from_the_soul_and_stays_within_native_reach(void)
{
    struct soul_cloud cloud;
    struct soul_cloud_particle particles[SOUL_CLOUD_PARTICLES];
    int tick;
    int count;
    int index;
    int rose;

    soul_cloud_reset(&cloud);
    soul_cloud_set_on(&cloud, 1);
    rose = 0;
    for (tick = 0; tick < 120; tick++) {
        soul_cloud_step_at(&cloud, SOUL_X, SOUL_Y);
        count = soul_cloud_particles(&cloud, particles);
        for (index = 0; index < count; index++) {
            CHECK(particles[index].y <= SOUL_Y + LOWEST_START_DS_PIXELS);
            CHECK(particles[index].y >= SOUL_Y - LONGEST_RISE_DS_PIXELS);
            CHECK(particles[index].x >= SOUL_X - WIDEST_SWAY_DS_PIXELS && particles[index].x <= SOUL_X + WIDEST_SWAY_DS_PIXELS);
            CHECK(particles[index].size > 0.0f && particles[index].size <= LARGEST_SIZE_DS_PIXELS);
            if (particles[index].y < SOUL_Y - 10.0f) {
                rose = 1;
            }
        }
    }
    CHECK(soul_cloud_particles(&cloud, particles) > SOUL_CLOUD_PARTICLES / 2);
    CHECK(rose);
}

static void test_a_cloud_turned_off_dies_out(void)
{
    struct soul_cloud cloud;
    struct soul_cloud_particle particles[SOUL_CLOUD_PARTICLES];
    int tick;

    soul_cloud_reset(&cloud);
    soul_cloud_set_on(&cloud, 1);
    for (tick = 0; tick < 60; tick++) {
        soul_cloud_step_at(&cloud, SOUL_X, SOUL_Y);
    }
    soul_cloud_set_on(&cloud, 0);
    for (tick = 0; tick < TICKS_FOR_A_PARTICLE_TO_LIVE_OUT; tick++) {
        soul_cloud_step_at(&cloud, SOUL_X, SOUL_Y);
    }
    CHECK(soul_cloud_particles(&cloud, particles) == 0);
}

#define LINE_LENGTH 84.0f

static void lay_a_line(struct soul_chain *chain, float trail_length)
{
    int joint;

    for (joint = 0; joint < SOUL_CHAIN_POINTS; joint++) {
        chain->x[joint] = SOUL_X + LINE_LENGTH * (float)joint / (float)SOUL_CHAIN_TIP;
        chain->y[joint] = SOUL_Y;
        chain->trail_x[joint] = SOUL_X + trail_length * (float)joint / (float)SOUL_CHAIN_TIP;
        chain->trail_y[joint] = SOUL_Y;
    }
}

static void test_the_flame_lies_along_the_line_and_its_old_discs_stay(void)
{
    struct soul_cloud cloud;
    struct soul_cloud_particle particles[SOUL_CLOUD_PARTICLES];
    struct soul_chain chain;
    struct soul_cloud_line line = { chain.x, chain.y, chain.trail_x, chain.trail_y, SOUL_CHAIN_POINTS };
    int tenth_has_a_disc[10] = { 0 };
    int tick;
    int index;

    soul_cloud_reset(&cloud);
    soul_cloud_set_on(&cloud, 1);
    lay_a_line(&chain, LINE_LENGTH);
    for (tick = 0; tick < 60; tick++) {
        soul_cloud_step(&cloud, &line);
        for (index = soul_cloud_particles(&cloud, particles) - 1; index >= 0; index--) {
            float along;

            along = (particles[index].x - SOUL_X) / LINE_LENGTH;
            CHECK(along > -0.15f && along < 1.3f);
            if (along >= 0.0f && along < 1.0f) {
                tenth_has_a_disc[(int)(along * 10.0f)] = 1;
            }
        }
    }
    for (index = 0; index < 10; index++) {
        CHECK_INT(tenth_has_a_disc[index], 1);
    }
    for (index = 0; index < SOUL_CHAIN_POINTS; index++) {
        chain.x[index] = chain.trail_x[index] = SOUL_X + 400.0f;
    }
    soul_cloud_step(&cloud, &line);
    CHECK(particles[0].x < SOUL_X + 200.0f);
    for (index = soul_cloud_particles(&cloud, particles) - 1, tick = 0; index >= 0; index--) {
        tick = tick + (particles[index].x < SOUL_X + 200.0f);
    }
    CHECK(tick > SOUL_CLOUD_PARTICLES / 2);
}

static void test_a_disc_starts_from_the_joint_that_trails(void)
{
    struct soul_cloud cloud;
    struct soul_cloud_particle particles[SOUL_CLOUD_PARTICLES];
    struct soul_chain chain;
    struct soul_cloud_line line = { chain.x, chain.y, chain.trail_x, chain.trail_y, SOUL_CHAIN_POINTS };
    int index;

    soul_cloud_reset(&cloud);
    soul_cloud_set_on(&cloud, 1);
    lay_a_line(&chain, 0.0f);
    for (index = 0; index < 60; index++) {
        soul_cloud_step(&cloud, &line);
    }
    for (index = soul_cloud_particles(&cloud, particles) - 1; index >= 0; index--) {
        CHECK(particles[index].x < SOUL_X + 2.0f * LINE_LENGTH / (float)SOUL_CHAIN_TIP + WIDEST_SWAY_DS_PIXELS);
    }
}

int main(void)
{
    test_an_off_cloud_shows_nothing();
    test_the_cloud_rises_from_the_soul_and_stays_within_native_reach();
    test_a_cloud_turned_off_dies_out();
    test_the_flame_lies_along_the_line_and_its_old_discs_stay();
    test_a_disc_starts_from_the_joint_that_trails();
    return test_finish("unit/soul_cloud");
}
