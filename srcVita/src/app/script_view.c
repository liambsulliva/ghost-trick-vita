#include <math.h>
#include <stdio.h>
#include <string.h>
#include "class_effects.h"
#include "dark_cover.h"
#include "film_belts.h"
#include "fx_playhead.h"
#include "ghost_tint.h"
#include "native_depth.h"
#include "phone_split.h"
#include "rain_field.h"
#include "renderer.h"
#include "scene_stage.h"
#include "scene_view.h"
#include "script_talk.h"
#include "script_outputs.h"
#include "script_ui_view.h"
#include "script_view.h"
#include "soul_chain.h"
#include "soul_cloud.h"
#include "soul_transition.h"
#include "swirl_waves.h"
#include "telephone_lights.h"
#include "texture_cache.h"
#include "ds_units.h"

#define VIEW_EFFECT_MAX 16
#define TICKS_FROM_DELETE_TO_CLOSE 2
#define VIEW_CLASS_EFFECT_MAX 24
#define WATER_FADE_ROWS 64
#define WATER_FADE_WIDTH 8
#define SMOKE_FADE_ROWS 32
#define SMOKE_FADE_WIDTH 8
#define SMOKE_FADE_DS_HEIGHT 128.0f
#define WATER_POINTS_ACROSS_SCREEN 24
#define VIEW_FREE_UNIT_MAX 16
#define COVER_PIXELS_PER_SCREEN_PIXEL ((float)DARK_COVER_WIDTH / (float)RENDERER_WIDTH)
#define CLOCK_EFFECT 0x2b
#define FX_PIECES_PER_DRAW 64
#define DS_HALF_WIDTH (DS_VIEW_WIDTH * 0.5f)
#define DS_HALF_HEIGHT (DS_VIEW_HEIGHT * 0.5f)
#define VIEW_EFFECT_NAME_MAX 32
#define BOX_BOTTOM_TEXTURE "talk_box_bottom"
#define BOX_TOP_TEXTURE "talk_box_top"
#define CURSOR_TEXTURE "talk_cursor"
#define BOX_BOTTOM_X 0.0f
#define BOX_BOTTOM_Y 412.0f
#define BOX_BOTTOM_WIDTH 960.0f
#define BOX_TOP_ALONE 1
#define BOX_TOP_WITH_HEAD 2
#define BOX_TOP_ALONE_X 188.0f
#define BOX_TOP_WITH_HEAD_X 255.5f
#define BOX_TOP_Y 3.0f
#define BOX_TOP_WIDTH 584.0f
#define BOX_TOP_HEIGHT 144.0f
#define BOX_HEIGHT 132.0f
#define HEAD_X 120.0f
#define HEAD_Y 0.5f
#define HEAD_SIZE 180.5f
#define FACE_X 600.0f
#define FACE_Y 2.0f
#define FACE_WIDTH 360.0f
#define FACE_HEIGHT 540.0f
#define CURSOR_WIDTH 16.0f
#define CURSOR_HEIGHT 24.0f
#define CURSOR_MARGIN_RIGHT 24.0f
#define CURSOR_MARGIN_BOTTOM 12.0f
#define CURSOR_SWAY_TICKS 40u
#define CURSOR_SWAY_PIXELS 5.0f
#define RING_PULSE_TICKS 60u
#define RING_SMALLEST_SIZE 0.75f
#define VIEW_CORE_MARK_MAX (SCRIPT_OBJECT_MAX * SCRIPT_CORE_SLOT_COUNT)
#define SOUL_BLOB_TEXTURE "soul_blob"
#define SOUL_GLOW_TEXTURE "soul_glow"
#define SOUL_ORB_TEXTURE "soul_orb"
#define SOUL_BLOB_DISC_FRACTION 0.59f
#define START_RING_TEXTURE "core_ring"
#define START_PULSE_TICKS 75
#define START_PULSE_RISE_TICKS 36
#define START_DISC_SMALLEST 25.0f
#define START_DISC_LARGEST 33.5f
#define START_HALO_SMALLEST 41.0f
#define START_HALO_LARGEST 56.0f
#define START_HALO_ALPHA 0.68f
#define START_RING_FROM_TICK 21
#define START_RING_TICKS 45
#define START_RING_SMALLEST 56.0f
#define START_RING_LARGEST 87.0f
#define START_RING_STRONGEST 0.54f
#define START_RING_FAINTEST 0.27f
#define START_RING_LINE_FRACTION 0.94f
#define SOUL_TWO_PI 6.2831853f
#define CORE_GLOW_SIZE (32.0f * 0.7f * VITA_PIXELS_PER_DS_PIXEL)
#define CORE_GLOW_FAINTEST 72u
#define CORE_GLOW_PULSE_HALF_TICKS 21u
#define HINT_PULSE_FAINTEST 0.25f
#define HINT_PULSE_SIZE 84.0f
#define HINT_PULSE_GROWTH 0.8f
#define CORE_ORB_SIZE (16.0f * VITA_PIXELS_PER_DS_PIXEL)
#define CORE_ORB_SOLID_RADIUS (3.0f * VITA_PIXELS_PER_DS_PIXEL)
#define MARK_ART_TEXTURE "ui_mark"
#define MARK_ART_WIDTH 512.0f
#define MARK_ART_HEIGHT 256.0f
#define MARK_ORB_CELL_X 2.0f
#define MARK_ORB_CELL_Y 2.0f
#define MARK_ORB_CELL_SIZE 192.0f
#define MARK_RING_CELL_X 197.0f
#define MARK_RING_CELL_Y 1.0f
#define MARK_RING_CELL_SIZE 182.0f
#define MARK_ORB_SIZE 96.0f
#define MARK_RING_SIZE 91.0f
#define MARK_RING_GROWTH 45.5f
#define MARK_CORE_STARTS_AT 30.0f
#define MARK_GROW_TICKS 10.0f
#define MARK_ORB_FADES_AT 125.0f
#define MARK_ORB_GONE_AT 130.0f
#define MARK_CORE_ENDS_AT 135.0f
#define MARK_LEADER_STARTS_AT 30.0f
#define MARK_LEADER_SHOWN_AT 40.0f
#define MARK_LEADER_FADES_AT 155.0f
#define MARK_LEADER_GONE_AT 165.0f
#define MARK_LONG_AT 9
#define MARK_EDGE_DS_PIXELS 50
#define MARK_SWAP_RIGHT_LIMIT 32.0f
#define MARK_SWAP_TOP_LIMIT 56.0f
#define MARK_LEADER_REACH 135.0f
#define MARK_LONG_REACH 210.0f
#define MARK_LEADER_DRIFT 15.0f
#define MARK_ELBOW_RISE 75.0f
#define MARK_ELBOW_LENGTH 120.0f
#define MARK_LONG_ELBOW_LENGTH 190.0f
#define MARK_NO_ACTION "-"
#define MARK_SCREEN_MARGIN 8.0f
#define MARK_LINE_THICKNESS 2.0f
#define MARK_GLYPH_SHEET "hud_sheet"
#define MARK_GLYPH_SIZE 18.0f
#define MARK_GLYPH_GAP 3.0f
#define MARK_GLYPH_CELL_WIDTH 0.078125f
#define MARK_GLYPH_CELL_HEIGHT 0.15625f
#define LIGHTNING_POINT_COUNT 36
#define LIGHTNING_WAVES 14.0f
#define LIGHTNING_WAVE_STEP 1.1f
#define LIGHTNING_HALF_TURN 3.14159265f
#define LIGHTNING_BEND 9.0f
#define LIGHTNING_EDGE_RADIUS 7.5f
#define LIGHTNING_MIDDLE_RADIUS 4.0f
#define FILM_STRIP_TEXTURE "film_strip"
#define FILM_CORNER_TEXTURE "film_corner"
#define FILM_TILE_SIZE 45.0f
#define FILM_FIRST_TILE_X -31.5f
#define FILM_TILE_ABOVE_SCREEN 5.8f
#define FILM_SCROLL_PER_TICK 0.703125f
#define FX_DEGREES_TO_RADIANS 0.017453293f
#define FILM_CORNER_WIDTH 45.0f
#define FILM_CORNER_WHOLE_HEIGHT 56.25f
#define FILM_CORNER_FIRST_V 0.1625f
#define FILM_CORNER_TOP 31.5f
#define FILM_CORNER_BEYOND_SCREEN 19.7f
#define RAIN_HALF_WIDTH 0.5f
#define PHONE_CAP_TEXTURE "phone_cap"
#define PHONE_STRIP_TEXTURE "phone_strip"
#define PHONE_STRIP_TOP 69.5f
#define PHONE_STRIP_HEIGHT 405.0f
#define PHONE_CAP_TOP 25.1375f
#define PHONE_CAP_HEIGHT 98.4375f
#define MOVIE_FRAMES_LOADED_AHEAD 16
#define MOVIE_FRAMES_BUFFERED_BEFORE_PLAYING 12
#define MOVIE_TEXTURE_PREFIX "movie_"
#define MOVIE_NAME_EXTRA 20
#define SWIRL_TEXTURE "swirl_back"
#define SWIRL_PARTICLE_TEXTURE "swirl_particle"
#define SWIRL_SIZE 1200.0f
#define SWIRL_TURN_PER_TICK 0.004f
#define SWIRL_PARTICLE_LIGHT (24.0f / 31.0f)
#define SWIRL_GLOW_ALPHA_OVER_WAVES 20
#define SOUL_BEAM_TEXTURE "soul_beam"
#define SOUL_BEAM_HALF_WIDTH (6.375f * VITA_PIXELS_PER_DS_PIXEL)
#define SOUL_BEAM_CAP_LENGTH (4.0f * VITA_PIXELS_PER_DS_PIXEL)
#define SOUL_BEAM_EDGES (SOUL_CHAIN_POINTS + 2)
#define CHAIN_SEGMENT_SHORTEST 0.5f
#define CHAIN_JOINT_BEFORE_IT_S 49.0f
#define CHAIN_LAST_JOINT_S 56.0f
#define CHAIN_TEXTURE_S_SPAN 64.0f
#define EMPHASIS_MARK_EFFECT 5
#define SOUL_SPARKS_MOVIE "deadtricklight"
#define SWAP_GLOW_MOVIE "coreactionexchangecore"
#define CALL_MOVIE "cmn_tell_coreeff01"
#define SWAP_STRAND_COUNT 3
#define SWAP_STRAND_WIDTH_STEP (34.0f / 204.0f)
#define SWAP_RING_HALF_WIDTH (0.375f * VITA_PIXELS_PER_DS_PIXEL)
#define STAFF_SCREEN_TEXTURE "staff_%02d_%02d"

struct view_effect {
    float degrees;
    int is_mirrored;
    int in_use;
    char name[VIEW_EFFECT_NAME_MAX];
    const struct script_effect_row *row;
    const struct script_fx_movie *fx_movie;
    float x;
    float y;
    int age_ticks;
    struct fx_playhead playhead;
    int is_stopped;
    int runs_in_a_halted_world;
    int spared_from_grey;
    int color_level;
    int fade_ticks;
    int fade_ticks_left;
    int fade_has_begun;
    float scale_x;
    float scale_y;
    float ramp_from_x;
    float ramp_from_y;
    float ramp_to_x;
    float ramp_to_y;
    int ramp_ticks;
    int ramp_tick;
};

struct view_class_effect {
    int in_use;
    int is_stopped;
    char name[VIEW_EFFECT_NAME_MAX];
    struct class_effect state;
};

struct view_free_unit {
    int in_use;
    unsigned int class_id;
    struct telephone_light light;
    struct fx_playhead ball;
};

struct view_core_mark {
    float x;
    float y;
    unsigned int marked_at_tick;
    int is_set;
    enum script_core_color color;
    float opacity;
};

static int staff_roll_is_drawn;
static int staff_roll_page;
static int staff_roll_screen_count;
static float staff_roll_scroll;
static const struct renderer_color movie_black = { 0.0f, 0.0f, 0.0f, 1.0f };
static int film_scroll_is_paused;
static float film_scroll;
static int still_is_wanted;
static int still_follows_shake;
static int still_is_ready;
static float still_alpha = 1.0f;
static int still_holds_a_fade;
static int still_holds_a_cover;
static const struct renderer_color white = { 1.0f, 1.0f, 1.0f, 1.0f };
static const struct renderer_color room_red = { 1.0f, 0.0f, 0.0f, 1.0f };
//* the presets of the package's guicolorpreset.gcp
static const struct renderer_color text_colors[SCRIPT_TALK_COLOR_COUNT] = {
    { 0.0f, 0.0f, 0.0f, 1.0f },
    { 245.0f / 255.0f, 0.0f / 255.0f, 0.0f / 255.0f, 1.0f },
    { 0.0f / 255.0f, 136.0f / 255.0f, 255.0f / 255.0f, 1.0f },
    { 0.0f / 255.0f, 166.0f / 255.0f, 0.0f / 255.0f, 1.0f },
    { 1.0f, 1.0f, 1.0f, 1.0f },
    { 0.0f, 0.0f, 0.0f, 1.0f },
    { 0.0f, 0.0f, 0.0f, 1.0f },
    { 0.0f, 0.0f, 0.0f, 1.0f }
};
//* entries 6, 9 and 12 of the cartridge's text palette, cpac_2d block 0 entry 5
static const struct renderer_color ds_text_colors[SCRIPT_TALK_COLOR_COUNT] = {
    { 0.0f, 0.0f, 0.0f, 1.0f },
    { 247.0f / 255.0f, 16.0f / 255.0f, 16.0f / 255.0f, 1.0f },
    { 24.0f / 255.0f, 132.0f / 255.0f, 231.0f / 255.0f, 1.0f },
    { 8.0f / 255.0f, 189.0f / 255.0f, 8.0f / 255.0f, 1.0f },
    { 1.0f, 1.0f, 1.0f, 1.0f },
    { 0.0f, 0.0f, 0.0f, 1.0f },
    { 0.0f, 0.0f, 0.0f, 1.0f },
    { 0.0f, 0.0f, 0.0f, 1.0f }
};

static const struct script_tables *tables;
static struct script_talk_view talk;
static float talk_window_shake_x;
static float talk_window_shake_y;
static int talk_plate_is_up;
static float talk_plate_white;
static int talk_is_showing;
static int soul_is_on;
static struct soul_cloud soul_flame;
static int soul_flame_is_new;
static struct script_ghost_flame waiting_flames[SCRIPT_GHOST_COUNT];
static struct soul_cloud waiting_flame_clouds[SCRIPT_GHOST_COUNT];
static int active_flame_is_hidden;
static int active_flame_is_dim;
static int cores_are_in_front;
static struct view_effect effects[VIEW_EFFECT_MAX];
static struct view_effect *newest_effect;
static struct view_class_effect *newest_class_effect;
static int world_is_halted;
static unsigned int age_ticks;
static int cursor_is_shown;
static int cursor_motion;
static int mark_core_info;
static int mark_object_is_shown;
static int mark_age_ticks;
static int mark_room;
static int mark_direction_chosen;
static float mark_side;
static float mark_vertical;
static int chain_is_out;
static struct soul_chain soul_line;
static float mark_x;
static float mark_y;
static float flash_alpha;
static struct film_belts film_belts;
static int swirl_is_on;
static int swirl_is_black;
static unsigned int swirl_started_at_tick;
static struct rain_field rain;
static int phone_split_index = -1;
static int phone_split_signal_age;
static int phone_split_belts_were_on;
static int phone_split_opened_the_belts;
static int phone_split_capture_is_ready;
static struct phone_split_spawn phone_split_spawn;
static const struct script_movie *playing_movie;
static const struct script_fx_movie *sparks_movie;
static const struct script_fx_movie *call_movie;
static const struct script_fx_movie *swap_glow_movie;
static struct fx_playhead swap_glow;
static struct script_exchange_picture exchange_picture;
static float swap_glow_x[2];
static float swap_glow_y[2];
static unsigned int movie_started_at_tick;
static int movie_last_ready_frame;
static int movie_stops_at_the_next_tick;
static int sparks_elapsed_ticks;
static float sparks_x;
static float sparks_y;
static float cursor_x;
static float cursor_y;
static float cursor_from_x;
static float cursor_from_y;
static struct view_core_mark core_marks[VIEW_CORE_MARK_MAX];
static const struct renderer_color start_pulse_blue = { 0.0f, 0.57f, 0.84f, 1.0f };
static int hint_pulse_is_on;
static float start_pulse_x;
static float start_pulse_y;
static float start_pulse_opacity;
static int start_pulse_ticks;
static float hint_pulse_x;
static float hint_pulse_y;
static float hint_pulse_level;

static struct view_class_effect class_effects[VIEW_CLASS_EFFECT_MAX];
static struct view_free_unit free_units[VIEW_FREE_UNIT_MAX];
static struct dark_cover dark_cover_state;
static renderer_texture dark_cover_texture = RENDERER_NO_TEXTURE;

static renderer_texture water_texture = RENDERER_NO_TEXTURE;
static renderer_texture smoke_texture = RENDERER_NO_TEXTURE;

static void clear_dark_cover_texture(void)
{
    if (dark_cover_texture != RENDERER_NO_TEXTURE) {
        renderer_texture_destroy(dark_cover_texture);
        dark_cover_texture = RENDERER_NO_TEXTURE;
    }
    dark_cover_state.drawn_shape_count = -1;
}

static int class_effect_is_named(const struct view_class_effect *effect, const char *name)
{
    return effect->in_use && (name[0] == '*' || (name[0] == '@' && strstr(effect->name, name + 1) != NULL) || strcmp(effect->name, name) == 0);
}

static void forget_the_waiting_flames(void)
{
    int ghost;

    memset(waiting_flames, 0, sizeof(waiting_flames));
    for (ghost = 0; ghost < SCRIPT_GHOST_COUNT; ghost++) {
        soul_cloud_reset(&waiting_flame_clouds[ghost]);
    }
}

