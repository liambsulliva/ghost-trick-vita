#include <math.h>
#include <string.h>
#include "fakes/fake_platform.h"
#include "fakes/fake_reader.h"
#include "fakes/fake_renderer.h"
#include "fakes/fake_texture_files.h"
#include "game_settings.h"
#include "input.h"
#include "pause_chapters.h"
#include "pause_menu.h"
#include "pause_options.h"
#include "pause_widgets.h"
#include "renderer.h"
#include "run_log.h"
#include "test_support.h"
#include "texture_cache.h"
#include "title_menu.h"

#define SETTLE_STEPS 40
#define LEAVE_STEPS 200
#define FLASH_STEPS 4
#define HOLD_STEPS 120
#define FADE_STEPS 60
#define LOGO_FADE_STEPS 15
#define LOGO_HOLD_STEPS 90
#define CURSOR_SOUND 1
#define PICK_SOUND 26
#define SOUND_LOG_MAX 16

static const char widget_text[] =
    "slice title_button 18 0 0 64 56\nslice title_button_selected 18 64 0 64 56\n"
    "slice title_icon 14 128 0 48 48\nslice title_icon_selected 14 176 0 48 48\n"
    "slice title_button_pressed 18 0 192 58 58\nslice title_icon_pressed 15 64 192 48 48\n"
    "slice button 28 0 64 64 56\nslice button_selected 28 64 64 64 56\nslice back 17 128 64 42 34\nslice box 22 0 128 56 56\nslice choice 17 64 128 42 34\n"
    "text title.continue 0 200 120 40\ntext title.chapter_select 0 240 200 40\ntext title.new_game 0 280 130 40\ntext title.options 0 320 110 40\ntext title.language 0 360 120 40\ntext title.credits 0 450 110 40\n"
    "text row.yes 0 400 40 30\ntext row.no 0 430 40 30\ntext row.reset_ask 0 460 200 30\ntext row.new_game_ask 0 490 200 30\n"
    "text bar.back 200 200 40 20\ntext bar.title_continue 200 220 200 20\ntext bar.title_new_game 200 240 200 20\n"
    "cell trash 300 0 40 44\nglyph circle 0 0 40\n";

static const char credits_rows[] = "staffpage 0 1 15 120 45\nstaffpage 1 2 25 0 45\n";

static int save_is_there;
static int clear_is_marked;
static int erase_calls;
static int sounds[SOUND_LOG_MAX];
static int sound_count;

static void on_sound(int kind)
{
    if (sound_count < SOUND_LOG_MAX) {
        sounds[sound_count] = kind;
    }
    sound_count = sound_count + 1;
}

static int has_save(void)
{
    return save_is_there;
}

static int is_cleared(void)
{
    return clear_is_marked;
}

static int erase(void)
{
    erase_calls = erase_calls + 1;
    save_is_there = 0;
    return 1;
}

static int chapter_reached(int chapter)
{
    return chapter <= 3;
}

static void start_with_art(int with_save)
{
    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_files_add("set/pause/widgets.txt", (const unsigned char *)widget_text, (unsigned int)strlen(widget_text));
    fake_files_add_rgba_texture("set/textures/pause_widgets.gtex", 512, 512);
    fake_files_add_rgba_texture("set/textures/hud_sheet.gtex", 8, 8);
    fake_files_add_rgba_texture("set/textures/pause_backdrop.gtex", 960, 544);
    fake_files_add_rgba_texture("set/textures/title_logo.gtex", 720, 232);
    fake_files_add_rgba_texture("set/textures/hud_button_art.gtex", 512, 512);
    texture_cache_init("set/textures", 8u << 20);
    fake_files_add("set/scripts/effects.txt", (const unsigned char *)credits_rows, (unsigned int)strlen(credits_rows));
    CHECK_INT(pause_options_read_credits("set/scripts"), 2);
    game_settings_defaults(game_settings_now());
    CHECK(pause_widgets_load("set") > 0);
    save_is_there = with_save;
    clear_is_marked = 0;
    erase_calls = 0;
    title_menu_use(has_save, is_cleared, erase);
    title_menu_use_sound(on_sound);
    sound_count = 0;
    pause_chapters_use(chapter_reached);
}

static void frame(const struct input_state *input)
{
    texture_cache_upload_finished_reads(8);
    texture_cache_begin_frame();
    title_menu_update(input, PAUSE_TICK_US);
}

static void press(unsigned int buttons)
{
    struct input_state input;

    memset(&input, 0, sizeof(input));
    input.pressed = buttons;
    frame(&input);
}

static void touch(int is_down, float x, float y)
{
    struct input_state input;

    memset(&input, 0, sizeof(input));
    input.touch_is_down = is_down;
    input.touch_x = x;
    input.touch_y = y;
    frame(&input);
}

static void wait_steps(int count)
{
    int step;

    for (step = 0; step < count; step++) {
        press(0);
    }
}

static void open_until_shown(void)
{
    title_menu_open();
    wait_steps(SETTLE_STEPS);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_SHOWING);
}

