#include <string.h>
#include "script_machine.h"
#include "script_talk.h"
#include "test_support.h"

static struct script_machine machine;
static struct script_talk_book book;
static struct script_talk_view last_view;
static int volume_changes;
static int last_volume;
static int last_sound;
static int face_sounds;

static void on_talk_changed(const struct script_talk_view *view)
{
    CHECK(view->slide >= 0.0f && view->slide <= 1.0f);
    if (view->page != NULL && view->page->face_fade_ticks > 0 && machine.talk.phase == SCRIPT_TALK_OPENING) {
        CHECK(view->slide == 1.0f);
    }
    last_view = *view;
}

static void on_music_volume_changed(int volume, int ticks)
{
    (void)ticks;
    volume_changes = volume_changes + 1;
    last_volume = volume;
}

static void on_sound_played(int kind)
{
    if (kind == 6 || kind == 7) {
        last_sound = kind;
        face_sounds = face_sounds + 1;
    }
}

static const struct script_outputs outputs = {
    .talk_changed = on_talk_changed,
    .music_volume_changed = on_music_volume_changed,
    .sound_played = on_sound_played
};

static void open_talk(const char *label)
{
    static const char book_text[] =
        "glyph 0 0 8 8 0 0 8\n"
        "talk alone\n"
        "page cat 0 0 0 1 0 1 0 0 0 0 0 -1\n"
        "page cat 0 0 0 0 1 0 0 0 0 0 0 0\n"
        "line 0 0 1 0\n"
        "talk change\n"
        "page cat 0 0 0 0 1 0 0 0 0 7 0 0\n"
        "line 0 0 1 0\n"
        "page ray 0 0 0 0 1 15 0 0 0 7 0 0\n"
        "line 0 0 1 0\n"
        "talk switch\n"
        "page ray 1 0 0 0 0 30 0 0 0 0 0 0\n"
        "page cat 0 0 0 0 1 0 0 0 0 7 0 0\n"
        "line 0 0 1 0\n"
        "talk quiet\n"
        "page cat 0 0 0 0 1 0 0 0 0 0 0 0\n"
        "line 0 0 1 0\n"
        "talk slow\n"
        "page ray 0 0 0 2 0 80 0 0 0 0 0 0\n"
        "talk music_back\n"
        "page cat 0 0 0 0 1 0 0 0 0 6 0 0\n"
        "line 0 0 1 0\n"
        "page cat 0 0 0 4 0 0 0 0 0 6 0 0\n"
        "cue 0 0 6 0 256 90\n";

    CHECK(script_talk_book_parse(book_text, sizeof(book_text) - 1, &book));
    script_machine_init(&machine, &outputs, SCRIPT_TIMING_REMASTER, NULL);
    machine.talk_book = &book;
    memset(&last_view, 0, sizeof(last_view));
    volume_changes = 0;
    face_sounds = 0;
    last_sound = 0;
    script_talk_open(&machine, label);
}

static void step(int ticks)
{
    while (ticks-- > 0) {
        script_talk_step(&machine);
    }
}

static void turn_the_page(void)
{
    script_talk_note_press(&machine);
    step(1);
}

static void test_a_portrait_waits_alone_until_the_script_forwards_it(void)
{
    open_talk("alone");
    step(6);
    CHECK(last_view.page != NULL && last_view.page->has_face);
    CHECK(last_view.face_alpha == 1.0f);
    CHECK_INT(last_view.box_is_hidden, 1);
    step(200);
    CHECK_INT(machine.talk.page_index, 0);
    CHECK_INT(last_view.box_is_hidden, 1);
    CHECK_INT(face_sounds, 0);
    script_talk_note_forward(&machine);
    step(1);
    CHECK_INT(machine.talk.page_index, 1);
    CHECK_INT(last_view.box_is_hidden, 0);
    CHECK(last_view.face_alpha == 1.0f);
    CHECK(last_view.slide == 1.0f);
}

