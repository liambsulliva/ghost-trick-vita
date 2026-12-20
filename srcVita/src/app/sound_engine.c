#include <stdio.h>
#include <string.h>
#include "asset_name.h"
#include "audio_port.h"
#include "audio_volume.h"
#include "audio_thread.h"
#include "clock.h"
#include "file.h"
#include "file_path.h"
#include "loop_file.h"
#include "memory.h"
#include "pcm_mix.h"
#include "pcm_ramp.h"
#include "playback_speed.h"
#include "run_log.h"
#include "sound_engine.h"
#include "vorbis_stream.h"

#define SAMPLES_PER_FRAME 2
#define SOUND_LEAST_FRAMES_WHEN_SPED_UP 4800u
#define BYTES_PER_FRAME (SAMPLES_PER_FRAME * (unsigned int)sizeof(short))
#define GRAIN_US 11610LL
#define LATE_SLACK_US 2000LL
#define WINDOW_GRAINS 88
#define IDLE_SLEEP_US 5000
#define QUIT_WAIT_US 500000
#define LOADER_QUIT_WAIT_US 3000000
#define DECODE_CHUNK_FRAMES 4096u
#define LOG_NO_FRAMES "sound decoder_failed name=%s error=no_frames"
#define LOG_FOR_TOOLS_SOUND_THREAD "sound thread priority=%d mask=0x%08x cpu=%d arm_mhz=%d fpscr=0x%08x"
#define LOG_FOR_TOOLS_SOUND_PORT "sound port result=0x%08x rate=%d grain=%d mode=%d adopt=%d"
#define LOG_FOR_TOOLS_SOUND_LOADED "sound loaded name=%s bytes=%u frames=%u channels=%u rate=%u read_us=%llu decode_us=%llu"
#define LOG_FOR_TOOLS_SOUND_STARTED "sound started name=%s voice=%d at=%llu waited_us=%llu"
#define LOG_FOR_TOOLS_SOUND_DROPPED "sound dropped name=%s reason=%s"
#define LOG_FOR_TOOLS_SOUND_WINDOW "sound window index=%u at=%llu grains=%u wall_us=%llu late=%u voices_max=%d started=%u dropped=%u mix_us_max=%llu block_us_max=%llu gap_us_max=%llu period_us_max=%llu"
#define LOG_FOR_TOOLS_SOUND_STOPPED "sound stopped reason=%s submitted=%llu grains=%u late=%u"

#define SOUND_PCM_BUDGET_BYTES (32ull * 1024ull * 1024ull)

struct sound_start {
    char name[ASSET_NAME_MAX];
    char loop_tag[ASSET_NAME_MAX];
    unsigned long long requested_us;
    int stops_asked_before;
};

struct sound_mailbox {
    char clip_names[SOUND_CLIP_MAX][ASSET_NAME_MAX];
    int clips_asked;
    int clips_handled;
    struct sound_start starts[SOUND_START_QUEUE_MAX];
    int start_count;
    char loop_stops[SOUND_START_QUEUE_MAX][ASSET_NAME_MAX];
    int loop_stop_count;
    int stop_was_asked;
    int port_is_wanted;
    int should_shut_down;
};

struct sound_requests {
    struct sound_start starts[SOUND_START_QUEUE_MAX];
    int start_count;
    char loop_stops[SOUND_START_QUEUE_MAX][ASSET_NAME_MAX];
    int loop_stop_count;
    int clips_are_waiting;
    int stop_was_asked;
    int port_is_wanted;
    int should_shut_down;
};

enum clip_state {
    CLIP_EMPTY,
    CLIP_WANTED,
    CLIP_LOADING,
    CLIP_READY,
    CLIP_FAILED
};

struct sound_clip {
    char name[ASSET_NAME_MAX];
    enum clip_state state;
    int voices_on_it;
    short *frames;
    unsigned int frames_held;
    unsigned int frames_ready;
    unsigned int frames_promised;
    unsigned int loop_start;
    unsigned int loop_last;
    int has_loop_points;
    unsigned long long last_used_us;
};

struct sound_voice {
    struct sound_clip *clip;
    unsigned long long requested_us;
    int has_started;
    unsigned int next_frame;
    unsigned int end_frame;
    char loop_tag[ASSET_NAME_MAX];
};

