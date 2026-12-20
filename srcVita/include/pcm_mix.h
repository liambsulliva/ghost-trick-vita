#ifndef PCM_MIX_H
#define PCM_MIX_H

#define PCM_MIX_GAIN_FULL 16384
#define PCM_MIX_GAIN_FINE_BITS 8

struct pcm_mix_gain {
    int left;
    int right;
    int left_step;
    int right_step;
};

struct pcm_mix_limiter {
    int gain;
};

void pcm_mix_add(int *into, const short *from, unsigned int sample_count);
void pcm_mix_add_with_gain(int *into, const short *from, unsigned int frame_count, struct pcm_mix_gain *gain);
void pcm_mix_limiter_begin(struct pcm_mix_limiter *limiter);
void pcm_mix_finish(short *into, const int *from, unsigned int frame_count, struct pcm_mix_limiter *limiter);

#endif
