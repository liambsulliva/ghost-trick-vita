#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "script_machine.h"
#include "text_lines.h"

#define TALK_LINE_TEXT_MAX 2048
#define SYSTEM_LINE_HOLD_TICKS 90
#define OPEN_DELAY_TICKS 5
#define SLIDE_TICKS 9
#define FADE_IN_TICKS 30
#define PAGE_FIELDS_WITHOUT_EFFECTS 7
#define PAGE_FIELDS_WITH_EFFECTS 10
#define PAGE_FIELDS_WITH_PAUSES 11
#define PAGE_FIELDS_WITH_MORE_PAUSES 12
#define PAGE_FIELDS_WITH_HIDDEN_CUES 13
#define PAGE_FIELDS_WITH_WINDOW_EFFECTS 15
#define PAGE_FIELDS_WITH_PACE 16
#define CUE_FIELDS 3
#define CUE_FIELDS_WITH_SOUND 6
#define HIDDEN_THROUGHOUT (-1)
#define WHITE_IN_FADE_KIND 2
#define FLASH_FRAMES 4
#define LAST_PRESS_RELEASES_AFTER_TICKS 13
#define NO_CLOSE_IS_DUE (-1)
#define SOUND_KIND_PAGE_PRESS 5
#define SOUND_KIND_FACE 6
#define FACE_SOUND_AFTER_TICKS 12
#define NO_FACE "-"
#define SLOW_HALVES_PER_TICK 1
#define NORMAL_HALVES_PER_TICK 2
#define FAST_HALVES_PER_TICK 4

static int read_talk_row(const char *line, struct script_talk_book *book)
{
    struct script_talk_message *message;

    if (book->message_count >= SCRIPT_TALK_MESSAGE_MAX) {
        return 0;
    }
    message = &book->messages[book->message_count];
    if (sscanf(line, "talk %31s", message->label) != 1) {
        return 0;
    }
    message->first_page = book->page_count;
    message->page_count = 0;
    book->message_count = book->message_count + 1;
    return 1;
}

static int read_page_row(const char *line, struct script_talk_book *book)
{
    struct script_talk_page *page;
    int ending;
    int line_count;
    int fields;

    if (book->message_count == 0 || book->page_count >= SCRIPT_TALK_PAGE_MAX) {
        return 0;
    }
    page = &book->pages[book->page_count];
    page->flashes = 0;
    page->quake_level = 0;
    page->quake_frames = 0;
    page->quake_moves_the_window = 0;
    page->white_to_black_frames = 0;
    page->pace = SCRIPT_TALK_TYPES;
    page->face_sound = SOUND_KIND_FACE;
    page->more_pauses_after = 0;
    page->hidden_cues = 0;
    fields = sscanf(line, "page " ASSET_NAME_SCAN " %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d", page->face_texture, &page->face_is_flipped, &page->is_top_box, &page->reveal_is_fade, &ending, &line_count, &page->face_fade_ticks, &page->flashes, &page->quake_level, &page->quake_frames, &page->face_sound, &page->more_pauses_after, &page->hidden_cues, &page->quake_moves_the_window, &page->white_to_black_frames, &page->pace);
    if (fields != PAGE_FIELDS_WITHOUT_EFFECTS && fields != PAGE_FIELDS_WITH_EFFECTS && fields != PAGE_FIELDS_WITH_PAUSES && fields != PAGE_FIELDS_WITH_MORE_PAUSES && fields != PAGE_FIELDS_WITH_HIDDEN_CUES && fields != PAGE_FIELDS_WITH_WINDOW_EFFECTS && fields != PAGE_FIELDS_WITH_PACE) {
        return 0;
    }
    page->has_face = strcmp(page->face_texture, NO_FACE) != 0;
    page->ending = (enum script_talk_ending)ending;
    page->first_cue = book->cue_count;
    page->cue_count = 0;
    page->first_line = book->line_count;
    page->line_count = 0;
    page->glyph_count = 0;
    book->page_count = book->page_count + 1;
    book->messages[book->message_count - 1].page_count = book->messages[book->message_count - 1].page_count + 1;
    return 1;
}

