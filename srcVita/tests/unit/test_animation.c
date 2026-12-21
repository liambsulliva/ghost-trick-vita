#include <stdio.h>
#include <stdlib.h>
#include "animation.h"
#include "animation_library.h"
#include "fakes/fake_platform.h"
#include "test_support.h"

static void test_animation_parses_all_fields(void)
{
    const char text[] =
        "animation walk\n"
        "loops 1\n"
        "frame walk_00 2 10 20 100 200 0 0 0.25 0.5\n"
        "\n"
        "frame walk_01 3 -5.5 21 100 200 0.25 0.5 0.25 0.5\n"
        "frame - 1 0 0 0 0 0 0 0 0\n";
    static struct animation animation;

    CHECK_INT(animation_parse(text, sizeof(text) - 1, &animation), ANIMATION_OK);
    CHECK_TEXT(animation.name, "walk");
    CHECK_INT(animation.loops, 1);
    CHECK_INT(animation.frame_count, 3);
    CHECK(animation.frames[1].u == 0.25f);
    CHECK(animation.frames[1].v_size == 0.5f);
    CHECK(!animation_frame_is_blank(&animation.frames[1]));
    CHECK(animation_frame_is_blank(&animation.frames[2]));
    CHECK_TEXT(animation.frames[1].texture_name, "walk_01");
    CHECK_INT(animation.frames[1].ticks, 3);
    CHECK(animation.frames[1].x == -5.5f);
}

static void test_animation_rejects_bad_input(void)
{
    static struct animation animation;
    const char empty[] = "animation empty\n";
    const char bad_line[] = "dance\n";
    const char missing_field[] = "frame a 1 2 3 4 5\n";
    const char zero_ticks[] = "frame a 0 0 0 1 1 0 0 1 1\n";
    const char tick_rate_line[] = "ticks_per_second 2000000\n";
    char *too_many;
    unsigned int index;
    unsigned int used;

    CHECK_INT(animation_parse(empty, sizeof(empty) - 1, &animation), ANIMATION_ERR_EMPTY);
    CHECK_INT(animation_parse(bad_line, sizeof(bad_line) - 1, &animation), ANIMATION_ERR_BAD_LINE);
    CHECK_INT(animation_parse(missing_field, sizeof(missing_field) - 1, &animation), ANIMATION_ERR_BAD_LINE);
    CHECK_INT(animation_parse(zero_ticks, sizeof(zero_ticks) - 1, &animation), ANIMATION_ERR_BAD_TICKS);
    CHECK_INT(animation_parse(tick_rate_line, sizeof(tick_rate_line) - 1, &animation), ANIMATION_ERR_BAD_LINE);

    too_many = malloc((ANIMATION_FRAME_MAX + 1) * 40);
    used = 0;
    for (index = 0; index < ANIMATION_FRAME_MAX + 1; index++) {
        used = used + (unsigned int)sprintf(&too_many[used], "frame a 1 0 0 1 1 0 0 1 1\n");
    }
    CHECK_INT(animation_parse(too_many, used, &animation), ANIMATION_ERR_TOO_MANY_FRAMES);
    free(too_many);
}

static void make_two_frame_animation(struct animation *animation, int loops)
{
    const char text[] = "frame a 6 0 0 1 1 0 0 1 1\nframe b 12 0 0 1 1 0 0 1 1\n";

    animation_parse(text, sizeof(text) - 1, animation);
    animation->loops = loops;
}

static int frame_is_never_ready(const struct animation_frame *frame)
{
    (void)frame;
    return 0;
}

static int frame_is_always_ready(const struct animation_frame *frame)
{
    (void)frame;
    return 1;
}

static void test_player_holds_each_frame_for_its_ticks(void)
{
    static struct animation animation;
    static struct animation_player player;

    make_two_frame_animation(&animation, 0);
    animation_player_start(&player, &animation);
    CHECK_INT(player.frame_index, 0);
    animation_player_advance(&player, 99999, NULL);
    CHECK_INT(player.frame_index, 0);
    animation_player_advance(&player, 1, NULL);
    CHECK_INT(player.frame_index, 1);
    animation_player_advance(&player, 199999, NULL);
    CHECK_INT(player.frame_index, 1);
    CHECK(!player.is_finished);
    animation_player_advance(&player, 1, NULL);
    CHECK(player.is_finished);
    CHECK_INT(player.frame_index, 1);
    animation_player_advance(&player, 1000000, NULL);
    CHECK_INT(player.frame_index, 1);
}

