#ifndef SYSTEMS_VENUE_RESERVATIONS_RESERVATIONS_ASK_RESERVATIONS_ASK_H
#define SYSTEMS_VENUE_RESERVATIONS_RESERVATIONS_ASK_RESERVATIONS_ASK_H

#include "lib/rt/evdecl/evdecl.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"

enum {
    RESERVATIONS_ASK_ARENA_BYTES = 262144,
    RESERVATIONS_ASK_TEXT_BYTES = 4096,
    RESERVATIONS_ASK_EVENTS_CAP = 8
};

typedef struct reservations_ask_scratch {
    _Alignas(16) unsigned char arena[RESERVATIONS_ASK_ARENA_BYTES];
    char text[RESERVATIONS_ASK_TEXT_BYTES];
} reservations_ask_scratch;

_Static_assert(sizeof(reservations_ask_scratch) == 266240, "the ask scratch is 266,240 bytes");
_Static_assert(RESERVATIONS_ASK_TEXT_BYTES <= RESERVATIONS_ANSWERED_TEXT_MAX, "the reader's text fits the answer's tail");
_Static_assert(RESERVATIONS_NAME_MAX + RESERVATIONS_PHONE_MAX + RESERVATIONS_EMAIL_MAX + RESERVATIONS_NOTES_MAX <=
                   RESERVATIONS_BOOK_TAIL_MAX,
               "the four texts of a booking fit one request's tail");

extern const ev_module reservations_ask_module;

#endif
