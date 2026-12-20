#include <string.h>
#include "ds_units.h"
#include "script_file.h"
#include "script_machine.h"
#include "test_support.h"

#define OP_SOUND 0x10b
#define OP_SOUND_WITH_VOLUME 0x10c
#define OP_SOUND_IN_THE_WORLD 0x10d
#define OP_STOP_SOUNDS 0x10e
#define OP_WAIT 0x2f
#define OP_END 0x0
#define A_LONG_WAIT 6000
#define TAG_OFFSET 2
#define EVERY_NAME_OFFSET 10
#define NO_NODE 0xffffu
#define KIND_OF_THE_WORLD 89
#define KIND_HEARD_IN_A_HALTED_WORLD 21
#define KIND_REFUSED 33
#define TICKS_BETWEEN_PLACES 4
#define MIDDLE_X (DS_VIEW_WIDTH / 2)
#define MIDDLE_Y (DS_VIEW_HEIGHT / 2)

static struct script_machine machine;
static unsigned char scene[SCRIPT_FILE_HEADER_SIZE + 128];
static const char strings[] = "\0\0se_rain\0*\0";
static struct script_sound_start started;
static char started_tag[32];
static unsigned int latest_id;
static int starts;
static int places;
static int volume_told;
static int pan_told;
static int muted_told;
static int mutes;
static int sound_has_ended;
static char stopped_tag[32];
static int fade_told;

static unsigned int on_started(const struct script_sound_start *start)
{
    started = *start;
    snprintf(started_tag, sizeof(started_tag), "%s", start->tag);
    starts = starts + 1;
    latest_id = latest_id + 1;
    return latest_id;
}

static void on_placed(unsigned int id, int volume, int pan)
{
    (void)id;
    places = places + 1;
    volume_told = volume;
    pan_told = pan;
}

static void on_muted(unsigned int id, int is_muted)
{
    (void)id;
    mutes = mutes + 1;
    muted_told = is_muted;
}

static int on_asked_if_live(unsigned int id)
{
    (void)id;
    return !sound_has_ended;
}

static void on_every_sound_stopped(int fade_ticks)
{
    snprintf(stopped_tag, sizeof(stopped_tag), "%s", "every sound");
    fade_told = fade_ticks;
}

static void on_named_sounds_stopped(const char *tag, int fade_ticks)
{
    snprintf(stopped_tag, sizeof(stopped_tag), "%s", tag);
    fade_told = fade_ticks;
}

static const struct script_outputs outputs = {
    .sound_started = on_started,
    .sound_placed = on_placed,
    .sound_muted = on_muted,
    .sound_is_live = on_asked_if_live,
    .sounds_stopped = on_every_sound_stopped,
    .named_sounds_stopped = on_named_sounds_stopped
};

static void put_u16(unsigned char *at, unsigned int value)
{
    at[0] = (unsigned char)(value & 0xffu);
    at[1] = (unsigned char)(value >> 8);
}

static void set_up(void)
{
    script_machine_init(&machine, &outputs, SCRIPT_TIMING_DS, NULL);
    memset(&started, 0, sizeof(started));
    started_tag[0] = '\0';
    stopped_tag[0] = '\0';
    starts = 0;
    places = 0;
    mutes = 0;
    sound_has_ended = 0;
    fade_told = -1;
}

static void run_op(const unsigned int *op_words, unsigned int op_word_count)
{
    unsigned int words[16];
    unsigned int code_size;
    unsigned int count;
    unsigned int index;

    set_up();
    count = 0;
    for (index = 0; index < op_word_count; index++) {
        words[count++] = op_words[index];
    }
    words[count++] = OP_WAIT;
    words[count++] = A_LONG_WAIT;
    words[count++] = OP_END;
    memset(scene, 0, sizeof(scene));
    memcpy(scene, "1LMG", 4);
    code_size = count * 2;
    put_u16(&scene[0x08], code_size);
    put_u16(&scene[0x0c], sizeof(strings) - 1);
    for (index = 0; index < count; index++) {
        put_u16(&scene[SCRIPT_FILE_HEADER_SIZE + 2 * index], words[index]);
    }
    memcpy(&scene[SCRIPT_FILE_HEADER_SIZE + code_size], strings, sizeof(strings) - 1);
    CHECK(script_machine_add_source(&machine, "a", scene, SCRIPT_FILE_HEADER_SIZE + code_size + sizeof(strings) - 1, NULL));
    CHECK(script_machine_start(&machine, "a"));
    script_machine_tick(&machine);
}

