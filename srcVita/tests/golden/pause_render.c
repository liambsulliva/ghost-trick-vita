#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "asset_language.h"
#include "fakes/fake_platform.h"
#include "fakes/fake_reader.h"
#include "fakes/fake_renderer.h"
#include "game_settings.h"
#include "input.h"
#include "crc32.h"
#include "pause_clock.h"
#include "pause_menu.h"
#include "pause_options.h"
#include "pause_widgets.h"
#include "pause_people.h"
#include "script_machine.h"
#include "run_log.h"
#include "texture_cache.h"
#include "texture_file.h"
#include "pause_chapters.h"
#include "title_menu.h"
#include "loading_screen.h"

#define SET "set"
#define PATH_MOST 512
#define LOGO_STEPS 60
#define SETTLE_STEPS 80
#define PAN_STEPS 40
#define LOAD_ROUNDS 4
#define TEXTURE_BUCKETS_ON_DISK 64u
#define DS_SET_VARIABLE "PAUSE_RENDER_DS_SET"

static const char *const tables[] = { "pause/cat.txt", "pause/cat_track.txt", "pause/labels.txt", "pause/widgets.txt", "pause/people.txt", "pause/clock.txt", "scripts/effects.txt" };
static const char *const fixed_textures[] = { "pause_backdrop", "pause_spotlight", "pause_labels", "pause_widgets", "hud_sheet", "pause_people_thumbs", "pause_people_spot", "pause_clock", "title_logo", "hud_button_art" };
static const char *const title_textures[] = { TITLE_ROOM_LINES_NAME, TITLE_HD_JUNKYARD_NAME, TITLE_HD_GHOST_JUNKYARD_NAME, TITLE_HD_BODY_NAME, TITLE_HD_GHOST_BODY_NAME, TITLE_DS_JUNKYARD_NAME, TITLE_DS_GHOST_JUNKYARD_NAME, TITLE_DS_BODY_NAME, TITLE_DS_GHOST_BODY_NAME, "capcom_logo" };
static int drawing_the_title;
static int drawing_the_loading_screen;
static int title_has_save;
static int title_is_cleared;
static int title_shows_the_logo;
static char texture_names[1024][ASSET_NAME_MAX];
static unsigned char notes[SCRIPT_NOTE_LIST_COUNT][SCRIPT_NOTE_ID_COUNT];
static int texture_name_count;
static const char *language_code;

static void add_file_as(const char *disk_path, const char *fake_path, int is_required)
{
    unsigned char *bytes;
    FILE *source;
    long length;

    source = fopen(disk_path, "rb");
    if (source == NULL) {
        if (!is_required) {
            return;
        }
        fprintf(stderr, "missing %s\n", disk_path);
        exit(1);
    }
    fseek(source, 0, SEEK_END);
    length = ftell(source);
    fseek(source, 0, SEEK_SET);
    bytes = malloc((size_t)length);
    if (bytes == NULL || fread(bytes, 1, (size_t)length, source) != (size_t)length) {
        exit(1);
    }
    fclose(source);
    if (texture_file_is_packed(bytes, (unsigned int)length)) {
        unsigned int unpacked_size = texture_file_unpacked_size(bytes);
        unsigned char *unpacked = malloc(unpacked_size);

        if (unpacked == NULL || !texture_file_unpack(bytes, (unsigned int)length, unpacked, unpacked_size)) {
            fprintf(stderr, "cannot unpack %s\n", disk_path);
            exit(1);
        }
        fake_files_add(fake_path, unpacked, unpacked_size);
        free(unpacked);
    } else {
        fake_files_add(fake_path, bytes, (unsigned int)length);
    }
    free(bytes);
}

