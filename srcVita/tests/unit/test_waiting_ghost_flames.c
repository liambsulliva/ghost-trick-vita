#include <string.h>
#include "fakes/fake_platform.h"
#include "fakes/fake_reader.h"
#include "fakes/fake_renderer.h"
#include "fakes/fake_texture_files.h"
#include "scene_stage.h"
#include "script_file.h"
#include "script_machine.h"
#include "script_opcodes.h"
#include "script_tables.h"
#include "script_view.h"
#include "texture_cache.h"
#include "test_support.h"

#define BAG 0
#define PILLOW 1
#define LYNNE 2
#define PHONE 3
#define OBJECT_COUNT 4
#define OP_ENABLE_CORE 0x9d
#define OP_DISABLE_CORE 0x9e
#define EVERY_OBJECT 0
#define NAMED_BAG 2
#define NAMED_LIKE_LYNNE 6
#define EVERY_CORE 65535

static struct script_machine machine;
static struct script_tables tables;
static struct script_source source;
static struct script_ghost_flame flames[SCRIPT_GHOST_COUNT];
static int is_marked[OBJECT_COUNT];
static const char strings[] = "*\0bag\0@lyn";
static unsigned char bytes[SCRIPT_FILE_HEADER_SIZE + 2 + sizeof(strings)];

static void note_flame(const struct script_ghost_flame *flame)
{
    flames[flame->ghost] = *flame;
}

static void note_core(int object_index, int slot, float x, float y, int is_dead, float opacity)
{
    (void)slot;
    (void)x;
    (void)y;
    (void)is_dead;
    (void)opacity;
    is_marked[object_index] = 1;
}

static const struct script_outputs outputs = { .soul_flame_changed = note_flame, .soul_core_marked = note_core };

static void look(void)
{
    memset(flames, 0, sizeof(flames));
    memset(is_marked, 0, sizeof(is_marked));
    script_soul_step_before_tasks(&machine);
}

static void put_three_ghosts_in_view(void)
{
    static const char *const names[OBJECT_COUNT] = { "bag", "pillow", "lynne", "phone" };
    int index;

    script_machine_init(&machine, &outputs, SCRIPT_TIMING_REMASTER, NULL);
    machine.object_count = OBJECT_COUNT;
    for (index = 0; index < OBJECT_COUNT; index++) {
        machine.objects[index].name = names[index];
        machine.objects[index].actor.exists = 1;
        machine.objects[index].actor.is_visible = 1;
        machine.objects[index].actor.has_core = 1;
        machine.objects[index].actor.x = 100 * index;
    }
    script_soul_set_ghost_core(&machine, SCRIPT_GHOST_MISSILE, PILLOW, 0);
    script_soul_set_ghost_core(&machine, SCRIPT_GHOST_BOSS, LYNNE, 0);
    script_soul_set_ghost_core(&machine, SCRIPT_GHOST_CICEL, BAG, 0);
    machine.soul.is_on = 1;
}

static void run_core_op(unsigned int op, unsigned int name, unsigned int core)
{
    unsigned int words[2];
    struct script_vm vm;

    memset(bytes, 0, sizeof(bytes));
    memcpy(bytes, "1LMG", 4);
    bytes[0x08] = 2;
    bytes[0x0c] = sizeof(strings);
    memcpy(&bytes[SCRIPT_FILE_HEADER_SIZE + 2], strings, sizeof(strings));
    memset(&source, 0, sizeof(source));
    CHECK_INT(script_file_open(&source.file, bytes, sizeof(bytes)), SCRIPT_FILE_OK);
    memset(&vm, 0, sizeof(vm));
    vm.owner = &machine.objects[PHONE];
    vm.selected_object = SCRIPT_NO_SELECTION;
    vm.source = &source;
    words[0] = name;
    words[1] = core;
    script_ops_actor_run(&machine, &vm, op, words);
}

static void test_every_ghost_in_a_visible_core_has_a_flame(void)
{
    put_three_ghosts_in_view();
    look();
    CHECK(flames[SCRIPT_GHOST_CICEL].is_shown && flames[SCRIPT_GHOST_CICEL].is_active);
    CHECK(flames[SCRIPT_GHOST_MISSILE].is_shown && !flames[SCRIPT_GHOST_MISSILE].is_active);
    CHECK(flames[SCRIPT_GHOST_BOSS].is_shown && flames[SCRIPT_GHOST_BOSS].has_core);
    CHECK(flames[SCRIPT_GHOST_BOSS].x == 200.0f);
    machine.objects[PILLOW].actor.is_visible = 0;
    look();
    CHECK(!flames[SCRIPT_GHOST_MISSILE].is_shown);
    machine.soul.is_on = 0;
    look();
    CHECK(!flames[SCRIPT_GHOST_CICEL].is_shown && !flames[SCRIPT_GHOST_BOSS].is_shown);
}

