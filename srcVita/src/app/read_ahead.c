#include <stdio.h>
#include <string.h>
#include "asset_name.h"
#include "crc32.h"
#include "music_engine.h"
#include "read_ahead.h"
#include "run_log.h"
#include "sound_engine.h"
#include "text_lines.h"
#include "texture_cache.h"

#define READ_AHEAD_NAME_MAX 48
#define READ_AHEAD_LINE_MAX 192
#define READ_AHEAD_NEXT_SCAN "next %47s"
#define READ_AHEAD_NEXT_PREFIX "next "
#define READ_AHEAD_NEXT_FOR_SCAN "next_for %d %47s"
#define SCENE_LINE "scene "
#define ART_LINE "art "
#define SOUND_LINE "sound "
#define MUSIC_LINE "music "
#define NO_POINT -1
#define NO_LINE 0xffffffffu
#define NO_CHAPTER_MARK -1

/*
 * The timeline lists, in the order a whole-game replay used them, the art and sounds of each scene.
 * Its lines are "scene <tick> <script>", "act <tick> <act>", "art <tick> <texture>" and
 * "sound <tick> <sound>". Scenes and acts are the points a player passes too, so each one says
 * where in the timeline the player is.
 */
struct timeline_point {
    unsigned int tick;
    unsigned int name_hash;
    unsigned int line_start;
    int scene;
};

struct read_ahead_plan {
    char script_name[READ_AHEAD_NAME_MAX];
    const char *text;
    unsigned int text_size;
};

static struct timeline_point points[READ_AHEAD_POINT_MAX];
static int point_count;
static const char *timeline;
static unsigned int timeline_size;
static int current_point = NO_POINT;
static unsigned int reached_at_tick;
static unsigned int window_start;
static int steps_until_sounds_are_asked;
//* the plan's clock can pass a cue before the player does, so a song waits here until the script plays it
static unsigned int waiting_song_line = NO_LINE;
static unsigned int first_unplayed_line;
static struct read_ahead_plan plans[READ_AHEAD_PLAN_MAX];
static int plan_count;
static char next_script[READ_AHEAD_NAME_MAX];
static unsigned int lookahead_ticks = READ_AHEAD_LOOKAHEAD_TICKS;

static void forget_the_songs(void)
{
    waiting_song_line = NO_LINE;
    first_unplayed_line = 0;
}

void read_ahead_clear(void)
{
    forget_the_songs();
    point_count = 0;
    timeline = NULL;
    timeline_size = 0;
    current_point = NO_POINT;
    plan_count = 0;
    next_script[0] = '\0';
}

static unsigned int hash_of(const char *name, unsigned int length)
{
    return crc32_add(0u, (const unsigned char *)name, length);
}

static unsigned int end_of_line(unsigned int line_start)
{
    const char *end;

    end = memchr(&timeline[line_start], '\n', timeline_size - line_start);
    return end == NULL ? timeline_size : (unsigned int)(end - timeline);
}

static int read_line(unsigned int line_start, unsigned int line_end, unsigned int *tick, const char **name, unsigned int *name_length)
{
    const char *text;
    const char *end;

    text = memchr(&timeline[line_start], ' ', line_end - line_start);
    end = &timeline[line_end];
    if (text == NULL) {
        return 0;
    }
    *tick = 0;
    for (text = text + 1; text < end && *text >= '0' && *text <= '9'; text++) {
        *tick = *tick * 10u + (unsigned int)(*text - '0');
    }
    if (text >= end || *text != ' ') {
        return 0;
    }
    *name = text + 1;
    *name_length = (unsigned int)(end - *name);
    return *name_length > 0;
}

static int line_is(unsigned int line_start, unsigned int line_end, const char *kind)
{
    unsigned int length;

    length = (unsigned int)strlen(kind);
    return line_end - line_start > length && memcmp(&timeline[line_start], kind, length) == 0;
}