static void add_disk_file_stored_at(const char *assets_folder, const char *stored_path, const char *relative_path, int is_required)
{
    char disk_path[PATH_MOST];
    char fake_path[PATH_MOST];

    snprintf(disk_path, sizeof(disk_path), "%s/%s", assets_folder, stored_path);
    snprintf(fake_path, sizeof(fake_path), "%s/%s", SET, relative_path);
    add_file_as(disk_path, fake_path, is_required && getenv(DS_SET_VARIABLE) == NULL);
    if (language_code != NULL) {
        snprintf(disk_path, sizeof(disk_path), "%s/%s/%s/%s", assets_folder, ASSET_LANGUAGE_FOLDER, language_code, stored_path);
        snprintf(fake_path, sizeof(fake_path), "%s/%s/%s/%s", SET, ASSET_LANGUAGE_FOLDER, language_code, relative_path);
        add_file_as(disk_path, fake_path, 0);
    }
}

static void add_disk_file(const char *assets_folder, const char *relative_path)
{
    add_disk_file_stored_at(assets_folder, relative_path, relative_path, 1);
}

static int language_of(const char *code)
{
    int language;

    for (language = 0; language < ASSET_LANGUAGE_COUNT; language++) {
        if (strcmp(asset_language_code(language), code) == 0) {
            return language;
        }
    }
    fprintf(stderr, "no language %s\n", code);
    exit(2);
}

static void add_texture_that_may_be_missing(const char *assets_folder, const char *name, int is_required)
{
    char relative_path[PATH_MOST];

    char stored_path[PATH_MOST];

    snprintf(relative_path, sizeof(relative_path), "textures/%s.gtex", name);
    snprintf(stored_path, sizeof(stored_path), "textures/%02x/%s.gtex", crc32_add(0u, (const unsigned char *)name, (unsigned int)strlen(name)) % TEXTURE_BUCKETS_ON_DISK, name);
    add_disk_file_stored_at(assets_folder, stored_path, relative_path, is_required);
    snprintf(texture_names[texture_name_count], ASSET_NAME_MAX, "%s", name);
    texture_name_count = texture_name_count + 1;
}

static void add_texture(const char *assets_folder, const char *name)
{
    add_texture_that_may_be_missing(assets_folder, name, 1);
}

static void press(unsigned int buttons)
{
    struct input_state input;

    memset(&input, 0, sizeof(input));
    input.pressed = buttons;
    texture_cache_upload_finished_reads(16);
    texture_cache_begin_frame();
    if (drawing_the_loading_screen) {
        struct loading_counts counts;

        counts.stage = LOADING_TEXTURES;
        counts.done = 1;
        counts.total = 2;
        loading_screen_update(&counts, PAUSE_TICK_US);
    } else if (drawing_the_title) {
        title_menu_update(&input, PAUSE_TICK_US);
    } else {
        pause_menu_update(&input, PAUSE_TICK_US);
    }
}

static void draw_menu(void)
{
    if (drawing_the_loading_screen) {
        loading_screen_draw();
    } else if (drawing_the_title) {
        title_menu_draw();
    } else {
        pause_menu_draw();
    }
}

static int title_save_exists(void)
{
    return title_has_save;
}

static int title_game_is_cleared(void)
{
    return title_is_cleared;
}

static int title_erases(void)
{
    title_has_save = 0;
    return 1;
}

static int every_chapter_is_reached(int chapter)
{
    return chapter > 0;
}

static const char *read_title_mode(const char *buttons)
{
    static const char *const modes[] = { "title:", "title_save:", "title_clear:", "title_logo:" };
    unsigned int index;

    if (strncmp(buttons, "loading:", 8) == 0) {
        drawing_the_loading_screen = 1;
        return buttons + 8;
    }
    for (index = 0; index < sizeof(modes) / sizeof(modes[0]); index++) {
        if (strncmp(buttons, modes[index], strlen(modes[index])) == 0) {
            drawing_the_title = 1;
            title_has_save = index == 1 || index == 2;
            title_is_cleared = index == 2;
            title_shows_the_logo = index == 3;
            return buttons + strlen(modes[index]);
        }
    }
    return buttons;
}

static void wait_steps(int count)
{
    int step;

    for (step = 0; step < count; step++) {
        press(0);
    }
}

