#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host/host_platform.h"
#include "art_timeline_parts.h"
#include "audio_timeline.h"
#include "background_reader.h"
#include "clock.h"
#include "file.h"
#include "game_settings.h"
#include "input.h"
#include "renderer.h"
#include "run_log.h"
#include "script_machine.h"
#include "script_player.h"
#include "script_route_pad.h"
#include "texture_cache.h"
#include "texture_file.h"
#include "viewer_app.h"

#define FRAME_US 16667ULL
#define HELD_LOOP_US 5000ULL
#define DEVICE_BUDGET_BYTES 148897760u
#define NO_LIMIT_BUDGET_BYTES 4000000000u
#define WARM_UP_TICKS 1200u
#define QUIET_TICKS_BEFORE_A_NEW_USE 120u
#define NAME_SLOTS 65536u
#define LATE_NAME_MOST 64
#define NEVER 0xffffffffu

struct art_name {
    char name[ASSET_NAME_MAX];
    unsigned int last_use_tick;
    unsigned int last_planned_tick;
    unsigned int last_hold;
    unsigned int bytes;
};

struct timed_read {
    struct finished_read finished;
    unsigned long long ready_at_us;
};

struct script_holds {
    char name[ASSET_NAME_MAX];
    unsigned long long held_us;
    unsigned int holds;
    unsigned long long longest_us;
};

static struct art_name names[NAME_SLOTS];
static struct timed_read reads[BACKGROUND_READER_QUEUE_MAX];
static int read_count;
static unsigned long long reader_is_free_at_us;
static unsigned long long clock_us;
static int reads_take_time;
static int records_uses;
static int is_counting;
static const char *late_names[LATE_NAME_MOST];
static int late_name_count;
static unsigned int hold_number = 1;
static unsigned int random_state = 1;
static int pace_is_human;
static int rest_ticks;
static int was_reading;
static struct script_holds scripts[512];
static int script_count;
static struct input_state no_input;

static void advance_clock(unsigned long long elapsed_us)
{
    clock_us = clock_us + elapsed_us;
    host_clock_advance_us(elapsed_us);
}

static struct art_name *name_slot(const char *name)
{
    unsigned int hash;
    const char *letter;

    hash = 2166136261u;
    for (letter = name; *letter != '\0'; letter++) {
        hash = (hash ^ (unsigned char)*letter) * 16777619u;
    }
    for (hash = hash % NAME_SLOTS; names[hash].name[0] != '\0'; hash = (hash + 1) % NAME_SLOTS) {
        if (strcmp(names[hash].name, name) == 0) {
            return &names[hash];
        }
    }
    snprintf(names[hash].name, sizeof(names[hash].name), "%s", name);
    names[hash].last_use_tick = NEVER;
    names[hash].last_planned_tick = NEVER;
    return &names[hash];
}

const struct cached_texture *texture_cache_use_or_start_loading(const char *name)
{
    const struct cached_texture *texture;
    struct art_name *art;
    unsigned int tick;

    art = name_slot(name);
    tick = script_player_tick();
    if (records_uses && is_counting && (art->last_use_tick == NEVER || tick - art->last_use_tick > QUIET_TICKS_BEFORE_A_NEW_USE)) {
        printf("%u\tart %s\n", tick, name);
    }
    art->last_use_tick = tick;
    texture = timeline_cache_use(name);
    if (texture != NULL && texture->state == CACHED_TEXTURE_LOADING && art->last_hold != hold_number && late_name_count < LATE_NAME_MOST) {
        art->last_hold = hold_number;
        late_names[late_name_count] = art->name;
        late_name_count = late_name_count + 1;
    }
    return texture;
}

void read_ahead_note_mark(const char *what, const char *name, unsigned int tick)
{
    if (records_uses && is_counting && (strcmp(what, "script_begun") == 0 || strcmp(what, "act_begun") == 0 || strcmp(what, "talk_begun") == 0)) {
        printf("%u\tmark %s %s\n", tick, what, name);
    }
    timeline_note_mark(what, name, tick);
}

void texture_cache_keep_or_start_reading_ahead(const char *name)
{
    name_slot(name)->last_planned_tick = script_player_tick();
    timeline_cache_read_ahead(name);
}

static unsigned int random_below(unsigned int limit)
{
    random_state = random_state * 1103515245u + 12345u;
    return (random_state >> 16) % limit;
}

void script_route_pad_frame(struct script_route_pad *pad, const struct script_machine *machine, struct input_state *frame)
{
    if (pace_is_human) {
        int is_reading;

        is_reading = machine->talk.phase != SCRIPT_TALK_CLOSED || machine->narration.is_running;
        if (is_reading && !was_reading) {
            rest_ticks = (int)random_below(300);
        }
        was_reading = is_reading;
        pad->reads_at_once = (machine->tick / 1800u) % 3u == 0;
        if (is_reading && !pad->reads_at_once && rest_ticks > 0) {
            rest_ticks = rest_ticks - 1;
            memset(frame, 0, sizeof(*frame));
            return;
        }
    }
    timeline_route_pad_frame(pad, machine, frame);
}

