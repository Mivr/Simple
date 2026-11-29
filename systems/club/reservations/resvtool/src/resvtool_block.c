#include "systems/club/reservations/resvtool/src/resvtool_internal.h"

typedef struct {
    const char *label;
    uint8_t field;
} text_line_t;

enum { GUEST_LINES = 3 };

static const text_line_t k_guest_lines[GUEST_LINES] = {
    {"name: ", RESV_TEXT_NAME}, {"phone: ", RESV_TEXT_PHONE}, {"email: ", RESV_TEXT_EMAIL}};

void resvtool_put_event(const resvtool_run_t *run, const uint8_t event[CLUB_ID_BYTES]) {
    const cal_entry_t *entry = cal_event(run->calendar, event);
    core_str_t name;
    resvtool_put_uuid(run->text, event);
    if (!resvtool_known_event(entry)) {
        resvtool_put(run->text, " (not in the calendar)");
        return;
    }
    name = resvtool_padded_str(entry->name, CAL_TEXT);
    if (name.len > 0) {
        resvtool_put(run->text, " \"");
        resvtool_put_value(run->text, name);
        resvtool_put(run->text, "\"");
    }
    resvtool_put(run->text, ", starts ");
    resvtool_put_time(run->text, entry->core.start_utc);
}

static void put_text_line(const resvtool_run_t *run, const char *label, const uint8_t id[CLUB_ID_BYTES], uint8_t field) {
    resvtool_put(run->text, label);
    resvtool_put_value(run->text, resv_view_text(run->core, run->texts, id, field));
    resvtool_put(run->text, "\n");
}

static void put_moment_line(core_buf_t *text, const char *label, int64_t utc) {
    resvtool_put(text, label);
    if (utc > 0) {
        resvtool_put_time(text, utc);
    } else {
        resvtool_put(text, "-");
    }
    resvtool_put(text, "\n");
}

static void put_core_lines(const resvtool_run_t *run, const resv_view_t *view) {
    core_buf_t *text = run->text;
    resvtool_put(text, "event: ");
    resvtool_put_event(run, view->core.event);
    resvtool_put(text, "\ntable: ");
    resvtool_put_padded(text, view->core.table, RESV_TABLE_BYTES);
    resvtool_put(text, "\nparty: ");
    resvtool_put_number(text, view->core.party);
    resvtool_put(text, "\narrival: ");
    resvtool_put_arrival(text, view->core.arrival_min);
    resvtool_put(text, " local\nstatus: ");
    resvtool_put(text, resvtool_status_word(view->core.status));
    resvtool_put(text, "\n");
}

static void put_guest_lines(const resvtool_run_t *run, const resv_view_t *view) {
    size_t at;
    for (at = 0; at < GUEST_LINES; at++) {
        put_text_line(run, k_guest_lines[at].label, view->core.id, k_guest_lines[at].field);
    }
    resvtool_put(run->text, "language: ");
    resvtool_put_padded(run->text, view->core.lang, sizeof view->core.lang);
    resvtool_put(run->text, "\n");
    put_text_line(run, "notes: ", view->core.id, RESV_TEXT_NOTES);
}

static void put_cancelled_line(const resvtool_run_t *run, const resv_view_t *view) {
    resvtool_put(run->text, "cancelled: ");
    if (view->core.status != RESV_CANCELLED) {
        resvtool_put(run->text, "-\n");
        return;
    }
    if (view->cancelled_utc > 0) {
        resvtool_put_time(run->text, view->cancelled_utc);
    } else {
        resvtool_put(run->text, "time unknown");
    }
    resvtool_put(run->text, " (");
    resvtool_put_value(run->text, resv_view_text(run->core, run->texts, view->core.id, RESV_TEXT_REASON));
    resvtool_put(run->text, ")\n");
}

static void put_sync_lines(const resvtool_run_t *run, const resv_view_t *view) {
    resvtool_put(run->text, "waiting for the website: ");
    resvtool_put_fields(run->text, view->waiting_fields);
    resvtool_put(run->text, "\nchanged on the website: ");
    if (view->outside_fields == 0) {
        resvtool_put(run->text, "-\n");
        return;
    }
    resvtool_put_time(run->text, view->outside_utc);
    resvtool_put(run->text, " (");
    resvtool_put_fields(run->text, view->outside_fields);
    resvtool_put(run->text, ")\n");
}

bool resvtool_put_block(const resvtool_run_t *run, const uint8_t id[CLUB_ID_BYTES]) {
    resv_view_t view;
    if (!resv_view(run->core, id, &view)) return false;
    resvtool_put(run->text, "Reservation ");
    resvtool_put_uuid(run->text, id);
    resvtool_put(run->text, ": ");
    resvtool_put(run->text, resvtool_mark_word(view.mark));
    resvtool_put(run->text, ".\n");
    put_core_lines(run, &view);
    put_guest_lines(run, &view);
    put_moment_line(run->text, "created: ", view.core.created_utc);
    put_moment_line(run->text, "updated: ", view.core.updated_utc);
    put_cancelled_line(run, &view);
    put_sync_lines(run, &view);
    resvtool_put_history(run, id);
    return true;
}