static void press_each(const char *buttons)
{
    const char *letter;

    for (letter = buttons; *letter != '\0'; letter++) {
        switch (*letter) {
        case 'u':
            press(INPUT_UP);
            break;
        case 'd':
            press(INPUT_DOWN);
            break;
        case 'l':
            press(INPUT_LEFT);
            break;
        case 'r':
            press(INPUT_RIGHT);
            break;
        case 'x':
            press(INPUT_CROSS);
            break;
        case 'o':
            press(INPUT_CIRCLE);
            break;
        case 'L':
            press(INPUT_L);
            break;
        case 'R':
            press(INPUT_R);
            break;
        case '.':
            wait_steps(PAN_STEPS);
            break;
        default:
            break;
        }
    }
    wait_steps(PAN_STEPS);
}

static void add_people_textures(const char *assets_folder)
{
    char path[PATH_MOST];
    char line[256];
    char name[ASSET_NAME_MAX];
    FILE *table;
    int list;
    int id;
    int level;
    int has_art;

    has_art = 0;
    snprintf(path, sizeof(path), "%s/pause/people.txt", assets_folder);
    table = fopen(path, "r");
    if (table == NULL) {
        return;
    }
    while (fgets(line, sizeof(line), table) != NULL) {
        if (sscanf(line, "face %d %95s", &id, name) == 2 || sscanf(line, "place %d %95s", &id, name) == 2 || sscanf(line, "note %d %d %d %95s", &list, &id, &level, name) == 4) {
            add_texture(assets_folder, name);
        } else if (sscanf(line, "art %95s", name) == 1) {
            add_texture(assets_folder, name);
            has_art = 1;
        }
    }
    fclose(table);
    if (has_art) {
        add_texture(assets_folder, "pause_art_thumbs");
    }
}

static void note_clock(const char *spec)
{
    char script[ASSET_NAME_MAX];
    char plate[ASSET_NAME_MAX];
    int chapter;

    if (sscanf(spec, "%d:%63[^:]:%63s", &chapter, script, plate) == 3) {
        pause_clock_note_scene(chapter, script);
        pause_clock_note_plate(plate);
        pause_chapters_set_current(chapter);
    }
}

static void read_notes(const char *spec)
{
    int list;
    int id;
    int level;
    int used;

    while (sscanf(spec, "%d:%d:%d%n", &list, &id, &level, &used) == 3) {
        if (list >= 0 && list < SCRIPT_NOTE_LIST_COUNT && id > 0 && id < SCRIPT_NOTE_ID_COUNT) {
            notes[list][id] = (unsigned char)(level + 1);
        }
        spec += used;
        if (*spec != ',') {
            break;
        }
        spec++;
    }
}

static const char *name_of(renderer_texture texture)
{
    int index;
    const struct cached_texture *entry;

    for (index = 0; index < texture_name_count; index++) {
        entry = texture_cache_use_or_start_loading(texture_names[index]);
        if (entry != NULL && entry->texture == texture) {
            return texture_names[index];
        }
    }
    return "unknown";
}

static void print_draws(void)
{
    int index;
    int round;
    const struct fake_draw *draw;

    for (round = 0; round < LOAD_ROUNDS; round++) {
        fake_renderer_clear_draws();
        draw_menu();
        texture_cache_upload_finished_reads(64);
        texture_cache_begin_frame();
    }
    fake_renderer_clear_draws();
    draw_menu();
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        draw = fake_renderer_draw(index);
        if (draw->is_contrast) {
            printf("contrast %g %g %g %g\n", draw->screen_area.x, draw->screen_area.y, draw->screen_area.width, draw->screen_area.height);
        } else if (draw->is_filled_rect) {
            printf("rect %g %g %g %g %g %g %g %g\n", draw->screen_area.x, draw->screen_area.y, draw->screen_area.width, draw->screen_area.height, draw->color.red, draw->color.green, draw->color.blue, draw->color.alpha);
        } else {
            printf("%s %s %g %g %g %g %.6f %.6f %.6f %.6f %g %g %g %g\n", draw->is_flat ? "flat" : "sprite", name_of(draw->texture), draw->screen_area.x, draw->screen_area.y, draw->screen_area.width, draw->screen_area.height, draw->texture_area.x, draw->texture_area.y, draw->texture_area.width, draw->texture_area.height, draw->color.alpha, draw->color.red, draw->color.green, draw->color.blue);
        }
    }
}

