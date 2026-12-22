#include <string.h>
#include "fx_playhead.h"
#include "script_tables.h"
#include "test_support.h"

#define BLANK_FRAME "fxframe 0 0 0 0 0 0 0 0 0 0\n"
#define FOUR_FRAMES BLANK_FRAME BLANK_FRAME BLANK_FRAME BLANK_FRAME
#define TICKS_TO_RUN 400

static struct script_tables tables;

static const struct script_fx_movie *movie_of(const char *text, const char *name)
{
    script_tables_clear(&tables);
    CHECK(script_tables_read_effects(&tables, text, (unsigned int)strlen(text)));
    CHECK_INT(tables.rows_dropped, 0);
    return script_tables_find_fx_movie(&tables, name);
}

static int frame_after(const struct script_fx_movie *movie, int ticks, int *is_over)
{
    return fx_playhead_frame_at_age(movie, tables.fx_jumps, ticks, is_over);
}

static void test_a_movie_with_no_jumps_plays_as_its_age_says(void)
{
    const struct script_fx_movie *movie;
    int is_over;

    movie = movie_of("fxmovie loops 2 1 1 -1 0\n" FOUR_FRAMES, "loops");
    CHECK_INT(frame_after(movie, 0, &is_over), 0);
    CHECK_INT(frame_after(movie, 1, &is_over), 0);
    CHECK_INT(frame_after(movie, 2, &is_over), 0);
    CHECK_INT(frame_after(movie, 3, &is_over), 1);
    CHECK_INT(frame_after(movie, 8, &is_over), 3);
    CHECK_INT(frame_after(movie, 9, &is_over), 1);
    CHECK_INT(frame_after(movie, 15, &is_over), 1);
    CHECK_INT(is_over, 0);
    movie = movie_of("fxmovie holds 2 2 0 -1 0\n" FOUR_FRAMES, "holds");
    CHECK_INT(frame_after(movie, 100, &is_over), 3);
    CHECK_INT(is_over, 0);
    movie = movie_of("fxmovie ends 2 0 0 -1 0\n" FOUR_FRAMES, "ends");
    CHECK_INT(frame_after(movie, 8, &is_over), 3);
    CHECK_INT(is_over, 0);
    (void)frame_after(movie, 9, &is_over);
    CHECK_INT(is_over, 1);
}

//* native func_0202d06c, checked against the static in Lynne's call on the DS
static void test_every_frame_shows_for_its_whole_time_from_the_first_tick(void)
{
    const struct script_fx_movie *movie;
    int is_over;
    int tick;

    movie = movie_of("fxmovie quick 1 0 0 -1 0\n" FOUR_FRAMES "fxmovie slow 4 0 0 -1 0\n" FOUR_FRAMES, "quick");
    for (tick = 1; tick <= 4; tick++) {
        CHECK_INT(frame_after(movie, tick, &is_over), tick - 1);
        CHECK_INT(is_over, 0);
    }
    (void)frame_after(movie, 5, &is_over);
    CHECK_INT(is_over, 1);
    movie = script_tables_find_fx_movie(&tables, "slow");
    for (tick = 1; tick <= 16; tick++) {
        CHECK_INT(frame_after(movie, tick, &is_over), (tick - 1) / 4);
        CHECK_INT(is_over, 0);
    }
    (void)frame_after(movie, 17, &is_over);
    CHECK_INT(is_over, 1);
}

static int ticks_the_label_shows(const char *name)
{
    const struct script_fx_movie *movie;
    struct fx_playhead playhead;
    int ticks;

    movie = script_tables_find_fx_movie(&tables, name);
    fx_playhead_start(&playhead);
    for (ticks = 0; ticks < 6; ticks++) {
        fx_playhead_advance(&playhead, movie, tables.fx_jumps);
    }
    fx_playhead_set_status(&playhead, movie, tables.fx_jumps, 1);
    ticks = 0;
    fx_playhead_advance(&playhead, movie, tables.fx_jumps);
    while (playhead.frame == 2 && ticks < TICKS_TO_RUN) {
        ticks = ticks + 1;
        fx_playhead_advance(&playhead, movie, tables.fx_jumps);
    }
    return ticks;
}