struct sound_totals {
    unsigned long long frames_submitted;
    unsigned long long started_us;
    unsigned long long last_submit_ended_us;
    long long last_stretch_us;
    unsigned int grains_submitted;
    unsigned int late;
};

struct window_totals {
    unsigned int index;
    unsigned long long first_frame;
    unsigned int grains;
    int voices_max;
    unsigned int started;
    unsigned int dropped;
    unsigned long long mix_us_max;
    unsigned long long block_us_max;
    unsigned long long gap_us_max;
    unsigned long long period_us_max;
};

static char folder[FILE_PATH_MAX];
static int worker_is_running;

static struct sound_mailbox mailbox;

static struct vorbis_stream stream;
static struct sound_clip clips[SOUND_CLIP_MAX];
static int prepare_requests_left_out;
static int loader_should_stop;
static unsigned long long clip_bytes_total;
static struct sound_voice voices[SOUND_VOICE_MAX];
static struct sound_totals totals;
static struct window_totals window;
static short grain[SOUND_GRAIN_FRAMES * SAMPLES_PER_FRAME] __attribute__((aligned(AUDIO_PORT_BUFFER_ALIGNMENT)));
static int port_is_open;
static int port_has_failed;
static int thread_line_is_written;

static int sound_engine_step(void);
static int sound_loader_step(void);

static enum clip_state state_of(const struct sound_clip *clip)
{
    return __atomic_load_n(&clip->state, __ATOMIC_ACQUIRE);
}

static void set_state(struct sound_clip *clip, enum clip_state state)
{
    __atomic_store_n(&clip->state, state, __ATOMIC_RELEASE);
}

static int voices_on(const struct sound_clip *clip)
{
    return __atomic_load_n(&clip->voices_on_it, __ATOMIC_ACQUIRE);
}

static unsigned int frames_ready_in(const struct sound_clip *clip)
{
    return __atomic_load_n(&clip->frames_ready, __ATOMIC_ACQUIRE);
}

static int loader_is_asked_to_stop(void)
{
    return __atomic_load_n(&loader_should_stop, __ATOMIC_ACQUIRE);
}

static void stop_the_loader(void)
{
    __atomic_store_n(&loader_should_stop, 1, __ATOMIC_RELEASE);
    audio_thread_wait_for_end(AUDIO_THREAD_SOUND_LOADER, LOADER_QUIT_WAIT_US);
}

void sound_engine_init(const char *sound_folder)
{
    int result;

    snprintf(folder, sizeof(folder), "%s", sound_folder);
    memset(&mailbox, 0, sizeof(mailbox));
    memset(voices, 0, sizeof(voices));
    prepare_requests_left_out = 0;
    memset(clips, 0, sizeof(clips));
    clip_bytes_total = 0;
    loader_should_stop = 0;
    port_is_open = 0;
    port_has_failed = 0;
    thread_line_is_written = 0;
    result = audio_thread_start(AUDIO_THREAD_SOUND_LOADER, sound_loader_step);
    if (result >= 0) {
        result = audio_thread_start(AUDIO_THREAD_SOUND, sound_engine_step);
        if (result < 0) {
            stop_the_loader();
        }
    }
    worker_is_running = result >= 0;
    if (!worker_is_running) {
        run_log_write("sound thread_failed code=0x%08x", (unsigned int)result);
    }
}

void sound_request_prepare(const char *name)
{
    int index;
    int is_known;
    int is_full;

    is_known = 0;
    audio_mailbox_lock();
    for (index = 0; index < mailbox.clips_asked; index++) {
        if (strcmp(mailbox.clip_names[index], name) == 0) {
            is_known = 1;
        }
    }
    is_full = !is_known && mailbox.clips_asked >= SOUND_CLIP_MAX;
    if (!is_known && !is_full) {
        snprintf(mailbox.clip_names[mailbox.clips_asked], ASSET_NAME_MAX, "%s", name);
        mailbox.clips_asked = mailbox.clips_asked + 1;
    }
    mailbox.port_is_wanted = 1;
    audio_mailbox_unlock();
    if (is_full) {
        if (prepare_requests_left_out == 0) {
            run_log_write("sound prepare_list_full kept=%d first_left_out=%s", SOUND_CLIP_MAX, name);
        }
        prepare_requests_left_out = prepare_requests_left_out + 1;
    }
}

