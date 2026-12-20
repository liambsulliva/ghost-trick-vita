#include <string.h>
#include "fakes/fake_platform.h"
#include "fakes/fake_reader.h"
#include "fakes/fake_renderer.h"
#include "fakes/fake_texture_files.h"
#include "renderer.h"
#include "scene_stage.h"
#include "script_file.h"
#include "script_machine.h"
#include "script_tables.h"
#include "script_talk.h"
#include "script_ui_view.h"
#include "script_view.h"
#include "texture_cache.h"
#include "test_support.h"

#define OP_END 0x0
#define OP_CHANGE_SCRIPT 0x24
#define OP_WAIT 0x2f
#define OP_ENDING_MODE 0x6a
#define OP_STAFF_ROLL_START 0xf8
#define OP_STAFF_ROLL_WAIT 0xf9
#define OP_STAFF_ROLL_END 0xfa
#define FIRST_STRING 2
#define PAGE 3
#define TALK_FACE "face_test"
#define SCENE_BETWEEN_PAGES_TICKS 40
#define A_LONG_WAIT 6000
#define TICK_LIMIT 5000
#define SCRIPT_BYTES_MAX (SCRIPT_FILE_HEADER_SIZE + 128)

static struct script_machine machine;
static unsigned char page_script[SCRIPT_BYTES_MAX];
static unsigned char scene_script[SCRIPT_BYTES_MAX];
static const struct script_outputs outputs = { .staff_roll_changed = script_view_staff_roll_changed };

static void put_u16(unsigned char *at, unsigned int value)
{
    at[0] = (unsigned char)(value & 0xffu);
    at[1] = (unsigned char)(value >> 8);
}

static unsigned int make_script(unsigned char *into, const unsigned int *words, unsigned int word_count, const char *strings, unsigned int strings_size)
{
    unsigned int index;
    unsigned int code_size;

    memset(into, 0, SCRIPT_BYTES_MAX);
    memcpy(into, "1LMG", 4);
    code_size = word_count * 2u;
    put_u16(&into[0x08], code_size);
    put_u16(&into[0x0c], strings_size);
    for (index = 0; index < word_count; index++) {
        put_u16(&into[SCRIPT_FILE_HEADER_SIZE + 2 * index], words[index]);
    }
    memcpy(&into[SCRIPT_FILE_HEADER_SIZE + code_size], strings, strings_size);
    return SCRIPT_FILE_HEADER_SIZE + code_size + strings_size;
}

static int full_height_black_bars_drawn(void)
{
    int bars;
    int index;

    bars = 0;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        const struct fake_draw *draw;

        draw = fake_renderer_draw(index);
        if (draw->is_filled_rect && draw->color.red == 0.0f && draw->color.green == 0.0f && draw->color.blue == 0.0f && draw->color.alpha == 1.0f && draw->screen_area.y == 0.0f && draw->screen_area.height == (float)RENDERER_HEIGHT && draw->screen_area.width < (float)RENDERER_WIDTH) {
            bars = bars + 1;
        }
    }
    return bars;
}

static void test_the_ending_credits_draw_no_bars_beside_the_pages_or_the_scenes_between_them(void)
{
    static const unsigned int page_words[] = { OP_ENDING_MODE, OP_STAFF_ROLL_START, PAGE, OP_STAFF_ROLL_WAIT, OP_STAFF_ROLL_END, OP_CHANGE_SCRIPT, FIRST_STRING, OP_WAIT, A_LONG_WAIT, OP_END };
    static const unsigned int scene_words[] = { OP_ENDING_MODE, OP_WAIT, SCENE_BETWEEN_PAGES_TICKS, OP_CHANGE_SCRIPT, FIRST_STRING, OP_WAIT, A_LONG_WAIT, OP_END };
    static const char page_strings[] = "\0\0scene\0";
    static const char scene_strings[] = "\0\0GOTO TITLE\0";
    static struct script_tables tables;
    unsigned int size;
    int ticks;
    int ticks_with_the_roll;
    int bars;

    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    texture_cache_init("tex", 1u << 20);
    script_tables_clear(&tables);
    script_view_start(&tables);
    script_machine_init(&machine, &outputs, SCRIPT_TIMING_DS, NULL);
    size = make_script(page_script, page_words, sizeof(page_words) / sizeof(page_words[0]), page_strings, sizeof(page_strings) - 1);
    CHECK(script_machine_add_source(&machine, "page", page_script, size, NULL));
    size = make_script(scene_script, scene_words, sizeof(scene_words) / sizeof(scene_words[0]), scene_strings, sizeof(scene_strings) - 1);
    CHECK(script_machine_add_source(&machine, "scene", scene_script, size, NULL));
    CHECK(script_machine_start(&machine, "page"));
    ticks_with_the_roll = 0;
    bars = 0;
    for (ticks = 0; ticks < TICK_LIMIT && !machine.is_finished; ticks++) {
        script_machine_tick(&machine);
        ticks_with_the_roll = ticks_with_the_roll + machine.staff_roll.is_on;
        fake_renderer_clear_draws();
        script_view_draw_on_covers();
        bars = bars + full_height_black_bars_drawn();
    }
    CHECK(ticks_with_the_roll > 0);
    CHECK_INT(machine.title_is_wanted, 1);
    CHECK_INT(bars, 0);
}