void script_view_start(const struct script_tables *new_tables)
{
    film_belts_reset(&film_belts);
    film_scroll_is_paused = 0;
    film_scroll = 0.0f;
    still_is_wanted = 0;
    still_is_ready = 0;
    playing_movie = NULL;
    movie_stops_at_the_next_tick = 0;
    movie_last_ready_frame = -1;
    tables = new_tables;
    sparks_movie = tables != NULL ? script_tables_find_fx_movie(tables, SOUL_SPARKS_MOVIE) : NULL;
    sparks_elapsed_ticks = 0;
    call_movie = tables != NULL ? script_tables_find_fx_movie(tables, CALL_MOVIE) : NULL;
    swap_glow_movie = tables != NULL ? script_tables_find_fx_movie(tables, SWAP_GLOW_MOVIE) : NULL;
    memset(&exchange_picture, 0, sizeof(exchange_picture));
    fx_playhead_start(&swap_glow);
    swap_glow.is_over = 1;
    memset(&talk, 0, sizeof(talk));
    talk_is_showing = 0;
    script_view_talk_window_shaken(0, 0);
    script_view_talk_plate_changed(0, 0.0f);
    mark_object_is_shown = 0;
    mark_room = -1;
    mark_direction_chosen = 0;
    chain_is_out = 0;
    flash_alpha = 0.0f;
    swirl_is_on = 0;
    swirl_is_black = 0;
    memset(core_marks, 0, sizeof(core_marks));
    soul_transition_stop();
    soul_is_on = 0;
    soul_cloud_reset(&soul_flame);
    soul_flame_is_new = 0;
    forget_the_waiting_flames();
    active_flame_is_hidden = 0;
    active_flame_is_dim = 0;
    cores_are_in_front = 0;
    cursor_is_shown = 0;
    hint_pulse_is_on = 0;
    start_pulse_opacity = 0.0f;
    start_pulse_ticks = 0;
    age_ticks = 0;
    world_is_halted = 0;
    newest_effect = NULL;
    newest_class_effect = NULL;
    memset(effects, 0, sizeof(effects));
    memset(class_effects, 0, sizeof(class_effects));
    memset(free_units, 0, sizeof(free_units));
    clear_dark_cover_texture();
    if (water_texture != RENDERER_NO_TEXTURE) {
        renderer_texture_destroy(water_texture);
        water_texture = RENDERER_NO_TEXTURE;
    }
    if (smoke_texture != RENDERER_NO_TEXTURE) {
        renderer_texture_destroy(smoke_texture);
        smoke_texture = RENDERER_NO_TEXTURE;
    }
    phone_split_index = -1;
    staff_roll_is_drawn = 0;
    rain_field_seed(&rain);
    scene_stage_set_soul_mode(0);
}

void script_view_talk_changed(const struct script_talk_view *view)
{
    if (view == NULL || view->page == NULL) {
        talk_is_showing = 0;
        return;
    }
    talk = *view;
    talk_is_showing = 1;
}

int script_view_upper_box_overlaps(float x, float y, float width, float height)
{
    float left;
    float top;
    float box_x;

    if (!talk_is_showing || !talk.page->is_top_box || talk.box_is_hidden) {
        return 0;
    }
    scene_view_world_to_screen(scene_stage_view(), x, y, &left, &top);
    box_x = talk.page->is_top_box == BOX_TOP_WITH_HEAD ? BOX_TOP_WITH_HEAD_X : BOX_TOP_ALONE_X;
    return left < box_x + BOX_TOP_WIDTH && left + width * VITA_PIXELS_PER_DS_PIXEL > box_x &&
        top < BOX_TOP_Y + BOX_TOP_HEIGHT && top + height * VITA_PIXELS_PER_DS_PIXEL > BOX_TOP_Y;
}

void script_view_talk_window_shaken(int x, int y)
{
    talk_window_shake_x = (float)x * VITA_PIXELS_PER_DS_PIXEL;
    talk_window_shake_y = (float)y * VITA_PIXELS_PER_DS_PIXEL;
}

void script_view_talk_plate_changed(int is_up, float white_amount)
{
    talk_plate_is_up = is_up;
    talk_plate_white = white_amount;
}

void script_view_soul_changed(int is_on, int with_effect)
{
    //* native func_02032914 builds a new flame with each view, and its first update comes on the next tick
    if (is_on && !soul_is_on) {
        soul_cloud_reset(&soul_flame);
        soul_flame_is_new = 1;
    }
    soul_is_on = is_on;
    soul_cloud_set_on(&soul_flame, is_on);
    scene_stage_set_soul_mode(is_on);
    if (!with_effect || scene_stage_view()->card_texture[0] != '\0') {
        soul_transition_stop();
        soul_transition_restart_sweep();
    } else if (is_on) {
        soul_transition_begin_entering();
    } else {
        soul_transition_begin_leaving();
    }
}

int script_view_soul_screen_position(float *x, float *y)
{
    if (!soul_is_on || !cursor_is_shown) {
        return 0;
    }
    scene_view_world_to_screen(scene_stage_view(), cursor_x, cursor_y, x, y);
    return 1;
}

void script_view_chain_moved(const struct soul_chain *chain, int is_out)
{
    soul_line = *chain;
    chain_is_out = is_out;
}

void script_view_exchange_changed(const struct script_exchange_picture *picture)
{
    int end;

    if (picture->cores_glow && !exchange_picture.cores_glow) {
        fx_playhead_start(&swap_glow);
        if (swap_glow_movie != NULL) {
            fx_playhead_advance(&swap_glow, swap_glow_movie, tables->fx_jumps);
        }
    } else if (swap_glow_movie != NULL && !swap_glow.is_over) {
        fx_playhead_advance(&swap_glow, swap_glow_movie, tables->fx_jumps);
    }
    if (!picture->cores_glow && exchange_picture.cores_glow && (swap_glow_movie == NULL || !fx_playhead_finish(&swap_glow, swap_glow_movie))) {
        swap_glow.is_over = 1;
    }
    for (end = 0; end < 2 && picture->cores_glow; end++) {
        swap_glow_x[end] = picture->x[end];
        swap_glow_y[end] = picture->y[end];
    }
    exchange_picture = *picture;
}

void script_view_cursor_moved(int is_shown, float x, float y, float from_x, float from_y, int motion)
{
    cursor_is_shown = is_shown;
    cursor_x = x;
    cursor_y = y;
    cursor_from_x = from_x;
    cursor_from_y = from_y;
    cursor_motion = motion;
}

void script_view_set_room(int room)
{
    mark_room = room;
    mark_direction_chosen = 0;
}

void script_view_mark_changed(int is_shown, int core_info, int age_ticks, float x, float y)
{
    if (!is_shown || core_info != mark_core_info || age_ticks < mark_age_ticks) {
        mark_direction_chosen = 0;
    }
    mark_object_is_shown = is_shown;
    mark_age_ticks = age_ticks;
    mark_x = x;
    mark_y = y;
    mark_core_info = core_info;
}

void script_view_film_frame_changed(int is_on, int with_slide)
{
    film_belts_ask(&film_belts, is_on, with_slide);
}

void script_view_film_frame_cleared(void)
{
    film_belts_reset(&film_belts);
}

void script_view_film_scroll_paused(int is_paused)
{
    film_scroll_is_paused = is_paused;
}

void script_view_screen_still_changed(int is_on, int follows_shake)
{
    still_is_wanted = is_on;
    still_follows_shake = follows_shake;
    still_is_ready = 0;
    still_alpha = 1.0f;
}

void script_view_screen_still_faded(float alpha)
{
    still_alpha = alpha;
}

void script_view_swirl_changed(int is_on)
{
    if (is_on && !swirl_is_on) {
        swirl_started_at_tick = age_ticks;
    }
    swirl_is_on = is_on;
    swirl_is_black = 0;
}

void script_view_swirl_blacked_out(void)
{
    swirl_is_black = 1;
}

void script_view_swirl_effect_played(int is_on)
{
    if (is_on) {
        soul_transition_begin_time_move();
    }
}

void script_view_movie_started(const char *name)
{
    playing_movie = script_tables_find_movie(tables, name);
    still_is_wanted = 0;
    still_is_ready = 0;
    movie_started_at_tick = age_ticks + 1u;
    movie_last_ready_frame = -1;
    movie_stops_at_the_next_tick = 0;
}

void script_view_movie_stopped(void)
{
    movie_stops_at_the_next_tick = 1;
}

void script_view_soul_flash_changed(float alpha)
{
    flash_alpha = alpha;
}

void script_view_soul_sparks_changed(int elapsed_ticks, float x, float y)
{
    sparks_elapsed_ticks = elapsed_ticks;
    sparks_x = x;
    sparks_y = y;
}

void script_view_hint_changed(const struct script_hint_view *view)
{
    hint_pulse_is_on = view->pulse_is_on;
    hint_pulse_x = view->pulse_x;
    hint_pulse_y = view->pulse_y;
    hint_pulse_level = view->pulse_level;
}

void script_view_soul_start_pulsed(float x, float y, float opacity)
{
    start_pulse_x = x;
    start_pulse_y = y;
    start_pulse_ticks = opacity > 0.0f && start_pulse_opacity > 0.0f ? (start_pulse_ticks + 1) % START_PULSE_TICKS : 0;
    start_pulse_opacity = opacity;
}

void script_view_flame_changed(const struct script_ghost_flame *flame)
{
    int is_waiting;

    if (flame->ghost < 0 || flame->ghost >= SCRIPT_GHOST_COUNT) {
        return;
    }
    is_waiting = flame->is_shown && !flame->is_active;
    if (is_waiting != waiting_flames[flame->ghost].is_shown) {
        soul_cloud_set_on(&waiting_flame_clouds[flame->ghost], is_waiting);
    }
    if (flame->is_active) {
        if (active_flame_is_hidden == flame->is_shown) {
            soul_cloud_set_on(&soul_flame, flame->is_shown);
        }
        active_flame_is_hidden = !flame->is_shown;
        active_flame_is_dim = flame->is_dim;
        cores_are_in_front = flame->is_in_front;
    }
    waiting_flames[flame->ghost] = *flame;
    waiting_flames[flame->ghost].is_shown = is_waiting;
}

void script_view_core_marked(int object_index, int slot, float x, float y, enum script_core_color color, float opacity)
{
    int mark;

    mark = object_index * SCRIPT_CORE_SLOT_COUNT + slot;
    if (object_index >= 0 && slot >= 0 && slot < SCRIPT_CORE_SLOT_COUNT && mark < VIEW_CORE_MARK_MAX) {
        core_marks[mark].color = color;
        core_marks[mark].opacity = opacity;
        core_marks[mark].x = x;
        core_marks[mark].y = y;
        core_marks[mark].marked_at_tick = age_ticks;
        core_marks[mark].is_set = 1;
    }
}

static struct view_effect *find_free_effect(void)
{
    int index;

    for (index = 0; index < VIEW_EFFECT_MAX; index++) {
        if (!effects[index].in_use) {
            return &effects[index];
        }
    }
    return NULL;
}

static void rain_screen_origin(float *center_x, float *top_y)
{
    scene_view_screen_to_world(scene_stage_view(), (float)RENDERER_WIDTH / 2.0f, ((float)RENDERER_HEIGHT - SCENE_VIEW_DS_SCREEN_HEIGHT * VITA_PIXELS_PER_DS_PIXEL) / 2.0f, center_x, top_y);
}

static int rain_is_alive(void)
{
    int index;

    for (index = 0; index < VIEW_EFFECT_MAX; index++) {
        if (effects[index].in_use && effects[index].row->kind == SCRIPT_EFFECT_RAIN) {
            return 1;
        }
    }
    return 0;
}

//* every effect the view draws starts here, so none can miss a value the drawing multiplies by
static void start_effect_at(struct view_effect *effect, const struct script_effect_row *row, float x, float y)
{
    memset(effect, 0, sizeof(*effect));
    effect->in_use = 1;
    effect->row = row;
    effect->x = x;
    effect->y = y;
    effect->spared_from_grey = scene_stage_grey_new_art_is_spared();
    effect->color_level = SCENE_COLOR_LEVEL_NORMAL;
    effect->scale_x = 1.0f;
    effect->scale_y = 1.0f;
    fx_playhead_start(&effect->playhead);
}

void script_view_effect_spawned(const struct script_effect_row *row, const char *name, float x, float y)
{
    struct view_effect *effect;

    effect = find_free_effect();
    if (effect == NULL) {
        return;
    }
    start_effect_at(effect, row, x, y);
    snprintf(effect->name, sizeof(effect->name), "%s", name);
    newest_effect = effect;
    newest_class_effect = NULL;
    effect->fx_movie = row->kind == SCRIPT_EFFECT_MOVIE ? script_tables_find_fx_movie(tables, row->texture_name) : NULL;
    if (row->kind == SCRIPT_EFFECT_RAIN) {
        float center_x;
        float top_y;

        rain_screen_origin(&center_x, &top_y);
        rain_field_start(&rain, (int)row->width, (int)row->height, center_x, top_y);
    }
}

void script_view_phone_split_spawned(const struct script_effect_row *row, const char *name, const struct phone_split_spawn *spawn)
{
    int index;

    script_view_effect_spawned(row, name, 0.0f, 0.0f);
    for (index = 0; index < VIEW_EFFECT_MAX; index++) {
        if (effects[index].in_use && effects[index].row == row && strcmp(effects[index].name, name) == 0) {
            phone_split_index = index;
            phone_split_signal_age = PHONE_SPLIT_NOT_SIGNALLED;
            phone_split_belts_were_on = film_belts_will_stay_on(&film_belts);
            phone_split_opened_the_belts = 0;
            phone_split_capture_is_ready = 0;
            phone_split_spawn = *spawn;
        }
    }
}

//* native func_02052ad8 never looks for a name in use, so two effects can share one
void script_view_class_effect_spawned(const struct class_effect_spec *spec, const char *name, float x, float y)
{
    int slot;

    if (spec == NULL || name == NULL) {
        return;
    }
    for (slot = 0; slot < VIEW_CLASS_EFFECT_MAX && class_effects[slot].in_use; slot++) {
    }
    if (slot == VIEW_CLASS_EFFECT_MAX) {
        return;
    }
    memset(&class_effects[slot], 0, sizeof(class_effects[slot]));
    class_effects[slot].in_use = 1;
    snprintf(class_effects[slot].name, sizeof(class_effects[slot].name), "%s", name);
    class_effect_start(&class_effects[slot].state, spec, x, y);
    newest_effect = NULL;
    newest_class_effect = &class_effects[slot];
}

void script_view_effect_signalled(const char *name)
{
    int index;

    if (phone_split_index >= 0 && strcmp(effects[phone_split_index].name, name) == 0) {
        phone_split_signal_age = effects[phone_split_index].age_ticks;
    }
    for (index = 0; index < VIEW_CLASS_EFFECT_MAX; index++) {
        if (class_effect_is_named(&class_effects[index], name)) {
            class_effects[index].state.is_signalled = 1;
            if (class_effects[index].state.spec->kind == CLASS_EFFECT_DOOR_LIGHT) {
                class_effects[index].state.key = 0;
                class_effects[index].state.key_ticks = 0;
            }
        }
    }
}

static int phone_split_layout(struct phone_split_layout *layout)
{
    if (phone_split_index < 0) {
        layout->side_column_width = 0.0f;
        layout->panels_are_up = 0;
        return 0;
    }
    phone_split_layout_at(effects[phone_split_index].age_ticks, phone_split_signal_age, phone_split_belts_were_on, &phone_split_spawn, layout);
    return 1;
}

static void fx_page_name(const struct script_fx_movie *movie, int page, char *name)
{
    snprintf(name, ASSET_NAME_MAX, "fx_%s_%02d", movie->name, page);
}

static void keep_movie_pages_loaded(const struct script_fx_movie *movie)
{
    char name[ASSET_NAME_MAX];
    int page;

    if (movie == NULL) {
        return;
    }
    for (page = 0; page < movie->page_count; page++) {
        fx_page_name(movie, page, name);
        texture_cache_keep_or_start_reading_ahead(name);
    }
}

void script_view_effect_moved(const char *name, float x, float y, float aim_degrees)
{
    int index;

    for (index = 0; index < VIEW_EFFECT_MAX; index++) {
        if (effects[index].in_use && strcmp(effects[index].name, name) == 0) {
            effects[index].x = x;
            effects[index].y = y;
        }
    }
    for (index = 0; index < VIEW_CLASS_EFFECT_MAX; index++) {
        if (class_effects[index].in_use && strcmp(class_effects[index].name, name) == 0) {
            class_effects[index].state.x = x;
            class_effects[index].state.y = y;
            class_effects[index].state.aim_degrees = aim_degrees;
        }
    }
}

static void turn_one_effect(struct view_effect *effect, float degrees, int is_mirrored)
{
    effect->playhead.flip_h = is_mirrored;
    effect->is_mirrored = is_mirrored && script_effect_turns_over(effect->row->id);
    effect->degrees = is_mirrored && !effect->is_mirrored ? -degrees : degrees;
}

void script_view_effect_set_up(const char *name, const struct script_effect_setup *setup)
{
    if (newest_effect != NULL && newest_effect->in_use && strcmp(newest_effect->name, name) == 0) {
        turn_one_effect(newest_effect, setup->degrees, setup->is_mirrored);
        newest_effect->scale_x = setup->scale_x;
        newest_effect->scale_y = setup->scale_y;
        newest_effect->runs_in_a_halted_world = setup->runs_in_a_halted_world;
    }
    if (newest_class_effect != NULL && newest_class_effect->in_use && strcmp(newest_class_effect->name, name) == 0) {
        class_effect_set_level(&newest_class_effect->state, setup->level, setup->is_flipped);
        newest_class_effect->state.scale_x = setup->scale_x;
        newest_class_effect->state.scale_y = setup->scale_y;
    }
    newest_effect = NULL;
    newest_class_effect = NULL;
}

void script_view_effect_turned(const char *name, float degrees, int is_mirrored)
{
    int index;

    for (index = 0; index < VIEW_EFFECT_MAX; index++) {
        if (effects[index].in_use && strcmp(effects[index].name, name) == 0) {
            turn_one_effect(&effects[index], degrees, is_mirrored);
        }
    }
}

static int effect_is_named(const struct view_effect *effect, const char *name)
{
    return effect->in_use && (name[0] == '*' || (name[0] == '@' && strstr(effect->name, name + 1) != NULL) || strcmp(effect->name, name) == 0);
}