static void test_without_a_save_only_new_game_options_language_and_credits_show(void)
{
    int chapter;

    start_with_art(0);
    CHECK(title_menu_is_ready());
    open_until_shown();
    CHECK(title_menu_shows(TITLE_ITEM_NEW_GAME));
    CHECK(title_menu_shows(TITLE_ITEM_OPTIONS));
    CHECK(title_menu_shows(TITLE_ITEM_LANGUAGE));
    CHECK(title_menu_shows(TITLE_ITEM_CREDITS));
    CHECK(!title_menu_shows(TITLE_ITEM_CONTINUE));
    CHECK(!title_menu_shows(TITLE_ITEM_CHAPTERS));
    CHECK(!title_menu_shows(TITLE_ITEM_ERASE));
    CHECK(!title_menu_shows(TITLE_ITEM_RECORD));
    CHECK_INT(title_menu_cursor(), TITLE_ITEM_NEW_GAME);
    press(INPUT_CROSS);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_HOLDING);
    CHECK_INT(title_menu_takes_request(&chapter), TITLE_REQUEST_NONE);
    wait_steps(LEAVE_STEPS);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_LEAVING);
    CHECK_INT(title_menu_takes_request(&chapter), TITLE_REQUEST_NEW_GAME);
    CHECK(!title_menu_is_open());
    CHECK_INT(title_menu_takes_request(&chapter), TITLE_REQUEST_NONE);
}

static void test_with_a_save_the_cursor_starts_on_continue_and_picks_it(void)
{
    int chapter;

    start_with_art(1);
    open_until_shown();
    CHECK(title_menu_shows(TITLE_ITEM_CONTINUE));
    CHECK(title_menu_shows(TITLE_ITEM_CHAPTERS));
    CHECK(title_menu_shows(TITLE_ITEM_ERASE));
    CHECK(title_menu_shows(TITLE_ITEM_NEW_GAME));
    CHECK(!title_menu_shows(TITLE_ITEM_RECORD));
    CHECK_INT(title_menu_cursor(), TITLE_ITEM_CONTINUE);
    press(INPUT_CROSS);
    wait_steps(LEAVE_STEPS);
    CHECK_INT(title_menu_takes_request(&chapter), TITLE_REQUEST_CONTINUE);
}

static void test_the_cursor_moves_to_the_nearest_entry_each_way(void)
{
    start_with_art(1);
    open_until_shown();
    press(INPUT_LEFT);
    CHECK_INT(title_menu_cursor(), TITLE_ITEM_CHAPTERS);
    press(INPUT_LEFT);
    CHECK_INT(title_menu_cursor(), TITLE_ITEM_CHAPTERS);
    press(INPUT_DOWN);
    CHECK_INT(title_menu_cursor(), TITLE_ITEM_NEW_GAME);
    press(INPUT_DOWN);
    CHECK_INT(title_menu_cursor(), TITLE_ITEM_LANGUAGE);
    press(INPUT_RIGHT);
    CHECK_INT(title_menu_cursor(), TITLE_ITEM_CREDITS);
    press(INPUT_UP);
    CHECK_INT(title_menu_cursor(), TITLE_ITEM_OPTIONS);
    press(INPUT_UP);
    CHECK_INT(title_menu_cursor(), TITLE_ITEM_CONTINUE);
    press(INPUT_UP);
    CHECK_INT(title_menu_cursor(), TITLE_ITEM_ERASE);
    press(INPUT_DOWN);
    CHECK_INT(title_menu_cursor(), TITLE_ITEM_CONTINUE);
}

static void test_erasing_asks_first_and_yes_leaves_only_a_new_game(void)
{
    start_with_art(1);
    open_until_shown();
    press(INPUT_UP);
    CHECK_INT(title_menu_cursor(), TITLE_ITEM_ERASE);
    press(INPUT_CROSS);
    CHECK(title_menu_dialog_is_open());
    press(INPUT_CROSS);
    CHECK(!title_menu_dialog_is_open());
    CHECK_INT(erase_calls, 0);
    CHECK(title_menu_shows(TITLE_ITEM_CONTINUE));
    press(INPUT_CROSS);
    press(INPUT_CIRCLE);
    CHECK_INT(erase_calls, 0);
    press(INPUT_CROSS);
    press(INPUT_LEFT);
    press(INPUT_CROSS);
    CHECK_INT(erase_calls, 1);
    CHECK(!title_menu_shows(TITLE_ITEM_CONTINUE));
    CHECK(!title_menu_shows(TITLE_ITEM_ERASE));
    CHECK_INT(title_menu_cursor(), TITLE_ITEM_NEW_GAME);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_SHOWING);
}

static void test_a_new_game_over_a_save_asks_first(void)
{
    int chapter;

    start_with_art(1);
    open_until_shown();
    press(INPUT_DOWN);
    CHECK_INT(title_menu_cursor(), TITLE_ITEM_OPTIONS);
    press(INPUT_LEFT);
    CHECK_INT(title_menu_cursor(), TITLE_ITEM_NEW_GAME);
    sound_count = 0;
    press(INPUT_CROSS);
    CHECK(title_menu_dialog_is_open());
    CHECK_INT(sound_count, 1);
    CHECK_INT(sounds[0], CURSOR_SOUND);
    press(INPUT_CROSS);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_SHOWING);
    press(INPUT_CROSS);
    press(INPUT_LEFT);
    sound_count = 0;
    press(INPUT_CROSS);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_HOLDING);
    CHECK_INT(sounds[sound_count - 1], PICK_SOUND);
    wait_steps(LEAVE_STEPS);
    CHECK_INT(title_menu_takes_request(&chapter), TITLE_REQUEST_NEW_GAME);
}