int read_ahead_use_timeline(const char *text, unsigned int text_size)
{
    unsigned int line_start;
    unsigned int line_end;
    int scene;

    timeline = text;
    timeline_size = text_size;
    point_count = 0;
    current_point = NO_POINT;
    forget_the_songs();
    scene = NO_POINT;
    for (line_start = 0; line_start < text_size; line_start = line_end + 1) {
        struct timeline_point *point;
        const char *name;
        unsigned int name_length;

        line_end = end_of_line(line_start);
        if (line_end - line_start < 5 || line_is(line_start, line_end, ART_LINE) || line_is(line_start, line_end, SOUND_LINE) || line_is(line_start, line_end, MUSIC_LINE)) {
            continue;
        }
        if (point_count >= READ_AHEAD_POINT_MAX) {
            run_log_write("read_ahead timeline_is_cut points=%d", point_count);
            break;
        }
        point = &points[point_count];
        if (!read_line(line_start, line_end, &point->tick, &name, &name_length)) {
            continue;
        }
        if (memcmp(&text[line_start], "scene ", 6) == 0) {
            scene = point_count;
        }
        point->name_hash = hash_of(name, name_length);
        point->line_start = line_start;
        point->scene = scene;
        point_count = point_count + 1;
    }
    return point_count;
}

void read_ahead_add_text(const char *script_name, const char *text, unsigned int text_size)
{
    struct read_ahead_plan *plan;

    if (plan_count >= READ_AHEAD_PLAN_MAX) {
        return;
    }
    plan = &plans[plan_count];
    snprintf(plan->script_name, sizeof(plan->script_name), "%s", script_name);
    plan->text = text;
    plan->text_size = text_size;
    plan_count = plan_count + 1;
}

const char *read_ahead_next_script_of(const char *script_name, int chapter_mark)
{
    static char named_next[READ_AHEAD_NAME_MAX];
    char marked_next[READ_AHEAD_NAME_MAX];
    char line[READ_AHEAD_LINE_MAX];
    unsigned int offset;
    int mark;
    int index;

    named_next[0] = '\0';
    for (index = 0; index < plan_count; index++) {
        if (strcmp(plans[index].script_name, script_name) != 0) {
            continue;
        }
        offset = 0;
        while (offset < plans[index].text_size) {
            offset = text_lines_read_next(plans[index].text, plans[index].text_size, offset, line, sizeof(line));
            if (sscanf(line, READ_AHEAD_NEXT_FOR_SCAN, &mark, marked_next) == 2) {
                if (mark == chapter_mark) {
                    snprintf(named_next, sizeof(named_next), "%s", marked_next);
                    return named_next;
                }
            } else if (strncmp(line, READ_AHEAD_NEXT_PREFIX, strlen(READ_AHEAD_NEXT_PREFIX)) == 0 && named_next[0] == '\0') {
                (void)sscanf(line, READ_AHEAD_NEXT_SCAN, named_next);
            }
        }
        return named_next;
    }
    return named_next;
}

const char *read_ahead_next_script(void)
{
    return next_script;
}

unsigned int read_ahead_planned_tick(unsigned int tick)
{
    unsigned int planned;
    int next;

    if (current_point == NO_POINT) {
        return 0;
    }
    planned = points[current_point].tick + (tick > reached_at_tick ? tick - reached_at_tick : 0u);
    for (next = current_point + 1; next < point_count && points[next].tick <= points[current_point].tick; next++) {
    }
    if (next < point_count && planned > points[next].tick) {
        return points[next].tick;
    }
    return planned;
}

static unsigned int distance(unsigned int first, unsigned int second)
{
    return first > second ? first - second : second - first;
}