static int read_cue_row(const char *line, struct script_talk_book *book)
{
    struct script_talk_cue *cue;
    struct script_talk_page *page;
    int fields;

    if (book->page_count == 0 || book->cue_count >= SCRIPT_TALK_CUE_MAX) {
        return 0;
    }
    cue = &book->cues[book->cue_count];
    cue->value = 0;
    cue->volume = 0;
    cue->ticks = 0;
    fields = sscanf(line, "cue %d %d %d %d %d %d", &cue->glyph, &cue->wait_ticks, &cue->effect, &cue->value, &cue->volume, &cue->ticks);
    if (fields != (cue->effect >= SCRIPT_TALK_CUE_PLAYS_A_SOUND ? CUE_FIELDS_WITH_SOUND : CUE_FIELDS)) {
        return 0;
    }
    page = &book->pages[book->page_count - 1];
    page->cue_count = page->cue_count + 1;
    book->cue_count = book->cue_count + 1;
    return 1;
}

static int read_balloon_sound_row(const char *line, struct script_talk_book *book)
{
    struct script_talk_balloon_sound *sound;

    if (book->balloon_sound_count >= SCRIPT_TALK_BALLOON_SOUND_MAX) {
        return 0;
    }
    sound = &book->balloon_sounds[book->balloon_sound_count];
    if (sscanf(line, "balloon_sound %31s %d", sound->label, &sound->kind) != 2) {
        return 0;
    }
    book->balloon_sound_count = book->balloon_sound_count + 1;
    return 1;
}

static int read_font_row(const char *line, struct script_talk_book *book)
{
    return sscanf(line, "font " ASSET_NAME_SCAN, book->font_texture) == 1;
}

static int read_glyph_row(const char *line, struct script_talk_book *book)
{
    struct script_talk_glyph *glyph;
    int atlas_x;
    int atlas_y;
    int width;
    int height;
    int left;
    int top;
    int advance;

    if (book->glyph_count >= SCRIPT_TALK_GLYPH_MAX) {
        return 0;
    }
    if (sscanf(line, "glyph %d %d %d %d %d %d %d", &atlas_x, &atlas_y, &width, &height, &left, &top, &advance) != 7) {
        return 0;
    }
    glyph = &book->glyphs[book->glyph_count];
    glyph->atlas_x = (short)atlas_x;
    glyph->atlas_y = (short)atlas_y;
    glyph->width = (short)width;
    glyph->height = (short)height;
    glyph->left = (short)left;
    glyph->top = (short)top;
    glyph->advance = (short)advance;
    book->glyph_count = book->glyph_count + 1;
    return 1;
}

static int read_line_row(const char *line, struct script_talk_book *book)
{
    struct script_talk_line *talk_line;
    struct script_talk_page *page;
    const char *rest;
    char *after;
    int consumed;
    int x;
    int y;
    int glyph_count;
    int index;

    if (book->page_count == 0 || book->line_count >= SCRIPT_TALK_LINE_MAX) {
        return 0;
    }
    if (sscanf(line, "line %d %d %d%n", &x, &y, &glyph_count, &consumed) != 3) {
        return 0;
    }
    if (glyph_count < 0 || book->text_count + glyph_count > SCRIPT_TALK_TEXT_MAX) {
        return 0;
    }
    talk_line = &book->lines[book->line_count];
    talk_line->x = (short)x;
    talk_line->y = (short)y;
    talk_line->glyph_count = (unsigned short)glyph_count;
    talk_line->first_text = book->text_count;
    rest = line + consumed;
    for (index = 0; index < glyph_count; index++) {
        book->text[book->text_count + index] = (unsigned short)strtol(rest, &after, 10);
        if (after == rest) {
            return 0;
        }
        rest = after;
    }
    book->text_count = book->text_count + glyph_count;
    page = &book->pages[book->page_count - 1];
    page->line_count = page->line_count + 1;
    page->glyph_count = page->glyph_count + glyph_count;
    book->line_count = book->line_count + 1;
    return 1;
}

static int compare_ints(const void *left, const void *right)
{
    int a;
    int b;

    a = *(const int *)left;
    b = *(const int *)right;
    return (a > b) - (a < b);
}

