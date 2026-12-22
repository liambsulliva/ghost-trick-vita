#include <math.h>
#include <string.h>
#include "animation_library.h"
#include "fakes/fake_platform.h"
#include "fakes/fake_reader.h"
#include "fakes/fake_renderer.h"
#include "fakes/fake_texture_files.h"
#include "scene_stage.h"
#include "scene_view.h"
#include "script_classes.h"
#include "script_machine.h"
#include "script_tables.h"
#include "texture_cache.h"
#include "test_support.h"

#define PLAIN_GIMMICK 0x789c5740u
#define FORCE_BLUE 0x4080f0cdu
#define GHOST_VIEW_ONLY_HUMAN 0x4da5dd31u
#define UNKNOWN_CLASS 0x11110001u

static const char ds_soul[] =
    "owner a\n"
    "class 4da5dd31 1 0.6 0.1 0.5 1 0\n"
    "class 4080f0cd 0.1 0.3 0.5 1 1 0\n"
    "class 019fc802 0.1 0.3 0.5 1 1 0\n"
    "object active 0.6 0.7 1 1 1 0\n"
    "object dead 0.2 0.1 1 1 1 0\n"
    "object phone_view 0.8 0.1 0.1 1 1 0\n"
    "object coreless 1 0 0 1 2 1\n";
static const char remastered_soul[] = "owner a\nclass 4080f0cd 0.17 0.41 0.66 1 1 0\nclass 5a390072 0.7 0.38 0.03 1 1 0\nobject phone_view 0.85 0.12 0.07 1 1 1\nobject coreless 1 0.1 0.02 1 2 1\n";

static struct script_tables tables;
static struct script_machine machine;
static int ds_art;
static enum script_soul_look look_of[3];

static int is_outlined[3];

static int ds_art_is_on(void) { return ds_art; }

static void on_outlined(const char *object_name)
{
    if (object_name == NULL) {
        memset(is_outlined, 0, sizeof(is_outlined));
        return;
    }
    is_outlined[object_name[0] - 'a'] = 1;
}

static void on_styled(const char *object_name, unsigned int class_id, int has_core, enum script_soul_look look, int is_dead, int is_scripted_view)
{
    (void)class_id;
    (void)has_core;
    (void)is_dead;
    (void)is_scripted_view;
    look_of[object_name[0] - 'a'] = look;
}

static const struct script_outputs outputs = { .ds_art_is_on = ds_art_is_on, .soul_object_styled = on_styled, .soul_object_outlined = on_outlined };

static void read_soul(const char *text)
{
    memset(&tables, 0, sizeof(tables));
    CHECK(script_tables_read_soul(&tables, text, strlen(text)));
}

static const char *plain_look(unsigned int class_id, int has_core)
{
    const struct script_soul_style *style;

    style = script_tables_soul_style(&tables, class_id, 0, has_core, SCRIPT_SOUL_LOOK_PLAIN, 0);
    return style == NULL ? "none" : (style->object_name[0] == '\0' ? "class" : style->object_name);
}

static const char *phone_look(unsigned int class_id, int has_core)
{
    const struct script_soul_style *style;

    style = script_tables_phone_view_style(&tables, class_id, has_core);
    return style == NULL ? "none" : (style->object_name[0] == '\0' ? "class" : style->object_name);
}

static void test_an_object_with_no_core_is_painted_by_its_brightness_in_the_ds_set(void)
{
    read_soul(ds_soul);
    CHECK(strcmp(plain_look(PLAIN_GIMMICK, 0), "coreless") == 0);
    CHECK(strcmp(plain_look(PLAIN_GIMMICK, 1), "class") == 0);
    CHECK(strcmp(plain_look(FORCE_BLUE, 0), "class") == 0);
    CHECK(strcmp(plain_look(SCRIPT_CLASS_GMK_GLOBE_JUNGLE_SLAVE, 0), "class") == 0);
    CHECK(strcmp(plain_look(UNKNOWN_CLASS, 0), "none") == 0);
    CHECK(strcmp(phone_look(PLAIN_GIMMICK, 0), "coreless") == 0);
    CHECK(strcmp(phone_look(PLAIN_GIMMICK, 1), "phone_view") == 0);
    CHECK(strcmp(phone_look(FORCE_BLUE, 0), "phone_view") == 0);
    CHECK(strcmp(phone_look(GHOST_VIEW_ONLY_HUMAN, 0), "class") == 0);
    CHECK(strcmp(phone_look(UNKNOWN_CLASS, 0), "none") == 0);
    CHECK_INT(script_tables_soul_style(&tables, PLAIN_GIMMICK, 0, 0, SCRIPT_SOUL_LOOK_PLAIN, 0)->paint, SCENE_SOUL_PAINT_BRIGHTNESS);
    CHECK_INT(script_tables_soul_style(&tables, PLAIN_GIMMICK, 0, 0, SCRIPT_SOUL_LOOK_PLAIN, 0)->turns_with_ghost, 1);
}

