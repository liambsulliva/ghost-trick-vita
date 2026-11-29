#include <stdio.h>
#include <string.h>
#include "asset_language.h"
#include "audio_volume.h"
#include "fakes/fake_platform.h"
#include "fakes/fake_renderer.h"
#include "fakes/fake_texture_files.h"
#include "file.h"
#include "game_settings.h"
#include "input.h"
#include "pause_options.h"
#include "pause_widgets.h"
#include "texture_cache.h"
#include "test_support.h"

#define CONTROLS_ROW 0
#define TEXT_SPEED_ROW 1
#define BRIGHTNESS_ROW 2
#define HIGH_CONTRAST_ROW 3
#define VISUAL_FILTER_ROW 4
#define FPS_CAP_ROW 5
#define VSYNC_ROW 6
#define MASTER_ROW 7
#define MUSIC_ROW 8
#define MUSIC_TYPE_ROW 10
#define LANGUAGE_ROW 11
#define HINTS_ROW 12
#define CREDITS_ROW 13
#define RESTORE_ROW 15
#define CREDITS_TICK_LIMIT 5000
#define UNLOCK_ROW 16

static void start_options(void)
{
    fake_files_reset();
    game_settings_set_default_music(GAME_MUSIC_ARRANGED);
    game_settings_set_music_folders("set/music_ds", "set/music");
    game_settings_defaults(game_settings_now());
    game_settings_apply();
    game_settings_set_bundled_art(1, 0);
    pause_options_show_unlock(0);
    pause_options_enter();
}

static void press_down_to(int row)
{
    int steps;

    for (steps = 0; steps < 20 && pause_options_selected_row() != row; steps++) {
        pause_options_step(INPUT_DOWN);
    }
}

static void press_up_to(int row)
{
    int steps;

    for (steps = 0; steps < 20 && pause_options_selected_row() != row; steps++) {
        pause_options_step(INPUT_UP);
    }
}

static void test_settings_survive_a_round_trip_and_bad_values_are_clamped(void)
{
    static const char clamped[] = "brightness 0\nmaster 99\nlanguage 5\n";
    struct game_settings written;
    struct game_settings read;
    char text[GAME_SETTINGS_TEXT_MAX];
    unsigned int size;

    game_settings_defaults(&written);
    written.brightness = 4;
    written.master = 3;
    written.music_type = GAME_MUSIC_ORIGINAL;
    written.hint_delay = GAME_HINTS_AFTER_10_MINUTES;
    size = game_settings_write_text(&written, text, sizeof(text));
    game_settings_defaults(&read);
    CHECK_INT(read.hint_delay, GAME_HINTS_AFTER_5_MINUTES);
    CHECK_INT(game_settings_read_text(&read, text, size), 13);
    CHECK_INT(read.hint_delay, GAME_HINTS_AFTER_10_MINUTES);
    CHECK_INT(read.brightness, 4);
    CHECK_INT(read.master, 3);
    CHECK_INT(read.music_type, GAME_MUSIC_ORIGINAL);
    CHECK_INT(game_settings_read_text(&read, clamped, (unsigned int)strlen(clamped)), 3);
    CHECK_INT(read.brightness, 1);
    CHECK_INT(read.master, GAME_SETTING_STEPS);
    CHECK_INT(read.language, 5);
    CHECK_INT(game_settings_read_text(&read, "language 9\n", 11u), 1);
    CHECK_INT(read.language, 0);
    CHECK_INT(game_settings_read_text(&read, "language -1\n", 12u), 1);
    CHECK_INT(read.language, 0);
}

