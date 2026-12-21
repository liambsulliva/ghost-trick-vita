#ifndef SCRIPT_TALK_H
#define SCRIPT_TALK_H

#include "asset_name.h"
#include "script_narration.h"

#define SCRIPT_TALK_MESSAGE_MAX 4096
#define SCRIPT_TALK_PAGE_MAX 16384
#define SCRIPT_TALK_LINE_MAX 32768
#define SCRIPT_TALK_TEXT_MAX 2000000
#define SCRIPT_TALK_GLYPH_MAX 4096
#define SCRIPT_TALK_CUE_MAX 8192
#define SCRIPT_TALK_BALLOON_SOUND_MAX 512
#define SCRIPT_TALK_COLOR_COUNT 8
#define SCRIPT_TALK_COLOR_SHIFT 13
#define SCRIPT_TALK_GLYPH_ID_MASK 0x1fffu

enum script_talk_ending {
    SCRIPT_TALK_ENDS_ON_PRESS,
    SCRIPT_TALK_ENDS_ON_FORWARD_THEN_NEXT,
    SCRIPT_TALK_ENDS_ON_FORWARD_THEN_CLOSE,
    SCRIPT_TALK_ENDS_AFTER_HOLD,
    SCRIPT_TALK_ENDS_BY_ITSELF,
    SCRIPT_TALK_ENDS_ON_FORWARD_THEN_PRESS
};

enum script_talk_phase {
    SCRIPT_TALK_CLOSED,
    SCRIPT_TALK_OPENING,
    SCRIPT_TALK_REVEALING,
    SCRIPT_TALK_WAITING,
    SCRIPT_TALK_SWITCHING_OUT,
    SCRIPT_TALK_CLOSING,
    SCRIPT_TALK_FADING_THE_FACE
};

struct script_talk_glyph {
    short atlas_x;
    short atlas_y;
    short width;
    short height;
    short left;
    short top;
    short advance;
};

struct script_talk_line {
    short x;
    short y;
    unsigned short glyph_count;
    int first_text;
};

enum script_talk_cue_effect {
    SCRIPT_TALK_CUE_ONLY_WAITS,
    SCRIPT_TALK_CUE_FLASHES,
    SCRIPT_TALK_CUE_FADES_THE_TEXT_AWAY,
    SCRIPT_TALK_CUE_PLAYS_A_SOUND,
    SCRIPT_TALK_CUE_STOPS_A_SOUND,
    SCRIPT_TALK_CUE_STARTS_MUSIC,
    SCRIPT_TALK_CUE_CHANGES_THE_MUSIC_VOLUME,
    SCRIPT_TALK_CUE_STOPS_THE_MUSIC,
    SCRIPT_TALK_CUE_NAMES_THE_PAGE_SOUND
};

struct script_talk_cue {
    int glyph;
    int wait_ticks;
    int effect;
    int value;
    int volume;
    int ticks;
};

struct script_talk_balloon_sound {
    char label[SCRIPT_CUE_LABEL_MAX];
    int kind;
};

enum script_talk_pace {
    SCRIPT_TALK_TYPES,
    SCRIPT_TALK_IS_A_PICTURE,
    SCRIPT_TALK_HAS_NO_DELAY
};

struct script_talk_page {
    char face_texture[ASSET_NAME_MAX];
    int has_face;
    int face_is_flipped;
    int is_top_box;
    int face_fade_ticks;
    int face_sound;
    int reveal_is_fade;
    int flashes;
    int quake_level;
    int quake_frames;
    int quake_moves_the_window;
    int white_to_black_frames;
    int pace;
    int more_pauses_after;
    int hidden_cues;
    int first_cue;
    int cue_count;
    enum script_talk_ending ending;
    int first_line;
    int line_count;
    int glyph_count;
};

struct script_talk_message {
    char label[SCRIPT_CUE_LABEL_MAX];
    int first_page;
    int page_count;
};

struct script_talk_book {
    char font_texture[ASSET_NAME_MAX];
    struct script_talk_glyph glyphs[SCRIPT_TALK_GLYPH_MAX];
    struct script_talk_message messages[SCRIPT_TALK_MESSAGE_MAX];
    struct script_talk_page pages[SCRIPT_TALK_PAGE_MAX];
    struct script_talk_line lines[SCRIPT_TALK_LINE_MAX];
    struct script_talk_cue cues[SCRIPT_TALK_CUE_MAX];
    struct script_talk_balloon_sound balloon_sounds[SCRIPT_TALK_BALLOON_SOUND_MAX];
    int balloon_sound_count;
    unsigned short text[SCRIPT_TALK_TEXT_MAX];
    int glyph_count;
    int message_count;
    int page_count;
    int line_count;
    int text_count;
    int cue_count;
    float ink_middle;
};

enum script_text_speed {
    SCRIPT_TEXT_NORMAL,
    SCRIPT_TEXT_SLOW,
    SCRIPT_TEXT_FAST
};

struct script_talk {
    enum script_talk_phase phase;
    int reveal_halves;
    const struct script_talk_message *message;
    int page_index;
    int timer;
    int glyphs_shown;
    int fade_ticks;
    int press_is_pending;
    int forward_is_pending;
    int close_is_scheduled;
    int close_was_asked_for;
    int more_pauses_after_done;
    int forward_came;
    int cue_index;
    int cue_ticks;
    int text_is_gone;
    int page_sound;
    int leaves_the_mark_on;
};

struct script_talk_view {
    const struct script_talk_book *book;
    const struct script_talk_page *page;
    float slide;
    float face_alpha;
    float text_alpha;
    int glyphs_shown;
    int cursor_is_on;
    int box_is_hidden;
};

int script_talk_book_parse(const char *text, unsigned int text_size, struct script_talk_book *book);
const struct script_talk_message *script_talk_book_find(const struct script_talk_book *book, const char *label);
int script_talk_book_balloon_sound(const struct script_talk_book *book, const char *script, const char *label);
const struct script_talk_message *script_talk_book_find_for(const struct script_talk_book *book, const char *script, const char *label);

#endif
