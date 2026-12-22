#ifndef SCRIPT_PHONE_BOOK_H
#define SCRIPT_PHONE_BOOK_H

#include "script_outputs.h"

#define SCRIPT_PHONE_BOOK_PLACE_LIST 0
#define SCRIPT_PHONE_TRACE_GO_THERE 0
#define SCRIPT_PHONE_TRACE_STAY_HERE 1
#define SCRIPT_PHONE_TRACE_CHOICES 2
//* the flash into the ghost view takes its picture on tick 11, and the PC menu slides in on tick 15
#define SCRIPT_PHONE_BOOK_WAITS_FOR_THE_FLASH_TICKS 15

struct script_phone_book {
    int places[SCRIPT_PHONE_BOOK_MOST];
    unsigned int opened_at;
    int count;
    int cursor;
    int answers;
    int is_traced;
    int stay_is_refused;
    int shows_new_number;
    unsigned int update_places;
    int update_place;
    int update_ticks;
    int update_age;
    int demo_pending;
    int update_is_rename;
};

struct script_machine;

void script_phone_book_learn_place(struct script_machine *machine, unsigned int place);
void script_phone_book_open(struct script_machine *machine, unsigned int mode, unsigned int place);
//* returns 1 when a new number waits for its Trace Complete banner
int script_phone_book_takes_the_trace(struct script_machine *machine);
void script_phone_book_start_demo(struct script_machine *machine);
int script_phone_book_step_update(struct script_machine *machine);
int script_phone_book_takes_input(const struct script_machine *machine);
int script_phone_book_index_of(const struct script_machine *machine, int place);
void script_phone_book_move_cursor(struct script_machine *machine, int steps);
void script_phone_book_go_there(struct script_machine *machine);
int script_phone_book_offers_stay(const struct script_machine *machine);
void script_phone_book_stay_here(struct script_machine *machine);
void script_phone_book_choose(struct script_machine *machine, int choice);
void script_phone_book_fill_view(const struct script_machine *machine, struct script_hud_view *view);

#endif
