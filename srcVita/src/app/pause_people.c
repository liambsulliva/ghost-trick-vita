#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "asset_language.h"
#include "asset_name.h"
#include "file.h"
#include "file_path.h"
#include "input.h"
#include "memory.h"
#include "pause_people.h"
#include "pause_widgets.h"
#include "record_reveal.h"
#include "renderer.h"
#include "run_log.h"
#include "script_machine.h"
#include "text_lines.h"
#include "texture_cache.h"

#define TABLE_PATH "pause/people.txt"
#define THUMB_SHEET PAUSE_PEOPLE_THUMB_SHEET
#define ART_THUMB_SHEET "pause_art_thumbs"
#define PAUSE_PEOPLE_READ_AHEAD_REACH 2
#define ART_MOST 192
#define ART_EVERY_CHAPTER 99
#define TAB_MOST 3
#define TAB_GAP 12.0f
#define SHOULDER_FROM_TABS 38.0f
#define ART_VIEW_TOP 182.0f
#define ART_VIEW_HEIGHT 300.0f
#define FULL_ART_TOP 2.0f
#define SPOT_NAME "pause_people_spot"
#define LINE_MAX 512
#define ID_MOST SCRIPT_NOTE_ID_COUNT
#define NOTES_MOST 512
#define THUMBS_MOST 96
#define FIRST_MOST 8
#define REVEAL_FACES_MOST 8
#define DEFAULT_LEVEL 10
#define PHONE_CARD_LEVEL 20
#define PEOPLE_LIST 1
#define PLACES_LIST 2
#define TAB_TOP 12.0f
#define TAB_WIDTH 170.0f
#define TAB_HEIGHT 40.0f
#define SHOULDER_HALF_WIDTH 22.0f
#define SHOULDER_HALF_HEIGHT 14.0f
#define SHOULDER_GLYPH_SIZE 36.0f
#define TAB_TEXT_Y 32.0f
#define FILM_TOP 64.0f
#define FILM_HEIGHT 102.0f
#define SPROCKET_FIRST 6.0f
#define SPROCKET_STEP 22.0f
#define SPROCKET_WIDTH 11.0f
#define SPROCKET_HEIGHT 7.0f
#define SPROCKET_TOP_INSET 5.0f
#define SPROCKET_BOTTOM_INSET 12.0f
#define THUMB_WIDTH 104.0f
#define THUMB_HEIGHT 78.0f
#define THUMB_TOP 76.0f
#define FRAME_SPILL 6.0f
#define SPOT_LEFT 26.0f
#define SPOT_TOP 178.0f
#define ART_LEFT 60.0f
#define ART_TOP 190.0f
#define ART_WIDTH 372.0f
#define ART_HEIGHT 280.0f
#define ART_EDGE 3.0f
#define CARD_LEFT 486.0f
#define CARD_TOP 178.0f
#define CARD_WIDTH 448.0f
#define BAND_HEIGHT 48.0f
#define NUMBER_ROW_TOP 74.0f
#define NUMBER_ROW_HEIGHT 32.0f
#define BOX_TOP 236.0f
#define BOX_HEIGHT 246.0f
#define DRAG_START 12.0f

struct note_card {
    int list;
    int id;
    int level;
    char texture[ASSET_NAME_MAX];
};

struct reveal_face {
    int stage;
    int id;
    char name[ASSET_NAME_MAX];
};

struct art_entry {
    char name[ASSET_NAME_MAX];
    float x;
    float y;
    float width;
    float height;
    int chapter;
};

struct thumb {
    char name[ASSET_NAME_MAX];
    float x;
    float y;
    float width;
    float height;
};

static int order[ID_MOST];
static int order_count;
static unsigned char skips[2][ID_MOST];
static int firsts[2][FIRST_MOST];
static int first_counts[2];
static int place_count;
static char arts[2][ID_MOST][ASSET_NAME_MAX];
static struct reveal_face reveal_faces[REVEAL_FACES_MOST];
static int reveal_face_count;
static struct note_card cards[NOTES_MOST];
static int card_count;
static struct thumb thumbs[THUMBS_MOST];
static int thumb_count;
static int is_loaded;
static unsigned char note_levels[SCRIPT_NOTE_LIST_COUNT * SCRIPT_NOTE_ID_COUNT];
static struct art_entry art_entries[ART_MOST];
static int art_count;
static int shown_art[ART_MOST];
static int reached_chapter = ART_EVERY_CHAPTER;

static void build_art_list(void);
static int is_viewing_art;
static int rows[2][ID_MOST];
static int levels[2][ID_MOST];
static int counts[TAB_MOST];
static int tab;
static int selected[TAB_MOST];
static int first_slot[TAB_MOST];
static int drag_is_tracking;
static int drag_is_scrolling;
static float drag_land_x;
static float drag_land_position;
static float strip_shift;
static int touched_slot;
static int touched_art_view;