static void test_a_change_of_face_fades_in_and_then_the_text_starts(void)
{
    int tick;

    open_talk("change");
    step(40);
    CHECK_INT(face_sounds, 1);
    CHECK_INT(last_sound, 7);
    turn_the_page();
    CHECK_INT(machine.talk.page_index, 1);
    CHECK(last_view.face_alpha == 0.0f);
    for (tick = 1; tick <= 15; tick++) {
        step(1);
        CHECK(last_view.face_alpha > (float)tick / 15.0f - 0.01f && last_view.face_alpha < (float)tick / 15.0f + 0.01f);
        CHECK_INT(last_view.glyphs_shown, 0);
    }
    CHECK_INT(face_sounds, 1);
    step(2);
    CHECK_INT(face_sounds, 2);
    CHECK_INT(last_view.glyphs_shown, 1);
}

static void test_a_portrait_with_no_sound_slides_in_silence(void)
{
    open_talk("quiet");
    step(60);
    CHECK_INT(machine.talk.phase, SCRIPT_TALK_WAITING);
    CHECK_INT(face_sounds, 0);
}

static void test_a_portrait_alone_gives_way_to_a_sliding_page_with_text(void)
{
    open_talk("switch");
    step(20);
    CHECK(last_view.face_alpha == 0.5f);
    CHECK_INT(last_view.box_is_hidden, 1);
    step(30);
    CHECK_INT(last_view.box_is_hidden, 1);
    turn_the_page();
    CHECK_INT(machine.talk.phase, SCRIPT_TALK_SWITCHING_OUT);
    step(4);
    CHECK(last_view.slide > 0.0f && last_view.slide < 1.0f);
    CHECK_INT(last_view.box_is_hidden, 1);
    step(9);
    CHECK_INT(machine.talk.phase, SCRIPT_TALK_OPENING);
    CHECK(last_view.slide > 0.0f && last_view.slide < 1.0f);
    CHECK_INT(last_view.box_is_hidden, 0);
    step(20);
    CHECK_INT(last_view.glyphs_shown, 1);
}

static void test_a_long_fade_holds_the_page_until_it_ends(void)
{
    int tick;

    open_talk("slow");
    for (tick = 0; tick < 45; tick++) {
        step(1);
        CHECK(last_view.slide == 1.0f);
        CHECK_INT(last_view.box_is_hidden, 1);
    }
    CHECK(last_view.face_alpha > 0.45f && last_view.face_alpha < 0.55f);
    CHECK_INT(machine.talk.phase, SCRIPT_TALK_OPENING);
    step(45);
    CHECK(last_view.face_alpha == 1.0f);
    CHECK(machine.talk.phase != SCRIPT_TALK_OPENING);
    CHECK_INT(last_view.box_is_hidden, 1);
}

static void test_a_page_that_only_orders_music_sends_it_once_and_closes(void)
{
    open_talk("music_back");
    step(40);
    CHECK_INT(volume_changes, 0);
    CHECK(script_talk_holds_the_script(&machine));
    turn_the_page();
    step(1);
    CHECK_INT(volume_changes, 1);
    CHECK_INT(last_volume, 256);
    CHECK_INT(machine.talk.phase, SCRIPT_TALK_CLOSING);
    CHECK(script_talk_holds_the_script(&machine));
    step(9);
    CHECK(last_view.slide == 0.0f);
    CHECK_INT(volume_changes, 1);
}

int main(void)
{
    test_a_portrait_waits_alone_until_the_script_forwards_it();
    test_a_change_of_face_fades_in_and_then_the_text_starts();
    test_a_portrait_with_no_sound_slides_in_silence();
    test_a_portrait_alone_gives_way_to_a_sliding_page_with_text();
    test_a_long_fade_holds_the_page_until_it_ends();
    test_a_page_that_only_orders_music_sends_it_once_and_closes();
    return test_finish("unit/talk_portraits");
}
