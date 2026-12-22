#include "fate_meter.h"

#define LEVEL_LOWEST 1
#define LEVEL_HIGHEST 5
#define TICKS_PER_MOVIE_FRAME 5
#define FADE_TICKS 32
#define SETTLE_TICKS 2
#define SHOWN_TICKS_LEAST 80
#define TICKS_MOST 1000

struct level_loop {
    int first;
    int last;
};

enum meter_state {
    METER_FADES_IN,
    METER_SETTLES,
    METER_SHOWS,
    METER_IS_DONE,
    METER_FADES_OUT,
    METER_IS_GONE
};

struct meter {
    int level;
    int goal;
    int jumped_to;
    int ticks_since_jump;
    int may_move;
    int is_moving;
    enum meter_state state;
    int timer;
    float alpha;
};

//* data_0209d8d8, the frames of cartridge effect 46 that loop at each level
static const struct level_loop loops[] = { { 0x00, 0x08 }, { 0x18, 0x1f }, { 0x2f, 0x37 }, { 0x47, 0x4f }, { 0x5c, 0x63 } };

static int level_index(int level)
{
    if (level < LEVEL_LOWEST) {
        return 0;
    }
    return level > LEVEL_HIGHEST ? LEVEL_HIGHEST - LEVEL_LOWEST : level - LEVEL_LOWEST;
}

static int movie_frame(const struct meter *meter)
{
    return meter->jumped_to + meter->ticks_since_jump / TICKS_PER_MOVIE_FRAME;
}

static void jump_to(struct meter *meter, int frame)
{
    meter->jumped_to = frame;
    meter->ticks_since_jump = 0;
}

static void step_the_sand(struct meter *meter)
{
    int frame;

    meter->ticks_since_jump = meter->ticks_since_jump + 1;
    frame = movie_frame(meter);
    if (frame >= loops[meter->level].last - 1) {
        if (meter->level < meter->goal && meter->may_move) {
            meter->level = meter->level + 1;
            meter->is_moving = 1;
        } else {
            jump_to(meter, loops[meter->level].first);
        }
    }
    if (!meter->is_moving || frame < loops[meter->level].first - 1) {
        return;
    }
    if (meter->level < meter->goal) {
        jump_to(meter, loops[meter->level].last);
        meter->level = meter->level + 1;
        meter->ticks_since_jump = meter->ticks_since_jump + 1;
    } else {
        meter->is_moving = 0;
    }
}

static void enter(struct meter *meter, enum meter_state state)
{
    meter->state = state;
    meter->timer = 0;
}

static void step_the_state(struct meter *meter)
{
    int timer;

    timer = meter->timer;
    meter->timer = timer + 1;
    switch (meter->state) {
    case METER_FADES_IN:
        meter->alpha = (float)timer / (float)FADE_TICKS;
        if (timer == FADE_TICKS) {
            enter(meter, METER_SETTLES);
        }
        break;
    case METER_SETTLES:
        if (meter->timer == SETTLE_TICKS) {
            enter(meter, METER_SHOWS);
            meter->may_move = 1;
        }
        break;
    case METER_SHOWS:
        if (meter->level == meter->goal && !meter->is_moving && meter->timer > SHOWN_TICKS_LEAST) {
            enter(meter, METER_IS_DONE);
            meter->may_move = 0;
        }
        break;
    case METER_IS_DONE:
        if (meter->timer == SETTLE_TICKS) {
            enter(meter, METER_FADES_OUT);
        }
        break;
    case METER_FADES_OUT:
        meter->alpha = (float)(FADE_TICKS - timer) / (float)FADE_TICKS;
        if (timer == FADE_TICKS) {
            enter(meter, METER_IS_GONE);
        }
        break;
    default:
        break;
    }
}

//* func_02058594, where the lower level fills up to the higher one and an equal pair only loops
static int run_the_meter(struct meter *meter, int level_from, int level_to, int ticks)
{
    int tick;

    meter->goal = level_index(level_to);
    meter->level = level_from < level_to ? level_index(level_from) : meter->goal;
    meter->jumped_to = loops[meter->level].first;
    meter->ticks_since_jump = -1;
    meter->may_move = 0;
    meter->is_moving = 0;
    meter->alpha = 0.0f;
    enter(meter, METER_FADES_IN);
    for (tick = 0; tick < ticks && meter->state != METER_IS_GONE; tick++) {
        step_the_sand(meter);
        step_the_state(meter);
    }
    return tick;
}

int fate_meter_ticks(int level_from, int level_to)
{
    struct meter meter;

    return run_the_meter(&meter, level_from, level_to, TICKS_MOST);
}

struct fate_meter_look fate_meter_look_at(int level_from, int level_to, int tick)
{
    struct fate_meter_look look;
    struct meter meter;

    (void)run_the_meter(&meter, level_from, level_to, tick + 1);
    look.movie_frame = movie_frame(&meter);
    look.alpha = meter.alpha;
    return look;
}
