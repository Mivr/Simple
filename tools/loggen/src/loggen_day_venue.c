#include "tools/loggen/src/loggen_internal.h"

enum { PEOPLE_RENAME_FIRST = 30, PEOPLE_RENAME_SPAN = 90, PEOPLE_REMOVE_FIRST = 100, PEOPLE_REMOVE_DAYS = 20, BOOKING_DAYS = 19, BOOKINGS_A_DAY = 3 };

void loggen_unit_people(loggen_t *gen, uint32_t day) {
    loggen_call(gen, LOGGEN_CALL_PEOPLE_RENAME, loggen_with(PEOPLE_RENAME_FIRST + day % PEOPLE_RENAME_SPAN, day, 0));
    if (day % 10u == 3u) {
        loggen_call(gen, LOGGEN_CALL_PEOPLE_ADD, loggen_with(day, 0, 0));
    }
    if (day < PEOPLE_REMOVE_DAYS) {
        loggen_call(gen, LOGGEN_CALL_PEOPLE_REMOVE, loggen_with(PEOPLE_REMOVE_FIRST + day, 0, 0));
    }
}

static void book_one(loggen_t *gen, uint32_t event, bool capture) {
    gen->counts.bookings++;
    loggen_call(gen, LOGGEN_CALL_RESERVATION_BOOK, loggen_with(event, gen->counts.bookings, gen->counts.bookings));
    if (capture) {
        loggen_capture_booking(gen);
    }
}

static void change_booked(loggen_t *gen, uint32_t day) {
    loggen_call(gen, LOGGEN_CALL_RESERVATION_UPDATE_NEW, loggen_with(day, day, day));
    loggen_call(gen, LOGGEN_CALL_RESERVATION_CANCEL_NEW, loggen_with(day, 0, 0));
    loggen_call(gen, LOGGEN_CALL_RESERVATION_REINSTATE_NEW, loggen_with(day, 0, 0));
}

void loggen_unit_reservations(loggen_t *gen, uint32_t day) {
    if (day < BOOKING_DAYS) {
        for (uint32_t place = 0; place < BOOKINGS_A_DAY && day + place < BOOKING_DAYS + 1u; place++) {
            book_one(gen, day + place, place == 0);
        }
        change_booked(gen, day);
    }
    loggen_call(gen, LOGGEN_CALL_RESERVATION_UPDATE_SEED, loggen_with(1u + day * 7u, day, 0));
}

static void feedback_threads(loggen_t *gen) {
    uint32_t last = gen->counts.feedback;
    loggen_call(gen, LOGGEN_CALL_FEEDBACK_COMMENT, loggen_with(last - 1u, last, 0));
    loggen_call(gen, LOGGEN_CALL_FEEDBACK_EDIT, loggen_with(last, last, 0));
    loggen_call(gen, LOGGEN_CALL_FEEDBACK_STATUS, loggen_with(last - 1u, last, 0));
}

void loggen_unit_feedback(loggen_t *gen, uint32_t day) {
    loggen_call(gen, LOGGEN_CALL_FEEDBACK_REQUEST, loggen_with(day, day + 1u, 0));
    loggen_call(gen, LOGGEN_CALL_FEEDBACK_REPORT, loggen_with(day, day + 2u, 0));
    gen->counts.feedback += 2u;
    feedback_threads(gen);
    if (day % 5u == 4u) {
        loggen_call(gen, LOGGEN_CALL_FEEDBACK_WITHDRAW, loggen_with(gen->counts.feedback - 3u, 0, 0));
    }
}
