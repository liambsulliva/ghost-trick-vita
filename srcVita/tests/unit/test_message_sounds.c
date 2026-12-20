#include <stdio.h>
#include <string.h>
#include "script_machine.h"
#include "script_talk.h"
#include "test_support.h"

#define HEARD_MAX 64
#define TICKS_TO_OPEN 14

static struct script_machine machine;
static struct script_talk_book book;
static struct script_vm vm;
static char heard[HEARD_MAX][32];
static int heard_count;

static void hear(const char *what, int first, int second)
{
    if (heard_count < HEARD_MAX) {
        snprintf(heard[heard_count], sizeof(heard[0]), "%s %d %d", what, first, second);
        heard_count = heard_count + 1;
    }
}

static unsigned int on_sound_started(const struct script_sound_start *start) { hear("sound", start->kind, 0); return 1; }
static void on_sound_played(int kind) { hear("sound", kind, 0); }
static void on_sound_kind_stopped(int kind) { hear("stop", kind, 0); }
static void on_music_started(int id) { hear("music", id, 0); }
static void on_music_started_at(int id, int volume, int ticks) { (void)id; hear("music_at", volume, ticks); }
static void on_music_stopped(int ticks) { hear("music_stop", ticks, 0); }
static void on_music_volume_changed(int volume, int ticks) { hear("volume", volume, ticks); }

static const struct script_outputs outputs = {
    .sound_started = on_sound_started,
    .sound_played = on_sound_played,
    .sound_kind_stopped = on_sound_kind_stopped,
    .music_started = on_music_started,
    .music_started_at = on_music_started_at,
    .music_stopped = on_music_stopped,
    .music_volume_changed = on_music_volume_changed
};

static int times_heard(const char *what)
{
    int index;
    int count;

    count = 0;
    for (index = 0; index < heard_count; index++) {
        count = count + (strcmp(heard[index], what) == 0);
    }
    return count;
}

static void set_up(void)
{
    static const char text[] =
        "glyph 0 0 8 8 0 0 8\n"
        "balloon_sound shout 22\n"
        "balloon_sound shout-st06_game004 23\n"
        "talk all\npage - 0 0 0 0 1 0 0 0 0\n"
        "cue 0 0 3 23 0 0\ncue 0 0 6 0 256 100\ncue 3 0 4 134 0 0\ncue 3 0 5 17 128 120\n"
        "line 0 0 4 0 0 0 0\n"
        "page - 0 0 0 0 1 0 0 0 0\n"
        "cue 0 0 3 33 0 0\ncue 0 0 7 0 0 60\n"
        "line 0 0 4 0 0 0 0\n"
        "talk radio\npage - 0 0 0 0 1 0 0 0 0\ncue 0 0 8 10 0 0\nline 0 0 1 0\n"
        "page - 0 0 0 0 1 0 0 0 0\nline 0 0 1 0\n";

    CHECK(script_talk_book_parse(text, sizeof(text) - 1, &book));
    script_machine_init(&machine, &outputs, SCRIPT_TIMING_REMASTER, NULL);
    machine.talk_book = &book;
    heard_count = 0;
}

static void step(int ticks)
{
    while (ticks > 0) {
        script_talk_step(&machine);
        ticks = ticks - 1;
    }
}

static void press(void)
{
    script_talk_note_press(&machine);
    step(1);
}

static void test_each_cue_plays_once_when_the_text_reaches_it(void)
{
    set_up();
    script_talk_open(&machine, "all");
    step(TICKS_TO_OPEN);
    CHECK_INT(times_heard("sound 23 0"), 0);
    step(2);
    CHECK_INT(times_heard("sound 23 0"), 1);
    CHECK_INT(times_heard("volume 256 100"), 1);
    CHECK_INT(times_heard("stop 134 0"), 0);
    step(60);
    CHECK_INT(times_heard("sound 23 0"), 1);
    CHECK_INT(times_heard("stop 134 0"), 1);
    CHECK_INT(times_heard("music_at 128 120"), 1);
    CHECK_INT(times_heard("volume 128 120"), 0);
    CHECK_INT(machine.music_id, 17);
    press();
    step(80);
    CHECK_INT(times_heard("sound 33 0"), 0);
    CHECK_INT(times_heard("music_stop 60 0"), 1);
    CHECK_INT(machine.music_id, 0);
}

static void test_a_page_cut_short_still_does_what_its_text_asks_for(void)
{
    set_up();
    script_talk_open(&machine, "all");
    step(TICKS_TO_OPEN);
    press();
    press();
    step(2);
    CHECK_INT(times_heard("sound 23 0"), 1);
    CHECK_INT(times_heard("stop 134 0"), 1);
    CHECK_INT(times_heard("music_at 128 120"), 1);
}

