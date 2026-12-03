#include <stdint.h>
#include <string.h>

#include "systems/venue/reservations/resv_change/src/resv_change_glue.h"

uint8_t resv_change_state_problem(const resv_book *book, const resv_change_ask *ask, resv_change_plan *plan) {
    const resv_request *request = &ask->request;
    if (request->kind == RESERVATIONS_KIND_BOOK) {
        memcpy(plan->event, request->event, sizeof plan->event);
        return 0;
    }
    if (!resv_view(book, request->resv, &plan->row) || plan->row.core.status == RESV_NOT_BOOKED) {
        return RESERVATIONS_REJECT_UNKNOWN;
    }
    memcpy(plan->event, plan->row.core.event, sizeof plan->event);
    if (request->kind == RESERVATIONS_KIND_REINSTATE) {
        return plan->row.core.status == RESERVATIONS_STATUS_CANCELLED ? 0 : RESERVATIONS_REJECT_NOT_CANCELLED;
    }
    return plan->row.core.status == RESERVATIONS_STATUS_ACTIVE ? 0 : RESERVATIONS_REJECT_NOT_ACTIVE;
}

uint8_t resv_change_event_problem(const resv_change_world *world, const resv_change_ask *ask, const resv_change_plan *plan) {
    const venue_calendar_entry *entry = venue_calendar_event(world->calendar, plan->event);
    if (entry == NULL || entry->core.brand == 0) return RESERVATIONS_REJECT_NO_EVENT;
    if (ask->request.kind == RESERVATIONS_KIND_BOOK && entry->core.end_utc <= ask->request.at_utc) {
        return RESERVATIONS_REJECT_EVENT_ENDED;
    }
    return 0;
}

uint8_t resv_change_table_problem(const resv_book *book, const resv_change_ask *ask, resv_change_plan *plan) {
    const resv_request *request = &ask->request;
    bool moves = request->kind == RESERVATIONS_KIND_UPDATE && (request->fields & RESERVATIONS_CHANGE_TABLE) != 0;
    bool booking = request->kind == RESERVATIONS_KIND_BOOK;
    const char *table = moves || booking ? request->table : plan->row.core.table;
    if (!moves && !booking && request->kind != RESERVATIONS_KIND_REINSTATE) return 0;
    if (!resv_table_taken(book, request->resv, plan->event, table)) return 0;
    memcpy(plan->table, table, sizeof plan->table);
    return RESERVATIONS_REJECT_TABLE_TAKEN;
}

static bool has_free_entry(const resv_book *book) {
    for (uint32_t index = 0; index < RESV_ENTRIES_CAP; index++) {
        if (book->entries[index].state == RESV_ENTRY_FREE) return true;
    }
    return false;
}

uint8_t resv_change_room_problem(const resv_book *book, const resv_change_ask *ask, resv_change_plan *plan) {
    const resv_entry *closed;
    plan->forget = 0;
    if (ask->request.kind == RESERVATIONS_KIND_BOOK && !resv_booking_room(book)) return RESERVATIONS_REJECT_FULL;
    if (book->last_change == UINT32_MAX) return RESERVATIONS_REJECT_CHANGES_FULL;
    plan->change = book->last_change + 1u;
    if (has_free_entry(book)) return 0;
    closed = resv_forgettable(book);
    if (closed == NULL || closed->request.change == 0) return RESERVATIONS_REJECT_CHANGES_FULL;
    plan->forget = closed->request.change;
    return 0;
}
