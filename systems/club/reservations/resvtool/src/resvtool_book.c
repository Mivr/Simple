#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/reservations/resvtool/src/resvtool_internal.h"

enum { BOOK_ARGS = 10 };

static const char *const k_book_args[BOOK_ARGS] = {"event_id", "date",  "table", "party_size", "arrival",
                                                   "guest_name", "phone", "email", "notes",      "language"};

static const char k_event_example[] = "6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f";

typedef struct {
    uint8_t event[CLUB_ID_BYTES];
    resvtool_text_arg_t table;
    resvtool_number_arg_t party;
    resvtool_number_arg_t arrival;
    resvtool_text_arg_t name;
    resvtool_text_arg_t phone;
    resvtool_text_arg_t email;
    resvtool_text_arg_t notes;
    char lang[2];
} book_args_t;

static bool event_by_id(const resvtool_run_t *run, const json_value_t *args, uint8_t event[CLUB_ID_BYTES]) {
    if (!resvtool_arg_uuid(run, args, "event_id", k_event_example, event)) return false;
    if (resvtool_known_event(cal_event(run->calendar, event))) return true;
    resvtool_fail(run, "event_id: no event with this id");
    return false;
}

static size_t known_events_on(const resvtool_run_t *run, int32_t night, const cal_entry_t **only) {
    const cal_entry_t **events = run->ctx->events;
    int64_t from_utc = eutime_night_start_utc(night, CLUB_UTC_OFFSET_S);
    int64_t to_utc = eutime_night_start_utc(night + 1, CLUB_UTC_OFFSET_S);
    size_t total = cal_events_between(run->calendar, from_utc, to_utc, events, RESVTOOL_EVENTS_CAP), at, known = 0;
    for (at = 0; at < total && at < RESVTOOL_EVENTS_CAP; at++) {
        if (!resvtool_known_event(events[at])) continue;
        *only = events[at];
        known++;
    }
    return known + (total > RESVTOOL_EVENTS_CAP ? total - RESVTOOL_EVENTS_CAP : 0);
}

static bool event_by_date(const resvtool_run_t *run, const json_value_t *args, uint8_t event[CLUB_ID_BYTES]) {
    const cal_entry_t *only = NULL;
    int32_t night;
    size_t known;
    if (!resvtool_arg_date(run, args, &night)) return false;
    known = known_events_on(run, night, &only);
    if (known == 1) {
        memcpy(event, only->core.id, CLUB_ID_BYTES);
        return true;
    }
    resvtool_put(run->text, "date: ");
    if (known == 0) resvtool_put(run->text, "no event on ");
    resvtool_put_day(run->text, night);
    if (known == 0) {
        resvtool_fail(run, "");
        return false;
    }
    resvtool_put(run->text, " has ");
    resvtool_put_number(run->text, known);
    resvtool_fail(run, " events; give event_id");
    return false;
}

static bool book_event(const resvtool_run_t *run, const json_value_t *args, uint8_t event[CLUB_ID_BYTES]) {
    bool by_id = resvtool_given(args, "event_id"), by_date = resvtool_given(args, "date");
    uint8_t ignored[CLUB_ID_BYTES];
    int32_t night;
    if (by_id && !resvtool_arg_uuid(run, args, "event_id", k_event_example, ignored)) return false;
    if (by_date && !resvtool_arg_date(run, args, &night)) return false;
    if (by_id && by_date) {
        resvtool_fail(run, "give event_id or date, not both");
        return false;
    }
    if (!by_id && !by_date) {
        resvtool_fail(run, "give event_id or date");
        return false;
    }
    return by_id ? event_by_id(run, args, event) : event_by_date(run, args, event);
}

static bool book_args(const resvtool_run_t *run, const json_value_t *args, book_args_t *got) {
    return resvtool_args_known(run, args, k_book_args, BOOK_ARGS) && book_event(run, args, got->event) &&
           resvtool_arg_text(run, args, &resvtool_table_rule, true, &got->table) &&
           resvtool_arg_party(run, args, true, &got->party) &&
           resvtool_arg_arrival(run, args, true, &got->arrival) &&
           resvtool_arg_text(run, args, &resvtool_name_rule, true, &got->name) &&
           resvtool_arg_text(run, args, &resvtool_phone_rule, false, &got->phone) &&
           resvtool_arg_text(run, args, &resvtool_email_rule, false, &got->email) &&
           resvtool_arg_text(run, args, &resvtool_notes_rule, false, &got->notes) &&
           resvtool_arg_language(run, args, got->lang);
}

static void add_text(resvtool_ask_t *ask, uint8_t field, core_str_t text) {
    if (text.len == 0) return;
    ask->request.texts |= (uint8_t)(1u << (field - 1u));
    ask->text[field - 1u] = text;
}

static void fill_booking(resvtool_ask_t *ask, const book_args_t *got) {
    resv_request_t *request = &ask->request;
    memset(ask, 0, sizeof *ask);
    request->kind = RESV_BOOK;
    request->fields = RESV_F_BOOK;
    memcpy(request->event, got->event, CLUB_ID_BYTES);
    memcpy(request->table, got->table.value.ptr, got->table.value.len);
    request->party = (uint8_t)got->party.value;
    request->arrival_min = (uint16_t)got->arrival.value;
    memcpy(request->lang, got->lang, sizeof request->lang);
    add_text(ask, RESV_TEXT_NAME, got->name.value);
    add_text(ask, RESV_TEXT_PHONE, got->phone.value);
    add_text(ask, RESV_TEXT_EMAIL, got->email.value);
    add_text(ask, RESV_TEXT_NOTES, got->notes.value);
}

bool resvtool_book_reservation(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    resvtool_run_t run;
    resvtool_ask_t ask;
    book_args_t got;
    if (!resvtool_start(ctx, text, is_error, &run)) return resvtool_finish(&run);
    if (!book_args(&run, args, &got) || !resvtool_values_allowed(&run, &got.party, &got.arrival)) {
        return resvtool_finish(&run);
    }
    fill_booking(&ask, &got);
    resvtool_ask_and_answer(&run, &ask);
    return resvtool_finish(&run);
}