static float median_ink_middle(const struct script_talk_book *book)
{
    static int doubled_middles[SCRIPT_TALK_GLYPH_MAX];
    int count;
    int index;

    count = 0;
    for (index = 0; index < book->glyph_count; index++) {
        const struct script_talk_glyph *glyph;

        glyph = &book->glyphs[index];
        if (glyph->width > 0 && glyph->height > 0) {
            doubled_middles[count] = glyph->top * 2 + glyph->height;
            count = count + 1;
        }
    }
    if (count == 0) {
        return 0.0f;
    }
    qsort(doubled_middles, (size_t)count, sizeof(doubled_middles[0]), compare_ints);
    if (count % 2 == 1) {
        return (float)doubled_middles[count / 2] / 2.0f;
    }
    return (float)(doubled_middles[count / 2 - 1] + doubled_middles[count / 2]) / 4.0f;
}

int script_talk_book_parse(const char *text, unsigned int text_size, struct script_talk_book *book)
{
    char line[TALK_LINE_TEXT_MAX];
    unsigned int offset;

    memset(book, 0, sizeof(*book));
    offset = 0;
    while (offset < text_size) {
        offset = text_lines_read_next(text, text_size, offset, line, sizeof(line));
        if (line[0] == '\0') {
            continue;
        }
        if (text_line_starts_with(line, "glyph ")) {
            if (!read_glyph_row(line, book)) {
                return 0;
            }
        } else if (text_line_starts_with(line, "balloon_sound ")) {
            if (!read_balloon_sound_row(line, book)) {
                return 0;
            }
        } else if (text_line_starts_with(line, "font ")) {
            if (!read_font_row(line, book)) {
                return 0;
            }
        } else if (text_line_starts_with(line, "talk ")) {
            if (!read_talk_row(line, book)) {
                return 0;
            }
        } else if (text_line_starts_with(line, "page ")) {
            if (!read_page_row(line, book)) {
                return 0;
            }
        } else if (text_line_starts_with(line, "cue ")) {
            if (!read_cue_row(line, book)) {
                return 0;
            }
        } else if (text_line_starts_with(line, "line ")) {
            if (!read_line_row(line, book)) {
                return 0;
            }
        } else {
            return 0;
        }
    }
    book->ink_middle = median_ink_middle(book);
    return 1;
}

const struct script_talk_message *script_talk_book_find(const struct script_talk_book *book, const char *label)
{
    int index;

    if (book == NULL) {
        return NULL;
    }
    for (index = 0; index < book->message_count; index++) {
        if (strcmp(book->messages[index].label, label) == 0) {
            return &book->messages[index];
        }
    }
    return NULL;
}

const struct script_talk_message *script_talk_book_find_for(const struct script_talk_book *book, const char *script, const char *label)
{
    const struct script_talk_message *message;
    char own_label[ASSET_NAME_MAX];

    if (script != NULL) {
        text_own_label(script, label, own_label, sizeof(own_label));
        message = script_talk_book_find(book, own_label);
        if (message != NULL) {
            return message;
        }
    }
    return script_talk_book_find(book, label);
}

static const struct script_talk_page *current_page(const struct script_machine *machine)
{
    const struct script_talk *talk;

    talk = &machine->talk;
    if (machine->talk_book == NULL || talk->message == NULL) {
        return NULL;
    }
    return &machine->talk_book->pages[talk->message->first_page + talk->page_index];
}

static float slide_of(const struct script_talk *talk)
{
    int ticks;

    switch (talk->phase) {
    case SCRIPT_TALK_OPENING:
        ticks = talk->timer - OPEN_DELAY_TICKS;
        if (ticks <= 0) {
            return 0.0f;
        }
        return (float)ticks / (float)SLIDE_TICKS;
    case SCRIPT_TALK_SWITCHING_OUT:
    case SCRIPT_TALK_CLOSING:
        ticks = SLIDE_TICKS - talk->timer;
        if (ticks <= 0) {
            return 0.0f;
        }
        return (float)ticks / (float)SLIDE_TICKS;
    default:
        return 1.0f;
    }
}

