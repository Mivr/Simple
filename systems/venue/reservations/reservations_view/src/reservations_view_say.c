#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/reservations/reservations_view/src/reservations_view_glue.h"

typedef struct reservations_view_refusal {
    uint8_t reason;
    const char *line;
} reservations_view_refusal;

enum { REFUSAL_LINES = 9, TEXT_WORDS = 5 };

static const reservations_view_refusal reservations_view_refusals[REFUSAL_LINES] = {
    {RESERVATIONS_REJECT_NOT_ACTIVE, "the reservation is cancelled.\n"},
    {RESERVATIONS_REJECT_NOT_CANCELLED, "the reservation is not cancelled.\n"},
    {RESERVATIONS_REJECT_NO_EVENT, "the event is not in the calendar.\n"},
    {RESERVATIONS_REJECT_EVENT_ENDED, "the event has ended.\n"},
    {RESERVATIONS_REJECT_FULL, "the reservation store is full.\n"},
    {RESERVATIONS_REJECT_CHANGES_FULL, "too many changes are waiting for the website.\n"},
    {RESERVATIONS_REJECT_TEXTS_FULL, "no room left for texts.\n"},
    {RESERVATIONS_REJECT_BAD_TABLE, "the table id is not valid.\n"},
    {RESERVATIONS_REJECT_BAD_ARRIVAL, "arrival must be between 00:00 and 23:59.\n"},
};

static const char *const reservations_view_text_words[TEXT_WORDS] = {"guest name", "phone", "email", "notes", "reason"};

void reservations_view_fill_bad_arguments(rows *builder, const void *subject) {
    const reservations_view_subject *view_subject = subject;
    rows_begin(builder, RESERVATIONS_VIEW_SHAPE_TEXT);
    rows_text(builder, RESERVATIONS_VIEW_KEY_TEXT, view_subject->text);
    rows_literal(builder, "\n");
}

void reservations_view_fill_broken(rows *builder, const void *subject) {
    const reservations_view_subject *view_subject = subject;
    rows_begin(builder, RESERVATIONS_VIEW_SHAPE_TEXT);
    if (view_subject->answered->call.ticket.tool <= RESERVATIONS_TOOL_GET) {
        rows_literal(builder, "the reservations are not available\n");
    } else {
        rows_literal(builder, "the change could not be recorded\n");
    }
}

void reservations_view_fill_requested(rows *builder, const void *subject) {
    const reservations_view_subject *view_subject = subject;
    rows_begin(builder, RESERVATIONS_VIEW_SHAPE_HEAD);
    rows_literal(builder, "Requested; not yet on the website.\n");
    (void)reservations_view_put_block(builder, view_subject, view_subject->answered->reservation);
}

static void reservations_view_put_table_taken(rows *builder, const reservations_view_subject *subject) {
    const reservations_answered *event = subject->answered;
    resv_view_row row;
    const char *table = event->table;
    if (table[0] == '\0' && resv_view(subject->book, event->reservation, &row)) table = row.core.table;
    rows_literal(builder, "Refused: table ");
    reservations_view_put_padded(builder, RESERVATIONS_VIEW_KEY_TABLE, table, RESERVATIONS_TABLE_BYTES);
    rows_literal(builder, " is taken at this event.\n");
}

static void reservations_view_put_unknown(rows *builder, const reservations_view_subject *subject) {
    resv_view_row row;
    bool not_booked = resv_view(subject->book, subject->answered->reservation, &row) && row.core.status == RESV_NOT_BOOKED;
    rows_literal(builder, not_booked ? "Refused: the reservation is not booked.\n" : "Refused: no such reservation.\n");
}

static void reservations_view_put_text_failure(rows *builder, const reservations_answered *event) {
    rows_literal(builder, "Refused: the ");
    rows_literal(builder, reservations_view_text_words[event->field - 1u]);
    rows_literal(builder, " could not be stored (code ");
    rows_unsigned(builder, RESERVATIONS_VIEW_KEY_CODE, event->reason);
    rows_literal(builder, "); the change will not be sent.\n");
}

static bool reservations_view_put_special(rows *builder, const reservations_view_subject *subject) {
    const reservations_answered *event = subject->answered;
    bool text_reason = event->reason == RESERVATIONS_REJECT_TEXTS_FULL || event->reason == RESERVATIONS_REJECT_BAD_TEXT;
    if (event->reason == RESERVATIONS_REJECT_TABLE_TAKEN) {
        reservations_view_put_table_taken(builder, subject);
    } else if (event->reason == RESERVATIONS_REJECT_UNKNOWN) {
        reservations_view_put_unknown(builder, subject);
    } else if (event->reason == RESERVATIONS_REJECT_BAD_PARTY) {
        rows_literal(builder, "Refused: party size must be 2 to 6.\n");
    } else if (text_reason && event->field >= RESERVATIONS_FIELD_NAME && event->field <= RESERVATIONS_FIELD_REASON) {
        reservations_view_put_text_failure(builder, event);
    } else {
        return false;
    }
    return true;
}

static void reservations_view_put_refusal(rows *builder, const reservations_view_subject *subject) {
    if (reservations_view_put_special(builder, subject)) return;
    for (size_t index = 0; index < REFUSAL_LINES; index++) {
        if (reservations_view_refusals[index].reason != subject->answered->reason) continue;
        rows_literal(builder, "Refused: ");
        rows_literal(builder, reservations_view_refusals[index].line);
        return;
    }
    rows_literal(builder, "Refused: the change is not valid (code ");
    rows_unsigned(builder, RESERVATIONS_VIEW_KEY_CODE, subject->answered->reason);
    rows_literal(builder, ").\n");
}

void reservations_view_fill_refused(rows *builder, const void *subject) {
    const reservations_view_subject *view_subject = subject;
    rows_begin(builder, RESERVATIONS_VIEW_SHAPE_HEAD);
    reservations_view_put_refusal(builder, view_subject);
    if (view_subject->answered->call.ticket.tool != RESERVATIONS_TOOL_BOOK) {
        (void)reservations_view_put_block(builder, view_subject, view_subject->answered->reservation);
    }
}