static int nearest_point(unsigned int name_hash, int is_scene, unsigned int planned_tick)
{
    int scene;
    int nearest;
    int index;

    scene = current_point == NO_POINT ? NO_POINT : points[current_point].scene;
    nearest = NO_POINT;
    for (index = is_scene ? 0 : scene; index < point_count && (is_scene || points[index].scene == scene); index++) {
        if (points[index].name_hash != name_hash || (points[index].scene == index) != is_scene) {
            continue;
        }
        if (nearest == NO_POINT || distance(points[index].tick, planned_tick) < distance(points[nearest].tick, planned_tick)) {
            nearest = index;
        }
    }
    return nearest;
}

static void move_to(int point, unsigned int tick)
{
    unsigned int kept_from;
    int index;

    if (current_point == NO_POINT || point == NO_POINT || points[point].scene != points[current_point].scene) {
        steps_until_sounds_are_asked = 0;
    }
    current_point = point;
    reached_at_tick = tick;
    if (point == NO_POINT) {
        return;
    }
    kept_from = points[point].tick > READ_AHEAD_KEEP_BEHIND_TICKS ? points[point].tick - READ_AHEAD_KEEP_BEHIND_TICKS : 0u;
    for (index = point; index > 0 && points[index].tick > kept_from; index--) {
    }
    window_start = points[index].line_start;
    if (first_unplayed_line > points[point].line_start) {
        forget_the_songs();
    }
    if (waiting_song_line != NO_LINE && waiting_song_line < points[points[point].scene].line_start) {
        waiting_song_line = NO_LINE;
    }
}

static int copy_name(char *copy, const char *name, unsigned int name_length)
{
    if (name_length >= ASSET_NAME_MAX) {
        return 0;
    }
    memcpy(copy, name, name_length);
    copy[name_length] = '\0';
    return 1;
}

void read_ahead_note_song(const char *name, unsigned int tick)
{
    char planned_name[ASSET_NAME_MAX];
    const char *text;
    unsigned int last_tick;
    unsigned int line_start;
    unsigned int line_end;
    unsigned int due_tick;
    unsigned int length;

    if (current_point == NO_POINT) {
        return;
    }
    last_tick = read_ahead_planned_tick(tick) + lookahead_ticks;
    line_start = waiting_song_line < window_start ? waiting_song_line : window_start;
    waiting_song_line = NO_LINE;
    for (; line_start < timeline_size; line_start = line_end + 1) {
        line_end = end_of_line(line_start);
        if (line_end == line_start || !read_line(line_start, line_end, &due_tick, &text, &length)) {
            continue;
        }
        if (due_tick > last_tick) {
            return;
        }
        if (line_start >= first_unplayed_line && line_is(line_start, line_end, MUSIC_LINE) && copy_name(planned_name, text, length) && strcmp(planned_name, name) == 0) {
            first_unplayed_line = line_end + 1;
            return;
        }
    }
}

static int keep_the_waiting_song(unsigned int planned_tick)
{
    char name[ASSET_NAME_MAX];
    const char *text;
    unsigned int due_tick;
    unsigned int length;

    if (waiting_song_line == NO_LINE || !read_line(waiting_song_line, end_of_line(waiting_song_line), &due_tick, &text, &length) || due_tick + lookahead_ticks < planned_tick || !copy_name(name, text, length)) {
        waiting_song_line = NO_LINE;
        return 0;
    }
    music_read_ahead(name);
    return 1;
}

void read_ahead_note_mark(const char *what, const char *name, unsigned int tick)
{
    unsigned int name_hash;
    int point;

    name_hash = hash_of(name, (unsigned int)strlen(name));
    if (strcmp(what, "script_begun") == 0) {
        snprintf(next_script, sizeof(next_script), "%s", read_ahead_next_script_of(name, NO_CHAPTER_MARK));
        move_to(nearest_point(name_hash, 1, read_ahead_planned_tick(tick)), tick);
        return;
    }
    if ((strcmp(what, "act_begun") == 0 || strcmp(what, "talk_begun") == 0) && current_point != NO_POINT) {
        point = nearest_point(name_hash, 0, read_ahead_planned_tick(tick));
        if (point != NO_POINT) {
            move_to(point, tick);
        }
    }
}

