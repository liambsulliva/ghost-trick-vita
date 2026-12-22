#include <stdio.h>
#include <string.h>
#include "audio_thread.h"
#include "fakes/fake_audio.h"
#include "fakes/fake_platform.h"
#include "fakes/fake_reader.h"
#include "music_engine.h"
#include "read_ahead.h"
#include "run_log.h"
#include "sound_engine.h"
#include "test_support.h"
#include "texture_cache.h"

static const char timeline[] =
    "scene 0 scene\n"
    "act 1000 gameAct010\n"
    "act 1000 initAct000\n"
    "art 1100 page_a\n"
    "art 1800 page_b\n"
    "act 2000 gameAct020\n"
    "art 2000 page_c\n"
    "scene 2300 next_scene\n"
    "art 2400 page_d\n"
    "scene 5000 scene\n"
    "art 5100 page_e\n";

static int pending_path_mentions(const char *name)
{
    int index;

    for (index = 0; index < fake_reader_pending_count(); index++) {
        if (strstr(fake_reader_pending_path(index), name) != NULL) {
            return 1;
        }
    }
    return 0;
}

static void set_up(void)
{
    fake_files_reset();
    fake_reader_reset();
    fake_reader_hold_reads(1);
    texture_cache_init("assets/textures", TEXTURE_CACHE_DEFAULT_BUDGET_BYTES);
    read_ahead_clear();
    CHECK_INT(read_ahead_use_timeline(timeline, (unsigned int)strlen(timeline)), 6);
}

static void test_pages_due_soon_after_the_act_are_read_ahead(void)
{
    set_up();
    read_ahead_note_mark("script_begun", "scene", 0);
    read_ahead_note_mark("act_begun", "gameAct010", 1000);
    read_ahead_note_mark("act_begun", "cicelAct000", 1001);
    CHECK_INT(read_ahead_step(1000), 1);
    CHECK(pending_path_mentions("page_a"));
    CHECK(!pending_path_mentions("page_b"));
    CHECK(!pending_path_mentions("page_c"));
}

static void test_only_the_next_song_in_the_window_is_prepared(void)
{
    static const char songs[] = "scene 0 scene\nmusic 5 past\nmusic 300 first\nmusic 400 second\nact 500 waiting\n";
    unsigned int size;

    set_up();
    CHECK_INT(read_ahead_use_timeline(songs, (unsigned int)strlen(songs)), 2);
    fake_audio_reset();
    run_log_open("run.log");
    music_engine_init("music");
    read_ahead_note_mark("script_begun", "scene", 0);
    CHECK_INT(read_ahead_step(10), 1);
    fake_audio_thread_pump(AUDIO_THREAD_MUSIC, 3);
    CHECK_HAS_TEXT((const char *)fake_files_contents("run.log", &size), "music file_missing name=first");
    CHECK(strstr((const char *)fake_files_contents("run.log", &size), "name=second") == NULL);
    CHECK(!fake_audio_port_is_open(AUDIO_PORT_MUSIC));
    music_shutdown();
}

static void test_the_next_song_is_loaded_before_the_pictures_beside_it(void)
{
    static const char songs[] = "scene 0 scene\nart 1700 page_far\nmusic 1750 far\nmusic 1760 farther\n";
    static const char later[] = "scene 0 scene\nmusic 1900 far\n";
    unsigned int size;

    set_up();
    CHECK_INT(read_ahead_use_timeline(songs, (unsigned int)strlen(songs)), 1);
    fake_audio_reset();
    run_log_open("run.log");
    music_engine_init("music");
    read_ahead_note_mark("script_begun", "scene", 0);
    CHECK_INT(read_ahead_step(0), 1);
    CHECK(!pending_path_mentions("page_far"));
    fake_audio_thread_pump(AUDIO_THREAD_MUSIC, 3);
    CHECK_HAS_TEXT((const char *)fake_files_contents("run.log", &size), "music file_missing name=far ");
    CHECK_INT(read_ahead_use_timeline(later, (unsigned int)strlen(later)), 1);
    read_ahead_note_mark("script_begun", "scene", 0);
    CHECK_INT(read_ahead_step(0), 0);
    music_shutdown();
}

static int tries_to_load(const char *name)
{
    char wanted[64];
    const char *found;
    unsigned int size;
    int count;

    snprintf(wanted, sizeof(wanted), "music file_missing name=%s ", name);
    count = 0;
    for (found = strstr((const char *)fake_files_contents("run.log", &size), wanted); found != NULL; found = strstr(found + 1, wanted)) {
        count = count + 1;
    }
    return count;
}

static void step_to(unsigned int from, unsigned int to)
{
    for (; from <= to; from++) {
        read_ahead_step(from);
    }
    fake_audio_thread_pump(AUDIO_THREAD_MUSIC, 3);
}

