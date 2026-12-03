#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/view/argday/argday.h"
#include "lib/view/argtext/argtext.h"
#include "systems/venue/reservations/reservations_ask/src/reservations_ask_glue.h"

static const char *const reservations_ask_get_names[] = {"reservation_id"};

const args_keys reservations_ask_get_keys = {.names = reservations_ask_get_names, .count = 1,
                                             .echo = ARGS_ECHO_SPACE_DASH, .before = "unknown argument ", .after = ""};

static const char reservations_ask_uuid_text[] =
    "reservation_id: expected a UUID such as 2b7e1516-28ae-4d2a-9f15-88094f3c4a01";

static const char reservations_ask_event_text[] = "event_id: expected a UUID such as 6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f";

static const char reservations_ask_date_text[] = "date: expected YYYY-MM-DD";

static const args_field reservations_ask_reservation_field = {
    .name = "reservation_id", .missing = reservations_ask_uuid_text, .wrong = reservations_ask_uuid_text,
    .bad = NULL, .low = 0, .high = 0};

static const args_field reservations_ask_event_field = {.name = "event_id", .missing = NULL,
                                                        .wrong = reservations_ask_event_text, .bad = NULL, .low = 0,
                                                        .high = 0};

static const args_field reservations_ask_date_field = {.name = "date", .missing = NULL,
                                                       .wrong = reservations_ask_date_text, .bad = NULL, .low = 0,
                                                       .high = 0};

const args_field reservations_ask_party_field = {.name = "party_size", .missing = NULL,
                                                 .wrong = "party_size: an integer from 2 to 6", .bad = NULL,
                                                 .low = INT64_MIN, .high = INT64_MAX};

const args_field reservations_ask_arrival_field = {.name = "arrival", .missing = NULL,
                                                   .wrong = "arrival: expected HH:MM from 00:00 to 23:59", .bad = NULL,
                                                   .low = 0, .high = 0};

const args_field reservations_ask_notes_field = {.name = "notes", .missing = NULL, .wrong = "notes: at most 1024 bytes",
                                                 .bad = NULL, .low = 0, .high = RESERVATIONS_NOTES_MAX};

const args_field reservations_ask_table_optional = {.name = "table", .missing = NULL, .wrong = "table: 1 to 16 bytes",
                                                    .bad = NULL, .low = 1, .high = RESERVATIONS_TABLE_BYTES};

void reservations_ask_reservation(const reservations_ask_run *run, uint8_t identity[RESERVATIONS_ID_BYTES]) {
    resv_view_row row;
    if (argtext_uuid(run->reader, &reservations_ask_reservation_field, identity) != ARGS_GIVEN) return;
    if (!resv_view(run->book, identity, &row)) args_fail(run->reader, "reservation_id: no reservation with this id");
}

void reservations_ask_target_of(const reservations_ask_run *run, reservations_ask_target *target) {
    args_rc by_event = argtext_uuid(run->reader, &reservations_ask_event_field, target->event);
    args_rc by_night = argday_day_1970(run->reader, &reservations_ask_date_field, &target->night);
    if (by_event == ARGS_GIVEN && by_night == ARGS_GIVEN) args_fail(run->reader, "give event_id or date, not both");
    if (by_event == ARGS_ABSENT && by_night == ARGS_ABSENT) args_fail(run->reader, "give event_id or date");
    if (args_failing(run->reader)) return;
    target->target = by_event == ARGS_GIVEN ? RESERVATIONS_TARGET_EVENT : RESERVATIONS_TARGET_NIGHT;
}

uint8_t reservations_ask_late_reason(const reservations_ask_values *values) {
    bool party_outside = values->party < RESERVATIONS_PARTY_MIN || values->party > RESERVATIONS_PARTY_MAX;
    if (values->party_given == ARGS_GIVEN && party_outside) return RESERVATIONS_REJECT_BAD_PARTY;
    if (values->arrival_given == ARGS_GIVEN && values->arrival > RESERVATIONS_ARRIVAL_LOCAL_MAX) {
        return RESERVATIONS_REJECT_BAD_ARRIVAL;
    }
    return 0;
}

void reservations_ask_late_refusal(const reservations_ask_run *run, reservations_answered *answered, uint8_t reason) {
    answered->call = *run->call;
    answered->outcome = RESERVATIONS_OUTCOME_REFUSED;
    answered->reason = reason;
    reservations_ask_answer(answered, (core_str_t){NULL, 0}, run->out);
}

void reservations_ask_table_into(char table[RESERVATIONS_TABLE_BYTES], core_str_t text) {
    memset(table, 0, RESERVATIONS_TABLE_BYTES);
    if (text.ptr != NULL && text.len <= RESERVATIONS_TABLE_BYTES) memcpy(table, text.ptr, text.len);
}
