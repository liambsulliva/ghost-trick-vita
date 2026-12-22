#include "scene_stage.h"
#include "script_classes.h"
#include "test_support.h"

static void test_both_human_classes_are_human_and_share_the_orange_style(void)
{
    CHECK(script_class_is_human(SCRIPT_CLASS_HUM_COMMON));
    CHECK(script_class_is_human(SCRIPT_CLASS_HUMAN));
    CHECK(!script_class_is_human(SCRIPT_CLASS_SCR_OBJ));
    CHECK_INT((int)script_class_of_soul_style(SCRIPT_CLASS_HUMAN), (int)SCRIPT_CLASS_HUM_COMMON);
    CHECK_INT(script_class_default_level(SCRIPT_CLASS_HUMAN), 6);
    CHECK_INT(script_class_default_level(SCRIPT_CLASS_GMK_COMMON_DEAD), 4);
    CHECK_INT(script_class_default_level(SCRIPT_CLASS_SCR_OBJ), 0);
}

static void test_past_dead_bodies_never_draw_as_sprites(void)
{
    CHECK(!script_class_draws_in_living_view(SCRIPT_CLASS_HUM_PAST_DEAD));
    CHECK(!script_class_draws_in_soul_view(SCRIPT_CLASS_HUM_PAST_DEAD));
}

static void test_view_only_classes(void)
{
    CHECK(!script_class_draws_in_living_view(SCRIPT_CLASS_GMK_SOUL_VISION));
    CHECK(script_class_draws_in_soul_view(SCRIPT_CLASS_GMK_SOUL_VISION));
    CHECK(script_class_draws_in_living_view(SCRIPT_CLASS_SCR_OBJ));
    CHECK(!script_class_draws_in_soul_view(SCRIPT_CLASS_SCR_OBJ));
    CHECK(!script_class_draws_in_soul_view(SCRIPT_CLASS_GMK_STEALTH));
    CHECK(!script_class_draws_in_living_view(SCRIPT_CLASS_GMK_COMMON_DEAD_SOUL_VIEW));
    CHECK(script_class_draws_in_living_view(SCRIPT_CLASS_HUMAN));
    CHECK(script_class_draws_in_soul_view(SCRIPT_CLASS_HUMAN));
}

struct native_row {
    unsigned int class_id;
    int in_living_view;
    int in_ghost_view;
    int is_gimmick;
    int level;
};

//* the views come from slot 7 of each native method table
static const struct native_row native_rows[] = {
    { 0x1dc76216u, 1, 1, 0, 6 },
    { 0x5a390072u, 1, 1, 0, 6 },
    { 0x2940cb39u, 1, 1, 0, 6 },
    { 0x4da5dd31u, 0, 1, 0, 6 },
    { 0x531e576eu, 0, 0, 0, 6 },
    { 0x6dafaf53u, 0, 0, 0, 6 },
    { 0x45427fc2u, 1, 0, 0, 0 },
    { 0x5a19ae45u, 1, 1, 1, 9 },
    { 0x789c5740u, 1, 1, 1, 9 },
    { 0x42ffa903u, 1, 1, 1, 9 },
    { 0x4d5b0354u, 1, 1, 1, 9 },
    { 0x07a51afeu, 1, 1, 1, 9 },
    { 0x4080f0cdu, 1, 1, 1, 9 },
    { 0x12bdf673u, 1, 1, 1, 9 },
    { 0x5984ef37u, 1, 1, 1, 9 },
    { 0x7321cb17u, 1, 1, 1, 9 },
    { 0x79aa254cu, 1, 1, 1, 9 },
    { 0x601aee47u, 1, 1, 1, 9 },
    { 0x019fc802u, 1, 1, 1, 9 },
    { 0x2981d97eu, 1, 1, 1, 9 },
    { 0x488e7fabu, 1, 1, 1, 9 },
    { 0x2e49526bu, 1, 1, 1, 9 },
    { 0x239ff6e5u, 1, 1, 1, 9 },
    { 0x1d2e0ed8u, 1, 1, 1, 9 },
    { 0x6743e879u, 1, 1, 1, 4 },
    { 0x5f599f93u, 0, 1, 1, 9 },
    { 0x6309aa5au, 0, 1, 1, 9 },
    { 0x44ffc5e2u, 1, 0, 1, 9 },
};