static void forget_drag(void)
{
    drag_is_tracking = 0;
    drag_is_scrolling = 0;
    strip_shift = 0.0f;
    touched_slot = -1;
    touched_art_view = 0;
}

static int read_numbers(const char *text, int *numbers, int most)
{
    char *end;
    long value;
    int count;

    count = 0;
    while (count < most) {
        value = strtol(text, &end, 10);
        if (end == text) {
            break;
        }
        numbers[count] = (int)value;
        count = count + 1;
        text = end;
    }
    return count;
}

static void read_skips(const char *text, unsigned char *flags)
{
    int numbers[ID_MOST];
    int count;
    int index;

    count = read_numbers(text, numbers, ID_MOST);
    for (index = 0; index < count; index++) {
        if (numbers[index] > 0 && numbers[index] < ID_MOST) {
            flags[numbers[index]] = 1;
        }
    }
}

static void read_art(int side, const char *text)
{
    int id;
    char name[ASSET_NAME_MAX];

    if (sscanf(text, "%d %95s", &id, name) == 2 && id > 0 && id < ID_MOST) {
        snprintf(arts[side][id], ASSET_NAME_MAX, "%s", name);
    }
}

static void read_reveal_face(const char *text)
{
    struct reveal_face face;

    if (reveal_face_count < REVEAL_FACES_MOST && sscanf(text, "%d %d %95s", &face.stage, &face.id, face.name) == 3 && face.stage > 0 && face.id > 0 && face.id < ID_MOST) {
        reveal_faces[reveal_face_count] = face;
        reveal_face_count = reveal_face_count + 1;
    }
}

static void read_card(const char *text)
{
    struct note_card card;

    if (card_count >= NOTES_MOST || sscanf(text, "%d %d %d %95s", &card.list, &card.id, &card.level, card.texture) != 4) {
        return;
    }
    cards[card_count] = card;
    card_count = card_count + 1;
}

static void read_thumb(const char *text)
{
    struct thumb thumb;

    if (thumb_count >= THUMBS_MOST || sscanf(text, "%95s %f %f %f %f", thumb.name, &thumb.x, &thumb.y, &thumb.width, &thumb.height) != 5) {
        return;
    }
    thumbs[thumb_count] = thumb;
    thumb_count = thumb_count + 1;
}

static void read_art_entry(const char *text)
{
    struct art_entry entry;

    entry.chapter = 0;
    if (art_count >= ART_MOST || sscanf(text, "%95s %f %f %f %f %d", entry.name, &entry.x, &entry.y, &entry.width, &entry.height, &entry.chapter) < 5) {
        return;
    }
    art_entries[art_count] = entry;
    art_count = art_count + 1;
}

static void forget_table(void)
{
    art_count = 0;
    order_count = 0;
    memset(skips, 0, sizeof(skips));
    first_counts[0] = 0;
    first_counts[1] = 0;
    place_count = 0;
    memset(arts, 0, sizeof(arts));
    reveal_face_count = 0;
    record_reveal_forget_rules();
    card_count = 0;
    thumb_count = 0;
    is_loaded = 0;
}

int pause_people_read_text(const char *text, unsigned int text_size)
{
    char line[LINE_MAX];
    unsigned int offset;

    forget_table();
    offset = 0;
    while (offset < text_size) {
        offset = text_lines_read_next(text, text_size, offset, line, sizeof(line));
        if (text_line_starts_with(line, "order ")) {
            order_count = read_numbers(line + 6, order, ID_MOST);
        } else if (text_line_starts_with(line, "skip_people ")) {
            read_skips(line + 12, skips[PAUSE_PEOPLE_TAB_PEOPLE]);
        } else if (text_line_starts_with(line, "skip_places ")) {
            read_skips(line + 12, skips[PAUSE_PEOPLE_TAB_PLACES]);
        } else if (text_line_starts_with(line, "first_people ")) {
            first_counts[PAUSE_PEOPLE_TAB_PEOPLE] = read_numbers(line + 13, firsts[PAUSE_PEOPLE_TAB_PEOPLE], FIRST_MOST);
        } else if (text_line_starts_with(line, "first_places ")) {
            first_counts[PAUSE_PEOPLE_TAB_PLACES] = read_numbers(line + 13, firsts[PAUSE_PEOPLE_TAB_PLACES], FIRST_MOST);
        } else if (text_line_starts_with(line, "place_count ")) {
            place_count = atoi(line + 12);
        } else if (text_line_starts_with(line, "face ")) {
            read_art(PAUSE_PEOPLE_TAB_PEOPLE, line + 5);
        } else if (text_line_starts_with(line, "place ")) {
            read_art(PAUSE_PEOPLE_TAB_PLACES, line + 6);
        } else if (text_line_starts_with(line, "note ")) {
            read_card(line + 5);
        } else if (text_line_starts_with(line, "thumb ")) {
            read_thumb(line + 6);
        } else if (text_line_starts_with(line, "reveal_face ")) {
            read_reveal_face(line + 12);
        } else if (text_line_starts_with(line, "reveal ")) {
            (void)record_reveal_read_rule(line + 7);
        } else if (text_line_starts_with(line, "art ")) {
            read_art_entry(line + 4);
        }
    }
    if (place_count >= ID_MOST) {
        place_count = ID_MOST - 1;
    }
    is_loaded = order_count > 0 && card_count > 0 && thumb_count > 0;
    return is_loaded ? card_count : 0;
}