static int is_a_black_screen(const struct fake_draw *draw, float alpha)
{
    return draw->is_filled_rect && draw->color.red == 0.0f && draw->color.green == 0.0f && draw->color.blue == 0.0f && draw->color.alpha == alpha && draw->screen_area.x == 0.0f && draw->screen_area.y == 0.0f && draw->screen_area.width == (float)RENDERER_WIDTH && draw->screen_area.height == (float)RENDERER_HEIGHT;
}

static int last_black_screen(float alpha)
{
    int index;

    for (index = fake_renderer_draw_count() - 1; index >= 0; index--) {
        if (is_a_black_screen(fake_renderer_draw(index), alpha)) {
            return index;
        }
    }
    return -1;
}

static void draw_the_covers_at(float fade)
{
    scene_stage_set_fade(fade);
    fake_renderer_clear_draws();
    script_view_draw_on_covers();
}

static void test_a_staff_page_hides_the_talk_and_the_room_and_fades_with_the_script(void)
{
    static struct script_tables tables;
    static struct script_talk_book book;
    struct script_talk_view talk;
    struct script_hud_view hud;
    renderer_texture page_texture;
    int draws_without_the_page;
    int black_screen;

    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_files_add_rgba_texture("tex/staff_03_01.gtex", 8, 8);
    fake_files_add_rgba_texture("tex/side_label.gtex", 8, 8);
    fake_files_add_rgba_texture("tex/" TALK_FACE ".gtex", 8, 8);
    texture_cache_init("tex", 1u << 20);
    CHECK(texture_cache_load_now("staff_03_01")->state == CACHED_TEXTURE_READY);
    CHECK(texture_cache_load_now("side_label")->state == CACHED_TEXTURE_READY);
    CHECK(texture_cache_load_now(TALK_FACE)->state == CACHED_TEXTURE_READY);
    page_texture = texture_cache_load_now("staff_03_01")->texture;
    script_tables_clear(&tables);
    script_view_start(&tables);
    script_ui_view_start(&tables);
    memset(&book, 0, sizeof(book));
    book.pages[0].has_face = 1;
    memcpy(book.pages[0].face_texture, TALK_FACE, sizeof(TALK_FACE));
    memset(&talk, 0, sizeof(talk));
    talk.book = &book;
    talk.page = &book.pages[0];
    talk.slide = 1.0f;
    script_view_talk_changed(&talk);
    memset(&hud, 0, sizeof(hud));
    hud.side_is_on = 1;
    script_ui_view_hud_changed(&hud);
    draw_the_covers_at(0.0f);
    draws_without_the_page = fake_renderer_draw_count();
    CHECK(draws_without_the_page >= 2);
    CHECK_INT(last_black_screen(1.0f), -1);

    script_view_staff_roll_changed(1, PAGE, 1, 0.0f);
    draw_the_covers_at(0.0f);
    black_screen = last_black_screen(1.0f);
    CHECK_INT(black_screen, draws_without_the_page);
    CHECK_INT(fake_renderer_draw_count(), black_screen + 2);
    CHECK(fake_renderer_draw(black_screen + 1)->texture == page_texture);
    draw_the_covers_at(0.5f);
    CHECK_INT(last_black_screen(0.5f), fake_renderer_draw_count() - 1);
    draw_the_covers_at(1.0f);
    CHECK_INT(last_black_screen(1.0f), fake_renderer_draw_count() - 1);

    script_view_staff_roll_changed(0, PAGE, 1, 0.0f);
    draw_the_covers_at(0.0f);
    CHECK_INT(fake_renderer_draw_count(), draws_without_the_page);
    CHECK_INT(last_black_screen(1.0f), -1);
}

int main(void)
{
    test_the_ending_credits_draw_no_bars_beside_the_pages_or_the_scenes_between_them();
    test_a_staff_page_hides_the_talk_and_the_room_and_fades_with_the_script();
    return test_finish("unit/ending_credits_have_no_side_bars");
}
