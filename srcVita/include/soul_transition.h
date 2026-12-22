#ifndef SOUL_TRANSITION_H
#define SOUL_TRANSITION_H

#include "renderer.h"

void soul_transition_begin_entering(void);
void soul_transition_begin_leaving(void);
void soul_transition_begin_time_move(void);
int soul_transition_ring_at(int tick, float *radius, float *half_width, float *alpha);
void soul_transition_stop(void);
void soul_transition_release_textures(void);
void soul_transition_restart_sweep(void);
void soul_transition_show_sweep(int is_shown);
void soul_transition_advance(void);
int soul_transition_wants_snapshot(void);
void soul_transition_snapshot_taken(void);
void soul_transition_draw(int ghost, float light);
void soul_transition_draw_a_ring(float center_x, float center_y, float radius, float half_width, int is_dashed, struct renderer_color tint);
void soul_transition_draw_ghost_lines(int ghost);

#endif