void script_view_effect_placed(const char *name, float x, float y)
{
    int index;

    for (index = 0; index < VIEW_EFFECT_MAX; index++) {
        if (effect_is_named(&effects[index], name)) {
            effects[index].x = x;
            effects[index].y = y;
        }
    }
    for (index = 0; index < VIEW_CLASS_EFFECT_MAX; index++) {
        if (class_effect_is_named(&class_effects[index], name)) {
            class_effects[index].state.x = x;
            class_effects[index].state.y = y;
        }
    }
}

void script_view_effect_seeked(const char *name, int ticks)
{
    int index;
    int tick;

    for (index = 0; index < VIEW_EFFECT_MAX; index++) {
        if (effect_is_named(&effects[index], name)) {
            fx_playhead_rewind(&effects[index].playhead);
            for (tick = 0; tick < ticks; tick++) {
                fx_playhead_advance(&effects[index].playhead, effects[index].fx_movie, tables->fx_jumps);
            }
            effects[index].age_ticks = ticks;
        }
    }
}

void script_view_effect_scaled(const char *name, float scale_x, float scale_y)
{
    int index;

    for (index = 0; index < VIEW_EFFECT_MAX; index++) {
        if (effect_is_named(&effects[index], name)) {
            effects[index].scale_x = scale_x;
            effects[index].scale_y = scale_y;
        }
    }
    for (index = 0; index < VIEW_CLASS_EFFECT_MAX; index++) {
        if (class_effect_is_named(&class_effects[index], name)) {
            class_effects[index].state.scale_x = scale_x;
            class_effects[index].state.scale_y = scale_y;
        }
    }
}

void script_view_effect_scale_ramp_started(const char *name, int ticks, float scale_x, float scale_y)
{
    int index;

    for (index = 0; index < VIEW_EFFECT_MAX; index++) {
        if (effect_is_named(&effects[index], name)) {
            effects[index].ramp_from_x = effects[index].scale_x;
            effects[index].ramp_from_y = effects[index].scale_y;
            effects[index].ramp_to_x = scale_x;
            effects[index].ramp_to_y = scale_y;
            effects[index].ramp_ticks = ticks;
            effects[index].ramp_tick = 0;
        }
    }
}

static void step_the_scale_ramp(struct view_effect *effect)
{
    float share;

    if (effect->ramp_ticks <= 0) {
        return;
    }
    share = (float)effect->ramp_tick / (float)effect->ramp_ticks;
    effect->scale_x = effect->ramp_from_x + (effect->ramp_to_x - effect->ramp_from_x) * share;
    effect->scale_y = effect->ramp_from_y + (effect->ramp_to_y - effect->ramp_from_y) * share;
    effect->ramp_tick = effect->ramp_tick + 1;
    if (effect->ramp_tick > effect->ramp_ticks) {
        effect->ramp_ticks = 0;
        effect->ramp_tick = 0;
    }
}

//* native func_02066928 draws a fade at its full level first
static void step_the_fade(struct view_effect *effect)
{
    if (effect->fade_has_begun) {
        effect->fade_ticks_left = effect->fade_ticks_left - 1;
    }
    effect->fade_has_begun = 1;
}

static void let_the_phone_split_open_the_belts(void)
{
    if (phone_split_index < 0 || phone_split_belts_were_on || phone_split_opened_the_belts) {
        return;
    }
    if (effects[phone_split_index].age_ticks >= PHONE_SPLIT_BELTS_OPEN_AGE) {
        phone_split_opened_the_belts = 1;
        film_belts_ask(&film_belts, 1, 1);
    }
}

static void delete_effect_at(int index)
{
    effects[index].in_use = 0;
    if (index == phone_split_index) {
        phone_split_index = -1;
        if (phone_split_opened_the_belts) {
            film_belts_ask(&film_belts, 0, 0);
        }
    }
}

//* native deletes a kind under 0x8000 through func_02066544, which only marks its movie, and any other kind at once in func_0202713c
static int effect_is_a_native_movie(const struct view_effect *effect)
{
    return effect->row->kind == SCRIPT_EFFECT_MOVIE || effect->row->kind == SCRIPT_EFFECT_RING;
}

void script_view_effect_deleted(const char *name)
{
    int index;

    for (index = 0; index < VIEW_EFFECT_MAX; index++) {
        if (!effect_is_named(&effects[index], name)) {
            continue;
        }
        if (effect_is_a_native_movie(&effects[index])) {
            fx_playhead_close_in(&effects[index].playhead, TICKS_FROM_DELETE_TO_CLOSE);
        } else {
            delete_effect_at(index);
        }
    }
    for (index = 0; index < VIEW_CLASS_EFFECT_MAX; index++) {
        if (class_effect_is_named(&class_effects[index], name)) {
            class_effects[index].in_use = 0;
        }
    }
}

//* native func_0200fe74 deletes every effect at once when a stage is cleared, and none plays its finish
void script_view_effects_cleared(void)
{
    int index;

    for (index = 0; index < VIEW_EFFECT_MAX; index++) {
        if (effects[index].in_use) {
            delete_effect_at(index);
        }
    }
    for (index = 0; index < VIEW_CLASS_EFFECT_MAX; index++) {
        class_effects[index].in_use = 0;
    }
}

void script_view_effect_status_set(const char *name, int status)
{
    int index;

    for (index = 0; index < VIEW_EFFECT_MAX; index++) {
        if (effect_is_named(&effects[index], name)) {
            fx_playhead_set_status(&effects[index].playhead, effects[index].fx_movie, tables->fx_jumps, status);
        }
    }
    for (index = 0; index < VIEW_CLASS_EFFECT_MAX; index++) {
        if (class_effect_is_named(&class_effects[index], name)) {
            class_effects[index].state.status = status;
        }
    }
}

void script_view_free_unit_changed(int index, int in_use, unsigned int class_id, float x, float y, float depth)
{
    if (index < 0 || index >= VIEW_FREE_UNIT_MAX) {
        return;
    }
    if (!in_use) {
        free_units[index].in_use = 0;
        return;
    }
    if (!free_units[index].in_use || free_units[index].class_id != class_id) {
        memset(&free_units[index], 0, sizeof(free_units[index]));
        telephone_light_start(&free_units[index].light, class_id);
        fx_playhead_start(&free_units[index].ball);
    }
    free_units[index].in_use = 1;
    free_units[index].class_id = class_id;
    telephone_light_place(&free_units[index].light, x, y, depth);
}

void script_view_free_units_cleared(void)
{
    memset(free_units, 0, sizeof(free_units));
}

//* native func_020273dc gives a movie its level, and the remaster leaves its effects alone
void script_view_effect_color_level_changed(const char *name, int level)
{
    int index;

    if (!texture_cache_sharp_art_is_on()) {
        return;
    }
    for (index = 0; index < VIEW_EFFECT_MAX; index++) {
        if (effect_is_named(&effects[index], name)) {
            effects[index].color_level = level;
        }
    }
}

void script_view_effect_fade_out_started(const char *name, int ticks)
{
    int index;

    for (index = 0; index < VIEW_EFFECT_MAX; index++) {
        if (effect_is_named(&effects[index], name)) {
            if (ticks <= 0) {
                delete_effect_at(index);
            } else {
                effects[index].fade_ticks = ticks;
                effects[index].fade_ticks_left = ticks;
                effects[index].fade_has_begun = 0;
            }
        }
    }
}

void script_view_effect_stepping_changed(const char *name, int is_stopped)
{
    int index;

    for (index = 0; index < VIEW_EFFECT_MAX; index++) {
        if (effect_is_named(&effects[index], name)) {
            effects[index].is_stopped = is_stopped;
        }
    }
    for (index = 0; index < VIEW_CLASS_EFFECT_MAX; index++) {
        if (class_effect_is_named(&class_effects[index], name)) {
            class_effects[index].is_stopped = is_stopped;
        }
    }
}

static struct telephone_view view_of_the_telephone_lights(void)
{
    const struct scene_stage *stage;
    struct telephone_view view;
    float right;
    float bottom;

    stage = scene_stage_view();
    scene_view_screen_to_world(stage, 0.0f, 0.0f, &view.left, &view.top);
    scene_view_screen_to_world(stage, (float)RENDERER_WIDTH, (float)RENDERER_HEIGHT, &right, &bottom);
    view.width = right - view.left;
    view.height = bottom - view.top;
    view.ghost_view_is_up = soul_is_on;
    view.ghost_is_missile = scene_stage_soul_ghost() == SCENE_GHOST_MISSILE;
    return view;
}

static void step_the_telephone_light(struct view_free_unit *unit)
{
    struct telephone_view view;
    enum telephone_call_stage stage;

    view = view_of_the_telephone_lights();
    stage = unit->light.stage;
    telephone_light_step(&unit->light, &view);
    if (unit->light.kind != TELEPHONE_LIGHT_CALL) {
        return;
    }
    if (fx_playhead_is_gone(&unit->ball, call_movie)) {
        unit->ball.is_over = 1;
    }
    fx_playhead_advance(&unit->ball, call_movie, tables->fx_jumps);
    //* native func_02049f40 sets the ball's close bit before the ball draws for the tick
    if (stage != TELEPHONE_CALL_FADES && unit->light.stage == TELEPHONE_CALL_FADES) {
        fx_playhead_close_in(&unit->ball, 1);
    }
}

static void dim_the_lamps_with(const struct class_effect *darkness)
{
    int index;

    if (darkness->spec->kind != CLASS_EFFECT_DARK_CHANDELIER) {
        return;
    }
    for (index = 0; index < VIEW_CLASS_EFFECT_MAX; index++) {
        if (class_effects[index].in_use) {
            class_effect_dim_with(&class_effects[index].state, darkness);
        }
    }
}

void script_view_set_world_is_halted(int is_halted)
{
    world_is_halted = is_halted;
}

//* native func_02066fdc, which steps only the effects that play a movie
static int effect_waits_for_the_world(const struct view_effect *effect)
{
    if (!world_is_halted || effect->row->kind != SCRIPT_EFFECT_MOVIE) {
        return 0;
    }
    return script_effect_hides_in_a_halted_world(effect->row->id) || !(effect->runs_in_a_halted_world || script_effect_ignores_the_halt(effect->row->id));
}

void script_view_advance(void)
{
    const struct soul_cloud_line line = { soul_line.x, soul_line.y, soul_line.trail_x, soul_line.trail_y, SOUL_CHAIN_POINTS };

    if (!film_scroll_is_paused) {
        film_scroll = fmodf(film_scroll + FILM_SCROLL_PER_TICK, FILM_TILE_SIZE);
    }
    soul_transition_advance();
    int index;

    (void)texture_cache_use_or_start_loading(SOUL_BLOB_TEXTURE);
    (void)texture_cache_use_or_start_loading(START_RING_TEXTURE);
    script_ui_view_advance();
    age_ticks = age_ticks + 1;
    if (movie_stops_at_the_next_tick) {
        playing_movie = NULL;
        movie_stops_at_the_next_tick = 0;
    }
    if (!soul_flame_is_new) {
        soul_cloud_step(&soul_flame, &line);
    }
    soul_flame_is_new = 0;
    for (index = 0; index < SCRIPT_GHOST_COUNT; index++) {
        soul_cloud_step_at(&waiting_flame_clouds[index], waiting_flames[index].x, waiting_flames[index].y);
    }
    if (phone_split_index >= 0) {
        (void)texture_cache_use_or_start_loading(PHONE_CAP_TEXTURE);
        (void)texture_cache_use_or_start_loading(PHONE_STRIP_TEXTURE);
    }
    if (rain_is_alive()) {
        float center_x;
        float top_y;

        rain_screen_origin(&center_x, &top_y);
        rain_field_advance(&rain, center_x, top_y);
    }
    for (index = 0; index < VIEW_EFFECT_MAX; index++) {
        if (effects[index].in_use && !effects[index].is_stopped && !effect_waits_for_the_world(&effects[index])) {
            if (fx_playhead_is_gone(&effects[index].playhead, effects[index].fx_movie)) {
                delete_effect_at(index);
                continue;
            }
            effects[index].age_ticks = effects[index].age_ticks + 1;
            step_the_scale_ramp(&effects[index]);
            fx_playhead_advance(&effects[index].playhead, effects[index].fx_movie, tables->fx_jumps);
            if (effects[index].playhead.is_over) {
                delete_effect_at(index);
                continue;
            }
            if (effects[index].row->ticks > 0 && effects[index].age_ticks > effects[index].row->ticks) {
                effects[index].in_use = 0;
            }
            if (effects[index].fade_ticks > 0) {
                step_the_fade(&effects[index]);
                if (effects[index].fade_ticks_left <= 0) {
                    delete_effect_at(index);
                }
            }
        }
    }
    for (index = 0; index < VIEW_CLASS_EFFECT_MAX; index++) {
        if (class_effects[index].in_use && !class_effects[index].is_stopped) {
            int radius_before;

            radius_before = class_effects[index].state.radius;
            class_effect_step(&class_effects[index].state, world_is_halted, script_effect_ignores_the_halt(class_effects[index].state.spec->id));
            if (class_effects[index].state.radius != radius_before) {
                dim_the_lamps_with(&class_effects[index].state);
            }
            if (class_effects[index].state.is_over) {
                class_effects[index].in_use = 0;
            }
        }
    }
    for (index = 0; index < VIEW_FREE_UNIT_MAX; index++) {
        if (free_units[index].in_use) {
            step_the_telephone_light(&free_units[index]);
        }
    }
    let_the_phone_split_open_the_belts();
    film_belts_advance(&film_belts);
}

static struct renderer_rect whole_texture(void)
{
    struct renderer_rect area;

    area.x = 0.0f;
    area.y = 0.0f;
    area.width = 1.0f;
    area.height = 1.0f;
    return area;
}

static void draw_named_texture(const char *name, float x, float y, float width, float height, struct renderer_color tint)
{
    const struct cached_texture *texture;
    struct renderer_rect area;

    texture = texture_cache_use_or_start_loading(name);
    if (texture == NULL || texture->state != CACHED_TEXTURE_READY) {
        return;
    }
    area.x = x;
    area.y = y;
    area.width = width;
    area.height = height;
    renderer_draw_sprite(texture->texture, area, whole_texture(), tint);
}

static void draw_flipbook(const struct script_flipbook *book, unsigned int age, float center_x, float center_y, float width, float height, struct renderer_color tint)
{
    const struct cached_texture *texture;
    struct renderer_rect area;
    struct renderer_rect uv;
    int frame;
    int cells;
    int page;
    int cell;

    if (book->ticks_per_frame <= 0 || book->frame_count <= 0 || book->columns <= 0 || book->rows <= 0) {
        return;
    }
    frame = (int)(age / (unsigned int)book->ticks_per_frame) % book->frame_count;
    cells = book->columns * book->rows;
    page = frame / cells;
    cell = frame % cells;
    if (page >= book->page_count) {
        return;
    }
    texture = texture_cache_use_or_start_loading(book->pages[page]);
    if (texture == NULL || texture->state != CACHED_TEXTURE_READY) {
        return;
    }
    area.x = center_x - width / 2.0f;
    area.y = center_y - height / 2.0f;
    area.width = width;
    area.height = height;
    uv.x = (float)(cell % book->columns) * book->cell_width;
    uv.y = (float)(cell / book->columns) * book->cell_height;
    uv.width = book->cell_width;
    uv.height = book->cell_height;
    renderer_draw_sprite(texture->texture, area, uv, tint);
}

static void fx_point_at(const float *screen_corners, float s, float t, struct renderer_vertex *vertex)
{
    float top_x;
    float top_y;
    float bottom_x;
    float bottom_y;

    top_x = screen_corners[0] + (screen_corners[2] - screen_corners[0]) * s;
    top_y = screen_corners[1] + (screen_corners[3] - screen_corners[1]) * s;
    bottom_x = screen_corners[6] + (screen_corners[4] - screen_corners[6]) * s;
    bottom_y = screen_corners[7] + (screen_corners[5] - screen_corners[7]) * s;
    vertex->x = top_x + (bottom_x - top_x) * t;
    vertex->y = top_y + (bottom_y - top_y) * t;
}

static void turn_grey_with_the_room(char *name, int spared_from_grey, int color_level)
{
    char plain_name[ASSET_NAME_MAX];
    int spared_now;

    spared_now = scene_stage_grey_new_art_is_spared();
    if (scene_stage_is_all_grey() && !soul_is_on && (spared_from_grey == 0 || spared_from_grey != spared_now)) {
        snprintf(plain_name, sizeof(plain_name), "%s", name);
        texture_cache_name_the_grey_art(plain_name, color_level, name);
    }
}

static int is_painted_by_its_brightness(const struct view_effect *effect)
{
    return soul_is_on && script_effect_takes_the_ghost_color(effect->row->id);
}

static const struct cached_texture *fx_page_texture(const struct script_fx_movie *movie, int page, const struct view_effect *effect, struct renderer_color *tint)
{
    char name[ASSET_NAME_MAX];
    const struct cached_texture *texture;

    fx_page_name(movie, page, name);
    if (is_painted_by_its_brightness(effect)) {
        strncat(name, TEXTURE_CACHE_GRAYSCALE_SUFFIX, ASSET_NAME_MAX - strlen(name) - 1u);
    } else if (!scene_stage_view()->camera_tone_is_on) {
        turn_grey_with_the_room(name, effect->spared_from_grey, effect->color_level);
    }
    *tint = scene_view_color_of_art(name, *tint);
    texture = texture_cache_use_or_start_loading(name);
    if (texture == NULL || texture->state != CACHED_TEXTURE_READY) {
        return NULL;
    }
    return texture;
}

static struct renderer_color living_color_of(const struct view_effect *effect)
{
    return scene_view_color_at_level(soul_is_on ? SCENE_COLOR_LEVEL_NORMAL : effect->color_level);
}