static void test_chapter_select_pans_to_the_grid_and_plays_a_reached_chapter(void)
{
    int chapter;

    start_with_art(1);
    open_until_shown();
    press(INPUT_LEFT);
    press(INPUT_CROSS);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_PANNING_OUT);
    wait_steps(SETTLE_STEPS);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_SUBMENU);
    CHECK_INT(pause_chapters_selected(), 3);
    press(INPUT_CIRCLE);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_PANNING_BACK);
    wait_steps(SETTLE_STEPS);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_SHOWING);
    CHECK_INT(title_menu_cursor(), TITLE_ITEM_CHAPTERS);
    press(INPUT_CROSS);
    wait_steps(SETTLE_STEPS);
    press(INPUT_LEFT);
    press(INPUT_CROSS);
    CHECK(pause_chapters_dialog_is_open());
    press(INPUT_LEFT);
    press(INPUT_CROSS);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_HOLDING);
    wait_steps(LEAVE_STEPS);
    CHECK_INT(title_menu_takes_request(&chapter), TITLE_REQUEST_CHAPTER);
    CHECK_INT(chapter, 2);
}

static void test_language_opens_the_options_language_list_and_closing_it_returns(void)
{
    start_with_art(0);
    open_until_shown();
    press(INPUT_DOWN);
    CHECK_INT(title_menu_cursor(), TITLE_ITEM_LANGUAGE);
    press(INPUT_CROSS);
    wait_steps(SETTLE_STEPS);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_SUBMENU);
    CHECK(pause_options_dropdown_is_open());
    press(INPUT_CIRCLE);
    press(0);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_PANNING_BACK);
}

static void test_options_opens_the_pause_options_screen(void)
{
    start_with_art(0);
    open_until_shown();
    press(INPUT_RIGHT);
    CHECK_INT(title_menu_cursor(), TITLE_ITEM_OPTIONS);
    press(INPUT_CROSS);
    wait_steps(SETTLE_STEPS);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_SUBMENU);
    CHECK(!pause_options_dropdown_is_open());
    press(INPUT_CIRCLE);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_PANNING_BACK);
}

static void test_tapping_an_entry_selects_it_and_lifting_on_it_picks_it(void)
{
    start_with_art(1);
    open_until_shown();
    touch(1, 790.0f, 350.0f);
    CHECK_INT(title_menu_cursor(), TITLE_ITEM_OPTIONS);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_SHOWING);
    touch(0, 790.0f, 350.0f);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_PANNING_OUT);
}

static void test_a_cleared_game_shows_the_notebook_only_once_the_people_screen_is_loaded(void)
{
    start_with_art(1);
    clear_is_marked = 1;
    open_until_shown();
    CHECK(!title_menu_shows(TITLE_ITEM_RECORD));
}

static const struct fake_draw *cover(void)
{
    fake_renderer_clear_draws();
    title_menu_draw();
    return fake_renderer_draw(fake_renderer_draw_count() - 1);
}

static void test_the_screen_fades_in_from_black_and_a_pick_flashes_white_holds_then_fades_to_black(void)
{
    const struct fake_draw *draw;
    int chapter;

    start_with_art(0);
    title_menu_open();
    fake_renderer_clear_draws();
    title_menu_draw();
    CHECK_INT(fake_renderer_draw_count(), 1);
    draw = fake_renderer_draw(0);
    CHECK(draw->is_filled_rect);
    CHECK(draw->color.red == 0.0f);
    wait_steps(SETTLE_STEPS);
    fake_renderer_clear_draws();
    title_menu_draw();
    CHECK(fake_renderer_draw_count() > 4);
    CHECK(!fake_renderer_draw(fake_renderer_draw_count() - 1)->is_filled_rect || fake_renderer_draw(fake_renderer_draw_count() - 1)->color.alpha < 1.0f);
    sound_count = 0;
    press(INPUT_CROSS);
    CHECK_INT(sound_count, 1);
    CHECK_INT(sounds[0], PICK_SOUND);
    draw = cover();
    CHECK(draw->is_filled_rect);
    CHECK(draw->color.red == 1.0f);
    CHECK(draw->color.alpha > 0.5f);
    wait_steps(FLASH_STEPS);
    draw = cover();
    CHECK(!draw->is_filled_rect || draw->color.alpha == 0.0f);
    wait_steps(HOLD_STEPS - FLASH_STEPS - 2);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_HOLDING);
    wait_steps(2);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_HIDING);
    wait_steps(FADE_STEPS / 2);
    draw = cover();
    CHECK(draw->is_filled_rect);
    CHECK(draw->color.red == 0.0f);
    CHECK(draw->color.alpha > 0.4f && draw->color.alpha < 0.6f);
    CHECK_INT(title_menu_takes_request(&chapter), TITLE_REQUEST_NONE);
    wait_steps(FADE_STEPS / 2 + 1);
    draw = cover();
    CHECK(draw->is_filled_rect);
    CHECK(draw->color.red == 0.0f);
    CHECK(draw->color.alpha == 1.0f);
    CHECK_INT(title_menu_takes_request(&chapter), TITLE_REQUEST_NEW_GAME);
}

