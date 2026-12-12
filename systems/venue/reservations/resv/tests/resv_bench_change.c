#include <string.h>

#include "systems/venue/reservations/resv/tests/resv_bench.h"

enum { PAYLOAD_BYTES = 2048 };

static _Alignas(8) unsigned char requested_buffer[PAYLOAD_BYTES];
static char fill_buffers[2][BENCH_TEXT_MAX + 1];
static unsigned fill_turn;
static resv_view_row view_row;

static resv_request request_of(unsigned resv, uint8_t kind, uint8_t fields) {
    resv_request request;
    memset(&request, 0, sizeof request);
    if (resv != 0) bench_id(request.resv, resv);
    request.at_utc = BENCH_NOW;
    request.person = BENCH_PERSON;
    request.kind = kind;
    request.fields = fields;
    return request;
}

resv_request bench_update(unsigned resv, uint8_t fields, const char *table, uint8_t party) {
    resv_request request = request_of(resv, RESERVATIONS_KIND_UPDATE, fields);
    if ((fields & RESERVATIONS_CHANGE_TABLE) != 0) resv_bench_table(request.table, table);
    if ((fields & RESERVATIONS_CHANGE_PARTY) != 0) request.party = party;
    return request;
}

resv_request bench_cancel(unsigned resv) {
    resv_request request = request_of(resv, RESERVATIONS_KIND_CANCEL, RESERVATIONS_CHANGE_STATUS);
    request.texts = RESERVATIONS_TEXT_BIT_REASON;
    return request;
}

resv_request bench_reinstate(unsigned resv) {
    return request_of(resv, RESERVATIONS_KIND_REINSTATE, RESERVATIONS_CHANGE_STATUS);
}

resv_request resv_bench_book_request(uint32_t event, const char *table, uint8_t party, uint8_t texts) {
    resv_request request = request_of(0, RESERVATIONS_KIND_BOOK, RESERVATIONS_CHANGE_FIELDS_ALL);
    bench_event_id(request.event, event);
    resv_bench_table(request.table, table);
    request.party = party;
    request.arrival_min = 1290;
    request.texts = texts;
    request.lang[0] = 'e';
    request.lang[1] = 'n';
    return request;
}

static uint32_t requested_tail(const bench_texts *texts, reservations_requested *made) {
    uint16_t *lengths[RESV_TEXT_FIELDS] = {&made->name_bytes, &made->phone_bytes, &made->email_bytes,
                                           &made->notes_bytes, &made->reason_bytes};
    uint32_t used = 0;
    for (size_t field = 0; field < RESV_TEXT_FIELDS; field++) {
        const char *text = texts == NULL ? NULL : texts->text[field];
        size_t length = text == NULL ? 0 : strlen(text);
        *lengths[field] = (uint16_t)length;
        if (length > 0) memcpy(requested_buffer + sizeof *made + used, text, length);
        used += (uint32_t)length;
    }
    return used;
}

static uint32_t requested_payload(const resv_request *request, const bench_texts *texts) {
    reservations_requested made;
    uint32_t used;
    memset(&made, 0, sizeof made);
    memcpy(made.resv, request->resv, sizeof made.resv);
    memcpy(made.event, request->event, sizeof made.event);
    memcpy(made.table, request->table, sizeof made.table);
    made.person = request->person;
    made.change = request->change;
    made.arrival_min = request->arrival_min;
    made.kind = request->kind;
    made.fields = request->fields;
    made.party = request->party;
    made.texts = request->texts;
    memcpy(made.lang, request->lang, sizeof made.lang);
    used = requested_tail(texts, &made);
    memcpy(requested_buffer, &made, sizeof made);
    return (uint32_t)sizeof made + used;
}

static int64_t requested_time(const resv_request *request, bool stored) {
    if (stored) return bench_time_us(BENCH_NOW);
    return request->at_utc == INT64_MIN ? INT64_MIN : bench_time_us(request->at_utc);
}

evtest_rc bench_fold_requested(const resv_request *request, const bench_texts *texts, bool stored) {
    uint32_t length = requested_payload(request, texts);
    int64_t time_us = requested_time(request, stored);
    evtest_rc folded = stored ? bench_fold_stored(RESERVATIONS_REQUESTED, requested_buffer, length)
                              : bench_fold_at(RESERVATIONS_REQUESTED, requested_buffer, length, time_us);
    if (folded != EVTEST_OK) return folded;
    return bench_wake_after(RESERVATIONS_REQUESTED, requested_buffer, length, time_us);
}

uint32_t bench_ask(const resv_request *request, const bench_texts *texts) {
    resv_request made = *request;
    made.change = resv_bench_book()->last_change + 1u;
    if (made.kind == RESERVATIONS_KIND_BOOK) bench_id(made.resv, BENCH_BOOKING_BASE + made.change);
    if (made.kind != RESERVATIONS_KIND_BOOK && resv_view(resv_bench_book(), made.resv, &view_row)) {
        memcpy(made.event, view_row.core.event, sizeof made.event);
    }
    return bench_fold_requested(&made, texts, false) == EVTEST_OK ? made.change : 0;
}

reservations_outcome resv_bench_result(uint32_t change, const char *reason) {
    reservations_outcome outcome;
    memset(&outcome, 0, sizeof outcome);
    outcome.change = change;
    if (reason != NULL) memcpy(outcome.reason, reason, strlen(reason) < sizeof outcome.reason ? strlen(reason) : 48);
    return outcome;
}

uint32_t bench_apply(uint32_t change) {
    reservations_outcome outcome = resv_bench_result(change, NULL);
    return bench_send(RESERVATIONS_APPLY, &outcome, sizeof outcome);
}

uint32_t bench_fail(uint32_t change, const char *reason) {
    reservations_outcome outcome = resv_bench_result(change, reason);
    return bench_send(RESERVATIONS_FAIL, &outcome, sizeof outcome);
}

uint32_t resv_bench_tick(void) {
    clock_tick tick = {.missed = 0, .reserved = 0};
    return bench_send(RESERVATIONS_CLOCK_TICK, &tick, sizeof tick);
}

const resv_record *bench_mirror(unsigned resv) {
    uint8_t identity[16];
    bench_id(identity, resv);
    for (size_t index = 0; index < RESV_RECORDS_CAP; index++) {
        const resv_record *record = &resv_bench_book()->records[index];
        if (record->flags != 0 && memcmp(record->core.reservation, identity, 16) == 0) return record;
    }
    return NULL;
}

const resv_view_row *resv_bench_view(uint32_t resv) {
    uint8_t identity[16];
    bench_id(identity, resv);
    if (!resv_view(resv_bench_book(), identity, &view_row)) memset(&view_row, 0, sizeof view_row);
    return &view_row;
}

core_str_t bench_text(unsigned resv, uint8_t field) {
    uint8_t identity[16];
    bench_id(identity, resv);
    return resv_view_text(resv_bench_book(), identity, field);
}

bool bench_str_is(core_str_t text, const char *expected) {
    size_t length = strlen(expected);
    return text.len == length && (length == 0 || memcmp(text.ptr, expected, length) == 0);
}

const char *resv_bench_fill(size_t count, char letter) {
    char *buffer = fill_buffers[fill_turn++ % 2];
    if (count > BENCH_TEXT_MAX) count = BENCH_TEXT_MAX;
    memset(buffer, letter, count);
    buffer[count] = '\0';
    return buffer;
}
