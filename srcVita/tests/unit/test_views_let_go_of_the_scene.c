#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fakes/fake_platform.h"
#include "fakes/fake_reader.h"
#include "fakes/fake_renderer.h"
#include "fakes/fake_texture_files.h"
#include "pause_people.h"
#include "scene_stage.h"
#include "script_bridge.h"
#include "script_machine.h"
#include "script_tables.h"
#include "script_talk.h"
#include "script_ui_view.h"
#include "script_view.h"
#include "test_support.h"
#include "texture_cache.h"

#define CORE_INFO 463
#define MARK_AGE 60
#define EFFECT_RING_ID 7
#define BALLOON_KIND 0
#define NOTE_ID 5

static struct script_tables *new_scene(const char *name)
{
    struct script_tables *tables;

    tables = calloc(1, sizeof(*tables));
    script_tables_clear(tables);
    tables->core_label_count = 1;
    tables->core_labels[0].core_info = CORE_INFO;
    snprintf(tables->core_labels[0].name_texture, sizeof(tables->core_labels[0].name_texture), "%s", name);
    snprintf(tables->core_labels[0].action_texture, sizeof(tables->core_labels[0].action_texture), "-");
    tables->core_labels[0].name_width = 160.0f;
    tables->core_labels[0].name_height = 32.0f;
    tables->movie_count = 1;
    snprintf(tables->movies[0].name, sizeof(tables->movies[0].name), "film");
    tables->movies[0].frame_count = 400;
    tables->movies[0].ticks_per_frame = 3;
    tables->effect_row_count = 1;
    tables->effect_rows[0].id = EFFECT_RING_ID;
    tables->effect_rows[0].kind = SCRIPT_EFFECT_RING;
    tables->effect_rows[0].ticks = 400;
    tables->effect_rows[0].width = 20.0f;
    tables->effect_rows[0].height = 20.0f;
    snprintf(tables->effect_rows[0].texture_name, sizeof(tables->effect_rows[0].texture_name), "ring");
    tables->balloon_row_count = 1;
    tables->balloon_rows[0].kind = BALLOON_KIND;
    tables->balloon_rows[0].part_count = 1;
    snprintf(tables->balloon_rows[0].label, sizeof(tables->balloon_rows[0].label), "shout");
    snprintf(tables->balloon_rows[0].parts[0].texture_name, sizeof(tables->balloon_rows[0].parts[0].texture_name), "bubble");
    tables->balloon_rows[0].parts[0].after_ticks = 100;
    tables->ui_clips.clip_count = 1;
    tables->ui_clips.element_count = 1;
    snprintf(tables->ui_clips.clips[0].name, sizeof(tables->ui_clips.clips[0].name), "banner");
    tables->ui_clips.clips[0].frame_count = 400;
    tables->ui_clips.clips[0].element_count = 1;
    snprintf(tables->ui_clips.elements[0].texture_name, sizeof(tables->ui_clips.elements[0].texture_name), "lettering");
    return tables;
}

static void draw_everything(void)
{
    fake_renderer_clear_draws();
    (void)script_bridge_balloon_art_is_loading();
    (void)script_view_movie_covers_the_screen();
    (void)script_view_movie_is_waiting_for_frames();
    script_view_draw_on_world();
    script_view_draw_on_covers();
}

static void show_one_of_everything(const struct script_talk_book *book)
{
    const struct script_outputs *outputs;
    struct script_talk_view talk;
    struct script_hud_view hud;

    outputs = script_bridge_outputs();
    script_view_mark_changed(1, CORE_INFO, MARK_AGE, 40.0f, 40.0f);
    outputs->effect_spawned(EFFECT_RING_ID, "ring", 10.0f, 10.0f);
    outputs->balloon_opened(0, "shout", BALLOON_KIND, 10.0f, 10.0f);
    outputs->ui_clip_started("banner", 0, 0);
    memset(&hud, 0, sizeof(hud));
    hud.side_is_on = 1;
    hud.side_hourglass_is_out = 1;
    hud.fate_level = 3;
    script_ui_view_hud_changed(&hud);
    memset(&talk, 0, sizeof(talk));
    talk.book = book;
    talk.page = &book->pages[0];
    script_view_talk_changed(&talk);
    draw_everything();
    CHECK(script_bridge_balloon_art_is_loading());
    script_view_movie_started("film");
    CHECK(script_view_movie_covers_the_screen());
    draw_everything();
}