static int slice_draws(float x, float y, float width)
{
    const struct fake_draw *draw;
    int count;
    int index;

    fake_renderer_clear_draws();
    title_menu_draw();
    count = 0;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        draw = fake_renderer_draw(index);
        if (!draw->is_filled_rect && draw->texture_area.y == y / 512.0f && draw->texture_area.x >= x / 512.0f && draw->texture_area.x < (x + width) / 512.0f) {
            count = count + 1;
        }
    }
    return count;
}

static void test_a_picked_button_looks_pressed_through_the_hold_and_the_fade(void)
{
    start_with_art(1);
    open_until_shown();
    CHECK_INT(slice_draws(0.0f, 192.0f, 58.0f), 0);
    CHECK_INT(slice_draws(64.0f, 0.0f, 64.0f), 3);
    press(INPUT_CROSS);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_HOLDING);
    CHECK_INT(slice_draws(0.0f, 192.0f, 58.0f), 3);
    CHECK_INT(slice_draws(64.0f, 0.0f, 64.0f), 0);
    wait_steps(HOLD_STEPS + FADE_STEPS / 2);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_HIDING);
    CHECK_INT(slice_draws(0.0f, 192.0f, 58.0f), 3);
    CHECK_INT(slice_draws(64.0f, 0.0f, 64.0f), 0);
}

static void test_the_trash_looks_pressed_while_its_ask_is_open_and_not_after_no(void)
{
    start_with_art(1);
    open_until_shown();
    press(INPUT_UP);
    CHECK_INT(title_menu_cursor(), TITLE_ITEM_ERASE);
    CHECK_INT(slice_draws(64.0f, 192.0f, 48.0f), 0);
    press(INPUT_CROSS);
    CHECK_INT(slice_draws(64.0f, 192.0f, 48.0f), 3);
    press(INPUT_CIRCLE);
    CHECK_INT(slice_draws(64.0f, 192.0f, 48.0f), 0);
    CHECK_INT(slice_draws(176.0f, 0.0f, 48.0f), 3);
}

static void test_moving_the_cursor_and_opening_the_chapters_both_play_the_cursor_sound(void)
{
    start_with_art(1);
    open_until_shown();
    sound_count = 0;
    press(INPUT_LEFT);
    CHECK_INT(sound_count, 1);
    CHECK_INT(sounds[0], CURSOR_SOUND);
    press(INPUT_CROSS);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_PANNING_OUT);
    CHECK_INT(sound_count, 2);
    CHECK_INT(sounds[1], CURSOR_SOUND);
}

static int steer_to(int item)
{
    static const unsigned int ways[4] = { INPUT_UP, INPUT_DOWN, INPUT_LEFT, INPUT_RIGHT };
    int route;
    int step;

    for (route = 0; route < 64; route++) {
        open_until_shown();
        for (step = 0; step < 3 && title_menu_cursor() != item; step++) {
            press(ways[(route >> (step * 2)) & 3]);
        }
        if (title_menu_cursor() == item) {
            return 1;
        }
    }
    return 0;
}

static void test_the_start_sound_plays_only_when_a_press_leaves_for_the_game(void)
{
    int with_save;
    int item;
    int step;
    int left_menu;

    for (with_save = 0; with_save < 2; with_save++) {
        for (item = 0; item < TITLE_MENU_ITEM_COUNT; item++) {
            start_with_art(with_save);
            open_until_shown();
            if (!title_menu_shows(item)) {
                continue;
            }
            CHECK(steer_to(item));
            sound_count = 0;
            press(INPUT_CROSS);
            CHECK_INT(sound_count, 1);
            CHECK_INT(sounds[0], item == TITLE_ITEM_CONTINUE || (item == TITLE_ITEM_NEW_GAME && !with_save) ? PICK_SOUND : CURSOR_SOUND);
            left_menu = 0;
            for (step = 0; step < LEAVE_STEPS; step++) {
                press(0);
                left_menu = left_menu || title_menu_phase() == TITLE_PHASE_HOLDING;
            }
            if (item != TITLE_ITEM_CONTINUE && item != TITLE_ITEM_NEW_GAME && item != TITLE_ITEM_CHAPTERS) {
                CHECK(!left_menu);
            }
        }
    }
}

static void test_the_menu_is_not_ready_without_its_art(void)
{
    fake_files_reset();
    texture_cache_init("set/textures", 1u << 20);
    CHECK_INT(pause_widgets_load("set"), 0);
    CHECK(!title_menu_is_ready());
}

static int notebook_art_lines;

static void note_notebook_art_line(const char *line)
{
    if (strstr(line, "hud_button_art") != NULL) {
        notebook_art_lines = notebook_art_lines + 1;
    }
}

static int the_title_asks_for_the_notebook_art(int sharp_art)
{
    start_with_art(1);
    fake_files_reset();
    fake_files_add("set/pause/widgets.txt", (const unsigned char *)widget_text, (unsigned int)strlen(widget_text));
    fake_files_add_rgba_texture("set/textures/pause_widgets.gtex", 512, 512);
    texture_cache_init("set/textures", 8u << 20);
    texture_cache_use_sharp_art(sharp_art);
    notebook_art_lines = 0;
    run_log_watch(note_notebook_art_line);
    title_menu_open();
    wait_steps(SETTLE_STEPS);
    fake_reader_release_reads(64);
    wait_steps(4);
    title_menu_draw();
    run_log_watch(NULL);
    texture_cache_use_sharp_art(0);
    return notebook_art_lines > 0;
}

