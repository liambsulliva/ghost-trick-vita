#ifndef PHONE_SPLIT_H
#define PHONE_SPLIT_H

#define PHONE_SPLIT_CAPTURE_AGE 13
#define PHONE_SPLIT_BELTS_OPEN_AGE 16
#define PHONE_SPLIT_NOT_SIGNALLED (-1)
//* effects 48 and 49 are classes 0x801b and 0x801c, and func_02049b04 hides the old room's picture for the second
#define PHONE_SPLIT_THAT_KEEPS_THE_OLD_ROOM 48
#define PHONE_SPLIT_THAT_DROPS_THE_OLD_ROOM 49

//* what the script asks of uTelephoneChangeEffect (native func_02049538), in game pixels
struct phone_split_request {
    float x;
    float y;
    int opens_from_the_right;
    int places_the_picture;
    int keeps_the_picture;
};

struct phone_split_spawn {
    float slide_px;
    float drop_px;
    int opens_from_the_right;
    int keeps_the_picture;
};

struct phone_split_layout {
    int panels_are_up;
    int capture_is_shown;
    float capture_x;
    float capture_y;
    float picture_left;
    float picture_right;
    float center_x;
    float side_column_width;
    float top_door_bottom;
    float bottom_door_top;
    float strip_left;
    float strip_right;
    float cap_left;
    float cap_right;
    float door_left;
    float door_right;
};

//* a room's edge can hold the wide view back, so the caller says where the left of the DS screen is drawn
void phone_split_plan(const struct phone_split_request *request, float camera_x, float ds_screen_left_px, struct phone_split_spawn *spawn);
void phone_split_layout_at(int age, int signal_age, int belts_were_on, const struct phone_split_spawn *spawn, struct phone_split_layout *layout);

#endif
