#include <stdio.h>
#include <string.h>
#include "audio_thread.h"
#include "fakes/fake_audio.h"
#include "fakes/fake_platform.h"
#include "fakes/fake_renderer.h"
#include "fakes/fake_reader.h"
#include "fakes/fake_texture_files.h"
#include "run_log.h"
#include "script_bridge.h"
#include "script_outputs.h"
#include "script_tables.h"
#include "script_view.h"
#include "sound_engine.h"
#include "texture_cache.h"
#include "test_support.h"

#define MOVIE_SOUND 82

static struct script_tables tables;

static int count_in_log(const char *cue)
{
    unsigned int size;
    const char *text;
    const char *found;
    int count;

    run_log_flush();
    text = (const char *)fake_files_contents("run.log", &size);
    count = 0;
    found = text != NULL ? strstr(text, cue) : NULL;
    while (found != NULL) {
        count = count + 1;
        found = strstr(found + 1, cue);
    }
    return count;
}

static int sounds_in_log(void)
{
    return count_in_log("kind=sound name=");
}

static const struct script_sound_start movie_sound = { MOVIE_SOUND, "", SCRIPT_SOUND_VOLUME_FULL, 0, 0 };

static const struct script_outputs *start_with_a_class_movie(void)
{
    static const char effects[] = "movie short_jump 20 3 034157e8 82\nmovie tell_move 20 3 00000011\nmovie final_jump 20 3 00000022 491\n";
    static const char audio[] = "sound 82 movie_whoosh\nsound 491 final_whoosh\n";

    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_audio_reset();
    run_log_open("run.log");
    texture_cache_init("tex", 1u << 20);
    script_tables_clear(&tables);
    CHECK(script_tables_read_effects(&tables, effects, (unsigned int)strlen(effects)));
    CHECK(script_tables_read_audio(&tables, audio, (unsigned int)strlen(audio)));
    script_bridge_start(&tables);
    return script_bridge_outputs();
}

static void test_the_same_tick_duplicate_waits_for_the_frames(void)
{
    const struct script_outputs *outputs;

    outputs = start_with_a_class_movie();
    CHECK(outputs->movie_of_class_started(0x034157e8u) > 0);
    outputs->sound_started(&movie_sound);
    script_bridge_finish_tick();
    CHECK_INT(sounds_in_log(), 0);
}

static void test_a_later_sound_of_that_kind_still_plays(void)
{
    const struct script_outputs *outputs;

    outputs = start_with_a_class_movie();
    CHECK(outputs->movie_of_class_started(0x034157e8u) > 0);
    script_bridge_finish_tick();
    outputs->sound_started(&movie_sound);
    CHECK_INT(sounds_in_log(), 1);
}

static void finish_ticks_until_the_frames_are_ready(void)
{
    int tick;

    for (tick = 0; tick < 5; tick++) {
        script_bridge_finish_tick();
    }
    script_view_movie_stopped();
    script_bridge_finish_tick();
}

static void test_a_movie_with_no_sound_of_its_own_stays_silent(void)
{
    const struct script_outputs *outputs;

    outputs = start_with_a_class_movie();
    CHECK(outputs->movie_of_class_started(0x11u) > 0);
    finish_ticks_until_the_frames_are_ready();
    CHECK_INT(sounds_in_log(), 0);
    CHECK_INT(count_in_log("kind=music_volume"), 0);
}

static void test_the_final_movie_plays_its_own_sound_over_quieter_music(void)
{
    const struct script_outputs *outputs;

    outputs = start_with_a_class_movie();
    CHECK(outputs->movie_of_class_started(0x22u) > 0);
    finish_ticks_until_the_frames_are_ready();
    CHECK_INT(count_in_log("kind=sound name=final_whoosh"), 1);
    CHECK_INT(sounds_in_log(), 1);
    CHECK_INT(count_in_log("kind=music_volume name=final_jump"), 1);
}

static void test_only_a_message_with_no_text_at_all_is_reported(void)
{
    static const char lines[] = "line m02_0005 0 1 text_m02_0005_0 480 200\n";
    const struct script_outputs *outputs;

    outputs = start_with_a_class_movie();
    CHECK(script_tables_read_text_lines(&tables, lines, (unsigned int)strlen(lines)));
    outputs->narration_changed("m02_0005", SCRIPT_NARRATION_GROUP_IN, 0);
    outputs->narration_changed("m02_0005", SCRIPT_NARRATION_GROUP_IN, 1);
    CHECK_INT(count_in_log("kind=text_show"), 1);
    CHECK_INT(count_in_log("no_text_lines"), 0);
    outputs->narration_changed("m99_0000", SCRIPT_NARRATION_GROUP_IN, 0);
    CHECK_INT(count_in_log("no_text_lines name=m99_0000"), 1);
}

static void finish_movie_frame_reads(void)
{
    int round;

    for (round = 0; round < 64; round++) {
        fake_reader_release_reads(64);
        texture_cache_upload_finished_reads(64);
        texture_cache_begin_frame();
    }
}

static void test_a_movie_prepares_its_own_sound_while_frames_load(void)
{
    const struct script_outputs *outputs;
    char path[64];
    unsigned int size;
    int frame;

    outputs = start_with_a_class_movie();
    for (frame = 0; frame < 20; frame++) {
        snprintf(path, sizeof(path), "tex/movie_final_jump_%03d.gtex", frame);
        fake_files_add_rgba_texture(path, 2, 2);
    }
    sound_engine_init("sounds");
    fake_reader_hold_reads(1);
    CHECK(outputs->movie_of_class_started(0x11u) > 0);
    CHECK(sound_prepare_is_done());
    script_view_movie_stopped();
    script_bridge_finish_tick();
    CHECK(outputs->movie_of_class_started(0x22u) > 0);
    CHECK(script_view_movie_is_waiting_for_frames());
    script_bridge_finish_tick();
    CHECK_INT(sounds_in_log(), 0);
    CHECK(!sound_prepare_is_done());
    fake_audio_thread_pump(AUDIO_THREAD_SOUND, 1);
    CHECK(sound_prepare_is_done());
    run_log_flush();
    CHECK_HAS_TEXT((const char *)fake_files_contents("run.log", &size), "sound file_missing name=final_whoosh");
    CHECK_INT(sounds_in_log(), 0);
    fake_reader_hold_reads(0);
    finish_movie_frame_reads();
    CHECK(!script_view_movie_is_waiting_for_frames());
    script_bridge_finish_tick();
    CHECK_INT(count_in_log("kind=sound name=final_whoosh"), 1);
    sound_shutdown();
}

int main(void)
{
    test_only_a_message_with_no_text_at_all_is_reported();
    test_a_movie_with_no_sound_of_its_own_stays_silent();
    test_the_final_movie_plays_its_own_sound_over_quieter_music();
    test_the_same_tick_duplicate_waits_for_the_frames();
    test_a_later_sound_of_that_kind_still_plays();
    test_a_movie_prepares_its_own_sound_while_frames_load();
    fake_files_reset();
    return test_finish("unit/movie_sound_guard");
}
