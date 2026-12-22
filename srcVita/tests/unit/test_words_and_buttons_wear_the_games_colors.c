#include <math.h>
#include <string.h>
#include "fake_platform.h"
#include "fake_reader.h"
#include "fake_renderer.h"
#include "fake_texture_files.h"
#include "scene_stage.h"
#include "script_machine.h"
#include "script_tables.h"
#include "script_talk.h"
#include "script_ui_view.h"
#include "script_view.h"
#include "test_support.h"
#include "texture_cache.h"

#define PILL_FULLY_SHOWN 8
#define PILL_PULSE_TICKS 80
#define REWIND_PULSE_TICKS 104

static struct script_tables tables;
static struct script_talk_book book;

static void start(int is_ds)
{
    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_files_add_rgba_texture("assets/textures/talk_font.gtex", 32, 32);
    fake_files_add_rgba_texture("assets/textures/hud_button_art.gtex", 512, 512);
    fake_files_add_rgba_texture("assets/textures/hud_sheet.gtex", 512, 256);
    fake_files_add_rgba_texture("assets/textures/ui_select_button.gtex", 116, 116);
    texture_cache_init("assets/textures", TEXTURE_CACHE_DEFAULT_BUDGET_BYTES);
    texture_cache_use_sharp_art(is_ds);
    scene_stage_reset();
    scene_stage_hide_card();
    scene_stage_set_fade(0.0f);
    script_tables_clear(&tables);
    script_view_start(&tables);
    script_ui_view_start(&tables);
}

static int is_color(struct renderer_color color, int red, int green, int blue)
{
    return fabsf(color.red * 255.0f - (float)red) < 0.6f && fabsf(color.green * 255.0f - (float)green) < 0.6f && fabsf(color.blue * 255.0f - (float)blue) < 0.6f;
}

static void check_the_words(int is_ds, const int colors[4][3])
{
    static const char text[] = "font talk_font\nglyph 0 0 8 8 0 0 9\ntalk words\npage - 0 0 0 0 1 0\nline 40 440 4 0 8192 16384 24576\n";
    const struct cached_texture *font;
    struct script_talk_view view;
    int index;
    int found;

    start(is_ds);
    CHECK(script_talk_book_parse(text, (unsigned int)strlen(text), &book));
    font = texture_cache_load_now("talk_font");
    memset(&view, 0, sizeof(view));
    view.book = &book;
    view.page = &book.pages[0];
    view.slide = 1.0f;
    view.text_alpha = 1.0f;
    view.glyphs_shown = 4;
    script_view_talk_changed(&view);
    fake_renderer_clear_draws();
    script_view_draw_on_covers();
    found = 0;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        const struct fake_draw *draw;

        draw = fake_renderer_draw(index);
        if (draw->is_filled_rect || draw->texture != font->texture) {
            continue;
        }
        CHECK(found < 4);
        if (found < 4) {
            CHECK(is_color(draw->color, colors[found][0], colors[found][1], colors[found][2]));
        }
        found = found + 1;
    }
    CHECK_INT(found, 4);
    script_view_talk_changed(NULL);
}

static void test_talk_words_wear_each_games_own_colors(void)
{
    static const int package_presets[4][3] = { { 0, 0, 0 }, { 245, 0, 0 }, { 0, 136, 255 }, { 0, 166, 0 } };
    static const int cartridge_palette[4][3] = { { 0, 0, 0 }, { 247, 16, 16 }, { 24, 132, 231 }, { 8, 189, 8 } };

    check_the_words(0, package_presets);
    check_the_words(1, cartridge_palette);
}

static struct renderer_color fill_of_a_pill(int pulse_ticks, int is_missiles, int is_pressed)
{
    struct renderer_color color = { 0.0f, 0.0f, 0.0f, 0.0f };
    struct script_hud_view view;
    int fills;
    int index;

