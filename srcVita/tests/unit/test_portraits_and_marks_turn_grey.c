#include <string.h>
#include "fakes/fake_platform.h"
#include "fakes/fake_reader.h"
#include "fakes/fake_renderer.h"
#include "fakes/fake_texture_files.h"
#include "scene_stage.h"
#include "scene_view.h"
#include "script_tables.h"
#include "script_talk.h"
#include "script_view.h"
#include "texture_cache.h"
#include "test_support.h"

#define PORTRAIT "cmn_face_lynne"
#define MARK "alert_mark"
#define BOX_TOP_WITH_HEAD 2

static struct script_tables tables;
static struct script_talk_book book;

static void set_up(void)
{
    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_files_add_rgba_texture("tex/" PORTRAIT ".gtex", 8, 8);
    fake_files_add_rgba_texture("tex/" MARK ".gtex", 8, 8);
    texture_cache_init("tex", 1u << 20);
    scene_stage_reset();
    script_tables_clear(&tables);
    script_view_start(&tables);
}

static int is_drawn(const char *name)
{
    renderer_texture wanted;
    int index;

    wanted = texture_cache_load_now(name)->texture;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        if (fake_renderer_draw(index)->texture == wanted) {
            return 1;
        }
    }
    return 0;
}

static void draw_the_talk_at_alpha(int is_top_box, float alpha)
{
    struct script_talk_view talk;

    memset(&book, 0, sizeof(book));
    book.pages[0].has_face = 1;
    book.pages[0].is_top_box = is_top_box;
    memcpy(book.pages[0].face_texture, PORTRAIT, sizeof(PORTRAIT));
    memset(&talk, 0, sizeof(talk));
    talk.book = &book;
    talk.page = &book.pages[0];
    talk.slide = 1.0f;
    talk.face_alpha = alpha;
    script_view_talk_changed(&talk);
    CHECK(texture_cache_load_now(PORTRAIT)->state == CACHED_TEXTURE_READY);
    CHECK(texture_cache_load_now(PORTRAIT TEXTURE_CACHE_GRAYSCALE_SUFFIX)->state == CACHED_TEXTURE_READY);
    fake_renderer_clear_draws();
    script_view_draw_on_covers();
}

static void draw_the_talk(int is_top_box)
{
    draw_the_talk_at_alpha(is_top_box, 1.0f);
}

static float portrait_alpha(void)
{
    renderer_texture portrait = texture_cache_load_now(PORTRAIT)->texture;
    int index;

    for (index = 0; index < fake_renderer_draw_count(); index++) {
        const struct fake_draw *draw = fake_renderer_draw(index);

        if (draw->texture == portrait) {
            return draw->color.alpha;
        }
    }
    return 0.0f;
}

static void test_white_covers_the_portrait_but_leaves_the_speaker_icon(void)
{
    set_up();
    scene_effects_set_flash(scene_stage_effects(), 0.5f);
    draw_the_talk_at_alpha(0, 0.5f);
    CHECK(portrait_alpha() == 0.25f);
    scene_effects_set_flash(scene_stage_effects(), 1.0f);
    draw_the_talk(0);
    CHECK(portrait_alpha() == 0.0f);
    draw_the_talk(BOX_TOP_WITH_HEAD);
    CHECK(portrait_alpha() == 1.0f);
    scene_effects_set_flash(scene_stage_effects(), 0.0f);
    draw_the_talk(0);
    CHECK(portrait_alpha() == 1.0f);
}

static void check_the_portrait(int is_top_box)
{
    set_up();
    draw_the_talk(is_top_box);
    CHECK(is_drawn(PORTRAIT));
    CHECK(!is_drawn(PORTRAIT TEXTURE_CACHE_GRAYSCALE_SUFFIX));
    scene_stage_set_mono_mode(1);
    draw_the_talk(is_top_box);
    CHECK(!is_drawn(PORTRAIT));
    CHECK(is_drawn(PORTRAIT TEXTURE_CACHE_GRAYSCALE_SUFFIX));
    scene_stage_set_mono_mode(0);
    draw_the_talk(is_top_box);
    CHECK(is_drawn(PORTRAIT));
}

