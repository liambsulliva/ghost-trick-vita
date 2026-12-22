#include <stdio.h>
#include <string.h>
#include "asset_name.h"
#include "audio_port.h"
#include "audio_volume.h"
#include "audio_thread.h"
#include "clock.h"
#include "crc32.h"
#include "file.h"
#include "file_path.h"
#include "held_memory.h"
#include "loop_file.h"
#include "music_engine.h"
#include "playback_speed.h"
#include "music_source.h"
#include "pcm_ramp.h"
#include "run_log.h"

#define FRAMES_PER_TICK (MUSIC_RATE / 60)
#define SAMPLES_PER_FRAME 2
#define GRAIN_BYTES (MUSIC_GRAIN_FRAMES * SAMPLES_PER_FRAME * (unsigned int)sizeof(short))
#define GRAIN_US 92880LL
#define LATE_SLACK_US 1000LL
#define SUBMIT_DEADLINE_US 22080LL
#define RAMP_IN_FRAMES 512
#define WINDOW_GRAINS 11
#define IDLE_SLEEP_US 10000
#define QUIT_WAIT_US 3000000
#define RETRY_AFTER_US 1000000ULL
#define LOADER_SLEEP_US 5000
#define NO_LOOP_POINT -1
#define LOG_FOR_TOOLS_MUSIC_THREAD "music thread priority=%d mask=0x%08x cpu=%d arm_mhz=%d fpscr=0x%08x"
#define LOG_FOR_TOOLS_MUSIC_PORT "music port result=0x%08x rate=%d grain=%d mode=%d adopt=%d"
#define LOG_FOR_TOOLS_MUSIC_LOADED "music loaded name=%s bytes=%u read_us=%llu open_us=%llu frames=%u rate=%u channels=%u loop_start=%d loop_last=%d decoder_bytes=%u"
#define LOG_FOR_TOOLS_MUSIC_STARTED "music started name=%s looping=%d loop_start=%d loop_last=%d"
#define LOG_FOR_TOOLS_MUSIC_RAMP "music ramp at=%llu frames=%u from=%d to=%d"
#define LOG_FOR_TOOLS_MUSIC_WINDOW "music window name=%s index=%u at=%llu source_frame=%u grains=%u frames=%u crc32=%08x crc_total=%08x wall_us=%llu late=%u loops=%u decode_us_avg=%llu decode_us_max=%llu block_us_avg=%llu block_us_max=%llu gap_us_max=%llu period_us_max=%llu"
#define LOG_FOR_TOOLS_MUSIC_STOPPED "music stopped name=%s reason=%s submitted=%llu grains=%u crc_total=%08x late=%u"

struct music_wish {
    char folder[FILE_PATH_MAX];
    int volume_generation;
    int volume_generation_before_the_track;
    int volume_gain;
    int volume_ticks;
    unsigned int generation;
    char track_name[ASSET_NAME_MAX];
    int should_play;
    int is_looping;
    int fade_ticks;
    int fade_in_ticks;
    int start_gain;
    int should_shut_down;
    int starve_ms;
};

enum track_load_state {
    TRACK_LOAD_NONE,
    TRACK_LOAD_ASKED,
    TRACK_LOAD_DONE
};

struct playback_totals {
    unsigned long long frames_submitted;
    unsigned long long started_us;
    unsigned long long last_submit_started_us;
    unsigned long long last_submit_ended_us;
    unsigned long long decode_end_to_submit_us;
    long long last_stretch_us;
    long long return_lateness_us;
    unsigned int grains_submitted;
    unsigned int crc_total;
    unsigned int late;
};

struct window_totals {
    unsigned int index;
    unsigned long long first_frame;
    unsigned int first_source_frame;
    unsigned int grains;
    unsigned int crc;
    unsigned long long decode_us_total;
    unsigned long long decode_us_max;
    unsigned long long block_us_total;
    unsigned long long block_us_max;
    unsigned long long gap_us_max;
    unsigned long long period_us_max;
};

struct loaded_track {
    struct music_source source;
    unsigned char *data;
    enum held_block block;
    char folder[FILE_PATH_MAX];
    char name[ASSET_NAME_MAX];
    int is_loaded;
    int was_played;
};

static int worker_is_running;

