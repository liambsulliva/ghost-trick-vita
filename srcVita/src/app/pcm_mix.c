#include "pcm_mix.h"

#define SAMPLE_MAX 32767
#define SAMPLE_MIN -32768

static short clamped(int sum)
{
    if (sum > SAMPLE_MAX) {
        return SAMPLE_MAX;
    }
    return (short)(sum < SAMPLE_MIN ? SAMPLE_MIN : sum);
}

void pcm_mix_add(short *into, const short *from, unsigned int sample_count)
{
    unsigned int index;

    for (index = 0; index < sample_count; index++) {
        into[index] = clamped(into[index] + from[index]);
    }
}

static int scaled(short sample, int fine_gain)
{
    return sample * (fine_gain >> PCM_MIX_GAIN_FINE_BITS) / PCM_MIX_GAIN_FULL;
}

//* the gains carry PCM_MIX_GAIN_FINE_BITS more bits than a gain, so a slow fade still moves every frame
void pcm_mix_add_with_gain(short *into, const short *from, unsigned int frame_count, struct pcm_mix_gain *gain)
{
    unsigned int frame;

    for (frame = 0; frame < frame_count; frame++) {
        into[frame * 2] = clamped(into[frame * 2] + scaled(from[frame * 2], gain->left));
        into[frame * 2 + 1] = clamped(into[frame * 2 + 1] + scaled(from[frame * 2 + 1], gain->right));
        gain->left = gain->left + gain->left_step;
        gain->right = gain->right + gain->right_step;
    }
}
