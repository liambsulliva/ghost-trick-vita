#include <stdio.h>
#include <string.h>
#include "phone_book_wheel.h"
#include "script_flags.h"
#include "script_machine.h"
#include "script_narration.h"
#include "script_phone_book.h"

#define LEVEL_LIST 2
#define FIRST_PLACE 1
#define BOOK_IS_HELD_FLAG 0x1022u
#define BOOK_DEMO_PLACE 0x16
#define BOOK_NUMBER_ONLY_LEVEL 21
//* the ticks native func_02037408 spends in its states, counted from the first one
#define BOOK_BAR_AT 50
#define BOOK_TAKES_INPUT_AT 51
#define BOOK_FIRST_FLIP_AT 81
#define BOOK_FLIP_TICKS 84
#define BOOK_RENAME_TICKS 122
#define BOOK_TICKS_EACH_NUMBER 96
#define BOOK_UPDATE_LEAVES_AFTER 20
#define BOOK_UPDATE_ENDS_AFTER 39
#define BOOK_ARROWS_TICKS 30
#define BOOK_PRESS_TICKS 5
#define BOOK_GO_LEAVES_AT 26
#define BOOK_GO_IS_DARKENING_AT 59
#define BOOK_DARKENING_TICKS 30
#define BOOK_STAY_LEAVES_AT 16
#define BOOK_TICKS_AFTER_LEAVING 18
#define BOOK_REFUSED_TICKS 32
#define BOOK_GO_SPEED 12
#define BOOK_STAY_SPEED 18
#define BOOK_REFUSED_MESSAGE "phonebook_00"
#define SOUND_CURSOR 1
#define SOUND_CHOSEN 2
#define SOUND_BACK 3
#define SOUND_REFUSED 4

void script_phone_book_learn_place(struct script_machine *machine, unsigned int place)
{
    int newest;
    int index;

    if (place == 0 || place >= SCRIPT_PHONE_BOOK_MOST || machine->note_levels[SCRIPT_PHONE_BOOK_PLACE_LIST][place] != 0) {
        return;
    }
    newest = 0;
    for (index = 0; index < SCRIPT_PHONE_BOOK_MOST; index++) {
        if (machine->place_orders[index] > newest) {
            newest = machine->place_orders[index];
        }
    }
    machine->place_orders[place] = (unsigned char)(newest + 1);
    machine->new_places = machine->new_places | (1u << place);
}

static void note_place(struct script_machine *machine, unsigned int place)
{
    script_phone_book_learn_place(machine, place);
    if (place > 0 && place < SCRIPT_PHONE_BOOK_MOST && machine->note_levels[SCRIPT_PHONE_BOOK_PLACE_LIST][place] == 0) {
        machine->note_levels[SCRIPT_PHONE_BOOK_PLACE_LIST][place] = 1;
    }
}

//* native func_0201f974 numbers each place as it is learned, a save from before the numbers goes by id
static int comes_before(const struct script_machine *machine, int first, int second)
{
    int order;

    order = (int)machine->place_orders[first] - (int)machine->place_orders[second];
    return order < 0 || (order == 0 && first < second);
}

static int list_places(const struct script_machine *machine, int *places)
{
    int count;
    int place;
    int at;

    count = 0;
    for (place = FIRST_PLACE; place < SCRIPT_PHONE_BOOK_MOST; place++) {
        if (machine->note_levels[SCRIPT_PHONE_BOOK_PLACE_LIST][place] == 0) {
            continue;
        }
        for (at = count; at > 0 && comes_before(machine, place, places[at - 1]); at--) {
            places[at] = places[at - 1];
        }
        places[at] = place;
        count = count + 1;
    }
    return count;
}

