#include <stdio.h>
#include <string.h>
#include "script_flags.h"
#include "script_machine.h"
#include "script_narration.h"
#include "script_phone_book.h"

#define LEVEL_LIST 2
#define FIRST_PLACE 1
#define BOOK_IS_HELD_FLAG 0x1022u
#define BOOK_ENTER_TICKS 45
#define BOOK_REVEAL_TICKS 30
#define BOOK_NUMBER_TICKS 82
#define BOOK_LEAVE_TICKS 20
#define BOOK_RENAME_TICKS 120
#define BOOK_DEMO_PLACE 0x16

static void note_place(struct script_machine *machine, unsigned int place)
{
    if (place == 0 || place >= SCRIPT_PHONE_BOOK_MOST) {
        return;
    }
    if (machine->note_levels[SCRIPT_PHONE_BOOK_PLACE_LIST][place] == 0) {
        machine->note_levels[SCRIPT_PHONE_BOOK_PLACE_LIST][place] = 1;
        machine->new_places = machine->new_places | (1u << place);
    }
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

static int next_place(unsigned int places)
{
    int place;

    for (place = FIRST_PLACE; places != 0 && place < SCRIPT_PHONE_BOOK_MOST; place++) {
        if (places & (1u << place)) {
            return place;
        }
    }
    return 0;
}

int script_phone_book_step_update(struct script_machine *machine)
{
    struct script_phone_book *book;
    int place;

    book = &machine->phone_book;
    if (book->update_ticks > 0) {
        book->update_ticks--;
        if (book->update_ticks > 0) {
            return 1;
        }
    }
    place = next_place(book->update_places);
    if (place != 0) {
        book->update_places &= ~(1u << place);
        book->update_ticks = book->update_is_rename ? BOOK_RENAME_TICKS : BOOK_NUMBER_TICKS;
        if (book->update_place == 0) {
            book->update_ticks += BOOK_ENTER_TICKS + BOOK_REVEAL_TICKS;
        }
        if (book->update_places == 0) {
            book->update_ticks += BOOK_LEAVE_TICKS;
        }
        book->update_place = place;
        return 1;
    }
    book->update_place = 0;
    book->update_is_rename = 0;
    return 0;
}

void script_phone_book_open(struct script_machine *machine, unsigned int mode, unsigned int place)
{
    struct script_phone_book *book;
    char detail[64];
    int id;

    book = &machine->phone_book;
    book->opened_at = machine->tick;
    book->is_traced = script_soul_fate_section_is_on(machine) != 0;
    book->stay_is_refused = script_flags_read(&machine->flags, BOOK_IS_HELD_FLAG);
    machine->pause_bit = 1;
    if (machine->outputs->marked != NULL) {
        snprintf(detail, sizeof(detail), "mode=%u place=%u trace=%d", mode, place, book->is_traced);
        machine->outputs->marked("phone_book_opened", detail);
    }
    book->shows_new_number = book->stay_is_refused && !book->is_traced && machine->new_places != 0;
    note_place(machine, FIRST_PLACE);
    note_place(machine, place);
    if (book->shows_new_number) {
        machine->new_places = 0;
    }
    book->count = 0;
    book->cursor = 0;
    if (book->is_traced) {
        book->count = SCRIPT_PHONE_TRACE_CHOICES;
        book->cursor = SCRIPT_PHONE_TRACE_GO_THERE;
        machine->phone_book_is_open = 1;
        return;
    }
    for (id = 1; id < SCRIPT_PHONE_BOOK_MOST; id++) {
        if (machine->note_levels[SCRIPT_PHONE_BOOK_PLACE_LIST][id] == 0) {
            continue;
        }
        if (id == (int)place) {
            book->cursor = book->count;
        }
        book->places[book->count] = id;
        book->count = book->count + 1;
    }
    machine->phone_book_is_open = 1;
}

int script_phone_book_takes_input(const struct script_machine *machine)
{
    return machine->phone_book_is_open && machine->phone_book.count > 0 && machine->tick - machine->phone_book.opened_at >= SCRIPT_PHONE_BOOK_WAITS_FOR_THE_FLASH_TICKS && !script_flags_read(&machine->flags, BOOK_IS_HELD_FLAG) && machine->talk.phase == SCRIPT_TALK_CLOSED && !script_narration_wants_a_press(&machine->narration) && !machine->soul.dead_talk_is_on;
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

    book = &machine->phone_book;
    if (!script_phone_book_takes_input(machine) || steps == 0) {
        return;
    }
    if (book->is_traced) {
        wanted = book->cursor + steps;
        book->cursor = wanted < 0 ? 0 : (wanted >= book->count ? book->count - 1 : wanted);
        return;
    }
    book->cursor = ((book->cursor + steps) % book->count + book->count) % book->count;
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

void script_phone_book_go_there(struct script_machine *machine)
{
    if (!script_phone_book_takes_input(machine)) {
        return;
    }
    if (machine->phone_book.is_traced) {
        answer(machine, machine->phone_book.cursor == SCRIPT_PHONE_TRACE_STAY_HERE ? "cancel" : "movie");
        return;
    }
    machine->phone_book_place = machine->phone_book.places[machine->phone_book.cursor];
    answer(machine, "movie");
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
    answer(machine, "cancel");
}

void script_phone_book_choose(struct script_machine *machine, int choice)
{
    if (!script_phone_book_takes_input(machine) || !machine->phone_book.is_traced || choice < 0 || choice >= SCRIPT_PHONE_TRACE_CHOICES) {
        return;
    }
    machine->phone_book.cursor = choice;
    script_phone_book_go_there(machine);
}

void script_phone_book_fill_view(const struct script_machine *machine, struct script_hud_view *view)
{
    int index;

    view->phone_book_next_level = 0;
    view->phone_book_is_update = machine->phone_book.update_place != 0;
    if (view->phone_book_is_update || machine->phone_book.update_places != 0) {
        int place;
        int remaining;

        remaining = machine->phone_book.update_ticks - (machine->phone_book.update_places == 0 ? BOOK_LEAVE_TICKS : 0);
        place = view->phone_book_is_update ? machine->phone_book.update_place : next_place(machine->phone_book.update_places);
        view->phone_book_is_up = view->phone_book_is_update;
        view->phone_book_is_traced = 0;
        view->phone_book_offers_stay = 0;
        //* native func_02037ac8 picks the new number plate for any update, func_02037408 shows it once the book is in
        view->phone_book_shows_new_number = view->phone_book_is_update && remaining <= BOOK_REVEAL_TICKS + (machine->phone_book.update_is_rename ? BOOK_RENAME_TICKS : BOOK_NUMBER_TICKS);
        view->phone_book_count = 0;
        view->phone_book_cursor = 0;
        for (index = 1; index < SCRIPT_PHONE_BOOK_MOST; index++) {
            if (!machine->note_levels[SCRIPT_PHONE_BOOK_PLACE_LIST][index]) {
                continue;
            }
            if (index == place) {
                view->phone_book_cursor = view->phone_book_count;
            }
            view->phone_book_places[view->phone_book_count] = index;
            view->phone_book_note_levels[view->phone_book_count] = machine->note_levels[LEVEL_LIST][index];
            if (machine->phone_book.update_is_rename && index == BOOK_DEMO_PLACE && (!view->phone_book_is_up || remaining > BOOK_RENAME_TICKS)) {
                view->phone_book_next_level = machine->note_levels[LEVEL_LIST][index];
                view->phone_book_note_levels[view->phone_book_count] = 21;
            }
            view->phone_book_count++;
        }
        return;
    }
    view->phone_book_is_up = script_phone_book_takes_input(machine);
    view->phone_book_is_traced = view->phone_book_is_up && machine->phone_book.is_traced;
    view->phone_book_offers_stay = script_phone_book_offers_stay(machine);
    view->phone_book_shows_new_number = view->phone_book_is_up && machine->phone_book.shows_new_number;
    view->phone_book_count = machine->phone_book_is_open && (!machine->phone_book.is_traced || view->phone_book_is_up) ? machine->phone_book.count : 0;
    view->phone_book_cursor = machine->phone_book.cursor;
    for (index = 0; !view->phone_book_is_traced && index < view->phone_book_count; index++) {
        view->phone_book_places[index] = machine->phone_book.places[index];
        view->phone_book_note_levels[index] = machine->note_levels[LEVEL_LIST][machine->phone_book.places[index]];
    }
}