int sound_prepare_is_done(void)
{
    int is_done;

    if (!worker_is_running) {
        return 1;
    }
    audio_mailbox_lock();
    is_done = mailbox.clips_handled >= mailbox.clips_asked;
    audio_mailbox_unlock();
    return is_done;
}

static void request_start(const char *name, const char *loop_tag)
{
    int is_full;

    audio_mailbox_lock();
    is_full = mailbox.start_count >= SOUND_START_QUEUE_MAX;
    if (!is_full) {
        snprintf(mailbox.starts[mailbox.start_count].name, ASSET_NAME_MAX, "%s", name);
        snprintf(mailbox.starts[mailbox.start_count].loop_tag, ASSET_NAME_MAX, "%s", loop_tag);
        mailbox.starts[mailbox.start_count].requested_us = clock_now_us();
        mailbox.starts[mailbox.start_count].stops_asked_before = mailbox.loop_stop_count;
        mailbox.start_count = mailbox.start_count + 1;
    }
    mailbox.port_is_wanted = 1;
    audio_mailbox_unlock();
    if (is_full) {
        run_log_write(LOG_FOR_TOOLS_SOUND_DROPPED, name, "queue_full");
    }
}

void sound_request_play(const char *name)
{
    request_start(name, "");
}

void sound_request_loop(const char *name, const char *loop_tag)
{
    request_start(name, loop_tag);
}

void sound_request_stop_loop(const char *loop_tag)
{
    int is_full;

    audio_mailbox_lock();
    is_full = mailbox.loop_stop_count >= SOUND_START_QUEUE_MAX;
    if (!is_full) {
        snprintf(mailbox.loop_stops[mailbox.loop_stop_count], ASSET_NAME_MAX, "%s", loop_tag);
        mailbox.loop_stop_count = mailbox.loop_stop_count + 1;
    }
    audio_mailbox_unlock();
    if (is_full) {
        run_log_write(LOG_FOR_TOOLS_SOUND_DROPPED, loop_tag, "stop_queue_full");
    }
}

void sound_request_stop(void)
{
    audio_mailbox_lock();
    mailbox.stop_was_asked = 1;
    mailbox.port_is_wanted = 0;
    mailbox.start_count = 0;
    audio_mailbox_unlock();
}

void sound_shutdown(void)
{
    if (!worker_is_running) {
        return;
    }
    audio_mailbox_lock();
    mailbox.should_shut_down = 1;
    audio_mailbox_unlock();
    audio_thread_wait_for_end(AUDIO_THREAD_SOUND, QUIT_WAIT_US);
    stop_the_loader();
    worker_is_running = 0;
}

static void take_requests(struct sound_requests *requests)
{
    audio_mailbox_lock();
    requests->stop_was_asked = mailbox.stop_was_asked;
    mailbox.stop_was_asked = 0;
    requests->port_is_wanted = mailbox.port_is_wanted;
    requests->should_shut_down = mailbox.should_shut_down;
    requests->clips_are_waiting = mailbox.clips_handled < mailbox.clips_asked;
    requests->loop_stop_count = 0;
    requests->start_count = 0;
    if (port_is_open || port_has_failed) {
        requests->loop_stop_count = mailbox.loop_stop_count;
        memcpy(requests->loop_stops, mailbox.loop_stops, (size_t)mailbox.loop_stop_count * sizeof(mailbox.loop_stops[0]));
        mailbox.loop_stop_count = 0;
        requests->start_count = mailbox.start_count;
        memcpy(requests->starts, mailbox.starts, (size_t)mailbox.start_count * sizeof(mailbox.starts[0]));
        mailbox.start_count = 0;
    }
    audio_mailbox_unlock();
}

static void note_clip_is_handled(void)
{
    audio_mailbox_lock();
    mailbox.clips_handled = mailbox.clips_handled + 1;
    audio_mailbox_unlock();
}

static struct sound_clip *least_recent_idle_clip(void)
{
    struct sound_clip *oldest;
    int index;