int script_phone_book_takes_the_trace(struct script_machine *machine)
{
    if (machine->new_places == 0) {
        return 0;
    }
    //* native func_02031924 shows the new places after the banner, a held book keeps them for its own opening
    if (!script_flags_read(&machine->flags, BOOK_IS_HELD_FLAG)) {
        if (machine->auto_press != SCRIPT_AUTO_FAST) {
            machine->phone_book.update_places = machine->new_places;
        }
        machine->new_places = 0;
    }
    return 1;
}

void script_phone_book_start_demo(struct script_machine *machine)
{
    struct script_phone_book *book;

    book = &machine->phone_book;
    if (!book->demo_pending) {
        return;
    }
    book->demo_pending = 0;
    if (machine->auto_press != SCRIPT_AUTO_FAST) {
        book->update_places = 1u << BOOK_DEMO_PLACE;
        book->update_is_rename = 1;
    }
}

static int next_place(const struct script_machine *machine, unsigned int places)
{
    int next;
    int place;

    next = 0;
    for (place = FIRST_PLACE; places != 0 && place < SCRIPT_PHONE_BOOK_MOST; place++) {
        if ((places & (1u << place)) && (next == 0 || comes_before(machine, place, next))) {
            next = place;
        }
    }
    return next;
}

//* native func_020326a4 turns the room red under the update, as it does for a call
static void show_the_red_room(struct script_machine *machine, int is_on)
{
    machine->phone_view_is_on = is_on;
    if (machine->outputs->soul_vision_changed != NULL) {
        machine->outputs->soul_vision_changed(is_on, 1);
    }
    if (is_on) {
        script_soul_report_view(machine);
    }
}

static void play_sound(struct script_machine *machine, int kind)
{
    if (machine->outputs->sound_played != NULL) {
        machine->outputs->sound_played(kind);
    }
}

void script_phone_book_forget_the_show(struct script_machine *machine)
{
    struct script_phone_book *book;

    book = &machine->phone_book;
    book->update_is_rename = 0;
    book->is_update = 0;
    book->show_age = 0;
    book->show_is_over = 0;
    book->new_row_count = 0;
    book->leave = SCRIPT_PHONE_STAYS_UP;
    book->leave_age = 0;
    book->answered_at = 0;
    book->moved_steps = 0;
    book->moved_dial = 0;
    book->dial_steps = 0;
}

static void collect_new_rows(struct script_machine *machine, unsigned int places)
{
    struct script_phone_book *book;
    int place;

    book = &machine->phone_book;
    book->new_row_count = 0;
    for (place = next_place(machine, places); place != 0; place = next_place(machine, places)) {
        places &= ~(1u << place);
        book->new_rows[book->new_row_count] = place;
        book->new_row_count = book->new_row_count + 1;
    }
}

//* the tick the last new number is in place
static int numbers_are_in_at(const struct script_phone_book *book)
{
    if (book->is_update && book->update_is_rename) {
        return BOOK_FIRST_FLIP_AT + BOOK_RENAME_TICKS;
    }
    return BOOK_FIRST_FLIP_AT + BOOK_FLIP_TICKS + (book->new_row_count - 1) * BOOK_TICKS_EACH_NUMBER;
}

//* which new number the wheel stands at, it turns to the next one as soon as the last is in place
static int new_row_now(const struct script_phone_book *book)
{
    int row;

    if (book->new_row_count == 0) {
        return -1;
    }
    row = book->show_age < BOOK_FIRST_FLIP_AT + BOOK_FLIP_TICKS ? 0 : 1 + (book->show_age - BOOK_FIRST_FLIP_AT - BOOK_FLIP_TICKS) / BOOK_TICKS_EACH_NUMBER;
    return row < book->new_row_count ? row : book->new_row_count - 1;
}

static int turned_to_new_row_at(int row)
{
    return BOOK_FIRST_FLIP_AT + BOOK_FLIP_TICKS + (row - 1) * BOOK_TICKS_EACH_NUMBER;
}

static void sound_the_turn_to_a_new_row(struct script_machine *machine)
{
    int row;

    row = new_row_now(&machine->phone_book);
    if (row > 0 && machine->phone_book.show_age == turned_to_new_row_at(row)) {
        play_sound(machine, SOUND_CURSOR);
    }
}