static void test_the_scripts_put_flames_out(void)
{
    put_three_ghosts_in_view();
    script_soul_run_command(&machine, "Exception", "SoulFireDisp:Off");
    script_soul_run_command(&machine, "Exception", "MissileFireDisp:Off");
    look();
    CHECK(!flames[SCRIPT_GHOST_CICEL].is_shown && !flames[SCRIPT_GHOST_MISSILE].is_shown && flames[SCRIPT_GHOST_BOSS].is_shown);
    CHECK_INT(is_marked[BAG], 1);
    script_soul_run_command(&machine, "Exception", "SoulFireDisp:On");
    script_soul_run_command(&machine, "Exception", "MissileFireDisp:On");
    look();
    CHECK(flames[SCRIPT_GHOST_CICEL].is_shown && flames[SCRIPT_GHOST_MISSILE].is_shown);
    CHECK_INT(is_marked[BAG], 0);
}

static void test_a_waiting_flame_is_dim_until_the_script_brightens_it(void)
{
    put_three_ghosts_in_view();
    look();
    CHECK(!flames[SCRIPT_GHOST_CICEL].is_dim && flames[SCRIPT_GHOST_MISSILE].is_dim && flames[SCRIPT_GHOST_BOSS].is_dim);
    script_soul_run_command(&machine, "Exception", "SoulFireColorActive:On");
    look();
    CHECK(!flames[SCRIPT_GHOST_MISSILE].is_dim && flames[SCRIPT_GHOST_BOSS].is_dim);
    script_soul_run_command(&machine, "Exception", "SoulFireColorActive:Off");
    machine.soul.active_ghost = SCRIPT_GHOST_BOSS;
    look();
    CHECK(flames[SCRIPT_GHOST_BOSS].is_dim && !flames[SCRIPT_GHOST_CICEL].is_dim && !flames[SCRIPT_GHOST_MISSILE].is_dim);
    script_soul_run_command(&machine, "Exception", "BossFireColorActive:On");
    look();
    CHECK(!flames[SCRIPT_GHOST_BOSS].is_dim);
}

static void test_a_script_turns_every_core_off_and_some_back_on(void)
{
    put_three_ghosts_in_view();
    run_core_op(OP_DISABLE_CORE, EVERY_OBJECT, EVERY_CORE);
    look();
    CHECK(!is_marked[PILLOW] && !is_marked[LYNNE] && !is_marked[PHONE]);
    CHECK(flames[SCRIPT_GHOST_BOSS].is_shown && !flames[SCRIPT_GHOST_BOSS].has_core);
    run_core_op(OP_ENABLE_CORE, NAMED_LIKE_LYNNE, EVERY_CORE);
    look();
    CHECK(!is_marked[PILLOW] && is_marked[LYNNE] && !is_marked[PHONE]);
    run_core_op(OP_DISABLE_CORE, NAMED_BAG, 0);
    run_core_op(OP_ENABLE_CORE, EVERY_OBJECT, EVERY_CORE);
    look();
    CHECK(is_marked[PILLOW] && is_marked[PHONE]);
}

static void test_a_script_puts_the_cores_and_flames_under_the_dark(void)
{
    put_three_ghosts_in_view();
    CHECK(!flames[SCRIPT_GHOST_CICEL].is_under_the_dark);
    script_soul_run_command(&machine, "Exception", "CoreAndFirePrio:On");
    look();
    CHECK(flames[SCRIPT_GHOST_CICEL].is_under_the_dark && flames[SCRIPT_GHOST_MISSILE].is_under_the_dark);
    script_soul_run_command(&machine, "Exception", "CoreAndFirePrio:Off");
    look();
    CHECK(!flames[SCRIPT_GHOST_CICEL].is_under_the_dark);
}

static int line_changes;
static int line_is_shown;

static void on_soul_line_shown(int is_shown)
{
    line_changes = line_changes + 1;
    line_is_shown = is_shown;
}

static void test_a_script_hides_and_shows_the_moving_line(void)
{
    struct script_outputs with_the_line;

    put_three_ghosts_in_view();
    with_the_line = *machine.outputs;
    with_the_line.soul_line_shown = on_soul_line_shown;
    machine.outputs = &with_the_line;
    line_changes = 0;
    script_soul_run_command(&machine, "Exception", "SoulLineOff");
    CHECK(line_changes == 1 && !line_is_shown);
    script_soul_run_command(&machine, "Exception", "SoulLineOn");
    CHECK(line_changes == 2 && line_is_shown);
}

static void test_a_script_takes_the_mark_away_only_in_the_living_world(void)
{
    put_three_ghosts_in_view();
    machine.soul.mark_age_ticks = 40;
    script_soul_run_command(&machine, "Exception", "KillPlayerMark");
    CHECK_INT(machine.soul.mark_age_ticks, 40);
    machine.soul.is_on = 0;
    script_soul_run_command(&machine, "Exception", "KillPlayerMark");
    CHECK(machine.soul.mark_age_ticks < 0);
    CHECK(!script_soul_mark_is_showing(&machine));
}