//* func_020542c0 state 4 raises the face's alpha by the same step each tick
static float face_alpha_of(const struct script_talk *talk, const struct script_talk_page *page)
{
    int ticks;

    if (page == NULL || page->face_fade_ticks <= 0 || (talk->phase != SCRIPT_TALK_OPENING && talk->phase != SCRIPT_TALK_FADING_THE_FACE)) {
        return 1.0f;
    }
    ticks = talk->phase == SCRIPT_TALK_OPENING ? talk->timer - OPEN_DELAY_TICKS : talk->timer;
    if (ticks <= 0) {
        return 0.0f;
    }
    return ticks < page->face_fade_ticks ? (float)ticks / (float)page->face_fade_ticks : 1.0f;
}

static int a_press_turns_the_page(const struct script_talk *talk, const struct script_talk_page *page)
{
    return page->ending == SCRIPT_TALK_ENDS_ON_PRESS || (page->ending == SCRIPT_TALK_ENDS_ON_FORWARD_THEN_PRESS && talk->forward_came);
}

static const struct script_talk_cue *next_cue(const struct script_machine *machine, const struct script_talk_page *page)
{
    if (machine->talk.cue_index >= page->cue_count) {
        return NULL;
    }
    return &machine->talk_book->cues[page->first_cue + machine->talk.cue_index];
}

static float text_left_by_the_cues(const struct script_machine *machine, const struct script_talk_page *page)
{
    const struct script_talk_cue *cue;

    if (machine->talk.text_is_gone) {
        return 0.0f;
    }
    cue = page != NULL && machine->talk.phase == SCRIPT_TALK_REVEALING ? next_cue(machine, page) : NULL;
    if (cue == NULL || cue->effect != SCRIPT_TALK_CUE_FADES_THE_TEXT_AWAY || cue->wait_ticks <= 0) {
        return 1.0f;
    }
    return 1.0f - (float)machine->talk.cue_ticks / (float)cue->wait_ticks;
}

//* func_02018684 shows a shout as one picture while its hidden letters still take their time
static int glyphs_on_screen(const struct script_talk *talk, const struct script_talk_page *page)
{
    if (page != NULL && page->pace == SCRIPT_TALK_IS_A_PICTURE && talk->glyphs_shown > 0) {
        return page->glyph_count;
    }
    return talk->glyphs_shown;
}

static void report(struct script_machine *machine)
{
    const struct script_talk *talk;
    struct script_talk_view view;
    const struct script_talk_page *page;

    if (machine->outputs->talk_changed == NULL) {
        return;
    }
    talk = &machine->talk;
    page = current_page(machine);
    memset(&view, 0, sizeof(view));
    view.book = machine->talk_book;
    view.page = talk->phase == SCRIPT_TALK_CLOSED ? NULL : page;
    view.slide = talk->phase == SCRIPT_TALK_OPENING && page != NULL && page->face_fade_ticks > 0 ? 1.0f : slide_of(talk);
    view.face_alpha = face_alpha_of(talk, page);
    view.glyphs_shown = glyphs_on_screen(talk, page);
    view.cursor_is_on = talk->phase == SCRIPT_TALK_WAITING && page != NULL && a_press_turns_the_page(talk, page);
    view.box_is_hidden = page != NULL && ((page->has_face && page->face_fade_ticks > 0 && page->glyph_count == 0) || page->hidden_cues == HIDDEN_THROUGHOUT || talk->cue_index < page->hidden_cues);
    view.text_alpha = 1.0f;
    if (page != NULL && page->reveal_is_fade) {
        view.text_alpha = (float)talk->fade_ticks / (float)FADE_IN_TICKS;
    }
    view.text_alpha = view.text_alpha * text_left_by_the_cues(machine, page);
    if (talk->phase == SCRIPT_TALK_OPENING || talk->phase == SCRIPT_TALK_CLOSING || talk->phase == SCRIPT_TALK_SWITCHING_OUT) {
        view.glyphs_shown = talk->phase == SCRIPT_TALK_OPENING ? 0 : (page != NULL ? page->glyph_count : 0);
        if (talk->phase == SCRIPT_TALK_OPENING) {
            view.text_alpha = 0.0f;
        }
    }
    machine->outputs->talk_changed(&view);
}

static void flash_white(struct script_machine *machine)
{
    script_fades_add(machine, NULL, WHITE_IN_FADE_KIND, FLASH_FRAMES);
}

