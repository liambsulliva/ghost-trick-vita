#ifndef AUDIO_TIMELINE_H
#define AUDIO_TIMELINE_H

struct audio_timeline_moment {
    unsigned long long now_us;
    unsigned int tick;
    const char *script_name;
    int is_counting;
};

struct audio_timeline_moment audio_timeline_now(void);
void audio_timeline_use_one_song_buffer(int is_on);
void audio_timeline_step(void);
void audio_timeline_print_totals(void);

#endif