static void test_a_mark_over_an_actor_turns_grey_with_the_room(void)
{
    set_up();
    scene_layers_show_overlay(scene_stage_layers(), 1, MARK, 100.0f, 60.0f, 20.0f, 20.0f, 0);
    CHECK(texture_cache_load_now(MARK)->state == CACHED_TEXTURE_READY);
    CHECK(texture_cache_load_now(MARK TEXTURE_CACHE_GRAYSCALE_SUFFIX)->state == CACHED_TEXTURE_READY);
    fake_renderer_clear_draws();
    scene_view_draw_covers(scene_stage_view());
    CHECK(is_drawn(MARK));
    scene_stage_set_mono_mode(1);
    fake_renderer_clear_draws();
    scene_view_draw_covers(scene_stage_view());
    CHECK(!is_drawn(MARK));
    CHECK(is_drawn(MARK TEXTURE_CACHE_GRAYSCALE_SUFFIX));
}

static void check_a_spared_portrait(int is_top_box)
{
    set_up();
    scene_stage_set_mono_mode(1);
    scene_stage_spare_new_art_from_grey();
    draw_the_talk(is_top_box);
    CHECK(is_drawn(PORTRAIT));
    CHECK(!is_drawn(PORTRAIT TEXTURE_CACHE_GRAYSCALE_SUFFIX));
    set_up();
    scene_stage_fade_to_mono(0);
    CHECK(scene_stage_is_all_grey());
    draw_the_talk(is_top_box);
    CHECK(is_drawn(PORTRAIT));
    scene_stage_set_mono_mode(1);
    draw_the_talk(is_top_box);
    CHECK(!is_drawn(PORTRAIT));
}

static const struct fake_draw *draw_of(const char *name)
{
    renderer_texture wanted;
    int index;

    wanted = texture_cache_load_now(name)->texture;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        if (fake_renderer_draw(index)->texture == wanted) {
            return fake_renderer_draw(index);
        }
    }
    return NULL;
}

static void check_the_tone(const char *name, int is_blue)
{
    const struct fake_draw *draw;

    draw = draw_of(name);
    CHECK(draw != NULL);
    if (draw != NULL) {
        CHECK_INT(draw->color.red < draw->color.green && draw->color.green < draw->color.blue, is_blue);
        CHECK(draw->color.blue == 1.0f);
    }
}

static void test_a_security_camera_shows_its_room_in_blue(void)
{
    set_up();
    scene_layers_show_overlay(scene_stage_layers(), 1, MARK, 100.0f, 60.0f, 20.0f, 20.0f, 0);
    CHECK(texture_cache_load_now(MARK TEXTURE_CACHE_GRAYSCALE_SUFFIX)->state == CACHED_TEXTURE_READY);
    scene_stage_set_camera_tone();
    draw_the_talk(0);
    check_the_tone(PORTRAIT TEXTURE_CACHE_GRAYSCALE_SUFFIX, 1);
    fake_renderer_clear_draws();
    scene_view_draw_covers(scene_stage_view());
    check_the_tone(MARK TEXTURE_CACHE_GRAYSCALE_SUFFIX, 1);
    scene_stage_set_mono_mode(1);
    fake_renderer_clear_draws();
    scene_view_draw_covers(scene_stage_view());
    check_the_tone(MARK TEXTURE_CACHE_GRAYSCALE_SUFFIX, 0);
}

int main(void)
{
    test_white_covers_the_portrait_but_leaves_the_speaker_icon();
    test_a_security_camera_shows_its_room_in_blue();
    check_the_portrait(0);
    check_the_portrait(BOX_TOP_WITH_HEAD);
    check_a_spared_portrait(0);
    check_a_spared_portrait(BOX_TOP_WITH_HEAD);
    test_a_mark_over_an_actor_turns_grey_with_the_room();
    fake_files_reset();
    return test_finish("unit/portraits_and_marks_turn_grey");
}