void read_ahead_set_lookahead_scale(int scale)
{
    lookahead_ticks = READ_AHEAD_LOOKAHEAD_TICKS * (unsigned int)(scale > 1 ? scale : 1);
}

//* finds the next sound or the first song a start waits for, and returns 0 when there are no more
static int next_start_cue(int scene, unsigned int *line_start, int *is_song, int *song_is_found, char *name)
{
    const char *text;
    unsigned int line_end;
    unsigned int due_tick;
    unsigned int length;
    unsigned int start_tick;

    start_tick = points[scene].tick;
    while (*line_start < timeline_size) {
        line_end = end_of_line(*line_start);
        if (line_end > *line_start && read_line(*line_start, line_end, &due_tick, &text, &length)) {
            if (due_tick > start_tick + READ_AHEAD_START_SONG_TICKS) {
                return 0;
            }
            *is_song = !*song_is_found && line_is(*line_start, line_end, MUSIC_LINE);
            if ((*is_song || (due_tick <= start_tick + READ_AHEAD_START_SOUND_TICKS && line_is(*line_start, line_end, SOUND_LINE))) && copy_name(name, text, length)) {
                *song_is_found = *song_is_found || *is_song;
                *line_start = line_end + 1;
                return 1;
            }
        }
        *line_start = line_end + 1;
    }
    return 0;
}

static int scene_of_start(const char *script_name)
{
    return nearest_point(hash_of(script_name, (unsigned int)strlen(script_name)), 1, 0u);
}

//* a script that asks for the song already playing changes nothing, so the plan lists that song in an earlier scene
static int song_playing_before(unsigned int line_start, char *name)
{
    const char *text;
    unsigned int line_end;
    unsigned int due_tick;
    unsigned int length;

    while (line_start > 0) {
        line_end = line_start - 1;
        for (line_start = line_end; line_start > 0 && timeline[line_start - 1] != '\n'; line_start--) {
        }
        if (line_is(line_start, line_end, MUSIC_LINE)) {
            return read_line(line_start, line_end, &due_tick, &text, &length) && copy_name(name, text, length);
        }
    }
    return 0;
}

int read_ahead_prepare_the_start_of(const char *script_name)
{
    char name[ASSET_NAME_MAX];
    unsigned int line_start;
    int scene;
    int is_song;
    int song_is_found;

    scene = scene_of_start(script_name);
    if (scene == NO_POINT) {
        return 0;
    }
    song_is_found = 0;
    line_start = points[scene].line_start;
    while (next_start_cue(scene, &line_start, &is_song, &song_is_found, name)) {
        if (is_song) {
            music_request_prepare(name);
        } else {
            sound_request_prepare_first(name);
        }
    }
    if (!song_is_found && song_playing_before(points[scene].line_start, name)) {
        music_request_prepare(name);
    }
    return 1;
}

void read_ahead_read_the_art_of_the_start(const char *script_name)
{
    char name[ASSET_NAME_MAX];
    const char *text;
    unsigned int line_start;
    unsigned int line_end;
    unsigned int due_tick;
    unsigned int length;
    int scene;

    scene = scene_of_start(script_name);
    if (scene == NO_POINT) {
        return;
    }
    for (line_start = points[scene].line_start; line_start < timeline_size; line_start = line_end + 1) {
        line_end = end_of_line(line_start);
        if (line_end == line_start || !read_line(line_start, line_end, &due_tick, &text, &length)) {
            continue;
        }
        if (due_tick > points[scene].tick + READ_AHEAD_START_ART_TICKS) {
            return;
        }
        if (line_is(line_start, line_end, ART_LINE) && copy_name(name, text, length)) {
            texture_cache_keep_or_start_reading_ahead(name);
        }
    }
}

