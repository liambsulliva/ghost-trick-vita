#include "pcm_mix.h"
#include "test_support.h"

static void test_samples_add_up(void)
{
    short into[3] = { 100, -100, 0 };
    const short from[3] = { 23, -23, 5 };

    pcm_mix_add(into, from, 3);
    CHECK_INT(into[0], 123);
    CHECK_INT(into[1], -123);
    CHECK_INT(into[2], 5);
}

static void test_sums_saturate_instead_of_wrapping(void)
{
    short into[2] = { 32000, -32000 };
    const short from[2] = { 1000, -1000 };

    pcm_mix_add(into, from, 2);
    CHECK_INT(into[0], 32767);
    CHECK_INT(into[1], -32768);
}

static void test_only_the_given_count_changes(void)
{
    short into[2] = { 1, 1 };
    const short from[2] = { 1, 1 };

    pcm_mix_add(into, from, 1);
    CHECK_INT(into[0], 2);
    CHECK_INT(into[1], 1);
}

static void test_a_gain_scales_each_side_and_moves_every_frame(void)
{
    struct pcm_mix_gain gain = { PCM_MIX_GAIN_FULL << PCM_MIX_GAIN_FINE_BITS, 0, -(PCM_MIX_GAIN_FULL / 2) * (1 << PCM_MIX_GAIN_FINE_BITS), (PCM_MIX_GAIN_FULL * 2) * (1 << PCM_MIX_GAIN_FINE_BITS) };
    const short from[4] = { 1000, 1000, 1000, 1000 };
    short into[4] = { 0, 0, 5, 5 };

    pcm_mix_add_with_gain(into, from, 2, &gain);
    CHECK_INT(into[0], 1000);
    CHECK_INT(into[1], 0);
    CHECK_INT(into[2], 505);
    CHECK_INT(into[3], 2005);
    CHECK_INT(gain.left, 0);
}

static void test_the_loudest_side_saturates(void)
{
    struct pcm_mix_gain gain = { (PCM_MIX_GAIN_FULL * 2) << PCM_MIX_GAIN_FINE_BITS, (PCM_MIX_GAIN_FULL * 2) << PCM_MIX_GAIN_FINE_BITS, 0, 0 };
    const short from[2] = { 32767, -32768 };
    short into[2] = { 0, 0 };

    pcm_mix_add_with_gain(into, from, 1, &gain);
    CHECK_INT(into[0], 32767);
    CHECK_INT(into[1], -32768);
}

int main(void)
{
    test_a_gain_scales_each_side_and_moves_every_frame();
    test_the_loudest_side_saturates();
    test_samples_add_up();
    test_sums_saturate_instead_of_wrapping();
    test_only_the_given_count_changes();
    return test_finish("unit/pcm_mix");
}
