#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/shared/outside_venue/tests/outside_venue_bench.h"

static _Alignas(8) unsigned char fact_payload[BENCH_PAYLOAD_BYTES];

static bool fold(uint16_t kind, const void *bytes, uint32_t length) {
    return outside_venue_bench_fold(kind, bytes, length, true) == EVTEST_OK;
}

calendar_event_set outside_venue_bench_core(unsigned number, int64_t start, int64_t end, uint8_t brand) {
    calendar_event_set core = {.start_utc = start, .end_utc = end, .brand = brand, .status = 1, .kind = 1};
    outside_venue_bench_id(core.event_id, number);
    return core;
}

bool outside_venue_bench_event_set(const calendar_event_set *core) {
    return fold(OUTSIDE_FOREIGN_CALENDAR_EVENT_SET, core, sizeof *core);
}

bool outside_venue_bench_event(unsigned number, int64_t start, int64_t end) {
    calendar_event_set core = outside_venue_bench_core(number, start, end, 1);
    return outside_venue_bench_event_set(&core);
}

bool outside_venue_bench_text(uint16_t kind, unsigned number, const char *text) {
    calendar_put_name head = {.text_bytes = (uint16_t)strlen(text)};
    outside_venue_bench_id(head.event_id, number);
    memcpy(fact_payload, &head, sizeof head);
    memcpy(fact_payload + sizeof head, text, head.text_bytes);
    return fold(kind, fact_payload, (uint32_t)sizeof head + head.text_bytes);
}

bool outside_venue_bench_remove_event(unsigned number) {
    calendar_drop_event gone;
    outside_venue_bench_id(gone.event_id, number);
    return fold(OUTSIDE_FOREIGN_CALENDAR_EVENT_REMOVED, &gone, sizeof gone);
}

bool outside_venue_bench_link(unsigned event, unsigned series) {
    calendar_put_event_series link;
    outside_venue_bench_id(link.event_id, event);
    outside_venue_bench_series_id(link.series_id, series);
    return fold(OUTSIDE_FOREIGN_CALENDAR_EVENT_SERIES_SET, &link, sizeof link);
}

bool outside_venue_bench_series(unsigned number, const char *name) {
    calendar_put_series head = {.name_bytes = (uint16_t)strlen(name)};
    outside_venue_bench_series_id(head.series_id, number);
    memcpy(fact_payload, &head, sizeof head);
    memcpy(fact_payload + sizeof head, name, head.name_bytes);
    return fold(OUTSIDE_FOREIGN_CALENDAR_SERIES_SET, fact_payload, (uint32_t)sizeof head + head.name_bytes);
}

bool outside_venue_bench_drop_series(unsigned number) {
    calendar_drop_series gone;
    outside_venue_bench_series_id(gone.series_id, number);
    return fold(OUTSIDE_FOREIGN_CALENDAR_SERIES_REMOVED, &gone, sizeof gone);
}

const outside_venue_event *outside_venue_bench_entry(unsigned number) {
    uint8_t identity[OUTSIDE_VENUE_ID_BYTES];
    outside_venue_bench_id(identity, number);
    return outside_venue_event_of(outside_venue_bench_state(), identity);
}

reservations_core outside_venue_bench_record(unsigned number, unsigned event, const char *table) {
    reservations_core core = {.created_utc = BENCH_NOW, .updated_utc = BENCH_NOW, .arrival_min = 1320, .party = 4,
                              .status = RESERVATIONS_STATUS_ACTIVE};
    outside_venue_bench_resv_id(core.reservation, number);
    outside_venue_bench_id(core.event, event);
    memcpy(core.table, table, strlen(table) < sizeof core.table ? strlen(table) : sizeof core.table);
    memcpy(core.lang, "en", 2);
    return core;
}

bool outside_venue_bench_set(const reservations_core *core) {
    return fold(OUTSIDE_FOREIGN_RESERVATIONS_SET, core, sizeof *core);
}

bool outside_venue_bench_seed(unsigned number, const char *table) {
    reservations_core core = outside_venue_bench_record(number, 1, table);
    return outside_venue_bench_set(&core);
}

bool outside_venue_bench_removed(unsigned number) {
    reservations_removal gone;
    outside_venue_bench_resv_id(gone.reservation, number);
    return fold(OUTSIDE_FOREIGN_RESERVATIONS_REMOVED, &gone, sizeof gone);
}

reservations_requested outside_venue_bench_request(unsigned resv, uint32_t change, uint8_t kind, uint8_t fields) {
    reservations_requested request = {.change = change, .kind = kind, .fields = fields, .person = 1, .party = 4,
                                      .arrival_min = 1320};
    outside_venue_bench_resv_id(request.resv, resv);
    outside_venue_bench_id(request.event, 1);
    memcpy(request.table, "booth-1", 7);
    memcpy(request.lang, "en", 2);
    return request;
}

uint32_t outside_venue_bench_pack_request(reservations_requested *fixed, const outside_venue_bench_texts *texts,
                                          unsigned char *payload) {
    uint16_t *lengths[OUTSIDE_VENUE_TEXT_FIELDS] = {&fixed->name_bytes, &fixed->phone_bytes, &fixed->email_bytes,
                                                     &fixed->notes_bytes, &fixed->reason_bytes};
    uint32_t length = sizeof *fixed;
    for (unsigned field = 0; field < OUTSIDE_VENUE_TEXT_FIELDS; field++) {
        const char *text = texts == NULL ? NULL : texts->text[field];
        *lengths[field] = (uint16_t)(text == NULL ? 0 : strlen(text));
        if (*lengths[field] > 0) memcpy(payload + length, text, *lengths[field]);
        length += *lengths[field];
    }
    memcpy(payload, fixed, sizeof *fixed);
    return length;
}

bool outside_venue_bench_requested(reservations_requested *fixed, const outside_venue_bench_texts *texts) {
    uint32_t length = outside_venue_bench_pack_request(fixed, texts, fact_payload);
    return fold(OUTSIDE_FOREIGN_RESERVATIONS_REQUESTED, fact_payload, length);
}

bool outside_venue_bench_outcome(uint16_t kind, uint32_t change, uint8_t applies, const char *reason) {
    reservations_outcome outcome = {.change = change, .applies = applies};
    memcpy(outcome.reason, reason, strlen(reason) < sizeof outcome.reason ? strlen(reason) : sizeof outcome.reason);
    return fold(kind, &outcome, sizeof outcome);
}

bool outside_venue_bench_forgotten(uint32_t change) {
    reservations_forgotten forgotten = {.change = change};
    return fold(OUTSIDE_FOREIGN_RESERVATIONS_CHANGE_FORGOTTEN, &forgotten, sizeof forgotten);
}

const outside_venue_record *outside_venue_bench_mirror(unsigned number) {
    uint8_t identity[OUTSIDE_VENUE_ID_BYTES];
    outside_venue_bench_resv_id(identity, number);
    return outside_venue_record_of(outside_venue_bench_state(), identity);
}
