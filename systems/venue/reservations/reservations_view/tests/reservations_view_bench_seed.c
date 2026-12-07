#include <string.h>

#include "systems/venue/reservations/reservations_view/tests/reservations_view_bench.h"

enum { PAYLOAD_BYTES = 2048 };

static _Alignas(8) unsigned char payload[PAYLOAD_BYTES];

view_bench_row view_bench_row_of(unsigned resv, unsigned event, const char *table, uint16_t arrival) {
    view_bench_row row;
    memset(&row, 0, sizeof row);
    row.resv = resv;
    row.event = event;
    row.table = table;
    row.party = 2;
    row.arrival = arrival;
    row.status = RESERVATIONS_STATUS_ACTIVE;
    row.updated_utc = VB_CREATED;
    row.lang = "en";
    return row;
}

view_bench_row view_bench_ana(void) {
    view_bench_row row = view_bench_row_of(1, VB_WINTER, "booth-1", 1290);
    row.party = 4;
    row.text[0] = "Ana Example";
    row.text[1] = "+000 000 0101";
    row.text[2] = "ana@example.com";
    row.text[3] = "Window seat if possible.";
    return row;
}

view_bench_row view_bench_ben(void) {
    view_bench_row row = view_bench_row_of(2, VB_WINTER, "terrace-3", 1320);
    row.party = 2;
    row.text[0] = "Ben Sample";
    row.text[2] = "ben@example.com";
    return row;
}

static uint8_t text_bits(const char *const *text) {
    uint8_t bits = 0;
    for (size_t field = 0; field < RESV_TEXT_FIELDS; field++) {
        if (text[field] != NULL && text[field][0] != '\0') bits |= (uint8_t)(1u << field);
    }
    return bits;
}

static uint32_t place_texts(unsigned char *tail, uint16_t *lengths[RESV_TEXT_FIELDS], const char *const *text) {
    uint32_t used = 0;
    for (size_t field = 0; field < RESV_TEXT_FIELDS; field++) {
        size_t length = text[field] == NULL ? 0 : strlen(text[field]);
        *lengths[field] = (uint16_t)length;
        if (length > 0) memcpy(tail + used, text[field], length);
        used += (uint32_t)length;
    }
    return used;
}

static reservations_core core_of(const view_bench_row *row) {
    reservations_core core;
    memset(&core, 0, sizeof core);
    view_bench_resv_id(core.reservation, row->resv);
    view_bench_event_id(core.event, row->event);
    memcpy(core.table, row->table, strlen(row->table) < sizeof core.table ? strlen(row->table) : sizeof core.table);
    core.created_utc = VB_CREATED;
    core.updated_utc = row->updated_utc;
    core.arrival_min = row->arrival;
    core.party = row->party;
    core.status = row->status;
    memcpy(core.lang, row->lang, sizeof core.lang);
    core.texts = text_bits(row->text);
    return core;
}

bool view_bench_put(const view_bench_row *row) {
    reservations_core core = core_of(row);
    uint16_t *lengths[RESV_TEXT_FIELDS] = {&core.name_bytes, &core.phone_bytes, &core.email_bytes, &core.notes_bytes,
                                           &core.reason_bytes};
    uint32_t used = place_texts(payload + sizeof core, lengths, row->text);
    reservations_cancelled cancelled;
    memcpy(payload, &core, sizeof core);
    if (view_bench_fold(RESERVATIONS_SET, payload, (uint32_t)sizeof core + used, VB_NOW) != EVTEST_OK) return false;
    if (row->cancelled_utc <= 0) return true;
    memcpy(cancelled.reservation, core.reservation, 16);
    cancelled.cancelled_utc = row->cancelled_utc;
    return view_bench_fold(RESERVATIONS_CANCELLED_AT, &cancelled, sizeof cancelled, VB_NOW) == EVTEST_OK;
}

bool view_bench_outside(unsigned resv, int64_t updated_utc, uint8_t fields) {
    reservations_outside outside;
    memset(&outside, 0, sizeof outside);
    view_bench_resv_id(outside.reservation, resv);
    outside.updated_utc = updated_utc;
    outside.fields = fields;
    return view_bench_fold(RESERVATIONS_CHANGED_OUTSIDE, &outside, sizeof outside, VB_NOW) == EVTEST_OK;
}

view_bench_change view_bench_change_of(unsigned resv, uint8_t kind, uint8_t fields, uint32_t person) {
    view_bench_change change;
    memset(&change, 0, sizeof change);
    change.resv = resv;
    change.kind = kind;
    change.fields = fields;
    change.person = person;
    change.at_utc = VB_NOW;
    change.event = VB_WINTER;
    return change;
}