int pause_people_load(const char *assets_folder)
{
    char path[FILE_PATH_MAX];
    unsigned char *bytes;
    unsigned int size;
    int count;

    forget_table();
    if (!asset_language_join(path, assets_folder, TABLE_PATH) || file_read_whole(path, &bytes, &size) != FILE_OK) {
        return 0;
    }
    count = pause_people_read_text((const char *)bytes, size);
    mem_free(bytes);
    return count;
}

int pause_people_is_loaded(void)
{
    return is_loaded;
}

void pause_people_use_notes(const unsigned char *levels_by_list)
{
    if (levels_by_list == NULL) {
        memset(note_levels, 0, sizeof(note_levels));
        return;
    }
    memcpy(note_levels, levels_by_list, sizeof(note_levels));
}

const unsigned char *pause_people_every_note(void)
{
    static unsigned char every[SCRIPT_NOTE_LIST_COUNT * SCRIPT_NOTE_ID_COUNT];

    memset(every, 0xff, sizeof(every));
    return every;
}

static int level_of(int list, int id)
{
    unsigned char stored;

    if (id <= 0 || id >= ID_MOST) {
        return -1;
    }
    stored = note_levels[list * SCRIPT_NOTE_ID_COUNT + id];
    return stored == 0 ? -1 : (int)stored - 1;
}

static void add_row(int side, int id, int level)
{
    if (counts[side] >= ID_MOST) {
        return;
    }
    rows[side][counts[side]] = id;
    levels[side][counts[side]] = level;
    counts[side] = counts[side] + 1;
}

static void build_lists(void)
{
    int side;
    int index;
    int level;

    counts[PAUSE_PEOPLE_TAB_PEOPLE] = 0;
    counts[PAUSE_PEOPLE_TAB_PLACES] = 0;
    build_art_list();
    for (index = 0; index < order_count; index++) {
        level = level_of(PEOPLE_LIST, order[index]);
        if (level >= 0 && order[index] < ID_MOST && !skips[PAUSE_PEOPLE_TAB_PEOPLE][order[index]]) {
            add_row(PAUSE_PEOPLE_TAB_PEOPLE, order[index], level);
        }
    }
    for (index = 1; index <= place_count; index++) {
        level = level_of(PLACES_LIST, index);
        if (level >= 0 && !skips[PAUSE_PEOPLE_TAB_PLACES][index]) {
            add_row(PAUSE_PEOPLE_TAB_PLACES, index, level);
        }
    }
    for (side = 0; side < 2; side++) {
        if (counts[side] == 0) {
            for (index = 0; index < first_counts[side]; index++) {
                add_row(side, firsts[side][index], DEFAULT_LEVEL);
            }
        }
    }
}

void pause_people_enter(void)
{
    build_lists();
    tab = PAUSE_PEOPLE_TAB_PEOPLE;
    memset(selected, 0, sizeof(selected));
    memset(first_slot, 0, sizeof(first_slot));
    is_viewing_art = 0;
    forget_drag();
    run_log_write("pause people people=%d places=%d illustrations=%d", counts[0], counts[1], counts[2]);
}

static void keep_in_strip(void)
{
    if (selected[tab] < first_slot[tab]) {
        first_slot[tab] = selected[tab];
    }
    if (selected[tab] >= first_slot[tab] + PAUSE_PEOPLE_SLOTS) {
        first_slot[tab] = selected[tab] - PAUSE_PEOPLE_SLOTS + 1;
    }
}

static void select_entry(int index)
{
    if (index < 0 || index >= counts[tab]) {
        return;
    }
    selected[tab] = index;
    keep_in_strip();
}

void pause_people_use_reached_chapter(int chapter)
{
    reached_chapter = chapter;
}

int pause_people_art_unlocked_by(int chapter)
{
    int index;
    int count;

    count = 0;
    for (index = 0; index < art_count; index++) {
        if (art_entries[index].chapter <= chapter) {
            count = count + 1;
        }
    }
    return count;
}

static void build_art_list(void)
{
    int index;

    counts[PAUSE_PEOPLE_TAB_ART] = 0;
    for (index = 0; index < art_count; index++) {
        if (art_entries[index].chapter <= reached_chapter) {
            shown_art[counts[PAUSE_PEOPLE_TAB_ART]] = index;
            counts[PAUSE_PEOPLE_TAB_ART] = counts[PAUSE_PEOPLE_TAB_ART] + 1;
        }
    }
}

