#ifndef PHONE_BOOK_WHEEL_H
#define PHONE_BOOK_WHEEL_H

#define PHONE_WHEEL_REACH 2
#define PHONE_WHEEL_ROWS_START_AWAY 250.0f
//* an age for a part that has not started to move, and one for a part that settled long ago
#define PHONE_WHEEL_NOT_YET -1
#define PHONE_WHEEL_SETTLED 1000

//* how far each part is from its place in DS pixels, at the tick count since it began to move
float phone_wheel_rows_away(int enter_age, int leave_age, int leave_speed);
float phone_wheel_dial_away(int enter_age, int leave_age, int leave_speed);
float phone_wheel_frame_away(int enter_age, int leave_age);
float phone_wheel_bar_away(int enter_age, int leave_age);
float phone_wheel_arrows_away(int enter_age, int leave_age);
//* a row's place from the middle of the wheel, and how much of it shows
float phone_wheel_row_spot(int offset, int steps, int age, float *x, float *y);
float phone_wheel_dial_degrees(int steps, int last_step, int age);
int phone_wheel_scroll_is_over(int age);
//* 0 while the plate is still hidden, 1 once it is whole
float phone_wheel_flip_height(int age, int is_rename);
int phone_wheel_rename_is_past_the_swap(int age);

#endif