static void test_the_remastered_set_paints_a_plain_object_by_its_brightness_too(void)
{
    read_soul(remastered_soul);
    CHECK(strcmp(plain_look(PLAIN_GIMMICK, 0), "coreless") == 0);
    CHECK(strcmp(plain_look(SCRIPT_CLASS_GMK_SOUL_VISION, 0), "coreless") == 0);
    CHECK(strcmp(plain_look(PLAIN_GIMMICK, 1), "class") == 0);
    CHECK(strcmp(phone_look(PLAIN_GIMMICK, 0), "coreless") == 0);
    CHECK(strcmp(phone_look(PLAIN_GIMMICK, 1), "phone_view") == 0);
    CHECK(strcmp(phone_look(UNKNOWN_CLASS, 0), "none") == 0);
}

static void test_every_human_is_orange_in_both_ghost_views(void)
{
    static const unsigned int humans[] = { SCRIPT_CLASS_HUM_COMMON, SCRIPT_CLASS_HUMAN, SCRIPT_CLASS_HUM_FRONT, SCRIPT_CLASS_HUM_SOUL_VISION };
    unsigned int index;

    read_soul(remastered_soul);
    for (index = 0; index < sizeof(humans) / sizeof(humans[0]) * 2; index++) {
        const struct script_soul_style *style;

        style = script_tables_ghost_view_style(&tables, humans[index / 2], 1, SCRIPT_SOUL_LOOK_PLAIN, 0, (int)(index % 2));
        CHECK(style != NULL && style->object_name[0] == '\0' && style->class_id == SCRIPT_CLASS_HUM_COMMON);
    }
}

static void place(int index, const char *name, unsigned int class_id)
{
    machine.objects[index].name = name;
    machine.objects[index].actor.exists = 1;
    machine.objects[index].actor.has_core = index == 0;
    machine.objects[index].actor.class_id = class_id;
}

static void test_the_parts_of_a_shared_object_take_its_active_look_in_both_sets(void)
{
    script_machine_init(&machine, &outputs, SCRIPT_TIMING_REMASTER, NULL);
    machine.object_count = 3;
    place(0, "a", SCRIPT_CLASS_GMK_GLOBE_JUNGLE);
    place(1, "b", SCRIPT_CLASS_GMK_GLOBE_JUNGLE_SLAVE);
    place(2, "c", PLAIN_GIMMICK);
    script_soul_set_first_core(&machine, 0, 0);
    machine.soul.is_on = 1;
    ds_art = 1;
    script_soul_step_before_tasks(&machine);
    CHECK_INT(look_of[0], SCRIPT_SOUL_LOOK_ACTIVE);
    CHECK_INT(look_of[1], SCRIPT_SOUL_LOOK_ACTIVE);
    CHECK_INT(look_of[2], SCRIPT_SOUL_LOOK_PLAIN);
    ds_art = 0;
    look_of[1] = SCRIPT_SOUL_LOOK_PLAIN;
    script_soul_step_before_tasks(&machine);
    CHECK_INT(look_of[1], SCRIPT_SOUL_LOOK_ACTIVE);
    machine.soul.active_object = 2;
    script_soul_step_before_tasks(&machine);
    CHECK_INT(look_of[0], SCRIPT_SOUL_LOOK_PLAIN);
    CHECK_INT(look_of[1], SCRIPT_SOUL_LOOK_PLAIN);
    CHECK_INT(look_of[2], SCRIPT_SOUL_LOOK_ACTIVE);
    CHECK(!script_class_is_a_shared_part_of(SCRIPT_CLASS_GMK_GLOBE_JUNGLE_SLAVE, SCRIPT_CLASS_GMK_COLOR_SHARED_MASTER));
    CHECK(script_class_is_a_shared_part_of(SCRIPT_CLASS_GMK_COLOR_SHARED_SLAVE, SCRIPT_CLASS_GMK_COLOR_SHARED_MASTER));
}

