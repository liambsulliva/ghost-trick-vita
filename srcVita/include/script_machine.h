#ifndef SCRIPT_MACHINE_H
#define SCRIPT_MACHINE_H

#define SCRIPT_TITLE_SCENE "GOTO TITLE"
#define SCRIPT_GAME_TITLE_SCENE "GOTO GAMETITLE"
#define SCRIPT_MOVIE_CLASS_ROLLBACK 0x5d6fc538u
#define SCRIPT_MOVIE_CLASS_ROLLBACK_SHORT 0x034157e8u
#define SCRIPT_MOVIE_CLASS_ROLLBACK_FINAL 0x17ab4d1au

#include "script_choice.h"
#include "script_file.h"
#include "script_flags.h"
#include "script_narration.h"
#include "script_opcodes.h"
#include "script_outputs.h"
#include "script_phone_book.h"
#include "script_route.h"
#include "script_staff_roll.h"
#include "script_talk.h"
#include "soul_chain.h"
#include "ui_clips.h"

#define SCRIPT_NO_OBJECT (-1)
#define SCRIPT_COLOR_LEVEL_NORMAL 256
#define SCRIPT_COLOR_FILTER_NONE 0
#define SCRIPT_COLOR_FILTER_ALARM 9
#define SCRIPT_FLAG_CHECKPOINT_IS_NOT_OFFERED 0x1009u
#define SCRIPT_FLAG_CHECKPOINT_OUTLIVES_THE_SCENE 0x100au
#define SCRIPT_NOTE_LIST_COUNT 3
#define SCRIPT_NOTE_ID_COUNT 64
#define SCRIPT_SOURCE_MAX 256
#define SCRIPT_SOURCE_NAME_MAX 96
#define SCRIPT_OBJECT_MAX 128
#define SCRIPT_HANDLER_MAX 96
#define SCRIPT_MESSAGE_MAX 16
#define SCRIPT_GAMEAPP_MAX 32
#define SCRIPT_BALLOON_MAX 8
#define SCRIPT_TAP_BALLOON_SLOTS 2
#define SCRIPT_NO_TAP_GROUP 0
#define SCRIPT_BALLOON_ON_OWNER 0
#define SCRIPT_BALLOON_AT_WORLD_POINT 1
#define SCRIPT_BALLOON_AT_SCREEN_POINT 2
#define SCRIPT_FADE_MAX 8
#define SCRIPT_RECENT_FETCH_MAX 64
#define SCRIPT_RUN_STEP_MAX 4096
#define SCRIPT_TICK_PHASE_COUNT 4
#define SCRIPT_TICK_PHASE_RUNNER 0
#define SCRIPT_TICK_PHASE_OBJECTS 1
#define SCRIPT_TICK_PHASE_MOTION 2
#define SCRIPT_TICK_PHASE_REST 3
#define SCRIPT_ACTOR_POINT_MAX 4
#define SCRIPT_GHOST_CICEL 0
#define SCRIPT_GHOST_MISSILE 1
#define SCRIPT_GHOST_BOSS 2
#define SCRIPT_MODE_LOADING 1
#define SCRIPT_MODE_DEMO 2
#define SCRIPT_MODE_NORMAL 3
#define SCRIPT_MODE_NARRATION 0x12
#define SCRIPT_MODE_STAFF_ROLL 0x17
#define SCRIPT_PILL_SLIDE_STEPS 8
#define SCRIPT_PILL_PRESS_TICKS 12
#define SCRIPT_REWIND_SLIDE_TICKS 20
#define SCRIPT_GHOST_COUNT 3
#define SCRIPT_CICEL_REACH_DS_PIXELS 48.0f
#define SCRIPT_MISSILE_REACH_DS_PIXELS 112.0f
#define SCRIPT_BOSS_REACH_DS_PIXELS 48.0f
#define SCRIPT_LONG_HAND_REACH_DS_PIXELS 168.0f
#define SCRIPT_ACTOR_COUNTER_COUNT 5
#define SCRIPT_NO_SELECTION -1
#define SCRIPT_FREE_UNIT_MAX 16
#define SCRIPT_NOTED_OP_BYTES ((SCRIPT_OPCODE_COUNT / 8) + 1)
#define SCRIPT_NOTED_PROBLEM_BYTES 1024
#define SCRIPT_CALL_DEPTH_MAX 4
#define SCRIPT_ROOM_ID_MAX 256
#define SCRIPT_CAMERA_BAND_MAX 4
#define SCRIPT_CORE_SLOT_COUNT 2
#define SCRIPT_TAP_GROUP_LEFT 1
#define SCRIPT_TAP_GROUP_RIGHT 2

enum script_vm_kind {
    SCRIPT_VM_RUNNER,
    SCRIPT_VM_MAIN,
    SCRIPT_VM_SCANNER,
    SCRIPT_VM_HANDLER
};

enum script_step_result {
    SCRIPT_STEP_NEXT,
    SCRIPT_STEP_NEXT_THEN_YIELD,
    SCRIPT_STEP_MOVED,
    SCRIPT_STEP_MOVED_THEN_YIELD
};

struct script_source {
    char name[SCRIPT_SOURCE_NAME_MAX];
    struct script_file file;
    const struct script_cue_list *cues;
};

struct script_object;

