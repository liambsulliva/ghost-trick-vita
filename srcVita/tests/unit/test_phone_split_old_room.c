#include <string.h>
#include "fakes/fake_platform.h"
#include "fakes/fake_reader.h"
#include "fakes/fake_renderer.h"
#include "fakes/fake_texture_files.h"
#include "script_file.h"
#include "script_machine.h"
#include "script_tables.h"
#include "script_view.h"
#include "texture_cache.h"
#include "test_support.h"

#define WORD_MAX 24
#define SPAWN_EFFECT 0xb0
#define NONE 0xffff
#define SCREEN_FRACTION 10000.0f
#define TICKS_UNTIL_THE_PANELS_REST 60

static struct script_machine machine;
static unsigned char scene[SCRIPT_FILE_HEADER_SIZE + 128];
static const char strings[] = "\0phone\0";
static struct phone_split_request asked;
static int asked_id;
static int asked_count;
static struct script_tables tables;
static struct script_effect_row row;

static void on_phone_split_spawned(int id, const char *name, const struct phone_split_request *request)
{
    CHECK_INT(strcmp(name, "phone"), 0);
    asked = *request;
    asked_id = id;
    asked_count = asked_count + 1;
}

static void on_effect_spawned(int id, const char *name, float x, float y)
{
    (void)id;
    (void)name;
    (void)x;
    (void)y;
}

static const struct script_outputs outputs = { .effect_spawned = on_effect_spawned, .phone_split_spawned = on_phone_split_spawned };

static void put_u16(unsigned char *at, unsigned int value)
{
    at[0] = (unsigned char)(value & 0xffu);
    at[1] = (unsigned char)(value >> 8);
}

static void run_a_spawn(unsigned int effect, unsigned int places, unsigned int turned)
{
    const unsigned int words[] = { SPAWN_EFFECT, effect, 0, 3, 0xf000, 0xffff, 0x1000, 0, 0x1000, 0, 1, NONE, NONE, places, turned, NONE, 0, NONE, 0x2f, 600, 0 };
    unsigned int index;
    unsigned int code_size;

    memset(scene, 0, sizeof(scene));
    memcpy(scene, "1LMG", 4);
    code_size = (unsigned int)sizeof(words) / (unsigned int)sizeof(words[0]) * 2;
    put_u16(&scene[0x08], code_size);
    put_u16(&scene[0x0c], sizeof(strings) - 1);
    for (index = 0; index < code_size / 2; index++) {
        put_u16(&scene[SCRIPT_FILE_HEADER_SIZE + 2 * index], words[index]);
    }
    memcpy(&scene[SCRIPT_FILE_HEADER_SIZE + code_size], strings, sizeof(strings) - 1);
    asked_count = 0;
    script_machine_init(&machine, &outputs, SCRIPT_TIMING_REMASTER, NULL);
    CHECK(script_machine_add_source(&machine, "a", scene, SCRIPT_FILE_HEADER_SIZE + code_size + (unsigned int)sizeof(strings) - 1, NULL));
    CHECK(script_machine_start(&machine, "a"));
    script_machine_tick(&machine);
}

static void test_the_script_says_which_side_opens_and_whether_the_old_room_stays(void)
{
    run_a_spawn(48, 0, NONE);
    CHECK_INT(asked_count, 1);
    CHECK_INT(asked_id, 48);
    CHECK_INT(asked.keeps_the_picture, 1);
    CHECK_INT(asked.opens_from_the_right, 1);
    CHECK_INT(asked.places_the_picture, 0);
    CHECK(asked.x == 48.0f && asked.y == -1.0f);
    run_a_spawn(49, 1, 0);
    CHECK_INT(asked_count, 1);
    CHECK_INT(asked.keeps_the_picture, 0);
    CHECK_INT(asked.opens_from_the_right, 0);
    CHECK_INT(asked.places_the_picture, 1);
    run_a_spawn(60, 0, 0);
    CHECK_INT(asked_count, 0);
}