static void aim_from_the_first_object(float first_x, float second_x)
{
    int index;

    script_machine_init(&machine, &outputs, SCRIPT_TIMING_REMASTER, NULL);
    memset(is_outlined, 0, sizeof(is_outlined));
    machine.object_count = 3;
    place(0, "a", PLAIN_GIMMICK);
    place(1, "b", SCRIPT_CLASS_GMK_GLOBE_JUNGLE);
    place(2, "c", SCRIPT_CLASS_GMK_GLOBE_JUNGLE_SLAVE);
    for (index = 0; index < 3; index++) {
        machine.objects[index].actor.has_core = 1;
        machine.objects[index].actor.is_visible = 1;
        machine.objects[index].actor.y = 90;
    }
    machine.objects[0].actor.x = 100;
    machine.objects[1].actor.x = (int)first_x;
    machine.objects[2].actor.x = (int)second_x;
    script_soul_set_first_core(&machine, 0, 0);
    machine.mode_byte = 3;
    machine.soul.is_on = 1;
    script_soul_step_before_tasks(&machine);
}

static void test_the_line_outlines_the_object_it_would_pick_in_the_ds_set_alone(void)
{
    ds_art = 1;
    aim_from_the_first_object(140.0f, 700.0f);
    CHECK(!is_outlined[0] && !is_outlined[1] && !is_outlined[2]);
    script_soul_set_held(&machine, 1.0f, 0.0f);
    script_soul_step_before_tasks(&machine);
    script_soul_step_before_tasks(&machine);
    CHECK_INT(machine.soul.chain.state, SOUL_CHAIN_AIMING);
    CHECK(!is_outlined[0]);
    CHECK(is_outlined[1]);
    CHECK(is_outlined[2]);
    machine.objects[1].actor.x = 700;
    script_soul_step_before_tasks(&machine);
    CHECK(!is_outlined[1] && !is_outlined[2]);
    machine.objects[1].actor.x = 140;
    machine.objects[2].actor.x = 125;
    script_soul_step_before_tasks(&machine);
    CHECK(!is_outlined[1]);
    CHECK(is_outlined[2]);
    machine.objects[1].actor.x = 125;
    machine.objects[2].actor.x = 140;
    script_soul_step_before_tasks(&machine);
    CHECK(is_outlined[1]);
    machine.soul.is_on = 0;
    script_soul_report_view(&machine);
    CHECK(!is_outlined[1] && !is_outlined[2]);
    ds_art = 0;
    aim_from_the_first_object(140.0f, 700.0f);
    script_soul_set_held(&machine, 1.0f, 0.0f);
    script_soul_step_before_tasks(&machine);
    script_soul_step_before_tasks(&machine);
    CHECK(!is_outlined[1] && !is_outlined[2]);
}

static void test_the_outline_lasts_through_the_tick_of_a_connection(void)
{
    int tick;

    ds_art = 1;
    aim_from_the_first_object(140.0f, 700.0f);
    machine.objects[1].is_dead = 1;
    script_soul_set_held(&machine, 1.0f, 0.0f);
    script_soul_step_before_tasks(&machine);
    CHECK_INT(machine.soul.chain.state, SOUL_CHAIN_AIMING);
    CHECK(!is_outlined[1]);
    for (tick = 0; tick < 60 && machine.soul.chain.state != SOUL_CHAIN_CONNECTED; tick++) {
        script_soul_step_before_tasks(&machine);
        CHECK(is_outlined[1]);
    }
    CHECK_INT(machine.soul.chain.state, SOUL_CHAIN_CONNECTED);
    script_soul_step_before_tasks(&machine);
    CHECK_INT(machine.soul.chain.state, SOUL_CHAIN_CONNECTED);
    CHECK(!is_outlined[1]);
    ds_art = 0;
}

static const char vase_animation[] =
    "animation t_vase\n"
    "loops 0\n"
    "frame vase_00 4 -8 -8 16 16 0 0 1 1\n";

static void finish_every_read(void)
{
    int round;

    for (round = 0; round < 64; round++) {
        fake_reader_release_reads(64);
        texture_cache_upload_finished_reads(64);
        texture_cache_begin_frame();
    }
}

