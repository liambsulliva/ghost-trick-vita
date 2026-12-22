#include "fx_playhead.h"

#include <string.h>

#define ROLL_MULTIPLIER 1103515245u
#define ROLL_INCREMENT 12345u
#define ROLL_SHIFT 16

void fx_playhead_start(struct fx_playhead *playhead)
{
    memset(playhead, 0, sizeof(*playhead));
    playhead->pattern = -1;
}

void fx_playhead_rewind(struct fx_playhead *playhead)
{
    int flip_h = playhead->flip_h;
    int pattern = playhead->pattern;
    int ticks_until_it_closes = playhead->ticks_until_it_closes;

    fx_playhead_start(playhead);
    playhead->flip_h = flip_h;
    playhead->pattern = pattern;
    playhead->ticks_until_it_closes = ticks_until_it_closes;
}

static unsigned int next_movie_roll(void)
{
    static unsigned int x = 0x075bcd15u;
    static unsigned int y = 0x159a55e5u;
    static unsigned int z = 0x1f123bb5u;
    static unsigned int w = 0x05491333u;
    unsigned int mixed;

    mixed = x ^ (x << 11);
    x = y;
    y = z;
    z = w;
    w = w ^ (w >> 19) ^ mixed ^ (mixed >> 8);
    return w;
}

static int movie_reads_status(const struct script_fx_movie *movie, const struct script_fx_jump *jumps)
{
    int index;

    for (index = 0; index < movie->jump_count; index++) {
        if (jumps[movie->first_jump + index].condition == SCRIPT_FX_JUMP_WHEN_STATUS_IS) {
            return 1;
        }
    }
    return 0;
}

static int roll(struct fx_playhead *playhead, int sides)
{
    playhead->rolls = playhead->rolls * ROLL_MULTIPLIER + ROLL_INCREMENT;
    return sides > 0 ? (int)((playhead->rolls >> ROLL_SHIFT) % (unsigned int)sides) : 0;
}

static int jump_applies(struct fx_playhead *playhead, const struct script_fx_jump *jump)
{
    switch (jump->condition) {
    case SCRIPT_FX_JUMP_ROLL_AND_SIDE:
        return jump->value == playhead->pattern * 2 + (playhead->flip_h != 0);
    case SCRIPT_FX_JUMP_WHEN_STATUS_IS:
        return playhead->status == jump->value;
    case SCRIPT_FX_JUMP_ONE_TIME_IN:
        return roll(playhead, jump->value) == 0;
    default:
        return 1;
    }
}

static void step_one_frame(struct fx_playhead *playhead, const struct script_fx_movie *movie, const struct script_fx_jump *jumps)
{
    int index;

    if (playhead->is_finishing && playhead->frame >= movie->finish_last_frame) {
        playhead->is_over = 1;
        return;
    }

    for (index = 0; index < movie->jump_count; index++) {
        const struct script_fx_jump *jump;

        jump = &jumps[movie->first_jump + index];
        if (jump->frame != playhead->frame) {
            continue;
        }
        if (jump->condition == SCRIPT_FX_JUMP_ROLL_AND_SIDE && playhead->pattern < 0) {
            int count = 0;

            while (index + count < movie->jump_count && jump[count].frame == jump->frame && jump[count].condition == jump->condition) {
                count++;
            }
            if (count < 2 || count % 2 != 0) {
                break;
            }
            playhead->pattern = (int)(next_movie_roll() % (unsigned int)(count / 2));
        }
        if (jump_applies(playhead, jump)) {
            if (jump->target != SCRIPT_FX_NO_FRAME) {
                playhead->frame = jump->target;
                return;
            }
            break;
        }
    }
    playhead->frame = playhead->frame + 1;
    if (playhead->frame < movie->frame_count) {
        return;
    }
    if (movie->after_last == SCRIPT_FX_AFTER_LOOP) {
        playhead->frame = movie->loop_start;
        return;
    }
    playhead->frame = movie->frame_count - 1;
    playhead->is_over = movie->after_last == SCRIPT_FX_AFTER_END;
}

void fx_playhead_advance(struct fx_playhead *playhead, const struct script_fx_movie *movie, const struct script_fx_jump *jumps)
{
    int frames_due;

    if (movie == NULL || movie->frame_count <= 0 || movie->ticks_per_frame <= 0.0f || playhead->is_over) {
        return;
    }
    playhead->age_ticks = playhead->age_ticks + 1;
    //* native func_0202d06c draws the frame it is on, then counts the tick
    frames_due = (int)((float)(playhead->age_ticks - 1) / movie->ticks_per_frame);
    while (playhead->frames_stepped < frames_due && !playhead->is_over) {
        playhead->frames_stepped = playhead->frames_stepped + 1;
        step_one_frame(playhead, movie, jumps);
    }
}

//* native func_0202d830 clears the frame's count, and the tick after a jump never counts, so a one tick frame shows twice
static void count_from_here(struct fx_playhead *playhead, const struct script_fx_movie *movie)
{
    playhead->age_ticks = movie->ticks_per_frame <= 1.0f ? -1 : 0;
    playhead->frames_stepped = 0;
}

void fx_playhead_set_status(struct fx_playhead *playhead, const struct script_fx_movie *movie, const struct script_fx_jump *jumps, int status)
{
    if (movie == NULL) {
        return;
    }
    if (movie_reads_status(movie, jumps)) {
        playhead->status = status;
        return;
    }
    if (status >= 0 && status < SCRIPT_FX_STATUS_MAX && movie->status_frames[status] != SCRIPT_FX_NO_FRAME && movie->status_frames[status] < movie->frame_count) {
        playhead->frame = movie->status_frames[status];
        playhead->is_over = 0;
        count_from_here(playhead, movie);
    }
}

int fx_playhead_finish(struct fx_playhead *playhead, const struct script_fx_movie *movie)
{
    if (movie == NULL || playhead->is_over || movie->finish_frame == SCRIPT_FX_NO_FRAME || movie->finish_last_frame >= movie->frame_count) {
        return 0;
    }
    playhead->frame = movie->finish_frame;
    playhead->is_finishing = 1;
    return 1;
}

void fx_playhead_close_in(struct fx_playhead *playhead, int ticks)
{
    playhead->ticks_until_it_closes = ticks;
}

//* native func_0202dfc8 draws the old frame on the tick it finds the close bit, and on the next the movie jumps to its finish or goes
int fx_playhead_is_gone(struct fx_playhead *playhead, const struct script_fx_movie *movie)
{
    if (playhead->ticks_until_it_closes <= 0) {
        return 0;
    }
    playhead->ticks_until_it_closes = playhead->ticks_until_it_closes - 1;
    if (playhead->ticks_until_it_closes > 0) {
        return 0;
    }
    if (!fx_playhead_finish(playhead, movie)) {
        return 1;
    }
    count_from_here(playhead, movie);
    return 0;
}

int fx_playhead_frame_at_age(const struct script_fx_movie *movie, const struct script_fx_jump *jumps, int age_ticks, int *is_over)
{
    struct fx_playhead playhead;
    int tick;

    fx_playhead_start(&playhead);
    for (tick = 0; tick < age_ticks && !playhead.is_over; tick++) {
        fx_playhead_advance(&playhead, movie, jumps);
    }
    *is_over = playhead.is_over;
    return playhead.frame;
}