int script_phone_book_step_update(struct script_machine *machine)
{
    struct script_phone_book *book;

    book = &machine->phone_book;
    if (!book->is_update) {
        if (book->update_places == 0) {
            return 0;
        }
        collect_new_rows(machine, book->update_places);
        book->update_places = 0;
        book->is_update = 1;
        book->show_age = 0;
        show_the_red_room(machine, 1);
        return 1;
    }
    book->show_age = book->show_age + 1;
    if (book->show_age < numbers_are_in_at(book) + BOOK_UPDATE_ENDS_AFTER) {
        sound_the_turn_to_a_new_row(machine);
        return 1;
    }
    script_phone_book_forget_the_show(machine);
    show_the_red_room(machine, 0);
    return 0;
}

void script_phone_book_open(struct script_machine *machine, unsigned int mode, unsigned int place)
{
    struct script_phone_book *book;
    char detail[64];
    unsigned int new_places;
    int index;

    book = &machine->phone_book;
    book->opened_at = machine->tick;
    book->is_traced = script_soul_fate_section_is_on(machine) != 0;
    book->stay_is_refused = script_flags_read(&machine->flags, BOOK_IS_HELD_FLAG);
    machine->pause_bit = 1;
    if (machine->outputs->marked != NULL) {
        snprintf(detail, sizeof(detail), "mode=%u place=%u trace=%d", mode, place, book->is_traced);
        machine->outputs->marked("phone_book_opened", detail);
    }
    script_phone_book_forget_the_show(machine);
    book->show_age = SCRIPT_PHONE_BOOK_WAITS_FOR_THE_FLASH_TICKS;
    book->here = (int)place;
    book->shows_new_number = book->stay_is_refused && !book->is_traced && machine->new_places != 0;
    note_place(machine, FIRST_PLACE);
    note_place(machine, place);
    new_places = machine->new_places;
    if (book->shows_new_number) {
        machine->new_places = 0;
        collect_new_rows(machine, new_places);
    }
    book->count = 0;
    book->cursor = 0;
    if (book->is_traced) {
        book->count = SCRIPT_PHONE_TRACE_CHOICES;
        book->cursor = SCRIPT_PHONE_TRACE_GO_THERE;
        machine->phone_book_is_open = 1;
        return;
    }
    book->count = list_places(machine, book->places);
    for (index = 0; index < book->count; index++) {
        //* native func_02037408 turns to each new number, so the list opens on the last one
        if (book->shows_new_number ? (new_places & (1u << book->places[index])) != 0 : book->places[index] == (int)place) {
            book->cursor = index;
        }
    }
    machine->phone_book_is_open = 1;
}

static int list_may_show(const struct script_machine *machine)
{
    return machine->phone_book_is_open && machine->phone_book.count > 0 && machine->tick - machine->phone_book.opened_at >= SCRIPT_PHONE_BOOK_WAITS_FOR_THE_FLASH_TICKS && !script_flags_read(&machine->flags, BOOK_IS_HELD_FLAG) && machine->talk.phase == SCRIPT_TALK_CLOSED && !script_narration_wants_a_press(&machine->narration) && !machine->soul.dead_talk_is_on;
}

int script_phone_book_takes_input(const struct script_machine *machine)
{
    return list_may_show(machine) && machine->phone_book.leave == SCRIPT_PHONE_STAYS_UP && (machine->phone_book.show_is_over || machine->auto_press == SCRIPT_AUTO_FAST);
}

int script_phone_book_index_of(const struct script_machine *machine, int place)
{
    int index;

    if (machine->phone_book.is_traced) {
        return -1;
    }
    for (index = 0; index < machine->phone_book.count; index++) {
        if (machine->phone_book.places[index] == place) {
            return index;
        }
    }
    return -1;
}