struct script_vm {
    enum script_vm_kind kind;
    const struct script_source *source;
    struct script_object *owner;
    unsigned int pc;
    unsigned int start_pc;
    unsigned int wait_ticks;
    int condition;
    int pause_class;
    int asked_to_run_free;
    int selected_object;
    int holds_free_unit;
    int free_unit;
    int has_ended;
    int exit_is_requested;
    int reg_a;
    int call_depth;
    unsigned int call_stack[SCRIPT_CALL_DEPTH_MAX];
};

struct script_handler {
    struct script_vm vm;
    const char *verb;
    const char *arg;
    int is_busy;
    unsigned int first_pc;
};

struct script_message {
    const char *verb;
    const char *arg;
};

#define SCRIPT_GHOST_COPY_LEVEL_FULL 31

struct script_ghost_copy {
    int exists;
    int is_gone;
    int level;
    int was_visible;
    int is_fading_in;
    int fade_in_ticks;
    int hold_ticks;
    int fall_ticks;
    int vanishes;
    int vanish_ticks;
    int held_the_soul;
};

struct script_actor {
    int exists;
    int creation_index;
    int x;
    int y;
    int points[SCRIPT_ACTOR_POINT_MAX][2];
    unsigned char counters[SCRIPT_ACTOR_COUNTER_COUNT];
    int level;
    int is_visible;
    int color_level;
    int color_filter;
    int palette_override;
    int keeps_its_colors;
    int is_flipped;
    int stepping_is_stopped;
    int speed_shift;
    int shape;
    int ring_kind;
    int is_frozen_and_hidden;
    int is_hard_hidden;
    int disabled_cores;
    int has_lost_its_core_color;
    int busy_cores;
    int core_infos[SCRIPT_CORE_SLOT_COUNT];
    int loop_carry_x;
    int loop_carry_y;
    int is_after_loop;
    int has_queued_table;
    unsigned int queued_table_word;
    unsigned int queued_table_offset;
    int queued_keeps_point_zero;
    int has_table;
    unsigned int table_word;
    unsigned int table_start_word;
    unsigned int table_offset;
    const struct script_source *table_source;
    int frame_word_index;
    int frame_number;
    int frame_hold_ticks;
    int ticks_left;
    int counts_loops;
    int loops_left;
    int motion_is_done;
    int starts_at_frame;
    int start_frame;
    int resumes_after_box;
    unsigned int resume_word;
    int point_zero_waits_for_box;
    unsigned int waiting_point_zero_word;
    unsigned int class_id;
    int has_core;
    int core_x;
    int core_y;
    int has_second_core;
    int second_core_x;
    int second_core_y;
    int place_is_pending;
    int place_x;
    int place_y;
    int place_point;
    int shift_is_pending;
    int shift_x;
    int shift_y;
    int dock_is_pending;
    int dock_target;
    int dock_target_point;
    int dock_own_point;
    int keeps_following;
    struct script_ghost_copy ghost_copy;
    struct script_actor_view last_view;
    int has_last_view;
};

struct script_object {
    const char *name;
    const char *current_act;
    unsigned int act_began_tick;
    struct script_vm main_vm;
    struct script_vm scanner;
    struct script_handler handlers[SCRIPT_HANDLER_MAX];
    int handler_count;
    int idle_handler;
    int act_was_requested;
    struct script_message messages[SCRIPT_MESSAGE_MAX];
    int message_count;
    int is_sleeping;
    int is_dead;
    int is_deleted;
    struct script_actor actor;
};

struct script_free_unit {
    int in_use;
    int is_hidden;
    int scroll;
    int depth;
    struct script_actor actor;
};

#define SCRIPT_FADE_IN_KIND 0
#define SCRIPT_FADE_OUT_KIND 1
#define SCRIPT_FADE_FULL_SCALE 0x100

struct script_fade {
    int kind;
    int level;
    int step;
};

struct script_balloon {
    int in_use;
    int owner_object;
    const char *label;
    int kind;
    int timer;
    float offset_x;
    float offset_y;
    int placement;
    int open_is_pending;
    float reported_x;
    float reported_y;
    int tap_group;
    const char *tap_target;
    const char *tap_verb;
    const char *tap_arg;
    int tap_sets_a_flag;
    unsigned int tap_flag;
    int is_hidden;
    int reach_px;
    int is_out_of_reach;
    int tap_keeps_the_camera;
    int was_tapped;
    int closes_in_ticks;
    int has_a_heard_flag;
    unsigned int heard_flag;
    int was_heard;
    int waits_to_fly;
    int flies_from_the_core;
    int lands_in_ticks;
    int comes_back;
    int sound;
    int sound_in_ticks;
};

struct script_ending_picture {
    int is_shown;
    int id;
    int x_fixed;
    int y_fixed;
    int step_x_fixed;
    int step_y_fixed;
    int target_x_fixed;
    int target_y_fixed;
    int ticks_left;
};

struct script_room_bounds {
    int width;
    int height;
    int band_keys[SCRIPT_CAMERA_BAND_MAX];
    int band_values[SCRIPT_CAMERA_BAND_MAX];
    int band_count;
};

struct script_recent_fetch {
    unsigned int tick;
    unsigned int offset;
    unsigned int op;
    const char *object_name;
};

enum script_auto_play {
    SCRIPT_AUTO_OFF,
    SCRIPT_AUTO_FAST,
    SCRIPT_AUTO_PACED
};