static void test_full_volume_leaves_samples_untouched_and_half_scales_them(void)
{
    short samples[4] = { 1000, -1000, 32767, -32768 };

    audio_volume_set(AUDIO_PORT_SOUND, AUDIO_VOLUME_FULL);
    audio_volume_scale(AUDIO_PORT_SOUND, samples, 4);
    CHECK_INT(samples[0], 1000);
    CHECK_INT(samples[3], -32768);
    audio_volume_set(AUDIO_PORT_SOUND, AUDIO_VOLUME_FULL / 2);
    audio_volume_scale(AUDIO_PORT_SOUND, samples, 4);
    CHECK_INT(samples[0], 500);
    CHECK_INT(samples[1], -500);
    audio_volume_set(AUDIO_PORT_SOUND, AUDIO_VOLUME_FULL);
}

static void test_the_cursor_skips_rows_the_vita_fixes(void)
{
    start_options();
    CHECK_INT(pause_options_selected_row(), CONTROLS_ROW);
    pause_options_step(INPUT_DOWN);
    CHECK_INT(pause_options_selected_row(), TEXT_SPEED_ROW);
    pause_options_step(INPUT_DOWN);
    CHECK_INT(pause_options_selected_row(), BRIGHTNESS_ROW);
    pause_options_step(INPUT_DOWN);
    CHECK_INT(pause_options_selected_row(), HIGH_CONTRAST_ROW);
    pause_options_step(INPUT_DOWN);
    CHECK_INT(pause_options_selected_row(), VISUAL_FILTER_ROW);
    pause_options_step(INPUT_DOWN);
    CHECK_INT(pause_options_selected_row(), FPS_CAP_ROW);
    pause_options_step(INPUT_DOWN);
    CHECK_INT(pause_options_selected_row(), VSYNC_ROW);
    pause_options_step(INPUT_DOWN);
    CHECK_INT(pause_options_selected_row(), MASTER_ROW);
    press_down_to(RESTORE_ROW);
    pause_options_step(INPUT_DOWN);
    CHECK_INT(pause_options_selected_row(), RESTORE_ROW);
}

static const char credits_rows[] = "staffpage 0 1 15 120 45\nstaffpage 1 2 25 0 45\nstaffmusic bgm35_new\n";

static void read_credits(void)
{
    fake_files_add("set/scripts/effects.txt", (const unsigned char *)credits_rows, (unsigned int)strlen(credits_rows));
    CHECK_INT(pause_options_read_credits("set/scripts"), 2);
    fake_files_add_rgba_texture("set/textures/staff_00_01.gtex", 8, 8);
    fake_files_add_rgba_texture("set/textures/staff_01_01.gtex", 8, 8);
    fake_files_add_rgba_texture("set/textures/staff_01_02.gtex", 8, 8);
    texture_cache_clear();
    texture_cache_init("set/textures", 1u << 20);
}

static void tick_credits(void)
{
    texture_cache_upload_finished_reads(8);
    texture_cache_begin_frame();
    pause_options_tick();
}

static void test_the_credits_row_is_greyed_only_with_no_staff_pages(void)
{
    start_options();
    CHECK_INT(pause_options_read_credits("set/scripts"), 0);
    pause_options_enter();
    press_down_to(RESTORE_ROW);
    press_up_to(CREDITS_ROW);
    CHECK(pause_options_selected_row() != CREDITS_ROW);
    start_options();
    read_credits();
    pause_options_enter();
    press_down_to(CREDITS_ROW);
    CHECK_INT(pause_options_selected_row(), CREDITS_ROW);
}

static void test_the_credits_row_plays_the_staff_roll_and_circle_returns_to_options(void)
{
    start_options();
    read_credits();
    pause_options_enter();
    press_down_to(CREDITS_ROW);
    CHECK_INT(pause_options_step(INPUT_CROSS), PAUSE_OPTIONS_STAYS);
    CHECK(pause_options_credits_are_playing());
    tick_credits();
    CHECK_INT(pause_options_step(INPUT_DOWN), PAUSE_OPTIONS_STAYS);
    CHECK_INT(pause_options_selected_row(), CREDITS_ROW);
    CHECK_INT(pause_options_step(INPUT_CIRCLE), PAUSE_OPTIONS_STAYS);
    CHECK(!pause_options_credits_are_playing());
    CHECK_INT(pause_options_selected_row(), CREDITS_ROW);
    pause_options_step(INPUT_CROSS);
    CHECK(pause_options_credits_are_playing());
    CHECK_INT(pause_options_touch(1, 0, 1, 60.0f, 520.0f), INPUT_CIRCLE);
    pause_options_step(INPUT_CIRCLE);
    CHECK(!pause_options_credits_are_playing());
    pause_options_step(INPUT_CROSS);
    pause_options_leave();
    CHECK(!pause_options_credits_are_playing());
    CHECK_INT(pause_options_step(INPUT_CIRCLE), PAUSE_OPTIONS_LEAVES);
}