//* a chain's root script has no art of its own, so it counts as one scene with the script after it
static int scene_draws(unsigned int line_start, const char *texture_name)
{
    const char *text;
    unsigned int line_end;
    unsigned int due_tick;
    unsigned int length;
    int has_art;

    has_art = 0;
    for (; line_start < timeline_size; line_start = line_end + 1) {
        line_end = end_of_line(line_start);
        if (has_art && line_is(line_start, line_end, SCENE_LINE)) {
            return 0;
        }
        if (!line_is(line_start, line_end, ART_LINE) || !read_line(line_start, line_end, &due_tick, &text, &length)) {
            continue;
        }
        has_art = 1;
        if (strlen(texture_name) == length && memcmp(text, texture_name, length) == 0) {
            return 1;
        }
    }
    return 0;
}

//* the preload list holds the opening scene's art, which a start in a later scene doesn't draw
int read_ahead_start_can_skip(const char *script_name, const char *texture_name)
{
    int scene;

    scene = scene_of_start(script_name);
    return scene != NO_POINT && scene_draws(0, texture_name) && !scene_draws(points[scene].line_start, texture_name);
}

int read_ahead_start_is_ready(const char *script_name)
{
    char name[ASSET_NAME_MAX];
    unsigned int line_start;
    int scene;
    int is_song;
    int song_is_found;

    scene = scene_of_start(script_name);
    if (scene == NO_POINT) {
        return 1;
    }
    song_is_found = 0;
    line_start = points[scene].line_start;
    while (next_start_cue(scene, &line_start, &is_song, &song_is_found, name)) {
        if (!(is_song ? music_prepare_is_done(name) : sound_is_prepared(name))) {
            return 0;
        }
    }
    return 1;
}

int read_ahead_step(unsigned int tick)
{
    char asset_name[ASSET_NAME_MAX];
    unsigned int planned_tick;
    unsigned int line_start;
    unsigned int line_end;
    int asks_for_sounds;
    int asked_for_music;
    int requested;

    if (current_point == NO_POINT) {
        return 0;
    }
    //* each ask holds the audio lock while it compares names, and a sound is wanted seconds ahead
    asks_for_sounds = steps_until_sounds_are_asked == 0;
    steps_until_sounds_are_asked = asks_for_sounds ? READ_AHEAD_STEPS_BETWEEN_SOUND_ASKS - 1 : steps_until_sounds_are_asked - 1;
    planned_tick = read_ahead_planned_tick(tick);
    asked_for_music = asks_for_sounds && keep_the_waiting_song(planned_tick);
    requested = asked_for_music;
    for (line_start = window_start; line_start < timeline_size; line_start = line_end + 1) {
        const char *name;
        unsigned int name_length;
        unsigned int due_tick;

        line_end = end_of_line(line_start);
        if (line_end == line_start || !read_line(line_start, line_end, &due_tick, &name, &name_length)) {
            continue;
        }
        if (due_tick > planned_tick + lookahead_ticks) {
            if (!asks_for_sounds || asked_for_music || due_tick > planned_tick + lookahead_ticks * READ_AHEAD_SONG_WINDOWS) {
                break;
            }
            if (!line_is(line_start, line_end, MUSIC_LINE)) {
                continue;
            }
        }
        if (due_tick + READ_AHEAD_KEEP_BEHIND_TICKS < planned_tick) {
            window_start = line_end + 1;
            continue;
        }
        if (!copy_name(asset_name, name, name_length)) {
            continue;
        }
        if (line_is(line_start, line_end, ART_LINE)) {
            texture_cache_keep_or_start_reading_ahead(asset_name);
        } else if (asks_for_sounds && line_is(line_start, line_end, SOUND_LINE)) {
            sound_request_prepare(asset_name);
        } else if (asks_for_sounds && !asked_for_music && due_tick >= planned_tick && line_start >= first_unplayed_line && line_is(line_start, line_end, MUSIC_LINE)) {
            music_read_ahead(asset_name);
            waiting_song_line = line_start;
            asked_for_music = 1;
        } else {
            continue;
        }
        requested = requested + 1;
    }
    return requested;
}