static void begin_reveal(struct script_machine *machine)
{
    struct script_talk *talk;
    const struct script_talk_page *page;

    talk = &machine->talk;
    talk->phase = SCRIPT_TALK_REVEALING;
    talk->timer = 0;
    talk->glyphs_shown = 0;
    talk->reveal_halves = 0;
    talk->fade_ticks = 0;
    talk->cue_index = 0;
    talk->cue_ticks = 0;
    talk->text_is_gone = 0;
    page = current_page(machine);
    if (page != NULL && page->flashes) {
        flash_white(machine);
    }
    if (page != NULL && page->quake_frames > 0) {
        machine->shake_level = page->quake_level;
        machine->shake_ticks_left = page->quake_frames;
        machine->shake_moves_the_window = page->quake_moves_the_window;
    }
    if (page != NULL && page->white_to_black_frames > 0) {
        script_fades_raise_the_talk_plate(machine, page->white_to_black_frames);
    }
}

void script_talk_open(struct script_machine *machine, const char *label)
{
    struct script_talk *talk;

    talk = &machine->talk;
    memset(talk, 0, sizeof(*talk));
    talk->message = script_talk_book_find_for(machine->talk_book, machine->scene_name, label);
    if (talk->message == NULL || talk->message->page_count == 0) {
        script_machine_note(machine, NULL, "no_talk_row", label);
        talk->message = NULL;
        //* the package lacks some messages the cartridge has, and a talk left open here would hold the script for good
        if (machine->talk_is_open) {
            script_talk_close_now(machine);
        }
        return;
    }
    machine->soul.a_trick_is_playing_out = 0;
    //* native func_02014a8c marks the pan under way, so the camera keeps moving behind the talk
    machine->pan_moves_during_the_pause = 1;
    machine->pause_bit = 1;
    machine->talk_is_open = 1;
    //* native func_02014a8c puts the new message in the old one's place, so the old one's close goes with it
    machine->talk_close_at = NO_CLOSE_IS_DUE;
    talk->phase = SCRIPT_TALK_OPENING;
}

static void schedule_close(struct script_machine *machine)
{
    struct script_talk *talk;

    talk = &machine->talk;
    talk->phase = SCRIPT_TALK_CLOSING;
    talk->timer = 0;
    talk->close_is_scheduled = 1;
    machine->talk_close_at = (long long)machine->tick + LAST_PRESS_RELEASES_AFTER_TICKS;
}

static void turn_to_the_next_page(struct script_talk *talk)
{
    talk->page_index = talk->page_index + 1;
    talk->more_pauses_after_done = 0;
    talk->forward_came = 0;
    talk->glyphs_shown = 0;
    talk->fade_ticks = 0;
    talk->cue_index = 0;
    talk->text_is_gone = 0;
}

static int next_page_needs_a_slide(const struct script_machine *machine)
{
    const struct script_talk_page *page;
    const struct script_talk_page *next;

    page = current_page(machine);
    next = page + 1;
    if (next->face_fade_ticks > 0) {
        return 0;
    }
    return page->is_top_box != next->is_top_box || page->has_face != next->has_face || (page->has_face && strcmp(page->face_texture, next->face_texture) != 0);
}

static void go_to_next_page_or_close(struct script_machine *machine)
{
    struct script_talk *talk;

    talk = &machine->talk;
    if (talk->message == NULL || talk->page_index + 1 >= talk->message->page_count) {
        schedule_close(machine);
        return;
    }
    if (next_page_needs_a_slide(machine)) {
        talk->phase = SCRIPT_TALK_SWITCHING_OUT;
        talk->timer = 0;
        return;
    }
    turn_to_the_next_page(talk);
    if (current_page(machine)->face_fade_ticks > 0) {
        talk->phase = SCRIPT_TALK_FADING_THE_FACE;
        talk->timer = 0;
        return;
    }
    begin_reveal(machine);
}

static void finish_reveal(struct script_machine *machine)
{
    const struct script_talk_page *page;

    machine->talk.phase = SCRIPT_TALK_WAITING;
    page = current_page(machine);
    if (page != NULL && page->ending == SCRIPT_TALK_ENDS_AFTER_HOLD) {
        machine->talk.timer = 0;
        return;
    }
    if (page != NULL && page->ending == SCRIPT_TALK_ENDS_ON_FORWARD_THEN_CLOSE && !machine->soul_state_keeps_pause) {
        machine->pause_bit = 0;
    }
    if (page != NULL && page->ending == SCRIPT_TALK_ENDS_BY_ITSELF) {
        go_to_next_page_or_close(machine);
        return;
    }
    if (page != NULL && page->ending != SCRIPT_TALK_ENDS_ON_PRESS) {
        script_machine_send(machine, "*", "message", "pause in");
    }
}