static void test_the_credits_return_to_options_when_the_last_page_ends(void)
{
    int ticks;

    start_options();
    read_credits();
    pause_options_enter();
    press_down_to(CREDITS_ROW);
    pause_options_step(INPUT_CROSS);
    for (ticks = 0; ticks < CREDITS_TICK_LIMIT && pause_options_credits_are_playing(); ticks++) {
        tick_credits();
    }
    CHECK(!pause_options_credits_are_playing());
    CHECK(ticks < CREDITS_TICK_LIMIT);
    CHECK_INT(pause_options_selected_row(), CREDITS_ROW);
    CHECK_INT(pause_options_step(INPUT_CIRCLE), PAUSE_OPTIONS_LEAVES);
}

static void test_the_hints_row_cycles_the_delay_and_off(void)
{
    start_options();
    CHECK_INT(game_settings_hint_delay_ticks(), 5 * 60 * 60);
    press_down_to(HINTS_ROW);
    CHECK_INT(pause_options_selected_row(), HINTS_ROW);
    pause_options_step(INPUT_CROSS);
    CHECK_INT(game_settings_now()->hint_delay, GAME_HINTS_AFTER_10_MINUTES);
    CHECK_INT(game_settings_hint_delay_ticks(), 10 * 60 * 60);
    pause_options_step(INPUT_CROSS);
    CHECK_INT(game_settings_now()->hint_delay, GAME_HINTS_OFF);
    CHECK_INT(game_settings_hint_delay_ticks(), 0);
    pause_options_step(INPUT_RIGHT);
    CHECK_INT(game_settings_now()->hint_delay, GAME_HINTS_AFTER_2_MINUTES);
    CHECK_INT(game_settings_hint_delay_ticks(), 2 * 60 * 60);
}

static void test_volume_meters_drive_the_audio_gain(void)
{
    start_options();
    press_down_to(MASTER_ROW);
    CHECK_INT(audio_volume_of(AUDIO_PORT_MUSIC), AUDIO_VOLUME_FULL);
    pause_options_step(INPUT_LEFT);
    CHECK_INT(game_settings_now()->master, GAME_SETTING_STEPS - 1);
    CHECK_INT(audio_volume_of(AUDIO_PORT_MUSIC), game_settings_volume_gain(GAME_SETTING_STEPS - 1));
    CHECK_INT(audio_volume_of(AUDIO_PORT_SOUND), game_settings_volume_gain(GAME_SETTING_STEPS - 1));
    pause_options_step(INPUT_DOWN);
    CHECK_INT(pause_options_selected_row(), MUSIC_ROW);
    pause_options_step(INPUT_LEFT);
    CHECK(audio_volume_of(AUDIO_PORT_MUSIC) < audio_volume_of(AUDIO_PORT_SOUND));
}

static void test_leaving_saves_only_what_changed(void)
{
    unsigned int size;
    const unsigned char *saved;

    start_options();
    CHECK_INT(pause_options_step(INPUT_CIRCLE), PAUSE_OPTIONS_LEAVES);
    CHECK(!fake_files_exists(GAME_SETTINGS_PATH));
    start_options();
    press_down_to(BRIGHTNESS_ROW);
    pause_options_step(INPUT_LEFT);
    CHECK_INT(pause_options_step(INPUT_CIRCLE), PAUSE_OPTIONS_LEAVES);
    saved = fake_files_contents(GAME_SETTINGS_PATH, &size);
    CHECK(saved != NULL);
    if (saved != NULL) {
        char text[GAME_SETTINGS_TEXT_MAX];

        snprintf(text, sizeof(text), "%.*s", (int)size, (const char *)saved);
        CHECK_HAS_TEXT(text, "brightness 9\n");
    }
}

