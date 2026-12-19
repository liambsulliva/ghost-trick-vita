#include <string.h>
#include "ds_units.h"
#include "film_belts.h"

#define BELT_TRAVEL 32
#define BELT_STEP 2

void film_belts_reset(struct film_belts *belts)
{
    memset(belts, 0, sizeof(*belts));
}

// the last request before a tick wins, as with the flag bits func_0200fd14 reads
void film_belts_ask(struct film_belts *belts, int is_on, int with_slide)
{
    belts->request = is_on ? FILM_BELTS_REQUEST_OPEN : FILM_BELTS_REQUEST_CLOSE;
    belts->request_slides = with_slide;
}

static void take_the_request(struct film_belts *belts)
{
    if (belts->request == FILM_BELTS_REQUEST_OPEN) {
        if (!belts->request_slides) {
            belts->state = FILM_BELTS_OPEN;
            belts->progress = BELT_TRAVEL;
        } else if (belts->state != FILM_BELTS_OPEN) {
            belts->state = FILM_BELTS_OPENING;
        }
    } else if (belts->request == FILM_BELTS_REQUEST_CLOSE) {
        if (!belts->request_slides) {
            belts->state = FILM_BELTS_HIDDEN;
            belts->progress = 0;
        } else if (belts->state != FILM_BELTS_HIDDEN) {
            belts->state = FILM_BELTS_CLOSING;
        }
    }
    belts->request = FILM_BELTS_NO_REQUEST;
}

void film_belts_advance(struct film_belts *belts)
{
    take_the_request(belts);
    if (belts->state == FILM_BELTS_OPENING) {
        belts->progress = belts->progress + BELT_STEP;
        if (belts->progress > BELT_TRAVEL) {
            belts->state = FILM_BELTS_OPEN;
            belts->progress = BELT_TRAVEL;
        }
    } else if (belts->state == FILM_BELTS_CLOSING) {
        belts->progress = belts->progress - BELT_STEP;
        if (belts->progress < 0) {
            belts->state = FILM_BELTS_HIDDEN;
            belts->progress = 0;
        }
    }
}

int film_belts_are_drawn(const struct film_belts *belts)
{
    return belts->state != FILM_BELTS_HIDDEN;
}

int film_belts_will_stay_on(const struct film_belts *belts)
{
    if (belts->request != FILM_BELTS_NO_REQUEST) {
        return belts->request == FILM_BELTS_REQUEST_OPEN;
    }
    return belts->state == FILM_BELTS_OPEN || belts->state == FILM_BELTS_OPENING;
}

float film_belts_offset_px(const struct film_belts *belts)
{
    return (float)(BELT_TRAVEL - belts->progress) * VITA_PIXELS_PER_DS_PIXEL;
}