static void test_the_ds_title_never_asks_for_the_remastered_notebook_art(void)
{
    CHECK_INT(the_title_asks_for_the_notebook_art(0), 1);
    CHECK_INT(the_title_asks_for_the_notebook_art(1), 0);
}

static void start_with_ds_art(int with_save)
{
    start_with_art(with_save);
    fake_files_add_rgba_texture("set/textures/ds_plate_9.gtex", 1024, 384);
    fake_files_add_rgba_texture("set/textures/ds_plate_9-soul.gtex", 1024, 384);
    fake_files_add_rgba_texture("set/textures/ds_sprite_251.gtex", 72, 96);
    texture_cache_init("set/textures", 32u << 20);
    texture_cache_use_sharp_art(1);
}

static void start_with_hd_art(int with_save)
{
    start_with_art(with_save);
    fake_files_add_rgba_texture("set/textures/st01-01.gtex", 1440, 1080);
    fake_files_add_rgba_texture("set/textures/st01-01-soul.gtex", 1440, 1080);
    fake_files_add_rgba_texture("set/textures/st01_cicel_003_00.gtex", 200, 208);
    texture_cache_init("set/textures", 32u << 20);
}

static int draws_of(const char *name)
{
    const struct cached_texture *texture;
    const struct fake_draw *draw;
    int count;
    int index;

    texture = texture_cache_use_or_start_loading(name);
    count = 0;
    for (index = 0; texture != NULL && index < fake_renderer_draw_count(); index++) {
        draw = fake_renderer_draw(index);
        count = count + (!draw->is_filled_rect && draw->texture == texture->texture && draw->color.alpha > 0.0f);
    }
    return count;
}

static const struct fake_draw *draw_of(const char *name)
{
    const struct cached_texture *texture;
    int index;

    texture = texture_cache_use_or_start_loading(name);
    for (index = 0; texture != NULL && index < fake_renderer_draw_count(); index++) {
        if (!fake_renderer_draw(index)->is_filled_rect && fake_renderer_draw(index)->texture == texture->texture) {
            return fake_renderer_draw(index);
        }
    }
    return NULL;
}

static void check_the_ghost_body_glows(const char *body)
{
    const struct cached_texture *texture;
    const struct fake_draw *draw;
    int glows;
    int bodies;
    int index;

    texture = texture_cache_use_or_start_loading(body);
    glows = 0;
    bodies = 0;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        draw = fake_renderer_draw(index);
        if (!draw->is_filled_rect && draw->texture == texture->texture && draw->is_flat) {
            CHECK(draw->color.blue >= draw->color.green && draw->color.green > 2.0f * draw->color.red);
            glows = glows + (draw->color.alpha < 0.5f);
            bodies = bodies + (draw->color.alpha == 1.0f);
        }
    }
    CHECK_INT(bodies, 1);
    CHECK(glows >= 8);
}

static void test_a_pick_shows_the_room_as_red_lines_and_turns_the_logo_red(void)
{
    const struct fake_draw *lines;
    const struct fake_draw *logo;
    int is_ds;

    for (is_ds = 0; is_ds < 2; is_ds++) {
        if (is_ds) {
            start_with_ds_art(1);
        } else {
            start_with_hd_art(1);
        }
        fake_files_add_rgba_texture("set/textures/title_room_lines.gtex", is_ds ? 256 : 724, is_ds ? 146 : 412);
        fake_files_add_rgba_texture("set/textures/title_logo.gtex", 256, 76);
        open_until_shown();
        (void)cover();
        CHECK_INT(draws_of(TITLE_ROOM_LINES_NAME), 0);
        logo = draw_of(TITLE_LOGO_NAME);
        CHECK(logo != NULL && logo->color.red == 1.0f && logo->color.green == 1.0f && logo->color.blue == 1.0f);
        press(INPUT_CROSS);
        (void)cover();
        lines = draw_of(TITLE_ROOM_LINES_NAME);
        logo = draw_of(TITLE_LOGO_NAME);
        CHECK(lines != NULL && logo != NULL);
        CHECK_INT(draws_of(is_ds ? TITLE_DS_GHOST_JUNKYARD_NAME : TITLE_HD_GHOST_JUNKYARD_NAME), 0);
        if (lines != NULL && logo != NULL) {
            CHECK(lines->texture_area.x >= 0.0f && lines->texture_area.x + lines->texture_area.width <= 1.0f);
            CHECK(lines->texture_area.y >= 0.0f && lines->texture_area.y + lines->texture_area.height <= 1.0f);
            CHECK(logo->color.red == 1.0f && logo->color.green == 0.0f && logo->color.blue == 0.0f);
        }
        check_the_ghost_body_glows(is_ds ? TITLE_DS_GHOST_BODY_NAME : TITLE_HD_GHOST_BODY_NAME);
        texture_cache_use_sharp_art(0);
    }
}

//* chapter 1 puts the body's animation, whose corner is at -240, -128, on this spot of the room
#define DS_BODY_ROOM_X 631.0f
#define DS_BODY_ROOM_Y 384.0f