static void test_restore_asks_first_and_no_keeps_the_settings(void)
{
    start_options();
    press_down_to(MASTER_ROW);
    pause_options_step(INPUT_LEFT);
    press_down_to(RESTORE_ROW);
    pause_options_step(INPUT_CROSS);
    CHECK(pause_options_dialog_is_open());
    pause_options_step(INPUT_CROSS);
    CHECK(!pause_options_dialog_is_open());
    CHECK_INT(game_settings_now()->master, GAME_SETTING_STEPS - 1);
    pause_options_step(INPUT_CROSS);
    pause_options_step(INPUT_LEFT);
    pause_options_step(INPUT_CROSS);
    CHECK_INT(game_settings_now()->master, GAME_SETTING_STEPS);
    CHECK_INT(pause_options_step(INPUT_CIRCLE), PAUSE_OPTIONS_LEAVES);
}

static void test_music_type_switches_the_music_folder_setting(void)
{
    start_options();
    press_down_to(MUSIC_TYPE_ROW);
    pause_options_step(INPUT_RIGHT);
    CHECK_INT(game_settings_now()->music_type, GAME_MUSIC_ORIGINAL);
    pause_options_step(INPUT_CROSS);
    CHECK_INT(game_settings_now()->music_type, GAME_MUSIC_ARRANGED);
}

static void test_the_language_list_opens_on_cross_and_circle_closes_it_first(void)
{
    start_options();
    game_settings_now()->language = 0;
    press_down_to(LANGUAGE_ROW);
    pause_options_step(INPUT_RIGHT);
    CHECK(!pause_options_dropdown_is_open());
    pause_options_step(INPUT_CROSS);
    CHECK(pause_options_dropdown_is_open());
    CHECK_INT(pause_options_step(INPUT_CIRCLE), PAUSE_OPTIONS_STAYS);
    CHECK(!pause_options_dropdown_is_open());
    CHECK_INT(game_settings_now()->language, 0);
}

static void use_language_in_test(int language)
{
    (void)asset_language_use(language);
}

static void test_every_listed_language_can_be_chosen_and_is_applied(void)
{
    int language;
    int index;

    game_settings_on_language(use_language_in_test);
    for (language = 0; language < ASSET_LANGUAGE_COUNT; language++) {
        start_options();
        game_settings_now()->language = 0;
        press_down_to(LANGUAGE_ROW);
        pause_options_step(INPUT_CROSS);
        for (index = 0; index < language; index++) {
            pause_options_step(INPUT_DOWN);
        }
        pause_options_step(INPUT_CROSS);
        CHECK(!pause_options_dropdown_is_open());
        CHECK_INT(game_settings_now()->language, language);
        CHECK_INT(asset_language_now(), language);
    }
    game_settings_now()->language = 0;
    game_settings_apply();
    game_settings_on_language(NULL);
}

static void test_the_language_list_shows_only_the_languages_the_set_carries(void)
{
    static const char listed[] = "en\nfr\nit\nde\nes\n";
    int index;

    game_settings_on_language(use_language_in_test);
    start_options();
    fake_files_add("set/lang/languages.txt", (const unsigned char *)listed, (unsigned int)strlen(listed));
    asset_language_init("set");
    CHECK_INT(asset_language_carried_count(), 5);
    game_settings_now()->language = 1;
    game_settings_apply();
    CHECK_INT(asset_language_now(), ASSET_LANGUAGE_ENGLISH);
    press_down_to(LANGUAGE_ROW);
    pause_options_step(INPUT_CROSS);
    CHECK(pause_options_dropdown_is_open());
    for (index = 0; index < 8; index++) {
        pause_options_step(INPUT_DOWN);
    }
    pause_options_step(INPUT_CROSS);
    CHECK_INT(game_settings_now()->language, 5);
    CHECK_INT(asset_language_now(), 5);
    pause_options_step(INPUT_CROSS);
    pause_options_step(INPUT_UP);
    pause_options_step(INPUT_UP);
    pause_options_step(INPUT_CROSS);
    CHECK_INT(game_settings_now()->language, 3);
    fake_files_reset();
    asset_language_init("set");
    CHECK_INT(asset_language_carried_count(), ASSET_LANGUAGE_COUNT);
    game_settings_now()->language = 0;
    game_settings_apply();
    game_settings_on_language(NULL);
}

