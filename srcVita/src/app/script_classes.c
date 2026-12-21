#include <stddef.h>
#include "script_classes.h"

#define DEFAULT_LEVEL_FOR_HUMAN 6
#define DEFAULT_LEVEL_FOR_DEAD_GIMMICK 4
#define DEFAULT_LEVEL_FOR_GIMMICK 9
#define LAYER_PER_LEVEL 256
#define HIGHEST_LEVEL 15
#define LEVEL_OVER_EVERY_OBJECT (-1)
#define CREATION_INDEX_TOP 255

int script_class_is_human(unsigned int class_id)
{
    return class_id == SCRIPT_CLASS_HUM_COMMON || class_id == SCRIPT_CLASS_HUMAN;
}

static const unsigned int gimmick_classes[] = {
    0x789c5740u, 0x5984ef37u, 0x7321cb17u, 0x79aa254cu, 0x6743e879u, 0x5f599f93u, 0x4080f0cdu,
    0x42ffa903u, 0x4d5b0354u, 0x12bdf673u, 0x2981d97eu, 0x601aee47u, 0x019fc802u, 0x488e7fabu,
    0x07a51afeu, 0x2e49526bu, 0x6309aa5au, 0x44ffc5e2u, 0x239ff6e5u, 0x1d2e0ed8u,
};

int script_class_is_gimmick(unsigned int class_id)
{
    unsigned int index;

    for (index = 0; index < sizeof(gimmick_classes) / sizeof(gimmick_classes[0]); index++) {
        if (gimmick_classes[index] == class_id) {
            return 1;
        }
    }
    return 0;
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
    return class_id != SCRIPT_CLASS_GMK_SOUL_VISION && class_id != SCRIPT_CLASS_GMK_COMMON_DEAD_SOUL_VIEW && !script_class_is_past_dead(class_id);
}

int script_class_draws_in_soul_view(unsigned int class_id)
{
    return class_id != SCRIPT_CLASS_SCR_OBJ && class_id != SCRIPT_CLASS_GMK_STEALTH && !script_class_is_past_dead(class_id);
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

int script_class_default_level(unsigned int class_id)
{
    if (find_passing_light(class_id) != NULL) {
        return find_passing_light(class_id)->level;
    }
    if (script_class_is_human(class_id)) {
        return DEFAULT_LEVEL_FOR_HUMAN;
    }
    return class_id == SCRIPT_CLASS_GMK_COMMON_DEAD ? DEFAULT_LEVEL_FOR_DEAD_GIMMICK : DEFAULT_LEVEL_FOR_GIMMICK;
}

//* native's uPastDeadSprite (func_0202966c) draws on the 3D layer with the soul, over every object whatever level its script gives it
int script_class_layer(unsigned int class_id, int level, int creation_index)
{
    if (script_class_is_past_dead(class_id)) {
        level = LEVEL_OVER_EVERY_OBJECT;
    }
    return (HIGHEST_LEVEL - level) * LAYER_PER_LEVEL + (CREATION_INDEX_TOP - creation_index);
}