enum script_question_answer {
    SCRIPT_QUESTION_ANSWER_NONE,
    SCRIPT_QUESTION_ANSWER_YES,
    SCRIPT_QUESTION_ANSWER_NO
};

struct script_timed_event {
    const char *target;
    const char *verb;
    const char *arg;
    long long at;
};

#define SCRIPT_ANCHORED_EFFECT_MAX 12
#define SCRIPT_LIGHT_MAX 16
#define SCRIPT_LIGHT_IN_THE_WORLD 0
#define SCRIPT_LIGHT_ON_THE_SCREEN 1
#define SCRIPT_LIGHT_ON_THE_SOUL_CORE 2
#define SCRIPT_LIGHT_NO_OWNER (-1)

struct script_light {
    const char *name;
    int place;
    int object_index;
    int node;
};

struct script_anchored_effect {
    const char *name;
    int object_index;
    int node;
    int aim_node;
    float offset_x;
    float offset_y;
    float own_degrees;
    int is_mirrored;
};

struct script_effect_hold {
    int node;
    int aim_node;
    float own_degrees;
    int is_mirrored;
};

struct script_pill {
    int state;
    int step;
    int press_ticks;
    int hold_ticks;
    int is_missiles;
};

enum script_exchange_phase {
    SCRIPT_EXCHANGE_OFF,
    SCRIPT_EXCHANGE_LINKED,
    SCRIPT_EXCHANGE_PRESSED,
    SCRIPT_EXCHANGE_ASKED,
    SCRIPT_EXCHANGE_SETTLING
};

struct script_exchange {
    enum script_exchange_phase phase;
    int ticks;
    int root_object;
    int root_slot;
    int target_object;
    int target_slot;
    float swapped_root_x;
    float swapped_root_y;
    float swapped_target_x;
    float swapped_target_y;
    int scripts_answered;
    int swaps_done;
    int route_swaps_when_step_began;
    int tutorial_is_on;
    int tutorial_click_is_sent;
};

#define TICKS_BEFORE_A_LEFT_SCENE_GIVES_CONTROL_BACK 600
#define SCRIPT_WORDS_TRACKED 65536u

//* native keeps these in game+0xc and game+0x10, and func_0200fe74 leaves them alone when a script ends
struct script_ghost_rules {
    int hand_is_long[SCRIPT_GHOST_COUNT];
    int active_flame_is_off;
    int missile_flame_is_off;
    int boss_flame_is_off;
    int waiting_flames_are_bright;
    int boss_flame_is_bright;
    int cores_are_in_front;
};

struct script_soul {
    struct script_pill pills[SCRIPT_PILL_COUNT];
    unsigned int pills_registered;
    unsigned int pills_shown_by_effect;
    const char *pill_effect_names[SCRIPT_PILL_COUNT];
    int pill_slide_in_wait;
    unsigned int pill_pulse_ticks;
    int ghost_pill_is_held_out;
    int a_trick_is_playing_out;
    int demo_mode_was_on;
    int trick_pill_is_held_out;
    int touch_is_down;
    float touch_x;
    float touch_y;
    float camera_drag_x;
    float camera_drag_y;
    int free_camera_is_forbidden;
    int leaving_shows_the_mark;
    float camera_follow_x;
    int camera_follow_wait;
    int free_camera_moved_this_tick;
    int free_camera_holds;
    float free_camera_core_x;
    float free_camera_core_y;
    float camera_carry_x;
    float camera_carry_y;
    int camera_was_saved;
    int saved_camera_core;
    int saved_camera_x;
    int saved_camera_y;
    int rollback_is_on;
    int rollback_is_pending;
    int is_on;
    int player_opened_soul_view;
    int active_object;
    int active_slot;
    int active_ghost;
    int ghost_core_objects[SCRIPT_GHOST_COUNT];
    int ghost_core_slots[SCRIPT_GHOST_COUNT];
    int view_objects_are_colored;
    int character_button_is_pending;
    int trick_is_on;
    int input_is_off;
    int camera_is_locked;
    int camera_tutorial_is_on;
    int tutorial_mode;
    int tutorial_click_was_sent;
    int tutorial_holds_input;
    int view_is_a_tutorial;
    int ghost_is_pending;
    int trick_waits_for_the_leave;
    int tap_group_is_pending;
    int direction_x;
    int direction_y;
    float held_x;
    float held_y;
    float view_pan_x;
    float view_pan_y;
    int view_was_panned;
    long long start_message_at;
    long long final_message_at;
    long long leap_spokes_at;
    long long leap_swirl_at;
    long long leap_message_at;
    int view_change_ticks_left;
    int is_leaving_view;
    int next_leaving_is_quiet;
    int tip_is_out;
    float tip_x;
    float tip_y;
    int route_step;
    const char *route_script;
    unsigned int route_ready_at;
    unsigned int route_step_began_at;
    unsigned int route_talk_ticks;
    int route_action_has_begun;
    int route_acted_step;
    unsigned int route_action_began_at;
    unsigned int route_last_action_tick;
    int tricks_fired;
    int tricks_refused;
    int route_tricks_when_step_began;
    int route_aimed_node;
    int presses_taken;
    int taps_taken;
    int character_presses_taken;
    int route_presses_when_step_began;
    int route_taps_when_step_began;
    int route_character_presses_when_step_began;
    int route_picks_when_step_began;
    int route_phone_answers_when_step_began;
    struct soul_chain chain;
    int chain_needs_reset;
    int chain_pick_object;
    int outlined_object;
    int chain_pick_slot;
    int chain_is_sent;
    int chain_sent_object;
    int chain_sent_slot;
    int touch_drags_the_tip;
    int drag_carries_on;
    float pen_x;
    float pen_y;
    int tip_input_is_held;
    int mark_age_ticks;
    int rewind_select_ticks;
    int rewind_press_ticks;
    int flash_ticks_left;
    int sparks_elapsed_ticks;
    int dead_light_ticks_left;
    int drag_ticks_left;
    int drag_object;
    int drag_slot;
    int camera_follow_is_off;
    int view_demo_is_on;
    int the_view_returned_to_demo;
    int ticks_left_without_a_script;
    int view_was_entered_with_effect;
    int view_follow_is_off;
    int view_keeps_the_camera;
    int view_back_is_offered;
    int back_is_held_off;
    int cancel_is_offered;
    int cancel_was_pressed;
    int action_is_due_in;
    int action_object;
    int action_slot;
    int countdown_is_running;
    int countdown_step;
    int countdown_ticks;
    int dead_talk_is_on;
    int dead_talk_object;
    int reached_object;
    int reached_slot;
    int corpse_object;
    int corpse_slot;
    int leap_holds_the_world;
    int drag_is_a_reach;
    int sparks_object;
    int sparks_slot;
    int question_is_open;
    enum script_question_kind question_kind;
    int question_cursor;
    int question_answer_is_pending;
    enum script_question_answer question_answer;
    int dead_talks_begun_by_a_reach;
    int heard_object;
    int heard_from_object;
    int heard_as_ghost;
    int route_dead_talks_when_step_began;
    int dead_core_holds_the_tip;
    struct script_timed_event phone_event;
    char phone_split_name[SCRIPT_SOURCE_NAME_MAX];
    struct script_timed_event time_jump_event;
    struct script_timed_event cancel_event;
    int time_jump_holds_the_room;
    int time_leap_is_final;
    char white_wipe_name[SCRIPT_SOURCE_NAME_MAX];
    int white_wipe_ticks;
    int white_wipe_out_ticks;
    int white_wipe_is_held;
    int white_wipe_is_filter;
    int white_wipe_leave_ticks;
    int white_wipe_grey_delay_ticks;
    float white_wipe_x;
    float white_wipe_size;
    float white_wipe_alpha;
    struct script_exchange exchange;
};