static struct music_wish mailbox;
static int handled_volume_generation;
static int playing_gain = PCM_RAMP_FULL_GAIN;
static char prepared_name[ASSET_NAME_MAX];
static char next_song[ASSET_NAME_MAX];

static struct loaded_track tracks[2];
static struct loaded_track *track = &tracks[0];
//* the loader fills this one, so a song is ready while another plays
static struct loaded_track *next_track = &tracks[1];
static short last_frames_of_the_old_track[RAMP_IN_FRAMES * SAMPLES_PER_FRAME];
static int old_track_is_mixed_in;
static struct pcm_ramp ramp;
static struct playback_totals playback;
static struct window_totals window;
static short grain[MUSIC_GRAIN_FRAMES * SAMPLES_PER_FRAME] __attribute__((aligned(AUDIO_PORT_BUFFER_ALIGNMENT)));
static enum track_load_state track_load;
static char name_to_load[ASSET_NAME_MAX];
static char folder_to_load[FILE_PATH_MAX];
static int load_ran_out_of_memory;
static char name_that_failed[ASSET_NAME_MAX];
static int wish_waits_for_its_track;
static int wish_loads_tried;
static int loader_should_stop;
static int track_ran_out_of_memory;
static int memory_tries;
static unsigned long long retry_at_us;
static struct music_wish wish_in_hand;
static int is_playing;
static int is_stopping;
static unsigned int handled_generation;
static unsigned int fade_generation;
static int thread_line_is_written;

static int music_engine_step(void);
static int music_loader_step(void);

static void stop_the_loader(void)
{
    __atomic_store_n(&loader_should_stop, 1, __ATOMIC_RELEASE);
    audio_thread_wait_for_end(AUDIO_THREAD_MUSIC_LOADER, QUIT_WAIT_US);
}

static void log_main_thread_facts(void)
{
    struct audio_thread_facts facts;

    audio_thread_read_facts(&facts);
    run_log_write("music main_thread priority=%d mask=0x%08x cpu=%d arm_mhz=%d", facts.priority, facts.cpu_mask, facts.cpu, facts.arm_mhz);
}

void music_engine_use_folder(const char *music_folder)
{
    if (!worker_is_running) {
        return;
    }
    audio_mailbox_lock();
    if (strcmp(mailbox.folder, music_folder) == 0) {
        audio_mailbox_unlock();
        return;
    }
    snprintf(mailbox.folder, sizeof(mailbox.folder), "%s", music_folder);
    if (mailbox.track_name[0] != '\0') {
        mailbox.generation++;
        mailbox.fade_ticks = MUSIC_QUICK_FADE_TICKS;
        mailbox.fade_in_ticks = MUSIC_QUICK_FADE_TICKS;
        if (mailbox.volume_generation != mailbox.volume_generation_before_the_track) {
            mailbox.start_gain = mailbox.volume_gain;
            mailbox.volume_generation_before_the_track = mailbox.volume_generation;
        }
        prepared_name[0] = '\0';
    }
    audio_mailbox_unlock();
    run_log_write("music folder=%s", music_folder);
}

void music_engine_init(const char *music_folder)
{
    int result;

    memset(&mailbox, 0, sizeof(mailbox));
    snprintf(mailbox.folder, sizeof(mailbox.folder), "%s", music_folder);
    prepared_name[0] = '\0';
    next_song[0] = '\0';
    memset(tracks, 0, sizeof(tracks));
    track = &tracks[0];
    next_track = &tracks[1];
    track->block = HELD_TRACK;
    next_track->block = HELD_NEXT_TRACK;
    old_track_is_mixed_in = 0;
    name_that_failed[0] = '\0';
    wish_waits_for_its_track = 0;
    wish_loads_tried = 0;
    __atomic_store_n(&track_load, TRACK_LOAD_NONE, __ATOMIC_RELEASE);
    loader_should_stop = 0;
    track_ran_out_of_memory = 0;
    memory_tries = 0;
    is_playing = 0;
    is_stopping = 0;
    handled_generation = 0;
    handled_volume_generation = 0;
    fade_generation = 0;
    thread_line_is_written = 0;
    log_main_thread_facts();
    result = audio_thread_start(AUDIO_THREAD_MUSIC_LOADER, music_loader_step);
    if (result >= 0) {
        result = audio_thread_start(AUDIO_THREAD_MUSIC, music_engine_step);
        if (result < 0) {
            stop_the_loader();
        }
    }
    worker_is_running = result >= 0;
    if (!worker_is_running) {
        run_log_write("music thread_failed code=0x%08x", (unsigned int)result);
    }
}