int main(int argc, char **argv)
{
    char name[ASSET_NAME_MAX];
    const char *buttons;
    unsigned int index;
    int page;

    if (argc < 3) {
        fprintf(stderr, "usage: pause_render <assets folder> <[title: | title_save: | title_clear: | title_logo: | loading:]buttons: u d l r x o L R, . waits> [notes list:id:level,...] [clock chapter:script:plate] [language code]\n");
        return 2;
    }
    fake_files_reset();
    language_code = argc > 5 && argv[5][0] != '\0' ? argv[5] : NULL;
    if (language_code != NULL) {
        char disk_path[PATH_MOST];
        char fake_path[PATH_MOST];

        snprintf(disk_path, sizeof(disk_path), "%s/%s/%s/%s", argv[1], ASSET_LANGUAGE_FOLDER, language_code, ASSET_LANGUAGE_NAMES_FILE);
        snprintf(fake_path, sizeof(fake_path), "%s/%s/%s/%s", SET, ASSET_LANGUAGE_FOLDER, language_code, ASSET_LANGUAGE_NAMES_FILE);
        add_file_as(disk_path, fake_path, 1);
    }
    asset_language_init(SET);
    run_log_open("render.log");
    fake_renderer_reset();
    fake_reader_reset();
    for (index = 0; index < sizeof(tables) / sizeof(tables[0]); index++) {
        add_disk_file(argv[1], tables[index]);
    }
    for (index = 0; index < sizeof(fixed_textures) / sizeof(fixed_textures[0]); index++) {
        add_texture(argv[1], fixed_textures[index]);
    }
    for (index = 0; index < sizeof(title_textures) / sizeof(title_textures[0]); index++) {
        add_texture_that_may_be_missing(argv[1], title_textures[index], 0);
    }
    texture_cache_init(SET "/textures", 256u << 20);
    texture_cache_use_sharp_art(getenv(DS_SET_VARIABLE) != NULL);
    texture_cache_use_language(language_code != NULL ? language_of(language_code) : ASSET_LANGUAGE_ENGLISH);
    game_settings_defaults(game_settings_now());
    game_settings_now()->language = asset_language_now();
    if (!pause_menu_load(SET)) {
        fprintf(stderr, "pause art not ready\n");
        return 1;
    }
    for (page = 0; page < pause_cat_page_count(); page++) {
        snprintf(name, sizeof(name), "pause_cat_%02d", page);
        add_texture(argv[1], name);
    }
    add_people_textures(argv[1]);
    if (pause_preview_plate() != NULL) {
        add_texture(argv[1], pause_preview_plate());
    }
    if (argc > 3) {
        read_notes(argv[3]);
    }
    if (argc > 4) {
        note_clock(argv[4]);
    }
    pause_people_use_notes(&notes[0][0]);
    (void)pause_options_read_credits(SET "/scripts");
    buttons = read_title_mode(argv[2]);
    if (drawing_the_loading_screen) {
        loading_screen_begin();
    } else if (drawing_the_title) {
        title_menu_use(title_save_exists, title_game_is_cleared, title_erases);
        pause_chapters_use(every_chapter_is_reached);
        if (title_shows_the_logo) {
            title_menu_open_after_the_logo();
        } else {
            title_menu_open();
        }
    } else {
        pause_chapters_use(every_chapter_is_reached);
        pause_menu_open();
    }
    wait_steps(title_shows_the_logo ? LOGO_STEPS : SETTLE_STEPS);
    press_each(buttons);
    for (index = 0; index < (unsigned int)texture_name_count; index++) {
        const struct cached_texture *entry = texture_cache_use_or_start_loading(texture_names[index]);
        fprintf(stderr, "texture %s state=%d width=%u\n", texture_names[index], entry ? (int)entry->state : -1, entry ? entry->width : 0u);
    }
    print_draws();
    run_log_flush();
    {
        unsigned int log_size;
        const unsigned char *log_bytes = fake_files_contents("render.log", &log_size);
        if (log_bytes != NULL) {
            fwrite(log_bytes, 1, log_size, stderr);
        }
    }
    return 0;
}