int pause_people_tab_count(void)
{
    return art_count > 0 ? TAB_MOST : TAB_MOST - 1;
}

int pause_people_is_viewing_art(void)
{
    return is_viewing_art;
}

static void switch_tab(int direction)
{
    tab = (tab + direction + pause_people_tab_count()) % pause_people_tab_count();
    is_viewing_art = 0;
    forget_drag();
}

static float tab_left(int index)
{
    float total;

    total = (float)pause_people_tab_count() * TAB_WIDTH + (float)(pause_people_tab_count() - 1) * TAB_GAP;
    return floorf(((float)RENDERER_WIDTH - total) / 2.0f + (float)index * (TAB_WIDTH + TAB_GAP) + 0.5f);
}

static float shoulder_x(int is_right)
{
    return is_right ? tab_left(pause_people_tab_count() - 1) + TAB_WIDTH + SHOULDER_FROM_TABS : tab_left(0) - SHOULDER_FROM_TABS;
}

int pause_people_step(unsigned int pressed)
{
    if (pressed != 0) {
        forget_drag();
    }
    if (is_viewing_art && (pressed & (INPUT_CIRCLE | INPUT_CROSS))) {
        is_viewing_art = 0;
        return PAUSE_PEOPLE_STAYS;
    }
    if (pressed & INPUT_CIRCLE) {
        return PAUSE_PEOPLE_LEAVES;
    }
    if (pressed & INPUT_L) {
        switch_tab(-1);
    } else if (pressed & INPUT_R) {
        switch_tab(1);
    } else if ((pressed & INPUT_CROSS) && tab == PAUSE_PEOPLE_TAB_ART && counts[tab] > 0) {
        is_viewing_art = 1;
    } else if (pressed & INPUT_LEFT) {
        select_entry(selected[tab] - 1);
    } else if (pressed & INPUT_RIGHT) {
        select_entry(selected[tab] + 1);
    }
    return PAUSE_PEOPLE_STAYS;
}

static float slot_left(int slot)
{
    float gap;

    gap = ((float)RENDERER_WIDTH - PAUSE_PEOPLE_SLOTS * THUMB_WIDTH) / (PAUSE_PEOPLE_SLOTS + 1);
    return floorf(gap + (float)slot * (THUMB_WIDTH + gap) + 0.5f);
}

static int is_inside(float x, float y, float left, float top, float width, float height)
{
    return x >= left && x < left + width && y >= top && y < top + height;
}

static float art_view_width(void)
{
    return floorf(ART_VIEW_HEIGHT * (float)RENDERER_WIDTH / (float)(RENDERER_HEIGHT - 2.0f * FULL_ART_TOP) + 0.5f);
}

static float art_view_left(void)
{
    return floorf(((float)RENDERER_WIDTH - art_view_width()) / 2.0f + 0.5f);
}

static float slot_pitch(void)
{
    return slot_left(1) - slot_left(0);
}

static int last_first_slot(void)
{
    return counts[tab] > PAUSE_PEOPLE_SLOTS ? counts[tab] - PAUSE_PEOPLE_SLOTS : 0;
}

static void scroll_strip_to(float position)
{
    float most;

    most = (float)last_first_slot() * slot_pitch();
    position = position < 0.0f ? 0.0f : position > most ? most : position;
    first_slot[tab] = (int)floorf(position / slot_pitch());
    strip_shift = position - (float)first_slot[tab] * slot_pitch();
}

static void settle_strip(void)
{
    if (strip_shift >= slot_pitch() / 2.0f) {
        first_slot[tab] = first_slot[tab] + 1;
    }
    strip_shift = 0.0f;
    if (selected[tab] < first_slot[tab]) {
        selected[tab] = first_slot[tab];
    }
    if (selected[tab] >= first_slot[tab] + PAUSE_PEOPLE_SLOTS) {
        selected[tab] = first_slot[tab] + PAUSE_PEOPLE_SLOTS - 1;
    }
}

static int slot_at(float x, float y)
{
    int slot;

    for (slot = 0; slot < PAUSE_PEOPLE_SLOTS; slot++) {
        if (is_inside(x, y, slot_left(slot), THUMB_TOP, THUMB_WIDTH, THUMB_HEIGHT)) {
            return slot;
        }
    }
    return -1;
}

static void touch_full_art(int lands, int lifts, float x)
{
    if (lands) {
        drag_is_tracking = 1;
        drag_land_x = x;
        return;
    }
    if (!lifts || !drag_is_tracking) {
        return;
    }
    drag_is_tracking = 0;
    if (x - drag_land_x <= -DRAG_START) {
        select_entry(selected[tab] + 1);
    } else if (x - drag_land_x >= DRAG_START) {
        select_entry(selected[tab] - 1);
    } else {
        is_viewing_art = 0;
    }
}