static void test_every_language_in_the_open_list_draws_in_full_white(void)
{
    static const char *const names[] = { "english", "japanese", "french", "italian", "german", "spanish", "chinese_traditional", "chinese_simplified", "korean" };
    char widgets[1024];
    unsigned int used;
    const struct fake_draw *draw;
    int index;
    int language_draws;

    start_options();
    fake_renderer_reset();
    fake_files_add_rgba_texture("tex/pause_widgets.gtex", 256, 512);
    texture_cache_init("tex", 1u << 20);
    CHECK(texture_cache_load_now("pause_widgets")->state == CACHED_TEXTURE_READY);
    used = (unsigned int)snprintf(widgets, sizeof(widgets), "slice box 8 0 0 30 30\nslice choice 8 0 32 30 30\n");
    for (index = 0; index < ASSET_LANGUAGE_COUNT; index++) {
        used += (unsigned int)snprintf(widgets + used, sizeof(widgets) - used, "text language.%s 0 %d 100 20\n", names[index], 200 + index * 30);
    }
    CHECK(pause_widgets_read_text(widgets, used) > 0);
    game_settings_now()->language = 0;
    press_down_to(LANGUAGE_ROW);
    pause_options_step(INPUT_CROSS);
    CHECK(pause_options_dropdown_is_open());
    fake_renderer_clear_draws();
    pause_options_draw(0.0f);
    language_draws = 0;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        draw = fake_renderer_draw(index);
        if (!draw->is_filled_rect && draw->texture_area.y * 512.0f >= 199.0f) {
            language_draws = language_draws + 1;
            CHECK(draw->color.alpha > 0.99f);
        }
    }
    CHECK(language_draws >= ASSET_LANGUAGE_COUNT);
    pause_options_step(INPUT_CIRCLE);
}

static void test_controls_opens_a_page_that_circle_closes(void)
{
    start_options();
    pause_options_step(INPUT_CROSS);
    CHECK(pause_options_is_on_controls_page());
    CHECK_INT(pause_options_step(INPUT_CIRCLE), PAUSE_OPTIONS_STAYS);
    CHECK(!pause_options_is_on_controls_page());
}

static void test_a_tap_on_a_flame_sets_that_level(void)
{
    int tick;

    start_options();
    press_down_to(MASTER_ROW);
    for (tick = 0; tick < 120; tick++) {
        pause_options_tick();
    }
    pause_options_step(INPUT_UP);
    pause_options_step(INPUT_DOWN);
    CHECK_INT(pause_options_selected_row(), MASTER_ROW);
    CHECK_INT(pause_options_touch(1, 0, 1, 545.0f + 3.0f * 38.0f, 421.0f), 0u);
    CHECK_INT(pause_options_touch(0, 1, 0, 0.0f, 421.0f), 0u);
    CHECK_INT(pause_options_touch(1, 0, 1, 90.0f, 518.0f), INPUT_CIRCLE);
}

