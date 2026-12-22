#ifndef PHONE_BOOK_PLATES_H
#define PHONE_BOOK_PLATES_H

#define PHONE_BOOK_PLATES_PLACE_MOST 24
#define PHONE_BOOK_PLATES_LEVELS 3
#define PHONE_BOOK_PLATES_CHOICES 2

enum phone_book_plate_look {
    PHONE_BOOK_PLATE_RESTING,
    PHONE_BOOK_PLATE_SELECTED,
    PHONE_BOOK_PLATE_TOUCHED,
    PHONE_BOOK_PLATE_GREY
};

//* how a plate or a part of the wheel goes on the screen, around its own middle
struct phone_book_plate_spot {
    float x;
    float y;
    float scale;
    float height;
    float alpha;
};

struct phone_book_plate {
    int resource;
    float x;
    float y;
    float width;
    float height;
    float left;
    float top;
};

int phone_book_plates_read_text(const char *text, unsigned int text_size);
int phone_book_plates_load(const char *assets_folder);
int phone_book_plates_is_loaded(void);
int phone_book_plates_level(int place, int stored_note_level);
const struct phone_book_plate *phone_book_plates_find(int place, int stored_note_level, enum phone_book_plate_look look);
void phone_book_plates_draw(int place, int stored_note_level, enum phone_book_plate_look look, const struct phone_book_plate_spot *spot);
const struct phone_book_plate *phone_book_plates_find_choice(int kind, enum phone_book_plate_look look);
const struct phone_book_plate *phone_book_plates_find_prompt(const char *name);
void phone_book_plates_draw_choice(int kind, enum phone_book_plate_look look, const struct phone_book_plate_spot *spot);
void phone_book_plates_draw_prompt(const char *name, float x, float y, float scale);
//* a set baked before the wheel has no parts, and shows the plates alone
int phone_book_plates_has_the_wheel(void);
void phone_book_plates_draw_part(const char *name, const struct phone_book_plate_spot *spot);
void phone_book_plates_draw_part_across(const char *name, float centre_y, float scale);
void phone_book_plates_draw_prompt_across(const char *name, float centre_y, float scale);
void phone_book_plates_draw_part_turned(const char *name, float x, float y, float scale, float degrees);

#endif