//* a movie as tall as the DS screen that reaches one of its sides fills the wider view, like either half of the static
static float on_screen_growth(const struct view_effect *effect)
{
    const float *reach;
    float left;
    float right;

    if (effect->fx_movie == NULL || !script_effect_is_on_the_screen(effect->row->id)) {
        return 1.0f;
    }
    reach = effect->fx_movie->reach;
    left = effect->x + (effect->is_mirrored ? -reach[2] : reach[0]) * effect->scale_x;
    right = effect->x + (effect->is_mirrored ? -reach[0] : reach[2]) * effect->scale_x;
    if (reach[1] > -DS_HALF_HEIGHT || reach[3] < DS_HALF_HEIGHT || right - left < DS_HALF_WIDTH || (left > -DS_HALF_WIDTH && right < DS_HALF_WIDTH)) {
        return 1.0f;
    }
    return (float)RENDERER_WIDTH / ((float)DS_VIEW_WIDTH * VITA_PIXELS_PER_DS_PIXEL);
}

static void effect_place_on_screen(const struct view_effect *effect, float *screen_x, float *screen_y)
{
    if (script_effect_is_on_the_screen(effect->row->id)) {
        float pixels;

        pixels = VITA_PIXELS_PER_DS_PIXEL * on_screen_growth(effect);
        *screen_x = (float)RENDERER_WIDTH * 0.5f + effect->x * pixels;
        *screen_y = (float)RENDERER_HEIGHT * 0.5f - effect->y * pixels;
        return;
    }
    scene_view_world_to_screen(scene_stage_view(), effect->x, effect->y, screen_x, screen_y);
}

static void add_fx_piece(const struct script_fx_piece *piece, const float *screen_corners, struct renderer_vertex *corners)
{
    fx_point_at(screen_corners, piece->s0, piece->t0, &corners[0]);
    fx_point_at(screen_corners, piece->s1, piece->t0, &corners[1]);
    fx_point_at(screen_corners, piece->s1, piece->t1, &corners[2]);
    fx_point_at(screen_corners, piece->s0, piece->t1, &corners[5]);
    corners[0].u = piece->u0;
    corners[0].v = piece->v0;
    corners[1].u = piece->u1;
    corners[1].v = piece->v0;
    corners[2].u = piece->u1;
    corners[2].v = piece->v1;
    corners[5].u = piece->u0;
    corners[5].v = piece->v1;
    corners[3] = corners[2];
    corners[4] = corners[0];
}

static void draw_fx_frame(const struct script_fx_movie *movie, const struct script_fx_frame *frame, const struct view_effect *effect)
{
    struct renderer_vertex corners[FX_PIECES_PER_DRAW * 6];
    const struct cached_texture *texture;
    const struct script_fx_piece *piece;
    struct renderer_color tint;
    struct renderer_color page_tint;
    float screen_corners[8];
    float screen_x;
    float screen_y;
    float sine;
    float cosine;
    float pixels;
    int batched;
    int index;

    effect_place_on_screen(effect, &screen_x, &screen_y);
    sine = sinf(effect->degrees * FX_DEGREES_TO_RADIANS);
    cosine = cosf(effect->degrees * FX_DEGREES_TO_RADIANS);
    pixels = VITA_PIXELS_PER_DS_PIXEL * on_screen_growth(effect);
    for (index = 0; index < 4; index++) {
        float x;
        float y;

        x = frame->corners[index * 2] * (effect->is_mirrored ? -effect->scale_x : effect->scale_x);
        y = frame->corners[index * 2 + 1] * effect->scale_y;
        screen_corners[index * 2] = screen_x + (x * cosine - y * sine) * pixels;
        screen_corners[index * 2 + 1] = screen_y + (x * sine + y * cosine) * pixels;
    }
    page_tint = white;
    tint = is_painted_by_its_brightness(effect) ? ghost_tint_turned(room_red, scene_stage_soul_ghost()) : living_color_of(effect);
    tint.alpha = frame->alpha;
    if (effect->fade_ticks > 0) {
        tint.alpha = frame->alpha * (float)effect->fade_ticks_left / (float)effect->fade_ticks;
    }
    batched = 0;
    texture = NULL;
    for (index = 0; index < frame->piece_count; index++) {
        piece = &tables->fx_pieces[frame->first_piece + index];
        if (batched > 0 && (piece->page != tables->fx_pieces[frame->first_piece + index - 1].page || batched == FX_PIECES_PER_DRAW)) {
            if (texture != NULL) {
                renderer_draw_triangles(texture->texture, corners, batched * 2, page_tint);
            }
            batched = 0;
        }
        if (batched == 0) {
            page_tint = tint;
            texture = fx_page_texture(movie, piece->page, effect, &page_tint);
        }
        add_fx_piece(piece, screen_corners, &corners[batched * 6]);
        batched = batched + 1;
    }
    if (batched > 0 && texture != NULL) {
        renderer_draw_triangles(texture->texture, corners, batched * 2, page_tint);
    }
}

static void draw_fx_movie_frame(const struct view_effect *effect, const struct script_fx_movie *movie, int frame)
{
    if (frame >= 0 && frame < movie->frame_count && tables->fx_frames[movie->first_frame + frame].piece_count > 0) {
        draw_fx_frame(movie, &tables->fx_frames[movie->first_frame + frame], effect);
    }
}

static void draw_fx_movie(struct view_effect *effect)
{
    if (effect->fx_movie == NULL || effect->fx_movie->frame_count == 0 || effect->fx_movie->ticks_per_frame <= 0.0f) {
        return;
    }
    draw_fx_movie_frame(effect, effect->fx_movie, effect->playhead.frame);
}

static unsigned int ticks_counted_before_this_draw(const struct view_effect *effect)
{
    return effect->age_ticks > 0 ? (unsigned int)effect->age_ticks - 1u : 0u;
}

static void draw_effect(const struct view_effect *effect)
{
    const struct script_flipbook *book;
    const struct script_pulse *keyed_pulse;
    struct renderer_color tint;
    float screen_x;
    float screen_y;
    float pulse;
    float size;

    effect_place_on_screen(effect, &screen_x, &screen_y);
    book = script_tables_find_flipbook(tables, effect->row->texture_name);
    if (book != NULL) {
        draw_flipbook(book, ticks_counted_before_this_draw(effect), screen_x, screen_y, effect->row->width * effect->scale_x, effect->row->height * effect->scale_y, living_color_of(effect));
        return;
    }
    keyed_pulse = script_tables_find_pulse(tables, effect->row->texture_name);
    if (keyed_pulse != NULL) {
        tint = living_color_of(effect);
        if (script_pulse_at(keyed_pulse, ticks_counted_before_this_draw(effect), &size, &tint.alpha)) {
            draw_named_texture(effect->row->texture_name, screen_x - size / 2.0f, screen_y - size / 2.0f, size, size, tint);
        }
        return;
    }
    pulse = (float)(ticks_counted_before_this_draw(effect) % RING_PULSE_TICKS) / (float)RING_PULSE_TICKS;
    size = RING_SMALLEST_SIZE + (1.0f - RING_SMALLEST_SIZE) * pulse;
    draw_named_texture(effect->row->texture_name, screen_x - effect->row->width * size / 2.0f, screen_y - effect->row->height * size / 2.0f, effect->row->width * size, effect->row->height * size, living_color_of(effect));
}

static void draw_rain(void)
{
    struct renderer_color color;
    float left;
    float top;
    int index;

    scene_view_screen_to_world(scene_stage_view(), 0.0f, 0.0f, &left, &top);
    color = white;
    for (index = 0; index < rain.count; index++) {
        struct renderer_rect area;

        area.x = (rain.streaks[index].x - RAIN_HALF_WIDTH - left) * VITA_PIXELS_PER_DS_PIXEL;
        area.y = (rain.streaks[index].y - rain.streaks[index].half_length - top) * VITA_PIXELS_PER_DS_PIXEL;
        area.width = VITA_PIXELS_PER_DS_PIXEL;
        area.height = rain.streaks[index].half_length * 2.0f * VITA_PIXELS_PER_DS_PIXEL;
        color.alpha = rain_field_alpha_of(index);
        renderer_draw_filled_rect(area, color);
    }
}

//* native draws script circles and lanterns as one class, so a circle opens any darkness behind it
static void light_the_circles(struct dark_cover *cover, const struct scene_stage *stage)
{
    struct scene_view_circle circles[SCENE_IRIS_MAX];
    int count;
    int index;

    count = scene_view_light_circles(stage, circles);
    for (index = 0; index < count; index++) {
        struct dark_shape *shape;

        shape = dark_cover_add(cover, DARK_SHAPE_CIRCLE, 0.0f);
        if (shape == NULL) {
            return;
        }
        shape->x = circles[index].center_x * (float)DARK_COVER_WIDTH / (float)RENDERER_WIDTH;
        shape->y = circles[index].center_y * (float)DARK_COVER_HEIGHT / (float)RENDERER_HEIGHT;
        shape->radius_x = circles[index].radius * (float)DARK_COVER_WIDTH / (float)RENDERER_WIDTH;
        shape->radius_y = circles[index].radius * (float)DARK_COVER_HEIGHT / (float)RENDERER_HEIGHT;
    }
}

static void draw_dark_cover_effects(void)
{
    const struct class_effect *active[VIEW_CLASS_EFFECT_MAX];
    struct class_effect_view view;
    const struct scene_stage *stage;
    struct renderer_rect whole;
    float ds_screen_top;
    int count;
    int index;

    count = 0;
    for (index = 0; index < VIEW_CLASS_EFFECT_MAX; index++) {
        if (class_effects[index].in_use && class_effect_is_dark_or_light(&class_effects[index].state)) {
            active[count] = &class_effects[index].state;
            count = count + 1;
        }
    }
    if (count == 0 || soul_is_on) {
        clear_dark_cover_texture();
        return;
    }
    stage = scene_stage_view();
    scene_view_world_to_screen(stage, 0.0f, 0.0f, &view.center_x, &view.center_y);
    scene_view_world_to_screen(stage, stage->camera_x + stage->shake_x - stage->object_origin_x, 0.0f, &view.ds_screen_left, &ds_screen_top);
    view.ds_screen_left = view.ds_screen_left * COVER_PIXELS_PER_SCREEN_PIXEL;
    view.center_x = view.center_x * COVER_PIXELS_PER_SCREEN_PIXEL;
    view.center_y = view.center_y * COVER_PIXELS_PER_SCREEN_PIXEL;
    view.camera_x = 0.0f;
    view.camera_y = 0.0f;
    view.pixels_per_unit = VITA_PIXELS_PER_DS_PIXEL * COVER_PIXELS_PER_SCREEN_PIXEL;
    class_effects_darken(&dark_cover_state, active, count, &view);
    light_the_circles(&dark_cover_state, stage);
    if (dark_cover_finish(&dark_cover_state) || dark_cover_texture == RENDERER_NO_TEXTURE) {
        if (dark_cover_texture != RENDERER_NO_TEXTURE) {
            renderer_texture_destroy(dark_cover_texture);
        }
        dark_cover_texture = renderer_texture_create(dark_cover_state.rgba, DARK_COVER_WIDTH, DARK_COVER_HEIGHT);
    }
    if (dark_cover_texture == RENDERER_NO_TEXTURE) {
        return;
    }
    whole.x = 0.0f;
    whole.y = 0.0f;
    whole.width = (float)RENDERER_WIDTH;
    whole.height = (float)RENDERER_HEIGHT;
    renderer_draw_sprite(dark_cover_texture, whole, whole_texture(), white);
}

static void make_the_water_texture(void)
{
    static const float surface[3] = { 6.0f, 22.0f, 22.0f };
    static const float floor_color[3] = { 2.0f, 8.0f, 8.0f };
    unsigned char rgba[WATER_FADE_ROWS * WATER_FADE_WIDTH * 4];
    int pixel;
    int channel;

    for (pixel = 0; pixel < WATER_FADE_ROWS * WATER_FADE_WIDTH; pixel++) {
        for (channel = 0; channel < 3; channel++) {
            float share;

            share = ((float)(pixel / WATER_FADE_WIDTH) + 0.5f) / (float)WATER_FADE_ROWS;
            rgba[pixel * 4 + channel] = (unsigned char)((surface[channel] + (floor_color[channel] - surface[channel]) * share) * 255.0f / 31.0f + 0.5f);
        }
        rgba[pixel * 4 + 3] = 255;
    }
    water_texture = renderer_texture_create(rgba, WATER_FADE_WIDTH, WATER_FADE_ROWS);
}

//* one strip with shared corners, so no see-through edge is blended twice
static void draw_water(const struct class_effect *effect)
{
    static struct class_effect_water_point points[WATER_POINTS_ACROSS_SCREEN];
    static struct renderer_vertex corners[(WATER_POINTS_ACROSS_SCREEN - 1) * 6];
    struct renderer_color tint = { 1.0f, 1.0f, 1.0f, 1.0f };
    const float top_v = 0.5f / (float)WATER_FADE_ROWS;
    const float bottom_v = 1.0f - top_v;
    float screen_x;
    float screen_y;
    int count;
    int index;

    if (water_texture == RENDERER_NO_TEXTURE) {
        make_the_water_texture();
    }
    if (water_texture == RENDERER_NO_TEXTURE) {
        return;
    }
    scene_view_world_to_screen(scene_stage_view(), effect->x, effect->y, &screen_x, &screen_y);
    count = class_effect_water_surface(effect, screen_x, screen_y, VITA_PIXELS_PER_DS_PIXEL, (float)RENDERER_WIDTH, points, WATER_POINTS_ACROSS_SCREEN);
    for (index = 0; index + 1 < count; index++) {
        const struct renderer_vertex left_top = { points[index].x, fminf(points[index].y, (float)RENDERER_HEIGHT), 0.5f, top_v };
        const struct renderer_vertex right_top = { points[index + 1].x, fminf(points[index + 1].y, (float)RENDERER_HEIGHT), 0.5f, top_v };
        const struct renderer_vertex left_bottom = { points[index].x, (float)RENDERER_HEIGHT, 0.5f, bottom_v };
        const struct renderer_vertex right_bottom = { points[index + 1].x, (float)RENDERER_HEIGHT, 0.5f, bottom_v };

        corners[index * 6] = left_top;
        corners[index * 6 + 1] = right_top;
        corners[index * 6 + 2] = left_bottom;
        corners[index * 6 + 3] = left_bottom;
        corners[index * 6 + 4] = right_top;
        corners[index * 6 + 5] = right_bottom;
    }
    tint.alpha = (float)effect->level / 31.0f;
    if (count > 1) {
        renderer_draw_triangles(water_texture, corners, (count - 1) * 2, tint);
    }
}

//* the fading rows of cartridge texture 9, the rows above them are solid
static void make_the_smoke_texture(void)
{
    unsigned char rgba[SMOKE_FADE_ROWS * SMOKE_FADE_WIDTH * 4];
    int pixel;

    memset(rgba, 255, sizeof(rgba));
    for (pixel = 0; pixel < SMOKE_FADE_ROWS * SMOKE_FADE_WIDTH; pixel++) {
        rgba[pixel * 4 + 3] = (unsigned char)(255.0f * (1.0f - ((float)(pixel / SMOKE_FADE_WIDTH) + 0.5f) / (float)SMOKE_FADE_ROWS));
    }
    smoke_texture = renderer_texture_create(rgba, SMOKE_FADE_WIDTH, SMOKE_FADE_ROWS);
}

//* native func_02048f9c hangs it from the top of the DS screen and slides the fade down as it grows
static void draw_smoke_curtain(const struct class_effect *effect)
{
    const struct renderer_color grey = { 24.0f / 31.0f, 24.0f / 31.0f, 24.0f / 31.0f, 1.0f };
    const float half_row = 0.5f / (float)SMOKE_FADE_ROWS;
    const float fade_height = SMOKE_FADE_DS_HEIGHT * VITA_PIXELS_PER_DS_PIXEL;
    struct renderer_rect art;
    struct renderer_rect part;
    struct renderer_rect area;
    float bottom;
    float right;

    if (smoke_texture == RENDERER_NO_TEXTURE) {
        make_the_smoke_texture();
    }
    if (smoke_texture == RENDERER_NO_TEXTURE) {
        return;
    }
    art = scene_view_art_on_screen(scene_stage_view());
    bottom = ((float)RENDERER_HEIGHT - (float)DS_VIEW_HEIGHT * VITA_PIXELS_PER_DS_PIXEL) / 2.0f + (float)effect->width / 4096.0f * 2.0f * VITA_PIXELS_PER_DS_PIXEL;
    right = fminf(art.x + art.width, effect->spec->variant == 2 ? (float)RENDERER_WIDTH / 2.0f : (float)RENDERER_WIDTH);
    area.x = fmaxf(art.x, 0.0f);
    area.y = fmaxf(art.y, 0.0f);
    area.width = right - area.x;
    area.height = bottom - area.y;
    if (area.width <= 0.0f || area.height <= 0.0f || effect->width <= 0) {
        return;
    }
    part.x = 0.5f;
    part.y = fmaxf(1.0f - area.height / fade_height, half_row);
    part.width = 0.0f;
    part.height = 1.0f - half_row - part.y;
    renderer_draw_sprite(smoke_texture, area, part, grey);
}