static void land_on_page(float x, float y)
{
    drag_is_tracking = y >= FILM_TOP && y < PAUSE_BAR_TOP;
    drag_is_scrolling = 0;
    drag_land_x = x;
    drag_land_position = (float)first_slot[tab] * slot_pitch() + strip_shift;
    touched_art_view = tab == PAUSE_PEOPLE_TAB_ART && counts[tab] > 0 && is_inside(x, y, art_view_left(), ART_VIEW_TOP, art_view_width(), ART_VIEW_HEIGHT);
    touched_slot = slot_at(x, y);
}

static void lift_from_page(void)
{
    if (drag_is_scrolling) {
        settle_strip();
    } else if (touched_art_view) {
        is_viewing_art = 1;
    } else if (touched_slot >= 0) {
        select_entry(first_slot[tab] + touched_slot);
    }
    forget_drag();
}

unsigned int pause_people_touch(int lands, int lifts, int is_down, float x, float y)
{
    int slot;

    if (is_viewing_art) {
        touch_full_art(lands, lifts, x);
        return 0;
    }
    if (lifts) {
        lift_from_page();
        return 0;
    }
    if (!lands) {
        if (is_down && drag_is_tracking) {
            if (!drag_is_scrolling && fabsf(x - drag_land_x) >= DRAG_START) {
                drag_is_scrolling = 1;
                touched_slot = -1;
                touched_art_view = 0;
            }
            if (drag_is_scrolling) {
                scroll_strip_to(drag_land_position - (x - drag_land_x));
            }
        }
        return 0;
    }
    forget_drag();
    if (pause_is_on_back_pill(x, y)) {
        return INPUT_CIRCLE;
    }
    for (slot = 0; slot < pause_people_tab_count(); slot++) {
        if (is_inside(x, y, tab_left(slot), TAB_TOP, TAB_WIDTH, TAB_HEIGHT)) {
            tab = slot;
            return 0;
        }
    }
    if (is_inside(x, y, shoulder_x(0) - SHOULDER_HALF_WIDTH, TAB_TEXT_Y - SHOULDER_HALF_HEIGHT, 2.0f * SHOULDER_HALF_WIDTH, 2.0f * SHOULDER_HALF_HEIGHT)) {
        switch_tab(-1);
        return 0;
    }
    if (is_inside(x, y, shoulder_x(1) - SHOULDER_HALF_WIDTH, TAB_TEXT_Y - SHOULDER_HALF_HEIGHT, 2.0f * SHOULDER_HALF_WIDTH, 2.0f * SHOULDER_HALF_HEIGHT)) {
        switch_tab(1);
        return 0;
    }
    land_on_page(x, y);
    return 0;
}

int pause_people_tab(void)
{
    return tab;
}

int pause_people_selected(void)
{
    return selected[tab];
}

int pause_people_first_slot(void)
{
    return first_slot[tab];
}

int pause_people_count(int which)
{
    return which >= 0 && which < TAB_MOST ? counts[which] : 0;
}

int pause_people_entry(int which, int index)
{
    return (which == 0 || which == 1) && index >= 0 && index < counts[which] ? rows[which][index] : 0;
}

int pause_people_level(int which, int index)
{
    return (which == 0 || which == 1) && index >= 0 && index < counts[which] ? levels[which][index] : -1;
}

static const char *select_card(int side, int id, int level, int phone)
{
    const struct note_card *best;
    const struct note_card *lowest;
    const struct note_card *next;
    int list;
    int index;

    list = side == PAUSE_PEOPLE_TAB_PEOPLE ? PEOPLE_LIST : PLACES_LIST;
    best = NULL;
    lowest = NULL;
    next = NULL;
    for (index = 0; index < card_count; index++) {
        const struct note_card *card = &cards[index];

        if (card->list != list || card->id != id) {
            continue;
        }
        if (lowest == NULL || card->level < lowest->level) {
            lowest = card;
        }
        if (phone && card->level >= level && (next == NULL || card->level < next->level)) {
            next = card;
        }
        if (card->level <= level && (best == NULL || card->level > best->level)) {
            best = card;
        }
    }
    if (next != NULL) {
        return next->texture;
    }
    best = best != NULL ? best : lowest;
    return best != NULL ? best->texture : NULL;
}

static const char *card_for(int side, int id, int level)
{
    return select_card(side, id, level, 0);
}

static const char *revealed_face(int id)
{
    const struct reveal_face *best;
    int index;

    best = NULL;
    for (index = 0; index < reveal_face_count; index++) {
        const struct reveal_face *face = &reveal_faces[index];

        if (face->id == id && face->stage <= record_reveal_stage() && (best == NULL || face->stage > best->stage)) {
            best = face;
        }
    }
    return best != NULL ? best->name : NULL;
}