static int gain_of_volume(int volume_out_of_256)
{
    return volume_out_of_256 * PCM_RAMP_FULL_GAIN / MUSIC_VOLUME_FULL;
}

static void post_wish(const char *name, int should_play, int is_looping, int fade_ticks, int fade_in_ticks, int volume_out_of_256)
{
    audio_mailbox_lock();
    mailbox.generation = mailbox.generation + 1;
    mailbox.volume_generation_before_the_track = mailbox.volume_generation;
    snprintf(mailbox.track_name, sizeof(mailbox.track_name), "%s", name);
    mailbox.should_play = should_play;
    mailbox.is_looping = is_looping;
    mailbox.fade_ticks = fade_ticks;
    mailbox.fade_in_ticks = fade_in_ticks;
    mailbox.start_gain = gain_of_volume(volume_out_of_256);
    next_song[0] = '\0';
    prepared_name[0] = '\0';
    audio_mailbox_unlock();
}

void music_request_prepare(const char *name)
{
    post_wish(name, 0, 0, MUSIC_QUICK_FADE_TICKS, 0, MUSIC_VOLUME_FULL);
}

void music_read_ahead(const char *name)
{
    audio_mailbox_lock();
    snprintf(next_song, sizeof(next_song), "%s", name);
    audio_mailbox_unlock();
}

int music_prepare_is_done(const char *name)
{
    int is_done;

    if (!worker_is_running) {
        return 1;
    }
    audio_mailbox_lock();
    is_done = strcmp(prepared_name, name) == 0;
    audio_mailbox_unlock();
    return is_done;
}

void music_request_play(const char *name, int is_looping)
{
    post_wish(name, 1, is_looping, MUSIC_QUICK_FADE_TICKS, 0, MUSIC_VOLUME_FULL);
}

void music_request_play_at(const char *name, int is_looping, int volume_out_of_256, int fade_in_ticks)
{
    post_wish(name, 1, is_looping, MUSIC_QUICK_FADE_TICKS, fade_in_ticks, volume_out_of_256);
}

void music_request_stop(int fade_ticks)
{
    post_wish("", 0, 0, fade_ticks, 0, MUSIC_VOLUME_FULL);
}

void music_request_volume(int volume_out_of_256, int ticks)
{
    audio_mailbox_lock();
    mailbox.volume_generation = mailbox.volume_generation + 1;
    mailbox.volume_gain = gain_of_volume(volume_out_of_256);
    mailbox.volume_ticks = ticks;
    audio_mailbox_unlock();
}

void music_remember(struct music_memory *memory)
{
    audio_mailbox_lock();
    snprintf(memory->track_name, sizeof(memory->track_name), "%s", mailbox.track_name);
    memory->should_play = mailbox.should_play;
    memory->is_looping = mailbox.is_looping;
    audio_mailbox_unlock();
}

void music_restore(const struct music_memory *memory, int fade_ticks)
{
    if (memory->should_play && memory->track_name[0] != '\0') {
        music_request_play(memory->track_name, memory->is_looping);
        return;
    }
    music_request_stop(fade_ticks);
}

void music_request_starve(int milliseconds)
{
    audio_mailbox_lock();
    mailbox.starve_ms = milliseconds;
    audio_mailbox_unlock();
}

void music_shutdown(void)
{
    if (!worker_is_running) {
        return;
    }
    post_wish("", 0, 0, MUSIC_QUICK_FADE_TICKS, 0, MUSIC_VOLUME_FULL);
    audio_mailbox_lock();
    mailbox.should_shut_down = 1;
    audio_mailbox_unlock();
    audio_thread_wait_for_end(AUDIO_THREAD_MUSIC, QUIT_WAIT_US);
    stop_the_loader();
    worker_is_running = 0;
}

static void read_mailbox(struct music_wish *wish, char *song_to_expect)
{
    audio_mailbox_lock();
    *wish = mailbox;
    snprintf(song_to_expect, ASSET_NAME_MAX, "%s", next_song);
    mailbox.starve_ms = 0;
    audio_mailbox_unlock();
}

