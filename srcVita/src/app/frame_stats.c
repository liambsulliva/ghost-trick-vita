#include <stdio.h>
#include "frame_stats.h"

static unsigned long long average_us(unsigned long long total_us, unsigned int count)
{
    if (count == 0) {
        return 0;
    }
    return total_us / count;
}

void frame_stats_reset(struct frame_stats *stats)
{
    stats->fps_cap = 0;
    stats->frame_count = 0;
    stats->slow_frame_count = 0;
    stats->slow_frame_us = FRAME_STATS_SLOW_FRAME_US;
    stats->total_frame_us = 0;
    stats->shortest_frame_us = 0;
    stats->longest_frame_us = 0;
    stats->total_update_us = 0;
    stats->total_draw_us = 0;
    stats->total_present_us = 0;
    stats->held_frame_count = 0;
    stats->total_held_us = 0;
}

//* a frame is slow a fifth over its period, which is 20 ms uncapped
void frame_stats_use_fps_cap(struct frame_stats *stats, int fps_cap)
{
    stats->fps_cap = fps_cap;
    stats->slow_frame_us = 1200000ULL / (unsigned long long)fps_cap;
}

void frame_stats_add_frame(struct frame_stats *stats, unsigned long long frame_us, unsigned long long update_us, unsigned long long draw_us, unsigned long long present_us)
{
    if (stats->frame_count == 0 || frame_us < stats->shortest_frame_us) {
        stats->shortest_frame_us = frame_us;
    }
    if (frame_us > stats->longest_frame_us) {
        stats->longest_frame_us = frame_us;
    }
    if (frame_us > stats->slow_frame_us) {
        stats->slow_frame_count = stats->slow_frame_count + 1;
    }
    stats->frame_count = stats->frame_count + 1;
    stats->total_frame_us = stats->total_frame_us + frame_us;
    stats->total_update_us = stats->total_update_us + update_us;
    stats->total_draw_us = stats->total_draw_us + draw_us;
    stats->total_present_us = stats->total_present_us + present_us;
}

//* a held frame kept the last picture on screen while art loaded
void frame_stats_add_held_frame(struct frame_stats *stats, unsigned long long frame_us)
{
    stats->held_frame_count = stats->held_frame_count + 1;
    stats->total_held_us = stats->total_held_us + frame_us;
}

//* more than a tenth over the cap, held frames show no new picture so they are left out, and a window that began under another cap is not judged
int frame_stats_ran_past_cap(const struct frame_stats *stats, int fps_cap)
{
    unsigned long long shown;

    if (stats->fps_cap != 0 && stats->fps_cap != fps_cap) {
        return 0;
    }
    shown = stats->frame_count - stats->held_frame_count;
    return shown * 10000000ULL > (unsigned long long)fps_cap * 11ULL * stats->total_frame_us;
}

int frame_stats_window_is_full(const struct frame_stats *stats)
{
    return stats->total_frame_us >= FRAME_STATS_WINDOW_US;
}

void frame_stats_format(const struct frame_stats *stats, char *text, unsigned int text_size)
{
    unsigned long long frames_per_second_x10;

    frames_per_second_x10 = 0;
    if (stats->total_frame_us > 0) {
        frames_per_second_x10 = (unsigned long long)stats->frame_count * 10000000ULL / stats->total_frame_us;
    }
    snprintf(text, text_size,
        "stats fps=%llu.%llu frames=%u slow=%u frame_us_min=%llu frame_us_avg=%llu frame_us_max=%llu update_us=%llu draw_us=%llu present_us=%llu held=%u held_us=%llu",
        frames_per_second_x10 / 10,
        frames_per_second_x10 % 10,
        stats->frame_count,
        stats->slow_frame_count,
        stats->shortest_frame_us,
        average_us(stats->total_frame_us, stats->frame_count),
        stats->longest_frame_us,
        average_us(stats->total_update_us, stats->frame_count),
        average_us(stats->total_draw_us, stats->frame_count),
        average_us(stats->total_present_us, stats->frame_count),
        stats->held_frame_count,
        stats->total_held_us);
}