static void test_the_ds_title_lays_the_body_where_the_room_has_it(void)
{
    const struct fake_draw *plate;
    const struct fake_draw *body;
    float scale;

    start_with_ds_art(1);
    open_until_shown();
    (void)cover();
    plate = draw_of(TITLE_DS_JUNKYARD_NAME);
    body = draw_of(TITLE_DS_BODY_NAME);
    CHECK(plate != NULL && body != NULL);
    if (plate != NULL && body != NULL) {
        scale = plate->screen_area.width / (plate->texture_area.width * 1024.0f);
        CHECK(fabsf(scale - 3.75f) < 0.001f);
        CHECK(fabsf(plate->screen_area.height / (plate->texture_area.height * 384.0f) - scale) < 0.001f);
        CHECK(fabsf(body->screen_area.width - 72.0f * scale) < 0.01f);
        CHECK(fabsf(body->screen_area.height - 96.0f * scale) < 0.01f);
        CHECK(fabsf(plate->texture_area.x * 1024.0f + body->screen_area.x / scale - (DS_BODY_ROOM_X - 240.0f)) < 0.01f);
        CHECK(fabsf(plate->texture_area.y * 384.0f + body->screen_area.y / scale - (DS_BODY_ROOM_Y - 128.0f)) < 0.01f);
    }
    texture_cache_use_sharp_art(0);
}

static void test_the_ds_title_shows_the_body_in_its_room_and_a_pick_turns_both_to_ghosts(void)
{
    start_with_ds_art(1);
    open_until_shown();
    (void)cover();
    CHECK_INT(draws_of(TITLE_DS_JUNKYARD_NAME), 1);
    CHECK_INT(draws_of(TITLE_DS_BODY_NAME), 1);
    CHECK_INT(draws_of(TITLE_DS_GHOST_JUNKYARD_NAME), 0);
    CHECK_INT(draws_of("pause_backdrop"), 0);
    press(INPUT_CROSS);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_HOLDING);
    (void)cover();
    CHECK_INT(draws_of(TITLE_DS_JUNKYARD_NAME), 0);
    CHECK_INT(draws_of(TITLE_DS_BODY_NAME), 0);
    CHECK_INT(draws_of(TITLE_DS_GHOST_JUNKYARD_NAME), 1);
    check_the_ghost_body_glows(TITLE_DS_GHOST_BODY_NAME);
    wait_steps(HOLD_STEPS + FADE_STEPS / 2);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_HIDING);
    (void)cover();
    CHECK_INT(draws_of(TITLE_DS_GHOST_JUNKYARD_NAME), 1);
    texture_cache_use_sharp_art(0);
}

static void test_a_set_without_the_junkyard_keeps_the_gear_picture(void)
{
    start_with_art(1);
    open_until_shown();
    (void)cover();
    CHECK_INT(draws_of("pause_backdrop"), 1);
    start_with_art(1);
    texture_cache_use_sharp_art(1);
    open_until_shown();
    (void)cover();
    CHECK_INT(draws_of("pause_backdrop"), 1);
    texture_cache_use_sharp_art(0);
}

static void test_the_remastered_title_shows_the_body_in_the_junkyard_and_a_pick_turns_both_to_ghosts(void)
{
    start_with_hd_art(1);
    open_until_shown();
    (void)cover();
    CHECK_INT(draws_of(TITLE_HD_JUNKYARD_NAME), 1);
    CHECK_INT(draws_of(TITLE_HD_BODY_NAME), 1);
    CHECK_INT(draws_of(TITLE_HD_GHOST_JUNKYARD_NAME), 0);
    CHECK_INT(draws_of("pause_backdrop"), 0);
    press(INPUT_CROSS);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_HOLDING);
    (void)cover();
    CHECK_INT(draws_of(TITLE_HD_JUNKYARD_NAME), 0);
    CHECK_INT(draws_of(TITLE_HD_BODY_NAME), 0);
    CHECK_INT(draws_of(TITLE_HD_GHOST_JUNKYARD_NAME), 1);
    check_the_ghost_body_glows(TITLE_HD_GHOST_BODY_NAME);
}

static void test_the_title_opens_before_its_ghost_pictures_and_a_pick_without_them_keeps_the_room(void)
{
    int is_ds;

    for (is_ds = 0; is_ds < 2; is_ds++) {
        start_with_art(1);
        texture_cache_init("set/textures", 32u << 20);
        if (is_ds) {
            fake_files_add_rgba_texture("set/textures/ds_plate_9.gtex", 1024, 384);
            fake_files_add_rgba_texture("set/textures/ds_sprite_251.gtex", 72, 96);
            texture_cache_use_sharp_art(1);
        } else {
            fake_files_add_rgba_texture("set/textures/st01-01.gtex", 1440, 1080);
            fake_files_add_rgba_texture("set/textures/st01_cicel_003_00.gtex", 200, 208);
        }
        fake_reader_never_finish(is_ds ? TITLE_DS_GHOST_JUNKYARD_NAME : TITLE_HD_GHOST_JUNKYARD_NAME);
        open_until_shown();
        press(INPUT_CROSS);
        CHECK_INT(title_menu_phase(), TITLE_PHASE_HOLDING);
        (void)cover();
        CHECK_INT(draws_of(is_ds ? TITLE_DS_JUNKYARD_NAME : TITLE_HD_JUNKYARD_NAME), 1);
        CHECK_INT(draws_of("pause_backdrop"), 0);
        texture_cache_use_sharp_art(0);
    }
}