static void prepare(void)
{
    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    texture_cache_init("assets/textures", TEXTURE_CACHE_DEFAULT_BUDGET_BYTES);
}

static void check_nothing_is_left(void)
{
    draw_everything();
    CHECK_INT(fake_renderer_draw_count(), 0);
    CHECK(!script_bridge_balloon_art_is_loading());
    CHECK(!script_view_movie_covers_the_screen());
    CHECK(!script_view_wants_snapshot());
}

static void test_stopping_lets_go_before_the_tables_are_freed(void)
{
    struct script_tables *tables;
    struct script_talk_book *book;

    prepare();
    tables = new_scene("core_old");
    book = calloc(1, sizeof(*book));
    script_bridge_start(tables);
    show_one_of_everything(book);
    script_bridge_stop();
    memset(tables, 0xff, sizeof(*tables));
    free(tables);
    free(book);
    check_nothing_is_left();
}

static void test_the_next_scene_starts_with_nothing_of_the_last(void)
{
    struct script_tables *old;
    struct script_tables *next;
    struct script_talk_book *book;

    prepare();
    old = new_scene("core_old");
    next = new_scene("core_new");
    book = calloc(1, sizeof(*book));
    script_bridge_start(old);
    show_one_of_everything(book);
    script_bridge_start(next);
    free(old);
    free(book);
    check_nothing_is_left();
    script_bridge_stop();
    free(next);
}

static void test_a_label_read_again_in_another_language_is_the_one_drawn(void)
{
    struct script_tables *tables;
    int index;
    int is_drawn;

    prepare();
    fake_files_add_rgba_texture("assets/textures/core_old.gtex", 8, 8);
    fake_files_add_rgba_texture("assets/textures/core_new.gtex", 8, 8);
    CHECK(texture_cache_load_now("core_old")->state == CACHED_TEXTURE_READY);
    CHECK(texture_cache_load_now("core_new")->state == CACHED_TEXTURE_READY);
    tables = new_scene("core_old");
    script_bridge_start(tables);
    script_view_mark_changed(1, CORE_INFO, MARK_AGE, 40.0f, 40.0f);
    tables->core_label_count = 2;
    tables->core_labels[1] = tables->core_labels[0];
    tables->core_labels[0].core_info = CORE_INFO + 1;
    snprintf(tables->core_labels[1].name_texture, sizeof(tables->core_labels[1].name_texture), "core_new");
    fake_renderer_clear_draws();
    script_view_draw_on_world();
    is_drawn = 0;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        CHECK(fake_renderer_draw(index)->texture != texture_cache_use_or_start_loading("core_old")->texture);
        is_drawn = is_drawn || fake_renderer_draw(index)->texture == texture_cache_use_or_start_loading("core_new")->texture;
    }
    CHECK(is_drawn);
    script_bridge_stop();
    free(tables);
}

static void test_the_record_keeps_its_own_copy_of_the_notes(void)
{
    static const char table[] = "order 1 5\nnote 1 5 10 card_five\n";
    unsigned char *notes;

    (void)pause_people_read_text(table, (unsigned int)strlen(table));
    notes = calloc(SCRIPT_NOTE_LIST_COUNT * SCRIPT_NOTE_ID_COUNT, 1);
    notes[SCRIPT_NOTE_ID_COUNT + NOTE_ID] = 11;
    pause_people_use_notes(notes);
    memset(notes, 0xff, SCRIPT_NOTE_LIST_COUNT * SCRIPT_NOTE_ID_COUNT);
    free(notes);
    pause_people_enter();
    CHECK_INT(pause_people_count(0), 1);
    CHECK_INT(pause_people_level(0, 0), 10);
}

int main(void)
{
    test_stopping_lets_go_before_the_tables_are_freed();
    test_the_next_scene_starts_with_nothing_of_the_last();
    test_a_label_read_again_in_another_language_is_the_one_drawn();
    test_the_record_keeps_its_own_copy_of_the_notes();
    return test_finish("unit/views_let_go_of_the_scene");
}