static const char *art_for(int side, int id)
{
    if (side == PAUSE_PEOPLE_TAB_PEOPLE && revealed_face(id) != NULL) {
        return revealed_face(id);
    }
    if (id <= 0 || id >= ID_MOST || arts[side][id][0] == '\0') {
        return NULL;
    }
    return arts[side][id];
}

const char *pause_people_card(void)
{
    if (counts[tab] == 0 || tab == PAUSE_PEOPLE_TAB_ART) {
        return NULL;
    }
    return card_for(tab, rows[tab][selected[tab]], levels[tab][selected[tab]]);
}

const char *pause_people_art(void)
{
    if (counts[tab] == 0) {
        return NULL;
    }
    if (tab == PAUSE_PEOPLE_TAB_ART) {
        return art_entries[shown_art[selected[tab]]].name;
    }
    return art_for(tab, rows[tab][selected[tab]]);
}

static const struct thumb *thumb_named(const char *name)
{
    int index;

    if (name == NULL) {
        name = "unknown";
    }
    for (index = 0; index < thumb_count; index++) {
        if (strcmp(thumbs[index].name, name) == 0) {
            return &thumbs[index];
        }
    }
    return NULL;
}

static void draw_thumb(const char *name, float x, float y, float width, float height)
{
    const struct thumb *thumb;

    thumb = thumb_named(name);
    if (thumb == NULL) {
        thumb = thumb_named("unknown");
    }
    if (thumb != NULL) {
        pause_draw_from(THUMB_SHEET, thumb->x, thumb->y, thumb->width, thumb->height, x, y, width, height, 1.0f);
    }
}

static void draw_whole_texture(const char *name, float x, float y)
{
    const struct cached_texture *texture;

    if (name == NULL) {
        return;
    }
    texture = texture_cache_use_or_start_loading(name);
    if (texture == NULL || texture->state != CACHED_TEXTURE_READY) {
        return;
    }
    pause_draw_from(name, 0.0f, 0.0f, (float)texture->width, (float)texture->height, x, y, (float)texture->width, (float)texture->height, 1.0f);
}

static struct renderer_rect area(float x, float y, float width, float height)
{
    struct renderer_rect rect;

    rect.x = x;
    rect.y = y;
    rect.width = width;
    rect.height = height;
    return rect;
}

static struct renderer_color color_of(int red, int green, int blue)
{
    struct renderer_color color;

    color.red = (float)red / 255.0f;
    color.green = (float)green / 255.0f;
    color.blue = (float)blue / 255.0f;
    color.alpha = 1.0f;
    return color;
}

//* native data_0209a7cc and data_0209a76c, these plates hold a bare number until the note reaches the level, all others start with a name
static const unsigned char phone_number_only_below[] = { [3] = 20, [4] = 20, [11] = 20, [13] = 20, [16] = 20, [20] = 20, [22] = 20 };

static int phone_name_is_known(int place, int stored_level)
{
    if (place < 0 || place >= (int)(sizeof(phone_number_only_below) / sizeof(phone_number_only_below[0]))) {
        return stored_level > 0;
    }
    return stored_level > phone_number_only_below[place] || phone_number_only_below[place] == 0;
}

//* cards below this level print the number as question marks
static const char *phone_card(int place, int stored_level)
{
    return select_card(PAUSE_PEOPLE_TAB_PLACES, place, stored_level - 1 > PHONE_CARD_LEVEL ? stored_level - 1 : PHONE_CARD_LEVEL, 1);
}

void pause_people_draw_phone_row(int place, int stored_level, float centre_x, float centre_y, int selected)
{
    const char *card;
    const struct cached_texture *texture;
    float left;
    float top;
    float thumb_left;
    float thumb_top;
    int is_named;

    is_named = phone_name_is_known(place, stored_level);
    left = centre_x - (CARD_WIDTH - THUMB_WIDTH - FRAME_SPILL * 4.0f) / 2.0f;
    thumb_left = left - THUMB_WIDTH - FRAME_SPILL * 4.0f;
    thumb_top = centre_y - THUMB_HEIGHT / 2.0f;
    draw_thumb(is_named ? art_for(PAUSE_PEOPLE_TAB_PLACES, place) : "unknown", thumb_left, thumb_top, THUMB_WIDTH, THUMB_HEIGHT);
    if (selected) {
        draw_thumb("frame", thumb_left - FRAME_SPILL, thumb_top - FRAME_SPILL, THUMB_WIDTH + FRAME_SPILL * 2.0f, THUMB_HEIGHT + FRAME_SPILL * 2.0f);
    }
    card = phone_card(place, stored_level);
    if (card == NULL) {
        return;
    }
    texture = texture_cache_use_or_start_loading(card);
    if (texture == NULL || texture->state != CACHED_TEXTURE_READY) {
        return;
    }
    top = centre_y - NUMBER_ROW_HEIGHT / 2.0f;
    if (is_named) {
        top -= BAND_HEIGHT / 2.0f;
        renderer_draw_filled_rect(area(left, top, CARD_WIDTH, BAND_HEIGHT), selected ? color_of(0xd3, 0x76, 0x3a) : color_of(0x30, 0x24, 0x25));
        pause_draw_from(card, 0.0f, 0.0f, CARD_WIDTH, BAND_HEIGHT, left, top, CARD_WIDTH, BAND_HEIGHT, 1.0f);
        top += BAND_HEIGHT;
    }
    renderer_draw_filled_rect(area(left, top, CARD_WIDTH, NUMBER_ROW_HEIGHT), color_of(0xff, 0xf6, 0xe4));
    pause_draw_from(card, 0.0f, NUMBER_ROW_TOP, CARD_WIDTH, NUMBER_ROW_HEIGHT, left, top, CARD_WIDTH, NUMBER_ROW_HEIGHT, 1.0f);
}

