#include <math.h>
#include "soul_chain.h"

#define EASE_TICKS 30
#define UNLOCK_TICKS 0x30
#define TIP_MEETS_HEAD_DS_PIXELS 0.5f
#define CHAIN_GONE_DS_PIXELS 0.5f
#define TRAIL_SHARE_PER_TICK 0.15f

static const float ease_of_joint[SOUL_CHAIN_POINTS] = { 0.0f, 0.1165f, 0.1809f, 0.2344f, 0.2690f, 0.3274f, 0.4302f, 0.8401f };
static const float link_shrink[SOUL_CHAIN_POINTS] = { 0.3601f, 0.3845f, 0.4097f, 0.4358f, 0.4626f, 0.4902f, 0.5188f, 0.5479f };

static float distance_between(float from_x, float from_y, float to_x, float to_y)
{
    return sqrtf((to_x - from_x) * (to_x - from_x) + (to_y - from_y) * (to_y - from_y));
}

static void collapse_onto(struct soul_chain *chain, float x, float y)
{
    int index;

    for (index = 0; index < SOUL_CHAIN_POINTS; index++) {
        chain->x[index] = x;
        chain->y[index] = y;
    }
    chain->head_x = x;
    chain->head_y = y;
}

static void ease_trail(struct soul_chain *chain)
{
    int index;

    for (index = 0; index < SOUL_CHAIN_POINTS; index++) {
        chain->trail_x[index] = chain->trail_x[index] + (chain->x[index] - chain->trail_x[index]) * TRAIL_SHARE_PER_TICK;
        chain->trail_y[index] = chain->trail_y[index] + (chain->y[index] - chain->trail_y[index]) * TRAIL_SHARE_PER_TICK;
    }
}

void soul_chain_rest_at(struct soul_chain *chain, float x, float y)
{
    int index;

    collapse_onto(chain, x, y);
    for (index = 0; index < SOUL_CHAIN_POINTS; index++) {
        chain->trail_x[index] = x;
        chain->trail_y[index] = y;
    }
    chain->state = SOUL_CHAIN_RESTING;
    chain->still_ticks = 0;
    chain->joints_keep_up_with_the_tip = 0;
}

void soul_chain_hold_root(struct soul_chain *chain, float x, float y)
{
    if (chain->state == SOUL_CHAIN_RESTING) {
        collapse_onto(chain, x, y);
    } else {
        chain->x[0] = x;
        chain->y[0] = y;
    }
}

//* native func_020610ac sends the line without touching how its joints follow
void soul_chain_send(struct soul_chain *chain, float head_x, float head_y, float reach)
{
    float length;

    if (chain->state == SOUL_CHAIN_JUMPING || chain->state == SOUL_CHAIN_RETRACTING) {
        return;
    }
    if (chain->state == SOUL_CHAIN_RESTING) {
        collapse_onto(chain, chain->x[0], chain->y[0]);
        chain->state = SOUL_CHAIN_AIMING;
    }
    length = distance_between(chain->x[0], chain->y[0], head_x, head_y);
    if (length > reach) {
        head_x = chain->x[0] + (head_x - chain->x[0]) * reach / length;
        head_y = chain->y[0] + (head_y - chain->y[0]) * reach / length;
    }
    if (head_x != chain->head_x || head_y != chain->head_y) {
        chain->still_ticks = 0;
    }
    chain->head_x = head_x;
    chain->head_y = head_y;
}

//* native func_0205fe2c lets every joint keep up with the tip from the first move until the head moves again
void soul_chain_aim(struct soul_chain *chain, float head_x, float head_y, float reach)
{
    float old_head_x;
    float old_head_y;
    int was_resting;

    old_head_x = chain->head_x;
    old_head_y = chain->head_y;
    was_resting = chain->state == SOUL_CHAIN_RESTING;
    soul_chain_send(chain, head_x, head_y, reach);
    if (was_resting) {
        chain->joints_keep_up_with_the_tip = 1;
    } else if (chain->state == SOUL_CHAIN_AIMING && (chain->head_x != old_head_x || chain->head_y != old_head_y)) {
        chain->joints_keep_up_with_the_tip = 0;
    }
}

