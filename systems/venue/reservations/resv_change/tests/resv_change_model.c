#include <string.h>

#include "systems/venue/reservations/resv_change/tests/resv_change_fuzz.h"

enum { MICROSECONDS = 1000000 };

static bool zero(const void *bytes, size_t count) {
    const uint8_t *cursor = bytes;
    for (size_t index = 0; index < count; index++) {
        if (cursor[index] != 0) return false;
    }
    return true;
}

static bool in_range(unsigned value, unsigned low, unsigned high) {
    return value >= low && value <= high;
}

static size_t lead_need(unsigned lead) {
    if (lead < 0x80) return 1;
    if (in_range(lead, 0xC2, 0xDF)) return 2;
    if (in_range(lead, 0xE0, 0xEF)) return 3;
    return in_range(lead, 0xF0, 0xF4) ? 4u : 0u;
}

static bool second_byte_ok(unsigned lead, unsigned second) {
    if (lead == 0xE0) return second >= 0xA0;
    if (lead == 0xED) return second <= 0x9F;
    if (lead == 0xF0) return second >= 0x90;
    if (lead == 0xF4) return second <= 0x8F;
    return true;
}

static size_t sequence_length(const unsigned char *bytes, size_t left) {
    size_t need = lead_need(bytes[0]);
    if (need == 0 || need > left) return 0;
    for (size_t index = 1; index < need; index++) {
        if (!in_range(bytes[index], 0x80, 0xBF)) return 0;
    }
    return need == 1 || second_byte_ok(bytes[0], bytes[1]) ? need : 0u;
}

static bool utf8(const unsigned char *bytes, size_t count) {
    size_t second = 0;
    while (second < count) {
        size_t step = sequence_length(bytes + second, count - second);
        if (step == 0) return false;
        second += step;
    }
    return true;
}

static bool table_valid(const char *table) {
    size_t length = 0;
    while (length < 16 && table[length] != 0) length++;
    return length > 0 && zero(table + length, 16 - length) && utf8((const unsigned char *)table, length);
}

static bool update_fields_hold(const fuzz_ask *ask) {
    return !zero(ask->resv, 16) && ask->fields != 0 && (ask->fields & ~15u) == 0 &&
           (ask->lengths[3] == 0 || (ask->fields & RESERVATIONS_CHANGE_NOTES) != 0);
}

static bool update_values_hold(const fuzz_ask *ask) {
    if ((ask->fields & RESERVATIONS_CHANGE_TABLE) == 0 && !zero(ask->table, 16)) return false;
    if ((ask->fields & RESERVATIONS_CHANGE_PARTY) == 0 && ask->party != 0) return false;
    return (ask->fields & RESERVATIONS_CHANGE_ARRIVAL) != 0 || ask->arrival == 0;
}

static bool book_shape_holds(const fuzz_ask *ask) {
    bool lang = ask->lang[0] >= 'a' && ask->lang[0] <= 'z' && ask->lang[1] >= 'a' && ask->lang[1] <= 'z';
    return ask->lengths[0] > 0 && lang;
}

static bool shape_holds(const fuzz_ask *ask, int64_t second) {
    if (second <= 0) return false;
    if (ask->kind == RESERVATIONS_UPDATE) return update_fields_hold(ask) && update_values_hold(ask);
    if (ask->kind == RESERVATIONS_CANCEL) return !zero(ask->resv, 16) && ask->lengths[4] > 0;
    if (ask->kind == RESERVATIONS_REINSTATE) return !zero(ask->resv, 16);
    return book_shape_holds(ask);
}

static bool uses(const fuzz_ask *ask, uint8_t field) {
    return ask->kind == RESERVATIONS_BOOK || (ask->fields & field) != 0;
}

static uint8_t values_problem(const fuzz_ask *ask) {
    if (uses(ask, RESERVATIONS_CHANGE_PARTY) && (ask->party < 2 || ask->party > 6)) return RESERVATIONS_REJECT_BAD_PARTY;
    if (uses(ask, RESERVATIONS_CHANGE_ARRIVAL) && ask->arrival > 1439) return RESERVATIONS_REJECT_BAD_ARRIVAL;
    if (uses(ask, RESERVATIONS_CHANGE_TABLE) && !table_valid(ask->table)) return RESERVATIONS_REJECT_BAD_TABLE;
    return 0;
}

static const venue_calendar_entry *calendar_event(const venue_calendar_calendar *calendar, const uint8_t *identity) {
    for (size_t index = 0; index < VENUE_CALENDAR_EVENTS_CAP; index++) {
        const venue_calendar_entry *entry = &calendar->events[index];
        if (entry->used != 0 && memcmp(entry->core.event_id, identity, 16) == 0) return entry;
    }
    return NULL;
}

static uint8_t event_problem(const fuzz_ask *ask, const uint8_t *event, int64_t second, const venue_calendar_calendar *calendar) {
    const venue_calendar_entry *entry = calendar_event(calendar, event);
    if (entry == NULL || entry->core.brand == 0) return RESERVATIONS_REJECT_NO_EVENT;
    if (ask->kind == RESERVATIONS_BOOK && entry->core.end_utc <= second) return RESERVATIONS_REJECT_EVENT_ENDED;
    return 0;
}