static void publish_prepared_name(const char *name)
{
    audio_mailbox_lock();
    if (mailbox.generation == handled_generation) {
        snprintf(prepared_name, sizeof(prepared_name), "%s", name);
    }
    audio_mailbox_unlock();
}

static void release(struct loaded_track *old)
{
    if (old->is_loaded) {
        music_source_close(&old->source);
    }
    held_memory_give_back(old->data);
    old->data = NULL;
    old->is_loaded = 0;
    old->name[0] = '\0';
}

static int holds(const struct loaded_track *loaded, const char *name, const char *folder)
{
    return loaded->is_loaded && strcmp(loaded->name, name) == 0 && strcmp(loaded->folder, folder) == 0;
}

static void swap_tracks(void)
{
    struct loaded_track *old;

    old = track;
    track = next_track;
    next_track = old;
}

static void keep_the_song_that_waits_for_its_cue(void)
{
    if (next_track->is_loaded && !next_track->was_played && (track->was_played || !track->is_loaded)) {
        swap_tracks();
    }
}

static void read_loop_points(struct music_source *source, const char *name)
{
    unsigned int loop_start;
    unsigned int loop_last;
    int result;

    result = loop_file_read(folder_to_load, name, source->stream.frame_count, &loop_start, &loop_last);
    if (result == LOOP_FILE_OK) {
        music_source_set_loop_points(source, loop_start, loop_last);
    } else if (result == LOOP_FILE_BAD) {
        run_log_write("music bad_loop_file name=%s", name);
    }
}

static int logged_loop_start(const struct music_source *source)
{
    return source->has_loop_points ? (int)source->loop_start : NO_LOOP_POINT;
}

static int logged_loop_last(const struct music_source *source)
{
    return source->has_loop_points ? (int)source->loop_last : NO_LOOP_POINT;
}

static int read_track_file(const char *name, unsigned int *size)
{
    char path[FILE_PATH_MAX];
    int result;

    if (!file_path_join(path, folder_to_load, name, ".ogg")) {
        run_log_write("music path_too_long name=%s", name);
        return 0;
    }
    result = held_memory_read_file(next_track->block, path, &next_track->data, size);
    load_ran_out_of_memory = result == FILE_ERR_MEMORY;
    if (load_ran_out_of_memory) {
        if (memory_tries == 0) {
            run_log_write("music out_of_memory name=%s", name);
        }
        memory_tries = memory_tries + 1;
    } else if (result != FILE_OK) {
        run_log_write("music file_missing name=%s code=%d", name, result);
    }
    if (result != FILE_OK) {
        next_track->data = NULL;
        return 0;
    }
    return 1;
}

static void load_track(const char *name)
{
    struct music_source *source;
    unsigned long long started_us;
    unsigned long long read_ended_us;
    unsigned int size;
    int error;

    source = &next_track->source;
    release(next_track);
    started_us = clock_now_us();
    if (!read_track_file(name, &size)) {
        return;
    }
    read_ended_us = clock_now_us();
    error = music_source_open(source, next_track->data, size);
    if (error != VORBIS_STREAM_OK) {
        run_log_write("music decoder_failed name=%s error=%d", name, error);
        release(next_track);
        return;
    }
    next_track->is_loaded = 1;
    next_track->was_played = 0;
    if (source->stream.sample_rate != MUSIC_RATE) {
        run_log_write("music wrong_rate name=%s rate=%u", name, source->stream.sample_rate);
        release(next_track);
        return;
    }
    if (memory_tries > 0) {
        run_log_write("music loaded_after_retry name=%s tries=%d", name, memory_tries);
    }
    read_loop_points(source, name);
    snprintf(next_track->folder, sizeof(next_track->folder), "%s", folder_to_load);
    snprintf(next_track->name, sizeof(next_track->name), "%s", name);
    run_log_write(LOG_FOR_TOOLS_MUSIC_LOADED, name, size, read_ended_us - started_us, clock_now_us() - read_ended_us, source->stream.frame_count, source->stream.sample_rate, source->stream.channel_count, logged_loop_start(source), logged_loop_last(source), source->stream.decoder_bytes);
}

static int music_loader_step(void)
{
    if (__atomic_load_n(&loader_should_stop, __ATOMIC_ACQUIRE)) {
        return 0;
    }
    if (__atomic_load_n(&track_load, __ATOMIC_ACQUIRE) != TRACK_LOAD_ASKED) {
        audio_thread_sleep_us(LOADER_SLEEP_US);
        return 1;
    }
    load_track(name_to_load);
    __atomic_store_n(&track_load, TRACK_LOAD_DONE, __ATOMIC_RELEASE);
    return 1;
}

