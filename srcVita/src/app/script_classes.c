#include <stddef.h>
#include "scene_stage.h"
#include "script_classes.h"

#define DEFAULT_LEVEL_FOR_HUMAN 6
#define DEFAULT_LEVEL_FOR_DEAD_GIMMICK 4
#define DEFAULT_LEVEL_FOR_GIMMICK 9
#define DEFAULT_LEVEL_FOR_SCENERY 0
#define LAYER_PER_LEVEL 256
#define HIGHEST_LEVEL 15
#define LEVEL_OVER_EVERY_OBJECT (-1)
#define CREATION_INDEX_TOP 255

enum class_family {
    FAMILY_HUMAN,
    FAMILY_GIMMICK,
    FAMILY_OTHER
};

enum class_views {
    VIEWS_NONE,
    VIEWS_LIVING,
    VIEWS_GHOST,
    VIEWS_BOTH
};

struct native_class {
    unsigned int class_id;
    enum class_family family;
    enum class_views views;
};

//* every class native builds on uScript2d, with the views its draw slot shows it in, and a human's ghost view picture is its orange outline (func_0205c668)
static const struct native_class native_classes[] = {
    { SCRIPT_CLASS_HUMAN, FAMILY_HUMAN, VIEWS_BOTH },
    { SCRIPT_CLASS_HUM_COMMON, FAMILY_HUMAN, VIEWS_BOTH },
    { SCRIPT_CLASS_HUM_FRONT, FAMILY_HUMAN, VIEWS_BOTH },
    { SCRIPT_CLASS_HUM_SOUL_VISION, FAMILY_HUMAN, VIEWS_GHOST },
    { SCRIPT_CLASS_HUM_PAST_DEAD, FAMILY_HUMAN, VIEWS_NONE },
    { SCRIPT_CLASS_HUM_PAST_DEAD_MISSILE, FAMILY_HUMAN, VIEWS_NONE },
    { SCRIPT_CLASS_GIMMICK, FAMILY_GIMMICK, VIEWS_BOTH },
    { 0x789c5740u, FAMILY_GIMMICK, VIEWS_BOTH },
    { SCRIPT_CLASS_GMK_COMMON_SP, FAMILY_GIMMICK, VIEWS_BOTH },
    { 0x4d5b0354u, FAMILY_GIMMICK, VIEWS_BOTH },
    { 0x07a51afeu, FAMILY_GIMMICK, VIEWS_BOTH },
    { 0x4080f0cdu, FAMILY_GIMMICK, VIEWS_BOTH },
    { 0x12bdf673u, FAMILY_GIMMICK, VIEWS_BOTH },
    { 0x5984ef37u, FAMILY_GIMMICK, VIEWS_BOTH },
    { SCRIPT_CLASS_GMK_COLOR_SHARED_MASTER, FAMILY_GIMMICK, VIEWS_BOTH },
    { SCRIPT_CLASS_GMK_COLOR_SHARED_SLAVE, FAMILY_GIMMICK, VIEWS_BOTH },
    { SCRIPT_CLASS_GMK_GLOBE_JUNGLE, FAMILY_GIMMICK, VIEWS_BOTH },
    { SCRIPT_CLASS_GMK_GLOBE_JUNGLE_SLAVE, FAMILY_GIMMICK, VIEWS_BOTH },
    { 0x2981d97eu, FAMILY_GIMMICK, VIEWS_BOTH },
    { 0x488e7fabu, FAMILY_GIMMICK, VIEWS_BOTH },
    { 0x2e49526bu, FAMILY_GIMMICK, VIEWS_BOTH },
    { SCRIPT_CLASS_GMK_SOUL_DEAD, FAMILY_GIMMICK, VIEWS_BOTH },
    { SCRIPT_CLASS_GMK_SOUL_DEAD_MISSILE, FAMILY_GIMMICK, VIEWS_BOTH },
    { SCRIPT_CLASS_GMK_COMMON_DEAD, FAMILY_GIMMICK, VIEWS_BOTH },
    { SCRIPT_CLASS_GMK_COMMON_DEAD_SOUL_VIEW, FAMILY_GIMMICK, VIEWS_GHOST },
    { SCRIPT_CLASS_GMK_SOUL_VISION, FAMILY_GIMMICK, VIEWS_GHOST },
    { SCRIPT_CLASS_GMK_STEALTH, FAMILY_GIMMICK, VIEWS_LIVING },
    { SCRIPT_CLASS_SCR_OBJ, FAMILY_OTHER, VIEWS_LIVING },
};

static const struct native_class *find_native_class(unsigned int class_id)
{
    unsigned int index;

    for (index = 0; index < sizeof(native_classes) / sizeof(native_classes[0]); index++) {
        if (native_classes[index].class_id == class_id) {
            return &native_classes[index];
        }
    }
    return NULL;
}

//* native func_0205c668 gives every uHuman the orange outline, and a past-dead body draws nothing of its own
int script_class_is_human(unsigned int class_id)
{
    const struct native_class *found;

    found = find_native_class(class_id);
    return found != NULL && found->family == FAMILY_HUMAN && found->views != VIEWS_NONE;
}

