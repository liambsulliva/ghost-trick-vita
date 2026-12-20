#include "pcm_mix.h"

#define SAMPLE_MAX 32767
#define LIMITER_GAIN_BITS 15
#define LIMITER_GAIN_FULL (1 << LIMITER_GAIN_BITS)

void pcm_mix_add(int *into, const short *from, unsigned int sample_count)
{
    unsigned int index;

    for (index = 0; index < sample_count; index++) {
        into[index] = into[index] + from[index];
    }
}

static int scaled(short sample, int fine_gain)
{
    return sample * (fine_gain >> PCM_MIX_GAIN_FINE_BITS) / PCM_MIX_GAIN_FULL;
}

//* the gains carry PCM_MIX_GAIN_FINE_BITS more bits than a gain, so a slow fade still moves every frame
void pcm_mix_add_with_gain(int *into, const short *from, unsigned int frame_count, struct pcm_mix_gain *gain)
{
    unsigned int frame;

    for (frame = 0; frame < frame_count; frame++) {
        into[frame * 2] = into[frame * 2] + scaled(from[frame * 2], gain->left);
        into[frame * 2 + 1] = into[frame * 2 + 1] + scaled(from[frame * 2 + 1], gain->right);
        gain->left = gain->left + gain->left_step;
        gain->right = gain->right + gain->right_step;
    }
}

void pcm_mix_limiter_begin(struct pcm_mix_limiter *limiter)
{
    limiter->gain = LIMITER_GAIN_FULL;
}

static int size_of(int sample)
{
    return sample < 0 ? -sample : sample;
}

static short limited(int sample, int gain)
{
    return (short)((long long)sample * gain / LIMITER_GAIN_FULL);
}

//* the gain drops at once for a peak and climbs back one step a frame, about a third of a second from half to full
void pcm_mix_finish(short *into, const int *from, unsigned int frame_count, struct pcm_mix_limiter *limiter)
{
    unsigned int frame;
    int left;
    int right;
    int peak;
    int gain;

    for (frame = 0; frame < frame_count; frame++) {
        left = from[frame * 2];
        right = from[frame * 2 + 1];
        peak = size_of(left) > size_of(right) ? size_of(left) : size_of(right);
        gain = limiter->gain < LIMITER_GAIN_FULL ? limiter->gain + 1 : LIMITER_GAIN_FULL;
        if (peak > SAMPLE_MAX && (long long)peak * gain > (long long)SAMPLE_MAX * LIMITER_GAIN_FULL) {
            gain = (int)((long long)SAMPLE_MAX * LIMITER_GAIN_FULL / peak);
        }
        into[frame * 2] = limited(left, gain);
        into[frame * 2 + 1] = limited(right, gain);
        limiter->gain = gain;
    }
}