    oldest = NULL;
    for (index = 0; index < SOUND_CLIP_MAX; index++) {
        if (state_of(&clips[index]) != CLIP_READY || voices_on(&clips[index]) > 0) {
            continue;
        }
        if (oldest == NULL || clips[index].last_used_us < oldest->last_used_us) {
            oldest = &clips[index];
        }
    }
    return oldest;
}

static struct sound_clip *claim_clip(const char *name)
{
    struct sound_clip *clip;
    int index;

    clip = NULL;
    for (index = 0; index < SOUND_CLIP_MAX && clip == NULL; index++) {
        if ((state_of(&clips[index]) == CLIP_EMPTY || state_of(&clips[index]) == CLIP_FAILED) && voices_on(&clips[index]) == 0) {
            clip = &clips[index];
        }
    }
    if (clip == NULL) {
        clip = least_recent_idle_clip();
    }
    if (clip != NULL) {
        snprintf(clip->name, sizeof(clip->name), "%s", name);
        __atomic_store_n(&clip->frames_ready, 0, __ATOMIC_RELAXED);
        clip->frames_promised = 0;
        clip->has_loop_points = 0;
        clip->last_used_us = clock_now_us();
        set_state(clip, CLIP_WANTED);
    }
    return clip;
}

static void free_frames_of(struct sound_clip *clip)
{
    clip_bytes_total = clip_bytes_total - (unsigned long long)clip->frames_held * BYTES_PER_FRAME;
    mem_free(clip->frames);
    clip->frames = NULL;
    clip->frames_held = 0;
}

static int evict_least_recent_clip(void)
{
    struct sound_clip *oldest;

    audio_mailbox_lock();
    oldest = least_recent_idle_clip();
    if (oldest != NULL) {
        oldest->name[0] = '\0';
        set_state(oldest, CLIP_LOADING);
    }
    audio_mailbox_unlock();
    if (oldest == NULL) {
        return 0;
    }
    free_frames_of(oldest);
    set_state(oldest, CLIP_EMPTY);
    return 1;
}

static int read_clip_file(const char *name, unsigned char **data, unsigned int *size)
{
    char path[FILE_PATH_MAX];
    int result;

    if (!file_path_join(path, folder, name, ".ogg")) {
        run_log_write("sound path_too_long name=%s", name);
        return 0;
    }
    do {
        result = file_read_whole(path, data, size);
    } while (result == FILE_ERR_MEMORY && evict_least_recent_clip());
    if (result == FILE_ERR_MEMORY) {
        run_log_write("sound out_of_memory name=%s", name);
    } else if (result != FILE_OK) {
        run_log_write("sound file_missing name=%s code=%d", name, result);
    }
    return result == FILE_OK;
}

static void read_loop_points(struct sound_clip *clip)
{
    int result;

    result = loop_file_read(folder, clip->name, clip->frames_ready, &clip->loop_start, &clip->loop_last);
    clip->has_loop_points = result == LOOP_FILE_OK;
    if (result == LOOP_FILE_BAD) {
        run_log_write("sound bad_loop_file name=%s", clip->name);
    }
}

static unsigned int decode_stream_into(struct sound_clip *clip, unsigned int frame_limit)
{
    unsigned int decoded;
    unsigned int wanted;
    unsigned int got;

    decoded = 0;
    while (decoded < frame_limit && !loader_is_asked_to_stop()) {
        wanted = frame_limit - decoded < DECODE_CHUNK_FRAMES ? frame_limit - decoded : DECODE_CHUNK_FRAMES;
        got = vorbis_stream_read(&stream, &clip->frames[decoded * SAMPLES_PER_FRAME], wanted);
        if (got == 0) {
            break;
        }
        decoded = decoded + got;
        __atomic_store_n(&clip->frames_ready, decoded, __ATOMIC_RELEASE);
    }
    return decoded;
}

static int make_frames_for(struct sound_clip *clip, unsigned int frame_count)
{
    while (clip_bytes_total + (unsigned long long)frame_count * BYTES_PER_FRAME > SOUND_PCM_BUDGET_BYTES) {
        if (!evict_least_recent_clip()) {
            run_log_write("sound over_budget name=%s", clip->name);
            return 0;
        }
    }
    do {
        clip->frames = mem_alloc(frame_count * BYTES_PER_FRAME);
    } while (clip->frames == NULL && evict_least_recent_clip());
    if (clip->frames == NULL) {
        run_log_write("sound out_of_memory name=%s", clip->name);
        return 0;
    }
    clip->frames_held = frame_count;
    clip_bytes_total = clip_bytes_total + (unsigned long long)frame_count * BYTES_PER_FRAME;
    return 1;
}