static int loader_is_busy(void)
{
    return __atomic_load_n(&track_load, __ATOMIC_ACQUIRE) == TRACK_LOAD_ASKED;
}

static void ask_for_track(const char *name, const char *folder)
{
    snprintf(name_to_load, sizeof(name_to_load), "%s", name);
    snprintf(folder_to_load, sizeof(folder_to_load), "%s", folder);
    load_ran_out_of_memory = 0;
    __atomic_store_n(&track_load, TRACK_LOAD_ASKED, __ATOMIC_RELEASE);
}

static void begin_ramp(int start_gain, int target_gain, unsigned int frames)
{
    pcm_ramp_begin(&ramp, start_gain, target_gain, frames);
    run_log_write(LOG_FOR_TOOLS_MUSIC_RAMP, playback.frames_submitted, frames, start_gain, target_gain);
}

static void log_window_if_any(void)
{
    unsigned int next_index;

    if (window.grains == 0) {
        return;
    }
    run_log_write(LOG_FOR_TOOLS_MUSIC_WINDOW, track->name, window.index, window.first_frame, window.first_source_frame, window.grains, window.grains * MUSIC_GRAIN_FRAMES, window.crc, playback.crc_total, clock_now_us() - playback.started_us, playback.late, track->source.loop_count, window.decode_us_total / window.grains, window.decode_us_max, window.block_us_total / window.grains, window.block_us_max, window.gap_us_max, window.period_us_max);
    next_index = window.index + 1;
    memset(&window, 0, sizeof(window));
    window.index = next_index;
}

static void note_window_start(void)
{
    if (window.grains == 0) {
        window.first_frame = playback.frames_submitted;
        window.first_source_frame = track->source.next_frame;
    }
}

static unsigned long long larger_of(unsigned long long first, unsigned long long second)
{
    return first > second ? first : second;
}

static void count_a_stretch_the_next_period_did_not_pay_back(long long stretch_us)
{
    if (playback.last_stretch_us > LATE_SLACK_US && playback.last_stretch_us + stretch_us > LATE_SLACK_US) {
        playback.late = playback.late + 1;
    }
    playback.last_stretch_us = stretch_us;
}

static long long time_since_the_on_time_return(unsigned long long now_us, unsigned long long return_us)
{
    return (long long)(now_us - return_us) + playback.return_lateness_us;
}

static void note_how_late_the_return_was(unsigned long long previous_return_us, unsigned long long submit_started_us, long long stretch_us)
{
    long long since_on_time_return_us;
    long long submit_missed_by_us;

    since_on_time_return_us = time_since_the_on_time_return(submit_started_us, previous_return_us);
    submit_missed_by_us = since_on_time_return_us > SUBMIT_DEADLINE_US ? since_on_time_return_us - SUBMIT_DEADLINE_US : 0;
    playback.return_lateness_us = stretch_us > submit_missed_by_us ? stretch_us - submit_missed_by_us : 0;
}

static void note_period_and_gap(unsigned long long previous_return_us, unsigned long long submit_started_us)
{
    unsigned long long period_us;
    long long stretch_us;

    window.gap_us_max = larger_of(window.gap_us_max, submit_started_us - previous_return_us);
    period_us = playback.last_submit_ended_us - previous_return_us;
    window.period_us_max = larger_of(window.period_us_max, period_us);
    stretch_us = (long long)period_us - GRAIN_US;
    count_a_stretch_the_next_period_did_not_pay_back(stretch_us);
    note_how_late_the_return_was(previous_return_us, submit_started_us, stretch_us);
}

