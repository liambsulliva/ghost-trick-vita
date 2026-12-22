#ifndef SCRIPT_OUTPUTS_H
#define SCRIPT_OUTPUTS_H

#include "phone_split.h"
#include "script_choice.h"
#include "script_narration.h"
#include "script_talk.h"
#include "soul_chain.h"

#define SCRIPT_OPERAND_MAX 18
#define SCRIPT_WHITE_FILTER_EFFECT 14

struct script_fetch {
    unsigned int tick;
    const char *vm_kind;
    const char *file_name;
    const char *object_name;
    unsigned int offset;
    unsigned int op;
    unsigned int words[SCRIPT_OPERAND_MAX];
    int word_count;
    int condition;
};

struct script_ghost_flame {
    int ghost;
    int is_shown;
    int is_active;
    int is_dim;
    int is_in_front;
    float x;
    float y;
};

struct script_actor_view {
    const char *name;
    const char *file_name;
    unsigned int table_offset;
    int frame_word_index;
    int ticks_into_frame;
    int x;
    int y;
    int level;
    int creation_index;
    int is_visible;
    int is_flipped;
    unsigned int class_id;
    int has_core;
    int core_x;
    int core_y;
    int color_level;
    int color_filter;
    int keeps_its_colors;
    int ghost_copy_level;
};

enum script_soul_motion {
    SCRIPT_SOUL_RESTING,
    SCRIPT_SOUL_BEAM,
    SCRIPT_SOUL_LIGHTNING
};

#define SCRIPT_BALLOON_KIND_TAP_MARKS 100
#define SCRIPT_BALLOON_KIND_TAP_DOTS 101
#define SCRIPT_BALLOON_KIND_TAP_HINT 102

enum script_pill_id {
    SCRIPT_PILL_GHOST,
    SCRIPT_PILL_HOURGLASS,
    SCRIPT_PILL_BACK,
    SCRIPT_PILL_NOTEBOOK,
    SCRIPT_PILL_TRICK,
    SCRIPT_PILL_JOWD,
    SCRIPT_PILL_MISSILE,
    SCRIPT_PILL_CICEL,
    SCRIPT_PILL_EXCHANGE,
    SCRIPT_PILL_UNLOCK,
    SCRIPT_PILL_COUNT
};

#define SCRIPT_TAP_BALLOON_FLIGHT_TICKS 50
#define SCRIPT_TAP_BALLOON_CLOSE_TICKS 21

enum script_tap_balloon_entry {
    SCRIPT_TAP_BALLOON_HIDDEN,
    SCRIPT_TAP_BALLOON_OPENS,
    SCRIPT_TAP_BALLOON_COMES_BACK,
    SCRIPT_TAP_BALLOON_FLIES_FROM_THE_PILL,
    SCRIPT_TAP_BALLOON_FLIES_FROM_THE_CORE
};

struct script_tap_balloon_look {
    enum script_tap_balloon_entry entry;
    int was_heard;
    int is_out_of_reach;
    float core_x;
    float core_y;
};

struct script_pill_view {
    int is_on_screen;
    int slide_step;
    int is_pressed;
    int is_missiles;
};

#define SCRIPT_PHONE_BOOK_MOST 24

enum script_question_kind {
    SCRIPT_QUESTION_ROLLBACK,
    SCRIPT_QUESTION_KIND_COUNT
};

enum script_question_option {
    SCRIPT_QUESTION_OPTION_YES,
    SCRIPT_QUESTION_OPTION_NO
};

//* the ages count the ticks since a part of the phone wheel began to move, as phone_book_wheel.h reads them
struct script_phone_wheel_view {
    int enter_age;
    int leave_age;
    int leave_speed;
    int bar_age;
    int bar_leave_age;
    int arrow_age;
    int flip_age;
    int flip_is_rename;
    int scroll_steps;
    int scroll_age;
    int dial_steps;
    int dial_last_step;
    int frame_is_hidden;
    int is_touched;
    int here;
    int dark_ticks;
};

