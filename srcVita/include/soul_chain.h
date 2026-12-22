#ifndef SOUL_CHAIN_H
#define SOUL_CHAIN_H

#define SOUL_CHAIN_POINTS 8
#define SOUL_CHAIN_TIP (SOUL_CHAIN_POINTS - 1)
#define SOUL_TICKS_PER_ANIMATION_STEP 4u
#define SOUL_BODY_BLOBS 18
#define SOUL_BODY_HALF_WIDTH 35.0f
#define SOUL_BODY_DROP 31.0f

enum soul_chain_state {
    SOUL_CHAIN_RESTING,
    SOUL_CHAIN_AIMING,
    SOUL_CHAIN_JUMPING,
    SOUL_CHAIN_UNLOCKING,
    SOUL_CHAIN_RETRACTING,
    SOUL_CHAIN_CONNECTED
};

struct soul_chain {
    float x[SOUL_CHAIN_POINTS];
    float y[SOUL_CHAIN_POINTS];
    float trail_x[SOUL_CHAIN_POINTS];
    float trail_y[SOUL_CHAIN_POINTS];
    float shift_x[SOUL_CHAIN_POINTS];
    float shift_y[SOUL_CHAIN_POINTS];
    unsigned int shift_seed;
    float head_x;
    float head_y;
    enum soul_chain_state state;
    int still_ticks;
    int joints_keep_up_with_the_tip;
};

struct soul_chain_blob {
    float x;
    float y;
    float radius;
};

void soul_chain_rest_at(struct soul_chain *chain, float x, float y);
void soul_chain_hold_root(struct soul_chain *chain, float x, float y);
void soul_chain_aim(struct soul_chain *chain, float head_x, float head_y, float reach);
void soul_chain_send(struct soul_chain *chain, float head_x, float head_y, float reach);
void soul_chain_pick(struct soul_chain *chain, float core_x, float core_y);
void soul_chain_jump(struct soul_chain *chain, float core_x, float core_y);
void soul_chain_unlock(struct soul_chain *chain);
void soul_chain_connect(struct soul_chain *chain, float core_x, float core_y);
int soul_chain_just_connected(const struct soul_chain *chain);
void soul_chain_retract(struct soul_chain *chain);
void soul_chain_step(struct soul_chain *chain);
int soul_chain_tip_is_at_head(const struct soul_chain *chain);
float soul_seeded_fraction(unsigned int seed, unsigned int salt);
unsigned int soul_animation_step(unsigned int age_ticks);
int soul_body_blobs(float x, float y, float scale, unsigned int step, struct soul_chain_blob *blobs);

#endif