enum script_hint_phase {
    SCRIPT_HINT_WAITING,
    SCRIPT_HINT_OFFERED,
    SCRIPT_HINT_PANNING_OUT,
    SCRIPT_HINT_HOLDING,
    SCRIPT_HINT_PANNING_BACK,
    SCRIPT_HINT_SHOWN,
    SCRIPT_HINT_SPENT
};

struct script_hints {
    int delay_ticks;
    const char *script;
    int next_step;
    int stuck_ticks;
    enum script_hint_phase phase;
    int was_used;
    int tap_group;
    int tap_is_pending;
    int target_step;
    int target_object;
    int target_slot;
    int phase_ticks;
    int pan_ticks;
    int flash_clock;
    int pulse_clock;
    int home_camera_x;
    int home_camera_y;
    int goal_camera_x;
    int goal_camera_y;
};

#define COUNTDOWN_KEPT_ACROSS_A_SCRIPT_CHANGE_FLAG 0x1008u

#define SCRIPT_SOUND_MAX 16

struct script_sound {
    unsigned int id;
    const struct script_actor *actor;
    int node;
    int x;
    int y;
    int volume;
    int pan;
    int ticks_until_placed;
    int is_in_the_world;
    int is_muted;
    int stays_in_a_halted_world;
};

struct script_machine {
    const struct script_outputs *outputs;
    enum script_timing timing;
    const char *stop_act;
    struct script_source sources[SCRIPT_SOURCE_MAX];
    int source_count;
    unsigned int tick;
    int is_finished;
    int stop_is_requested;
    struct script_recent_fetch recent_fetches[SCRIPT_RECENT_FETCH_MAX];
    unsigned int fetch_total;
    struct script_flags flags;
    int pause_bit;
    int record_is_wanted;
    int title_is_wanted;
    int mode_byte;
    int film_frame_is_on;
    int swirl_is_on;
    int swirl_is_black;
    int new_art_keeps_its_colors;
    int talk_is_open;
    struct script_choice choice;
    int has_runner;
    struct script_vm runner;
    struct script_object objects[SCRIPT_OBJECT_MAX];
    int object_count;
    struct script_free_unit free_units[SCRIPT_FREE_UNIT_MAX];
    int actor_count;
    const char *gameapp_verbs[SCRIPT_GAMEAPP_MAX];
    const char *gameapp_args[SCRIPT_GAMEAPP_MAX];
    unsigned char words_run_since_the_view[SCRIPT_WORDS_TRACKED / 8];
    int gameapp_count;
    int mode_a_script_asked_for;
    const char *pending_script;
    long long teardown_at;
    long long load_at;
    long long game_start_at;
    const char *pending_start_event;
    long long pause_clear_at;
    long long soul_vision_message_at;
    long long soul_sound_at;
    long long talk_close_at;
    struct script_talk talk;
    enum script_text_speed text_speed;
    const struct script_talk_book *talk_book;
    int soul_state_keeps_pause;
    int eyecatch_marks_the_core;
    int press_is_pending;
    struct script_soul soul;
    struct script_ghost_rules ghost_rules;
    const char *active_core_name;
    struct script_narration narration;
    int narration_started_this_tick;
    int narration_stops_the_world;
    struct script_fade fades[SCRIPT_FADE_MAX];
    int fade_count;
    int brightness;
    int background_color_level;
    int background_loops;
    int background_loop_position;
    int reported_brightness;
    int mask_fade_is_alive;
    int mask_fade_alpha;
    int mask_fade_fixed;
    int mask_fade_frames;
    int mask_fade_target;
    int mask_fade_step;
    int reported_mask_fade_is_alive;
    int reported_mask_fade_alpha;
    struct script_balloon balloons[SCRIPT_BALLOON_MAX];
    int balloons_stay_hidden;
    int music_id;
    struct script_sound sounds[SCRIPT_SOUND_MAX];
    int camera_x;
    int camera_y;
    int camera_band_keys[SCRIPT_CAMERA_BAND_MAX];
    int camera_band_values[SCRIPT_CAMERA_BAND_MAX];
    int camera_snap_is_off;
    int camera_follow_object;
    int world_origin_x;
    int world_origin_y;
    int room;
    int room_was_just_loaded;
    struct script_room_bounds room_bounds[SCRIPT_ROOM_ID_MAX];
    int pan_is_active;
    int pan_moves_during_the_pause;
    int pan_ticks_left;
    int pan_x_fixed;
    int pan_y_fixed;
    int pan_step_x_fixed;
    int pan_step_y_fixed;
    int pan_target_x;
    int pan_target_y;
    int pan_sends_hosei_end;
    const char *pan_end_arg;
    int camera_home_is_set;
    int camera_home_x;
    int camera_home_y;
    int script_saved_camera_x;
    int script_saved_camera_y;
    int shake_level;
    int shake_ticks_left;
    int shake_offset_x;
    int shake_offset_y;
    int shake_moves_the_window;
    int text_is_fast_forwarded;
    int talk_plate_is_up;
    int talk_plate_ticks_left;
    int talk_plate_frames;
    unsigned int shake_random;
    int chapter_mark;
    unsigned char note_levels[SCRIPT_NOTE_LIST_COUNT][SCRIPT_NOTE_ID_COUNT];
    int note_was_added;
    unsigned int new_places;
    unsigned char place_orders[SCRIPT_PHONE_BOOK_MOST];
    int time_jump_movie_ticks;
    int movie_ticks_left;
    unsigned int movie_class_id;
    struct script_vm *movie_vm;
    struct script_vm *skipped_movie_vm;
    struct script_staff_roll staff_roll;
    int mode_byte_under_the_staff_roll;
    int ending_mode_is_on;
    int main_picture_is_on_the_top_screen;
    struct script_ending_picture ending_picture;
    int phone_view_is_on;
    int phone_book_place;
    int phone_book_is_open;
    struct script_phone_book phone_book;
    int game_over_is_pending;
    unsigned int game_over_talk_ended_at;
    struct script_anchored_effect anchored_effects[SCRIPT_ANCHORED_EFFECT_MAX];
    struct script_light lights[SCRIPT_LIGHT_MAX];
    unsigned char noted_ops[SCRIPT_NOTED_OP_BYTES];
    unsigned char noted_problems[SCRIPT_NOTED_PROBLEM_BYTES];
    unsigned long long phase_us[SCRIPT_TICK_PHASE_COUNT];
    unsigned long long slowest_object_us;
    int slowest_object;
    int auto_press;
    int route_is_driving;
    int fate_level;
    int fate_level_the_banner_knows;
    int normal_play_was_left;
    int fate_previous_level;
    int death_card_place;
    int death_card_clock;
    int side_hourglass_is_out;
    int fate_section_was_on;
    int fate_section_is_only_for_a_call;
    int side_hourglass_leaves_with_the_scene;
    int rescue_ends_with_the_scene;
    int rescue_is_over;
    int eyecatch_ticks_left;
    int mode_before_eyecatch;
    int countdown_interval;
    const struct script_route *route;
    int screen_still_is_on;
    int screen_still_hold;
    int still_fade_total;
    int still_fade_left;
    const int *trickless_core_infos;
    const struct ui_clips *ui_clips;
    int trickless_core_info_count;
    const char *scene_name;
    int route_furthest_acted_step;
    int route_step_after_retry;
    int retries_of_the_scene;
    int scene_is_being_retried;
    int retry_waits_for_the_rewind;
    int retry_fades_in_from_black;
    char soul_core_kept_for_the_retry[SCRIPT_SOURCE_NAME_MAX];
    char scene_kept_for_the_retry[SCRIPT_SOURCE_NAME_MAX];
    char checkpoint_scene[SCRIPT_SOURCE_NAME_MAX];
    unsigned char checkpoint_game_flags[SCRIPT_GAME_FLAG_BANK_BYTES];
    int checkpoint_fate_level;
    struct script_ghost_rules checkpoint_ghost_rules;
    unsigned char game_flags_at_the_scene_start[SCRIPT_GAME_FLAG_BANK_BYTES];
    int fate_level_at_the_scene_start;
    int fate_previous_level_at_the_scene_start;
    int side_hourglass_was_out_at_the_scene_start;
    int scene_is_the_checkpoint;
    int soul_slot_kept_for_the_retry;
    int demo_soul_is_on;
    unsigned int random_state;
    struct script_hints hints;
};