void soul_chain_pick(struct soul_chain *chain, float core_x, float core_y)
{
    chain->head_x = core_x;
    chain->head_y = core_y;
    chain->still_ticks = 0;
}

void soul_chain_jump(struct soul_chain *chain, float core_x, float core_y)
{
    chain->x[SOUL_CHAIN_TIP] = core_x;
    chain->y[SOUL_CHAIN_TIP] = core_y;
    chain->state = SOUL_CHAIN_JUMPING;
}

void soul_chain_unlock(struct soul_chain *chain)
{
    chain->head_x = chain->x[SOUL_CHAIN_TIP];
    chain->head_y = chain->y[SOUL_CHAIN_TIP];
    chain->state = SOUL_CHAIN_UNLOCKING;
    chain->still_ticks = 0;
}

static void step_unlocking(struct soul_chain *chain)
{
    float remaining;
    int index;

    chain->still_ticks++;
    if (chain->still_ticks >= UNLOCK_TICKS) {
        soul_chain_rest_at(chain, chain->x[0], chain->y[0]);
        return;
    }
    remaining = 1.0f - (float)((chain->still_ticks << 12) / UNLOCK_TICKS) / 4096.0f;
    for (index = 1; index < SOUL_CHAIN_POINTS; index++) {
        float share;

        share = index == SOUL_CHAIN_TIP ? remaining : remaining * index / SOUL_CHAIN_POINTS;
        chain->x[index] = chain->x[0] + (chain->head_x - chain->x[0]) * share;
        chain->y[index] = chain->y[0] + (chain->head_y - chain->y[0]) * share;
    }
    ease_trail(chain);
}

void soul_chain_connect(struct soul_chain *chain, float core_x, float core_y)
{
    int index;

    chain->x[SOUL_CHAIN_TIP] = core_x;
    chain->y[SOUL_CHAIN_TIP] = core_y;
    for (index = 0; index < SOUL_CHAIN_POINTS; index++) {
        chain->shift_x[index] = 0.0f;
        chain->shift_y[index] = 0.0f;
    }
    chain->state = SOUL_CHAIN_CONNECTED;
    chain->still_ticks = 0;
    chain->shift_seed = 1u;
}

int soul_chain_just_connected(const struct soul_chain *chain)
{
    return chain->state == SOUL_CHAIN_CONNECTED && chain->still_ticks == 0;
}

static float next_shift(struct soul_chain *chain)
{
    static const float shifts[4] = { -1.0f, 1.0f, -2.0f, 2.0f };

    chain->shift_seed = chain->shift_seed * 1103515245u + 12345u;
    return shifts[(chain->shift_seed >> 16) & 3u];
}

//* native func_0206001c in state 4 puts each joint one or two DS pixels off its place, somewhere new each tick
static void step_connected(struct soul_chain *chain)
{
    int index;

    chain->still_ticks++;
    for (index = 1; index < SOUL_CHAIN_TIP; index++) {
        chain->x[index] = chain->x[index] - chain->shift_x[index];
        chain->y[index] = chain->y[index] - chain->shift_y[index];
        chain->shift_x[index] = next_shift(chain);
        chain->shift_y[index] = next_shift(chain);
        chain->x[index] = chain->x[index] + chain->shift_x[index];
        chain->y[index] = chain->y[index] + chain->shift_y[index];
    }
    ease_trail(chain);
}

void soul_chain_retract(struct soul_chain *chain)
{
    chain->state = SOUL_CHAIN_RETRACTING;
}