static int submit_grain(unsigned long long decode_us)
{
    unsigned long long submit_started_us;
    unsigned long long previous_return_us;
    unsigned long long block_us;
    int result;

    window.crc = crc32_add(window.crc, (const unsigned char *)grain, GRAIN_BYTES);
    playback.crc_total = crc32_add(playback.crc_total, (const unsigned char *)grain, GRAIN_BYTES);
    previous_return_us = playback.last_submit_ended_us;
    submit_started_us = clock_now_us();
    playback.last_submit_started_us = submit_started_us;
    audio_volume_scale(AUDIO_PORT_MUSIC, grain, MUSIC_GRAIN_FRAMES * SAMPLES_PER_FRAME);
    result = audio_port_submit(AUDIO_PORT_MUSIC, grain);
    playback.last_submit_ended_us = clock_now_us();
    if (result < 0) {
        run_log_write("music submit_failed code=0x%08x", (unsigned int)result);
        return 0;
    }
    block_us = playback.last_submit_ended_us - submit_started_us;
    if (previous_return_us > 0) {
        note_period_and_gap(previous_return_us, submit_started_us);
    }
    playback.frames_submitted = playback.frames_submitted + MUSIC_GRAIN_FRAMES;
    playback.grains_submitted = playback.grains_submitted + 1;
    window.grains = window.grains + 1;
    window.decode_us_total = window.decode_us_total + decode_us;
    window.decode_us_max = larger_of(window.decode_us_max, decode_us);
    window.block_us_total = window.block_us_total + block_us;
    window.block_us_max = larger_of(window.block_us_max, block_us);
    if (window.grains == WINDOW_GRAINS) {
        log_window_if_any();
    }
    return 1;
}

static void mark_playback_stopped(const char *reason)
{
    run_log_write(LOG_FOR_TOOLS_MUSIC_STOPPED, track->name, reason, playback.frames_submitted, playback.grains_submitted, playback.crc_total, playback.late);
    is_playing = 0;
}

static void abandon_playback(void)
{
    log_window_if_any();
    audio_port_close(AUDIO_PORT_MUSIC);
    mark_playback_stopped("submit_failed");
}

static void finish_playback(const char *reason)
{
    memset(grain, 0, sizeof(grain));
    note_window_start();
    if (!submit_grain(0)) {
        abandon_playback();
        return;
    }
    log_window_if_any();
    audio_port_drain(AUDIO_PORT_MUSIC);
    audio_port_close(AUDIO_PORT_MUSIC);
    mark_playback_stopped(reason);
}

static void ramp_in_again_if_the_submit_will_miss_its_deadline(unsigned long long decode_ended_us)
{
    unsigned long long submit_expected_us;

    submit_expected_us = decode_ended_us + playback.decode_end_to_submit_us;
    if (time_since_the_on_time_return(submit_expected_us, playback.last_submit_ended_us) > SUBMIT_DEADLINE_US + LATE_SLACK_US && !is_stopping) {
        begin_ramp(0, playing_gain, RAMP_IN_FRAMES);
    }
}

static void mix_in_the_old_track(void)
{
    int index;

    for (index = 0; old_track_is_mixed_in && index < RAMP_IN_FRAMES * SAMPLES_PER_FRAME; index++) {
        int mixed;

        mixed = grain[index] + last_frames_of_the_old_track[index];
        grain[index] = (short)(mixed > 32767 ? 32767 : mixed < -32768 ? -32768 : mixed);
    }
    old_track_is_mixed_in = 0;
}

static void play_one_grain(void)
{
    unsigned long long decode_started_us;
    unsigned long long decode_ended_us;

    note_window_start();
    decode_started_us = clock_now_us();
    music_source_fill(&track->source, grain, MUSIC_GRAIN_FRAMES);
    music_source_skip(&track->source, playback_speed_frames_to_skip(MUSIC_GRAIN_FRAMES, playback_speed_get()));
    decode_ended_us = clock_now_us();
    ramp_in_again_if_the_submit_will_miss_its_deadline(decode_ended_us);
    pcm_ramp_apply(&ramp, grain, MUSIC_GRAIN_FRAMES);
    mix_in_the_old_track();
    if (!submit_grain(decode_ended_us - decode_started_us)) {
        abandon_playback();
        return;
    }
    playback.decode_end_to_submit_us = playback.last_submit_started_us - decode_ended_us;
    if (track->source.has_ended) {
        audio_mailbox_lock();
        if (mailbox.generation == handled_generation) {
            mailbox.track_name[0] = '\0';
            mailbox.should_play = 0;
        }
        audio_mailbox_unlock();
        finish_playback("end");
    } else if (is_stopping && pcm_ramp_has_faded_out(&ramp)) {
        finish_playback("stop");
    }
}

