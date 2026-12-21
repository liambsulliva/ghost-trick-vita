#include <stdio.h>
#include <string.h>
#include "asset_name.h"
#include "audio_timeline.h"
#include "file.h"
#include "file_path.h"
#include "held_memory.h"
#include "music_engine.h"
#include "sound_engine.h"

#define LATE_US 100000ULL
#define BYTES_PER_FRAME 4u
#define LAST_PAGE_BYTES 65536
#define CLIP_QUEUE_MOST 256

//* the slowest 5% of 520 song loads and the average of 200 sound loads in the device logs
#define SONG_READ_AND_OPEN_US_PER_BYTE 0.31
#define SOUND_READ_US 77000ULL
#define SOUND_FIRST_CHUNK_US 25000ULL
#define SOUND_DECODE_US 62000ULL
#define SOUND_DECODE_US_PER_FRAME 1.054

//* a block of music lasts 93 ms, and closing the port for a song that isn't ready took 260 ms
#define SONG_BLOCK_US 92880ULL
#define SONG_STOP_US 260000ULL
#define SILENT_WORKER_US 10000ULL

struct timed_clip {
    char name[ASSET_NAME_MAX];
    unsigned int frames;
    unsigned long long starts_at_us;
    unsigned long long done_at_us;
    unsigned long long last_used_us;
};

struct timed_song {
    char name[ASSET_NAME_MAX];
    int was_played;
};

static struct timed_clip clips[SOUND_CLIP_MAX];
static char waiting_clips[CLIP_QUEUE_MOST][ASSET_NAME_MAX];
static int waiting_clip_count;
static unsigned long long clip_loader_is_free_at_us;
static char sound_folder_now[FILE_PATH_MAX];

static struct timed_song songs[2];
static char music_folder_now[FILE_PATH_MAX];
static int playing_slot = -1;
static int last_slot;
static int loading_slot = -1;
static unsigned long long song_is_loaded_at_us;
static unsigned long long silent_from_us;
static char expected_song[ASSET_NAME_MAX];
static char wanted_song[ASSET_NAME_MAX];
static int wanted_song_plays;
static struct audio_timeline_moment wanted_at;
static int wanted_during_a_song;
static int has_one_song_buffer;

static unsigned int sound_starts;
static unsigned int late_sounds;
static unsigned int song_starts;
static unsigned int song_changes;
static unsigned int late_songs;

void timeline_music_init(const char *music_folder);
void timeline_music_use_folder(const char *music_folder);
void timeline_music_prepare(const char *name);
void timeline_music_read_ahead(const char *name);
void timeline_music_play(const char *name, int is_looping);
void timeline_music_play_at(const char *name, int is_looping, int volume_out_of_256, int fade_in_ticks);
void timeline_music_stop(int fade_ticks);
void timeline_sound_init(const char *sound_folder);
void timeline_sound_prepare(const char *name);
unsigned int timeline_sound_start(const struct sound_request *request);

void audio_timeline_use_one_song_buffer(int is_on)
{
    has_one_song_buffer = is_on;
}

static FILE *open_ogg(const char *folder, const char *name)
{
    char path[FILE_PATH_MAX];

    return file_path_join(path, folder, name, ".ogg") ? fopen(path, "rb") : NULL;
}

static unsigned int bytes_of_song(const char *name)
{
    FILE *file;
    long size;

    file = open_ogg(music_folder_now, name);
    if (file == NULL) {
        return 0;
    }
    fseek(file, 0, SEEK_END);
    size = ftell(file);
    fclose(file);
    return (unsigned int)size;
}

static unsigned int frames_of_sound(const char *name)
{
    static unsigned char tail[LAST_PAGE_BYTES];
    FILE *file;
    long size;
    int count;
    int at;

    file = open_ogg(sound_folder_now, name);
    if (file == NULL) {
        return 0;
    }
    fseek(file, 0, SEEK_END);
    size = ftell(file);
    fseek(file, size > LAST_PAGE_BYTES ? size - LAST_PAGE_BYTES : 0, SEEK_SET);
    count = (int)fread(tail, 1, sizeof(tail), file);
    fclose(file);
    for (at = count - 14; at >= 0; at--) {
        if (memcmp(&tail[at], "OggS", 4) == 0) {
            return (unsigned int)tail[at + 6] | ((unsigned int)tail[at + 7] << 8) | ((unsigned int)tail[at + 8] << 16) | ((unsigned int)tail[at + 9] << 24);
        }
    }
    return 0;
}

static struct timed_clip *find_timed_clip(const char *name)
{
    int index;

    for (index = 0; index < SOUND_CLIP_MAX; index++) {
        if (clips[index].name[0] != '\0' && strcmp(clips[index].name, name) == 0) {
            return &clips[index];
        }
    }
    return NULL;
}

static struct timed_clip *make_room_for(unsigned int frames)
{
    struct timed_clip *oldest;
    struct timed_clip *empty;
    unsigned long long bytes;
    int index;