static void step(int ticks)
{
    int tick;

    for (tick = 0; tick < ticks; tick++) {
        script_sounds_step(&machine);
    }
}

static void check_heard_at(int x, int y, int volume, int pan)
{
    set_up();
    script_sounds_play_at(&machine, KIND_OF_THE_WORLD, NULL, x, y);
    CHECK_INT(started.volume, volume);
    CHECK_INT(started.pan, pan);
}

static void test_volume_and_pan_fall_off_from_the_camera_as_in_native(void)
{
    check_heard_at(MIDDLE_X, MIDDLE_Y, 256, 0);
    check_heard_at(MIDDLE_X + 64, MIDDLE_Y, 256, 0);
    check_heard_at(MIDDLE_X + 65, MIDDLE_Y, 255, 1);
    check_heard_at(MIDDLE_X + 200, MIDDLE_Y, 120, 37);
    check_heard_at(MIDDLE_X - 200, MIDDLE_Y, 120, -38);
    check_heard_at(MIDDLE_X + 600, MIDDLE_Y, 45, 63);
    check_heard_at(MIDDLE_X - 600, MIDDLE_Y, 45, -64);
    check_heard_at(MIDDLE_X, MIDDLE_Y + 2048, 0, 0);
    check_heard_at(MIDDLE_X, MIDDLE_Y + 2100, 0, 0);
}

static void test_the_place_is_measured_from_the_camera_and_the_room_origin(void)
{
    set_up();
    machine.camera_x = 500;
    machine.camera_y = 300;
    machine.world_origin_x = 100;
    machine.world_origin_y = 40;
    script_sounds_play_at(&machine, KIND_OF_THE_WORLD, NULL, 400 + MIDDLE_X, 260 + MIDDLE_Y);
    CHECK_INT(started.volume, SCRIPT_SOUND_VOLUME_FULL);
    CHECK_INT(started.pan, 0);
}

static void test_a_placed_sound_is_heard_again_every_four_ticks_as_the_camera_moves(void)
{
    set_up();
    script_sounds_play_at(&machine, KIND_OF_THE_WORLD, NULL, MIDDLE_X, MIDDLE_Y);
    step(TICKS_BETWEEN_PLACES);
    CHECK_INT(places, 0);
    machine.camera_x = 200;
    step(TICKS_BETWEEN_PLACES - 1);
    CHECK_INT(places, 0);
    step(1);
    CHECK_INT(places, 1);
    CHECK_INT(volume_told, 120);
    CHECK_INT(pan_told, -38);
}

static void test_a_sound_follows_the_actor_and_stays_where_the_actor_vanished(void)
{
    struct script_actor *actor;

    set_up();
    actor = &machine.objects[0].actor;
    actor->exists = 1;
    actor->x = MIDDLE_X - 10;
    actor->y = MIDDLE_Y;
    actor->points[1][0] = 10;
    script_sounds_play_on(&machine, KIND_OF_THE_WORLD, NULL, actor, 1);
    CHECK_INT(started.volume, SCRIPT_SOUND_VOLUME_FULL);
    actor->x = actor->x + 200;
    step(TICKS_BETWEEN_PLACES);
    CHECK_INT(volume_told, 120);
    CHECK_INT(pan_told, 37);
    actor->exists = 0;
    actor->x = 0;
    step(TICKS_BETWEEN_PLACES);
    CHECK_INT(places, 1);
}

static void test_an_ended_sound_is_forgotten(void)
{
    set_up();
    script_sounds_play_at(&machine, KIND_OF_THE_WORLD, NULL, MIDDLE_X, MIDDLE_Y);
    sound_has_ended = 1;
    machine.camera_x = 200;
    step(TICKS_BETWEEN_PLACES * 2);
    CHECK_INT(places, 0);
    CHECK_INT((int)machine.sounds[0].id, 0);
}

static void test_a_halted_world_mutes_its_sounds_and_gives_them_back(void)
{
    set_up();
    script_sounds_play(&machine, KIND_OF_THE_WORLD, NULL, SCRIPT_SOUND_VOLUME_FULL, 0);
    step(1);
    CHECK_INT(mutes, 0);
    machine.pause_bit = 1;
    step(5);
    CHECK_INT(mutes, 1);
    CHECK_INT(muted_told, 1);
    machine.pause_bit = 0;
    step(5);
    CHECK_INT(mutes, 2);
    CHECK_INT(muted_told, 0);
}