void script_machine_init(struct script_machine *machine, const struct script_outputs *outputs, enum script_timing timing, const char *stop_act);
int script_machine_add_source(struct script_machine *machine, const char *name, unsigned char *data, unsigned int size, const struct script_cue_list *cues);
int script_machine_start(struct script_machine *machine, const char *name);
void script_machine_start_from_black(struct script_machine *machine);
void script_machine_tick(struct script_machine *machine);
void script_machine_set_swirl(struct script_machine *machine, int is_on);
void script_machine_ask_for_demo_mode(struct script_machine *machine);
void script_machine_black_out_the_swirl(struct script_machine *machine);
void script_machine_set_swirl_with_effect(struct script_machine *machine, int is_on, int with_effect);
int script_machine_picture_is_hidden(const struct script_machine *machine);
int script_machine_buttons_are_hidden(const struct script_machine *machine);

void script_machine_pan_camera_back_to(struct script_machine *machine, int x, int y);
int script_machine_pan_camera_home(struct script_machine *machine);
int script_machine_skip_movie(struct script_machine *machine);
void script_soul_movie_was_skipped(struct script_machine *machine);
int script_machine_checkpoint_is_offered(const struct script_machine *machine);
int script_machine_go_back_to_the_checkpoint(struct script_machine *machine);
void script_machine_pan_camera_to_balloon_owner(struct script_machine *machine, const struct script_object *owner);
#define SCRIPT_FIRST_CORE_NODE 10
#define PAUSE_CLASS_NORMAL 0
#define PAUSE_CLASS_ONE 1
#define PAUSE_CLASS_TALK 2
#define PAUSE_CLASS_FREE 3