static void fill_requested(reservations_requested *made, const view_bench_change *change, uint32_t number) {
    memset(made, 0, sizeof *made);
    view_bench_resv_id(made->resv, change->resv);
    view_bench_event_id(made->event, change->event);
    if (change->table != NULL) memcpy(made->table, change->table, strlen(change->table));
    made->person = change->person;
    made->change = number;
    made->arrival_min = change->arrival;
    made->kind = change->kind;
    made->fields = change->fields;
    made->party = change->party;
    made->texts = text_bits(change->text);
    memcpy(made->lang, change->lang == NULL ? "en" : change->lang, 2);
}

uint32_t view_bench_request(const view_bench_change *change) {
    reservations_requested made;
    uint16_t *lengths[RESV_TEXT_FIELDS] = {&made.name_bytes, &made.phone_bytes, &made.email_bytes, &made.notes_bytes,
                                           &made.reason_bytes};
    uint32_t number = view_bench_book()->last_change + 1u;
    uint32_t used;
    fill_requested(&made, change, number);
    used = place_texts(payload + sizeof made, lengths, change->text);
    memcpy(payload, &made, sizeof made);
    if (view_bench_fold(RESERVATIONS_REQUESTED, payload, (uint32_t)sizeof made + used, change->at_utc) != EVTEST_OK) return 0;
    return number;
}

static bool settle(uint16_t kind, uint32_t change, const char *reason) {
    const resv_entry *entry = resv_entry_of(view_bench_book(), change);
    reservations_outcome outcome;
    memset(&outcome, 0, sizeof outcome);
    outcome.change = change;
    if (entry != NULL) {
        outcome.kind = entry->request.kind;
        outcome.fields = entry->request.fields;
        outcome.texts = entry->request.texts;
        memcpy(outcome.resv, entry->request.resv, sizeof outcome.resv);
    }
    if (reason != NULL) memcpy(outcome.reason, reason, strlen(reason) < sizeof outcome.reason ? strlen(reason) : sizeof outcome.reason);
    outcome.applies = kind == RESERVATIONS_APPLIED ? 1 : 0;
    return view_bench_fold(kind, &outcome, sizeof outcome, VB_NOW) == EVTEST_OK;
}

bool view_bench_apply(uint32_t change) {
    return settle(RESERVATIONS_APPLIED, change, NULL);
}

bool view_bench_fail(uint32_t change, const char *reason) {
    return settle(RESERVATIONS_FAILED, change, reason);
}

reservations_answered view_bench_list_event(unsigned event, bool with_cancelled, uint32_t offset) {
    reservations_answered answered = reserve_view_bench_answered(RESERVATIONS_TOOL_LIST, RESERVATIONS_OUTCOME_READ, 0);
    view_bench_event_id(answered.event, event);
    answered.target = RESERVATIONS_TARGET_EVENT;
    answered.include_cancelled = with_cancelled ? 1 : 0;
    answered.offset = offset;
    return answered;
}

reservations_answered view_bench_list_night(int32_t night, uint32_t offset) {
    reservations_answered answered = reserve_view_bench_answered(RESERVATIONS_TOOL_LIST, RESERVATIONS_OUTCOME_READ, 0);
    answered.target = RESERVATIONS_TARGET_NIGHT;
    answered.night = night;
    answered.offset = offset;
    return answered;
}

reservations_answered view_bench_requested(uint16_t tool, unsigned resv, uint32_t change) {
    reservations_answered answered = reserve_view_bench_answered(tool, RESERVATIONS_OUTCOME_REQUESTED, resv);
    answered.change = change;
    return answered;
}

reservations_answered view_bench_refused(uint16_t tool, unsigned resv, uint8_t reason) {
    reservations_answered answered = reserve_view_bench_answered(tool, RESERVATIONS_OUTCOME_REFUSED, resv);
    answered.reason = reason;
    return answered;
}

bool view_bench_ok_as(const reservations_answered *answered, const char *expected) {
    view_bench_reply reply = {.is_error = false, .text = expected};
    return reserve_view_bench_reply_is(answered, "", &reply);
}

bool reserve_view_bench_seed_pair(void) {
    view_bench_row ana = view_bench_ana();
    view_bench_row ben = view_bench_ben();
    return reserve_view_bench_standard() && view_bench_put(&ana) && view_bench_put(&ben);
}