static void start_songs(const char *songs)
{
    set_up();
    (void)read_ahead_use_timeline(songs, (unsigned int)strlen(songs));
    fake_audio_reset();
    run_log_open("run.log");
    music_engine_init("music");
    read_ahead_note_mark("script_begun", "scene", 0);
}

static void test_a_song_the_plan_has_passed_waits_until_it_is_played(void)
{
    start_songs("scene 0 scene\nmusic 300 first\nmusic 900 second\nmusic 1000 first\nscene 9000 next_scene\n");
    step_to(0, 500);
    CHECK_INT(tries_to_load("first"), 1);
    CHECK_INT(tries_to_load("second"), 0);
    read_ahead_note_song("first", 500);
    step_to(501, 520);
    CHECK_INT(tries_to_load("second"), 1);
    read_ahead_note_song("second", 520);
    step_to(521, 540);
    CHECK_INT(tries_to_load("first"), 2);
    music_shutdown();
}

static void test_a_song_whose_cue_was_skipped_gives_way(void)
{
    start_songs("scene 0 scene\nmusic 300 first\nmusic 1500 second\nscene 2000 next_scene\nmusic 2300 third\n");
    step_to(0, 890);
    CHECK_INT(tries_to_load("second"), 0);
    step_to(891, 930);
    CHECK_INT(tries_to_load("second"), 1);
    read_ahead_note_mark("script_begun", "next_scene", 931);
    step_to(931, 950);
    CHECK_INT(tries_to_load("third"), 1);
    music_shutdown();
}

static void test_a_scene_played_again_hints_its_song_again(void)
{
    start_songs("scene 0 scene\nmusic 300 first\nmusic 900 second\nscene 9000 next_scene\n");
    step_to(0, 10);
    read_ahead_note_song("first", 300);
    step_to(300, 320);
    CHECK_INT(tries_to_load("second"), 1);
    read_ahead_note_mark("script_begun", "scene", 400);
    step_to(400, 420);
    CHECK_INT(tries_to_load("first"), 2);
    music_shutdown();
}

static void test_sounds_due_soon_are_decoded_before_their_cue(void)
{
    static const char sounds[] = "scene 0 scene\nsound 300 soon\nact 400 gameAct010\nsound 900 later\n";
    unsigned int size;

    set_up();
    CHECK_INT(read_ahead_use_timeline(sounds, (unsigned int)strlen(sounds)), 2);
    fake_audio_reset();
    run_log_open("run.log");
    sound_engine_init("sounds");
    read_ahead_note_mark("script_begun", "scene", 0);
    CHECK_INT(read_ahead_step(0), 1);
    CHECK(!sound_prepare_is_done());
    fake_audio_thread_pump(AUDIO_THREAD_SOUND, 1);
    CHECK(sound_prepare_is_done());
    CHECK_HAS_TEXT((const char *)fake_files_contents("run.log", &size), "sound file_missing name=soon");
    read_ahead_step(1);
    CHECK(sound_prepare_is_done());
    sound_shutdown();
}

static void test_sounds_are_asked_for_a_few_times_a_second_and_at_once_in_a_new_scene(void)
{
    static const char sounds[] = "scene 0 scene\nsound 300 soon\nscene 5000 next_scene\nsound 5100 other\n";
    int step;

    set_up();
    CHECK_INT(read_ahead_use_timeline(sounds, (unsigned int)strlen(sounds)), 2);
    read_ahead_note_mark("script_begun", "scene", 0);
    CHECK_INT(read_ahead_step(0), 1);
    for (step = 1; step < READ_AHEAD_STEPS_BETWEEN_SOUND_ASKS; step++) {
        CHECK_INT(read_ahead_step((unsigned int)step), 0);
    }
    CHECK_INT(read_ahead_step((unsigned int)step), 1);
    CHECK_INT(read_ahead_step((unsigned int)step + 1u), 0);
    read_ahead_note_mark("script_begun", "next_scene", 40);
    CHECK_INT(read_ahead_step(40), 1);
}

static void test_the_window_moves_on_and_drops_pages_already_due(void)
{
    set_up();
    read_ahead_note_mark("script_begun", "scene", 0);
    read_ahead_note_mark("act_begun", "gameAct010", 1000);
    CHECK_INT(read_ahead_step(1300), 1);
    CHECK(pending_path_mentions("page_b"));
    CHECK(!pending_path_mentions("page_a"));
    CHECK(!pending_path_mentions("page_c"));
}

static void test_the_window_crosses_into_the_next_scene(void)
{
    set_up();
    read_ahead_note_mark("script_begun", "scene", 0);
    read_ahead_note_mark("act_begun", "gameAct020", 2000);
    CHECK_INT(read_ahead_step(2000), 2);
    CHECK(pending_path_mentions("page_c"));
    CHECK(pending_path_mentions("page_d"));
}

