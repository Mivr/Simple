#include <stdint.h>

#include "lib/ds/textparts/textparts.h"
#include "systems/venue/reservations/resv_change/src/resv_change_glue.h"

static bool text_valid(const unsigned char *bytes, uint32_t length) {
    return textparts_count((core_str_t){(const char *)bytes, length}) > 0;
}

static uint8_t first_bad_text(const resv_change_ask *ask) {
    const unsigned char *cursor = ask->tail;
    for (uint8_t field = RESERVATIONS_FIELD_NAME; field <= RESERVATIONS_FIELD_REASON; field++) {
        uint32_t length = ask->lengths[field - 1u];
        if (length == 0) continue;
        if (length > resv_change_text_limit(field) || !text_valid(cursor, length)) return field;
        cursor += length;
    }
    return 0;
}

uint8_t resv_change_text_problem(const resv_book *book, const resv_change_ask *ask, resv_change_plan *plan) {
    plan->field = first_bad_text(ask);
    if (plan->field != 0) return RESERVATIONS_REJECT_BAD_TEXT;
    plan->field = resv_first_misfit(book, plan->forget, ask->lengths);
    return plan->field == 0 ? 0 : RESERVATIONS_REJECT_TEXTS_FULL;
}