struct script_hud_view {
    int side_is_on;
    int side_hourglass_is_out;
    int fate_level;
    int world_is_running;
    int is_hidden_for_movie;
    int a_call_splits_the_screen;
    int movie_can_be_skipped;
    int narration_arrow_is_on;
    int soul_view_is_on;
    int picture_is_hidden;
    int tap_balloons_are_live;
    int pause_is_offered;
    int swirl_is_on;
    int active_ghost;
    int rewind_select_ticks;
    int rewind_press_ticks;
    int question_is_up;
    enum script_question_kind question_kind;
    int question_cursor;
    int pulse_ticks;
    struct script_pill_view pills[SCRIPT_PILL_COUNT];
    int phone_book_is_up;
    int phone_book_is_traced;
    int phone_book_offers_stay;
    int phone_book_shows_new_number;
    int phone_book_is_update;
    int phone_book_next_level;
    int phone_book_count;
    int phone_book_cursor;
    int phone_book_places[SCRIPT_PHONE_BOOK_MOST];
    int phone_book_note_levels[SCRIPT_PHONE_BOOK_MOST];
    struct script_phone_wheel_view phone_wheel;
    struct script_choice_view choice;
};

struct script_hint_view {
    int bubble_is_up;
    int bubble_tap_group;
    float bubble_x;
    float bubble_y;
    const char *flash_object;
    float flash_alpha;
    int pulse_is_on;
    float pulse_x;
    float pulse_y;
    float pulse_level;
};

#define SCRIPT_SOUND_VOLUME_FULL 256

struct script_sound_start {
    int kind;
    const char *tag;
    int volume;
    int pan;
    int fade_in_ticks;
};

#define SCRIPT_MUSIC_VOLUME_FULL 256

enum script_core_color {
    SCRIPT_CORE_PLAIN,
    SCRIPT_CORE_CORPSE,
    SCRIPT_CORE_DEAD_TALK
};

enum script_soul_look {
    SCRIPT_SOUL_LOOK_PLAIN,
    SCRIPT_SOUL_LOOK_ACTIVE,
    SCRIPT_SOUL_LOOK_LINKED
};

struct script_exchange_ring {
    float x;
    float y;
    float radius;
    float alpha;
};

//* places and radii are in DS pixels, and end 0 is the core the strands leave
struct script_exchange_picture {
    int strands_are_out;
    int cores_glow;
    int rings_are_out;
    float x[2];
    float y[2];
    struct script_exchange_ring rings[2];
};

//* what a spawn gives to its own effect only, when others with the same name are still alive
struct script_effect_setup {
    float degrees;
    int is_mirrored;
    int level;
    int is_flipped;
    float scale_x;
    float scale_y;
    int runs_in_a_halted_world;
};