static void test_lingering_clamps_planned_tick_until_the_next_mark(void)
{
    set_up();
    read_ahead_note_mark("script_begun", "scene", 0);
    read_ahead_note_mark("act_begun", "gameAct010", 1000);
    CHECK_INT(read_ahead_planned_tick(1500), 1500);
    CHECK_INT(read_ahead_planned_tick(5000), 2000);
    read_ahead_note_mark("talk_begun", "gameAct020", 5000);
    CHECK_INT(read_ahead_planned_tick(5050), 2050);
}

static void test_a_repeated_scene_picks_the_nearest_visit(void)
{
    set_up();
    read_ahead_note_mark("script_begun", "next_scene", 2300);
    read_ahead_note_mark("script_begun", "scene", 4800);
    CHECK_INT(read_ahead_step(4800), 1);
    CHECK(pending_path_mentions("page_e"));
    CHECK(!pending_path_mentions("page_a"));
}

static void test_nothing_is_read_for_another_scene_or_before_a_scene(void)
{
    set_up();
    CHECK_INT(read_ahead_step(10), 0);
    read_ahead_note_mark("script_begun", "other_scene", 0);
    read_ahead_note_mark("act_begun", "gameAct010", 0);
    CHECK_INT(read_ahead_step(100), 0);
    CHECK_INT(fake_reader_pending_count(), 0);
}

static void test_a_plan_names_the_script_that_comes_next(void)
{
    static const char plan[] = "next second\n";

    set_up();
    read_ahead_add_text("first", plan, (unsigned int)strlen(plan));
    read_ahead_note_mark("script_begun", "first", 0);
    CHECK_TEXT(read_ahead_next_script(), "second");
    read_ahead_note_mark("script_begun", "scene", 10);
    CHECK_TEXT(read_ahead_next_script(), "");
    read_ahead_note_mark("script_begun", "st01-st01_root", 20);
    CHECK_TEXT(read_ahead_next_script(), "");
}

static void test_a_roots_plan_names_the_first_scene_for_each_chapter_mark(void)
{
    static const char root_plan[] = "next game000\nnext_for 12 game000\nnext_for 13 game001\n";
    static const char scene_plan[] = "next_for 1 wrong\nnext game003\n";

    set_up();
    read_ahead_add_text("root", root_plan, (unsigned int)strlen(root_plan));
    read_ahead_add_text("game002", scene_plan, (unsigned int)strlen(scene_plan));
    CHECK_TEXT(read_ahead_next_script_of("root", 13), "game001");
    CHECK_TEXT(read_ahead_next_script_of("root", 12), "game000");
    CHECK_TEXT(read_ahead_next_script_of("root", 7), "game000");
    CHECK_TEXT(read_ahead_next_script_of("unknown", 13), "");
    read_ahead_note_mark("script_begun", "game002", 0);
    CHECK_TEXT(read_ahead_next_script(), "game003");
}

static void test_a_start_waits_for_its_own_first_song_and_sounds(void)
{
    static const char cues[] = "scene 0 other\nmusic 5 other_song\nscene 900 saved\nsound 920 early\nmusic 1100 song\nmusic 1110 second_song\nsound 1120 later\nmusic 1500 far_song\n";
    const char *log;
    unsigned int size;

    start_songs(cues);
    sound_engine_init("sounds");
    CHECK_INT(read_ahead_prepare_the_start_of("unknown"), 0);
    CHECK(read_ahead_start_is_ready("unknown"));
    CHECK_INT(read_ahead_prepare_the_start_of("saved"), 1);
    CHECK(!read_ahead_start_is_ready("saved"));
    fake_audio_thread_pump(AUDIO_THREAD_MUSIC, 4);
    CHECK(!read_ahead_start_is_ready("saved"));
    fake_audio_thread_pump(AUDIO_THREAD_SOUND, 3);
    CHECK(read_ahead_start_is_ready("saved"));
    log = (const char *)fake_files_contents("run.log", &size);
    CHECK_HAS_TEXT(log, "music file_missing name=song ");
    CHECK_HAS_TEXT(log, "sound file_missing name=early");
    CHECK(strstr(log, "name=later") == NULL);
    CHECK(strstr(log, "name=other_song") == NULL && strstr(log, "name=second_song") == NULL && strstr(log, "name=far_song") == NULL);
    sound_shutdown();
    music_shutdown();
}

static void test_a_start_does_not_wait_for_a_song_the_scene_has_time_to_load(void)
{
    start_songs("scene 0 saved\nmusic 241 song\n");
    CHECK_INT(read_ahead_prepare_the_start_of("saved"), 1);
    CHECK(read_ahead_start_is_ready("saved"));
    music_shutdown();
    start_songs("scene 0 saved\nmusic 240 song\n");
    CHECK_INT(read_ahead_prepare_the_start_of("saved"), 1);
    CHECK(!read_ahead_start_is_ready("saved"));
    music_shutdown();
}

