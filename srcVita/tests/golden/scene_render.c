#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host/host_platform.h"
#include "host/host_renderer.h"
#include "game_settings.h"
#include "input.h"
#include "renderer.h"
#include "run_log.h"
#include "scene_stage.h"
#include "scene_view.h"
#include "script_player.h"
#include "script_view.h"
#include "texture_cache.h"
#include "viewer_app.h"

#define FRAME_US 16667ULL
#define FAST_TICKS_PER_FRAME 240
#define FRAMES_MOST_TO_REACH_A_POINT 4000000
#define LOAD_ROUNDS 6
#define UPLOADS_PER_ROUND 64
#define PATH_MOST 1024
#define POINT_MOST 4096
#define SMALL_COLUMNS 60
#define SMALL_ROWS 34
#define CELL_DIFFERENCE_LEAST 24
#define FLASH_CELLS_LEAST 12

static const struct renderer_color black = { 0.0f, 0.0f, 0.0f, 1.0f };
static struct input_state no_input;

static void draw_until_the_art_is_in(void)
{
    int round;

    for (round = 0; round < LOAD_ROUNDS; round++) {
        renderer_begin_frame(black);
        viewer_app_draw();
        renderer_end_frame();
        if (texture_cache_loading_count() == 0) {
            return;
        }
        texture_cache_upload_finished_reads(UPLOADS_PER_ROUND);
    }
}

static void run_one_frame(void)
{
    host_clock_advance_us(FRAME_US);
    viewer_app_update(&no_input, FRAME_US);
    texture_cache_upload_finished_reads(UPLOADS_PER_ROUND);
    // the game copies its last drawn picture for split screens and ghost view swaps
    if (script_player_is_active() && script_view_wants_snapshot()) {
        draw_until_the_art_is_in();
    }
}

static int run_fast_to(const char *kind, const char *name)
{
    int frame;

    script_player_set_fast_forward(FAST_TICKS_PER_FRAME);
    script_player_run_until(kind, name);
    for (frame = 0; frame < FRAMES_MOST_TO_REACH_A_POINT; frame++) {
        run_one_frame();
        if (script_player_is_paused()) {
            script_player_set_paused(0);
            return 1;
        }
        if (!script_player_is_active()) {
            return 0;
        }
    }
    return 0;
}

static void save_frame(const char *folder, const char *label, int number)
{
    char path[PATH_MOST];

    draw_until_the_art_is_in();
    snprintf(path, sizeof(path), "%s/%s_%06d_tick%u.ppm", folder, label, number, script_player_tick());
    if (!host_renderer_save_screen(path)) {
        fprintf(stderr, "cannot write %s\n", path);
        exit(1);
    }
    printf("%s\n", path);
}

static int cells_that_differ(const unsigned char *one, const unsigned char *other)
{
    int count;
    int cell;

    count = 0;
    for (cell = 0; cell < SMALL_COLUMNS * SMALL_ROWS; cell++) {
        int channel;

        for (channel = 0; channel < 3; channel++) {
            if (abs((int)one[cell * 3 + channel] - (int)other[cell * 3 + channel]) > CELL_DIFFERENCE_LEAST) {
                count = count + 1;
                break;
            }
        }
    }
    return count;
}

//* prints a frame that differs from both its neighbours while they match each other
static void look_for_a_flash(int frame)
{
    static unsigned char small[3][SMALL_COLUMNS * SMALL_ROWS * 3];
    static unsigned int ticks[3];
    static int last_frame;
    static int run;
    int in;
    int out;
    int across;

    run = frame == last_frame + 1 ? run + 1 : 1;
    last_frame = frame;
    memmove(small[0], small[1], sizeof(small[0]) * 2);
    ticks[1] = ticks[2];
    ticks[2] = script_player_tick();
    draw_until_the_art_is_in();
    host_renderer_shrink_screen(small[2], SMALL_COLUMNS, SMALL_ROWS);
    if (run < 3) {
        return;
    }
    in = cells_that_differ(small[0], small[1]);
    out = cells_that_differ(small[1], small[2]);
    across = cells_that_differ(small[0], small[2]);
    if (in >= FLASH_CELLS_LEAST && out >= FLASH_CELLS_LEAST && across * 3 < (in < out ? in : out)) {
        printf("flash frame=%d tick=%u in=%d out=%d across=%d\n", frame - 1, ticks[1], in, out, across);
    }
}