static void test_the_unlock_row_shows_only_once_the_code_is_entered_and_flips_a_saved_setting(void)
{
    unsigned int size;
    const unsigned char *saved;
    struct game_settings read;

    start_options();
    press_down_to(UNLOCK_ROW);
    CHECK_INT(pause_options_selected_row(), RESTORE_ROW);
    pause_options_show_unlock(1);
    pause_options_enter();
    press_down_to(UNLOCK_ROW);
    CHECK_INT(pause_options_selected_row(), UNLOCK_ROW);
    CHECK_INT(game_settings_now()->unlock_all, 0);
    pause_options_step(INPUT_CROSS);
    CHECK_INT(game_settings_now()->unlock_all, 1);
    pause_options_step(INPUT_RIGHT);
    CHECK_INT(game_settings_now()->unlock_all, 0);
    pause_options_step(INPUT_LEFT);
    CHECK_INT(pause_options_step(INPUT_CIRCLE), PAUSE_OPTIONS_LEAVES);
    saved = fake_files_contents(GAME_SETTINGS_PATH, &size);
    CHECK(saved != NULL);
    if (saved != NULL) {
        game_settings_defaults(&read);
        game_settings_read_text(&read, (const char *)saved, size);
        CHECK_INT(read.unlock_all, 1);
    }
    pause_options_show_unlock(0);
}

static void test_display_switches_flip_save_and_reach_the_renderer(void)
{
    struct game_settings read;
    const unsigned char *saved;
    unsigned int size;

    fake_renderer_reset();
    start_options();
    CHECK_INT(fake_renderer_vblanks_per_frame(), 1);
    press_down_to(FPS_CAP_ROW);
    pause_options_step(INPUT_CROSS);
    CHECK_INT(game_settings_now()->fps_cap, GAME_FPS_CAPPED);
    CHECK_INT(fake_renderer_vblanks_per_frame(), 2);
    CHECK_INT(fake_renderer_vsync_is_on(), 1);
    press_down_to(VSYNC_ROW);
    pause_options_step(INPUT_CROSS);
    CHECK_INT(game_settings_now()->vsync, 0);
    CHECK_INT(fake_renderer_vsync_is_on(), 0);
    press_up_to(HIGH_CONTRAST_ROW);
    pause_options_step(INPUT_LEFT);
    CHECK_INT(game_settings_now()->high_contrast, 1);
    CHECK_INT(pause_options_step(INPUT_CIRCLE), PAUSE_OPTIONS_LEAVES);
    saved = fake_files_contents(GAME_SETTINGS_PATH, &size);
    CHECK(saved != NULL);
    if (saved != NULL) {
        game_settings_defaults(&read);
        game_settings_read_text(&read, (const char *)saved, size);
        CHECK_INT(read.fps_cap, GAME_FPS_CAPPED);
        CHECK_INT(read.vsync, 0);
        CHECK_INT(read.high_contrast, 1);
    }
    game_settings_defaults(game_settings_now());
    game_settings_apply();
    CHECK_INT(fake_renderer_vblanks_per_frame(), 1);
    CHECK_INT(fake_renderer_vsync_is_on(), 1);
}

static void test_the_ds_art_set_pins_the_frame_rate_at_thirty(void)
{
    fake_renderer_reset();
    start_options();
    game_settings_set_art_fps_cap(GAME_FPS_CAPPED);
    CHECK_INT(game_settings_fps_is_pinned(), 1);
    CHECK_INT(game_settings_fps_cap(), GAME_FPS_CAPPED);
    CHECK_INT(fake_renderer_vblanks_per_frame(), 2);
    press_down_to(FPS_CAP_ROW);
    pause_options_step(INPUT_CROSS);
    CHECK_INT(game_settings_now()->fps_cap, GAME_FPS_FULL);
    game_settings_apply();
    CHECK_INT(fake_renderer_vblanks_per_frame(), 2);
    game_settings_set_art_fps_cap(GAME_FPS_FULL);
    CHECK_INT(game_settings_fps_is_pinned(), 0);
    CHECK_INT(fake_renderer_vblanks_per_frame(), 1);
    CHECK_INT(pause_options_step(INPUT_CIRCLE), PAUSE_OPTIONS_LEAVES);
    game_settings_defaults(game_settings_now());
    game_settings_apply();
}

