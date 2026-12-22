#ifndef FX_PLAYHEAD_H
#define FX_PLAYHEAD_H

#include "script_tables.h"

struct fx_playhead {
    int frame;
    int age_ticks;
    int frames_stepped;
    int status;
    int is_over;
    int is_finishing;
    unsigned int rolls;
    int flip_h;
    int pattern;
};

void fx_playhead_start(struct fx_playhead *playhead);
void fx_playhead_rewind(struct fx_playhead *playhead);
void fx_playhead_advance(struct fx_playhead *playhead, const struct script_fx_movie *movie, const struct script_fx_jump *jumps);
void fx_playhead_set_status(struct fx_playhead *playhead, const struct script_fx_movie *movie, const struct script_fx_jump *jumps, int status);
void fx_playhead_count_from_here(struct fx_playhead *playhead, const struct script_fx_movie *movie);
int fx_playhead_has_a_finish(const struct fx_playhead *playhead, const struct script_fx_movie *movie);
int fx_playhead_finish(struct fx_playhead *playhead, const struct script_fx_movie *movie);
int fx_playhead_frame_at_age(const struct script_fx_movie *movie, const struct script_fx_jump *jumps, int age_ticks, int *is_over);

#endif