static void test_narration_a_movie_and_eight_kinds_keep_their_sound_in_a_halted_world(void)
{
    set_up();
    script_sounds_play(&machine, KIND_OF_THE_WORLD, NULL, SCRIPT_SOUND_VOLUME_FULL, 0);
    machine.pause_bit = 1;
    machine.mode_byte = SCRIPT_MODE_NARRATION;
    step(1);
    machine.mode_byte = SCRIPT_MODE_NORMAL;
    machine.movie_ticks_left = 5;
    step(1);
    CHECK_INT(mutes, 0);
    set_up();
    script_sounds_play(&machine, KIND_HEARD_IN_A_HALTED_WORLD, NULL, SCRIPT_SOUND_VOLUME_FULL, 0);
    machine.pause_bit = 1;
    step(1);
    CHECK_INT(mutes, 0);
}

static void test_more_sounds_than_slots_replace_the_oldest(void)
{
    int index;

    set_up();
    for (index = 0; index < SCRIPT_SOUND_MAX + 1; index++) {
        script_sounds_play(&machine, KIND_OF_THE_WORLD, NULL, SCRIPT_SOUND_VOLUME_FULL, 0);
    }
    CHECK_INT(starts, SCRIPT_SOUND_MAX + 1);
    CHECK_INT((int)machine.sounds[0].id, (int)latest_id);
    CHECK_INT((int)machine.sounds[1].id, (int)latest_id - SCRIPT_SOUND_MAX + 1);
}

static void test_the_plain_op_passes_its_name(void)
{
    static const unsigned int named[] = { OP_SOUND, KIND_OF_THE_WORLD, TAG_OFFSET };
    static const unsigned int unnamed[] = { OP_SOUND, KIND_OF_THE_WORLD, EVERY_NAME_OFFSET };
    static const unsigned int refused[] = { OP_SOUND, KIND_REFUSED, EVERY_NAME_OFFSET };

    run_op(named, 3);
    CHECK_INT(starts, 1);
    CHECK_TEXT(started_tag, "se_rain");
    CHECK_INT(started.volume, SCRIPT_SOUND_VOLUME_FULL);
    run_op(unnamed, 3);
    CHECK_INT(starts, 1);
    CHECK_TEXT(started_tag, "*");
    run_op(refused, 3);
    CHECK_INT(starts, 0);
}

static void test_the_volume_op_passes_its_volume_and_fade_in(void)
{
    static const unsigned int words[] = { OP_SOUND_WITH_VOLUME, KIND_OF_THE_WORLD, 50, 120, TAG_OFFSET };

    run_op(words, 5);
    CHECK_INT(starts, 1);
    CHECK_INT(started.volume, 50);
    CHECK_INT(started.fade_in_ticks, 120);
    CHECK_INT(started.pan, 0);
    CHECK_TEXT(started_tag, "se_rain");
}

static void test_the_world_op_uses_its_point_when_it_names_no_node(void)
{
    static const unsigned int words[] = { OP_SOUND_IN_THE_WORLD, KIND_OF_THE_WORLD, MIDDLE_X + 200, MIDDLE_Y, EVERY_NAME_OFFSET, NO_NODE };

    run_op(words, 6);
    CHECK_INT(starts, 1);
    CHECK_INT(started.volume, 120);
    CHECK_INT(started.pan, 37);
}

static void test_the_stop_op_passes_its_fade(void)
{
    static const unsigned int one_name[] = { OP_STOP_SOUNDS, 60, TAG_OFFSET };
    static const unsigned int every_name[] = { OP_STOP_SOUNDS, 30, EVERY_NAME_OFFSET };

    run_op(one_name, 3);
    CHECK_TEXT(stopped_tag, "se_rain");
    CHECK_INT(fade_told, 60);
    run_op(every_name, 3);
    CHECK_TEXT(stopped_tag, "every sound");
    CHECK_INT(fade_told, 30);
}

int main(void)
{
    test_volume_and_pan_fall_off_from_the_camera_as_in_native();
    test_the_place_is_measured_from_the_camera_and_the_room_origin();
    test_a_placed_sound_is_heard_again_every_four_ticks_as_the_camera_moves();
    test_a_sound_follows_the_actor_and_stays_where_the_actor_vanished();
    test_an_ended_sound_is_forgotten();
    test_a_halted_world_mutes_its_sounds_and_gives_them_back();
    test_narration_a_movie_and_eight_kinds_keep_their_sound_in_a_halted_world();
    test_more_sounds_than_slots_replace_the_oldest();
    test_the_plain_op_passes_its_name();
    test_the_volume_op_passes_its_volume_and_fade_in();
    test_the_world_op_uses_its_point_when_it_names_no_node();
    test_the_stop_op_passes_its_fade();
    return test_finish("unit/script_sounds");
}