static void draw_class_effect(const struct class_effect *effect)
{
    struct renderer_color color;
    float screen_x;
    float screen_y;
    int index;

    if (effect->spec == NULL || effect->is_over) {
        return;
    }
    switch (effect->spec->kind) {
    case CLASS_EFFECT_GOGGLES:
        if (soul_is_on) {
            return;
        }
        color.red = (float)effect->alpha / 31.0f;
        color.green = 0.0f;
        color.blue = 0.0f;
        for (index = 0; index < 16; index++) {
            int trail_index;

            trail_index = index * 2 + 1;
            scene_view_world_to_screen(scene_stage_view(), effect->trail_x[trail_index], effect->trail_y[trail_index], &screen_x, &screen_y);
            color.alpha = (float)(index * 2 + 1) / 31.0f;
            draw_named_texture(SOUL_GLOW_TEXTURE, screen_x - 10.0f, screen_y - 10.0f, 20.0f, 20.0f, color);
        }
        break;
    case CLASS_EFFECT_SMOKE:
        if (soul_is_on) {
            return;
        }
        color.red = 0.78f;
        color.green = 0.78f;
        color.blue = 0.78f;
        for (index = 0; index < CLASS_EFFECT_SMOKE_PUFFS; index++) {
            const struct class_effect_puff *puff;
            float size;

            puff = &effect->puffs[index];
            if (!puff->is_alive || puff->alpha <= 0) {
                continue;
            }
            scene_view_world_to_screen(scene_stage_view(), (float)puff->x / 4096.0f, (float)puff->y / 4096.0f, &screen_x, &screen_y);
            size = ((float)puff->size / 4096.0f) * 64.0f * VITA_PIXELS_PER_DS_PIXEL;
            color.alpha = ((float)puff->alpha / 65536.0f) * 0.45f;
            draw_named_texture(SOUL_GLOW_TEXTURE, screen_x - size * 0.5f, screen_y - size * 0.5f, size, size, color);
        }
        break;
    case CLASS_EFFECT_SMOKE_CURTAIN:
        if (!soul_is_on) {
            draw_smoke_curtain(effect);
        }
        break;
    case CLASS_EFFECT_WATER:
        if (!soul_is_on) {
            draw_water(effect);
        }
        break;
    case CLASS_EFFECT_PLAIN_BURST: {
        float progress;
        float size;

        if (effect->spec->id == EMPHASIS_MARK_EFFECT) {
            screen_x = (float)RENDERER_WIDTH / 2.0f + effect->x * VITA_PIXELS_PER_DS_PIXEL;
            screen_y = (float)RENDERER_HEIGHT / 2.0f - effect->y * VITA_PIXELS_PER_DS_PIXEL;
        } else {
            scene_view_world_to_screen(scene_stage_view(), effect->x, effect->y, &screen_x, &screen_y);
        }
        progress = effect->spec->variant == 3 ? (float)(effect->ticks % 60) / 60.0f : (float)effect->ticks / 70.0f;
        size = (28.0f + 72.0f * progress) * VITA_PIXELS_PER_DS_PIXEL * effect->scale_x;
        color.red = effect->spec->variant == 4 ? 1.0f : 0.9f;
        color.green = effect->spec->variant == 4 ? 0.25f : 0.95f;
        color.blue = effect->spec->variant == 4 ? 0.2f : 1.0f;
        color.alpha = effect->spec->variant == 3 ? 0.55f : (1.0f - progress) * 0.85f;
        draw_named_texture(SOUL_GLOW_TEXTURE, screen_x - size * 0.5f, screen_y - size * 0.5f, size, size, color);
        break;
    }
    default:
        break;
    }
}

static void draw_the_call_ball(const struct view_free_unit *unit, const struct telephone_view *view)
{
    static const struct script_effect_row ball_row = { 0 };
    struct view_effect ball;
    float x;
    float y;

    if (call_movie == NULL || !unit->light.has_stepped || unit->ball.is_over) {
        return;
    }
    keep_movie_pages_loaded(call_movie);
    telephone_light_ball(&unit->light, view, &x, &y);
    start_effect_at(&ball, &ball_row, x, y);
    draw_fx_movie_frame(&ball, call_movie, unit->ball.frame);
}

static void draw_free_units(void)
{
    struct telephone_view view;
    int index;

    view = view_of_the_telephone_lights();
    for (index = 0; index < VIEW_FREE_UNIT_MAX; index++) {
        struct telephone_bar bars[TELEPHONE_LIGHT_BAR_MAX];
        int bar_count;
        int bar;

        if (!free_units[index].in_use) {
            continue;
        }
        bar_count = telephone_light_bars(&free_units[index].light, &view, bars);
        for (bar = 0; bar < bar_count; bar++) {
            struct renderer_rect area;
            struct renderer_color color;

            scene_view_world_to_screen(scene_stage_view(), bars[bar].x, bars[bar].y, &area.x, &area.y);
            area.width = bars[bar].width * VITA_PIXELS_PER_DS_PIXEL;
            area.height = bars[bar].height * VITA_PIXELS_PER_DS_PIXEL;
            color.red = bars[bar].red;
            color.green = bars[bar].green;
            color.blue = bars[bar].blue;
            color.alpha = bars[bar].alpha;
            renderer_draw_filled_rect(area, color);
        }
        if (free_units[index].light.kind == TELEPHONE_LIGHT_CALL) {
            draw_the_call_ball(&free_units[index], &view);
        }
    }
}

static void draw_the_water(void)
{
    int index;

    for (index = 0; index < VIEW_CLASS_EFFECT_MAX; index++) {
        if (class_effects[index].in_use && class_effects[index].state.spec != NULL && class_effects[index].state.spec->kind == CLASS_EFFECT_WATER) {
            draw_class_effect(&class_effects[index].state);
        }
    }
}

static void draw_class_effects(int are_goggles)
{
    int index;

    for (index = 0; index < VIEW_CLASS_EFFECT_MAX; index++) {
        const struct class_effect *effect;

        effect = &class_effects[index].state;
        if (class_effects[index].in_use && effect->spec != NULL && !class_effect_is_dark_or_light(effect) && effect->spec->kind != CLASS_EFFECT_WATER && (effect->spec->kind == CLASS_EFFECT_GOGGLES) == are_goggles) {
            draw_class_effect(effect);
        }
    }
}

static int a_beam_dark_is_behind(int depth)
{
    return scene_view_has_a_beam_dark(scene_stage_view()) && native_depth_is_in_front(depth, scene_effects_beam_dark_depth(&scene_stage_view()->effects));
}

enum effect_place {
    EFFECTS_BEHIND_THE_DARK,
    EFFECTS_OVER_THE_DARK,
    EFFECTS_OVER_THE_BEAM_DARK
};

static enum effect_place place_of_the_effect(const struct view_effect *effect)
{
    int depth;

    depth = script_effect_depth(effect->row->id);
    if (a_beam_dark_is_behind(depth)) {
        return EFFECTS_OVER_THE_BEAM_DARK;
    }
    return native_depth_is_in_front(NATIVE_DEPTH_DARKNESS, depth) ? EFFECTS_BEHIND_THE_DARK : EFFECTS_OVER_THE_DARK;
}

static int depth_of_slot(int index)
{
    return effects[index].in_use ? script_effect_depth(effects[index].row->id) : 0;
}

//* the back one comes first, and effects of one depth keep the order of their slots
static void sort_effects_by_depth(int *order)
{
    int count;
    int at;

    for (count = 0; count < VIEW_EFFECT_MAX; count++) {
        for (at = count; at > 0 && native_depth_is_in_front(depth_of_slot(order[at - 1]), depth_of_slot(count)); at--) {
            order[at] = order[at - 1];
        }
        order[at] = count;
    }
}

static void draw_script_effects(int are_on_the_screen, enum effect_place place)
{
    int order[VIEW_EFFECT_MAX];
    int step;

    sort_effects_by_depth(order);
    for (step = 0; step < VIEW_EFFECT_MAX; step++) {
        int index;

        index = order[step];
        if (effects[index].in_use && place_of_the_effect(&effects[index]) != place) {
            continue;
        }
        if (!effects[index].in_use || !script_effect_shows_in(effects[index].row->id, soul_is_on) || script_effect_is_on_the_screen(effects[index].row->id) != are_on_the_screen) {
            continue;
        }
        if (world_is_halted && script_effect_hides_in_a_halted_world(effects[index].row->id)) {
            continue;
        }
        if (effects[index].row->kind == SCRIPT_EFFECT_MOVIE) {
            draw_fx_movie(&effects[index]);
        //* a ring on the screen marks where the DS wants a tap, and the remaster draws none
        } else if (effects[index].row->kind == SCRIPT_EFFECT_RING && !are_on_the_screen) {
            draw_effect(&effects[index]);
        }
    }
}

static void draw_effects(void)
{
    if (!soul_is_on && rain_is_alive()) {
        draw_rain();
    }
    draw_the_water();
    draw_class_effects(0);
    draw_script_effects(0, EFFECTS_BEHIND_THE_DARK);
    //* the darkness covers the water at native key 0xa00 and most effects at 0x800
    draw_dark_cover_effects();
    draw_free_units();
    scene_view_draw_light_circles(scene_stage_view());
    draw_script_effects(0, EFFECTS_OVER_THE_DARK);
    draw_class_effects(1);
    scene_view_draw_black_beside_art(scene_stage_view());
}

static void draw_glyph(const struct cached_texture *font, const struct script_talk_glyph *glyph, float x, float y, struct renderer_color tint)
{
    struct renderer_rect screen_area;
    struct renderer_rect texture_area;

    if (glyph->width == 0) {
        return;
    }
    screen_area.x = x + (float)glyph->left;
    screen_area.y = y + (float)glyph->top;
    screen_area.width = (float)glyph->width;
    screen_area.height = (float)glyph->height;
    texture_area.x = (float)glyph->atlas_x / (float)font->width;
    texture_area.y = (float)glyph->atlas_y / (float)font->height;
    texture_area.width = (float)glyph->width / (float)font->width;
    texture_area.height = (float)glyph->height / (float)font->height;
    renderer_draw_sprite(font->texture, screen_area, texture_area, tint);
}

static int draw_talk_line(const struct cached_texture *font, const struct script_talk_book *book, const struct script_talk_line *line, float shift_x, float slide_y, float text_alpha, int glyphs_left)
{
    float x;
    int index;

    x = (float)line->x + shift_x;
    for (index = 0; index < line->glyph_count && glyphs_left > 0; index++) {
        unsigned short code;
        const struct script_talk_glyph *glyph;
        struct renderer_color tint;

        code = book->text[line->first_text + index];
        glyph = &book->glyphs[code & SCRIPT_TALK_GLYPH_ID_MASK];
        tint = (texture_cache_sharp_art_is_on() ? ds_text_colors : text_colors)[(code >> SCRIPT_TALK_COLOR_SHIFT) & (SCRIPT_TALK_COLOR_COUNT - 1)];
        tint.alpha = text_alpha;
        draw_glyph(font, glyph, x, (float)line->y + slide_y, tint);
        x = x + (float)glyph->advance;
        glyphs_left = glyphs_left - 1;
    }
    return glyphs_left;
}

static void draw_talk_text(const struct script_talk_view *view, float shift_x, float slide_y)
{
    const struct cached_texture *font;
    const struct script_talk_page *page;
    int glyphs_left;
    int index;

    font = texture_cache_use_or_start_loading(view->book->font_texture);
    if (font == NULL || font->state != CACHED_TEXTURE_READY) {
        return;
    }
    page = view->page;
    glyphs_left = view->glyphs_shown;
    for (index = 0; index < page->line_count && glyphs_left > 0; index++) {
        glyphs_left = draw_talk_line(font, view->book, &view->book->lines[page->first_line + index], shift_x, slide_y, view->text_alpha, glyphs_left);
    }
}

static void draw_face(const struct script_talk_page *page)
{
    const struct cached_texture *texture;
    struct renderer_rect area;
    struct renderer_rect uv;
    struct renderer_color tint;
    char name[ASSET_NAME_MAX];

    snprintf(name, sizeof(name), "%s", page->face_texture);
    turn_grey_with_the_room(name, scene_stage_grey_new_art_is_spared(), SCENE_COLOR_LEVEL_NORMAL);
    texture = texture_cache_use_or_start_loading(name);
    if (texture == NULL || texture->state != CACHED_TEXTURE_READY) {
        return;
    }
    area.x = page->face_is_flipped ? FACE_X + (1.0f - talk.slide) * FACE_WIDTH : -(1.0f - talk.slide) * FACE_WIDTH;
    area.y = FACE_Y;
    area.width = FACE_WIDTH;
    area.height = FACE_HEIGHT;
    uv = whole_texture();
    if (!page->face_is_flipped) {
        uv.x = 1.0f;
        uv.width = -1.0f;
    }
    tint = scene_view_color_of_art(name, white);
    tint.alpha = talk.face_alpha * (1.0f - scene_stage_view()->effects.flash_level.value);
    renderer_draw_sprite(texture->texture, area, uv, tint);
}

static void draw_head(const struct script_talk_page *page, float slide_y)
{
    char name[ASSET_NAME_MAX];

    snprintf(name, sizeof(name), "%s", page->face_texture);
    turn_grey_with_the_room(name, scene_stage_grey_new_art_is_spared(), SCENE_COLOR_LEVEL_NORMAL);
    draw_named_texture(name, HEAD_X, HEAD_Y + slide_y, HEAD_SIZE, HEAD_SIZE, scene_view_color_of_art(name, white));
}

static float cursor_sway(void)
{
    unsigned int phase;

    phase = age_ticks % CURSOR_SWAY_TICKS;
    if (phase > CURSOR_SWAY_TICKS / 2u) {
        phase = CURSOR_SWAY_TICKS - phase;
    }
    return (float)phase / (float)(CURSOR_SWAY_TICKS / 2u) * CURSOR_SWAY_PIXELS;
}

static void draw_talk(void)
{
    const struct script_talk_page *page;
    float slide_y;
    float box_y;
    float box_right;

    page = talk.page;
    if (page->is_top_box) {
        float box_x;

        box_x = (page->is_top_box == BOX_TOP_WITH_HEAD ? BOX_TOP_WITH_HEAD_X : BOX_TOP_ALONE_X) + talk_window_shake_x;
        box_right = box_x + BOX_TOP_WIDTH;
        slide_y = -(1.0f - talk.slide) * (BOX_TOP_HEIGHT + BOX_TOP_Y);
        box_y = BOX_TOP_Y + slide_y + talk_window_shake_y;
        if (page->is_top_box == BOX_TOP_WITH_HEAD && page->has_face) {
            draw_head(page, slide_y);
        }
        if (!talk.box_is_hidden) {
            draw_named_texture(BOX_TOP_TEXTURE, box_x, box_y, BOX_TOP_WIDTH, BOX_TOP_HEIGHT, white);
        }
    } else {
        box_right = BOX_BOTTOM_WIDTH + talk_window_shake_x;
        slide_y = (1.0f - talk.slide) * (BOX_HEIGHT + BOX_TOP_Y);
        box_y = BOX_BOTTOM_Y + slide_y + talk_window_shake_y;
        if (page->has_face) {
            draw_face(page);
        }
        if (!talk.box_is_hidden) {
            draw_named_texture(BOX_BOTTOM_TEXTURE, BOX_BOTTOM_X + talk_window_shake_x, box_y, BOX_BOTTOM_WIDTH, BOX_HEIGHT, white);
        }
    }
    if (talk.box_is_hidden) {
        return;
    }
    draw_talk_text(&talk, talk_window_shake_x, slide_y + talk_window_shake_y);
    if (talk.cursor_is_on) {
        draw_named_texture(CURSOR_TEXTURE, box_right - CURSOR_MARGIN_RIGHT + cursor_sway(), box_y + (page->is_top_box ? BOX_TOP_HEIGHT : BOX_HEIGHT) - CURSOR_HEIGHT - CURSOR_MARGIN_BOTTOM, CURSOR_WIDTH, CURSOR_HEIGHT, white);
    }
}

static void draw_centered(const char *texture_name, float center_x, float center_y, float size, struct renderer_color tint)
{
    draw_named_texture(texture_name, center_x - size / 2.0f, center_y - size / 2.0f, size, size, tint);
}

//* native func_0205cdac holds every glow at 0xb33 of 0x1000 and swings its alpha from 24 to 31 of 31 and back
static float core_glow_alpha(void)
{
    unsigned int step;

    step = age_ticks % (CORE_GLOW_PULSE_HALF_TICKS * 2u);
    if (step > CORE_GLOW_PULSE_HALF_TICKS) {
        step = CORE_GLOW_PULSE_HALF_TICKS * 2u - step;
    }
    return (float)((CORE_GLOW_FAINTEST + step) / 3u) / (float)NATIVE_ALPHA_FULL;
}

//* native func_0205d0d4 colors a glow 0x7e60, 0x17bf on a corpse or 0x19f on a dead talk body
static void draw_core_glow(float screen_x, float screen_y, enum script_core_color color, float opacity)
{
    static const struct renderer_color glow_of_color[] = { { 0.0f, 0.61f, 1.0f, 1.0f }, { 1.0f, 0.94f, 0.16f, 1.0f }, { 1.0f, 0.39f, 0.0f, 1.0f } };
    struct renderer_color tint;

    tint = glow_of_color[color];
    tint.alpha = core_glow_alpha() * opacity;
    draw_centered(SOUL_GLOW_TEXTURE, screen_x, screen_y, CORE_GLOW_SIZE, tint);
}

static void draw_flat_dot(float center_x, float center_y, float radius, struct renderer_color color);

static int a_waiting_flame_is_at(float screen_x, float screen_y)
{
    int ghost;

    for (ghost = 0; ghost < SCRIPT_GHOST_COUNT; ghost++) {
        float flame_x;
        float flame_y;

        if (!waiting_flames[ghost].is_shown) {
            continue;
        }
        scene_view_world_to_screen(scene_stage_view(), waiting_flames[ghost].x, waiting_flames[ghost].y, &flame_x, &flame_y);
        if (fabsf(flame_x - screen_x) < CORE_ORB_SOLID_RADIUS && fabsf(flame_y - screen_y) < CORE_ORB_SOLID_RADIUS) {
            return 1;
        }
    }
    return 0;
}

//* native colors an orb 0x76d6, 0x77ff on a corpse or 0x77df on a dead talk body
static struct renderer_color orb_tint(enum script_core_color color, float opacity)
{
    static const struct renderer_color orb_of_color[] = { { 0.71f, 0.71f, 0.94f, 1.0f }, { 1.0f, 1.0f, 0.94f, 1.0f }, { 1.0f, 0.97f, 0.94f, 1.0f } };
    struct renderer_color tint;

    tint = orb_of_color[color];
    tint.alpha = tint.alpha * opacity;
    return tint;
}

static void draw_core_orb(float screen_x, float screen_y, enum script_core_color color, float opacity)
{
    draw_centered(SOUL_ORB_TEXTURE, screen_x, screen_y, CORE_ORB_SIZE, orb_tint(color, opacity));
}

