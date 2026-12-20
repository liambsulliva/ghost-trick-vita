#include "pcm_mix.h"
#include "test_support.h"

static void test_samples_add_up(void)
{
    int into[3] = { 100, -100, 0 };
    const short from[3] = { 23, -23, 5 };

    pcm_mix_add(into, from, 3);
    CHECK_INT(into[0], 123);
    CHECK_INT(into[1], -123);
    CHECK_INT(into[2], 5);
}

static void finish_frame(struct pcm_mix_limiter *limiter, int left, int right, short *out)
{
    const int from[2] = { left, right };

    pcm_mix_finish(out, from, 1, limiter);
}

static void test_a_later_voice_still_cancels_an_earlier_peak(void)
{
    struct pcm_mix_limiter limiter;
    int into[2] = { 30000, -30000 };
    const short loud[2] = { 30000, -30000 };
    const short opposite[2] = { -30000, 30000 };
    short out[2];

    pcm_mix_add(into, loud, 2);
    pcm_mix_add(into, opposite, 2);
    pcm_mix_limiter_begin(&limiter);
    pcm_mix_finish(out, into, 1, &limiter);
    CHECK_INT(out[0], 30000);
    CHECK_INT(out[1], -30000);
}

static void test_a_mix_that_fits_is_left_alone(void)
{
    struct pcm_mix_limiter limiter;
    short out[2];

    pcm_mix_limiter_begin(&limiter);
    finish_frame(&limiter, 32767, -32767, out);
    CHECK_INT(out[0], 32767);
    CHECK_INT(out[1], -32767);
    finish_frame(&limiter, 1, -12345, out);
    CHECK_INT(out[0], 1);
    CHECK_INT(out[1], -12345);
}

static void test_a_peak_turns_both_sides_down_and_keeps_their_balance(void)
{
    struct pcm_mix_limiter limiter;
    short out[2];

    pcm_mix_limiter_begin(&limiter);
    finish_frame(&limiter, 65534, -32767, out);
    CHECK(out[0] > 32700);
    CHECK(out[1] < -16350 && out[1] > -16400);
}

static void test_samples_after_a_peak_keep_their_shape(void)
{
    struct pcm_mix_limiter limiter;
    short first[2];
    short second[2];

    pcm_mix_limiter_begin(&limiter);
    finish_frame(&limiter, 65534, 0, first);
    finish_frame(&limiter, 50000, 0, first);
    finish_frame(&limiter, 40000, 0, second);
    CHECK(first[0] > 24900 && first[0] < 25100);
    CHECK(second[0] > 19900 && second[0] < 20100);
}

static void test_the_level_comes_back_after_a_peak(void)
{
    struct pcm_mix_limiter limiter;
    short out[2];
    int frame;

    pcm_mix_limiter_begin(&limiter);
    finish_frame(&limiter, 65534, 0, out);
    for (frame = 0; frame < 48000 / 2; frame++) {
        finish_frame(&limiter, 10000, 0, out);
    }
    CHECK_INT(out[0], 10000);
}

static void test_the_loudest_mix_never_wraps(void)
{
    struct pcm_mix_limiter limiter;
    short out[2];
    int frame;

    pcm_mix_limiter_begin(&limiter);
    for (frame = 0; frame < 100; frame++) {
        finish_frame(&limiter, 32767 * 16, -32768 * 16, out);
        CHECK(out[0] > 32000);
        CHECK(out[1] < -32000);
    }
}

static void test_only_the_given_count_changes(void)
{
    int into[2] = { 1, 1 };
    const short from[2] = { 1, 1 };

    pcm_mix_add(into, from, 1);
    CHECK_INT(into[0], 2);
    CHECK_INT(into[1], 1);
}

static void test_a_gain_scales_each_side_and_moves_every_frame(void)
{
    struct pcm_mix_gain gain = { PCM_MIX_GAIN_FULL << PCM_MIX_GAIN_FINE_BITS, 0, -(PCM_MIX_GAIN_FULL / 2) * (1 << PCM_MIX_GAIN_FINE_BITS), (PCM_MIX_GAIN_FULL * 2) * (1 << PCM_MIX_GAIN_FINE_BITS) };
    const short from[4] = { 1000, 1000, 1000, 1000 };
    int into[4] = { 0, 0, 5, 5 };

    pcm_mix_add_with_gain(into, from, 2, &gain);
    CHECK_INT(into[0], 1000);
    CHECK_INT(into[1], 0);
    CHECK_INT(into[2], 505);
    CHECK_INT(into[3], 2005);
    CHECK_INT(gain.left, 0);
}

int main(void)
{
    test_a_gain_scales_each_side_and_moves_every_frame();
    test_samples_add_up();
    test_a_later_voice_still_cancels_an_earlier_peak();
    test_a_mix_that_fits_is_left_alone();
    test_a_peak_turns_both_sides_down_and_keeps_their_balance();
    test_samples_after_a_peak_keep_their_shape();
    test_the_level_comes_back_after_a_peak();
    test_the_loudest_mix_never_wraps();
    test_only_the_given_count_changes();
    return test_finish("unit/pcm_mix");
}