static void test_a_start_asks_for_the_song_an_earlier_scene_left_playing(void)
{
    const char *log;
    unsigned int size;

    start_songs("scene 0 first\nmusic 5 old_song\nmusic 9 carried_song\nsound 10 noise\nscene 900 saved\nmusic 1500 far_song\nscene 3000 quick\nmusic 3010 near_song\n");
    CHECK_INT(read_ahead_prepare_the_start_of("saved"), 1);
    CHECK(read_ahead_start_is_ready("saved"));
    fake_audio_thread_pump(AUDIO_THREAD_MUSIC, 4);
    log = (const char *)fake_files_contents("run.log", &size);
    CHECK_HAS_TEXT(log, "music file_missing name=carried_song ");
    CHECK(strstr(log, "name=old_song") == NULL && strstr(log, "name=far_song") == NULL);
    CHECK_INT(read_ahead_prepare_the_start_of("quick"), 1);
    fake_audio_thread_pump(AUDIO_THREAD_MUSIC, 4);
    log = (const char *)fake_files_contents("run.log", &size);
    CHECK_HAS_TEXT(log, "music file_missing name=near_song ");
    CHECK(strstr(log, "name=far_song") == NULL);
    CHECK_INT(read_ahead_prepare_the_start_of("first"), 1);
    fake_audio_thread_pump(AUDIO_THREAD_MUSIC, 4);
    music_shutdown();
}

static void test_a_start_reads_the_art_of_its_first_second(void)
{
    start_songs("scene 0 first\nart 5 other_art\nscene 900 saved\nart 902 first_art\nart 960 last_art\nart 961 later_art\n");
    read_ahead_read_the_art_of_the_start("unknown");
    CHECK_INT(fake_reader_pending_count(), 0);
    read_ahead_read_the_art_of_the_start("saved");
    CHECK(pending_path_mentions("first_art") && pending_path_mentions("last_art"));
    CHECK(!pending_path_mentions("other_art"));
    music_shutdown();
    start_songs("scene 900 saved\nart 902 first_art\nart 961 later_art\n");
    read_ahead_read_the_art_of_the_start("saved");
    CHECK(pending_path_mentions("first_art") && !pending_path_mentions("later_art"));
    music_shutdown();
}

static void test_a_later_start_skips_the_art_only_the_opening_draws(void)
{
    static const char plan[] = "scene 0 root\nscene 5 first\nart 7 opening_text\nart 9 talk_box\nscene 900 saved\nart 950 talk_box\nscene 1800 last\nart 1801 opening_text\n";

    read_ahead_clear();
    read_ahead_use_timeline(plan, sizeof(plan) - 1);
    CHECK(read_ahead_start_can_skip("saved", "opening_text"));
    CHECK(!read_ahead_start_can_skip("saved", "talk_box"));
    CHECK(!read_ahead_start_can_skip("saved", "chapter_card"));
    CHECK(!read_ahead_start_can_skip("root", "opening_text"));
    CHECK(!read_ahead_start_can_skip("first", "opening_text"));
    CHECK(!read_ahead_start_can_skip("last", "opening_text"));
    CHECK(!read_ahead_start_can_skip("unknown", "opening_text"));
}

int main(void)
{
    test_a_later_start_skips_the_art_only_the_opening_draws();
    test_a_start_asks_for_the_song_an_earlier_scene_left_playing();
    test_a_start_reads_the_art_of_its_first_second();
    test_a_start_waits_for_its_own_first_song_and_sounds();
    test_a_start_does_not_wait_for_a_song_the_scene_has_time_to_load();
    test_a_roots_plan_names_the_first_scene_for_each_chapter_mark();
    test_a_plan_names_the_script_that_comes_next();
    test_pages_due_soon_after_the_act_are_read_ahead();
    test_the_next_song_is_loaded_before_the_pictures_beside_it();
    test_a_song_the_plan_has_passed_waits_until_it_is_played();
    test_a_song_whose_cue_was_skipped_gives_way();
    test_a_scene_played_again_hints_its_song_again();
    test_sounds_due_soon_are_decoded_before_their_cue();
    test_only_the_next_song_in_the_window_is_prepared();
    test_sounds_are_asked_for_a_few_times_a_second_and_at_once_in_a_new_scene();
    test_the_window_moves_on_and_drops_pages_already_due();
    test_the_window_crosses_into_the_next_scene();
    test_lingering_clamps_planned_tick_until_the_next_mark();
    test_a_repeated_scene_picks_the_nearest_visit();
    test_nothing_is_read_for_another_scene_or_before_a_scene();
    return test_finish("unit/read_ahead");
}