//* the DS never blends two polygons of one id, and func_02056978 gives the glow and the orb id 1, so only the orb's solid middle shows over a glow
static void draw_resting_core_orb(float screen_x, float screen_y, enum script_core_color color, float opacity)
{
    if (!texture_cache_sharp_art_is_on() || a_waiting_flame_is_at(screen_x, screen_y)) {
        draw_core_orb(screen_x, screen_y, color, opacity);
        return;
    }
    draw_flat_dot(screen_x, screen_y, CORE_ORB_SOLID_RADIUS, orb_tint(color, opacity));
}

//* native func_0205cdac puts every core's glow behind the flames at 0x940 and its orb in front of the line at 0x8d0
static void draw_core_marks(void (*draw_part)(float screen_x, float screen_y, enum script_core_color color, float opacity))
{
    int index;

    for (index = 0; index < VIEW_CORE_MARK_MAX; index++) {
        float screen_x;
        float screen_y;

        if (!core_marks[index].is_set || age_ticks - core_marks[index].marked_at_tick > 1u || core_marks[index].opacity <= 0.0f) {
            continue;
        }
        scene_view_world_to_screen(scene_stage_view(), core_marks[index].x, core_marks[index].y, &screen_x, &screen_y);
        draw_part(screen_x, screen_y, core_marks[index].color, core_marks[index].opacity);
        if (core_marks[index].color != SCRIPT_CORE_PLAIN) {
            keep_movie_pages_loaded(sparks_movie);
        }
    }
}

static void draw_hint_pulse(void)
{
    struct renderer_color tint;
    float screen_x;
    float screen_y;

    if (!hint_pulse_is_on) {
        return;
    }
    tint = white;
    tint.alpha = HINT_PULSE_FAINTEST + (1.0f - HINT_PULSE_FAINTEST) * hint_pulse_level;
    scene_view_world_to_screen(scene_stage_view(), hint_pulse_x, hint_pulse_y, &screen_x, &screen_y);
    draw_centered(SOUL_GLOW_TEXTURE, screen_x, screen_y, HINT_PULSE_SIZE * (1.0f + HINT_PULSE_GROWTH * hint_pulse_level), tint);
}

//* native func_0205f074 colors a flame 0x76c0, or 0x3500 when it is dim
static struct renderer_color flame_tint(int is_dim)
{
    static const struct renderer_color dim = { 0.36f, 0.36f, 0.45f, 1.0f };

    return is_dim ? dim : white;
}

static void draw_tinted_blob(float center_x, float center_y, float radius, struct renderer_color tint)
{
    float size;

    size = 2.0f * radius / SOUL_BLOB_DISC_FRACTION;
    draw_named_texture(SOUL_BLOB_TEXTURE, center_x - size / 2.0f, center_y - size / 2.0f, size, size, tint);
}

static float seeded_fraction(unsigned int seed, unsigned int salt)
{
    unsigned int value;

    value = (seed * 31u + salt) * 2654435761u;
    value = value ^ (value >> 13);
    return (float)((value >> 8) & 1023u) / 1023.0f;
}

static void draw_flame(const struct soul_cloud *cloud, struct renderer_color tint)
{
    struct soul_cloud_particle particles[SOUL_CLOUD_PARTICLES];
    int count;
    int index;

    count = soul_cloud_particles(cloud, particles);
    for (index = 0; index < count; index++) {
        float screen_x;
        float screen_y;

        scene_view_world_to_screen(scene_stage_view(), particles[index].x, particles[index].y, &screen_x, &screen_y);
        draw_tinted_blob(screen_x, screen_y, particles[index].size * VITA_PIXELS_PER_DS_PIXEL / 2.0f, tint);
    }
}

//* native func_02061718 colors the flame 0x3f0 on the tick the line connects, and the next tick turns it back
static void draw_the_flame_in_lime(const struct soul_cloud *cloud)
{
    static const struct renderer_color native_lime = { 0.516f, 1.0f, 0.0f, 1.0f };
    static const struct renderer_color pc_lime = { 0.47f, 0.886f, 0.0f, 1.0f };
    static const struct renderer_rect whole = { 0.0f, 0.0f, 1.0f, 1.0f };
    struct soul_cloud_particle particles[SOUL_CLOUD_PARTICLES];
    const struct cached_texture *texture;
    int count;
    int index;

    texture = texture_cache_use_or_start_loading(SOUL_BLOB_TEXTURE);
    if (texture == NULL || texture->state != CACHED_TEXTURE_READY) {
        return;
    }
    count = soul_cloud_particles(cloud, particles);
    for (index = 0; index < count; index++) {
        struct renderer_rect area;
        float screen_x;
        float screen_y;

        scene_view_world_to_screen(scene_stage_view(), particles[index].x, particles[index].y, &screen_x, &screen_y);
        area.width = particles[index].size * VITA_PIXELS_PER_DS_PIXEL / SOUL_BLOB_DISC_FRACTION;
        area.height = area.width;
        area.x = screen_x - area.width / 2.0f;
        area.y = screen_y - area.height / 2.0f;
        renderer_draw_flat_sprite(texture->texture, area, whole, texture_cache_sharp_art_is_on() ? native_lime : pc_lime);
    }
}

static void draw_lightning(float from_x, float from_y, float to_x, float to_y);
static void draw_soul_beam(float from_x, float from_y, float to_x, float to_y);

//* native ends the solid part of the texture on the last joint, and PC lets the soft end run from the joint before it to the end of the cap
static float texture_s_of_the_last_joint(float last_link)
{
    if (texture_cache_sharp_art_is_on()) {
        return CHAIN_LAST_JOINT_S;
    }
    return CHAIN_JOINT_BEFORE_IT_S + (CHAIN_TEXTURE_S_SPAN - CHAIN_JOINT_BEFORE_IT_S) * last_link / (last_link + SOUL_BEAM_CAP_LENGTH);
}

//* native func_020608d8 turns each joint's edge across its own link, the first one across two links, and func_02060ae0 rounds both ends with a cap
static void draw_chain_strip(const struct cached_texture *texture, const float *screen_x, const float *screen_y, float half_width, struct renderer_color tint)
{
    static const float texture_s_of_joint[SOUL_CHAIN_POINTS] = { 8.0f, 15.0f, 22.0f, 29.0f, 35.0f, 42.0f, CHAIN_JOINT_BEFORE_IT_S, CHAIN_LAST_JOINT_S };
    struct renderer_vertex edges[SOUL_BEAM_EDGES][2];
    struct renderer_vertex corners[(SOUL_BEAM_EDGES - 1) * 6];
    float along_x;
    float along_y;
    float length;
    int index;

    along_x = 1.0f;
    along_y = 0.0f;
    length = 0.0f;
    for (index = 0; index < SOUL_CHAIN_POINTS; index++) {
        float link_x;
        float link_y;
        float texture_u;
        int next;

        if (index < SOUL_CHAIN_TIP) {
            next = index == 0 ? 2 : index + 1;
            link_x = screen_x[next] - screen_x[index];
            link_y = screen_y[next] - screen_y[index];
            length = sqrtf(link_x * link_x + link_y * link_y);
            if (length >= CHAIN_SEGMENT_SHORTEST) {
                along_x = link_x / length;
                along_y = link_y / length;
            }
        }
        texture_u = (index == SOUL_CHAIN_TIP ? texture_s_of_the_last_joint(length) : texture_s_of_joint[index]) / CHAIN_TEXTURE_S_SPAN;
        edges[index + 1][0] = (struct renderer_vertex){ screen_x[index] + along_y * half_width, screen_y[index] - along_x * half_width, texture_u, 0.0f };
        edges[index + 1][1] = (struct renderer_vertex){ screen_x[index] - along_y * half_width, screen_y[index] + along_x * half_width, texture_u, 1.0f };
        if (index == 0 || index == SOUL_CHAIN_TIP) {
            struct renderer_vertex *cap;
            float outward;
            int side;

            cap = edges[index == 0 ? 0 : SOUL_BEAM_EDGES - 1];
            outward = index == 0 ? -SOUL_BEAM_CAP_LENGTH : SOUL_BEAM_CAP_LENGTH;
            for (side = 0; side < 2; side++) {
                cap[side] = edges[index + 1][side];
                cap[side].x = cap[side].x + along_x * outward;
                cap[side].y = cap[side].y + along_y * outward;
                cap[side].u = index == 0 ? 0.0f : 1.0f;
            }
        }
    }
    for (index = 0; index < SOUL_BEAM_EDGES - 1; index++) {
        struct renderer_vertex *quad;

        quad = &corners[index * 6];
        quad[0] = edges[index][0];
        quad[1] = edges[index + 1][0];
        quad[2] = edges[index][1];
        quad[3] = edges[index + 1][0];
        quad[4] = edges[index + 1][1];
        quad[5] = edges[index][1];
    }
    renderer_draw_triangles(texture->texture, corners, (SOUL_BEAM_EDGES - 1) * 2, tint);
}

static void draw_chain_beam(void)
{
    const struct cached_texture *texture;
    float screen_x[SOUL_CHAIN_POINTS];
    float screen_y[SOUL_CHAIN_POINTS];
    int index;

    texture = texture_cache_use_or_start_loading(SOUL_BEAM_TEXTURE);
    if (texture == NULL || texture->state != CACHED_TEXTURE_READY) {
        return;
    }
    for (index = 0; index < SOUL_CHAIN_POINTS; index++) {
        scene_view_world_to_screen(scene_stage_view(), soul_line.x[index], soul_line.y[index], &screen_x[index], &screen_y[index]);
    }
    draw_chain_strip(texture, screen_x, screen_y, SOUL_BEAM_HALF_WIDTH, white);
}

static void draw_soul_motion(float screen_x, float screen_y)
{
    float other_x;
    float other_y;

    if (cursor_motion == SCRIPT_SOUL_RESTING) {
        return;
    }
    scene_view_world_to_screen(scene_stage_view(), cursor_from_x, cursor_from_y, &other_x, &other_y);
    if (cursor_motion == SCRIPT_SOUL_LIGHTNING) {
        draw_lightning(screen_x, screen_y, other_x, other_y);
        return;
    }
    if (cursor_motion == SCRIPT_SOUL_BEAM && chain_is_out) {
        draw_chain_beam();
        return;
    }
    draw_soul_beam(screen_x, screen_y, other_x, other_y);
}

static void draw_label_text(const char *texture_name, float width, float height, float x, float y, struct renderer_color tint)
{
    draw_named_texture(texture_name, x, y, width, height, tint);
}

static void draw_tooltip_line(float x, float y, float width, float height, struct renderer_color tint)
{
    struct renderer_rect line;

    line.x = x;
    line.y = y;
    line.width = width;
    line.height = height;
    renderer_draw_filled_rect(line, tint);
}

static float ramp(float value, float from, float to)
{
    if (value <= from) {
        return 0.0f;
    }
    return value >= to ? 1.0f : (value - from) / (to - from);
}

static float along(float amount, float from, float to)
{
    return from + (to - from) * amount;
}

static void draw_mark_cell(const struct cached_texture *art, float x, float y, float size, float cell_x, float cell_y, float cell_size, float alpha)
{
    struct renderer_rect area;
    struct renderer_rect part;
    struct renderer_color tint;

    area.x = x - size / 2.0f;
    area.y = y - size / 2.0f;
    area.width = size;
    area.height = size;
    part.x = cell_x / MARK_ART_WIDTH;
    part.y = cell_y / MARK_ART_HEIGHT;
    part.width = cell_size / MARK_ART_WIDTH;
    part.height = cell_size / MARK_ART_HEIGHT;
    tint = white;
    tint.alpha = alpha;
    renderer_draw_sprite(art->texture, area, part, tint);
}

static void draw_mark_core(float x, float y, float age)
{
    const struct cached_texture *art;
    float clip;

    art = texture_cache_use_or_start_loading(MARK_ART_TEXTURE);
    clip = age - MARK_CORE_STARTS_AT;
    if (art == NULL || art->state != CACHED_TEXTURE_READY || clip < 0.0f || clip > MARK_CORE_ENDS_AT) {
        return;
    }
    draw_mark_cell(art, x, y, along(ramp(clip, 0.0f, MARK_GROW_TICKS), 0.0f, MARK_RING_SIZE) + along(ramp(clip, MARK_GROW_TICKS, MARK_CORE_ENDS_AT), 0.0f, MARK_RING_GROWTH), MARK_RING_CELL_X, MARK_RING_CELL_Y, MARK_RING_CELL_SIZE, ramp(clip, 0.0f, 1.0f) - ramp(clip, MARK_GROW_TICKS, MARK_CORE_ENDS_AT));
    draw_mark_cell(art, x, y, along(ramp(clip, 0.0f, MARK_GROW_TICKS), 0.0f, MARK_ORB_SIZE) - along(ramp(clip, MARK_ORB_FADES_AT, MARK_ORB_GONE_AT), 0.0f, MARK_ORB_SIZE / 2.0f), MARK_ORB_CELL_X, MARK_ORB_CELL_Y, MARK_ORB_CELL_SIZE, ramp(clip, 0.0f, MARK_GROW_TICKS) - ramp(clip, MARK_ORB_FADES_AT, MARK_ORB_GONE_AT));
}

static void draw_mark_glyph(float x, float y, float alpha)
{
    const struct cached_texture *sheet;
    struct renderer_rect area;
    struct renderer_rect part;
    struct renderer_color tint;

    sheet = texture_cache_use_or_start_loading(MARK_GLYPH_SHEET);
    if (sheet == NULL || sheet->state != CACHED_TEXTURE_READY) {
        return;
    }
    area.x = x;
    area.y = y;
    area.width = MARK_GLYPH_SIZE;
    area.height = MARK_GLYPH_SIZE;
    part.x = 0.0f;
    part.y = 0.0f;
    part.width = MARK_GLYPH_CELL_WIDTH;
    part.height = MARK_GLYPH_CELL_HEIGHT;
    tint = white;
    tint.alpha = alpha;
    renderer_draw_sprite(sheet->texture, area, part, tint);
}

static float mark_text_left(float text_end_x, float side, float width)
{
    float left;

    left = side > 0.0f ? text_end_x - width : text_end_x;
    if (left > (float)RENDERER_WIDTH - MARK_SCREEN_MARGIN - width) {
        left = (float)RENDERER_WIDTH - MARK_SCREEN_MARGIN - width;
    }
    return left < MARK_SCREEN_MARGIN ? MARK_SCREEN_MARGIN : left;
}

static void draw_mark_words(const struct script_core_label *mark_label, float text_end_x, float line_y, float side, float alpha)
{
    struct renderer_color tint;
    float left;

    tint = white;
    tint.alpha = alpha;
    left = mark_text_left(text_end_x, side, mark_label->name_width);
    draw_label_text(mark_label->name_texture, mark_label->name_width, mark_label->name_height, left, line_y - mark_label->name_height, tint);
    if (strcmp(mark_label->action_texture, MARK_NO_ACTION) != 0) {
        left = mark_text_left(text_end_x, side, mark_label->action_width);
        draw_label_text(mark_label->action_texture, mark_label->action_width, mark_label->action_height, left, line_y, tint);
        if (!soul_is_on) {
            draw_mark_glyph(left - MARK_GLYPH_SIZE - MARK_GLYPH_GAP, line_y + (mark_label->action_height - MARK_GLYPH_SIZE) / 2.0f, alpha);
        }
    }
}

static void choose_mark_direction(float x, float y)
{
    const struct script_room_bounds *room;

    room = mark_room >= 0 && mark_room < SCRIPT_ROOM_ID_MAX ? &tables->room_bounds[mark_room] : NULL;
    mark_vertical = 0.0f;
    if (script_ui_view_shows_swap()) {
        mark_side = x <= RENDERER_WIDTH / 2.0f + MARK_SWAP_RIGHT_LIMIT * VITA_PIXELS_PER_DS_PIXEL ? 1.0f : -1.0f;
        if (y < RENDERER_HEIGHT / 2.0f - MARK_SWAP_TOP_LIMIT * VITA_PIXELS_PER_DS_PIXEL) {
            mark_vertical = 1.0f;
        }
    } else if (room != NULL && room->width > 0 && room->height > 0) {
        mark_side = mark_x <= room->width / 2.0f ? 1.0f : -1.0f;
        if (mark_y < MARK_EDGE_DS_PIXELS) {
            mark_vertical = 1.0f;
        } else if (mark_y > room->height - MARK_EDGE_DS_PIXELS) {
            mark_vertical = -1.0f;
        }
    } else {
        mark_side = x <= RENDERER_WIDTH / 2.0f ? 1.0f : -1.0f;
    }
    mark_direction_chosen = 1;
}

static void draw_mark_leader(const struct script_core_label *mark_label, float x, float y, float age)
{
    struct renderer_color tint;
    int is_long;
    float reach;
    float show;
    float drift;
    float text_end;
    float line_y;

    show = ramp(age, MARK_LEADER_STARTS_AT, MARK_LEADER_SHOWN_AT) - ramp(age, MARK_LEADER_FADES_AT, MARK_LEADER_GONE_AT);
    if (show <= 0.0f) {
        return;
    }
    drift = ramp(age, MARK_LEADER_SHOWN_AT, MARK_LEADER_FADES_AT) * MARK_LEADER_DRIFT;
    if (!mark_direction_chosen) {
        choose_mark_direction(x, y);
    }
    is_long = mark_label->characters >= MARK_LONG_AT;
    tint = white;
    tint.alpha = show;
    if (mark_vertical != 0.0f) {
        float height;

        height = MARK_ELBOW_RISE + drift;
        line_y = y + mark_vertical * height;
        draw_tooltip_line(x, mark_vertical < 0 ? line_y : y, MARK_LINE_THICKNESS, height, tint);
        reach = is_long ? MARK_LONG_ELBOW_LENGTH : MARK_ELBOW_LENGTH;
    } else {
        reach = (is_long ? MARK_LONG_REACH : MARK_LEADER_REACH) * ramp(age, MARK_LEADER_STARTS_AT, MARK_LEADER_SHOWN_AT) + drift;
        line_y = y;
    }
    draw_tooltip_line(mark_side > 0.0f ? x : x - reach, line_y - MARK_LINE_THICKNESS / 2.0f, reach, MARK_LINE_THICKNESS, tint);
    text_end = x + mark_side * reach;
    draw_mark_words(mark_label, text_end, line_y, mark_side, show);
}