static void test_the_visual_filter_chooses_only_when_both_art_sets_are_bundled(void)
{
    start_options();
    press_down_to(VISUAL_FILTER_ROW);
    CHECK_INT(pause_options_selected_row(), VISUAL_FILTER_ROW);
    CHECK_INT(game_settings_filter_is_pinned(), 1);
    pause_options_step(INPUT_CROSS);
    CHECK_INT(game_settings_now()->visual_filter, GAME_FILTER_REMASTERED);
    CHECK_INT(game_settings_visual_filter(), GAME_FILTER_REMASTERED);
    game_settings_set_bundled_art(0, 1);
    CHECK_INT(game_settings_filter_is_pinned(), 1);
    CHECK_INT(game_settings_visual_filter(), GAME_FILTER_DS);
    pause_options_step(INPUT_RIGHT);
    CHECK_INT(game_settings_now()->visual_filter, GAME_FILTER_REMASTERED);
    CHECK_INT(game_settings_visual_filter(), GAME_FILTER_DS);
    game_settings_set_bundled_art(1, 1);
    CHECK_INT(game_settings_filter_is_pinned(), 0);
    CHECK_INT(game_settings_visual_filter(), GAME_FILTER_REMASTERED);
    pause_options_step(INPUT_CROSS);
    CHECK_INT(pause_options_dialog_is_open(), 1);
    CHECK_INT(game_settings_visual_filter(), GAME_FILTER_REMASTERED);
    pause_options_step(INPUT_CROSS);
    CHECK_INT(pause_options_dialog_is_open(), 0);
    CHECK_INT(game_settings_visual_filter(), GAME_FILTER_REMASTERED);
    pause_options_step(INPUT_CROSS);
    pause_options_step(INPUT_LEFT);
    pause_options_step(INPUT_CROSS);
    CHECK_INT(pause_options_dialog_is_open(), 0);
    CHECK_INT(game_settings_now()->visual_filter, GAME_FILTER_DS);
    CHECK_INT(game_settings_visual_filter(), GAME_FILTER_DS);
    pause_options_step(INPUT_CROSS);
    pause_options_step(INPUT_LEFT);
    pause_options_step(INPUT_CROSS);
    CHECK_INT(game_settings_visual_filter(), GAME_FILTER_REMASTERED);
    game_settings_set_bundled_art(1, 0);
}

static void settle(void)
{
    int tick;

    for (tick = 0; tick < 120; tick++) {
        pause_options_tick();
    }
}

static void test_dragging_the_list_scrolls_it_without_picking_a_row(void)
{
    int level;

    start_options();
    settle();
    CHECK(pause_options_scroll() == 0.0f);
    CHECK_INT(pause_options_touch(1, 0, 1, 300.0f, 400.0f), 0u);
    CHECK_INT(pause_options_touch(0, 0, 1, 300.0f, 395.0f), 0u);
    CHECK(pause_options_scroll() == 0.0f);
    CHECK_INT(pause_options_touch(0, 0, 1, 300.0f, 250.0f), 0u);
    CHECK(pause_options_scroll() == 150.0f);
    CHECK_INT(pause_options_touch(0, 1, 0, 300.0f, 250.0f), 0u);
    settle();
    CHECK(pause_options_scroll() == 150.0f);
    CHECK_INT(pause_options_touch(1, 0, 1, 300.0f, 100.0f), 0u);
    CHECK_INT(pause_options_touch(0, 0, 1, 300.0f, 440.0f), 0u);
    CHECK(pause_options_scroll() == 0.0f);
    CHECK_INT(pause_options_touch(0, 1, 0, 300.0f, 440.0f), 0u);
    CHECK_INT(pause_options_touch(1, 0, 1, 300.0f, 400.0f), 0u);
    CHECK_INT(pause_options_touch(0, 0, 1, 300.0f, -3000.0f), 0u);
    CHECK(pause_options_scroll() > 150.0f);
    CHECK(pause_options_scroll() < 2000.0f);
    CHECK_INT(pause_options_touch(0, 1, 0, 300.0f, -3000.0f), 0u);
    press_up_to(CONTROLS_ROW);
    settle();
    CHECK(pause_options_scroll() == 0.0f);
    press_down_to(MASTER_ROW);
    settle();
    pause_options_step(INPUT_UP);
    pause_options_step(INPUT_DOWN);
    level = game_settings_now()->master;
    CHECK_INT(pause_options_touch(1, 0, 1, 545.0f + 3.0f * 38.0f, 421.0f), 0u);
    CHECK_INT(game_settings_now()->master, 4);
    CHECK_INT(pause_options_touch(0, 0, 1, 545.0f + 3.0f * 38.0f, 340.0f), 0u);
    CHECK_INT(game_settings_now()->master, level);
    CHECK_INT(pause_options_touch(0, 1, 0, 545.0f + 3.0f * 38.0f, 340.0f), 0u);
}