static void step_aiming(struct soul_chain *chain)
{
    int index;

    if (chain->still_ticks < EASE_TICKS) {
        for (index = 1; index < SOUL_CHAIN_POINTS; index++) {
            float share;
            float target_x;
            float target_y;
            float ease;

            share = (float)index / (float)SOUL_CHAIN_TIP;
            target_x = chain->x[0] + (chain->head_x - chain->x[0]) * share;
            target_y = chain->y[0] + (chain->head_y - chain->y[0]) * share;
            ease = chain->joints_keep_up_with_the_tip ? ease_of_joint[SOUL_CHAIN_TIP] : ease_of_joint[index];
            chain->x[index] = chain->x[index] + (target_x - chain->x[index]) * ease;
            chain->y[index] = chain->y[index] + (target_y - chain->y[index]) * ease;
        }
    }
    chain->still_ticks = chain->still_ticks + 1;
    for (index = 0; index < SOUL_CHAIN_POINTS; index++) {
        chain->trail_x[index] = chain->x[index];
        chain->trail_y[index] = chain->y[index];
    }
}

static void step_jumping(struct soul_chain *chain)
{
    float old_x[SOUL_CHAIN_POINTS];
    float old_y[SOUL_CHAIN_POINTS];
    int index;

    for (index = 0; index < SOUL_CHAIN_POINTS; index++) {
        old_x[index] = chain->x[index];
        old_y[index] = chain->y[index];
    }
    for (index = SOUL_CHAIN_TIP - 1; index >= 0; index--) {
        chain->x[index] = chain->x[index + 1] + (old_x[index] - old_x[index + 1]) * link_shrink[SOUL_CHAIN_TIP - 1 - index];
        chain->y[index] = chain->y[index + 1] + (old_y[index] - old_y[index + 1]) * link_shrink[SOUL_CHAIN_TIP - 1 - index];
    }
    if (distance_between(chain->x[0], chain->y[0], chain->x[SOUL_CHAIN_TIP], chain->y[SOUL_CHAIN_TIP]) < CHAIN_GONE_DS_PIXELS) {
        collapse_onto(chain, chain->x[SOUL_CHAIN_TIP], chain->y[SOUL_CHAIN_TIP]);
        chain->state = SOUL_CHAIN_RESTING;
    }
    ease_trail(chain);
}

static void step_retracting(struct soul_chain *chain)
{
    float old_x[SOUL_CHAIN_POINTS];
    float old_y[SOUL_CHAIN_POINTS];
    int index;

    for (index = 0; index < SOUL_CHAIN_POINTS; index++) {
        old_x[index] = chain->x[index];
        old_y[index] = chain->y[index];
    }
    for (index = 1; index < SOUL_CHAIN_POINTS; index++) {
        chain->x[index] = chain->x[index - 1] + (old_x[index] - old_x[index - 1]) * link_shrink[SOUL_CHAIN_POINTS - index];
        chain->y[index] = chain->y[index - 1] + (old_y[index] - old_y[index - 1]) * link_shrink[SOUL_CHAIN_POINTS - index];
    }
    if (distance_between(chain->x[0], chain->y[0], chain->x[SOUL_CHAIN_TIP], chain->y[SOUL_CHAIN_TIP]) < CHAIN_GONE_DS_PIXELS) {
        collapse_onto(chain, chain->x[0], chain->y[0]);
        chain->state = SOUL_CHAIN_RESTING;
    }
    ease_trail(chain);
}

void soul_chain_step(struct soul_chain *chain)
{
    switch (chain->state) {
    case SOUL_CHAIN_AIMING:
        step_aiming(chain);
        break;
    case SOUL_CHAIN_JUMPING:
        step_jumping(chain);
        break;
    case SOUL_CHAIN_UNLOCKING:
        step_unlocking(chain);
        break;
    case SOUL_CHAIN_CONNECTED:
        step_connected(chain);
        break;
    case SOUL_CHAIN_RETRACTING:
        step_retracting(chain);
        break;
    default:
        ease_trail(chain);
        break;
    }
}

int soul_chain_tip_is_at_head(const struct soul_chain *chain)
{
    return distance_between(chain->x[SOUL_CHAIN_TIP], chain->y[SOUL_CHAIN_TIP], chain->head_x, chain->head_y) < TIP_MEETS_HEAD_DS_PIXELS;
}