static int decode_clip(struct sound_clip *clip, unsigned int size, unsigned long long read_us)
{
    unsigned long long decode_started_us;
    unsigned int decoded;

    decode_started_us = clock_now_us();
    if (stream.sample_rate != SOUND_RATE) {
        run_log_write("sound wrong_rate name=%s rate=%u", clip->name, stream.sample_rate);
        return 0;
    }
    if (stream.frame_count == 0) {
        run_log_write(LOG_NO_FRAMES, clip->name);
        return 0;
    }
    if (!make_frames_for(clip, stream.frame_count)) {
        return 0;
    }
    clip->frames_promised = stream.frame_count;
    decoded = decode_stream_into(clip, stream.frame_count);
    if (decoded == 0) {
        run_log_write(LOG_NO_FRAMES, clip->name);
        return 0;
    }
    read_loop_points(clip);
    run_log_write(LOG_FOR_TOOLS_SOUND_LOADED, clip->name, size, decoded, stream.channel_count, stream.sample_rate, read_us, clock_now_us() - decode_started_us);
    return 1;
}

static int load_clip(struct sound_clip *clip)
{
    unsigned long long started_us;
    unsigned long long read_us;
    unsigned char *data;
    unsigned int size;
    int error;
    int is_loaded;

    free_frames_of(clip);
    started_us = clock_now_us();
    if (!read_clip_file(clip->name, &data, &size)) {
        return 0;
    }
    read_us = clock_now_us() - started_us;
    is_loaded = 0;
    error = vorbis_stream_open(&stream, data, size);
    if (error != VORBIS_STREAM_OK) {
        run_log_write("sound decoder_failed name=%s error=%d", clip->name, error);
    } else {
        is_loaded = decode_clip(clip, size, read_us);
        vorbis_stream_close(&stream);
    }
    mem_free(data);
    return is_loaded;
}

static struct sound_clip *find_clip(const char *name)
{
    int index;

    for (index = 0; index < SOUND_CLIP_MAX; index++) {
        if (state_of(&clips[index]) != CLIP_EMPTY && state_of(&clips[index]) != CLIP_FAILED && strcmp(clips[index].name, name) == 0) {
            return &clips[index];
        }
    }
    return NULL;
}

static void free_clips(void)
{
    int index;

    for (index = 0; index < SOUND_CLIP_MAX; index++) {
        free_frames_of(&clips[index]);
        set_state(&clips[index], CLIP_EMPTY);
    }
}

static struct sound_clip *clip_a_voice_waits_for(void)
{
    struct sound_clip *oldest;
    int index;

    oldest = NULL;
    for (index = 0; index < SOUND_CLIP_MAX; index++) {
        if (state_of(&clips[index]) == CLIP_WANTED && (oldest == NULL || clips[index].last_used_us < oldest->last_used_us)) {
            oldest = &clips[index];
        }
    }
    return oldest;
}

static int sound_loader_step(void)
{
    struct sound_clip *clip;
    int is_prepared;

    if (loader_is_asked_to_stop()) {
        free_clips();
        return 0;
    }
    is_prepared = 0;
    audio_mailbox_lock();
    clip = clip_a_voice_waits_for();
    if (clip == NULL && mailbox.clips_handled < mailbox.clips_asked) {
        is_prepared = 1;
        if (find_clip(mailbox.clip_names[mailbox.clips_handled]) == NULL) {
            clip = claim_clip(mailbox.clip_names[mailbox.clips_handled]);
        }
    }
    if (clip != NULL) {
        set_state(clip, CLIP_LOADING);
    }
    audio_mailbox_unlock();
    if (clip != NULL) {
        enum clip_state state;

        state = load_clip(clip) ? CLIP_READY : CLIP_FAILED;
        if (state == CLIP_FAILED) {
            free_frames_of(clip);
        }
        set_state(clip, state);
    }
    if (is_prepared) {
        note_clip_is_handled();
    } else if (clip == NULL) {
        audio_thread_sleep_us(IDLE_SLEEP_US);
    }
    return 1;
}