static void test_fast_forward_drops_the_sounds_and_keeps_the_music(void)
{
    set_up();
    machine.text_is_fast_forwarded = 1;
    script_talk_open(&machine, "all");
    step(TICKS_TO_OPEN + 60);
    CHECK_INT(times_heard("sound 23 0"), 0);
    CHECK_INT(times_heard("volume 256 100"), 1);
    CHECK_INT(times_heard("music_at 128 120"), 1);
}

static void test_a_track_that_already_plays_is_left_alone(void)
{
    set_up();
    machine.music_id = 17;
    script_talk_open(&machine, "all");
    step(TICKS_TO_OPEN + 60);
    CHECK_INT(times_heard("music_at 128 120"), 0);
    CHECK_INT(times_heard("volume 128 120"), 0);
}

static void test_only_the_fading_start_order_carries_a_volume(void)
{
    unsigned int words[4];

    set_up();
    memset(&vm, 0, sizeof(vm));
    memset(words, 0, sizeof(words));
    words[0] = 4;
    words[1] = 100;
    words[2] = 60;
    (void)script_ops_media_run(&machine, &vm, 0x107, words);
    CHECK_INT(times_heard("music_at 100 60"), 1);
    words[0] = 6;
    words[1] = 0;
    (void)script_ops_media_run(&machine, &vm, 0x106, words);
    CHECK_INT(times_heard("music 6 0"), 1);
}

static void test_a_named_page_sound_lasts_for_one_page_turn(void)
{
    set_up();
    script_talk_open(&machine, "radio");
    step(TICKS_TO_OPEN + 30);
    press();
    CHECK_INT(times_heard("sound 10 0"), 1);
    CHECK_INT(times_heard("sound 5 0"), 0);
    step(60);
    press();
    CHECK_INT(times_heard("sound 10 0"), 1);
    CHECK_INT(times_heard("sound 5 0"), 1);
}

static void test_a_balloon_plays_its_sound_once_as_it_grows(void)
{
    unsigned int words[8];
    int tick;

    set_up();
    CHECK_INT(script_talk_book_balloon_sound(&book, "st06-st06_game004_Expand", "shout"), 23);
    CHECK_INT(script_talk_book_balloon_sound(&book, "st06-st06_game001_Expand", "shout"), 22);
    CHECK_INT(script_talk_book_balloon_sound(&book, NULL, "quiet"), 0);
    machine.object_count = 1;
    machine.objects[0].name = "speaker";
    machine.objects[0].actor.exists = 1;
    memset(&vm, 0, sizeof(vm));
    vm.owner = &machine.objects[0];
    vm.selected_object = SCRIPT_NO_SELECTION;
    memset(words, 0, sizeof(words));
    words[1] = 100;
    (void)script_ops_media_run(&machine, &vm, 0x52, words);
    machine.balloons[SCRIPT_TAP_BALLOON_SLOTS].sound = 22;
    machine.balloons[SCRIPT_TAP_BALLOON_SLOTS].sound_in_ticks = 5;
    for (tick = 0; tick < 5; tick++) {
        script_balloons_report_changes(&machine);
    }
    CHECK_INT(times_heard("sound 22 0"), 0);
    for (tick = 0; tick < 20; tick++) {
        script_balloons_report_changes(&machine);
    }
    CHECK_INT(times_heard("sound 22 0"), 1);
}

static void test_a_cue_row_with_the_wrong_fields_is_refused(void)
{
    static const char short_row[] = "talk a\npage - 0 0 0 0 0 0 0 0 0\ncue 0 0 3\n";
    static const char no_kind[] = "balloon_sound shout\n";

    CHECK(!script_talk_book_parse(short_row, sizeof(short_row) - 1, &book));
    CHECK(!script_talk_book_parse(no_kind, sizeof(no_kind) - 1, &book));
}

int main(void)
{
    test_each_cue_plays_once_when_the_text_reaches_it();
    test_a_page_cut_short_still_does_what_its_text_asks_for();
    test_fast_forward_drops_the_sounds_and_keeps_the_music();
    test_a_track_that_already_plays_is_left_alone();
    test_only_the_fading_start_order_carries_a_volume();
    test_a_named_page_sound_lasts_for_one_page_turn();
    test_a_balloon_plays_its_sound_once_as_it_grows();
    test_a_cue_row_with_the_wrong_fields_is_refused();
    return test_finish("unit/message_sounds");
}