    memset(&view, 0, sizeof(view));
    view.pulse_ticks = pulse_ticks;
    view.pills[SCRIPT_PILL_TRICK].is_on_screen = 1;
    view.pills[SCRIPT_PILL_TRICK].slide_step = PILL_FULLY_SHOWN;
    view.pills[SCRIPT_PILL_TRICK].is_missiles = is_missiles;
    view.pills[SCRIPT_PILL_TRICK].is_pressed = is_pressed;
    script_ui_view_hud_changed(&view);
    fake_renderer_clear_draws();
    script_ui_view_draw();
    fills = 0;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        if (fake_renderer_draw(index)->is_filled_rect) {
            color = fake_renderer_draw(index)->color;
            fills = fills + 1;
        }
    }
    CHECK_INT(fills, 2);
    return color;
}

static void test_buttons_pulse_from_the_package_presets_to_four_fifths(void)
{
    start(0);
    (void)texture_cache_load_now("hud_button_art");
    (void)texture_cache_load_now("hud_sheet");
    CHECK(is_color(fill_of_a_pill(0, 0, 0), 245, 0, 0));
    CHECK(is_color(fill_of_a_pill(PILL_PULSE_TICKS / 2, 0, 0), 196, 0, 0));
    CHECK(is_color(fill_of_a_pill(PILL_PULSE_TICKS, 0, 0), 245, 0, 0));
    CHECK(is_color(fill_of_a_pill(0, 1, 0), 0, 230, 0));
    CHECK(is_color(fill_of_a_pill(PILL_PULSE_TICKS / 2, 1, 0), 0, 184, 0));
    CHECK(is_color(fill_of_a_pill(PILL_PULSE_TICKS / 4, 1, 0), 0, 207, 0));
    CHECK(is_color(fill_of_a_pill(PILL_PULSE_TICKS / 2, 0, 1), 255, 128, 0));
    CHECK(is_color(fill_of_a_pill(PILL_PULSE_TICKS / 2, 1, 1), 255, 128, 0));
}

static float rewind_brightness(int select_ticks, int press_ticks)
{
    const struct cached_texture *art;
    struct script_hud_view view;
    int index;

    art = texture_cache_load_now("ui_select_button");
    memset(&view, 0, sizeof(view));
    view.rewind_select_ticks = select_ticks;
    view.rewind_press_ticks = press_ticks;
    script_ui_view_hud_changed(&view);
    fake_renderer_clear_draws();
    script_ui_view_draw();
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        if (!fake_renderer_draw(index)->is_filled_rect && fake_renderer_draw(index)->texture == art->texture) {
            return fake_renderer_draw(index)->color.red;
        }
    }
    return -1.0f;
}

static void test_the_rewind_button_pulses_until_it_is_pressed(void)
{
    float darkest;
    float brightest;
    int tick;

    start(0);
    darkest = 1.0f;
    brightest = 0.0f;
    for (tick = SCRIPT_REWIND_SLIDE_TICKS; tick < SCRIPT_REWIND_SLIDE_TICKS + REWIND_PULSE_TICKS; tick++) {
        float brightness;

        brightness = rewind_brightness(tick, 0);
        darkest = fminf(darkest, brightness);
        brightest = fmaxf(brightest, brightness);
        CHECK(rewind_brightness(tick, 1) == 1.0f);
        CHECK(rewind_brightness(tick, 20) == 1.0f);
        CHECK(fabsf(rewind_brightness(tick + REWIND_PULSE_TICKS, 0) - brightness) < 0.001f);
    }
    CHECK(fabsf(darkest - 0.7f) < 0.001f);
    CHECK(fabsf(brightest - 1.0f) < 0.001f);
}

int main(void)
{
    test_talk_words_wear_each_games_own_colors();
    test_buttons_pulse_from_the_package_presets_to_four_fifths();
    test_the_rewind_button_pulses_until_it_is_pressed();
    return test_finish("unit/words_and_buttons_wear_the_games_colors");
}