static int open_port(void)
{
    struct audio_port_facts facts;
    int result;

    result = audio_port_open(AUDIO_PORT_MUSIC, MUSIC_RATE, MUSIC_GRAIN_FRAMES);
    if (result < 0) {
        run_log_write("music port_open_failed code=0x%08x", (unsigned int)result);
        return 0;
    }
    audio_port_read_facts(AUDIO_PORT_MUSIC, &facts);
    run_log_write(LOG_FOR_TOOLS_MUSIC_PORT, (unsigned int)result, facts.rate, facts.grain, facts.mode, facts.adopt);
    return 1;
}

static int rewind_the_track(int is_looping)
{
    if (!music_source_begin(&track->source, is_looping)) {
        run_log_write("music decoder_failed name=%s error=rewind", track->name);
        return 0;
    }
    return 1;
}

static void begin_playback(int is_looping)
{
    memset(&playback, 0, sizeof(playback));
    memset(&window, 0, sizeof(window));
    playback.started_us = clock_now_us();
    track->was_played = 1;
    is_playing = 1;
    is_stopping = 0;
    fade_generation = handled_generation;
    //* native func_0202a080 reaches only the track that is playing, so a new track drops older volume orders
    handled_volume_generation = wish_in_hand.volume_generation_before_the_track;
    run_log_write(LOG_FOR_TOOLS_MUSIC_STARTED, track->name, is_looping, logged_loop_start(&track->source), logged_loop_last(&track->source));
}

static void ramp_in(int start_gain, int fade_in_ticks)
{
    playing_gain = start_gain;
    begin_ramp(0, playing_gain, fade_in_ticks > 0 ? (unsigned int)fade_in_ticks * FRAMES_PER_TICK : RAMP_IN_FRAMES);
}

static void start_playing(int is_looping, int start_gain, int fade_in_ticks)
{
    if (!rewind_the_track(is_looping) || !open_port()) {
        return;
    }
    begin_playback(is_looping);
    memset(grain, 0, sizeof(grain));
    note_window_start();
    if (!submit_grain(0)) {
        abandon_playback();
        return;
    }
    ramp_in(start_gain, fade_in_ticks);
}

static void finish_the_wish(void)
{
    wish_waits_for_its_track = 0;
    publish_prepared_name(wish_in_hand.track_name);
    if (wish_in_hand.should_play && holds(track, wish_in_hand.track_name, wish_in_hand.folder)) {
        start_playing(wish_in_hand.is_looping, wish_in_hand.start_gain, wish_in_hand.fade_in_ticks);
    }
}

static void take_the_wish(const struct music_wish *wish)
{
    handled_generation = wish->generation;
    wish_in_hand = *wish;
    memory_tries = 0;
    track_ran_out_of_memory = 0;
    wish_loads_tried = 0;
}

static void act_on_wish(const struct music_wish *wish)
{
    take_the_wish(wish);
    if (wish->track_name[0] != '\0' && !holds(track, wish->track_name, wish->folder)) {
        wish_waits_for_its_track = 1;
        return;
    }
    finish_the_wish();
}

static void give_the_wish_its_track(void)
{
    if (holds(next_track, wish_in_hand.track_name, wish_in_hand.folder)) {
        swap_tracks();
        finish_the_wish();
    } else if (wish_loads_tried == 1 && load_ran_out_of_memory) {
        //* with memory for one song, the last one makes room
        wish_loads_tried = 2;
        release(track);
        swap_tracks();
        ask_for_track(wish_in_hand.track_name, wish_in_hand.folder);
    } else if (wish_loads_tried > 0) {
        track_ran_out_of_memory = load_ran_out_of_memory;
        retry_at_us = clock_now_us() + RETRY_AFTER_US;
        finish_the_wish();
    } else {
        wish_loads_tried = 1;
        keep_the_song_that_waits_for_its_cue();
        ask_for_track(wish_in_hand.track_name, wish_in_hand.folder);
    }
}

static void take_the_finished_load(void)
{
    if (__atomic_load_n(&track_load, __ATOMIC_ACQUIRE) != TRACK_LOAD_DONE) {
        return;
    }
    __atomic_store_n(&track_load, TRACK_LOAD_NONE, __ATOMIC_RELEASE);
    snprintf(name_that_failed, sizeof(name_that_failed), "%s", next_track->is_loaded ? "" : name_to_load);
}