int background_reader_start(void)
{
    read_count = 0;
    return 1;
}

// measured from 52,628 loads in a full session on the device
static unsigned long long card_time_us(unsigned int bytes)
{
    static const double sizes[] = { 0.0, 8600.0, 95000.0, 362000.0, 1120000.0, 4170000.0, 16777216.0 };
    static const double times[] = { 23000.0, 23800.0, 35600.0, 53500.0, 99500.0, 225700.0, 750000.0 };
    int index;

    for (index = 1; index < 6 && (double)bytes > sizes[index]; index++) {
    }
    return (unsigned long long)(times[index - 1] + (times[index] - times[index - 1]) * ((double)bytes - sizes[index - 1]) / (sizes[index] - sizes[index - 1]));
}

static void read_header_only(const char *path, struct finished_read *finished)
{
    unsigned char bytes[TEXTURE_FILE_HEADER_SIZE];
    unsigned int pixel_bytes;
    FILE *file;

    memset(finished, 0, sizeof(*finished));
    file = fopen(path, "rb");
    if (file == NULL || fread(bytes, 1, sizeof(bytes), file) != sizeof(bytes)) {
        finished->result = FILE_ERR_OPEN;
        if (file != NULL) {
            fclose(file);
        }
        return;
    }
    fclose(file);
    bytes[13] = 0;
    pixel_bytes = (unsigned int)bytes[16] | ((unsigned int)bytes[17] << 8) | ((unsigned int)bytes[18] << 16) | ((unsigned int)bytes[19] << 24);
    finished->size = TEXTURE_FILE_HEADER_SIZE + pixel_bytes;
    finished->data = calloc(1, finished->size);
    memcpy(finished->data, bytes, sizeof(bytes));
    finished->result = FILE_OK;
}

int background_reader_submit(unsigned int request_id, const char *path, int grayscale_level)
{
    struct timed_read *read;

    (void)grayscale_level;
    if (read_count >= BACKGROUND_READER_QUEUE_MAX) {
        return 0;
    }
    read = &reads[read_count];
    read_header_only(path, &read->finished);
    read->finished.request_id = request_id;
    if (reader_is_free_at_us < clock_us) {
        reader_is_free_at_us = clock_us;
    }
    if (reads_take_time) {
        reader_is_free_at_us = reader_is_free_at_us + card_time_us(read->finished.size);
    }
    read->ready_at_us = reader_is_free_at_us;
    read_count = read_count + 1;
    return 1;
}

static void pop_first_read(struct finished_read *finished)
{
    *finished = reads[0].finished;
    read_count = read_count - 1;
    memmove(&reads[0], &reads[1], (size_t)read_count * sizeof(reads[0]));
}

int background_reader_take_finished(struct finished_read *finished)
{
    if (read_count == 0 || reads[0].ready_at_us > clock_us) {
        return 0;
    }
    pop_first_read(finished);
    return 1;
}

void background_reader_wait_for_finished(struct finished_read *finished)
{
    pop_first_read(finished);
}

struct audio_timeline_moment audio_timeline_now(void)
{
    struct audio_timeline_moment moment;

    moment.now_us = clock_us;
    moment.tick = script_player_tick();
    moment.script_name = script_player_script_name();
    moment.is_counting = is_counting && !records_uses;
    return moment;
}

static void record_audio(const char *line)
{
    struct art_name *sound;
    char name[ASSET_NAME_MAX];
    unsigned int tick;

    if (!records_uses || !is_counting) {
        return;
    }
    if (sscanf(line, "cue tick=%u kind=music name=%63s", &tick, name) == 2) {
        printf("%u\tmusic %s\n", tick, name);
        return;
    }
    if (sscanf(line, "cue tick=%u kind=sound name=%63s", &tick, name) != 2) {
        return;
    }
    sound = name_slot(name);
    if (sound->last_use_tick == NEVER || tick - sound->last_use_tick > QUIET_TICKS_BEFORE_A_NEW_USE) {
        printf("%u\tsound %s\n", tick, name);
    }
    sound->last_use_tick = tick;
}

static void note_log_line(const char *line)
{
    record_audio(line);
    if (strncmp(line, "script problem", 14) == 0 || strncmp(line, "animation read_from_card", 24) == 0 || strncmp(line, "texture_cache", 13) == 0) {
        fprintf(stderr, "%u %s\n", script_player_tick(), line);
    }
}

static struct script_holds *holds_of(const char *name)
{
    int index;

    for (index = 0; index < script_count; index++) {
        if (strcmp(scripts[index].name, name) == 0) {
            return &scripts[index];
        }
    }
    snprintf(scripts[script_count].name, sizeof(scripts[script_count].name), "%s", name);
    script_count = script_count + 1;
    return &scripts[script_count - 1];
}