static const char *const tab_keys[TAB_MOST] = { "bar.people_tab", "bar.phone_tab", "bar.art_tab" };

static void draw_tabs(float x_offset)
{
    int index;
    float left;

    for (index = 0; index < pause_people_tab_count(); index++) {
        left = x_offset + tab_left(index);
        pause_draw_slice(index == tab ? "tab_selected" : "tab", left, TAB_TOP, TAB_WIDTH, TAB_HEIGHT, 1.0f);
        pause_draw_text_within(tab_keys[index], left + TAB_WIDTH / 2.0f - pause_text_width(tab_keys[index]) * pause_fit_scale(tab_keys[index], TAB_WIDTH - 2.0f * TAB_GAP) / 2.0f, TAB_TEXT_Y, TAB_WIDTH - 2.0f * TAB_GAP, 1.0f);
    }
    pause_draw_glyph("l", x_offset + shoulder_x(0), TAB_TEXT_Y, SHOULDER_GLYPH_SIZE, 1.0f);
    pause_draw_glyph("r", x_offset + shoulder_x(1), TAB_TEXT_Y, SHOULDER_GLYPH_SIZE, 1.0f);
}

static void draw_art_thumb(int index, float x, float y)
{
    const struct art_entry *entry;
    float height;

    if (index < 0 || index >= counts[PAUSE_PEOPLE_TAB_ART]) {
        draw_thumb(NULL, x, y, THUMB_WIDTH, THUMB_HEIGHT);
        return;
    }
    entry = &art_entries[shown_art[index]];
    height = floorf(THUMB_WIDTH * entry->height / entry->width + 0.5f);
    renderer_draw_filled_rect(area(x, y, THUMB_WIDTH, THUMB_HEIGHT), color_of(0, 0, 0));
    pause_draw_from(ART_THUMB_SHEET, entry->x, entry->y, entry->width, entry->height, x, y + floorf((THUMB_HEIGHT - height) / 2.0f), THUMB_WIDTH, height, 1.0f);
}

static int draw_texture_in(const char *name, float x, float y, float width, float height)
{
    const struct cached_texture *texture;

    if (name == NULL) {
        return 0;
    }
    texture = texture_cache_use_or_start_loading(name);
    if (texture == NULL || texture->state != CACHED_TEXTURE_READY) {
        return 0;
    }
    pause_draw_from(name, 0.0f, 0.0f, (float)texture->width, (float)texture->height, x, y, width, height, 1.0f);
    return 1;
}

static void draw_art_or_its_thumb(float x, float y, float width, float height)
{
    const struct art_entry *entry;

    if (draw_texture_in(pause_people_art(), x, y, width, height) || counts[tab] == 0) {
        return;
    }
    if (tab != PAUSE_PEOPLE_TAB_ART) {
        draw_thumb(pause_people_art(), x, y, width, height);
        return;
    }
    entry = &art_entries[shown_art[selected[tab]]];
    pause_draw_from(ART_THUMB_SHEET, entry->x, entry->y, entry->width, entry->height, x, y, width, height, 1.0f);
}

static const char *art_at(int index)
{
    if (index < 0 || index >= counts[tab]) {
        return NULL;
    }
    if (tab == PAUSE_PEOPLE_TAB_ART) {
        return art_entries[shown_art[index]].name;
    }
    return art_for(tab, rows[tab][index]);
}

static void read_ahead_name(const char *name)
{
    if (name != NULL) {
        texture_cache_keep_or_start_reading_ahead(name);
    }
}

void pause_people_read_phone_row(int place, int stored_level)
{
    read_ahead_name(phone_card(place, stored_level));
}

void pause_people_read_ahead(void)
{
    int index;

    for (index = selected[tab] - PAUSE_PEOPLE_READ_AHEAD_REACH; index <= selected[tab] + PAUSE_PEOPLE_READ_AHEAD_REACH; index++) {
        read_ahead_name(art_at(index));
        if (tab != PAUSE_PEOPLE_TAB_ART && index >= 0 && index < counts[tab]) {
            read_ahead_name(card_for(tab, rows[tab][index], levels[tab][index]));
        }
    }
}

