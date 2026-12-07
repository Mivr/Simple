#include "tools/loggen/src/loggen_fill.h"

void loggen_fill_people(loggen_t *gen, uint32_t index) {
    loggen_call(gen, LOGGEN_CALL_PEOPLE_ADD, loggen_with(index, 0, 0));
}

void loggen_fill_reservations(loggen_t *gen, uint32_t index) {
    if (index < FILL_BOOKED_NEW || index == FILL_RESERVATION_COUNT - 1u) {
        loggen_call(gen, LOGGEN_CALL_RESERVATION_BOOK, loggen_with(1u + index % 4u, index, index));
    } else {
        loggen_call(gen, LOGGEN_CALL_RESERVATION_UPDATE_SEED, loggen_with(index - FILL_BOOKED_NEW + 1u, index, 0));
    }
}

void loggen_fill_requests(loggen_t *gen, uint32_t index) {
    loggen_call(gen, index % 2u == 0 ? LOGGEN_CALL_FEEDBACK_REQUEST : LOGGEN_CALL_FEEDBACK_REPORT, loggen_with(index, index + 1u, 0));
}

void loggen_fill_comments(loggen_t *gen, uint32_t index) {
    loggen_call(gen, LOGGEN_CALL_FEEDBACK_COMMENT, loggen_with(1u + index % FILL_REQUESTS, index, 0));
}

void loggen_fill_edits(loggen_t *gen, uint32_t index) {
    loggen_call(gen, LOGGEN_CALL_FEEDBACK_EDIT, loggen_with(1u + index % FILL_REQUESTS, index, 0));
}

void loggen_fill_entries(loggen_t *gen, uint32_t index) {
    uint64_t night = LOGGEN_START_NIGHT - index % 13u;
    loggen_call(gen, index % 2u == 0 ? LOGGEN_CALL_CASH_ADD_IN : LOGGEN_CALL_CASH_ADD_OUT, loggen_with(index, index, night));
}

void loggen_fill_entries_tail(loggen_t *gen, uint32_t index) {
    loggen_fill_entries(gen, index + FILL_VOIDS + 1u);
}

void loggen_fill_voids(loggen_t *gen, uint32_t index) {
    loggen_call(gen, LOGGEN_CALL_CASH_VOID, loggen_with(1u + index, 0, 0));
}

void loggen_fill_counts(loggen_t *gen, uint32_t index) {
    loggen_call(gen, LOGGEN_CALL_CASH_COUNT, loggen_with(LOGGEN_START_NIGHT, index, 0));
}

void loggen_fill_forecasts(loggen_t *gen, uint32_t index) {
    loggen_call(gen, LOGGEN_CALL_FORECAST_SET, loggen_with(LOGGEN_START_NIGHT + 1u + index, index, 0));
}

void loggen_fill_payments(loggen_t *gen, uint32_t index) {
    loggen_call(gen, LOGGEN_CALL_PAYMENT_REQUEST, loggen_with(index, index, LOGGEN_START_NIGHT + 2u));
}

void loggen_fill_overdue(loggen_t *gen, uint32_t index) {
    (void)index;
    loggen_at(gen, gen->clock + 10 * LOGGEN_DAY_SECONDS);
    loggen_ticks(gen, FILL_OVERDUE_SECONDS);
}

void loggen_fill_contracts(loggen_t *gen, uint32_t index) {
    loggen_call(gen, LOGGEN_CALL_LABOUR_CONTRACT_ADD, loggen_with(1u + index, LOGGEN_START_NIGHT - 30u, 0));
}

void loggen_fill_categories(loggen_t *gen, uint32_t index) {
    loggen_call(gen, LOGGEN_CALL_POS_CATEGORY_ADD, loggen_with(index, index, 0));
}