int script_class_is_gimmick(unsigned int class_id)
{
    const struct native_class *found;

    found = find_native_class(class_id);
    return found != NULL && found->family == FAMILY_GIMMICK;
}

//* native func_020530d4 hands the master's active look to every part of its class
int script_class_is_a_shared_part_of(unsigned int class_id, unsigned int master_class_id)
{
    return (class_id == SCRIPT_CLASS_GMK_GLOBE_JUNGLE_SLAVE && master_class_id == SCRIPT_CLASS_GMK_GLOBE_JUNGLE)
        || (class_id == SCRIPT_CLASS_GMK_COLOR_SHARED_SLAVE && master_class_id == SCRIPT_CLASS_GMK_COLOR_SHARED_MASTER);
}

int script_class_is_past_dead(unsigned int class_id)
{
    return class_id == SCRIPT_CLASS_HUM_PAST_DEAD || class_id == SCRIPT_CLASS_HUM_PAST_DEAD_MISSILE;
}

int script_class_is_soul_start(unsigned int class_id)
{
    return class_id == SCRIPT_CLASS_GMK_SOUL_DEAD || class_id == SCRIPT_CLASS_GMK_SOUL_DEAD_MISSILE;
}

//* native uGmkCommonDead and uGmkCommonDeadSV give slot 14 the dead look (func_02053010) where other gimmicks put the plain look back (func_02059cac)
int script_class_wears_the_dead_look(unsigned int class_id)
{
    return class_id == SCRIPT_CLASS_GMK_COMMON_DEAD || class_id == SCRIPT_CLASS_GMK_COMMON_DEAD_SOUL_VIEW;
}

unsigned int script_class_of_soul_style(unsigned int class_id)
{
    return script_class_is_human(class_id) ? SCRIPT_CLASS_HUM_COMMON : class_id;
}

int script_class_draws_in_living_view(unsigned int class_id)
{
    const struct native_class *found;

    found = find_native_class(class_id);
    return found == NULL || found->views == VIEWS_BOTH || found->views == VIEWS_LIVING;
}

int script_class_draws_in_soul_view(unsigned int class_id)
{
    const struct native_class *found;

    found = find_native_class(class_id);
    return found == NULL || found->views == VIEWS_BOTH || found->views == VIEWS_GHOST;
}

int script_class_needs_a_ghost_view_look(unsigned int class_id)
{
    return (script_class_is_gimmick(class_id) || script_class_is_human(class_id)) && script_class_draws_in_soul_view(class_id);
}

struct passing_light {
    unsigned int class_id;
    const char *animation_name;
    int level;
    int pixels_per_tick;
};

//* native func_020559a8 and func_020559f8 set the level and the speed of each
static const struct passing_light passing_lights[] = {
    { SCRIPT_CLASS_EFFECT_NEON_A, "neon_a", 11, 7 },
    { SCRIPT_CLASS_EFFECT_NEON_B, "neon_b", 10, 9 },
};

static const struct passing_light *find_passing_light(unsigned int class_id)
{
    unsigned int index;

    for (index = 0; index < sizeof(passing_lights) / sizeof(passing_lights[0]); index++) {
        if (passing_lights[index].class_id == class_id) {
            return &passing_lights[index];
        }
    }
    return NULL;
}

int script_class_light_pixels_per_tick(unsigned int class_id)
{
    const struct passing_light *light;

    light = find_passing_light(class_id);
    return light == NULL ? 0 : light->pixels_per_tick;
}

const char *script_class_light_animation(unsigned int class_id)
{
    const struct passing_light *light;

    light = find_passing_light(class_id);
    return light == NULL ? NULL : light->animation_name;
}

//* native func_02059c1c gives 6 to every class built on uHuman, and uScrObj sets no level (func_020595fc), so it keeps the 0 its cleared memory starts with
int script_class_default_level(unsigned int class_id)
{
    const struct native_class *found;

    if (find_passing_light(class_id) != NULL) {
        return find_passing_light(class_id)->level;
    }
    found = find_native_class(class_id);
    if (found != NULL && found->family == FAMILY_HUMAN) {
        return DEFAULT_LEVEL_FOR_HUMAN;
    }
    if (class_id == SCRIPT_CLASS_SCR_OBJ) {
        return DEFAULT_LEVEL_FOR_SCENERY;
    }
    return class_id == SCRIPT_CLASS_GMK_COMMON_DEAD ? DEFAULT_LEVEL_FOR_DEAD_GIMMICK : DEFAULT_LEVEL_FOR_GIMMICK;
}

//* native's uPastDeadSprite (func_0202966c) draws on the 3D layer with the soul, over every object whatever level its script gives it
int script_class_layer(unsigned int class_id, int level, int creation_index)
{
    int front;

    //* native func_02053ca8 gives uHumFront background priority 0, in front of the 3D layer that holds the fades
    front = class_id == SCRIPT_CLASS_HUM_FRONT ? SCENE_LAYER_OVER_THE_FADES : 0;
    if (script_class_is_past_dead(class_id)) {
        level = LEVEL_OVER_EVERY_OBJECT;
    }
    return front + (HIGHEST_LEVEL - level) * LAYER_PER_LEVEL + (CREATION_INDEX_TOP - creation_index);
}