void script_phone_book_move_cursor(struct script_machine *machine, int steps)
{
    struct script_phone_book *book;
    int wanted;
    int before;

    book = &machine->phone_book;
    if (!script_phone_book_takes_input(machine) || steps == 0) {
        return;
    }
    if (book->is_traced) {
        wanted = book->cursor + steps;
        wanted = wanted < 0 ? 0 : (wanted >= book->count ? book->count - 1 : wanted);
    } else {
        wanted = ((book->cursor + steps) % book->count + book->count) % book->count;
    }
    before = book->cursor;
    if (wanted == before) {
        return;
    }
    book->cursor = wanted;
    book->moved_at = machine->tick;
    //* the wheel has no row between its ends, so a turn past one only turns the dial
    book->moved_steps = wanted - before == steps ? steps : 0;
    book->moved_dial = steps < 0 ? -1 : 1;
    book->dial_steps = book->dial_steps + book->moved_dial;
    play_sound(machine, SOUND_CURSOR);
}

static void answer(struct script_machine *machine, const char *event)
{
    char detail[48];

    machine->phone_book_is_open = 0;
    machine->pause_bit = 0;
    if (strcmp(event, "cancel") == 0 && machine->phone_view_is_on) {
        machine->phone_view_is_on = 0;
        if (!machine->soul.is_on && !machine->demo_soul_is_on && machine->outputs->soul_vision_changed != NULL) {
            machine->outputs->soul_vision_changed(0, 0);
        }
    }
    machine->phone_book.answers = machine->phone_book.answers + 1;
    script_hints_player_did(machine, SCRIPT_ROUTE_PHONE_CALL, NULL);
    if (machine->outputs->marked != NULL) {
        snprintf(detail, sizeof(detail), "%s place=%d", event, machine->phone_book_place);
        machine->outputs->marked("phone_book_answered", detail);
    }
    script_machine_send(machine, "*", "phone", event);
}

//* native func_02038b3c refuses three places until the story has set their flags
static int place_is_reachable(const struct script_machine *machine, int place)
{
    static const struct {
        int place;
        unsigned int flag;
    } closed_lines[] = { { 0x0f, 0x1023u }, { 0x16, 0x1024u }, { 0x03, 0x1025u } };
    unsigned int index;

    for (index = 0; index < sizeof(closed_lines) / sizeof(closed_lines[0]); index++) {
        if (closed_lines[index].place == place && !script_flags_read(&machine->flags, closed_lines[index].flag)) {
            return 0;
        }
    }
    return 1;
}

static void finish_leaving(struct script_machine *machine)
{
    struct script_phone_book *book;
    enum script_phone_leave leave;

    book = &machine->phone_book;
    leave = book->leave;
    book->leave = SCRIPT_PHONE_STAYS_UP;
    book->leave_age = 0;
    if (leave == SCRIPT_PHONE_LEAVES_AFTER_A_REFUSAL) {
        book->show_age = SCRIPT_PHONE_BOOK_WAITS_FOR_THE_FLASH_TICKS;
        book->show_is_over = 0;
        book->new_row_count = 0;
        script_talk_open(machine, BOOK_REFUSED_MESSAGE);
        return;
    }
    if (leave == SCRIPT_PHONE_LEAVES_TO_GO && !book->is_traced) {
        machine->phone_book_place = book->places[book->cursor];
        book->answered_at = machine->tick;
    }
    answer(machine, leave == SCRIPT_PHONE_LEAVES_TO_GO ? "movie" : "cancel");
}

static void leave_the_list(struct script_machine *machine, enum script_phone_leave leave)
{
    machine->phone_book.leave = leave;
    machine->phone_book.leave_age = 0;
    if (machine->auto_press == SCRIPT_AUTO_FAST) {
        finish_leaving(machine);
    }
}

