#include <string.h>
#include "telephone_lights.h"

#define CLASS_TELEPHONE_CORE 0x74c365b4u
#define CLASS_LINE_RIGHT 0x19062b66u
#define CLASS_LINE_LEFT 0x30176a2bu
#define CLASS_LINE_DOWN 0x03a43754u
#define CLASS_LINE_UP 0x39fde920u
#define BAR_THICKNESS 2.0f
#define CALL_START_PAST_THE_EDGE 24.0f
#define CALL_SPEED 5.0f
#define FLOOR_ROW 191.0f
#define LEVEL_FULL 31
#define FADE_PER_TICK 3
#define CALL_RED_LEVEL 4
#define GLOW_REST_TICKS 8
#define GLOW_CHANGE_TICKS 32
#define GLOW_TURN_TICKS 48
#define GLOW_FIRST_TICK 32
#define GLOW_FAINTEST 16
#define TRAIL_SPEED 2.0f
#define TRAIL_START_PAST_THE_EDGE 4.0f
#define BRIGHTEST_DOT 7
#define DOT_LEVEL_STEP 4

static enum telephone_light_kind telephone_light_kind_of(unsigned int class_id)
{
    switch (class_id) {
    case CLASS_TELEPHONE_CORE:
        return TELEPHONE_LIGHT_CALL;
    case CLASS_LINE_RIGHT:
    case CLASS_LINE_LEFT:
    case CLASS_LINE_DOWN:
    case CLASS_LINE_UP:
        return TELEPHONE_LIGHT_LINE;
    default:
        return TELEPHONE_LIGHT_NONE;
    }
}

void telephone_light_start(struct telephone_light *light, unsigned int class_id)
{
    memset(light, 0, sizeof(*light));
    light->kind = telephone_light_kind_of(class_id);
    light->runs_across_first = class_id == CLASS_LINE_DOWN || class_id == CLASS_LINE_UP;
    light->is_turned_back = class_id == CLASS_LINE_LEFT || class_id == CLASS_LINE_UP;
    light->alpha_level = LEVEL_FULL;
    light->glow_ticks = GLOW_FIRST_TICK;
    light->glow_step = 1;
}

void telephone_light_place(struct telephone_light *light, float x, float y, float depth)
{
    light->x = x;
    light->y = y;
    light->depth = depth;
}

// func_02049df4 places it on the screen once, and func_02049f40 moves it
static void step_the_call(struct telephone_light *light, const struct telephone_view *view)
{
    if (!light->has_stepped) {
        light->phone_x = light->x - view->left;
        light->phone_y = light->y - view->top;
        light->floor_y = FLOOR_ROW - light->depth;
        light->start_x = view->width + CALL_START_PAST_THE_EDGE;
    }
    switch (light->stage) {
    case TELEPHONE_CALL_RUNS_ALONG_THE_FLOOR:
        light->run = light->run + CALL_SPEED;
        if (light->start_x - light->run < light->phone_x) {
            light->run = light->start_x - light->phone_x;
            light->stage = TELEPHONE_CALL_CLIMBS_TO_THE_PHONE;
        }
        break;
    case TELEPHONE_CALL_CLIMBS_TO_THE_PHONE:
        light->climb = light->climb + CALL_SPEED;
        if (light->floor_y - light->climb < light->phone_y) {
            light->climb = light->floor_y - light->phone_y;
            light->stage = TELEPHONE_CALL_FADES;
        }
        break;
    default:
        light->alpha_level = light->alpha_level > FADE_PER_TICK ? light->alpha_level - FADE_PER_TICK : 0;
        break;
    }
}

static void start_the_trail(struct telephone_light *light, const struct telephone_view *view)
{
    float past_the_edge;

    if (light->runs_across_first) {
        past_the_edge = light->is_turned_back ? view->top - TRAIL_START_PAST_THE_EDGE : view->top + view->height + TRAIL_START_PAST_THE_EDGE;
        light->trail_x[0] = light->x + light->depth;
        light->trail_y[0] = past_the_edge;
    } else {
        past_the_edge = light->is_turned_back ? view->left - TRAIL_START_PAST_THE_EDGE : view->left + view->width + TRAIL_START_PAST_THE_EDGE;
        light->trail_x[0] = past_the_edge;
        light->trail_y[0] = light->y + light->depth;
    }
    light->trail_is_running = 1;
}

// the dot follows the outer part of the line to the corner, then the inner part to the phone
static int lead_dot_reaches_the_phone(float *outer, float *inner, float phone_outer, float phone_inner, int is_turned_back)
{
    *outer = *outer + (is_turned_back ? TRAIL_SPEED : -TRAIL_SPEED);
    if (is_turned_back ? *outer <= phone_outer : *outer >= phone_outer) {
        return 0;
    }
    *outer = phone_outer;
    *inner = *inner - TRAIL_SPEED;
    return *inner < phone_inner + TRAIL_SPEED;
}

static void step_the_trail(struct telephone_light *light, const struct telephone_view *view)
{
    int has_arrived;
    int dot;

    for (dot = TELEPHONE_TRAIL_DOTS - 1; dot > 0; dot--) {
        light->trail_x[dot] = light->trail_x[dot - 1];
        light->trail_y[dot] = light->trail_y[dot - 1];
    }
    light->dots_shown = light->dots_shown < TELEPHONE_TRAIL_DOTS ? light->dots_shown + 1 : light->dots_shown;
    if (!light->trail_is_running) {
        start_the_trail(light, view);
        return;
    }
    if (light->runs_across_first) {
        has_arrived = lead_dot_reaches_the_phone(&light->trail_y[0], &light->trail_x[0], light->y, light->x, light->is_turned_back);
    } else {
        has_arrived = lead_dot_reaches_the_phone(&light->trail_x[0], &light->trail_y[0], light->x, light->y, light->is_turned_back);
    }
    light->trail_is_running = !has_arrived;
}

