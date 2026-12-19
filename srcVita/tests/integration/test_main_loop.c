#define main app_main
#include "../../src/main.c"
#undef main
#include "fakes/fake_audio.h"
#include "fakes/fake_platform.h"
#include "fakes/fake_reader.h"
#include "fakes/fake_renderer.h"
#include "fakes/fake_system_state.h"
#include "test_support.h"

#define FRAME_US 16667ULL
#define TICKS_REMEMBERED 64
#define NEVER -1
#define STALL_US 220000ULL

static int frames_polled;
static int frame_that_quits;
static int frame_that_changes_the_state;
static int frame_that_stalls = NEVER;
static unsigned int counter_reads;
static int tick_count;
static int ticks_at_frame[TICKS_REMEMBERED];
static int log_existed_at_first_tick;

void keep_awake_tick(void)
{
    if (tick_count == 0) {
        log_existed_at_first_tick = fake_files_exists(LOG_PATH);
    }
    if (tick_count < TICKS_REMEMBERED) {
        ticks_at_frame[tick_count] = frames_polled;
    }
    tick_count = tick_count + 1;
}

void input_poll(struct input_state *state)
{
    fake_clock_advance_us(frames_polled == frame_that_stalls ? STALL_US : FRAME_US);
    state->pressed = frames_polled == frame_that_quits ? INPUT_START : 0;
    state->touch_is_down = 0;
    if (frames_polled == frame_that_changes_the_state) {
        fake_system_state_set(1, 0);
    }
    frames_polled = frames_polled + 1;
}

void thread_counters_read(struct thread_counters *counters)
{
    counter_reads = counter_reads + 1u;
    counters->ran = counter_reads * 10u;
    counters->interrupt_preempts = counter_reads;
    counters->thread_preempts = counter_reads * 3u;
    counters->releases = counter_reads * 2u;
    counters->cpu = (int)(counter_reads % 2u);
}

void device_stats_read(struct device_stats *stats)
{
    memset(stats, 0, sizeof(*stats));
}

const char *build_info_id(void)
{
    return "test";
}

int screen_capture_save_bmp(const char *path)
{
    (void)path;
    return 0;
}

void screen_watch_start(void)
{
}

void screen_watch_note_frame(void)
{
}

void screen_watch_publish(void)
{
}

void screen_burst_reserve_memory(void)
{
}

void screen_burst_note_game_time(unsigned int tick, int acted_route_step, unsigned int route_action_began_at)
{
    (void)tick;
    (void)acted_route_step;
    (void)route_action_began_at;
}

void screen_burst_run_for_seconds(int seconds, int ms_between_pictures)
{
    (void)seconds;
    (void)ms_between_pictures;
}

int screen_burst_note_frame_and_say_if_it_ended(void)
{
    return 0;
}

static int recorder_loads;
static int textures_made_before_the_recorder_loaded;

void screen_recorder_load(void)
{
    recorder_loads = recorder_loads + 1;
    textures_made_before_the_recorder_loaded = fake_renderer_textures_created();
}

int sceKernelExitProcess(int result)
{
    return result;
}

int sceAppMgrLoadExec(const char *appPath, char * const argv[], const void *optParam)
{
    (void)appPath;
    (void)argv;
    (void)optParam;
    return 0;
}

static const char *log_text(void)
{
    unsigned int size;

    return (const char *)fake_files_contents(LOG_PATH, &size);
}

static int count_in_log(const char *wanted)
{
    const char *found;
    int count;

    count = 0;
    found = strstr(log_text(), wanted);
    while (found != NULL) {
        count = count + 1;
        found = strstr(found + 1, wanted);
    }
    return count;
}

static void run_the_app_for(int frames, int change_state_at_frame)
{
    fake_files_reset();
    fake_memory_reset();
    fake_audio_reset();
    fake_reader_reset();
    fake_renderer_reset();
    fake_clock_set_us(1000);
    fake_clock_set_tick_per_read_us(0);
    fake_system_state_set(0, 1);
    frames_polled = 0;
    frame_that_quits = frames;
    frame_that_changes_the_state = change_state_at_frame;
    tick_count = 0;
    log_existed_at_first_tick = 0;
    recorder_loads = 0;
    textures_made_before_the_recorder_loaded = -1;
    CHECK_INT(app_main(), 0);
}

static void test_the_first_tick_comes_before_anything_else_starts(void)
{
    run_the_app_for(1, NEVER);
    CHECK_INT(tick_count, 2);
    CHECK(!log_existed_at_first_tick);
    CHECK_INT(ticks_at_frame[0], 0);
}

static void test_the_recorder_loads_once_before_the_renderer_makes_a_texture(void)
{
    run_the_app_for(1, NEVER);
    CHECK_INT(recorder_loads, 1);
    CHECK_INT(textures_made_before_the_recorder_loaded, 0);
    CHECK(fake_renderer_textures_created() > 0);
}

static void test_the_loop_ticks_from_its_first_frame_and_then_every_30_frames(void)
{
    run_the_app_for(61, NEVER);
    CHECK_INT(tick_count, 4);
    CHECK_INT(ticks_at_frame[1], 0);
    CHECK_INT(ticks_at_frame[2], 30);
    CHECK_INT(ticks_at_frame[3], 60);
}

static void test_the_system_state_is_logged_at_startup_with_the_build_line_first(void)
{
    const char *build_line;
    const char *state_line;
    const char *renderer_line;

    run_the_app_for(1, NEVER);
    build_line = strstr(log_text(), "build id=test");
    state_line = strstr(log_text(), "system state overlay=0 bgm_adopt=1");
    renderer_line = strstr(log_text(), "renderer ready");
    CHECK(build_line != NULL && state_line != NULL && renderer_line != NULL);
    CHECK(build_line < state_line);
    CHECK(state_line < renderer_line);
    CHECK_INT(count_in_log("system state"), 1);
}

static void test_a_changed_system_state_shows_up_when_the_frame_stats_are_published(void)
{
    run_the_app_for(110, 100);
    CHECK_INT(count_in_log("system state"), 1);
    run_the_app_for(200, 100);
    CHECK_INT(count_in_log("system state"), 2);
    CHECK_HAS_TEXT(log_text(), "system state overlay=1 bgm_adopt=0");
}

static void test_only_a_long_update_names_the_step_that_waited(void)
{
    run_the_app_for(60, NEVER);
    CHECK_INT(count_in_log("update long"), 0);
    frame_that_stalls = 30;
    run_the_app_for(60, NEVER);
    frame_that_stalls = NEVER;
    CHECK_INT(count_in_log("update long"), 1);
    CHECK_HAS_TEXT(log_text(), "update long input_us=220000 fills_us=0 take_us=0 upload_us=0");
    CHECK_HAS_TEXT(log_text(), "ran=10 interrupt_preempts=1 thread_preempts=3 releases=2");
}

int main(void)
{
    test_the_first_tick_comes_before_anything_else_starts();
    test_the_recorder_loads_once_before_the_renderer_makes_a_texture();
    test_the_loop_ticks_from_its_first_frame_and_then_every_30_frames();
    test_the_system_state_is_logged_at_startup_with_the_build_line_first();
    test_a_changed_system_state_shows_up_when_the_frame_stats_are_published();
    test_only_a_long_update_names_the_step_that_waited();
    fake_audio_reset();
    fake_files_reset();
    return test_finish("integration/main_loop");
}