static void test_a_label_starts_its_frame_afresh(void)
{
    (void)movie_of("fxmovie quick 1 1 0 -1 0\nfxstatus 1 2\n" FOUR_FRAMES "fxmovie pairs 2 1 0 -1 0\nfxstatus 1 2\n" FOUR_FRAMES "fxmovie slow 4 1 0 -1 0\nfxstatus 1 2\n" FOUR_FRAMES, "quick");
    CHECK_INT(ticks_the_label_shows("quick"), 2);
    CHECK_INT(ticks_the_label_shows("pairs"), 2);
    CHECK_INT(ticks_the_label_shows("slow"), 4);
}

static void test_the_table_keeps_each_movie_s_jumps_and_status_frames(void)
{
    const struct script_fx_movie *movie;

    movie = movie_of("fxmovie first 1 1 0 -1 0\nfxjump 1 0 0 0\n" FOUR_FRAMES "fxmovie second 1 1 0 -1 0\nfxjump 0 0 1 0\nfxjump 0 -1 0 0\nfxstatus 1 2\n" FOUR_FRAMES, "second");
    CHECK(movie != NULL);
    CHECK_INT(movie->first_jump, 1);
    CHECK_INT(movie->jump_count, 2);
    CHECK_INT(tables.fx_jumps[1].condition, SCRIPT_FX_JUMP_WHEN_STATUS_IS);
    CHECK_INT(tables.fx_jumps[2].target, SCRIPT_FX_NO_FRAME);
    CHECK_INT(movie->status_frames[0], SCRIPT_FX_NO_FRAME);
    CHECK_INT(movie->status_frames[1], 2);
    CHECK_INT(movie->frame_count, 4);
    movie = script_tables_find_fx_movie(&tables, "first");
    CHECK_INT(movie->jump_count, 1);
    CHECK_INT(movie->status_frames[1], SCRIPT_FX_NO_FRAME);
}

static void test_a_movie_that_reads_status_loops_until_the_game_changes_it(void)
{
    const struct script_fx_movie *movie;
    struct fx_playhead playhead;
    int tick;
    int furthest;

    movie = movie_of("fxmovie fountain 1 0 0 -1 0\nfxjump 1 0 1 0\nfxjump 1 -1 0 0\n" FOUR_FRAMES, "fountain");
    fx_playhead_start(&playhead);
    furthest = 0;
    for (tick = 0; tick < TICKS_TO_RUN; tick++) {
        fx_playhead_advance(&playhead, movie, tables.fx_jumps);
        furthest = playhead.frame > furthest ? playhead.frame : furthest;
    }
    CHECK_INT(furthest, 1);
    CHECK_INT(playhead.is_over, 0);
    fx_playhead_set_status(&playhead, movie, tables.fx_jumps, 1);
    CHECK_INT(playhead.status, 1);
    for (tick = 0; tick < 4 && !playhead.is_over; tick++) {
        fx_playhead_advance(&playhead, movie, tables.fx_jumps);
        furthest = playhead.frame > furthest ? playhead.frame : furthest;
    }
    CHECK_INT(furthest, 3);
    CHECK_INT(playhead.is_over, 1);
}

