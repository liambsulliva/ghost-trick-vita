#include <string.h>
#include "audio_thread.h"
#include "fakes/fake_audio.h"
#include "fakes/fake_platform.h"
#include "run_log.h"
#include "sound_engine.h"
#include "system_sounds.h"
#include "test_support.h"

static const char audio_names[] = "music 1 bgm01_new\nsound 1 sys_001\nsound 26 sys_026\nsound 4 gim_004\n";

static void test_the_kinds_are_read_from_the_scripts_audio_names(void)
{
    fake_files_reset();
    fake_files_add("set/scripts/audio_names.txt", (const unsigned char *)audio_names, (unsigned int)strlen(audio_names));
    CHECK_INT(system_sounds_load("set/scripts"), 3);
    CHECK(strcmp(system_sounds_name(1), "sys_001") == 0);
    CHECK(strcmp(system_sounds_name(26), "sys_026") == 0);
    CHECK(system_sounds_name(2) == NULL);
}

static void test_a_missing_file_leaves_no_sounds(void)
{
    fake_files_reset();
    CHECK_INT(system_sounds_load("set/scripts"), 0);
    CHECK(system_sounds_name(1) == NULL);
}

static void test_the_sounds_a_press_can_ask_for_are_read_before_it(void)
{
    const char *log;
    unsigned int size;

    fake_files_reset();
    fake_audio_reset();
    run_log_open("run.log");
    fake_files_add("set/scripts/audio_names.txt", (const unsigned char *)audio_names, (unsigned int)strlen(audio_names));
    system_sounds_load("set/scripts");
    sound_engine_init("sounds");
    system_sounds_prepare();
    fake_audio_thread_pump(AUDIO_THREAD_SOUND, 3);
    log = (const char *)fake_files_contents("run.log", &size);
    CHECK_HAS_TEXT(log, "sound file_missing name=sys_001");
    CHECK_HAS_TEXT(log, "sound file_missing name=sys_026");
    CHECK(strstr(log, "name=gim_004") == NULL);
    sound_shutdown();
}

static void test_a_sound_asked_for_first_is_read_before_the_list(void)
{
    const char *log;
    const char *first;
    const char *second;
    unsigned int size;

    fake_files_reset();
    fake_audio_reset();
    run_log_open("run.log");
    fake_files_add("set/scripts/audio_names.txt", (const unsigned char *)audio_names, (unsigned int)strlen(audio_names));
    system_sounds_load("set/scripts");
    sound_engine_init("sounds");
    system_sounds_prepare();
    system_sounds_prepare_first(26);
    system_sounds_prepare_first(99);
    CHECK(!sound_is_prepared("sys_026"));
    fake_audio_thread_pump(AUDIO_THREAD_SOUND, 1);
    CHECK(sound_is_prepared("sys_026"));
    CHECK(!sound_is_prepared("sys_001"));
    fake_audio_thread_pump(AUDIO_THREAD_SOUND, 3);
    CHECK(sound_is_prepared("sys_001"));
    CHECK(sound_prepare_is_done());
    log = (const char *)fake_files_contents("run.log", &size);
    first = strstr(log, "sound file_missing name=sys_026");
    second = strstr(log, "sound file_missing name=sys_001");
    CHECK(first != NULL && second != NULL && first < second);
    sound_shutdown();
    CHECK(sound_is_prepared("sys_001"));
}

int main(void)
{
    test_a_sound_asked_for_first_is_read_before_the_list();
    test_the_sounds_a_press_can_ask_for_are_read_before_it();
    test_the_kinds_are_read_from_the_scripts_audio_names();
    test_a_missing_file_leaves_no_sounds();
    return test_finish("unit/system_sounds");
}