static void note_hold_started(void)
{
    int index;

    for (index = 0; index < late_name_count; index++) {
        const struct art_name *art;

        art = name_slot(late_names[index]);
        printf("late %u %s %s planned_ticks_ago=%d\n", script_player_tick(), script_player_script_name(), art->name, art->last_planned_tick == NEVER ? -1 : (int)(script_player_tick() - art->last_planned_tick));
    }
}

static void add_hold(unsigned long long held_us)
{
    struct script_holds *holds;

    holds = holds_of(script_player_script_name());
    holds->held_us = holds->held_us + held_us;
    holds->holds = holds->holds + 1;
    if (held_us > holds->longest_us) {
        holds->longest_us = held_us;
    }
    printf("hold %u %s us=%llu\n", script_player_tick(), holds->name, held_us);
    hold_number = hold_number + 1;
}

static int number_after(int count, char **arguments, const char *name, int otherwise)
{
    int index;

    for (index = 2; index + 1 < count; index++) {
        if (strcmp(arguments[index], name) == 0) {
            return atoi(arguments[index + 1]);
        }
    }
    return otherwise;
}

int main(int argument_count, char **arguments)
{
    static const struct renderer_color black = { 0.0f, 0.0f, 0.0f, 1.0f };
    unsigned long long elapsed_us;
    unsigned long long held_us;
    unsigned long long counted_us;
    unsigned int from_tick;
    unsigned int to_tick;
    int has_begun;
    int seed;
    int index;

    if (argument_count < 2) {
        fprintf(stderr, "usage: art_timeline <set folder> [--record 1] [--from tick] [--to tick] [--pace-seed N] [--one-song-buffer 1] [--arranged-music 1] [--picture-bytes N]\n");
        return 2;
    }
    records_uses = number_after(argument_count, arguments, "--record", 0);
    from_tick = (unsigned int)number_after(argument_count, arguments, "--from", 0);
    to_tick = (unsigned int)number_after(argument_count, arguments, "--to", 100000000);
    seed = number_after(argument_count, arguments, "--pace-seed", 0);
    pace_is_human = seed > 0;
    random_state = (unsigned int)seed;
    host_files_keep_device_files_in(getenv("TMPDIR") != NULL ? getenv("TMPDIR") : "/tmp");
    run_log_watch(note_log_line);
    renderer_init();
    game_settings_defaults(game_settings_now());
    audio_timeline_use_one_song_buffer(number_after(argument_count, arguments, "--one-song-buffer", 0));
    viewer_app_start(arguments[1]);
    game_settings_now()->music_type = number_after(argument_count, arguments, "--arranged-music", 0) ? GAME_MUSIC_ARRANGED : GAME_MUSIC_ORIGINAL;
    game_settings_apply();
    texture_cache_set_budget(records_uses ? NO_LIMIT_BUDGET_BYTES : (unsigned int)number_after(argument_count, arguments, "--picture-bytes", DEVICE_BUDGET_BYTES));
    viewer_app_play_script("route");
    script_player_set_auto_play(1);
    elapsed_us = FRAME_US;
    held_us = 0;
    counted_us = 0;
    has_begun = 0;
    while (script_player_status() != SCENE_PLAYER_FINISHED && (!has_begun || script_player_is_active()) && script_player_tick() < to_tick) {
        int is_drawing;

        has_begun = has_begun || script_player_is_active();
        is_drawing = script_player_tick() + WARM_UP_TICKS >= from_tick && script_player_status() == SCENE_PLAYER_RUNNING;
        reads_take_time = is_drawing && !records_uses;
        is_counting = script_player_tick() >= from_tick && script_player_status() == SCENE_PLAYER_RUNNING;
        late_name_count = 0;
        advance_clock(elapsed_us);
        audio_timeline_step();
        viewer_app_update(&no_input, elapsed_us);
        if (script_player_is_holding_for_art() && is_drawing) {
            if (is_counting && !records_uses) {
                note_hold_started();
            }
            elapsed_us = HELD_LOOP_US;
            held_us = held_us + elapsed_us;
            continue;
        }
        if (held_us > 0 && is_counting && !records_uses) {
            add_hold(held_us);
            counted_us = counted_us + held_us;
        }
        held_us = 0;
        elapsed_us = FRAME_US;
        if (is_drawing) {
            renderer_begin_frame(black);
            viewer_app_draw();
            renderer_end_frame();
        }
    }
    for (index = 0; index < script_count && !records_uses; index++) {
        printf("scene %s held_us=%llu holds=%u longest_us=%llu\n", scripts[index].name, scripts[index].held_us, scripts[index].holds, scripts[index].longest_us);
    }
    if (!records_uses) {
        audio_timeline_print_totals();
    }
    fprintf(stderr, "ended tick=%u held_us=%llu\n", script_player_tick(), counted_us);
    return 0;
}