    do {
        oldest = NULL;
        empty = NULL;
        bytes = (unsigned long long)frames * BYTES_PER_FRAME;
        for (index = 0; index < SOUND_CLIP_MAX; index++) {
            if (clips[index].name[0] == '\0') {
                empty = &clips[index];
                continue;
            }
            bytes = bytes + (unsigned long long)clips[index].frames * BYTES_PER_FRAME;
            if (oldest == NULL || clips[index].last_used_us < oldest->last_used_us) {
                oldest = &clips[index];
            }
        }
        if (empty != NULL && bytes <= HELD_CLIPS_BYTES) {
            return empty;
        }
        if (oldest != NULL) {
            oldest->name[0] = '\0';
        }
    } while (oldest != NULL);
    return empty;
}

static struct timed_clip *load_timed_clip(const char *name, unsigned long long now_us)
{
    struct timed_clip *clip;
    unsigned int frames;

    frames = frames_of_sound(name);
    clip = frames > 0 ? make_room_for(frames) : NULL;
    if (clip == NULL) {
        return NULL;
    }
    if (clip_loader_is_free_at_us < now_us) {
        clip_loader_is_free_at_us = now_us;
    }
    snprintf(clip->name, sizeof(clip->name), "%s", name);
    clip->frames = frames;
    clip->last_used_us = now_us;
    clip->starts_at_us = clip_loader_is_free_at_us + SOUND_READ_US + SOUND_FIRST_CHUNK_US;
    clip->done_at_us = clip_loader_is_free_at_us + SOUND_READ_US + SOUND_DECODE_US + (unsigned long long)(SOUND_DECODE_US_PER_FRAME * frames);
    clip_loader_is_free_at_us = clip->done_at_us;
    return clip;
}

static void load_waiting_clips(unsigned long long now_us)
{
    while (waiting_clip_count > 0 && clip_loader_is_free_at_us <= now_us) {
        char name[ASSET_NAME_MAX];

        snprintf(name, sizeof(name), "%s", waiting_clips[0]);
        waiting_clip_count = waiting_clip_count - 1;
        memmove(waiting_clips[0], waiting_clips[1], (size_t)waiting_clip_count * sizeof(waiting_clips[0]));
        if (find_timed_clip(name) == NULL) {
            (void)load_timed_clip(name, now_us);
        }
    }
}

void sound_engine_init(const char *sound_folder)
{
    snprintf(sound_folder_now, sizeof(sound_folder_now), "%s", sound_folder);
    memset(clips, 0, sizeof(clips));
    waiting_clip_count = 0;
    timeline_sound_init(sound_folder);
}

void sound_request_prepare(const char *name)
{
    struct timed_clip *clip;
    int index;

    timeline_sound_prepare(name);
    clip = find_timed_clip(name);
    if (clip != NULL) {
        clip->last_used_us = audio_timeline_now().now_us;
        return;
    }
    for (index = 0; index < waiting_clip_count; index++) {
        if (strcmp(waiting_clips[index], name) == 0) {
            return;
        }
    }
    if (waiting_clip_count < CLIP_QUEUE_MOST) {
        snprintf(waiting_clips[waiting_clip_count], ASSET_NAME_MAX, "%s", name);
        waiting_clip_count = waiting_clip_count + 1;
    }
}

unsigned int sound_request_start(const struct sound_request *request)
{
    struct audio_timeline_moment moment;
    struct timed_clip *clip;

    moment = audio_timeline_now();
    clip = find_timed_clip(request->name);
    if (clip == NULL) {
        clip = load_timed_clip(request->name, moment.now_us);
    }
    if (clip != NULL) {
        clip->last_used_us = moment.now_us;
    }
    if (moment.is_counting && clip != NULL) {
        sound_starts = sound_starts + 1;
        if (clip->starts_at_us >= moment.now_us + LATE_US) {
            late_sounds = late_sounds + 1;
            printf("late_sound %u %s %s ms=%llu\n", moment.tick, moment.script_name, request->name, (clip->starts_at_us - moment.now_us) / 1000);
        }
    }
    return timeline_sound_start(request);
}

void sound_request_play(const char *name)
{
    struct sound_request request;

    memset(&request, 0, sizeof(request));
    request.name = name;
    request.loop_tag = "";
    request.volume = SOUND_VOLUME_FULL;
    (void)sound_request_start(&request);
}

static int slot_with(const char *name)
{
    int slot;

    for (slot = 0; slot < 2; slot++) {
        if (slot != loading_slot && songs[slot].name[0] != '\0' && strcmp(songs[slot].name, name) == 0) {
            return slot;
        }
    }
    return -1;
}