static void drop_sound(const char *name, const char *reason)
{
    window.dropped = window.dropped + 1;
    run_log_write(LOG_FOR_TOOLS_SOUND_DROPPED, name, reason);
}

static int find_free_voice(void)
{
    int index;

    for (index = 0; index < SOUND_VOICE_MAX; index++) {
        if (voices[index].clip == NULL) {
            return index;
        }
    }
    return -1;
}

static void release_voice(struct sound_voice *voice)
{
    __atomic_fetch_sub(&voice->clip->voices_on_it, 1, __ATOMIC_RELEASE);
    voice->clip = NULL;
}

static void release_every_voice(void)
{
    int index;

    for (index = 0; index < SOUND_VOICE_MAX; index++) {
        if (voices[index].clip != NULL) {
            release_voice(&voices[index]);
        }
    }
}

static struct sound_clip *hold_clip(const char *name)
{
    struct sound_clip *clip;

    audio_mailbox_lock();
    clip = find_clip(name);
    if (clip == NULL) {
        clip = claim_clip(name);
    }
    if (clip != NULL) {
        clip->last_used_us = clock_now_us();
        __atomic_fetch_add(&clip->voices_on_it, 1, __ATOMIC_RELAXED);
    }
    audio_mailbox_unlock();
    return clip;
}

static void take_a_voice(const struct sound_start *start)
{
    struct sound_clip *clip;
    int voice;

    voice = find_free_voice();
    if (voice < 0) {
        drop_sound(start->name, "all_voices_busy");
        return;
    }
    clip = hold_clip(start->name);
    if (clip == NULL) {
        drop_sound(start->name, "not_loaded");
        return;
    }
    voices[voice].clip = clip;
    voices[voice].requested_us = start->requested_us;
    voices[voice].has_started = 0;
    voices[voice].next_frame = 0;
    memcpy(voices[voice].loop_tag, start->loop_tag, ASSET_NAME_MAX);
}

static void start_the_voices_whose_clips_arrived(void)
{
    struct sound_voice *voice;
    enum clip_state state;
    int index;

    for (index = 0; index < SOUND_VOICE_MAX; index++) {
        voice = &voices[index];
        if (voice->clip == NULL || voice->has_started) {
            continue;
        }
        state = state_of(voice->clip);
        if (state == CLIP_FAILED) {
            drop_sound(voice->clip->name, "not_loaded");
            release_voice(voice);
            continue;
        }
        if (state != CLIP_READY && frames_ready_in(voice->clip) == 0) {
            continue;
        }
        voice->has_started = 1;
        voice->end_frame = playback_speed_frames_to_play(voice->clip->frames_promised, SOUND_LEAST_FRAMES_WHEN_SPED_UP, playback_speed_get());
        window.started = window.started + 1;
        run_log_write(LOG_FOR_TOOLS_SOUND_STARTED, voice->clip->name, index, totals.frames_submitted, clock_now_us() - voice->requested_us);
    }
}

static int count_busy_voices(void)
{
    int index;
    int busy;

    busy = 0;
    for (index = 0; index < SOUND_VOICE_MAX; index++) {
        if (voices[index].clip != NULL) {
            busy = busy + 1;
        }
    }
    return busy;
}

static void mix_voice_into_grain(struct sound_voice *voice)
{
    unsigned int frames_mixed;

    frames_mixed = 0;
    while (voice->clip != NULL && frames_mixed < SOUND_GRAIN_FRAMES) {
        int is_whole;
        int is_looping;
        unsigned int end_frame;
        unsigned int ready_end;
        unsigned int frames_ready;
        unsigned int frames;

        is_whole = state_of(voice->clip) == CLIP_READY;
        is_looping = is_whole && voice->loop_tag[0] != '\0' && voice->clip->has_loop_points;
        end_frame = is_looping ? voice->clip->loop_last + 1 : voice->end_frame;
        frames_ready = frames_ready_in(voice->clip);
        ready_end = frames_ready < end_frame ? frames_ready : end_frame;
        frames = ready_end > voice->next_frame ? ready_end - voice->next_frame : 0;
        frames = frames < SOUND_GRAIN_FRAMES - frames_mixed ? frames : SOUND_GRAIN_FRAMES - frames_mixed;
        pcm_mix_add(&grain[frames_mixed * SAMPLES_PER_FRAME], &voice->clip->frames[voice->next_frame * SAMPLES_PER_FRAME], frames * SAMPLES_PER_FRAME);
        voice->next_frame = voice->next_frame + frames;
        frames_mixed = frames_mixed + frames;
        if (is_looping && voice->next_frame >= end_frame) {
            voice->next_frame = voice->clip->loop_start;
        } else if (is_whole && voice->next_frame >= ready_end) {
            release_voice(voice);
        } else if (frames == 0) {
            return;
        }
    }
}