static void draw_mark(void)
{
    const struct script_core_label *mark_label;
    float screen_x;
    float screen_y;

    if (!mark_object_is_shown) {
        return;
    }
    scene_view_world_to_screen(scene_stage_view(), mark_x, mark_y, &screen_x, &screen_y);
    //* the ds shows the orb and its ring in the living world only
    if (!soul_is_on || !texture_cache_sharp_art_is_on()) {
        draw_mark_core(screen_x, screen_y, (float)mark_age_ticks);
    }
    mark_label = tables != NULL ? script_tables_find_core_label(tables, mark_core_info) : NULL;
    if (mark_label != NULL) {
        draw_mark_leader(mark_label, screen_x, screen_y, (float)mark_age_ticks);
    }
}

static void draw_flat_dot(float center_x, float center_y, float radius, struct renderer_color color)
{
    const struct cached_texture *texture;
    struct renderer_rect area;
    float size;

    texture = texture_cache_use_or_start_loading(SOUL_BLOB_TEXTURE);
    if (texture == NULL || texture->state != CACHED_TEXTURE_READY) {
        return;
    }
    size = 2.0f * radius / SOUL_BLOB_DISC_FRACTION;
    area.x = center_x - size / 2.0f;
    area.y = center_y - size / 2.0f;
    area.width = size;
    area.height = size;
    renderer_draw_flat_sprite(texture->texture, area, whole_texture(), color);
}

static void draw_lightning(float from_x, float from_y, float to_x, float to_y)
{
    static const struct renderer_color edge = { 0.05f, 0.62f, 0.12f, 1.0f };
    static const struct renderer_color middle = { 0.93f, 0.95f, 0.08f, 1.0f };
    unsigned int step;
    float length;
    float side_x;
    float side_y;
    int pass;

    step = soul_animation_step(age_ticks);
    length = sqrtf((to_x - from_x) * (to_x - from_x) + (to_y - from_y) * (to_y - from_y));
    if (length < 1.0f) {
        return;
    }
    side_x = -(to_y - from_y) / length;
    side_y = (to_x - from_x) / length;
    for (pass = 0; pass < 2; pass++) {
        int index;

        for (index = 0; index <= LIGHTNING_POINT_COUNT; index++) {
            float along;
            float bend;

            along = (float)index / (float)LIGHTNING_POINT_COUNT;
            bend = sinf(along * LIGHTNING_WAVES + (float)step * LIGHTNING_WAVE_STEP) * sinf(along * LIGHTNING_HALF_TURN) * LIGHTNING_BEND;
            draw_flat_dot(from_x + (to_x - from_x) * along + side_x * bend, from_y + (to_y - from_y) * along + side_y * bend, pass == 0 ? LIGHTNING_EDGE_RADIUS : LIGHTNING_MIDDLE_RADIUS, pass == 0 ? edge : middle);
        }
    }
}

static void draw_possession_sparks(void)
{
    struct view_effect sparks;
    static const struct script_effect_row sparks_row = { 0 };
    int frame;
    int is_over;

    if (sparks_elapsed_ticks <= 0 || sparks_movie == NULL) {
        return;
    }
    keep_movie_pages_loaded(sparks_movie);
    start_effect_at(&sparks, &sparks_row, sparks_x, sparks_y);
    frame = fx_playhead_frame_at_age(sparks_movie, tables->fx_jumps, sparks_elapsed_ticks, &is_over);
    if (!is_over) {
        draw_fx_movie_frame(&sparks, sparks_movie, frame);
    }
}

static void draw_soul_beam(float from_x, float from_y, float to_x, float to_y)
{
    const struct cached_texture *texture;

    texture = texture_cache_use_or_start_loading(SOUL_BEAM_TEXTURE);
    if (texture != NULL && texture->state == CACHED_TEXTURE_READY) {
        renderer_draw_beam(texture->texture, from_x, from_y, to_x, to_y, SOUL_BEAM_HALF_WIDTH, white);
    }
}

//* native func_0205d534 gives each ghost that waits in a listed core its own flame
static void draw_the_waiting_flames(void)
{
    int ghost;

    for (ghost = 0; ghost < SCRIPT_GHOST_COUNT; ghost++) {
        draw_flame(&waiting_flame_clouds[ghost], flame_tint(waiting_flames[ghost].is_dim));
    }
}

//* native func_0206001c moves each joint by one or two DS pixels a tick, and func_02060ae0 moves the two wider strands by up to eight more
static float strand_shift(int strand, int joint, unsigned int axis)
{
    static const float shared_shifts[4] = { -1.0f, 1.0f, -2.0f, 2.0f };
    static const float strand_shifts[16] = { -1.0f, 1.0f, -2.0f, 2.0f, -3.0f, 3.0f, -4.0f, 4.0f, -5.0f, 5.0f, -6.0f, 6.0f, -7.0f, 7.0f, -8.0f, 8.0f };
    unsigned int seed;
    float shift;

    if (joint == 0 || joint == SOUL_CHAIN_TIP) {
        return 0.0f;
    }
    seed = age_ticks * (unsigned int)SOUL_CHAIN_POINTS + (unsigned int)joint;
    shift = shared_shifts[(int)(seeded_fraction(seed, 20u + axis) * 4.0f) & 3];
    if (strand > 0) {
        shift = shift + strand_shifts[(int)(seeded_fraction(seed, 22u + (unsigned int)strand * 2u + axis) * 16.0f) & 15];
    }
    return shift;
}

static void draw_the_swap_strands(void)
{
    static const struct renderer_color yellow = { 1.0f, 1.0f, 0.0f, 1.0f };
    const struct cached_texture *texture;
    float screen_x[SOUL_CHAIN_POINTS];
    float screen_y[SOUL_CHAIN_POINTS];
    int strand;
    int joint;

    texture = texture_cache_use_or_start_loading(SOUL_BEAM_TEXTURE);
    if (texture == NULL || texture->state != CACHED_TEXTURE_READY) {
        return;
    }
    for (strand = 0; strand < SWAP_STRAND_COUNT; strand++) {
        for (joint = 0; joint < SOUL_CHAIN_POINTS; joint++) {
            float along;

            along = (float)joint / (float)SOUL_CHAIN_TIP;
            scene_view_world_to_screen(scene_stage_view(), exchange_picture.x[0] + (exchange_picture.x[1] - exchange_picture.x[0]) * along + strand_shift(strand, joint, 0u), exchange_picture.y[0] + (exchange_picture.y[1] - exchange_picture.y[0]) * along + strand_shift(strand, joint, 1u), &screen_x[joint], &screen_y[joint]);
        }
        draw_chain_strip(texture, screen_x, screen_y, SOUL_BEAM_HALF_WIDTH * SWAP_STRAND_WIDTH_STEP * (float)(strand + 1), yellow);
    }
}

//* native func_0203447c with func_02034a6c, and the glow is the movie func_0205d760 starts on both cores
static void draw_the_swap(void)
{
    static const struct script_effect_row glow_row = { 0 };
    static const struct renderer_color ring_green = { 0.0f, 1.0f, 0.0f, 1.0f };
    int end;

    if (exchange_picture.strands_are_out) {
        draw_the_swap_strands();
    }
    if (exchange_picture.strands_are_out || !swap_glow.is_over) {
        keep_movie_pages_loaded(swap_glow_movie);
    }
    for (end = 0; end < 2; end++) {
        float screen_x;
        float screen_y;

        if (exchange_picture.strands_are_out) {
            scene_view_world_to_screen(scene_stage_view(), exchange_picture.x[end], exchange_picture.y[end], &screen_x, &screen_y);
            draw_core_glow(screen_x, screen_y, SCRIPT_CORE_PLAIN, 1.0f);
            draw_core_orb(screen_x, screen_y, SCRIPT_CORE_PLAIN, 1.0f);
        }
        if (swap_glow_movie != NULL && !swap_glow.is_over) {
            struct view_effect glow;

            start_effect_at(&glow, &glow_row, swap_glow_x[end], swap_glow_y[end]);
            draw_fx_movie_frame(&glow, swap_glow_movie, swap_glow.frame);
        }
        if (exchange_picture.rings_are_out) {
            struct renderer_color tint;

            scene_view_world_to_screen(scene_stage_view(), exchange_picture.rings[end].x, exchange_picture.rings[end].y, &screen_x, &screen_y);
            tint = ring_green;
            tint.alpha = exchange_picture.rings[end].alpha;
            soul_transition_draw_a_ring(screen_x, screen_y, exchange_picture.rings[end].radius * VITA_PIXELS_PER_DS_PIXEL, SWAP_RING_HALF_WIDTH, !texture_cache_sharp_art_is_on(), tint);
        }
    }
}

//* native func_0205eb78 moves the flame from 0x910 to 0x390 while a script asks for it
static int the_soul_is_over_the_beam_dark(void)
{
    return a_beam_dark_is_behind(cores_are_in_front ? NATIVE_DEPTH_FLAME_IN_FRONT : NATIVE_DEPTH_FLAME);
}

static void draw_the_other_cores(void)
{
    if (!soul_is_on || swirl_is_on || tables == NULL) {
        return;
    }
    draw_core_marks(draw_core_glow);
    draw_hint_pulse();
    draw_the_waiting_flames();
    if (the_soul_is_over_the_beam_dark()) {
        draw_core_marks(draw_resting_core_orb);
    }
}

static void draw_the_active_soul(void)
{
    float screen_x;
    float screen_y;

    if (!soul_is_on || swirl_is_on || tables == NULL) {
        return;
    }
    scene_view_world_to_screen(scene_stage_view(), cursor_x, cursor_y, &screen_x, &screen_y);
    if (cursor_is_shown && !active_flame_is_hidden) {
        draw_core_glow(screen_x, screen_y, SCRIPT_CORE_PLAIN, 1.0f);
    }
    draw_the_swap();
    if (cursor_is_shown) {
        if (soul_chain_just_connected(&soul_line)) {
            draw_the_flame_in_lime(&soul_flame);
        } else {
            draw_flame(&soul_flame, flame_tint(active_flame_is_dim));
        }
        draw_soul_motion(screen_x, screen_y);
    }
    if (!the_soul_is_over_the_beam_dark()) {
        draw_core_marks(draw_resting_core_orb);
    }
    if (cursor_is_shown && !active_flame_is_hidden) {
        draw_core_orb(screen_x, screen_y, SCRIPT_CORE_PLAIN, 1.0f);
    }
    draw_possession_sparks();
    if (flash_alpha > 0.0f) {
        struct renderer_rect whole_screen;
        struct renderer_color flash;

        whole_screen.x = 0.0f;
        whole_screen.y = 0.0f;
        whole_screen.width = (float)RENDERER_WIDTH;
        whole_screen.height = (float)RENDERER_HEIGHT;
        flash = white;
        flash.alpha = flash_alpha;
        renderer_draw_filled_rect(whole_screen, flash);
    }
}

static void draw_swirl(void)
{
    const struct cached_texture *texture;
    float angle;
    float reach_x;
    float reach_y;
    float center_x;
    float center_y;
    int index;
    struct renderer_color dot_color;
    struct renderer_color glow;

    if (!swirl_is_on) {
        return;
    }
    if (swirl_is_black) {
        struct renderer_rect screen = { 0.0f, 0.0f, (float)RENDERER_WIDTH, (float)RENDERER_HEIGHT };

        renderer_draw_filled_rect(screen, movie_black);
        return;
    }
    glow = white;
    if (tables != NULL && swirl_waves_draw(script_tables_find_flipbook(tables, SWIRL_WAVES_FLIPBOOK), age_ticks - swirl_started_at_tick)) {
        glow.alpha = (float)SWIRL_GLOW_ALPHA_OVER_WAVES / (float)NATIVE_ALPHA_FULL;
    }
    texture = texture_cache_use_or_start_loading(SWIRL_TEXTURE);
    if (texture == NULL || texture->state != CACHED_TEXTURE_READY) {
        return;
    }
    center_x = (float)RENDERER_WIDTH / 2.0f;
    center_y = (float)RENDERER_HEIGHT / 2.0f;
    angle = (float)age_ticks * SWIRL_TURN_PER_TICK;
    reach_x = cosf(angle) * SWIRL_SIZE / 2.0f;
    reach_y = sinf(angle) * SWIRL_SIZE / 2.0f;
    renderer_draw_beam(texture->texture, center_x - reach_x, center_y - reach_y, center_x + reach_x, center_y + reach_y, SWIRL_SIZE / 2.0f, glow);
    dot_color = white;
    dot_color.red = SWIRL_PARTICLE_LIGHT;
    dot_color.green = SWIRL_PARTICLE_LIGHT;
    dot_color.blue = SWIRL_PARTICLE_LIGHT;
    for (index = 0; index < SWIRL_DOT_COUNT; index++) {
        struct swirl_dot dot;

        if (swirl_dot_at(index, swirl_started_at_tick, age_ticks - swirl_started_at_tick, &dot)) {
            dot_color.alpha = dot.alpha;
            draw_centered(SWIRL_PARTICLE_TEXTURE, center_x + dot.x * VITA_PIXELS_PER_DS_PIXEL, center_y + dot.y * VITA_PIXELS_PER_DS_PIXEL, dot.size * VITA_PIXELS_PER_DS_PIXEL, dot_color);
        }
    }
}

static void draw_film_corner(float x, float offset, int is_at_left, int is_at_bottom, struct renderer_color tint)
{
    const struct cached_texture *texture;
    struct renderer_rect area;
    struct renderer_rect part;

    texture = texture_cache_use_or_start_loading(FILM_CORNER_TEXTURE);
    if (texture == NULL || texture->state != CACHED_TEXTURE_READY) {
        return;
    }
    area.x = x;
    area.width = FILM_CORNER_WIDTH;
    area.height = FILM_CORNER_WHOLE_HEIGHT * (1.0f - FILM_CORNER_FIRST_V);
    area.y = is_at_bottom ? (float)RENDERER_HEIGHT - FILM_CORNER_TOP - area.height + offset : FILM_CORNER_TOP - offset;
    part.x = is_at_left ? 1.0f : 0.0f;
    part.width = is_at_left ? -1.0f : 1.0f;
    part.y = is_at_bottom ? 1.0f : FILM_CORNER_FIRST_V;
    part.height = is_at_bottom ? FILM_CORNER_FIRST_V - 1.0f : 1.0f - FILM_CORNER_FIRST_V;
    renderer_draw_sprite(texture->texture, area, part, tint);
}

static void draw_film_belts(float light);

static void draw_film_frame(void)
{
    if (!film_belts_are_drawn(&film_belts) || still_is_wanted) {
        return;
    }
    draw_film_belts(1.0f);
}

static void draw_film_belts(float light)
{
    struct renderer_color tint;
    struct phone_split_layout split;
    float belt_offset;
    float left_corner_x;
    float right_corner_x;
    float tile_x;

    tint = white;
    tint.red = light;
    tint.green = light;
    tint.blue = light;
    phone_split_layout(&split);
    belt_offset = film_belts_offset_px(&film_belts);
    for (tile_x = FILM_FIRST_TILE_X - film_scroll; tile_x < (float)RENDERER_WIDTH; tile_x += FILM_TILE_SIZE) {
        draw_named_texture(FILM_STRIP_TEXTURE, tile_x, -FILM_TILE_ABOVE_SCREEN - belt_offset, FILM_TILE_SIZE, FILM_TILE_SIZE, tint);
        draw_named_texture(FILM_STRIP_TEXTURE, tile_x, (float)RENDERER_HEIGHT - FILM_TILE_SIZE + FILM_TILE_ABOVE_SCREEN + belt_offset, FILM_TILE_SIZE, FILM_TILE_SIZE, tint);
    }
    left_corner_x = -FILM_CORNER_BEYOND_SCREEN + split.side_column_width;
    right_corner_x = (float)RENDERER_WIDTH + FILM_CORNER_BEYOND_SCREEN - FILM_CORNER_WIDTH - split.side_column_width;
    draw_film_corner(left_corner_x, belt_offset, 1, 0, tint);
    draw_film_corner(right_corner_x, belt_offset, 0, 0, tint);
    draw_film_corner(left_corner_x, belt_offset, 1, 1, tint);
    draw_film_corner(right_corner_x, belt_offset, 0, 1, tint);
}

static int movie_frame_is_ready(int frame, const struct cached_texture **texture)
{
    char name[ASSET_NAME_MAX + MOVIE_NAME_EXTRA];

    snprintf(name, sizeof(name), MOVIE_TEXTURE_PREFIX "%s_%03d", playing_movie->name, frame);
    *texture = texture_cache_use_or_start_loading(name);
    return *texture != NULL && (*texture)->state == CACHED_TEXTURE_READY;
}

static int playing_movie_frame(void)
{
    int ticks;

    ticks = (int)(age_ticks - movie_started_at_tick);
    return ticks > 0 ? ticks / playing_movie->ticks_per_frame : 0;
}

static int movie_has_frames_left(void)
{
    return playing_movie != NULL && playing_movie_frame() < playing_movie->frame_count;
}

int script_view_movie_is_waiting_for_frames(void)
{
    const struct cached_texture *texture;
    int frame;
    int last_needed_frame;
    int is_waiting;

    if (!movie_has_frames_left() || movie_stops_at_the_next_tick) {
        return 0;
    }
    frame = playing_movie_frame();
    last_needed_frame = frame == 0 ? MOVIE_FRAMES_BUFFERED_BEFORE_PLAYING - 1 : frame;
    if (last_needed_frame >= playing_movie->frame_count) {
        last_needed_frame = playing_movie->frame_count - 1;
    }
    is_waiting = 0;
    for (; frame <= last_needed_frame; frame++) {
        if (!movie_frame_is_ready(frame, &texture)) {
            is_waiting = 1;
        }
    }
    return is_waiting;
}

static struct renderer_rect movie_area_keeping_its_shape(const struct cached_texture *texture)
{
    struct renderer_rect area;
    float scale;

    scale = (float)RENDERER_HEIGHT / (float)texture->height;
    area.width = (float)texture->width * scale;
    area.height = (float)RENDERER_HEIGHT;
    area.x = ((float)RENDERER_WIDTH - area.width) / 2.0f;
    area.y = 0.0f;
    if (area.width >= (float)RENDERER_WIDTH) {
        area.width = (float)RENDERER_WIDTH;
        area.x = 0.0f;
    }
    return area;
}

