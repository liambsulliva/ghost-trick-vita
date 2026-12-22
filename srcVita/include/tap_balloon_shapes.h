#ifndef TAP_BALLOON_SHAPES_H
#define TAP_BALLOON_SHAPES_H

struct tap_balloon_picture {
    int row;
    int rows;
};

struct tap_balloon_shape {
    float width;
    float height;
    int ink_is_crosses;
    float ink_width;
    float ink_height;
    float ink_gap;
};

int tap_balloon_native_picture(int is_marks, int is_closing, int ticks, struct tap_balloon_picture *picture);
struct tap_balloon_picture tap_balloon_native_picture_in_flight(int ticks);
float tap_balloon_native_scale_in_flight(int ticks);
float tap_balloon_share_of_the_flight(int ticks);
struct tap_balloon_shape tap_balloon_marks_shape(int ticks);
int tap_balloon_marks_closing_shape(int ticks, struct tap_balloon_shape *shape);
void tap_balloon_dots_scale(int ticks, float *width_scale, float *height_scale);
int tap_balloon_dots_closing_scale(int ticks, float *width_scale, float *height_scale);
int tap_balloon_marks_have_opened(int ticks);

#endif
