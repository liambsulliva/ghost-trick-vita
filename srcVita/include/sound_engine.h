#ifndef SOUND_ENGINE_H
#define SOUND_ENGINE_H

#define SOUND_RATE 44100
#define SOUND_GRAIN_FRAMES 512
#define SOUND_VOICE_MAX 8
#define SOUND_CLIP_MAX 128
#define SOUND_START_QUEUE_MAX 16

#define SOUND_VOLUME_FULL 256

struct sound_request {
    const char *name;
    const char *loop_tag;
    int volume;
    int pan;
    int fade_in_ticks;
};

void sound_engine_init(const char *sound_folder);
void sound_request_prepare(const char *name);
void sound_request_prepare_first(const char *name);
int sound_is_prepared(const char *name);
int sound_prepare_is_done(void);
void sound_request_play(const char *name);
unsigned int sound_request_start(const struct sound_request *request);
void sound_request_place(unsigned int id, int volume, int pan);
void sound_request_mute(unsigned int id, int is_muted);
int sound_is_live(unsigned int id);
void sound_request_stop_loop(const char *loop_tag, int fade_ticks);
void sound_request_stop_clip(const char *clip_name);
void sound_request_fade_out(int fade_ticks);
void sound_request_stop(void);
void sound_shutdown(void);

#endif