static void draw_movie(void)
{
    const struct cached_texture *texture;
    const struct cached_texture *texture_ahead;
    struct renderer_rect area;
    int frame;
    int ahead;
    int frame_is_ready;

    if (playing_movie == NULL) {
        return;
    }
    frame = playing_movie_frame();
    if (!movie_has_frames_left()) {
        playing_movie = NULL;
        texture_cache_drop_waiting_reads_left_behind(MOVIE_TEXTURE_PREFIX);
        return;
    }
    frame_is_ready = movie_frame_is_ready(frame, &texture);
    for (ahead = 1; ahead <= MOVIE_FRAMES_LOADED_AHEAD && frame + ahead < playing_movie->frame_count; ahead++) {
        movie_frame_is_ready(frame + ahead, &texture_ahead);
    }
    texture_cache_drop_waiting_reads_left_behind(MOVIE_TEXTURE_PREFIX);
    area.x = 0.0f;
    area.y = 0.0f;
    area.width = (float)RENDERER_WIDTH;
    area.height = (float)RENDERER_HEIGHT;
    if (frame_is_ready) {
        movie_last_ready_frame = frame;
    } else if (movie_last_ready_frame < 0 || !movie_frame_is_ready(movie_last_ready_frame, &texture)) {
        renderer_draw_filled_rect(area, movie_black);
        return;
    }
    renderer_draw_filled_rect(area, movie_black);
    renderer_draw_sprite(texture->texture, movie_area_keeping_its_shape(texture), whole_texture(), white);
}

static void draw_the_old_room_in_its_panel(const struct phone_split_layout *split)
{
    struct renderer_rect area;
    struct renderer_rect part;
    float left;
    float right;

    left = fmaxf(split->capture_x, split->picture_left);
    right = fminf(split->capture_x + (float)RENDERER_WIDTH, split->picture_right);
    if (right <= left) {
        return;
    }
    area.x = left;
    area.y = split->capture_y;
    area.width = right - left;
    area.height = (float)RENDERER_HEIGHT;
    part.x = (left - split->capture_x) / (float)RENDERER_WIDTH;
    part.y = 0.0f;
    part.width = area.width / (float)RENDERER_WIDTH;
    part.height = 1.0f;
    renderer_draw_snapshot_part(area, part, 1.0f);
}

static void draw_phone_split_under_the_film(const struct phone_split_layout *split)
{
    static const struct renderer_color door_black = { 0.0f, 0.0f, 0.0f, 1.0f };
    struct renderer_rect area;

    if (!split->panels_are_up) {
        return;
    }
    if (split->capture_is_shown && phone_split_capture_is_ready) {
        draw_the_old_room_in_its_panel(split);
    }
    if (split->door_right <= split->door_left) {
        return;
    }
    area.x = split->door_left;
    area.width = split->door_right - split->door_left;
    area.y = 0.0f;
    area.height = split->top_door_bottom;
    renderer_draw_filled_rect(area, door_black);
    area.y = split->bottom_door_top;
    area.height = (float)RENDERER_HEIGHT - split->bottom_door_top;
    renderer_draw_filled_rect(area, door_black);
}

static void draw_phone_cap(float left, float right, float top, int is_upside_down)
{
    const struct cached_texture *texture;
    struct renderer_rect area;
    struct renderer_rect part;

    texture = texture_cache_use_or_start_loading(PHONE_CAP_TEXTURE);
    if (texture == NULL || texture->state != CACHED_TEXTURE_READY) {
        return;
    }
    area.x = left;
    area.y = top;
    area.width = right - left;
    area.height = PHONE_CAP_HEIGHT;
    part.x = 0.0f;
    part.width = 1.0f;
    part.y = is_upside_down ? 1.0f : 0.0f;
    part.height = is_upside_down ? -1.0f : 1.0f;
    renderer_draw_sprite(texture->texture, area, part, white);
}

static void draw_phone_split_over_the_film(const struct phone_split_layout *split)
{
    static const struct renderer_color column_black = { 0.0f, 0.0f, 0.0f, 1.0f };
    struct renderer_rect area;

    if (!split->panels_are_up) {
        return;
    }
    draw_named_texture(PHONE_STRIP_TEXTURE, split->strip_left, PHONE_STRIP_TOP, split->strip_right - split->strip_left, PHONE_STRIP_HEIGHT, white);
    draw_phone_cap(split->cap_left, split->cap_right, PHONE_CAP_TOP, 0);
    draw_phone_cap(split->cap_left, split->cap_right, (float)RENDERER_HEIGHT - PHONE_CAP_TOP - PHONE_CAP_HEIGHT, 1);
    if (split->side_column_width <= 0.0f) {
        return;
    }
    area.y = 0.0f;
    area.height = (float)RENDERER_HEIGHT;
    area.width = split->side_column_width;
    area.x = 0.0f;
    renderer_draw_filled_rect(area, column_black);
    area.x = (float)RENDERER_WIDTH - split->side_column_width;
    renderer_draw_filled_rect(area, column_black);
}

static float between(float from, float to, float along)
{
    return from + (to - from) * along;
}

static void draw_the_start_core(void)
{
    struct renderer_color color;
    float screen_x;
    float screen_y;
    float swell;
    float along;
    int ring_ticks;

    if (start_pulse_opacity <= 0.0f || swirl_is_on) {
        return;
    }
    scene_view_world_to_screen(scene_stage_view(), start_pulse_x, start_pulse_y, &screen_x, &screen_y);
    swell = start_pulse_ticks < START_PULSE_RISE_TICKS ? (float)start_pulse_ticks / (float)START_PULSE_RISE_TICKS : (float)(START_PULSE_TICKS - start_pulse_ticks) / (float)(START_PULSE_TICKS - START_PULSE_RISE_TICKS);
    color = start_pulse_blue;
    color.alpha = START_HALO_ALPHA * start_pulse_opacity;
    draw_flat_dot(screen_x, screen_y, between(START_HALO_SMALLEST, START_HALO_LARGEST, swell), color);
    color.alpha = start_pulse_opacity;
    draw_flat_dot(screen_x, screen_y, between(START_DISC_SMALLEST, START_DISC_LARGEST, swell), color);
    ring_ticks = start_pulse_ticks - START_RING_FROM_TICK;
    if (ring_ticks >= 0 && ring_ticks < START_RING_TICKS) {
        along = (float)ring_ticks / (float)START_RING_TICKS;
        color.alpha = between(START_RING_STRONGEST, START_RING_FAINTEST, along) * start_pulse_opacity;
        draw_centered(START_RING_TEXTURE, screen_x, screen_y, 2.0f * between(START_RING_SMALLEST, START_RING_LARGEST, along) / START_RING_LINE_FRACTION, color);
    }
}

static int something_see_through_is_in_the_room(void)
{
    int index;

    for (index = 0; index < VIEW_EFFECT_MAX; index++) {
        if (effects[index].in_use) {
            return 1;
        }
    }
    for (index = 0; index < VIEW_CLASS_EFFECT_MAX; index++) {
        if (class_effects[index].in_use && !class_effect_is_dark_or_light(&class_effects[index].state)) {
            return 1;
        }
    }
    return rain_is_alive();
}

static int a_darkness_or_water_is_in_the_room(void)
{
    int index;

    for (index = 0; index < VIEW_CLASS_EFFECT_MAX; index++) {
        const struct class_effect *effect;

        effect = &class_effects[index].state;
        if (class_effects[index].in_use && effect->spec != NULL && !effect->is_over && (class_effect_is_dark_or_light(effect) || effect->spec->kind == CLASS_EFFECT_WATER)) {
            return 1;
        }
    }
    return 0;
}

//* the DS draws effects, water and every sheet of darkness in one 3D layer over the 2D room, where two see-through shapes never dim the room twice
static int needs_the_glass(void)
{
    int sheet_count;

    if (!texture_cache_sharp_art_is_on()) {
        return 0;
    }
    sheet_count = scene_effects_see_through_sheet_count(scene_stage_effects());
    if (soul_is_on) {
        return sheet_count > 0;
    }
    sheet_count = sheet_count + a_darkness_or_water_is_in_the_room();
    return sheet_count > 1 || (sheet_count > 0 && something_see_through_is_in_the_room());
}

void script_view_draw_on_world(void)
{
    struct phone_split_layout split;
    int has_a_beam_dark;
    int soul_is_over_the_beam_dark;

    phone_split_layout(&split);
    if (needs_the_glass()) {
        renderer_glass_begin();
    }
    draw_effects();
    draw_phone_split_under_the_film(&split);
    draw_script_effects(1, EFFECTS_BEHIND_THE_DARK);
    draw_script_effects(1, EFFECTS_OVER_THE_DARK);
    draw_swirl();
    draw_film_frame();
    draw_phone_split_over_the_film(&split);
    draw_the_start_core();
    if (soul_is_on && !swirl_is_on && tables != NULL) {
        soul_transition_draw_ghost_lines(scene_stage_soul_ghost());
    }
    has_a_beam_dark = scene_view_has_a_beam_dark(scene_stage_view());
    soul_is_over_the_beam_dark = !has_a_beam_dark || the_soul_is_over_the_beam_dark();
    //* a core past the edge of the DS and PC pictures would shine on the black here, so a beam covers all the others
    draw_the_other_cores();
    if (!soul_is_over_the_beam_dark) {
        draw_the_active_soul();
        draw_mark();
    }
    if (has_a_beam_dark) {
        if (!a_beam_dark_is_behind(NATIVE_DEPTH_SPOKES)) {
            soul_transition_draw(scene_stage_soul_ghost(), 1.0f);
        }
        scene_view_draw_beams(scene_stage_view());
        draw_script_effects(0, EFFECTS_OVER_THE_BEAM_DARK);
        draw_script_effects(1, EFFECTS_OVER_THE_BEAM_DARK);
    }
    if (soul_is_over_the_beam_dark) {
        draw_the_active_soul();
        draw_mark();
    }
}

//* the PC version shows no side label while the clock is up
float script_view_clock_cover_amount(void)
{
    const struct view_effect *effect;
    float amount;
    int index;

    amount = 0.0f;
    for (index = 0; index < VIEW_EFFECT_MAX; index++) {
        effect = &effects[index];
        if (effect->in_use && effect->row->id == CLOCK_EFFECT && effect->fx_movie != NULL && effect->fx_movie->frame_count > 0) {
            amount = effect->fade_ticks > 0 ? (float)effect->fade_ticks_left / (float)effect->fade_ticks : 1.0f;
        }
    }
    return amount;
}

int script_view_movie_covers_the_screen(void)
{
    return movie_has_frames_left();
}

static int phone_split_wants_capture(void)
{
    return phone_split_index >= 0 && !phone_split_capture_is_ready && effects[phone_split_index].age_ticks >= PHONE_SPLIT_CAPTURE_AGE;
}

int script_view_screen_still_is_waiting(void)
{
    return still_is_wanted && !still_is_ready;
}

int script_view_wants_snapshot(void)
{
    return soul_transition_wants_snapshot() || script_view_screen_still_is_waiting() || phone_split_wants_capture();
}

static int the_screen_is_at_full_light(void)
{
    const struct scene_stage *stage;

    stage = scene_stage_view();
    return stage->fade_amount <= 0.0f && stage->effects.flash_level.value <= 0.0f;
}

void script_view_snapshot_taken(void)
{
    soul_transition_snapshot_taken();
    if (phone_split_wants_capture()) {
        phone_split_capture_is_ready = 1;
    }
    if (still_is_wanted) {
        still_is_ready = 1;
        still_holds_a_fade = !the_screen_is_at_full_light();
        still_holds_a_cover = scene_stage_effects()->mask_fade_alpha > 0.0f;
    }
}

static void draw_screen_still(void)
{
    struct renderer_rect whole_screen;

    if (!still_is_ready) {
        return;
    }
    whole_screen.x = still_follows_shake ? -scene_stage_view()->shake_x * VITA_PIXELS_PER_DS_PIXEL : 0.0f;
    whole_screen.y = still_follows_shake ? -scene_stage_view()->shake_y * VITA_PIXELS_PER_DS_PIXEL : 0.0f;
    whole_screen.width = (float)RENDERER_WIDTH;
    whole_screen.height = (float)RENDERER_HEIGHT;
    renderer_draw_snapshot(whole_screen, still_alpha);
}

static float light_above_the_covers(void)
{
    const struct scene_stage *stage;

    stage = scene_stage_view();
    return stage->card_texture[0] != '\0' ? 0.0f : 1.0f - scene_stage_cover_amount();
}

void script_view_staff_roll_changed(int is_drawn, int page, int screen_count, float scroll)
{
    staff_roll_is_drawn = is_drawn;
    staff_roll_page = page;
    staff_roll_screen_count = screen_count;
    staff_roll_scroll = scroll;
}

static float ds_frame_width(void)
{
    return SCENE_VIEW_DS_SCREEN_WIDTH * VITA_PIXELS_PER_DS_PIXEL;
}

static float ds_frame_left(void)
{
    return ((float)RENDERER_WIDTH - ds_frame_width()) / 2.0f;
}

void script_view_draw_staff_page(int page, int screen_count, float scroll)
{
    char name[ASSET_NAME_MAX];
    float left;
    float top;
    int screen;

    left = ds_frame_left();
    top = ((float)RENDERER_HEIGHT - SCENE_VIEW_DS_SCREEN_HEIGHT * VITA_PIXELS_PER_DS_PIXEL) / 2.0f;
    for (screen = 0; screen < screen_count; screen++) {
        const struct cached_texture *texture;
        struct script_staff_screen_span span;
        struct renderer_rect area;
        struct renderer_rect uv;

        if (!script_staff_roll_screen_span(scroll, screen, &span)) {
            continue;
        }
        snprintf(name, sizeof(name), STAFF_SCREEN_TEXTURE, page, screen + 1);
        texture = texture_cache_use_or_start_loading(name);
        if (texture == NULL || texture->state != CACHED_TEXTURE_READY) {
            continue;
        }
        area.x = left;
        area.y = top + span.top * VITA_PIXELS_PER_DS_PIXEL;
        area.width = ds_frame_width();
        area.height = span.row_count * VITA_PIXELS_PER_DS_PIXEL;
        uv.x = 0.0f;
        uv.y = span.first_row / (float)SCRIPT_STAFF_SCREEN_HEIGHT;
        uv.width = 1.0f;
        uv.height = span.row_count / (float)SCRIPT_STAFF_SCREEN_HEIGHT;
        renderer_draw_sprite(texture->texture, area, uv, white);
    }
}

int script_view_staff_page_is_ready(int page, int screen_count)
{
    char name[ASSET_NAME_MAX];
    const struct cached_texture *texture;
    int screen;
    int is_ready;

    is_ready = 1;
    for (screen = 0; screen < screen_count; screen++) {
        snprintf(name, sizeof(name), STAFF_SCREEN_TEXTURE, page, screen + 1);
        texture = texture_cache_use_or_start_loading(name);
        if (texture == NULL || texture->state == CACHED_TEXTURE_LOADING) {
            is_ready = 0;
        }
    }
    return is_ready;
}

static void draw_talk_plate(void)
{
    struct renderer_color plate;
    struct renderer_rect area;

    if (!talk_plate_is_up) {
        return;
    }
    plate.red = talk_plate_white;
    plate.green = talk_plate_white;
    plate.blue = talk_plate_white;
    plate.alpha = 1.0f;
    area.x = 0.0f;
    area.y = 0.0f;
    area.width = (float)RENDERER_WIDTH;
    area.height = (float)RENDERER_HEIGHT;
    renderer_draw_filled_rect(area, plate);
}

static void draw_staff_roll(void)
{
    struct renderer_color black;
    struct renderer_rect area;

    if (!staff_roll_is_drawn) {
        return;
    }
    memset(&black, 0, sizeof(black));
    black.alpha = 1.0f;
    area.x = 0.0f;
    area.y = 0.0f;
    area.width = (float)RENDERER_WIDTH;
    area.height = (float)RENDERER_HEIGHT;
    renderer_draw_filled_rect(area, black);
    script_view_draw_staff_page(staff_roll_page, staff_roll_screen_count, staff_roll_scroll);
    black.alpha = scene_stage_view()->fade_amount;
    if (black.alpha > 0.0f) {
        renderer_draw_filled_rect(area, black);
    }
}

//* the PC version keeps the strips and their white holes above every light and flash, and black dims them
static void draw_film_belts_over_the_light(int clip_backdrop_is_seen)
{
    const struct scene_stage *stage;
    struct phone_split_layout split;
    float light;

    stage = scene_stage_view();
    phone_split_layout(&split);
    if (!film_belts_are_drawn(&film_belts) || split.side_column_width > 0.0f || script_view_screen_still_is_waiting() || !(still_is_ready || clip_backdrop_is_seen || scene_view_light_reaches_the_film(&stage->effects))) {
        return;
    }
    light = still_is_ready && still_holds_a_fade ? 1.0f : 1.0f - stage->fade_amount;
    if (!still_is_ready) {
        light = light * stage->effects.brightness.value;
    }
    draw_film_belts(light);
}

void script_view_draw_on_covers(void)
{
    draw_screen_still();
    if (still_is_ready && !still_holds_a_cover) {
        scene_view_draw_scripted_cover(&scene_stage_view()->effects);
    }
    if (still_is_ready && !still_holds_a_fade) {
        scene_view_draw_brightness(scene_stage_view());
    }
    draw_film_belts_over_the_light(script_ui_view_draw_clip_backdrops());
    if (!scene_view_has_a_beam_dark(scene_stage_view()) || a_beam_dark_is_behind(NATIVE_DEPTH_SPOKES)) {
        soul_transition_draw(scene_stage_soul_ghost(), light_above_the_covers());
    }
    script_ui_view_draw_under_talk();
    draw_talk_plate();
    if (talk_is_showing && talk.page != NULL && talk.book != NULL) {
        draw_talk();
    }
    script_ui_view_draw();
    draw_staff_roll();
    draw_movie();
}