static void test_the_end_of_a_phone_call_asks_for_demo_mode(void)
{
    put_three_ghosts_in_view();
    machine.mode_byte = SCRIPT_MODE_NORMAL;
    script_soul_run_command(&machine, "Exception", "PhoneCancel");
    CHECK_INT(machine.mode_byte, SCRIPT_MODE_DEMO);
    CHECK_INT(machine.mode_a_script_asked_for, SCRIPT_MODE_DEMO);
}

static void test_a_swap_hides_the_active_flame_and_only_the_dots_of_its_pair(void)
{
    put_three_ghosts_in_view();
    script_soul_make_ghost_active(&machine, SCRIPT_GHOST_MISSILE);
    machine.soul.exchange.phase = SCRIPT_EXCHANGE_LINKED;
    machine.soul.exchange.root_object = PILLOW;
    machine.soul.exchange.target_object = LYNNE;
    look();
    CHECK(!flames[SCRIPT_GHOST_MISSILE].is_shown);
    CHECK(flames[SCRIPT_GHOST_CICEL].is_shown && flames[SCRIPT_GHOST_CICEL].has_core);
    CHECK(flames[SCRIPT_GHOST_BOSS].is_shown && !flames[SCRIPT_GHOST_BOSS].has_core);
    CHECK(is_marked[BAG] && !is_marked[PILLOW] && !is_marked[LYNNE] && is_marked[PHONE]);
}

static void test_a_joined_corpse_hides_the_active_flame_and_every_dot_but_no_waiting_flame(void)
{
    put_three_ghosts_in_view();
    machine.soul.dead_core_holds_the_tip = 1;
    look();
    CHECK(!flames[SCRIPT_GHOST_CICEL].is_shown);
    CHECK(flames[SCRIPT_GHOST_MISSILE].is_shown && !flames[SCRIPT_GHOST_MISSILE].has_core);
    CHECK(flames[SCRIPT_GHOST_BOSS].is_shown && !flames[SCRIPT_GHOST_BOSS].has_core);
    CHECK(!is_marked[BAG] && !is_marked[PILLOW] && !is_marked[LYNNE] && !is_marked[PHONE]);
}

static int draws_of(const char *name)
{
    renderer_texture wanted;
    int count;
    int index;

    wanted = texture_cache_load_now(name)->texture;
    fake_renderer_clear_draws();
    script_view_draw_on_world();
    count = 0;
    for (index = 0; index < fake_renderer_draw_count(); index++) {
        count = count + (fake_renderer_draw(index)->texture == wanted);
    }
    return count;
}

static void test_the_view_draws_every_flame_and_the_last_objects_core(void)
{
    struct script_ghost_flame active = { .ghost = SCRIPT_GHOST_CICEL, .is_shown = 1, .is_active = 1 };
    struct script_ghost_flame waiting = { .ghost = SCRIPT_GHOST_BOSS, .is_shown = 1, .has_core = 1, .x = 60.0f, .y = 60.0f };
    int one_flame;

    fake_files_reset();
    fake_renderer_reset();
    fake_reader_reset();
    fake_files_add_rgba_texture("tex/soul_blob.gtex", 8, 8);
    fake_files_add_rgba_texture("tex/soul_orb.gtex", 8, 8);
    fake_files_add_rgba_texture("tex/soul_glow.gtex", 8, 8);
    texture_cache_init("tex", 1u << 20);
    scene_stage_reset();
    script_tables_clear(&tables);
    script_view_start(&tables);
    script_view_soul_changed(1, 0);
    script_view_cursor_moved(1, 100.0f, 100.0f, 100.0f, 100.0f, SCRIPT_SOUL_RESTING);
    script_view_flame_changed(&active);
    one_flame = draws_of("soul_blob");
    CHECK(one_flame > 0);
    CHECK_INT(draws_of("soul_orb"), 1);
    script_view_flame_changed(&waiting);
    CHECK_INT(draws_of("soul_blob"), 2 * one_flame);
    CHECK_INT(draws_of("soul_orb"), 2);
    active.is_shown = 0;
    script_view_flame_changed(&active);
    CHECK_INT(draws_of("soul_blob"), one_flame);
    script_view_core_marked(SCRIPT_OBJECT_MAX - 1, SCRIPT_CORE_SLOT_COUNT - 1, 50.0f, 50.0f, 0, 1.0f);
    CHECK_INT(draws_of("soul_orb"), 2);
}

int main(void)
{
    test_every_ghost_in_a_visible_core_has_a_flame();
    test_the_scripts_put_flames_out();
    test_a_waiting_flame_is_dim_until_the_script_brightens_it();
    test_a_script_turns_every_core_off_and_some_back_on();
    test_a_script_puts_the_cores_and_flames_under_the_dark();
    test_a_script_hides_and_shows_the_moving_line();
    test_a_script_takes_the_mark_away_only_in_the_living_world();
    test_the_end_of_a_phone_call_asks_for_demo_mode();
    test_a_swap_hides_the_active_flame_and_only_the_dots_of_its_pair();
    test_a_joined_corpse_hides_the_active_flame_and_every_dot_but_no_waiting_flame();
    test_the_view_draws_every_flame_and_the_last_objects_core();
    fake_files_reset();
    return test_finish("unit/waiting_ghost_flames");
}