static void stop_tagged_voices(const char *loop_tag)
{
    int index;

    for (index = 0; index < SOUND_VOICE_MAX; index++) {
        if (voices[index].clip != NULL && voices[index].loop_tag[0] != '\0' && (loop_tag[0] == '*' || strcmp(voices[index].loop_tag, loop_tag) == 0)) {
            release_voice(&voices[index]);
        }
    }
}

static void stop_and_start_in_the_order_asked(const struct sound_requests *requests)
{
    int stop;
    int start;

    stop = 0;
    for (start = 0; start < requests->start_count; start++) {
        for (; stop < requests->starts[start].stops_asked_before && stop < requests->loop_stop_count; stop++) {
            stop_tagged_voices(requests->loop_stops[stop]);
        }
        take_a_voice(&requests->starts[start]);
    }
    for (; stop < requests->loop_stop_count; stop++) {
        stop_tagged_voices(requests->loop_stops[stop]);
    }
}

static void mix_grain(void)
{
    int index;

    memset(grain, 0, sizeof(grain));
    for (index = 0; index < SOUND_VOICE_MAX; index++) {
        if (voices[index].clip != NULL && voices[index].has_started) {
            mix_voice_into_grain(&voices[index]);
        }
    }
}

static unsigned long long larger_of(unsigned long long first, unsigned long long second)
{
    return first > second ? first : second;
}

static void log_window_if_any(void)
{
    unsigned int next_index;

    if (window.grains == 0) {
        return;
    }
    run_log_write(LOG_FOR_TOOLS_SOUND_WINDOW, window.index, window.first_frame, window.grains, clock_now_us() - totals.started_us, totals.late, window.voices_max, window.started, window.dropped, window.mix_us_max, window.block_us_max, window.gap_us_max, window.period_us_max);
    next_index = window.index + 1;
    memset(&window, 0, sizeof(window));
    window.index = next_index;
}

static void note_period_since(unsigned long long previous_return_us)
{
    unsigned long long period_us;
    long long stretch_us;

    period_us = totals.last_submit_ended_us - previous_return_us;
    window.period_us_max = larger_of(window.period_us_max, period_us);
    stretch_us = (long long)period_us - GRAIN_US;
    if (totals.last_stretch_us > LATE_SLACK_US && totals.last_stretch_us + stretch_us > LATE_SLACK_US) {
        totals.late = totals.late + 1;
    }
    totals.last_stretch_us = stretch_us;
}

static int submit_grain(unsigned long long mix_us)
{
    unsigned long long submit_started_us;
    unsigned long long previous_return_us;
    unsigned long long block_us;
    int result;

    if (window.grains == 0) {
        window.first_frame = totals.frames_submitted;
    }
    previous_return_us = totals.last_submit_ended_us;
    submit_started_us = clock_now_us();
    window.gap_us_max = larger_of(window.gap_us_max, submit_started_us - previous_return_us);
    audio_volume_scale(AUDIO_PORT_SOUND, grain, SOUND_GRAIN_FRAMES * SAMPLES_PER_FRAME);
    result = audio_port_submit(AUDIO_PORT_SOUND, grain);
    totals.last_submit_ended_us = clock_now_us();
    if (result < 0) {
        run_log_write("sound submit_failed code=0x%08x", (unsigned int)result);
        return 0;
    }
    block_us = totals.last_submit_ended_us - submit_started_us;
    if (totals.grains_submitted > 0) {
        note_period_since(previous_return_us);
    }
    totals.frames_submitted = totals.frames_submitted + SOUND_GRAIN_FRAMES;
    totals.grains_submitted = totals.grains_submitted + 1;
    window.grains = window.grains + 1;
    window.mix_us_max = larger_of(window.mix_us_max, mix_us);
    window.block_us_max = larger_of(window.block_us_max, block_us);
    if (window.grains == WINDOW_GRAINS) {
        log_window_if_any();
    }
    return 1;
}