static void play_sound(struct script_machine *machine, int kind)
{
    if (machine->outputs->sound_played != NULL) {
        machine->outputs->sound_played(kind);
    }
}

static void play_the_face_sound(struct script_machine *machine, const struct script_talk_page *page)
{
    if (page->has_face && page->face_sound != 0) {
        play_sound(machine, page->face_sound);
    }
}

static void show_the_text_of_the_face(struct script_machine *machine, const struct script_talk_page *page)
{
    if (page != NULL && page->face_fade_ticks > 0) {
        play_the_face_sound(machine, page);
    }
    begin_reveal(machine);
}

//* a radio talk names its own page sound, and it lasts for one page turn, func_020187bc
static void play_the_page_sound(struct script_machine *machine)
{
    if (machine->talk.page_sound != 0) {
        script_sounds_play(machine, machine->talk.page_sound, NULL, SCRIPT_SOUND_VOLUME_FULL, 0);
        machine->talk.page_sound = 0;
        return;
    }
    play_sound(machine, SOUND_KIND_PAGE_PRESS);
}

static int halves_per_tick(enum script_text_speed speed)
{
    if (speed == SCRIPT_TEXT_SLOW) {
        return SLOW_HALVES_PER_TICK;
    }
    if (speed == SCRIPT_TEXT_FAST) {
        return FAST_HALVES_PER_TICK;
    }
    return NORMAL_HALVES_PER_TICK;
}

static int a_cue_is_due(const struct script_machine *machine, const struct script_talk_page *page)
{
    const struct script_talk_cue *cue;

    cue = next_cue(machine, page);
    if (cue == NULL || cue->glyph > machine->talk.glyphs_shown) {
        return 0;
    }
    return !page->reveal_is_fade || cue->glyph == 0 || machine->talk.fade_ticks >= FADE_IN_TICKS;
}

static void run_the_cue(struct script_machine *machine, const struct script_talk_cue *cue)
{
    switch (cue->effect) {
    case SCRIPT_TALK_CUE_FLASHES:
        flash_white(machine);
        break;
    case SCRIPT_TALK_CUE_FADES_THE_TEXT_AWAY:
        machine->talk.text_is_gone = 1;
        break;
    case SCRIPT_TALK_CUE_PLAYS_A_SOUND:
        //* func_0201824c leaves the sound out while the player holds the text's fast forward
        if (!machine->text_is_fast_forwarded) {
            script_sounds_play(machine, cue->value, NULL, SCRIPT_SOUND_VOLUME_FULL, 0);
        }
        break;
    case SCRIPT_TALK_CUE_STOPS_A_SOUND:
        if (machine->outputs->sound_kind_stopped != NULL) {
            machine->outputs->sound_kind_stopped(cue->value);
        }
        break;
    case SCRIPT_TALK_CUE_STARTS_MUSIC:
        script_machine_start_music_at(machine, cue->value, cue->volume, cue->ticks);
        break;
    case SCRIPT_TALK_CUE_CHANGES_THE_MUSIC_VOLUME:
        if (machine->outputs->music_volume_changed != NULL) {
            machine->outputs->music_volume_changed(cue->volume, cue->ticks);
        }
        break;
    case SCRIPT_TALK_CUE_STOPS_THE_MUSIC:
        script_machine_stop_music(machine, cue->ticks);
        break;
    case SCRIPT_TALK_CUE_NAMES_THE_PAGE_SOUND:
        machine->talk.page_sound = cue->value;
        break;
    default:
        break;
    }
}

//* a page the player cuts short still does what the rest of its text asks for
static void run_the_cues_left(struct script_machine *machine, const struct script_talk_page *page)
{
    struct script_talk *talk;

    talk = &machine->talk;
    while (talk->cue_index < page->cue_count) {
        run_the_cue(machine, next_cue(machine, page));
        talk->cue_index = talk->cue_index + 1;
    }
    talk->cue_ticks = 0;
}

