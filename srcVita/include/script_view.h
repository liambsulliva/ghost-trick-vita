#ifndef SCRIPT_VIEW_H
#define SCRIPT_VIEW_H

#include "class_effects.h"
#include "script_outputs.h"
#include "script_tables.h"

void script_view_start(const struct script_tables *tables);
void script_view_set_room(int room);
void script_view_draw_staff_page(int page, int screen_count, float scroll);
int script_view_staff_page_is_ready(int page, int screen_count);
void script_view_talk_changed(const struct script_talk_view *view);
int script_view_upper_box_overlaps(float x, float y, float width, float height);
void script_view_talk_window_shaken(int x, int y);
void script_view_talk_plate_changed(int is_up, float white);
void script_view_soul_changed(int is_on, int with_effect);
void script_view_cursor_moved(int is_shown, float x, float y, float from_x, float from_y, int motion);
void script_view_soul_start_pulsed(float x, float y, float opacity);
void script_view_flame_changed(const struct script_ghost_flame *flame);
void script_view_core_marked(int object_index, int slot, float x, float y, enum script_core_color color, float opacity);
void script_view_hint_changed(const struct script_hint_view *view);
void script_view_soul_flash_changed(float alpha);
void script_view_film_frame_changed(int is_on, int with_slide);
void script_view_film_frame_cleared(void);
void script_view_film_scroll_paused(int is_paused);
void script_view_screen_still_changed(int is_on, int follows_shake);
void script_view_screen_still_faded(float alpha);
void script_view_swirl_changed(int is_on);
void script_view_swirl_effect_played(int is_on);
void script_view_swirl_blacked_out(void);
void script_view_movie_started(const char *name);
void script_view_movie_stopped(void);
void script_view_soul_sparks_changed(int elapsed_ticks, float x, float y);
void script_view_mark_changed(int is_shown, int core_info, int age_ticks, float x, float y);
void script_view_effect_spawned(const struct script_effect_row *row, const char *name, float x, float y);
void script_view_class_effect_spawned(const struct class_effect_spec *spec, const char *name, float x, float y);
void script_view_staff_roll_changed(int is_drawn, int page, int screen_count, float scroll);
void script_view_effect_status_set(const char *name, int status);
void script_view_free_unit_changed(int index, int in_use, unsigned int class_id, float x, float y, float depth);
void script_view_free_units_cleared(void);
void script_view_effect_color_level_changed(const char *name, int level);
void script_view_effect_fade_out_started(const char *name, int ticks);
void script_view_effect_stepping_changed(const char *name, int is_stopped);
void script_view_effect_deleted(const char *name);
void script_view_effects_cleared(void);
void script_view_effect_moved(const char *name, float x, float y, float aim_degrees);
void script_view_effect_set_up(const char *name, const struct script_effect_setup *setup);
void script_view_effect_turned(const char *name, float degrees, int is_mirrored);
void script_view_effect_placed(const char *name, float x, float y);
void script_view_effect_seeked(const char *name, int ticks);
void script_view_effect_scaled(const char *name, float scale_x, float scale_y);
void script_view_effect_scale_ramp_started(const char *name, int ticks, float scale_x, float scale_y);
void script_view_phone_split_spawned(const struct script_effect_row *row, const char *name, const struct phone_split_spawn *spawn);
void script_view_effect_signalled(const char *name);
void script_view_exchange_changed(const struct script_exchange_picture *picture);
void script_view_chain_moved(const struct soul_chain *chain, int is_out);
int script_view_soul_screen_position(float *x, float *y);
void script_view_set_world_is_halted(int is_halted);
void script_view_advance(void);
void script_view_draw_on_world(void);
void script_view_draw_on_covers(void);
//* true from the word that asks for a still until a draw has taken it
int script_view_screen_still_is_waiting(void);
int script_view_wants_snapshot(void);
int script_view_movie_covers_the_screen(void);
float script_view_clock_cover_amount(void);
int script_view_movie_is_waiting_for_frames(void);
void script_view_snapshot_taken(void);

#endif
