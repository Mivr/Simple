#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/view/argday/argday.h"
#include "lib/view/argtext/argtext.h"
#include "systems/venue/reservations/reservations_ask/src/reservations_ask_glue.h"

static const char *const reservations_ask_update_names[] = {"reservation_id", "table", "party_size", "arrival", "notes"};
static const char *const reservations_ask_cancel_names[] = {"reservation_id", "reason"};

static const args_keys reservations_ask_update_keys = {.names = reservations_ask_update_names, .count = 5,
                                                       .echo = ARGS_ECHO_SPACE_DASH, .before = "unknown argument ",
                                                       .after = ""};

static const args_keys reservations_ask_cancel_keys = {.names = reservations_ask_cancel_names, .count = 2,
                                                       .echo = ARGS_ECHO_SPACE_DASH, .before = "unknown argument ",
                                                       .after = ""};

static const args_field reservations_ask_reason_field = {.name = "reason", .missing = "reason: 1 to 128 bytes",
                                                         .wrong = "reason: 1 to 128 bytes", .bad = NULL, .low = 1,
                                                         .high = RESERVATIONS_REASON_MAX};

typedef struct reservations_ask_changed {
    args_rc table_given;
    args_rc notes_given;
    core_str_t table;
    core_str_t notes;
    reservations_ask_values values;
} reservations_ask_changed;

static void reservations_ask_update_args(const reservations_ask_run *run, uint8_t *identity,
                                         reservations_ask_changed *changed) {
    reservations_ask_values *values = &changed->values;
    (void)args_known(run->reader, &reservations_ask_update_keys);
    reservations_ask_reservation(run, identity);
    changed->table_given = argtext_bytes(run->reader, &reservations_ask_table_optional, &changed->table);
    values->party_given = args_i64(run->reader, &reservations_ask_party_field, &values->party);
    values->arrival_given = argday_arrival(run->reader, &reservations_ask_arrival_field, &values->arrival);
    changed->notes_given = argtext_bytes(run->reader, &reservations_ask_notes_field, &changed->notes);
    if (changed->table_given == ARGS_ABSENT && values->party_given == ARGS_ABSENT &&
        values->arrival_given == ARGS_ABSENT && changed->notes_given == ARGS_ABSENT) {
        args_fail(run->reader, "give at least one of table, party_size, arrival, notes");
    }
}

static void reservations_ask_fill_update(reservations_update *request, const reservations_ask_changed *changed) {
    if (changed->table_given == ARGS_GIVEN) {
        request->fields |= RESERVATIONS_CHANGE_TABLE;
        reservations_ask_table_into(request->table, changed->table);
    }
    if (changed->values.party_given == ARGS_GIVEN) {
        request->fields |= RESERVATIONS_CHANGE_PARTY;
        request->party = (uint8_t)changed->values.party;
    }
    if (changed->values.arrival_given == ARGS_GIVEN) {
        request->fields |= RESERVATIONS_CHANGE_ARRIVAL;
        request->arrival_min = changed->values.arrival;
    }
    if (changed->notes_given == ARGS_GIVEN) {
        request->fields |= RESERVATIONS_CHANGE_NOTES;
        request->notes_bytes = (uint16_t)changed->notes.len;
    }
}

static void reservations_ask_send_update(const reservations_ask_run *run, const uint8_t *identity,
                                         const reservations_ask_changed *changed) {
    reservations_update request = {.call = *run->call};
    unsigned char *tail = NULL;
    memcpy(request.reservation, identity, RESERVATIONS_ID_BYTES);
    reservations_ask_fill_update(&request, changed);
    tail = reservations_ask_emit_reservations_update(run->out, &request, request.notes_bytes);
    if (tail == NULL) return;
    if (request.notes_bytes > 0u) memcpy(tail, changed->notes.ptr, request.notes_bytes);
    ev_commit(run->out);
}

void reservations_ask_update(const reservations_ask_run *run) {
    uint8_t identity[RESERVATIONS_ID_BYTES] = {0};
    reservations_ask_changed changed = {.table_given = ARGS_ABSENT, .notes_given = ARGS_ABSENT};
    reservations_answered answered = {.outcome = RESERVATIONS_OUTCOME_REFUSED};
    uint8_t reason = 0;
    reservations_ask_update_args(run, identity, &changed);
    if (args_failing(run->reader)) {
        reservations_ask_refuse(run);
        return;
    }
    reason = reservations_ask_late_reason(&changed.values);
    if (reason != 0u) {
        memcpy(answered.reservation, identity, RESERVATIONS_ID_BYTES);
        reservations_ask_late_refusal(run, &answered, reason);
        return;
    }
    reservations_ask_send_update(run, identity, &changed);
}

void reservations_ask_cancel(const reservations_ask_run *run) {
    reservations_cancel request = {.call = *run->call};
    core_str_t reason = {NULL, 0};
    unsigned char *tail = NULL;
    (void)args_known(run->reader, &reservations_ask_cancel_keys);
    reservations_ask_reservation(run, request.reservation);
    (void)argtext_bytes(run->reader, &reservations_ask_reason_field, &reason);
    if (args_failing(run->reader)) {
        reservations_ask_refuse(run);
        return;
    }
    request.reason_bytes = (uint16_t)reason.len;
    tail = reservations_ask_emit_reservations_cancel(run->out, &request, request.reason_bytes);
    if (tail == NULL) return;
    memcpy(tail, reason.ptr, reason.len);
    ev_commit(run->out);
}

void reservations_ask_reinstate(const reservations_ask_run *run) {
    reservations_reinstate request = {.call = *run->call};
    (void)args_known(run->reader, &reservations_ask_get_keys);
    reservations_ask_reservation(run, request.reservation);
    if (args_failing(run->reader)) {
        reservations_ask_refuse(run);
        return;
    }
    (void)reservations_ask_emit_reservations_reinstate(run->out, &request);
}