static const struct fake_draw *first_draw(void)
{
    fake_renderer_clear_draws();
    scene_view_draw_world(scene_stage_view());
    CHECK(fake_renderer_draw_count() > 0);
    return fake_renderer_draw(0);
}

static renderer_texture loaded(const char *name)
{
    const struct cached_texture *texture;

    texture = texture_cache_use_or_start_loading(name);
    finish_every_read();
    CHECK(texture != NULL && texture->state == CACHED_TEXTURE_READY);
    return texture->texture;
}

static void test_the_brightness_paint_draws_the_grey_copy_in_one_channel(void)
{
    renderer_texture in_color;
    renderer_texture in_grey;

    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_files_add_rgba_texture("tex/vase_00.gtex", 2, 2);
    fake_files_add("anims/t_vase.anim", (const unsigned char *)vase_animation, sizeof(vase_animation) - 1);
    texture_cache_init("tex", 1u << 20);
    animation_library_init("anims");
    scene_stage_reset();
    scene_view_forget_held_poses();
    scene_stage_set_camera(128.0f, 96.0f);
    scene_stage_place_object("vase", "t_vase", 120.0f, 120.0f, 1, 0);
    in_color = loaded("vase_00");
    scene_stage_set_object_soul_tint("vase", 1.0f, 0.0f, 0.0f, 1.0f, SCENE_SOUL_PAINT_BRIGHTNESS, 1);
    CHECK(first_draw()->texture == in_color);
    CHECK(first_draw()->color.green == 1.0f);
    scene_stage_set_soul_mode(1);
    scene_view_forget_held_poses();
    CHECK(first_draw()->texture == in_color);
    CHECK(first_draw()->color.red == 1.0f && first_draw()->color.green == 0.0f);
    in_grey = loaded("vase_00-mono");
    CHECK(in_grey != in_color);
    CHECK(first_draw()->texture == in_grey);
    CHECK_INT(first_draw()->is_flat, 0);
    scene_stage_set_soul_mode(0);
    CHECK(first_draw()->texture == in_color);
    scene_stage_set_soul_mode(1);
    scene_stage_set_soul_ghost(SCENE_GHOST_MISSILE);
    CHECK(first_draw()->color.red == 0.0f && first_draw()->color.green == 1.0f && first_draw()->color.blue == 0.0f);
    scene_stage_set_soul_ghost(SCENE_GHOST_CICEL);
    scene_stage_set_object_soul_tint("vase", 0.8f, 0.1f, 0.1f, 1.0f, SCENE_SOUL_PAINT_FLAT, 0);
    CHECK(first_draw()->texture == in_color);
    CHECK_INT(first_draw()->is_flat, 1);
    scene_stage_set_soul_mode(0);
}

static int find_draws_of_the_vase(const struct fake_draw **draws)
{
    renderer_texture vase;
    int count;
    int index;

    vase = loaded("vase_00");
    first_draw();
    count = 0;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        if (fake_renderer_draw(index)->texture == vase && count < 3) {
            draws[count] = fake_renderer_draw(index);
            count = count + 1;
        }
    }
    return count;
}

static void test_an_outline_is_two_flat_copies_behind_the_object(void)
{
    const struct fake_draw *draws[3];
    const struct fake_draw *object;

    scene_stage_set_soul_mode(1);
    scene_stage_outline_object("vase", 0.6f, 0.7f, 1.0f);
    CHECK_INT(find_draws_of_the_vase(draws), 3);
    object = draws[2];
    CHECK_INT(draws[0]->is_flat, 1);
    CHECK(draws[0]->color.red == 0.6f && draws[0]->color.green == 0.7f && draws[0]->color.blue == 1.0f && draws[0]->color.alpha == 1.0f);
    CHECK(fabsf(object->screen_area.x - draws[0]->screen_area.x - VITA_PIXELS_PER_DS_PIXEL) < 0.01f);
    CHECK(fabsf(object->screen_area.y - draws[0]->screen_area.y - VITA_PIXELS_PER_DS_PIXEL) < 0.01f);
    CHECK(fabsf(draws[1]->screen_area.x - object->screen_area.x - VITA_PIXELS_PER_DS_PIXEL) < 0.01f);
    CHECK(fabsf(draws[1]->screen_area.y - object->screen_area.y - VITA_PIXELS_PER_DS_PIXEL) < 0.01f);
    scene_stage_set_soul_mode(0);
    CHECK_INT(find_draws_of_the_vase(draws), 1);
    scene_stage_set_soul_mode(1);
    scene_stage_clear_outlines();
    CHECK_INT(find_draws_of_the_vase(draws), 1);
    scene_stage_set_soul_mode(0);
}