static int leaving_takes(const struct script_phone_book *book)
{
    if (book->leave == SCRIPT_PHONE_LEAVES_AFTER_A_REFUSAL) {
        return BOOK_REFUSED_TICKS;
    }
    if (book->is_traced) {
        return BOOK_GO_LEAVES_AT + BOOK_TICKS_AFTER_LEAVING;
    }
    return book->leave == SCRIPT_PHONE_LEAVES_TO_GO ? BOOK_GO_IS_DARKENING_AT + BOOK_DARKENING_TICKS : BOOK_STAY_LEAVES_AT + BOOK_TICKS_AFTER_LEAVING;
}

int script_phone_book_step_show(struct script_machine *machine)
{
    struct script_phone_book *book;
    int ends_at;

    book = &machine->phone_book;
    if (!machine->phone_book_is_open || machine->auto_press == SCRIPT_AUTO_FAST) {
        return 0;
    }
    if (book->leave != SCRIPT_PHONE_STAYS_UP) {
        book->leave_age = book->leave_age + 1;
        if (book->leave_age == BOOK_PRESS_TICKS) {
            play_sound(machine, book->leave == SCRIPT_PHONE_LEAVES_TO_STAY && !book->is_traced ? SOUND_BACK : SOUND_CHOSEN);
        }
        if (book->leave_age < leaving_takes(book)) {
            return 1;
        }
        finish_leaving(machine);
        return 0;
    }
    if (book->show_is_over || !list_may_show(machine)) {
        return 0;
    }
    //* the refusal's message lets the world go when it closes
    machine->pause_bit = 1;
    ends_at = book->new_row_count > 0 ? numbers_are_in_at(book) + BOOK_ARROWS_TICKS : BOOK_TAKES_INPUT_AT;
    book->show_age = book->show_age + 1;
    sound_the_turn_to_a_new_row(machine);
    book->show_is_over = book->show_age >= ends_at;
    return !book->show_is_over;
}

void script_phone_book_go_there(struct script_machine *machine)
{
    struct script_phone_book *book;

    book = &machine->phone_book;
    if (!script_phone_book_takes_input(machine)) {
        return;
    }
    if (book->is_traced) {
        leave_the_list(machine, book->cursor == SCRIPT_PHONE_TRACE_STAY_HERE ? SCRIPT_PHONE_LEAVES_TO_STAY : SCRIPT_PHONE_LEAVES_TO_GO);
        return;
    }
    //* native func_02038424 only buzzes for the place the call comes from
    if (book->places[book->cursor] == book->here) {
        play_sound(machine, SOUND_REFUSED);
        return;
    }
    leave_the_list(machine, place_is_reachable(machine, book->places[book->cursor]) ? SCRIPT_PHONE_LEAVES_TO_GO : SCRIPT_PHONE_LEAVES_AFTER_A_REFUSAL);
}

int script_phone_book_offers_stay(const struct script_machine *machine)
{
    return machine->phone_book.is_traced || !machine->phone_book.stay_is_refused;
}

void script_phone_book_stay_here(struct script_machine *machine)
{
    if (!script_phone_book_takes_input(machine) || !script_phone_book_offers_stay(machine)) {
        return;
    }
    if (machine->phone_book.is_traced) {
        machine->phone_book.cursor = SCRIPT_PHONE_TRACE_STAY_HERE;
    }
    leave_the_list(machine, SCRIPT_PHONE_LEAVES_TO_STAY);
}

void script_phone_book_choose(struct script_machine *machine, int choice)
{
    if (!script_phone_book_takes_input(machine) || !machine->phone_book.is_traced || choice < 0 || choice >= SCRIPT_PHONE_TRACE_CHOICES) {
        return;
    }
    machine->phone_book.cursor = choice;
    script_phone_book_go_there(machine);
}