static void test_player_loops_and_catches_up_after_a_stall(void)
{
    static struct animation animation;
    static struct animation_player player;

    make_two_frame_animation(&animation, 1);
    animation_player_start(&player, &animation);
    animation_player_advance(&player, 350000, NULL);
    CHECK_INT(player.frame_index, 0);
    CHECK_INT(player.time_in_frame_us, 50000);
    CHECK(!player.is_finished);
}

static void test_player_tracks_which_frames_were_shown(void)
{
    static struct animation animation;
    static struct animation_player player;

    make_two_frame_animation(&animation, 0);
    animation_player_start(&player, &animation);
    CHECK_INT(animation_player_count_shown_frames(&player), 1);
    animation_player_advance(&player, 100000, NULL);
    CHECK_INT(animation_player_count_shown_frames(&player), 2);
}

static void test_player_without_animation_is_harmless(void)
{
    static struct animation_player player;

    player.animation = NULL;
    animation_player_advance(&player, 1000, NULL);
    CHECK(animation_player_current_frame(&player) == NULL);
    CHECK_INT(animation_player_count_shown_frames(&player), 0);
}

static void test_player_holds_the_current_frame_until_the_next_is_ready(void)
{
    static struct animation animation;
    static struct animation_player player;

    make_two_frame_animation(&animation, 0);
    animation_player_start(&player, &animation);
    animation_player_advance(&player, 500000, frame_is_never_ready);
    CHECK_INT(player.frame_index, 0);
    CHECK_INT(player.late_frame_count, 1);
    animation_player_advance(&player, 500000, frame_is_never_ready);
    CHECK_INT(player.late_frame_count, 1);
    CHECK_INT(player.frame_index, 0);
    animation_player_advance(&player, 0, frame_is_always_ready);
    CHECK_INT(player.frame_index, 1);
    CHECK_INT(player.time_in_frame_us, 0);
    CHECK_INT(player.late_frame_count, 1);
    CHECK_INT(animation_player_count_shown_frames(&player), 2);
}

static char *text_with_frames(unsigned int frame_count, unsigned int *size)
{
    char *text;
    unsigned int index;
    unsigned int used;

    text = malloc((frame_count + 1) * 40);
    used = 0;
    for (index = 0; index < frame_count; index++) {
        used = used + (unsigned int)snprintf(&text[used], 40, "frame a %u 0 0 1 1 0 0 1 1\n", index + 1);
    }
    *size = used;
    return text;
}

static void test_animation_holds_as_many_frames_as_its_file_has_up_to_the_limit(void)
{
    static struct animation animation;
    unsigned int size;
    char *text;

    fake_memory_reset();
    text = text_with_frames(ANIMATION_FRAME_MAX, &size);
    CHECK_INT(animation_parse(text, size, &animation), ANIMATION_OK);
    CHECK_INT(animation.frame_count, ANIMATION_FRAME_MAX);
    CHECK_INT(animation.frames[ANIMATION_FRAME_MAX - 1].ticks, ANIMATION_FRAME_MAX);
    animation_free_frames(&animation);
    CHECK(animation.frames == NULL);
    CHECK_INT(fake_memory_blocks_in_use(), 0);
    free(text);
}

static void test_animation_only_asks_for_memory_for_its_own_frames(void)
{
    static struct animation animation;
    unsigned int size;
    char *text;

    fake_memory_reset();
    text = text_with_frames(3, &size);
    fake_memory_set_largest_block(3 * sizeof(struct animation_frame) + sizeof("a"));
    CHECK_INT(animation_parse(text, size, &animation), ANIMATION_OK);
    animation_free_frames(&animation);
    fake_memory_set_largest_block(3 * sizeof(struct animation_frame) + sizeof("a") - 1);
    CHECK_INT(animation_parse(text, size, &animation), ANIMATION_ERR_NO_MEMORY);
    fake_memory_reset();
    free(text);
}