static float cloud_fraction(unsigned int seed, unsigned int salt)
{
    unsigned int value;

    value = (seed * 31u + salt) * 2654435761u;
    value = value ^ (value >> 13);
    return (float)((value >> 8) & 1023u) / 1023.0f;
}

float soul_seeded_fraction(unsigned int seed, unsigned int salt)
{
    return cloud_fraction(seed, salt);
}

unsigned int soul_animation_step(unsigned int age_ticks)
{
    return age_ticks / SOUL_TICKS_PER_ANIMATION_STEP;
}

#define SOUL_TWO_PI 6.2831853f
#define SOUL_BASE_RISE 4.0f
#define SOUL_BASE_RADIUS 28.0f
#define SOUL_BASE_LUMP_COUNT 7u
#define SOUL_BASE_LUMP_REACH 13.0f
#define SOUL_BASE_LUMP_JITTER 3.0f
#define SOUL_BASE_LUMP_RADIUS 19.0f
#define SOUL_WISP_COUNT 10u
#define SOUL_WISP_LIFE_STEPS 15u
#define SOUL_WISP_START_RISE 22.0f
#define SOUL_WISP_RISE 70.0f
#define SOUL_WISP_SWAY_TURNS 5.0f
#define SOUL_WISP_SWAY_NEAR 1.5f
#define SOUL_WISP_SWAY_FAR 13.0f
#define SOUL_WISP_RADIUS_LEAST 13.0f
#define SOUL_WISP_RADIUS_SPREAD 10.0f
#define SOUL_WISP_RADIUS_SMALLEST 1.0f

int soul_body_blobs(float x, float y, float scale, unsigned int step, struct soul_chain_blob *blobs)
{
    unsigned int index;
    int count;

    count = 0;
    for (index = 0; index < SOUL_WISP_COUNT; index++) {
        unsigned int age;
        unsigned int seed;
        float along;
        float rise;
        float sway;
        float radius;

        age = step + index * SOUL_WISP_LIFE_STEPS / SOUL_WISP_COUNT;
        seed = index * 97u + (age / SOUL_WISP_LIFE_STEPS) * 13u;
        along = (float)(age % SOUL_WISP_LIFE_STEPS) / (float)SOUL_WISP_LIFE_STEPS;
        rise = SOUL_WISP_START_RISE + SOUL_WISP_RISE * along * (0.75f + 0.5f * cloud_fraction(seed, 2u));
        sway = sinf(cloud_fraction(seed, 3u) * SOUL_TWO_PI + along * SOUL_WISP_SWAY_TURNS) * (SOUL_WISP_SWAY_NEAR + SOUL_WISP_SWAY_FAR * along);
        radius = (SOUL_WISP_RADIUS_LEAST + cloud_fraction(seed, 1u) * SOUL_WISP_RADIUS_SPREAD) * (1.0f - along);
        if (radius >= SOUL_WISP_RADIUS_SMALLEST) {
            blobs[count].x = x + sway * scale;
            blobs[count].y = y - rise * scale;
            blobs[count].radius = radius * scale;
            count++;
        }
    }
    blobs[count].x = x;
    blobs[count].y = y - SOUL_BASE_RISE * scale;
    blobs[count].radius = SOUL_BASE_RADIUS * scale;
    count++;
    for (index = 0; index < SOUL_BASE_LUMP_COUNT; index++) {
        float angle;
        float reach;

        angle = (float)index * SOUL_TWO_PI / (float)SOUL_BASE_LUMP_COUNT + cloud_fraction(step, index) * 0.5f;
        reach = SOUL_BASE_LUMP_REACH + cloud_fraction(step, index + 16u) * SOUL_BASE_LUMP_JITTER;
        blobs[count].x = x + cosf(angle) * reach * scale;
        blobs[count].y = y + (sinf(angle) * reach - SOUL_BASE_RISE) * scale;
        blobs[count].radius = SOUL_BASE_LUMP_RADIUS * scale;
        count++;
    }
    return count;
}
