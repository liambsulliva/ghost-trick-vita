#ifndef FILM_BELTS_H
#define FILM_BELTS_H

enum film_belts_state {
    FILM_BELTS_HIDDEN,
    FILM_BELTS_OPEN,
    FILM_BELTS_OPENING,
    FILM_BELTS_CLOSING
};

enum film_belts_request {
    FILM_BELTS_NO_REQUEST,
    FILM_BELTS_REQUEST_OPEN,
    FILM_BELTS_REQUEST_CLOSE
};

struct film_belts {
    enum film_belts_state state;
    enum film_belts_request request;
    int request_slides;
    int progress;
};

void film_belts_reset(struct film_belts *belts);
void film_belts_ask(struct film_belts *belts, int is_on, int with_slide);
void film_belts_advance(struct film_belts *belts);
int film_belts_are_drawn(const struct film_belts *belts);
int film_belts_will_stay_on(const struct film_belts *belts);
float film_belts_offset_px(const struct film_belts *belts);

#endif