static void test_a_movie_with_status_labels_goes_to_the_label(void)
{
    const struct script_fx_movie *movie;
    struct fx_playhead playhead;
    int tick;

    movie = movie_of("fxmovie kettle 1 1 0 -1 0\nfxjump 1 1 0 0\nfxjump 3 3 0 0\nfxstatus 1 2\n" FOUR_FRAMES, "kettle");
    fx_playhead_start(&playhead);
    for (tick = 0; tick < TICKS_TO_RUN; tick++) {
        fx_playhead_advance(&playhead, movie, tables.fx_jumps);
    }
    CHECK_INT(playhead.frame, 1);
    fx_playhead_set_status(&playhead, movie, tables.fx_jumps, 0);
    CHECK_INT(playhead.frame, 1);
    fx_playhead_set_status(&playhead, movie, tables.fx_jumps, 1);
    CHECK_INT(playhead.frame, 2);
    for (tick = 0; tick < TICKS_TO_RUN; tick++) {
        fx_playhead_advance(&playhead, movie, tables.fx_jumps);
    }
    CHECK_INT(playhead.frame, 3);
}

static void test_a_rolled_jump_is_taken_about_one_time_in_its_sides(void)
{
    const struct script_fx_movie *movie;
    struct fx_playhead playhead;
    int tick;
    int visits_to_the_rare_frame;

    movie = movie_of("fxmovie fire 1 1 0 -1 0\nfxjump 0 2 2 5\nfxjump 0 0 0 0\nfxjump 2 0 0 0\n" FOUR_FRAMES, "fire");
    fx_playhead_start(&playhead);
    visits_to_the_rare_frame = 0;
    for (tick = 0; tick < 1000; tick++) {
        fx_playhead_advance(&playhead, movie, tables.fx_jumps);
        visits_to_the_rare_frame = visits_to_the_rare_frame + (playhead.frame == 2);
    }
    CHECK(visits_to_the_rare_frame > 100);
    CHECK(visits_to_the_rare_frame < 250);
}

static void test_each_frame_names_its_own_movie_s_pieces(void)
{
    const struct script_fx_movie *movie;
    const struct script_fx_frame *frame;
    const struct script_fx_piece *piece;
    const char *text;

    text = "fxmovie puff 1 1 0 -1 1\nfxpiece 0 0 0 0.5 0.5 0 0 1 1\nfxframe 0 1 0 0 8 0 8 8 0 8\n"
           "fxmovie wind 1 1 0 -1 2\nfxpiece 0 0 0 0.25 0.25 0 0 0.5 0.5\nfxpiece 1 0.5 0.5 1 1 0.5 0.5 1 1\nfxframe 0 2 0 0 16 0 16 16 0 16\nfxframe 1 1 0 0 16 0 16 16 0 16\n" BLANK_FRAME;
    movie = movie_of(text, "wind");
    CHECK(movie != NULL);
    CHECK_INT(movie->first_piece, 1);
    CHECK_INT(movie->piece_count, 2);
    CHECK_INT(movie->frame_count, 3);
    frame = &tables.fx_frames[movie->first_frame];
    CHECK_INT(frame->first_piece, 1);
    CHECK_INT(frame->piece_count, 2);
    piece = &tables.fx_pieces[frame[1].first_piece];
    CHECK_INT(piece->page, 1);
    CHECK(piece->s0 == 0.5f && piece->t1 == 1.0f);
    CHECK_INT(frame[2].piece_count, 0);
    script_tables_clear(&tables);
    CHECK(!script_tables_read_effects(&tables, "fxmovie puff 1 1 0 -1 1\nfxpiece 0 0 0 1 1 0 0 1 1\nfxframe 1 1 0 0 8 0 8 8 0 8\n", 78u));
}