void script_machine_node_position(const struct script_object *object, int node, float *x, float *y);
int script_machine_world_is_halted(const struct script_machine *machine);
int script_machine_vm_is_paused(const struct script_machine *machine, const struct script_vm *vm);
void script_machine_move_anchored_effects(struct script_machine *machine);
void script_machine_move_lights(struct script_machine *machine);
void script_machine_spawn_table_effect(struct script_machine *machine, struct script_object *object, int effect_id, float offset_x, float offset_y, const char *name, const struct script_effect_hold *hold);
float script_machine_turn_degrees(unsigned int word);
int script_machine_camera_band_snap(const struct script_machine *machine, int object_y);
void script_machine_note(struct script_machine *machine, const struct script_vm *vm, const char *reason, const char *detail);
void script_machine_update_camera(struct script_machine *machine);
const char *script_machine_string(struct script_machine *machine, const struct script_vm *vm, unsigned int string_offset);
int script_machine_index_of_object(const struct script_machine *machine, const char *name);
int script_machine_name_matches_target(const char *name, const char *target);
struct script_object *script_machine_find_object(struct script_machine *machine, const char *name);
struct script_object *script_machine_current_object(struct script_machine *machine, const struct script_vm *vm);
struct script_actor *script_machine_current_actor(struct script_machine *machine, const struct script_vm *vm);
void script_machine_send(struct script_machine *machine, const char *target, const char *verb, const char *arg);
int script_machine_handles(const struct script_machine *machine, const char *verb, const char *arg);
void script_machine_start_music(struct script_machine *machine, int id);
void script_machine_start_music_at(struct script_machine *machine, int id, int volume, int fade_in_ticks);
void script_machine_stop_music(struct script_machine *machine, int fade_ticks);
unsigned int script_machine_u32(const unsigned int *words, int first);

enum script_step_result script_ops_actor_run(struct script_machine *machine, struct script_vm *vm, unsigned int op, const unsigned int *words);
enum script_step_result script_ops_view_run(struct script_machine *machine, struct script_vm *vm, unsigned int op, const unsigned int *words);
enum script_step_result script_ops_media_run(struct script_machine *machine, struct script_vm *vm, unsigned int op, const unsigned int *words);
enum script_step_result script_choice_run_op(struct script_machine *machine, struct script_vm *vm, unsigned int op, const unsigned int *words);