static const struct fake_draw *picture_of_the_old_room(void)
{
    const struct fake_draw *found;
    int index;

    fake_renderer_clear_draws();
    script_view_draw_on_world();
    found = NULL;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        if (fake_renderer_draw(index)->is_snapshot) {
            CHECK(found == NULL);
            found = fake_renderer_draw(index);
        }
    }
    return found;
}

static void open_a_call(int opens_from_the_right, int keeps_the_picture, float slide_px)
{
    struct phone_split_spawn spawn;
    int tick;

    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    texture_cache_init("tex", 1u << 20);
    script_tables_clear(&tables);
    script_view_start(&tables);
    memset(&row, 0, sizeof(row));
    row.kind = SCRIPT_EFFECT_PHONE_SPLIT;
    spawn.slide_px = slide_px;
    spawn.drop_px = 0.0f;
    spawn.opens_from_the_right = opens_from_the_right;
    spawn.keeps_the_picture = keeps_the_picture;
    script_view_phone_split_spawned(&row, "phone", &spawn);
    for (tick = 0; tick < TICKS_UNTIL_THE_PANELS_REST; tick++) {
        script_view_advance();
        if (script_view_wants_snapshot()) {
            script_view_snapshot_taken();
        }
    }
}

static void check_picture(int left, int width, int first_column)
{
    const struct fake_draw *draw;

    draw = picture_of_the_old_room();
    CHECK(draw != NULL);
    if (draw == NULL) {
        return;
    }
    CHECK_INT((int)draw->screen_area.x, left);
    CHECK_INT((int)draw->screen_area.width, width);
    CHECK_INT((int)(draw->texture_area.x * SCREEN_FRACTION + 0.5f), first_column);
    CHECK_INT((int)(draw->texture_area.width * SCREEN_FRACTION + 0.5f), (int)((float)width / 960.0f * SCREEN_FRACTION + 0.5f));
}

static void test_the_old_room_keeps_its_panel_after_the_doors_open(void)
{
    open_a_call(0, 1, 240.0f);
    check_picture(480, 480, 2500);
    script_view_effect_signalled("phone");
    check_picture(480, 480, 2500);
    script_view_effect_deleted("phone");
    CHECK(picture_of_the_old_room() == NULL);
    open_a_call(1, 1, -96.0f);
    script_view_effect_signalled("phone");
    check_picture(0, 480, 1000);
    open_a_call(0, 1, -240.0f);
    check_picture(480, 240, 7500);
    open_a_call(0, 1, -600.0f);
    CHECK(picture_of_the_old_room() == NULL);
}

static void test_the_other_effect_lets_go_of_the_old_room(void)
{
    open_a_call(0, 0, 240.0f);
    check_picture(480, 480, 2500);
    script_view_effect_signalled("phone");
    CHECK(picture_of_the_old_room() == NULL);
}

static void check_the_doors_cover(int left, int right)
{
    int index;
    int found;

    (void)picture_of_the_old_room();
    found = 0;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        const struct fake_draw *draw;

        draw = fake_renderer_draw(index);
        if (draw->is_filled_rect && (int)draw->screen_area.height == 272) {
            CHECK_INT((int)draw->screen_area.x, left);
            CHECK_INT((int)(draw->screen_area.x + draw->screen_area.width), right);
            found = found + 1;
        }
    }
    CHECK_INT(found, 2);
}

static void test_the_doors_stand_on_the_side_the_call_opens_from(void)
{
    open_a_call(0, 1, 0.0f);
    check_the_doors_cover(0, 468);
    open_a_call(1, 1, 0.0f);
    check_the_doors_cover(491, 960);
}

int main(void)
{
    test_the_script_says_which_side_opens_and_whether_the_old_room_stays();
    test_the_old_room_keeps_its_panel_after_the_doors_open();
    test_the_other_effect_lets_go_of_the_old_room();
    test_the_doors_stand_on_the_side_the_call_opens_from();
    fake_files_reset();
    return test_finish("unit/phone_split_old_room");
}