static void start_wanted_song(int slot, unsigned long long now_us)
{
    unsigned long long starts_at_us;
    unsigned long long waited_us;

    starts_at_us = wanted_at.now_us + (wanted_during_a_song ? SONG_BLOCK_US : SILENT_WORKER_US);
    if (has_one_song_buffer && wanted_during_a_song) {
        starts_at_us = wanted_at.now_us + SONG_STOP_US;
    }
    if (now_us > wanted_at.now_us && song_is_loaded_at_us > starts_at_us) {
        starts_at_us = song_is_loaded_at_us;
    }
    songs[slot].was_played = 1;
    playing_slot = slot;
    last_slot = slot;
    waited_us = starts_at_us - wanted_at.now_us;
    if (wanted_at.is_counting) {
        song_starts = song_starts + 1;
        song_changes = song_changes + (unsigned int)wanted_during_a_song;
        if (waited_us >= LATE_US) {
            late_songs = late_songs + 1;
            printf("late_song %u %s %s ms=%llu during_a_song=%d\n", wanted_at.tick, wanted_at.script_name, wanted_song, waited_us / 1000, wanted_during_a_song);
        }
    }
    wanted_song[0] = '\0';
}

static void load_song(const char *name, unsigned long long now_us)
{
    unsigned int bytes;

    bytes = bytes_of_song(name);
    if (bytes == 0) {
        return;
    }
    loading_slot = has_one_song_buffer ? 0 : 1 - last_slot;
    if (!has_one_song_buffer && playing_slot < 0 && wanted_song[0] != '\0' && songs[loading_slot].name[0] != '\0' && !songs[loading_slot].was_played && (songs[last_slot].was_played || songs[last_slot].name[0] == '\0')) {
        loading_slot = last_slot;
    }
    songs[loading_slot].was_played = 0;
    snprintf(songs[loading_slot].name, sizeof(songs[loading_slot].name), "%s", name);
    song_is_loaded_at_us = now_us + (unsigned long long)(SONG_READ_AND_OPEN_US_PER_BYTE * bytes);
}

void audio_timeline_step(void)
{
    unsigned long long now_us;
    const char *name;
    int slot;

    now_us = audio_timeline_now().now_us;
    load_waiting_clips(now_us);
    if (loading_slot >= 0 && song_is_loaded_at_us <= now_us) {
        loading_slot = -1;
    }
    if (wanted_song[0] != '\0') {
        slot = slot_with(wanted_song);
        if (slot >= 0) {
            if (wanted_song_plays) {
                start_wanted_song(slot, now_us);
            } else {
                last_slot = slot;
                wanted_song[0] = '\0';
            }
        }
    }
    name = wanted_song[0] != '\0' ? wanted_song : expected_song;
    if (name[0] == '\0' || loading_slot >= 0 || slot_with(name) >= 0) {
        return;
    }
    if (has_one_song_buffer && (playing_slot >= 0 || now_us < silent_from_us)) {
        return;
    }
    load_song(name, now_us);
}

static void want_song(const char *name, int plays)
{
    wanted_at = audio_timeline_now();
    wanted_during_a_song = playing_slot >= 0 || wanted_at.now_us < silent_from_us;
    if (playing_slot >= 0) {
        silent_from_us = wanted_at.now_us + SONG_STOP_US;
    }
    playing_slot = -1;
    expected_song[0] = '\0';
    snprintf(wanted_song, sizeof(wanted_song), "%s", name);
    wanted_song_plays = plays;
    audio_timeline_step();
}

void music_engine_init(const char *music_folder)
{
    snprintf(music_folder_now, sizeof(music_folder_now), "%s", music_folder);
    timeline_music_init(music_folder);
}

void music_engine_use_folder(const char *music_folder)
{
    if (strcmp(music_folder_now, music_folder) != 0) {
        snprintf(music_folder_now, sizeof(music_folder_now), "%s", music_folder);
        memset(songs, 0, sizeof(songs));
    }
    timeline_music_use_folder(music_folder);
}

void music_request_prepare(const char *name)
{
    want_song(name, 0);
    timeline_music_prepare(name);
}

void music_read_ahead(const char *name)
{
    if (!has_one_song_buffer || (wanted_song[0] == '\0' && playing_slot < 0)) {
        snprintf(expected_song, sizeof(expected_song), "%s", name);
    }
    timeline_music_read_ahead(name);
}

void music_request_play(const char *name, int is_looping)
{
    want_song(name, 1);
    timeline_music_play(name, is_looping);
}

void music_request_play_at(const char *name, int is_looping, int volume_out_of_256, int fade_in_ticks)
{
    want_song(name, 1);
    timeline_music_play_at(name, is_looping, volume_out_of_256, fade_in_ticks);
}

void music_request_stop(int fade_ticks)
{
    if (playing_slot >= 0) {
        silent_from_us = audio_timeline_now().now_us + SONG_STOP_US + (unsigned long long)fade_ticks * 1000000ULL / 60ULL;
        playing_slot = -1;
    }
    wanted_song[0] = '\0';
    expected_song[0] = '\0';
    timeline_music_stop(fade_ticks);
}

void audio_timeline_print_totals(void)
{
    printf("audio sounds=%u late_sounds=%u songs=%u song_changes=%u late_songs=%u\n", sound_starts, late_sounds, song_starts, song_changes, late_songs);
}