static void test_every_native_class_draws_in_the_views_its_draw_slot_names(void)
{
    unsigned int index;

    for (index = 0; index < sizeof(native_rows) / sizeof(native_rows[0]); index++) {
        const struct native_row *row;

        row = &native_rows[index];
        CHECK_INT(script_class_draws_in_living_view(row->class_id), row->in_living_view);
        CHECK_INT(script_class_draws_in_soul_view(row->class_id), row->in_ghost_view);
        CHECK_INT(script_class_is_gimmick(row->class_id), row->is_gimmick);
        CHECK_INT(script_class_default_level(row->class_id), row->level);
    }
}

static void test_every_human_with_a_ghost_view_wears_the_human_orange(void)
{
    static const unsigned int humans[] = { SCRIPT_CLASS_HUMAN, SCRIPT_CLASS_HUM_COMMON, SCRIPT_CLASS_HUM_FRONT, SCRIPT_CLASS_HUM_SOUL_VISION };
    unsigned int index;

    for (index = 0; index < sizeof(humans) / sizeof(humans[0]); index++) {
        CHECK(script_class_is_human(humans[index]));
        CHECK(script_class_needs_a_ghost_view_look(humans[index]));
        CHECK_INT((int)script_class_of_soul_style(humans[index]), (int)SCRIPT_CLASS_HUM_COMMON);
    }
    CHECK(!script_class_is_human(SCRIPT_CLASS_HUM_PAST_DEAD));
    CHECK(!script_class_needs_a_ghost_view_look(SCRIPT_CLASS_HUM_PAST_DEAD));
    CHECK(script_class_needs_a_ghost_view_look(SCRIPT_CLASS_GMK_SOUL_VISION));
    CHECK(!script_class_needs_a_ghost_view_look(SCRIPT_CLASS_GMK_STEALTH));
    CHECK(!script_class_needs_a_ghost_view_look(SCRIPT_CLASS_SCR_OBJ));
}

//* the tablecloth of the last party hides the legs of everyone at the table
static void test_scenery_without_a_level_stands_in_front_of_people_and_props(void)
{
    static const unsigned int behind[] = { SCRIPT_CLASS_HUMAN, SCRIPT_CLASS_HUM_COMMON, SCRIPT_CLASS_GIMMICK, SCRIPT_CLASS_GMK_COMMON_DEAD };
    int scenery;
    unsigned int index;

    scenery = script_class_layer(SCRIPT_CLASS_SCR_OBJ, script_class_default_level(SCRIPT_CLASS_SCR_OBJ), 200);
    for (index = 0; index < sizeof(behind) / sizeof(behind[0]); index++) {
        CHECK(scenery > script_class_layer(behind[index], script_class_default_level(behind[index]), 0));
    }
    CHECK(scenery < SCENE_LAYER_OVER_THE_FADES);
}

static void test_only_a_front_human_stands_over_the_fades(void)
{
    unsigned int index;

    for (index = 0; index < sizeof(native_rows) / sizeof(native_rows[0]); index++) {
        CHECK_INT(script_class_layer(native_rows[index].class_id, 0, 0) >= SCENE_LAYER_OVER_THE_FADES, native_rows[index].class_id == SCRIPT_CLASS_HUM_FRONT);
    }
    CHECK(script_class_layer(SCRIPT_CLASS_HUM_FRONT, 15, 255) >= SCENE_LAYER_OVER_THE_FADES);
}

int main(void)
{
    test_every_human_with_a_ghost_view_wears_the_human_orange();
    test_only_a_front_human_stands_over_the_fades();
    test_scenery_without_a_level_stands_in_front_of_people_and_props();
    test_every_native_class_draws_in_the_views_its_draw_slot_names();
    test_both_human_classes_are_human_and_share_the_orange_style();
    test_past_dead_bodies_never_draw_as_sprites();
    test_view_only_classes();
    return test_finish("unit/script_classes");
}