//* prints a frame whose room or effects reach past the art, onto the black beside a narrow room
static void look_beside_the_room(int frame)
{
    const struct scene_stage *stage;
    struct renderer_rect art;
    int lit[2];

    stage = scene_stage_view();
    art = scene_view_art_on_screen(stage);
    if (stage->world_is_covered || stage->soul_mode_is_on || stage->plate_count == 0 || (art.x < 1.0f && art.x + art.width > (float)RENDERER_WIDTH - 1.0f)) {
        return;
    }
    draw_until_the_art_is_in();
    renderer_begin_frame(black);
    scene_view_draw_world(stage);
    script_view_draw_on_world();
    scene_view_draw_covers(stage);
    renderer_end_frame();
    lit[0] = host_renderer_lit_pixels(0, (int)floorf(art.x));
    lit[1] = host_renderer_lit_pixels((int)ceilf(art.x + art.width), RENDERER_WIDTH);
    printf("beside frame=%d tick=%u room=%s left=%d right=%d edge=%d\n", frame, script_player_tick(), stage->plates[0].texture_name, lit[0], lit[1], (int)art.x);
}

static int go_through_listed_frames(const char *list_path, const char *folder, const char *purpose)
{
    FILE *list;
    int wanted;
    int frame;

    list = fopen(list_path, "r");
    if (list == NULL) {
        fprintf(stderr, "cannot read %s\n", list_path);
        return 1;
    }
    frame = 0;
    while (fscanf(list, "%d", &wanted) == 1) {
        for (; frame < wanted; frame++) {
            run_one_frame();
        }
        if (strcmp(purpose, "beside") == 0) {
            look_beside_the_room(frame);
        } else if (strcmp(purpose, "flashes") == 0) {
            look_for_a_flash(frame);
        } else {
            save_frame(folder, "frame", frame);
        }
    }
    fclose(list);
    return 0;
}

int main(int argument_count, char **arguments)
{
    char point[POINT_MOST];
    char *name;
    const char *assets;
    const char *output;
    int frames;
    int every;
    int index;
    int frame;

    if (argument_count < 4) {
        fprintf(stderr, "usage: scene_render <set folder> <output folder> <tick:N[,N...] | step:N | script:NAME | act:NAME | frames:FILE | flashes:FILE | beside:FILE> [frames] [frames between]\n");
        return 2;
    }
    assets = arguments[1];
    output = arguments[2];
    snprintf(point, sizeof(point), "%s", arguments[3]);
    name = strchr(point, ':');
    if (name == NULL) {
        fprintf(stderr, "a point is kind:name\n");
        return 2;
    }
    *name = '\0';
    name = name + 1;
    frames = argument_count > 4 ? atoi(arguments[4]) : 1;
    every = argument_count > 5 ? atoi(arguments[5]) : 1;
    host_files_keep_device_files_in(output);
    run_log_open("ux0:data/ghosttrick/run.log");
    renderer_init();
    game_settings_defaults(game_settings_now());
    viewer_app_start(assets);
    if (!viewer_app_has_assets()) {
        fprintf(stderr, "no assets in %s\n", assets);
        return 1;
    }
    viewer_app_play_script("route");
    script_player_set_auto_play(1);
    if (strcmp(point, "frames") == 0 || strcmp(point, "flashes") == 0 || strcmp(point, "beside") == 0) {
        index = go_through_listed_frames(name, output, point);
        run_log_flush();
        return index;
    }
    for (name = strtok(name, ","); name != NULL; name = strtok(NULL, ",")) {
        if (!run_fast_to(point, name)) {
            fprintf(stderr, "the game ended before %s:%s\n", point, name);
            return 1;
        }
        for (index = 0; index < frames; index++) {
            save_frame(output, arguments[3][0] == 't' ? "tick" : point, index);
            for (frame = 0; frame < every; frame++) {
                run_one_frame();
            }
        }
    }
    run_log_flush();
    return 0;
}
