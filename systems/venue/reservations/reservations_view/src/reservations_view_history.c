#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/reservations/reservations_view/src/reservations_view_glue.h"

static void reservations_view_put_kind(rows *builder, const resv_request *request) {
    if (request->kind == RESERVATIONS_KIND_UPDATE) {
        rows_literal(builder, "update ");
        reservations_view_put_fields(builder, request->fields);
    } else if (request->kind == RESERVATIONS_KIND_CANCEL) {
        rows_literal(builder, "cancel");
    } else if (request->kind == RESERVATIONS_KIND_REINSTATE) {
        rows_literal(builder, "reinstate");
    } else {
        rows_literal(builder, "book");
    }
}

static void reservations_view_put_state(rows *builder, const resv_entry *entry) {
    if (entry->state == RESV_ENTRY_WAITING) {
        rows_literal(builder, "waiting");
    } else if (entry->state == RESV_ENTRY_APPLIED) {
        rows_literal(builder, "applied");
    } else {
        rows_literal(builder, "failed: ");
        reservations_view_put_padded(builder, RESERVATIONS_VIEW_KEY_REASON, entry->reason, sizeof entry->reason);
    }
}

static void reservations_view_put_change(rows *builder, const reservations_view_subject *subject, const resv_entry *entry) {
    rows_begin(builder, RESERVATIONS_VIEW_SHAPE_LINE);
    rows_literal(builder, "change ");
    rows_unsigned(builder, RESERVATIONS_VIEW_KEY_CHANGE, entry->request.change);
    rows_literal(builder, " | ");
    reservations_view_put_time(builder, RESERVATIONS_VIEW_KEY_TIME, entry->request.at_utc);
    rows_literal(builder, " | ");
    reservations_view_put_person(builder, subject->people, entry->request.person);
    rows_literal(builder, " | ");
    reservations_view_put_kind(builder, &entry->request);
    rows_literal(builder, " | ");
    reservations_view_put_state(builder, entry);
    rows_literal(builder, "\n");
}

void reservations_view_put_history(rows *builder, const reservations_view_subject *subject, const uint8_t identity[16]) {
    const resv_entry **history = subject->scratch->history;
    size_t total = resv_history(subject->book, identity, history, RESV_ENTRIES_CAP);
    size_t first = 0;
    if (total > RESV_ENTRIES_CAP) total = RESV_ENTRIES_CAP;
    rows_literal(builder, "history: ");
    if (total == 0) {
        rows_literal(builder, "none\n");
        return;
    }
    words_put_count(builder, RESERVATIONS_VIEW_KEY_COUNT, total, &(words_noun){"change", "changes"});
    rows_literal(builder, "\n");
    if (total > RESERVATIONS_VIEW_HISTORY_CAP) {
        first = total - RESERVATIONS_VIEW_HISTORY_CAP;
        rows_unsigned(builder, RESERVATIONS_VIEW_KEY_COUNT, first);
        rows_literal(builder, " older not shown.\n");
    }
    for (size_t index = first; index < total; index++) reservations_view_put_change(builder, subject, history[index]);
}