static void fill_the_leaving(const struct script_phone_book *book, struct script_phone_wheel_view *wheel)
{
    int rows_leave_at;
    int bar_leaves_at;

    wheel->leave_speed = BOOK_STAY_SPEED;
    if (book->is_update) {
        wheel->leave_age = book->show_age - numbers_are_in_at(book) - BOOK_UPDATE_LEAVES_AFTER;
        wheel->leave_age = wheel->leave_age > 0 ? wheel->leave_age : 0;
        wheel->bar_leave_age = wheel->leave_age;
        return;
    }
    if (book->leave == SCRIPT_PHONE_STAYS_UP) {
        return;
    }
    rows_leave_at = book->is_traced || book->leave == SCRIPT_PHONE_LEAVES_TO_GO ? BOOK_GO_LEAVES_AT : BOOK_STAY_LEAVES_AT;
    bar_leaves_at = rows_leave_at;
    if (book->leave == SCRIPT_PHONE_LEAVES_AFTER_A_REFUSAL) {
        rows_leave_at = BOOK_PRESS_TICKS;
        bar_leaves_at = BOOK_PRESS_TICKS;
    } else if (book->leave == SCRIPT_PHONE_LEAVES_TO_GO && !book->is_traced) {
        bar_leaves_at = BOOK_PRESS_TICKS;
        wheel->leave_speed = BOOK_GO_SPEED;
        wheel->frame_is_hidden = book->leave_age >= rows_leave_at;
        wheel->dark_ticks = book->leave_age > BOOK_GO_IS_DARKENING_AT ? book->leave_age - BOOK_GO_IS_DARKENING_AT : 0;
    }
    wheel->leave_age = book->leave_age > rows_leave_at ? book->leave_age - rows_leave_at : 0;
    wheel->bar_leave_age = book->leave_age > bar_leaves_at ? book->leave_age - bar_leaves_at : 0;
    wheel->is_touched = book->leave_age >= BOOK_PRESS_TICKS && (book->is_traced || book->leave != SCRIPT_PHONE_LEAVES_TO_STAY);
}

static void fill_the_wheel(const struct script_machine *machine, struct script_phone_wheel_view *wheel)
{
    const struct script_phone_book *book;
    int row;

    book = &machine->phone_book;
    memset(wheel, 0, sizeof(*wheel));
    wheel->flip_age = PHONE_WHEEL_SETTLED;
    wheel->scroll_age = PHONE_WHEEL_SETTLED;
    //* the room stays black until the ride's movie takes the red room away
    if (book->answered_at != 0 && machine->phone_view_is_on && machine->tick - book->answered_at <= BOOK_DARKENING_TICKS) {
        wheel->dark_ticks = BOOK_DARKENING_TICKS;
    }
    if (!book->is_update && !machine->phone_book_is_open) {
        return;
    }
    //* a new number flips in orange even for the place the call comes from
    wheel->here = book->is_update || (book->new_row_count > 0 && !book->show_is_over) ? 0 : book->here;
    wheel->enter_age = book->show_is_over || (!book->is_update && machine->auto_press == SCRIPT_AUTO_FAST) ? PHONE_WHEEL_SETTLED : book->show_age - SCRIPT_PHONE_BOOK_WAITS_FOR_THE_FLASH_TICKS;
    wheel->bar_age = wheel->enter_age;
    wheel->arrow_age = book->is_update ? PHONE_WHEEL_NOT_YET : wheel->enter_age;
    row = new_row_now(book);
    if (row >= 0 && wheel->enter_age != PHONE_WHEEL_SETTLED) {
        wheel->bar_age = book->show_age >= BOOK_BAR_AT ? book->show_age - BOOK_BAR_AT : PHONE_WHEEL_NOT_YET;
        wheel->arrow_age = !book->is_update && book->show_age >= numbers_are_in_at(book) ? book->show_age - numbers_are_in_at(book) : PHONE_WHEEL_NOT_YET;
        wheel->flip_age = book->show_age - BOOK_FIRST_FLIP_AT - row * BOOK_TICKS_EACH_NUMBER;
        wheel->flip_is_rename = book->is_update && book->update_is_rename;
        if (row > 0) {
            wheel->scroll_steps = 1;
            wheel->scroll_age = book->show_age - turned_to_new_row_at(row);
            wheel->dial_steps = row;
            wheel->dial_last_step = 1;
        }
    } else if (book->moved_dial != 0) {
        wheel->scroll_steps = book->moved_steps;
        wheel->scroll_age = (int)(machine->tick - book->moved_at) + book->leave_age;
        wheel->dial_steps = book->dial_steps;
        wheel->dial_last_step = book->moved_dial;
    }
    fill_the_leaving(book, wheel);
}