static void place_person(const char *name, float x, float alpha)
{
    scene_stage_place_object(name, "t_vase", x, 120.0f, 1, 0);
    scene_stage_set_object_soul_tint(name, 1.0f, 0.5f, 0.0f, alpha, SCENE_SOUL_PAINT_FLAT, 0);
}

static void check_overlaps(enum renderer_overlap of_the_vase, enum renderer_overlap of_people)
{
    renderer_texture vase;
    int count;
    int index;

    vase = loaded("vase_00");
    first_draw();
    count = 0;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        const struct fake_draw *draw = fake_renderer_draw(index);

        if (draw->texture == vase) {
            count = count + 1;
            CHECK_INT(draw->overlap, draw->color.alpha < 1.0f ? of_people : of_the_vase);
        }
    }
    CHECK(count >= 2);
    CHECK_INT(fake_renderer_overlap(), RENDERER_OVERLAP_BLENDS);
}

static void test_people_share_one_layer_of_color_in_the_ds_sets_ghost_view(void)
{
    scene_stage_set_soul_mode(1);
    texture_cache_use_sharp_art(1);
    place_person("a", 118.0f, 0.5f);
    check_overlaps(RENDERER_OVERLAP_BLENDS, RENDERER_OVERLAP_BLENDS);
    place_person("b", 122.0f, 0.5f);
    check_overlaps(RENDERER_OVERLAP_IS_COVERED, RENDERER_OVERLAP_PAINTS_ONCE);
    texture_cache_use_sharp_art(0);
    check_overlaps(RENDERER_OVERLAP_BLENDS, RENDERER_OVERLAP_BLENDS);
    texture_cache_use_sharp_art(1);
    place_person("b", 122.0f, 1.0f);
    check_overlaps(RENDERER_OVERLAP_BLENDS, RENDERER_OVERLAP_BLENDS);
    place_person("b", 122.0f, 0.5f);
    scene_stage_set_soul_mode(0);
    check_overlaps(RENDERER_OVERLAP_BLENDS, RENDERER_OVERLAP_BLENDS);
    texture_cache_use_sharp_art(0);
}

static void check_people_on_the_glass(int people_are, int is_on_after)
{
    renderer_texture vase;
    int index;

    vase = loaded("vase_00");
    first_draw();
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        const struct fake_draw *draw = fake_renderer_draw(index);

        if (draw->texture == vase && draw->color.alpha < 1.0f) {
            CHECK_INT(draw->is_on_the_glass, people_are);
        }
    }
    CHECK_INT(fake_renderer_glass_is_on(), is_on_after);
    renderer_glass_end();
}

static void test_people_join_the_sheets_in_one_layer_in_the_ds_sets_ghost_view(void)
{
    scene_stage_set_soul_mode(1);
    texture_cache_use_sharp_art(1);
    place_person("a", 118.0f, 0.5f);
    check_people_on_the_glass(0, 0);
    scene_stage_effects()->brightness.value = 0.35f;
    check_people_on_the_glass(1, 1);
    texture_cache_use_sharp_art(0);
    check_people_on_the_glass(0, 0);
    texture_cache_use_sharp_art(1);
    scene_stage_set_soul_mode(0);
    check_people_on_the_glass(0, 0);
    scene_stage_effects()->brightness.value = 1.0f;
}

int main(void)
{
    test_an_object_with_no_core_is_painted_by_its_brightness_in_the_ds_set();
    test_the_remastered_set_paints_a_plain_object_by_its_brightness_too();
    test_every_human_is_orange_in_both_ghost_views();
    test_the_parts_of_a_shared_object_take_its_active_look_in_both_sets();
    test_the_line_outlines_the_object_it_would_pick_in_the_ds_set_alone();
    test_the_outline_lasts_through_the_tick_of_a_connection();
    test_the_brightness_paint_draws_the_grey_copy_in_one_channel();
    test_an_outline_is_two_flat_copies_behind_the_object();
    test_people_share_one_layer_of_color_in_the_ds_sets_ghost_view();
    test_people_join_the_sheets_in_one_layer_in_the_ds_sets_ghost_view();
    animation_library_clear();
    fake_files_reset();
    return test_finish("unit/ds_ghost_looks");
}