static void test_the_text_speed_slider_steps_cycles_and_takes_a_tap(void)
{
    start_options();
    press_down_to(TEXT_SPEED_ROW);
    CHECK_INT(pause_options_selected_row(), TEXT_SPEED_ROW);
    CHECK_INT(game_settings_now()->text_speed, GAME_TEXT_NORMAL);
    pause_options_step(INPUT_RIGHT);
    CHECK_INT(game_settings_now()->text_speed, GAME_TEXT_FAST);
    pause_options_step(INPUT_RIGHT);
    CHECK_INT(game_settings_now()->text_speed, GAME_TEXT_FAST);
    pause_options_step(INPUT_CROSS);
    CHECK_INT(game_settings_now()->text_speed, GAME_TEXT_SLOW);
    pause_options_step(INPUT_LEFT);
    CHECK_INT(game_settings_now()->text_speed, GAME_TEXT_SLOW);
    settle();
    CHECK_INT(pause_options_touch(1, 0, 1, 900.0f, 276.0f + 31.0f), 0u);
    CHECK_INT(pause_options_touch(0, 1, 0, 900.0f, 276.0f + 31.0f), 0u);
    CHECK_INT(game_settings_now()->text_speed, GAME_TEXT_FAST);
    CHECK_INT(pause_options_step(INPUT_CIRCLE), PAUSE_OPTIONS_LEAVES);
}

int main(void)
{
    test_settings_survive_a_round_trip_and_bad_values_are_clamped();
    test_full_volume_leaves_samples_untouched_and_half_scales_them();
    test_the_cursor_skips_rows_the_vita_fixes();
    test_the_hints_row_cycles_the_delay_and_off();
    test_the_credits_row_is_greyed_only_with_no_staff_pages();
    test_the_credits_row_plays_the_staff_roll_and_circle_returns_to_options();
    test_the_credits_return_to_options_when_the_last_page_ends();
    test_volume_meters_drive_the_audio_gain();
    test_leaving_saves_only_what_changed();
    test_restore_asks_first_and_no_keeps_the_settings();
    test_music_type_switches_the_music_folder_setting();
    test_the_language_list_opens_on_cross_and_circle_closes_it_first();
    test_every_listed_language_can_be_chosen_and_is_applied();
    test_the_language_list_shows_only_the_languages_the_set_carries();
    test_every_language_in_the_open_list_draws_in_full_white();
    test_controls_opens_a_page_that_circle_closes();
    test_a_tap_on_a_flame_sets_that_level();
    test_the_unlock_row_shows_only_once_the_code_is_entered_and_flips_a_saved_setting();
    test_display_switches_flip_save_and_reach_the_renderer();
    test_the_ds_art_set_pins_the_frame_rate_at_thirty();
    test_the_visual_filter_chooses_only_when_both_art_sets_are_bundled();
    test_dragging_the_list_scrolls_it_without_picking_a_row();
    test_the_text_speed_slider_steps_cycles_and_takes_a_tap();
    return test_finish("unit/pause_options");
}