struct script_outputs {
    void (*fetched)(const struct script_fetch *fetch);
    void (*stage_cleared)(void);
    void (*scene_change_was_forced)(void);
    void (*room_loaded)(int room, int camera_x, int camera_y);
    void (*camera_cut)(int x, int y);
    void (*camera_moved)(int x, int y);
    void (*camera_shaken)(int x, int y);
    void (*world_origin_changed)(int x, int y);
    void (*ui_clip_started)(const char *name, int level_from, int level_to);
    void (*death_card_line_changed)(int place, int clock);
    void (*hud_changed)(const struct script_hud_view *view);
    void (*screen_filter_changed)(int mode);
    void (*mask_fade_color_changed)(int is_white);
    void (*actor_changed)(const struct script_actor_view *actor);
    void (*brightness_changed)(int signed_level);
    void (*white_wipe_changed)(float size, float alpha);
    void (*background_color_level_changed)(int level);
    void (*background_loop_moved)(int position);
    void (*mask_fade_changed)(int is_alive, int alpha);
    void (*beam_created)(const char *name, float apex_x, float apex_y, float base_x, float base_y, float half_width, float cover_alpha);
    void (*beam_pinned)(const char *name, int is_on_the_screen);
    void (*beam_layered)(const char *name, int layer);
    void (*beam_width_ramped)(const char *name, float half_width, int ticks);
    void (*beam_cover_ramped)(const char *name, float cover_alpha, int ticks);
    void (*beam_base_ramped)(const char *name, float base_x, float base_y, int ticks);
    void (*beam_apex_ramped)(const char *name, float apex_x, float apex_y, int ticks);
    void (*beam_deleted)(const char *name);
    void (*iris_created)(const char *name, float x, float y, float radius, float alpha, int shows_in_the_ghost_view);
    void (*iris_radius_ramped)(const char *name, float radius, int ticks);
    void (*iris_alpha_ramped)(const char *name, float alpha, int ticks);
    void (*iris_moved)(const char *name, float x, float y, int ticks);
    void (*iris_placed)(const char *name, float x, float y);
    void (*iris_pinned)(const char *name, int is_on_the_screen);
    void (*iris_deleted)(const char *name);
    void (*effect_spawned)(int id, const char *name, float x, float y);
    void (*narration_changed)(const char *label, enum script_narration_event event, int group);
    void (*balloon_opened)(int slot, const char *label, int kind, float anchor_x, float anchor_y);
    void (*balloon_moved)(int slot, float anchor_x, float anchor_y);
    void (*balloon_closed)(int slot);
    void (*balloon_shaken)(int slot, int strength, int ticks);
    void (*tap_balloon_look)(int slot, const struct script_tap_balloon_look *look);
    int (*tap_balloon_can_be_seen)(float anchor_x, float anchor_y);
    void (*music_prepared)(int id);
    void (*music_started)(int id);
    void (*music_started_at)(int id, int volume, int fade_in_ticks);
    void (*music_stopped)(int fade_ticks);
    void (*sound_played)(int kind);
    unsigned int (*sound_started)(const struct script_sound_start *start);
    void (*sound_placed)(unsigned int id, int volume, int pan);
    void (*sound_muted)(unsigned int id, int is_muted);
    int (*sound_is_live)(unsigned int id);
    void (*sounds_stopped)(int fade_ticks);
    void (*named_sounds_stopped)(const char *tag, int fade_ticks);
    void (*sound_kind_stopped)(int kind);
    void (*music_volume_changed)(int volume, int ticks);
    void (*ghost_changed)(int ghost);
    void (*soul_vision_changed)(int is_on, int with_effect);
    void (*soul_line_shown)(int is_shown);
    void (*phone_view_ended)(void);
    void (*soul_chain_moved)(const struct soul_chain *chain, int is_out);
    void (*soul_exchange_changed)(const struct script_exchange_picture *picture);
    void (*soul_cursor_moved)(int is_shown, float x, float y, float from_x, float from_y, int motion);
    void (*soul_flame_changed)(const struct script_ghost_flame *flame);
    void (*soul_core_marked)(int object_index, int slot, float x, float y, enum script_core_color color, float opacity);
    void (*soul_start_pulsed)(float x, float y, float opacity);
    void (*soul_object_outlined)(const char *object_name);
    int (*ds_art_is_on)(void);
    void (*soul_mark_changed)(int is_shown, int core_info, int age_ticks, float x, float y);
    void (*soul_object_styled)(const char *object_name, unsigned int class_id, int has_core, enum script_soul_look look, int is_dead, int is_scripted_view);
    void (*soul_flash_changed)(float alpha);
    void (*film_frame_changed)(int is_on, int with_slide);
    void (*film_scroll_paused)(int is_paused);
    void (*screen_still_changed)(int is_on, int follows_shake);
    void (*screen_still_faded)(float alpha);
    void (*swirl_changed)(int is_on);
    void (*swirl_effect_played)(int is_on);
    void (*swirl_blacked_out)(void);
    void (*movie_started)(const char *name);
    void (*movie_skipped)(void);
    int (*movie_of_class_started)(unsigned int class_id);
    void (*soul_sparks_changed)(int elapsed_ticks, float x, float y);
    void (*marked)(const char *what, const char *name);
    void (*talk_changed)(const struct script_talk_view *view);
    void (*talk_window_shaken)(int x, int y);
    void (*talk_plate_changed)(int is_up, float white);
    void (*phone_split_spawned)(int id, const char *name, const struct phone_split_request *request);
    void (*effect_deleted)(const char *name);
    void (*effect_signalled)(const char *name);
    void (*effect_moved)(const char *name, float x, float y, float aim_degrees);
    void (*effect_set_up)(const char *name, const struct script_effect_setup *setup);
    void (*effect_turned)(const char *name, float degrees, int is_mirrored);
    void (*effect_placed)(const char *name, float x, float y);
    void (*effect_seeked)(const char *name, int ticks);
    void (*effect_scaled)(const char *name, float scale_x, float scale_y);
    void (*effect_scale_ramp_started)(const char *name, int ticks, float scale_x, float scale_y);
    void (*effect_status_set)(const char *name, int status);
    void (*effect_color_level_changed)(const char *name, int level);
    void (*effect_fade_out_started)(const char *name, int ticks);
    void (*effect_stepping_changed)(const char *name, int is_stopped);
    void (*staff_roll_changed)(int is_drawn, int page, int screen_count, float scroll);
    void (*hint_changed)(const struct script_hint_view *view);
    void (*free_unit_changed)(int index, int in_use, unsigned int class_id, float x, float y, float depth);
};

#endif