static void mark_port_closed(const char *reason)
{
    log_window_if_any();
    run_log_write(LOG_FOR_TOOLS_SOUND_STOPPED, reason, totals.frames_submitted, totals.grains_submitted, totals.late);
    release_every_voice();
    port_is_open = 0;
}

static void give_up_on_port(void)
{
    audio_port_close(AUDIO_PORT_SOUND);
    port_has_failed = 1;
    mark_port_closed("submit_failed");
}

static void close_port_cleanly(void)
{
    struct pcm_ramp fade;

    mix_grain();
    pcm_ramp_begin(&fade, PCM_RAMP_FULL_GAIN, 0, SOUND_GRAIN_FRAMES);
    pcm_ramp_apply(&fade, grain, SOUND_GRAIN_FRAMES);
    if (!submit_grain(0)) {
        give_up_on_port();
        return;
    }
    memset(grain, 0, sizeof(grain));
    if (!submit_grain(0)) {
        give_up_on_port();
        return;
    }
    log_window_if_any();
    audio_port_drain(AUDIO_PORT_SOUND);
    audio_port_close(AUDIO_PORT_SOUND);
    mark_port_closed("stop");
}

static void open_port(void)
{
    struct audio_port_facts facts;
    int result;

    result = audio_port_open(AUDIO_PORT_SOUND, SOUND_RATE, SOUND_GRAIN_FRAMES);
    if (result < 0) {
        run_log_write("sound port_open_failed code=0x%08x", (unsigned int)result);
        port_has_failed = 1;
        return;
    }
    audio_port_read_facts(AUDIO_PORT_SOUND, &facts);
    run_log_write(LOG_FOR_TOOLS_SOUND_PORT, (unsigned int)result, facts.rate, facts.grain, facts.mode, facts.adopt);
    memset(&totals, 0, sizeof(totals));
    memset(&window, 0, sizeof(window));
    totals.started_us = clock_now_us();
    totals.last_submit_ended_us = totals.started_us;
    port_is_open = 1;
    memset(grain, 0, sizeof(grain));
    if (!submit_grain(0)) {
        give_up_on_port();
    }
}

static void play_one_grain(const struct sound_requests *requests)
{
    unsigned long long mix_started_us;
    int busy;

    stop_and_start_in_the_order_asked(requests);
    start_the_voices_whose_clips_arrived();
    busy = count_busy_voices();
    if (busy > window.voices_max) {
        window.voices_max = busy;
    }
    mix_started_us = clock_now_us();
    mix_grain();
    if (!submit_grain(clock_now_us() - mix_started_us)) {
        give_up_on_port();
    }
}

static void log_thread_facts_once(void)
{
    struct audio_thread_facts facts;

    if (thread_line_is_written) {
        return;
    }
    thread_line_is_written = 1;
    audio_thread_read_facts(&facts);
    run_log_write(LOG_FOR_TOOLS_SOUND_THREAD, facts.priority, facts.cpu_mask, facts.cpu, facts.arm_mhz, facts.fpscr);
}

static int sound_engine_step(void)
{
    struct sound_requests requests;
    int index;

    log_thread_facts_once();
    take_requests(&requests);
    if (port_is_open) {
        if (requests.stop_was_asked || requests.should_shut_down) {
            close_port_cleanly();
        } else {
            play_one_grain(&requests);
        }
        return 1;
    }
    for (index = 0; index < requests.start_count; index++) {
        run_log_write(LOG_FOR_TOOLS_SOUND_DROPPED, requests.starts[index].name, "no_port");
    }
    if (requests.stop_was_asked) {
        port_has_failed = 0;
    }
    if (requests.should_shut_down) {
        return 0;
    }
    if (requests.port_is_wanted && !port_has_failed && !requests.clips_are_waiting) {
        open_port();
        return 1;
    }
    audio_thread_sleep_us(IDLE_SLEEP_US);
    return 1;
}