static int new_row_is_still_to_come(const struct script_phone_book *book, int row_now, int place)
{
    int row;

    for (row = row_now + 1; row_now >= 0 && !book->show_is_over && row < book->new_row_count; row++) {
        if (book->new_rows[row] == place) {
            return 1;
        }
    }
    return 0;
}

static void fill_the_rows(const struct script_machine *machine, struct script_hud_view *view, const int *places, int count, int marked_place)
{
    const struct script_phone_book *book;
    int index;
    int at;

    book = &machine->phone_book;
    view->phone_book_count = 0;
    view->phone_book_cursor = 0;
    for (index = 0; index < count; index++) {
        if (new_row_is_still_to_come(book, new_row_now(book), places[index])) {
            continue;
        }
        at = view->phone_book_count;
        if (places[index] == marked_place) {
            view->phone_book_cursor = at;
        }
        view->phone_book_places[at] = places[index];
        view->phone_book_note_levels[at] = machine->note_levels[LEVEL_LIST][places[index]];
        if (book->update_is_rename && places[index] == BOOK_DEMO_PLACE && (!book->is_update || !phone_wheel_rename_is_past_the_swap(view->phone_wheel.flip_age))) {
            view->phone_book_next_level = view->phone_book_note_levels[at];
            view->phone_book_note_levels[at] = BOOK_NUMBER_ONLY_LEVEL;
        }
        view->phone_book_count = at + 1;
    }
}

void script_phone_book_fill_view(const struct script_machine *machine, struct script_hud_view *view)
{
    const struct script_phone_book *book;
    int places[SCRIPT_PHONE_BOOK_MOST];
    int row;

    book = &machine->phone_book;
    row = new_row_now(book);
    view->phone_book_next_level = 0;
    view->phone_book_is_update = book->is_update;
    fill_the_wheel(machine, &view->phone_wheel);
    if (book->is_update || book->update_places != 0) {
        view->phone_book_is_up = book->is_update && book->show_age >= SCRIPT_PHONE_BOOK_WAITS_FOR_THE_FLASH_TICKS;
        view->phone_book_is_traced = 0;
        view->phone_book_offers_stay = 0;
        //* native func_02037ac8 picks the new number plate for any update, func_02037408 shows it once the book is in
        view->phone_book_shows_new_number = book->is_update && book->show_age >= BOOK_BAR_AT;
        fill_the_rows(machine, view, places, list_places(machine, places), book->is_update ? book->new_rows[row] : next_place(machine, book->update_places));
        return;
    }
    view->phone_book_is_up = list_may_show(machine) || (machine->phone_book_is_open && book->leave != SCRIPT_PHONE_STAYS_UP);
    view->phone_book_is_traced = view->phone_book_is_up && book->is_traced;
    view->phone_book_offers_stay = script_phone_book_offers_stay(machine);
    view->phone_book_shows_new_number = view->phone_book_is_up && book->shows_new_number;
    view->phone_book_count = 0;
    view->phone_book_cursor = book->cursor;
    if (view->phone_book_is_traced) {
        view->phone_book_count = book->count;
    } else if (machine->phone_book_is_open && !book->is_traced) {
        fill_the_rows(machine, view, book->places, book->count, row >= 0 && !book->show_is_over ? book->new_rows[row] : book->places[book->cursor]);
    }
}