static int load_ahead(const struct music_wish *wish, const char *song_to_expect)
{
    const char *name;

    name = wish->generation != handled_generation && wish->track_name[0] != '\0' ? wish->track_name : song_to_expect;
    if (name[0] == '\0' || loader_is_busy() || holds(track, name, wish->folder) || holds(next_track, name, wish->folder) || strcmp(name_that_failed, name) == 0) {
        return 0;
    }
    memory_tries = 0;
    ask_for_track(name, wish->folder);
    return 1;
}

static int next_song_is_ready(const struct music_wish *wish)
{
    return wish->should_play && (holds(track, wish->track_name, wish->folder) || (!loader_is_busy() && holds(next_track, wish->track_name, wish->folder)));
}

//* native func_0202a450 stops the old song and starts the new one in one call, so only a short crossfade is left
static void change_songs_without_a_gap(const struct music_wish *wish)
{
    struct playback_totals before;

    begin_ramp(ramp.gain, 0, RAMP_IN_FRAMES);
    music_source_fill(&track->source, last_frames_of_the_old_track, RAMP_IN_FRAMES);
    pcm_ramp_apply(&ramp, last_frames_of_the_old_track, RAMP_IN_FRAMES);
    log_window_if_any();
    mark_playback_stopped("stop");
    before = playback;
    take_the_wish(wish);
    if (!holds(track, wish->track_name, wish->folder)) {
        swap_tracks();
    }
    publish_prepared_name(wish->track_name);
    if (!rewind_the_track(wish->is_looping)) {
        audio_port_close(AUDIO_PORT_MUSIC);
        return;
    }
    begin_playback(wish->is_looping);
    playback.last_submit_ended_us = before.last_submit_ended_us;
    playback.decode_end_to_submit_us = before.decode_end_to_submit_us;
    playback.return_lateness_us = before.return_lateness_us;
    old_track_is_mixed_in = 1;
    ramp_in(wish->start_gain, wish->fade_in_ticks);
}

static void log_thread_facts_once(void)
{
    struct audio_thread_facts facts;

    if (thread_line_is_written) {
        return;
    }
    thread_line_is_written = 1;
    audio_thread_read_facts(&facts);
    run_log_write(LOG_FOR_TOOLS_MUSIC_THREAD, facts.priority, facts.cpu_mask, facts.cpu, facts.arm_mhz, facts.fpscr);
}

static int music_engine_step(void)
{
    struct music_wish wish;
    char song_to_expect[ASSET_NAME_MAX];

    log_thread_facts_once();
    read_mailbox(&wish, song_to_expect);
    take_the_finished_load();
    if (is_playing) {
        if (wish.generation != handled_generation && next_song_is_ready(&wish)) {
            change_songs_without_a_gap(&wish);
            if (!is_playing) {
                return 1;
            }
        } else if (wish.generation != fade_generation) {
            fade_generation = wish.generation;
            is_stopping = 1;
            begin_ramp(ramp.gain, 0, (unsigned int)wish.fade_ticks * FRAMES_PER_TICK);
        }
        if (wish.volume_generation != handled_volume_generation && !is_stopping) {
            handled_volume_generation = wish.volume_generation;
            playing_gain = wish.volume_gain;
            begin_ramp(ramp.gain, playing_gain, (unsigned int)wish.volume_ticks * FRAMES_PER_TICK);
        }
        if (wish.starve_ms > 0) {
            audio_thread_sleep_us((unsigned int)wish.starve_ms * 1000);
        }
        (void)load_ahead(&wish, song_to_expect);
        play_one_grain();
        return 1;
    }
    if (wish.should_shut_down && !loader_is_busy()) {
        release(track);
        release(next_track);
        return 0;
    }
    if (!wish.should_shut_down && wish.generation != handled_generation) {
        act_on_wish(&wish);
        if (!wish_waits_for_its_track) {
            return 1;
        }
    }
    if (wish_waits_for_its_track && !loader_is_busy()) {
        give_the_wish_its_track();
        return 1;
    }
    if (track_ran_out_of_memory && clock_now_us() >= retry_at_us) {
        track_ran_out_of_memory = 0;
        wish_waits_for_its_track = 1;
        wish_loads_tried = 0;
        return 1;
    }
    if (!wish_waits_for_its_track && !track_ran_out_of_memory && load_ahead(&wish, song_to_expect)) {
        return 1;
    }
    audio_thread_sleep_us(IDLE_SLEEP_US);
    return 1;
}
