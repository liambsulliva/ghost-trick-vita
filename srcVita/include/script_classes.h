#ifndef SCRIPT_CLASSES_H
#define SCRIPT_CLASSES_H

#define SCRIPT_CLASS_HUM_COMMON 0x5a390072u
#define SCRIPT_CLASS_HUMAN 0x1dc76216u
#define SCRIPT_CLASS_HUM_FRONT 0x2940cb39u
#define SCRIPT_CLASS_HUM_SOUL_VISION 0x4da5dd31u
#define SCRIPT_CLASS_GIMMICK 0x5a19ae45u
#define SCRIPT_CLASS_HUM_PAST_DEAD 0x531e576eu
#define SCRIPT_CLASS_GMK_COMMON_SP 0x42ffa903u
#define SCRIPT_CLASS_GMK_SOUL_VISION 0x6309aa5au
#define SCRIPT_CLASS_GMK_COMMON_DEAD_SOUL_VIEW 0x5f599f93u
#define SCRIPT_CLASS_GMK_STEALTH 0x44ffc5e2u
#define SCRIPT_CLASS_SCR_OBJ 0x45427fc2u
#define SCRIPT_CLASS_GMK_COMMON_DEAD 0x6743e879u
#define SCRIPT_CLASS_HUM_PAST_DEAD_MISSILE 0x6dafaf53u
#define SCRIPT_CLASS_GMK_SOUL_DEAD 0x239ff6e5u
#define SCRIPT_CLASS_GMK_SOUL_DEAD_MISSILE 0x1d2e0ed8u
#define SCRIPT_CLASS_GMK_COLOR_SHARED_MASTER 0x7321cb17u
#define SCRIPT_CLASS_GMK_COLOR_SHARED_SLAVE 0x79aa254cu
#define SCRIPT_CLASS_GMK_GLOBE_JUNGLE 0x601aee47u
#define SCRIPT_CLASS_GMK_GLOBE_JUNGLE_SLAVE 0x019fc802u
#define SCRIPT_CLASS_EFFECT_NEON_A 0x18a69a8cu
#define SCRIPT_CLASS_EFFECT_NEON_B 0x64b0a457u

int script_class_is_human(unsigned int class_id);
int script_class_is_gimmick(unsigned int class_id);
int script_class_is_a_shared_part_of(unsigned int class_id, unsigned int master_class_id);
int script_class_is_past_dead(unsigned int class_id);
int script_class_is_soul_start(unsigned int class_id);
int script_class_wears_the_dead_look(unsigned int class_id);
unsigned int script_class_of_soul_style(unsigned int class_id);
int script_class_draws_in_living_view(unsigned int class_id);
int script_class_draws_in_soul_view(unsigned int class_id);
int script_class_needs_a_ghost_view_look(unsigned int class_id);
int script_class_default_level(unsigned int class_id);
int script_class_light_pixels_per_tick(unsigned int class_id);
const char *script_class_light_animation(unsigned int class_id);
int script_class_layer(unsigned int class_id, int level, int creation_index);

#endif