static void test_the_credits_button_fades_to_the_staff_roll_and_back_with_no_glimpse_of_a_page(void)
{
    int step;

    start_with_art(1);
    open_until_shown();
    press(INPUT_DOWN);
    press(INPUT_DOWN);
    CHECK_INT(title_menu_cursor(), TITLE_ITEM_CREDITS);
    press(INPUT_CROSS);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_PANNING_OUT);
    CHECK(!pause_options_credits_are_playing());
    wait_steps(9);
    CHECK(title_menu_cover_alpha() > 0.4f && title_menu_cover_alpha() < 0.6f);
    wait_steps(SETTLE_STEPS);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_SUBMENU);
    CHECK(pause_options_credits_are_playing());
    CHECK(title_menu_cover_alpha() == 1.0f);
    touch(1, 5.0f, 5.0f);
    touch(0, 5.0f, 5.0f);
    CHECK(pause_options_credits_are_playing());
    press(INPUT_CIRCLE);
    CHECK(!pause_options_credits_are_playing());
    for (step = 0; step < SETTLE_STEPS && title_menu_phase() == TITLE_PHASE_SUBMENU; step++) {
        CHECK(title_menu_cover_alpha() == 1.0f);
        press(0);
    }
    CHECK_INT(title_menu_phase(), TITLE_PHASE_PANNING_BACK);
    CHECK(title_menu_cover_alpha() > 0.9f);
    wait_steps(SETTLE_STEPS);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_SHOWING);
    CHECK_INT(title_menu_cursor(), TITLE_ITEM_CREDITS);
    CHECK(title_menu_cover_alpha() == 0.0f);
}

static void test_a_set_with_no_staff_pages_offers_no_credits(void)
{
    start_with_art(1);
    fake_files_reset();
    CHECK_INT(pause_options_read_credits("set/scripts"), 0);
    title_menu_open();
    CHECK(!title_menu_shows(TITLE_ITEM_CREDITS));
}

static int widget_draws_over_the_body(void)
{
    static const struct renderer_rect body = { 326.0f, 207.0f, 269.0f, 275.0f };
    const struct cached_texture *sheet;
    const struct fake_draw *draw;
    const struct renderer_rect *area;
    int count;
    int index;

    sheet = texture_cache_use_or_start_loading("pause_widgets");
    count = 0;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        draw = fake_renderer_draw(index);
        area = &draw->screen_area;
        if (!draw->is_filled_rect && draw->texture == sheet->texture && area->x < body.x + body.width && area->x + area->width > body.x && area->y < body.y + body.height && area->y + area->height > body.y) {
            count = count + 1;
        }
    }
    return count;
}

static void test_the_buttons_of_both_sets_frame_the_body_and_never_cover_it(void)
{
    int with_save;

    for (with_save = 0; with_save < 2; with_save++) {
        start_with_ds_art(with_save);
        open_until_shown();
        (void)cover();
        CHECK(draws_of("pause_widgets") > 0);
        CHECK_INT(widget_draws_over_the_body(), 0);
    }
    texture_cache_use_sharp_art(0);
    for (with_save = 0; with_save < 2; with_save++) {
        start_with_hd_art(with_save);
        open_until_shown();
        (void)cover();
        CHECK_INT(draws_of(TITLE_HD_BODY_NAME), 1);
        CHECK_INT(widget_draws_over_the_body(), 0);
    }
}

static void test_the_buttons_leave_the_middle_clear_and_every_one_can_be_reached(void)
{
    int with_save;
    int item;

    for (with_save = 0; with_save < 2; with_save++) {
        for (item = 0; item < TITLE_MENU_ITEM_COUNT; item++) {
            start_with_ds_art(with_save);
            open_until_shown();
            touch(1, 480.0f, 262.0f);
            touch(0, 480.0f, 262.0f);
            touch(1, 480.0f, 350.0f);
            touch(0, 480.0f, 350.0f);
            CHECK_INT(title_menu_phase(), TITLE_PHASE_SHOWING);
            CHECK(!title_menu_dialog_is_open());
            if (title_menu_shows(item)) {
                CHECK(steer_to(item));
            }
        }
    }
    texture_cache_use_sharp_art(0);
}

static void open_logo_until_held(void)
{
    fake_files_add_rgba_texture("set/textures/capcom_logo.gtex", 560, 124);
    title_menu_open_after_the_logo();
    CHECK_INT(title_menu_phase(), TITLE_PHASE_WAITING_FOR_LOGO);
    while (title_menu_phase() == TITLE_PHASE_WAITING_FOR_LOGO) {
        press(0);
    }
    CHECK_INT(title_menu_phase(), TITLE_PHASE_LOGO);
}

static float logo_alpha(void)
{
    const struct fake_draw *draw;

    draw = cover();
    CHECK(title_menu_cover_alpha() >= 1.0f);
    return draw->is_filled_rect ? 0.0f : draw->color.alpha;
}

