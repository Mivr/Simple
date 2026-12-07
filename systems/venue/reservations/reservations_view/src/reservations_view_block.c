#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/reservations/reservations_view/src/reservations_view_glue.h"

typedef struct reservations_view_text_line {
    const char *label;
    uint8_t field;
    uint8_t key;
} reservations_view_text_line;

enum { GUEST_LINES = 3 };

static const reservations_view_text_line reservations_view_guest_lines[GUEST_LINES] = {
    {"name: ", RESERVATIONS_FIELD_NAME, RESERVATIONS_VIEW_KEY_NAME},
    {"phone: ", RESERVATIONS_FIELD_PHONE, RESERVATIONS_VIEW_KEY_PHONE},
    {"email: ", RESERVATIONS_FIELD_EMAIL, RESERVATIONS_VIEW_KEY_EMAIL},
};

static void reservations_view_text_of(rows *builder, const reservations_view_subject *subject, const uint8_t identity[16],
                                      const reservations_view_text_line *line) {
    rows_literal(builder, line->label);
    reservations_view_put_value(builder, line->key, resv_view_text(subject->book, identity, line->field));
    rows_literal(builder, "\n");
}

static void reservations_view_core_lines(rows *builder, const reservations_view_subject *subject, const resv_view_row *row) {
    rows_literal(builder, "event: ");
    reservations_view_put_event(builder, subject, row->core.event);
    rows_literal(builder, "\ntable: ");
    reservations_view_put_padded(builder, RESERVATIONS_VIEW_KEY_TABLE, row->core.table, RESERVATIONS_TABLE_BYTES);
    rows_literal(builder, "\nparty: ");
    rows_unsigned(builder, RESERVATIONS_VIEW_KEY_PARTY, row->core.party);
    rows_literal(builder, "\narrival: ");
    reservations_view_put_arrival(builder, row->core.arrival_min);
    rows_literal(builder, " local\nstatus: ");
    rows_literal(builder, reservations_view_status_word(row->core.status));
    rows_literal(builder, "\n");
}

static void reservations_view_guest_block(rows *builder, const reservations_view_subject *subject, const resv_view_row *row) {
    const reservations_view_text_line notes = {"notes: ", RESERVATIONS_FIELD_NOTES, RESERVATIONS_VIEW_KEY_NOTES};
    for (size_t index = 0; index < GUEST_LINES; index++) {
        reservations_view_text_of(builder, subject, row->core.reservation, &reservations_view_guest_lines[index]);
    }
    rows_literal(builder, "language: ");
    reservations_view_put_padded(builder, RESERVATIONS_VIEW_KEY_LANGUAGE, row->core.lang, sizeof row->core.lang);
    rows_literal(builder, "\n");
    reservations_view_text_of(builder, subject, row->core.reservation, &notes);
}

static void reservations_view_moment(rows *builder, const char *label, int64_t utc) {
    rows_literal(builder, label);
    if (utc > 0) {
        reservations_view_put_time(builder, RESERVATIONS_VIEW_KEY_TIME, utc);
    } else {
        rows_literal(builder, "-");
    }
    rows_literal(builder, "\n");
}

static void reservations_view_cancelled(rows *builder, const reservations_view_subject *subject, const resv_view_row *row) {
    rows_literal(builder, "cancelled: ");
    if (row->core.status != RESERVATIONS_STATUS_CANCELLED) {
        rows_literal(builder, "-\n");
        return;
    }
    if (row->cancelled_utc > 0) {
        reservations_view_put_time(builder, RESERVATIONS_VIEW_KEY_TIME, row->cancelled_utc);
    } else {
        rows_literal(builder, "time unknown");
    }
    rows_literal(builder, " (");
    reservations_view_put_value(builder, RESERVATIONS_VIEW_KEY_REASON,
                                resv_view_text(subject->book, row->core.reservation, RESERVATIONS_FIELD_REASON));
    rows_literal(builder, ")\n");
}

static void reservations_view_sync(rows *builder, const resv_view_row *row) {
    rows_literal(builder, "waiting for the website: ");
    reservations_view_put_fields(builder, row->waiting_fields);
    rows_literal(builder, "\nchanged on the website: ");
    if (row->outside_fields == 0) {
        rows_literal(builder, "-\n");
        return;
    }
    reservations_view_put_time(builder, RESERVATIONS_VIEW_KEY_TIME, row->outside_utc);
    rows_literal(builder, " (");
    reservations_view_put_fields(builder, row->outside_fields);
    rows_literal(builder, ")\n");
}

bool reservations_view_put_block(rows *builder, const reservations_view_subject *subject, const uint8_t identity[16]) {
    resv_view_row row;
    if (!resv_view(subject->book, identity, &row)) return false;
    rows_begin(builder, RESERVATIONS_VIEW_SHAPE_FIELD);
    rows_literal(builder, "Reservation ");
    words_put_uuid(builder, RESERVATIONS_VIEW_KEY_RESERVATION, identity);
    rows_literal(builder, ": ");
    rows_literal(builder, reservations_view_mark_word(row.mark));
    rows_literal(builder, ".\n");
    reservations_view_core_lines(builder, subject, &row);
    reservations_view_guest_block(builder, subject, &row);
    reservations_view_moment(builder, "created: ", row.core.created_utc);
    reservations_view_moment(builder, "updated: ", row.core.updated_utc);
    reservations_view_cancelled(builder, subject, &row);
    reservations_view_sync(builder, &row);
    reservations_view_put_history(builder, subject, identity);
    return true;
}