static int a_cue_holds_the_text(struct script_machine *machine, const struct script_talk_page *page)
{
    struct script_talk *talk;

    talk = &machine->talk;
    while (a_cue_is_due(machine, page)) {
        const struct script_talk_cue *cue;

        cue = next_cue(machine, page);
        if (talk->cue_ticks < cue->wait_ticks) {
            talk->cue_ticks = talk->cue_ticks + 1;
            return 1;
        }
        run_the_cue(machine, cue);
        talk->cue_index = talk->cue_index + 1;
        talk->cue_ticks = 0;
    }
    return 0;
}

static void show_the_whole_page(struct script_machine *machine, const struct script_talk_page *page)
{
    struct script_talk *talk;

    talk = &machine->talk;
    if (talk->glyphs_shown >= page->glyph_count && (!page->reveal_is_fade || talk->fade_ticks >= FADE_IN_TICKS)) {
        run_the_cues_left(machine, page);
        return;
    }
    talk->glyphs_shown = page->glyph_count;
    talk->fade_ticks = FADE_IN_TICKS;
}

static int glyphs_up_to_the_next_cue(const struct script_machine *machine, const struct script_talk_page *page)
{
    const struct script_talk_cue *cue;

    cue = next_cue(machine, page);
    if (cue == NULL || cue->glyph > page->glyph_count) {
        return page->glyph_count;
    }
    return cue->glyph;
}

static void step_revealing(struct script_machine *machine)
{
    struct script_talk *talk;
    const struct script_talk_page *page;

    talk = &machine->talk;
    page = current_page(machine);
    if (page == NULL) {
        finish_reveal(machine);
        return;
    }
    if (talk->press_is_pending) {
        talk->press_is_pending = 0;
        show_the_whole_page(machine, page);
    }
    if (a_cue_holds_the_text(machine, page)) {
        return;
    }
    if (page->reveal_is_fade) {
        talk->glyphs_shown = page->glyph_count;
        talk->fade_ticks = talk->fade_ticks + 1;
        if (talk->fade_ticks >= FADE_IN_TICKS && !a_cue_holds_the_text(machine, page)) {
            finish_reveal(machine);
        }
        return;
    }
    talk->reveal_halves = talk->reveal_halves + halves_per_tick(machine->text_speed);
    talk->glyphs_shown = page->pace == SCRIPT_TALK_HAS_NO_DELAY ? page->glyph_count : talk->glyphs_shown + talk->reveal_halves / 2;
    talk->reveal_halves = talk->reveal_halves % 2;
    if (talk->glyphs_shown > glyphs_up_to_the_next_cue(machine, page)) {
        talk->glyphs_shown = glyphs_up_to_the_next_cue(machine, page);
    }
    if (talk->glyphs_shown >= page->glyph_count && !a_cue_holds_the_text(machine, page)) {
        finish_reveal(machine);
    }
}

static void step_waiting(struct script_machine *machine)
{
    struct script_talk *talk;
    const struct script_talk_page *page;

    talk = &machine->talk;
    page = current_page(machine);
    if (page == NULL || a_press_turns_the_page(talk, page)) {
        if (talk->press_is_pending) {
            talk->press_is_pending = 0;
            play_the_page_sound(machine);
            go_to_next_page_or_close(machine);
        }
        return;
    }
    if (page->ending == SCRIPT_TALK_ENDS_AFTER_HOLD) {
        if (talk->press_is_pending) {
            talk->press_is_pending = 0;
            play_the_page_sound(machine);
            schedule_close(machine);
        } else if (talk->timer >= SYSTEM_LINE_HOLD_TICKS) {
            schedule_close(machine);
        }
        return;
    }
    if (talk->forward_is_pending) {
        talk->forward_is_pending = 0;
        if (talk->more_pauses_after_done < page->more_pauses_after) {
            talk->more_pauses_after_done = talk->more_pauses_after_done + 1;
            script_machine_send(machine, "*", "message", "pause in");
            return;
        }
        if (page->ending == SCRIPT_TALK_ENDS_ON_FORWARD_THEN_PRESS) {
            talk->forward_came = 1;
            talk->press_is_pending = 0;
            return;
        }
        go_to_next_page_or_close(machine);
    }
}