static void test_frames_in_a_row_with_one_picture_share_its_name(void)
{
    static struct animation animation;
    const char text[] = "frame walk_a 1 0 0 1 1 0 0 1 1\nframe walk_a 1 0 0 1 1 0 0 1 1\nframe walk_b 1 0 0 1 1 0 0 1 1\nframe walk_a 1 0 0 1 1 0 0 1 1\n";

    fake_memory_reset();
    CHECK_INT(animation_parse(text, sizeof(text) - 1, &animation), ANIMATION_OK);
    CHECK(animation.frames[0].texture_name == animation.frames[1].texture_name);
    CHECK_TEXT(animation.frames[2].texture_name, "walk_b");
    CHECK_TEXT(animation.frames[3].texture_name, "walk_a");
    animation_free_frames(&animation);
    CHECK_INT(fake_memory_blocks_in_use(), 0);
}

static void test_animation_that_fails_to_parse_keeps_no_memory(void)
{
    static struct animation animation;
    const char bad_second_frame[] = "frame a 1 0 0 1 1 0 0 1 1\nframe b 0 0 0 1 1 0 0 1 1\n";

    fake_memory_reset();
    CHECK_INT(animation_parse(bad_second_frame, sizeof(bad_second_frame) - 1, &animation), ANIMATION_ERR_BAD_TICKS);
    CHECK_INT(fake_memory_blocks_in_use(), 0);
    CHECK(animation.frames == NULL);
}

static void test_missing_files_are_tried_once_per_scene(void)
{
    const char text[] = "animation first\nframe a 1 0 0 1 1 0 0 1 1\n";
    int tick;

    fake_files_reset();
    fake_memory_reset();
    animation_library_init("anims");
    for (tick = 0; tick < 600; tick++) {
        CHECK(animation_library_load("first") == NULL);
        CHECK(animation_library_load("second") == NULL);
    }
    CHECK_INT(fake_files_read_misses_under("anims/"), 2);
    fake_files_add("anims/second.anim", (const unsigned char *)text, sizeof(text) - 1);
    CHECK_INT(animation_library_add_bundle(text, sizeof(text) - 1), 1);
    CHECK(animation_library_load("first") != NULL);
    CHECK(animation_library_load("second") != NULL);
    CHECK(animation_library_load("third") == NULL);
    animation_library_clear();
    CHECK(animation_library_load("third") == NULL);
    CHECK_INT(fake_files_read_misses_under("anims/"), 4);
    animation_library_clear();
    fake_files_reset();
}

static void test_clearing_the_library_gives_back_every_block(void)
{
    const char text[] = "frame a 1 0 0 1 1 0 0 1 1\nframe b 1 0 0 1 1 0 0 1 1\n";

    fake_files_reset();
    fake_memory_reset();
    fake_files_add("anims/a.anim", (const unsigned char *)text, sizeof(text) - 1);
    animation_library_init("anims");
    CHECK(animation_library_load("a") != NULL);
    CHECK_INT(fake_memory_blocks_in_use(), 2);
    animation_library_clear();
    CHECK_INT(fake_memory_blocks_in_use(), 0);
    fake_files_reset();
}

int main(void)
{
    test_animation_parses_all_fields();
    test_animation_holds_as_many_frames_as_its_file_has_up_to_the_limit();
    test_animation_only_asks_for_memory_for_its_own_frames();
    test_frames_in_a_row_with_one_picture_share_its_name();
    test_animation_that_fails_to_parse_keeps_no_memory();
    test_missing_files_are_tried_once_per_scene();
    test_clearing_the_library_gives_back_every_block();
    test_animation_rejects_bad_input();
    test_player_holds_each_frame_for_its_ticks();
    test_player_loops_and_catches_up_after_a_stall();
    test_player_tracks_which_frames_were_shown();
    test_player_without_animation_is_harmless();
    test_player_holds_the_current_frame_until_the_next_is_ready();
    return test_finish("unit/animation");
}
