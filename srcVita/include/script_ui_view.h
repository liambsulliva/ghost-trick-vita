#ifndef SCRIPT_UI_VIEW_H
#define SCRIPT_UI_VIEW_H

#include "script_outputs.h"
#include "script_tables.h"

void script_ui_view_start(const struct script_tables *tables);
void script_ui_view_stop_clips(void);
void script_ui_view_set_death_card_line(int place, int clock);
void script_ui_view_clip_started(const char *name, int level_from, int level_to);
void script_ui_view_hud_changed(const struct script_hud_view *view);
void script_ui_view_tap_balloon_opened(int slot, int kind, float anchor_x, float anchor_y);
void script_ui_view_tap_balloon_moved(int slot, float anchor_x, float anchor_y);
void script_ui_view_tap_balloon_closed(int slot);
void script_ui_view_tap_balloon_look(int slot, const struct script_tap_balloon_look *look);
int script_ui_view_tap_balloon_can_be_seen(float anchor_x, float anchor_y);
void script_ui_view_hint_changed(const struct script_hint_view *view);
int script_ui_view_pill_at(float x, float y);
int script_ui_view_shows_swap(void);
int script_ui_view_question_option_at(float x, float y);
int script_ui_view_phone_choice_at(float x, float y);
int script_ui_view_tap_balloon_kind_at(float x, float y);
int script_ui_view_rewind_button_is_at(float x, float y);
int script_ui_view_start_button_is_at(float x, float y);
int script_ui_view_start_button_is_shown(void);
void script_ui_view_press_start_button(void);
void script_ui_view_advance(void);
int script_ui_view_draw_clip_backdrops(void);
void script_ui_view_draw_under_talk(void);
void script_ui_view_draw(void);

#endif