void script_talk_step(struct script_machine *machine)
{
    struct script_talk *talk;
    const struct script_talk_page *page;

    talk = &machine->talk;
    if (talk->phase == SCRIPT_TALK_CLOSED) {
        return;
    }
    talk->timer = talk->timer + 1;
    switch (talk->phase) {
    case SCRIPT_TALK_OPENING:
        page = current_page(machine);
        if (page != NULL && page->face_fade_ticks == 0 && talk->timer == FACE_SOUND_AFTER_TICKS) {
            play_the_face_sound(machine, page);
        }
        if (talk->timer >= OPEN_DELAY_TICKS + SLIDE_TICKS && (page == NULL || talk->timer >= OPEN_DELAY_TICKS + page->face_fade_ticks)) {
            show_the_text_of_the_face(machine, page);
        }
        talk->press_is_pending = 0;
        break;
    case SCRIPT_TALK_FADING_THE_FACE:
        page = current_page(machine);
        if (talk->timer > page->face_fade_ticks) {
            show_the_text_of_the_face(machine, page);
        }
        talk->press_is_pending = 0;
        break;
    case SCRIPT_TALK_REVEALING:
        step_revealing(machine);
        break;
    case SCRIPT_TALK_WAITING:
        step_waiting(machine);
        break;
    case SCRIPT_TALK_SWITCHING_OUT:
        talk->press_is_pending = 0;
        if (talk->timer >= SLIDE_TICKS) {
            turn_to_the_next_page(talk);
            talk->phase = SCRIPT_TALK_OPENING;
            talk->timer = OPEN_DELAY_TICKS;
        }
        break;
    default:
        talk->press_is_pending = 0;
        break;
    }
    report(machine);
}

void script_talk_note_press(struct script_machine *machine)
{
    if (machine->talk.phase != SCRIPT_TALK_CLOSED) {
        machine->talk.press_is_pending = 1;
    }
}

void script_talk_note_forward(struct script_machine *machine)
{
    machine->talk.forward_is_pending = 1;
}

void script_talk_close_when_due(struct script_machine *machine)
{
    struct script_talk *talk;

    talk = &machine->talk;
    if (machine->talk_close_at != (long long)machine->tick) {
        return;
    }
    if (talk->message != NULL && !talk->close_was_asked_for && talk->page_index + 1 < talk->message->page_count && machine->outputs->marked != NULL) {
        machine->outputs->marked("talk_closed_early", talk->message->label);
    }
    machine->talk_close_at = NO_CLOSE_IS_DUE;
    talk->phase = SCRIPT_TALK_CLOSED;
    talk->message = NULL;
    machine->talk_is_open = 0;
    if (!machine->soul_state_keeps_pause) {
        machine->pause_bit = 0;
    }
    report(machine);
}

int script_talk_wants_a_press(const struct script_machine *machine)
{
    const struct script_talk_page *page;

    page = current_page(machine);
    return page == NULL || a_press_turns_the_page(&machine->talk, page) || page->ending == SCRIPT_TALK_ENDS_AFTER_HOLD || machine->talk.phase != SCRIPT_TALK_WAITING;
}

//* native op 0x39 waits for as long as the message object exists, func_02011254
int script_talk_holds_the_script(const struct script_machine *machine)
{
    return machine->talk_is_open;
}

void script_talk_close_now(struct script_machine *machine)
{
    machine->talk.close_was_asked_for = 1;
    machine->talk_close_at = (long long)machine->tick + 1;
}

int script_talk_book_balloon_sound(const struct script_talk_book *book, const char *script, const char *label)
{
    char own_label[ASSET_NAME_MAX];
    int index;
    int kind;

    if (book == NULL || label == NULL) {
        return 0;
    }
    own_label[0] = '\0';
    if (script != NULL) {
        text_own_label(script, label, own_label, sizeof(own_label));
    }
    kind = 0;
    for (index = 0; index < book->balloon_sound_count; index++) {
        if (strcmp(book->balloon_sounds[index].label, own_label) == 0) {
            return book->balloon_sounds[index].kind;
        }
        if (strcmp(book->balloon_sounds[index].label, label) == 0) {
            kind = book->balloon_sounds[index].kind;
        }
    }
    return kind;
}
