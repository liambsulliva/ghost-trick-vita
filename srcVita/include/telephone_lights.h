#ifndef TELEPHONE_LIGHTS_H
#define TELEPHONE_LIGHTS_H

#define TELEPHONE_TRAIL_DOTS 15
#define TELEPHONE_LIGHT_BAR_MAX (2 + TELEPHONE_TRAIL_DOTS)

enum telephone_light_kind {
    TELEPHONE_LIGHT_NONE,
    TELEPHONE_LIGHT_CALL,
    TELEPHONE_LIGHT_LINE
};

enum telephone_call_stage {
    TELEPHONE_CALL_RUNS_ALONG_THE_FLOOR,
    TELEPHONE_CALL_CLIMBS_TO_THE_PHONE,
    TELEPHONE_CALL_FADES
};

struct telephone_view {
    float left;
    float top;
    float width;
    float height;
    int ghost_view_is_up;
    int ghost_is_missile;
};

struct telephone_bar {
    float x;
    float y;
    float width;
    float height;
    float red;
    float green;
    float blue;
    float alpha;
};

struct telephone_light {
    enum telephone_light_kind kind;
    int runs_across_first;
    int is_turned_back;
    float x;
    float y;
    float depth;
    int has_stepped;
    enum telephone_call_stage stage;
    float phone_x;
    float phone_y;
    float floor_y;
    float start_x;
    float run;
    float climb;
    int alpha_level;
    int glow_ticks;
    int glow_step;
    int trail_is_running;
    int dots_shown;
    float trail_x[TELEPHONE_TRAIL_DOTS];
    float trail_y[TELEPHONE_TRAIL_DOTS];
};

void telephone_light_start(struct telephone_light *light, unsigned int class_id);
void telephone_light_place(struct telephone_light *light, float x, float y, float depth);
void telephone_light_step(struct telephone_light *light, const struct telephone_view *view);
void telephone_light_ball(const struct telephone_light *light, const struct telephone_view *view, float *x, float *y);
int telephone_light_bars(const struct telephone_light *light, const struct telephone_view *view, struct telephone_bar *bars);

#endif