static void test_the_boot_logo_fades_in_holds_and_fades_out_before_the_title(void)
{
    start_with_art(1);
    open_logo_until_held();
    CHECK(logo_alpha() == 0.0f);
    wait_steps(LOGO_FADE_STEPS / 3);
    CHECK(logo_alpha() > 0.3f && logo_alpha() < 0.4f);
    wait_steps(LOGO_FADE_STEPS - LOGO_FADE_STEPS / 3);
    CHECK(logo_alpha() == 1.0f);
    CHECK_INT(draws_of(TITLE_BOOT_LOGO_NAME), 1);
    wait_steps(LOGO_HOLD_STEPS);
    CHECK(logo_alpha() == 1.0f);
    wait_steps(LOGO_FADE_STEPS - 1);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_LOGO);
    CHECK(logo_alpha() < 0.1f);
    wait_steps(1);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_WAITING_FOR_ART);
    wait_steps(SETTLE_STEPS);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_SHOWING);
}

static void test_the_titles_own_art_loads_behind_the_logo(void)
{
    static const char *const names[] = { "pause_backdrop", "title_logo", "hud_button_art", "pause_widgets" };
    unsigned int index;

    start_with_art(1);
    open_logo_until_held();
    wait_steps(LOGO_FADE_STEPS + LOGO_HOLD_STEPS / 2);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_LOGO);
    for (index = 0; index < sizeof(names) / sizeof(names[0]); index++) {
        CHECK_INT(texture_cache_use_or_start_loading(names[index])->state, CACHED_TEXTURE_READY);
    }
}

static void test_a_press_or_a_tap_ends_the_logo_and_picks_nothing(void)
{
    float before;

    start_with_art(1);
    open_logo_until_held();
    wait_steps(LOGO_FADE_STEPS + 5);
    press(INPUT_CROSS);
    wait_steps(LOGO_FADE_STEPS - 1);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_LOGO);
    wait_steps(1);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_WAITING_FOR_ART);
    wait_steps(SETTLE_STEPS);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_SHOWING);
    CHECK_INT(sound_count, 0);
    open_logo_until_held();
    wait_steps(LOGO_FADE_STEPS / 3);
    before = logo_alpha();
    press(INPUT_START);
    CHECK(logo_alpha() < before + 0.1f && logo_alpha() > before - 0.1f);
    wait_steps(LOGO_FADE_STEPS / 3 + 1);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_WAITING_FOR_ART);
    open_logo_until_held();
    wait_steps(LOGO_FADE_STEPS);
    touch(0, 0.0f, 0.0f);
    touch(1, 790.0f, 262.0f);
    wait_steps(LOGO_FADE_STEPS);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_WAITING_FOR_ART);
    touch(1, 790.0f, 262.0f);
    wait_steps(SETTLE_STEPS);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_SHOWING);
}

static void test_a_set_without_the_logo_opens_the_title_at_once(void)
{
    start_with_art(1);
    title_menu_open_after_the_logo();
    wait_steps(SETTLE_STEPS);
    CHECK_INT(title_menu_phase(), TITLE_PHASE_SHOWING);
}

int main(void)
{
    test_a_pick_shows_the_room_as_red_lines_and_turns_the_logo_red();
    test_the_ds_title_lays_the_body_where_the_room_has_it();
    test_the_ds_title_shows_the_body_in_its_room_and_a_pick_turns_both_to_ghosts();
    test_a_set_without_the_junkyard_keeps_the_gear_picture();
    test_the_buttons_of_both_sets_frame_the_body_and_never_cover_it();
    test_the_remastered_title_shows_the_body_in_the_junkyard_and_a_pick_turns_both_to_ghosts();
    test_the_title_opens_before_its_ghost_pictures_and_a_pick_without_them_keeps_the_room();
    test_the_credits_button_fades_to_the_staff_roll_and_back_with_no_glimpse_of_a_page();
    test_a_set_with_no_staff_pages_offers_no_credits();
    test_the_buttons_leave_the_middle_clear_and_every_one_can_be_reached();
    test_the_boot_logo_fades_in_holds_and_fades_out_before_the_title();
    test_the_titles_own_art_loads_behind_the_logo();
    test_a_press_or_a_tap_ends_the_logo_and_picks_nothing();
    test_a_set_without_the_logo_opens_the_title_at_once();
    test_the_ds_title_never_asks_for_the_remastered_notebook_art();
    test_without_a_save_only_new_game_options_language_and_credits_show();
    test_with_a_save_the_cursor_starts_on_continue_and_picks_it();
    test_the_cursor_moves_to_the_nearest_entry_each_way();
    test_erasing_asks_first_and_yes_leaves_only_a_new_game();
    test_a_new_game_over_a_save_asks_first();
    test_chapter_select_pans_to_the_grid_and_plays_a_reached_chapter();
    test_language_opens_the_options_language_list_and_closing_it_returns();
    test_options_opens_the_pause_options_screen();
    test_tapping_an_entry_selects_it_and_lifting_on_it_picks_it();
    test_a_cleared_game_shows_the_notebook_only_once_the_people_screen_is_loaded();
    test_the_screen_fades_in_from_black_and_a_pick_flashes_white_holds_then_fades_to_black();
    test_moving_the_cursor_and_opening_the_chapters_both_play_the_cursor_sound();
    test_a_picked_button_looks_pressed_through_the_hold_and_the_fade();
    test_the_trash_looks_pressed_while_its_ask_is_open_and_not_after_no();
    test_the_start_sound_plays_only_when_a_press_leaves_for_the_game();
    test_the_menu_is_not_ready_without_its_art();
    return test_finish("unit/title_menu");
}