static void draw_frame_around(float x_offset, float left, float top, float width, float height)
{
    struct renderer_color edge;

    edge = color_of(140, 20, 20);
    renderer_draw_filled_rect(area(x_offset + left - ART_EDGE, top - ART_EDGE, width + 2.0f * ART_EDGE, ART_EDGE), edge);
    renderer_draw_filled_rect(area(x_offset + left - ART_EDGE, top + height, width + 2.0f * ART_EDGE, ART_EDGE), edge);
    renderer_draw_filled_rect(area(x_offset + left - ART_EDGE, top, ART_EDGE, height), edge);
    renderer_draw_filled_rect(area(x_offset + left + width, top, ART_EDGE, height), edge);
}

static void draw_strip(float x_offset)
{
    float x;
    int slot;
    int index;

    renderer_draw_filled_rect(area(x_offset, FILM_TOP, (float)RENDERER_WIDTH, FILM_HEIGHT), color_of(8, 8, 10));
    for (x = SPROCKET_FIRST; x < (float)RENDERER_WIDTH; x += SPROCKET_STEP) {
        pause_draw_slice("sprocket", x_offset + x, FILM_TOP + SPROCKET_TOP_INSET, SPROCKET_WIDTH, SPROCKET_HEIGHT, 1.0f);
        pause_draw_slice("sprocket", x_offset + x, FILM_TOP + FILM_HEIGHT - SPROCKET_BOTTOM_INSET, SPROCKET_WIDTH, SPROCKET_HEIGHT, 1.0f);
    }
    for (slot = 0; slot < PAUSE_PEOPLE_SLOTS + (strip_shift > 0.0f ? 1 : 0); slot++) {
        index = first_slot[tab] + slot;
        if (tab == PAUSE_PEOPLE_TAB_ART) {
            draw_art_thumb(index, x_offset + slot_left(slot) - strip_shift, THUMB_TOP);
        } else {
            draw_thumb(index < counts[tab] ? art_for(tab, rows[tab][index]) : NULL, x_offset + slot_left(slot) - strip_shift, THUMB_TOP, THUMB_WIDTH, THUMB_HEIGHT);
        }
    }
    if (counts[tab] > 0) {
        draw_thumb("frame", x_offset + slot_left(selected[tab] - first_slot[tab]) - strip_shift - FRAME_SPILL, THUMB_TOP - FRAME_SPILL, THUMB_WIDTH + 2.0f * FRAME_SPILL, THUMB_HEIGHT + 2.0f * FRAME_SPILL);
    }
}

static void draw_detail(float x_offset)
{
    if (tab == PAUSE_PEOPLE_TAB_ART) {
        draw_frame_around(x_offset, art_view_left(), ART_VIEW_TOP, art_view_width(), ART_VIEW_HEIGHT);
        draw_art_or_its_thumb(x_offset + art_view_left(), ART_VIEW_TOP, art_view_width(), ART_VIEW_HEIGHT);
        return;
    }
    draw_whole_texture(SPOT_NAME, x_offset + SPOT_LEFT, SPOT_TOP);
    draw_frame_around(x_offset, ART_LEFT, ART_TOP, ART_WIDTH, ART_HEIGHT);
    draw_art_or_its_thumb(x_offset + ART_LEFT, ART_TOP, ART_WIDTH, ART_HEIGHT);
    renderer_draw_filled_rect(area(x_offset + CARD_LEFT, CARD_TOP, CARD_WIDTH, BAND_HEIGHT), color_of(0xd3, 0x76, 0x3a));
    pause_draw_slice("note_box", x_offset + CARD_LEFT, BOX_TOP, CARD_WIDTH, BOX_HEIGHT, 1.0f);
    draw_whole_texture(pause_people_card(), x_offset + CARD_LEFT, CARD_TOP);
}

void pause_people_draw_dialog(float x_offset)
{
    if (!is_viewing_art) {
        return;
    }
    renderer_draw_filled_rect(area(x_offset, 0.0f, (float)RENDERER_WIDTH, (float)RENDERER_HEIGHT), color_of(0, 0, 0));
    draw_art_or_its_thumb(x_offset, FULL_ART_TOP, (float)RENDERER_WIDTH, (float)RENDERER_HEIGHT - 2.0f * FULL_ART_TOP);
}

void pause_people_draw(float x_offset)
{
    pause_people_read_ahead();
    draw_tabs(x_offset);
    draw_strip(x_offset);
    draw_detail(x_offset);
}

void pause_people_draw_bar(float x_offset)
{
    if (is_viewing_art) {
        return;
    }
    if (tab == PAUSE_PEOPLE_TAB_ART) {
        pause_draw_bar(x_offset, "bar.press", "cross", "bar.to_view_art");
        return;
    }
    pause_draw_bar(x_offset, "bar.people_hint", NULL, NULL);
}