static void test_a_finish_stops_the_loop_and_ends_on_its_last_frame(void)
{
    const struct script_fx_movie *movie;
    struct fx_playhead playhead;
    int tick;

    movie = movie_of("fxmovie plain 1 1 0 -1 0\n" FOUR_FRAMES "fxmovie lamp 1 1 0 -1 0\nfxjump 0 0 0 0\nfxfinish 1 2\n" FOUR_FRAMES, "lamp");
    CHECK_INT(movie->finish_frame, 1);
    CHECK_INT(movie->finish_last_frame, 2);
    CHECK_INT(script_tables_find_fx_movie(&tables, "plain")->finish_frame, SCRIPT_FX_NO_FRAME);
    fx_playhead_start(&playhead);
    for (tick = 0; tick < TICKS_TO_RUN; tick++) {
        fx_playhead_advance(&playhead, movie, tables.fx_jumps);
    }
    CHECK_INT(playhead.frame, 0);
    CHECK(fx_playhead_finish(&playhead, movie));
    CHECK_INT(playhead.frame, 1);
    fx_playhead_advance(&playhead, movie, tables.fx_jumps);
    CHECK_INT(playhead.frame, 2);
    CHECK_INT(playhead.is_over, 0);
    fx_playhead_advance(&playhead, movie, tables.fx_jumps);
    CHECK_INT(playhead.is_over, 1);
    CHECK(!fx_playhead_finish(&playhead, movie));
    fx_playhead_start(&playhead);
    CHECK(!fx_playhead_finish(&playhead, script_tables_find_fx_movie(&tables, "plain")));
    movie = movie_of("fxmovie cut 1 1 0 -1 0\nfxfinish 2 4\n" FOUR_FRAMES, "cut");
    CHECK(!fx_playhead_finish(&playhead, movie));
}

static void advance_twice(struct fx_playhead *playhead, const struct script_fx_movie *movie)
{
    fx_playhead_advance(playhead, movie, tables.fx_jumps);
    CHECK_INT(playhead->frame, 0);
    fx_playhead_advance(playhead, movie, tables.fx_jumps);
}

static void test_a_burst_rolls_once_and_keeps_its_side_when_rewound(void)
{
    static const int native_rolls[] = { 2, 2, 2, 0, 2, 2, 3, 0, 0, 1, 0, 1, 0, 1, 0, 1 };
    const struct script_fx_movie *movie;
    struct fx_playhead playhead;
    int seen = 0;

    movie = movie_of("fxmovie burst 1 0 0 -1 0\n"
        "fxjump 0 1 3 0\nfxjump 0 2 3 1\nfxjump 0 3 3 2\nfxjump 0 4 3 3\n"
        "fxjump 0 5 3 4\nfxjump 0 6 3 5\nfxjump 0 7 3 6\nfxjump 0 8 3 7\n"
        BLANK_FRAME FOUR_FRAMES FOUR_FRAMES, "burst");
    for (unsigned int i = 0; i < sizeof(native_rolls) / sizeof(native_rolls[0]); i++) {
        fx_playhead_start(&playhead);
        playhead.flip_h = i % 2;
        for (int pass = 0; pass < 2; pass++) {
            advance_twice(&playhead, movie);
            CHECK_INT(playhead.frame, 1 + native_rolls[i] * 2 + (int)(i % 2));
            fx_playhead_rewind(&playhead);
        }
        playhead.flip_h = 0;
        advance_twice(&playhead, movie);
        CHECK_INT(playhead.frame, 1 + native_rolls[i] * 2);
        seen |= 1 << (playhead.frame - 1);
        fx_playhead_rewind(&playhead);
        playhead.flip_h = 1;
        advance_twice(&playhead, movie);
        CHECK_INT(playhead.frame, 2 + native_rolls[i] * 2);
        seen |= 1 << (playhead.frame - 1);
    }
    CHECK_INT(seen, 0xff);
}

int main(void)
{
    test_a_burst_rolls_once_and_keeps_its_side_when_rewound();
    test_a_movie_with_no_jumps_plays_as_its_age_says();
    test_every_frame_shows_for_its_whole_time_from_the_first_tick();
    test_a_label_starts_its_frame_afresh();
    test_the_table_keeps_each_movie_s_jumps_and_status_frames();
    test_a_movie_that_reads_status_loops_until_the_game_changes_it();
    test_a_movie_with_status_labels_goes_to_the_label();
    test_a_rolled_jump_is_taken_about_one_time_in_its_sides();
    test_each_frame_names_its_own_movie_s_pieces();
    test_a_finish_stops_the_loop_and_ends_on_its_last_frame();
    return test_finish("unit/fx_playhead");
}