void script_motion_step_all(struct script_machine *machine);
void script_motion_report_all(struct script_machine *machine);
void script_motion_update_all(struct script_machine *machine);
void script_motion_report_gone(struct script_machine *machine, struct script_actor *actor);
int script_machine_shows_ds_art(const struct script_machine *machine);
void script_motion_reload_the_colors(struct script_machine *machine, const char *name);
void script_motion_set_screen_filter(struct script_machine *machine, int mode);
void script_motion_hard_hide(struct script_actor *actor);
void script_fades_update(struct script_machine *machine);
void script_ghost_copies_update(struct script_machine *machine);
void script_ghost_copies_fade_the_shown_ones(struct script_machine *machine);
int script_ghost_copy_shown_level(const struct script_ghost_copy *copy);
void script_fades_add(struct script_machine *machine, const struct script_vm *vm, int kind, int frames);
void script_fades_set_mask(struct script_machine *machine, int target_alpha, int frames);
void script_fades_end_mask(struct script_machine *machine);
void script_fades_end_a_movie(struct script_machine *machine, unsigned int class_id);
void script_fades_open_a_retry(struct script_machine *machine);
void script_fade_start(struct script_fade *fade, int kind, int frames, int scale);
int script_fade_step(struct script_fade *fade);
int script_fade_brightness(const struct script_fade *fade);
void script_fades_raise_the_talk_plate(struct script_machine *machine, int frames);
void script_fades_drop_the_talk_plate(struct script_machine *machine);
void script_balloons_count_down(struct script_machine *machine);
void script_balloons_close_the_timed_ones(struct script_machine *machine);
void script_balloons_report_changes(struct script_machine *machine);
int script_balloons_tap(struct script_machine *machine, int tap_group);
int script_balloon_is_in_view(const struct script_machine *machine, const struct script_balloon *balloon);
int script_balloon_takes_a_tap(const struct script_balloon *balloon);
int script_balloons_one_is_closing_after_a_tap(const struct script_machine *machine);
int script_balloons_can_be_tapped(const struct script_machine *machine, int tap_group);
int script_balloons_are_live(const struct script_machine *machine);
void script_machine_note_press(struct script_machine *machine);
int script_machine_text_takes_a_skip(const struct script_machine *machine);
void script_machine_reload_scene(struct script_machine *machine);
void script_machine_scroll_camera(struct script_machine *machine, int delta_x, int delta_y);
void script_machine_pan_to_the_soul_core(struct script_machine *machine, int speed_fixed);
int script_machine_camera_can_scroll(const struct script_machine *machine, int delta_x, int delta_y);
void script_machine_set_world_origin(struct script_machine *machine, int x, int y);
void script_soul_run_command(struct script_machine *machine, const char *verb, const char *arg);
int script_soul_knows_command(const char *verb);
void script_soul_report_view(struct script_machine *machine);
void script_soul_report_start_core(struct script_machine *machine);
void script_soul_step_before_tasks(struct script_machine *machine);
void script_pills_reset(struct script_machine *machine);
void script_pills_step(struct script_machine *machine);
void script_pills_press(struct script_machine *machine, enum script_pill_id id, int ticks_after_press);
int script_pills_is_up(const struct script_machine *machine, enum script_pill_id id);
int script_pills_is_sliding_in(const struct script_machine *machine, enum script_pill_id id);
int script_pills_cancel_is_offered(const struct script_machine *machine);
int script_pills_any_on_screen(const struct script_machine *machine);
int script_pills_pause_is_offered(const struct script_machine *machine);
void script_pills_register(struct script_machine *machine, enum script_pill_id id, int is_on);
void script_pills_register_all(struct script_machine *machine);
void script_pills_unregister_all(struct script_machine *machine);
void script_pills_hide_at_once(struct script_machine *machine);
void script_pills_effect_spawned(struct script_machine *machine, int effect_id, const char *name);
void script_pills_effect_deleted(struct script_machine *machine, const char *name);
void script_pills_fill_view(const struct script_machine *machine, struct script_hud_view *view);
void script_soul_start_player_mark(struct script_machine *machine);
void script_ghost_copies_show_for_a_moment(struct script_machine *machine);
int script_ghost_start_core_glows(const struct script_actor *actor);
int script_soul_mark_is_showing(const struct script_machine *machine);
int script_soul_wants_a_tap(const struct script_machine *machine);
void script_soul_set_touch(struct script_machine *machine, int is_down, float x, float y);
void script_soul_drag_camera(struct script_machine *machine, float delta_x, float delta_y);
void script_soul_note_ghost(struct script_machine *machine);
void script_soul_note_question_answer(struct script_machine *machine, int is_yes);
int script_soul_step_question(struct script_machine *machine);
int script_soul_step_the_rewind_of_a_retry(struct script_machine *machine);
int script_soul_step_the_time_jump(struct script_machine *machine);
void script_soul_note_pill(struct script_machine *machine, enum script_pill_id id);
void script_soul_note_tap(struct script_machine *machine, int tap_group);
void script_soul_note_character_button(struct script_machine *machine);
void script_soul_make_ghost_active(struct script_machine *machine, int ghost);
float script_soul_reach(const struct script_machine *machine);
const struct script_route_step *script_soul_route_step(const struct script_machine *machine);
int script_soul_route_dead_talk_core(const struct script_machine *machine, const struct script_route_step *step);
int script_soul_route_step_has_begun(const struct script_machine *machine);
int script_soul_route_hop(const struct script_machine *machine, int target_object, int target_slot, int *hop_object, int *hop_slot);
void script_soul_travel_to_core(struct script_machine *machine, int object_index, int slot);
int script_soul_is_joined_to_a_corpse(const struct script_machine *machine);
int script_soul_core_the_scripts_see(const struct script_machine *machine, int *slot);
int script_soul_route_camera_push(const struct script_machine *machine, int *push_x, int *push_y);
int script_soul_route_hop_aim(const struct script_machine *machine, int target_object, int target_slot, float *aim_x, float *aim_y);
unsigned int script_soul_route_searches(void);
unsigned int script_soul_tip_tests(void);
int script_soul_route_wait_reaches(const struct script_machine *machine, const char *wait);
int script_soul_route_wait_holds(const struct script_machine *machine, const char *wait);
int script_soul_route_balloon_group(const struct script_machine *machine, const char *name);
int script_soul_page_wants_a_press(const struct script_machine *machine);
int script_soul_game_over_waits(const struct script_machine *machine);
int script_soul_offers_the_rollback(const struct script_machine *machine);
int script_soul_fate_section_is_on(const struct script_machine *machine);
int script_soul_rewind_button_waits(const struct script_machine *machine);
void script_soul_note_direction(struct script_machine *machine, int direction_x, int direction_y);
void script_soul_set_held(struct script_machine *machine, float held_x, float held_y);
void script_soul_set_view_pan(struct script_machine *machine, float pan_x, float pan_y);
void script_soul_reset(struct script_machine *machine);
void script_soul_script_began(struct script_machine *machine, const char *script);
void script_soul_act_began(struct script_machine *machine, const char *object_name, const char *act_name);
void script_soul_set_first_core(struct script_machine *machine, int object_index, int slot);
void script_soul_show_at_core(struct script_machine *machine, int object_index, int slot);
void script_soul_set_ghost_core(struct script_machine *machine, int ghost, int object_index, int slot);
void script_soul_set_countdown(struct script_machine *machine, int first_tick_count);
void script_soul_set_countdown_interval(struct script_machine *machine, int interval);
void script_soul_set_fate_level(struct script_machine *machine, int level);
void script_soul_bring_out_the_side_hourglass(struct script_machine *machine);
void script_soul_note_a_set_flag(struct script_machine *machine, unsigned int flag);
int script_soul_step_eyecatch(struct script_machine *machine);
int script_soul_step_the_phone_book(struct script_machine *machine);
void script_soul_effect_spawned(struct script_machine *machine, int effect_id, const char *name, float x, float y, int delay_ticks);
void script_soul_effect_deleted(struct script_machine *machine, const char *name);
void script_soul_effect_signalled(struct script_machine *machine, const char *name);
int script_soul_waits_on_the_player(const struct script_machine *machine);
int script_soul_world_is_playable(const struct script_machine *machine);
int script_soul_ghost_view_offers_a_trick(const struct script_machine *machine);
int script_soul_the_boss_holds_the_view(const struct script_soul *soul);
int script_soul_a_trick_plays_out_in_demo_mode(const struct script_machine *machine);
int script_soul_player_has_control(const struct script_machine *machine);
void script_machine_nearest_camera(const struct script_machine *machine, int *x, int *y);
void script_hints_script_began(struct script_machine *machine, const char *script, int is_a_retry);
void script_hints_scene_retried(struct script_machine *machine);
void script_hints_player_did(struct script_machine *machine, enum script_route_action action, const char *object_name);
void script_hints_act_began(struct script_machine *machine, const char *object_name, const char *act_name);
void script_hints_note_tap(struct script_machine *machine);
int script_hints_have_passed_step(const struct script_machine *machine, int step_index);
int script_hints_are_ahead_of_step(const struct script_machine *machine, int step_index);
int script_hints_can_point_at_step(const struct script_machine *machine, int step_index);
int script_hints_take_tap(struct script_machine *machine, int tap_group);
int script_hints_hold_the_soul(const struct script_machine *machine);
void script_hints_step(struct script_machine *machine);
void script_hints_report(struct script_machine *machine);
void script_soul_core_position(const struct script_machine *machine, int object_index, int slot, float *x, float *y);
void script_exchange_reset(struct script_machine *machine);
int script_exchange_is_on(const struct script_machine *machine);
int script_exchange_holds_the_chain_out(const struct script_machine *machine);
int script_exchange_draws_the_strands(const struct script_machine *machine);
enum script_soul_look script_exchange_look(const struct script_machine *machine, int object_index);
int script_exchange_draws_the_core(const struct script_machine *machine, int object_index, int slot);
void script_exchange_report(struct script_machine *machine);
int script_exchange_offers_the_buttons(const struct script_machine *machine);
int script_exchange_link(struct script_machine *machine, int object_index, int slot);
void script_exchange_confirm(struct script_machine *machine);
void script_exchange_cancel(struct script_machine *machine);
void script_exchange_step(struct script_machine *machine);
void script_exchange_note_core(struct script_machine *machine, int is_target, int object_index, int slot);
void script_exchange_run_command(struct script_machine *machine, const char *arg);
void script_sounds_play(struct script_machine *machine, int kind, const char *tag, int volume, int fade_in_ticks);
void script_sounds_play_at(struct script_machine *machine, int kind, const char *tag, int x, int y);
void script_sounds_play_on(struct script_machine *machine, int kind, const char *tag, const struct script_actor *actor, int node);
void script_sounds_let_go_of_actors(struct script_machine *machine);
void script_sounds_step(struct script_machine *machine);
void script_talk_open(struct script_machine *machine, const char *label);
void script_talk_step(struct script_machine *machine);
void script_talk_note_press(struct script_machine *machine);
void script_talk_note_forward(struct script_machine *machine);
void script_talk_close_when_due(struct script_machine *machine);
int script_talk_wants_a_press(const struct script_machine *machine);
int script_talk_holds_the_script(const struct script_machine *machine);
void script_talk_close_now(struct script_machine *machine);
void script_narration_report_to_outputs(void *listener, const char *label, enum script_narration_event event, int group);

#endif
