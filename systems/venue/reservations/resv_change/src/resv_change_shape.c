#include <string.h>

#include "lib/ds/textparts/textparts.h"
#include "systems/venue/reservations/resv_change/src/resv_change_glue.h"

static bool update_masks_fit(const resv_request *request) {
    uint8_t notes = request->texts & RESERVATIONS_TEXT_BIT_NOTES;
    if (request->fields == 0 || (request->fields & ~RESERVATIONS_UPDATE_FIELDS_ALL) != 0) return false;
    if ((request->texts & ~RESERVATIONS_TEXT_BIT_NOTES) != 0) return false;
    return notes == 0 || (request->fields & RESERVATIONS_CHANGE_NOTES) != 0;
}

static bool book_masks_fit(const resv_request *request) {
    uint8_t guest = RESERVATIONS_TEXT_BIT_NAME | RESERVATIONS_TEXT_BIT_PHONE | RESERVATIONS_TEXT_BIT_EMAIL |
                    RESERVATIONS_TEXT_BIT_NOTES;
    if (request->fields != RESERVATIONS_CHANGE_FIELDS_ALL) return false;
    return (request->texts & RESERVATIONS_TEXT_BIT_NAME) != 0 && (request->texts & ~guest) == 0;
}

static bool masks_fit_kind(const resv_request *request) {
    switch (request->kind) {
    case RESERVATIONS_KIND_UPDATE: return update_masks_fit(request);
    case RESERVATIONS_KIND_CANCEL:
        return request->fields == RESERVATIONS_CHANGE_STATUS && request->texts == RESERVATIONS_TEXT_BIT_REASON;
    case RESERVATIONS_KIND_REINSTATE: return request->fields == RESERVATIONS_CHANGE_STATUS && request->texts == 0;
    case RESERVATIONS_KIND_BOOK: return book_masks_fit(request);
    default: return false;
    }
}

static bool lang_letters(const char *lang) {
    return lang[0] >= 'a' && lang[0] <= 'z' && lang[1] >= 'a' && lang[1] <= 'z';
}

static bool ids_fit_kind(const resv_request *request) {
    bool no_identity = resv_change_bytes_zero(request->resv, sizeof request->resv);
    if (request->kind == RESERVATIONS_KIND_BOOK) return no_identity && lang_letters(request->lang);
    return !no_identity && resv_change_bytes_zero(request->event, sizeof request->event) &&
           resv_change_bytes_zero(request->lang, sizeof request->lang);
}

static bool values_fit_fields(const resv_request *request) {
    if ((request->fields & RESERVATIONS_CHANGE_TABLE) == 0 && !resv_change_bytes_zero(request->table, sizeof request->table)) {
        return false;
    }
    if ((request->fields & RESERVATIONS_CHANGE_PARTY) == 0 && request->party != 0) return false;
    return (request->fields & RESERVATIONS_CHANGE_ARRIVAL) != 0 || request->arrival_min == 0;
}

static bool tail_fits(const resv_change_ask *ask) {
    uint32_t sum = 0;
    for (uint32_t index = 0; index < RESV_TEXT_FIELDS; index++) sum += ask->lengths[index];
    return sum == ask->tail_bytes && (ask->tail != NULL || sum == 0);
}

uint8_t resv_change_shape_problem(const resv_change_ask *ask) {
    const resv_request *request = &ask->request;
    if (request->at_utc <= 0 || !tail_fits(ask)) return RESERVATIONS_REJECT_BAD_FIELD;
    if (!ids_fit_kind(request) || !masks_fit_kind(request) || !values_fit_fields(request)) {
        return RESERVATIONS_REJECT_BAD_FIELD;
    }
    return 0;
}

static bool table_ok(const char *table) {
    uint32_t length = 0;
    while (length < RESERVATIONS_TABLE_BYTES && table[length] != '\0') length++;
    if (length == 0 || !resv_change_bytes_zero(table + length, RESERVATIONS_TABLE_BYTES - length)) return false;
    return textparts_count((core_str_t){table, length}) == 1;
}

uint8_t resv_change_value_problem(const resv_change_ask *ask) {
    const resv_request *request = &ask->request;
    bool party = (request->fields & RESERVATIONS_CHANGE_PARTY) != 0;
    bool arrival = (request->fields & RESERVATIONS_CHANGE_ARRIVAL) != 0;
    if (party && (request->party < RESERVATIONS_PARTY_MIN || request->party > RESERVATIONS_PARTY_MAX)) {
        return RESERVATIONS_REJECT_BAD_PARTY;
    }
    if (arrival && request->arrival_min > RESERVATIONS_ARRIVAL_LOCAL_MAX) return RESERVATIONS_REJECT_BAD_ARRIVAL;
    if ((request->fields & RESERVATIONS_CHANGE_TABLE) != 0 && !table_ok(request->table)) {
        return RESERVATIONS_REJECT_BAD_TABLE;
    }
    return 0;
}