static uint32_t oldest_closed(const resv_book *book, uint8_t state) {
    uint32_t best = 0;
    for (size_t index = 0; index < RESV_ENTRIES_CAP; index++) {
        const resv_entry *entry = &book->entries[index];
        if (entry->state == state && (best == 0 || entry->request.change < best)) best = entry->request.change;
    }
    return best;
}

static bool any_entry_free(const resv_book *book) {
    for (size_t index = 0; index < RESV_ENTRIES_CAP; index++) {
        if (book->entries[index].state == RESV_ENTRY_FREE) return true;
    }
    return false;
}

static uint8_t room_problem(const fuzz_ask *ask, const resv_book *book, fuzz_decision *decision) {
    resv_tally tally;
    resv_counts(book, &tally);
    if (ask->kind == RESERVATIONS_BOOK && ((uint64_t)book->n_records + tally.bookings_waiting >= RESV_RECORDS_CAP)) {
        return RESERVATIONS_REJECT_FULL;
    }
    if (book->last_change == UINT32_MAX) return RESERVATIONS_REJECT_CHANGES_FULL;
    decision->change = book->last_change + 1u;
    if (any_entry_free(book)) return 0;
    decision->forget = oldest_closed(book, RESV_ENTRY_APPLIED);
    if (decision->forget == 0) decision->forget = oldest_closed(book, RESV_ENTRY_FAILED);
    return decision->forget == 0 ? RESERVATIONS_REJECT_CHANGES_FULL : 0;
}

static uint8_t text_problem(const fuzz_ask *ask, const resv_book *book, fuzz_decision *decision) {
    static const uint16_t limits[5] = {128, 32, 128, 1024, 128};
    const unsigned char *cursor = ask->tail;
    for (uint8_t field = 1; field <= 5; field++) {
        uint16_t length = ask->lengths[field - 1u];
        if (length == 0) continue;
        if (length > limits[field - 1u] || !utf8(cursor, length)) {
            decision->field = field;
            return RESERVATIONS_REJECT_BAD_TEXT;
        }
        cursor += length;
    }
    decision->field = resv_first_misfit(book, decision->forget, ask->lengths);
    return decision->field == 0 ? 0 : RESERVATIONS_REJECT_TEXTS_FULL;
}

static uint8_t state_problem(const fuzz_ask *ask, const resv_book *book, resv_view_row *row) {
    if (ask->kind == RESERVATIONS_BOOK) return 0;
    if (!resv_view(book, ask->resv, row) || row->core.status == 3) return RESERVATIONS_REJECT_UNKNOWN;
    if (ask->kind == RESERVATIONS_REINSTATE) return row->core.status == RESERVATIONS_STATUS_CANCELLED ? 0 : RESERVATIONS_REJECT_NOT_CANCELLED;
    return row->core.status == RESERVATIONS_STATUS_ACTIVE ? 0 : RESERVATIONS_REJECT_NOT_ACTIVE;
}

static uint8_t taken_problem(const fuzz_ask *ask, const resv_book *book, const resv_view_row *row, fuzz_decision *decision) {
    bool moves = ask->kind == RESERVATIONS_UPDATE && (ask->fields & RESERVATIONS_CHANGE_TABLE) != 0;
    bool books = ask->kind == RESERVATIONS_BOOK;
    const char *table = moves || books ? ask->table : row->core.table;
    const uint8_t *event = books ? ask->event : row->core.event;
    if (!moves && !books && ask->kind != RESERVATIONS_REINSTATE) return 0;
    if (!resv_table_taken(book, ask->resv, event, table)) return 0;
    memcpy(decision->table, table, 16);
    return RESERVATIONS_REJECT_TABLE_TAKEN;
}

fuzz_decision fuzz_decide(const fuzz_ask *ask, const resv_book *book, const venue_calendar_calendar *calendar) {
    fuzz_decision decision;
    resv_view_row row;
    int64_t second = ask->time_us == INT64_MIN ? 0 : ask->time_us / MICROSECONDS;
    memset(&decision, 0, sizeof decision);
    memset(&row, 0, sizeof row);
    if (!shape_holds(ask, second)) decision.reason = RESERVATIONS_REJECT_BAD_FIELD;
    if (decision.reason == 0) decision.reason = state_problem(ask, book, &row);
    if (decision.reason == 0) decision.reason = values_problem(ask);
    if (decision.reason == 0) decision.reason = event_problem(ask, ask->kind == RESERVATIONS_BOOK ? ask->event : row.core.event, second, calendar);
    if (decision.reason == 0) decision.reason = taken_problem(ask, book, &row, &decision);
    if (decision.reason == 0) decision.reason = room_problem(ask, book, &decision);
    if (decision.reason == 0) decision.reason = text_problem(ask, book, &decision);
    return decision;
}