// func_0204a228, which keeps the glow where it was while the living world shows
static void step_the_line(struct telephone_light *light, const struct telephone_view *view)
{
    if (!view->ghost_view_is_up) {
        light->trail_is_running = 0;
        light->dots_shown = 0;
        return;
    }
    light->glow_ticks = light->glow_ticks + light->glow_step;
    if (light->glow_ticks >= GLOW_TURN_TICKS) {
        light->glow_step = -1;
    } else if (light->glow_ticks <= 0) {
        light->glow_step = 1;
    }
    step_the_trail(light, view);
}

void telephone_light_step(struct telephone_light *light, const struct telephone_view *view)
{
    if (light->kind == TELEPHONE_LIGHT_CALL) {
        step_the_call(light, view);
    } else if (light->kind == TELEPHONE_LIGHT_LINE) {
        step_the_line(light, view);
    }
    light->has_stepped = 1;
}

void telephone_light_ball(const struct telephone_light *light, const struct telephone_view *view, float *x, float *y)
{
    *x = view->left + light->start_x - light->run;
    *y = view->top + light->floor_y - light->climb;
}

static float level(int step)
{
    return (float)step / (float)LEVEL_FULL;
}

static struct telephone_bar bar_at(float x, float y, float width, float height)
{
    struct telephone_bar bar;

    memset(&bar, 0, sizeof(bar));
    bar.x = x;
    bar.y = y;
    bar.width = width;
    bar.height = height;
    return bar;
}

static int bars_of_the_call(const struct telephone_light *light, const struct telephone_view *view, struct telephone_bar *bars)
{
    float head_x;
    float floor_y;
    int index;

    if (!light->has_stepped || light->alpha_level == 0) {
        return 0;
    }
    head_x = view->left + light->start_x - light->run;
    floor_y = view->top + light->floor_y;
    bars[0] = bar_at(head_x, floor_y, light->run, BAR_THICKNESS);
    bars[1] = bar_at(head_x, floor_y - light->climb, BAR_THICKNESS, light->climb);
    for (index = 0; index < 2; index++) {
        bars[index].red = level(CALL_RED_LEVEL);
        bars[index].green = 1.0f;
        bars[index].blue = 1.0f;
        bars[index].alpha = level(light->alpha_level);
    }
    return 2;
}

static void color_the_line(struct telephone_bar *bar, const struct telephone_view *view, float brightness, float alpha)
{
    bar->red = view->ghost_is_missile ? 0.0f : brightness;
    bar->green = view->ghost_is_missile ? brightness : 0.0f;
    bar->alpha = alpha;
}

static float glow_of_the_line(const struct telephone_light *light)
{
    int along;

    along = light->glow_ticks - GLOW_REST_TICKS;
    along = along < 0 ? 0 : along > GLOW_CHANGE_TICKS ? GLOW_CHANGE_TICKS : along;
    return level(GLOW_FAINTEST + along * (LEVEL_FULL - GLOW_FAINTEST) / GLOW_CHANGE_TICKS);
}

static int bars_of_the_line(const struct telephone_light *light, const struct telephone_view *view, struct telephone_bar *bars)
{
    float glow;
    float corner;
    int dot;

    if (!view->ghost_view_is_up || !light->has_stepped) {
        return 0;
    }
    if (light->runs_across_first) {
        corner = light->x + light->depth;
        bars[0] = bar_at(light->x, light->y, light->depth, BAR_THICKNESS);
        bars[1] = light->is_turned_back ? bar_at(corner, view->top, BAR_THICKNESS, light->y + BAR_THICKNESS - view->top) : bar_at(corner, light->y, BAR_THICKNESS, view->top + view->height - light->y);
    } else {
        corner = light->y + light->depth;
        bars[0] = bar_at(light->x, light->y, BAR_THICKNESS, light->depth);
        bars[1] = light->is_turned_back ? bar_at(view->left, corner, light->x + BAR_THICKNESS - view->left, BAR_THICKNESS) : bar_at(light->x, corner, view->left + view->width - light->x, BAR_THICKNESS);
    }
    glow = glow_of_the_line(light);
    color_the_line(&bars[0], view, glow, glow);
    color_the_line(&bars[1], view, glow, glow);
    for (dot = 0; dot < light->dots_shown; dot++) {
        int alpha;

        alpha = dot < BRIGHTEST_DOT ? (dot + 1) * DOT_LEVEL_STEP : (TELEPHONE_TRAIL_DOTS - dot) * DOT_LEVEL_STEP;
        bars[2 + dot] = bar_at(light->trail_x[dot], light->trail_y[dot], BAR_THICKNESS, BAR_THICKNESS);
        color_the_line(&bars[2 + dot], view, 1.0f, level(alpha > LEVEL_FULL ? LEVEL_FULL : alpha));
    }
    return 2 + light->dots_shown;
}

int telephone_light_bars(const struct telephone_light *light, const struct telephone_view *view, struct telephone_bar *bars)
{
    if (light->kind == TELEPHONE_LIGHT_CALL) {
        return bars_of_the_call(light, view, bars);
    }
    return light->kind == TELEPHONE_LIGHT_LINE ? bars_of_the_line(light, view, bars) : 0;
}
