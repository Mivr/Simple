#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/d1/d1_sync/tests/d1_sync_bench.h"

enum { FACT_BYTES = 2048 };

static _Alignas(8) unsigned char fact_payload[FACT_BYTES];

static bool folded(uint16_t kind, const void *bytes, uint32_t length) {
    return d1_sync_bench_fold(kind, bytes, length, false) == EVTEST_OK;
}

bool bench_mirror_core(const reservations_core *core) {
    return folded(OUTSIDE_FOREIGN_RESERVATIONS_SET, core, sizeof *core);
}

bool d1_sync_bench_mirror(uint8_t tag, int64_t updated_utc, uint8_t party) {
    reservations_core core = {.created_utc = updated_utc, .updated_utc = updated_utc, .arrival_min = BENCH_ARRIVAL,
                              .party = party, .status = RESERVATIONS_STATUS_ACTIVE};
    d1_sync_bench_id(tag, core.reservation);
    d1_sync_bench_id(BENCH_EVENT_TAG, core.event);
    core.table[0] = 'T';
    core.table[1] = (char)('A' + (char)(tag % 26u));
    memcpy(core.lang, "en", 2);
    return bench_mirror_core(&core);
}

bool d1_sync_bench_dropped(uint8_t tag) {
    reservations_removal gone;
    d1_sync_bench_id(tag, gone.reservation);
    return folded(OUTSIDE_FOREIGN_RESERVATIONS_REMOVED, &gone, sizeof gone);
}

static reservations_requested request_of(uint8_t tag, uint32_t change) {
    reservations_requested request;
    memset(&request, 0, sizeof request);
    d1_sync_bench_id(tag, request.resv);
    d1_sync_bench_id(BENCH_EVENT_TAG, request.event);
    request.change = change;
    request.person = 1;
    request.kind = RESERVATIONS_KIND_UPDATE;
    request.arrival_min = BENCH_ARRIVAL;
    memcpy(request.lang, "en", 2);
    return request;
}

bool bench_request_party(uint8_t tag, uint32_t change, uint8_t party) {
    reservations_requested request = request_of(tag, change);
    request.fields = RESERVATIONS_CHANGE_PARTY;
    request.party = party;
    return folded(OUTSIDE_FOREIGN_RESERVATIONS_REQUESTED, &request, sizeof request);
}

bool bench_request_notes(uint8_t tag, uint32_t change, const char *notes) {
    reservations_requested request = request_of(tag, change);
    uint32_t length = (uint32_t)strlen(notes);
    request.fields = RESERVATIONS_CHANGE_NOTES;
    request.texts = RESERVATIONS_TEXT_BIT_NOTES;
    request.notes_bytes = (uint16_t)length;
    memcpy(fact_payload, &request, sizeof request);
    memcpy(fact_payload + sizeof request, notes, length);
    return folded(OUTSIDE_FOREIGN_RESERVATIONS_REQUESTED, fact_payload, (uint32_t)sizeof request + length);
}

bool bench_settled(uint16_t kind, uint32_t change, const char *reason) {
    reservations_outcome outcome;
    size_t length = reason == NULL ? 0 : strlen(reason);
    memset(&outcome, 0, sizeof outcome);
    outcome.change = change;
    outcome.applies = kind == OUTSIDE_FOREIGN_RESERVATIONS_APPLIED ? 1u : 0u;
    memcpy(outcome.reason, reason == NULL ? "" : reason, length < sizeof outcome.reason ? length : sizeof outcome.reason);
    return folded(kind, &outcome, sizeof outcome);
}

bool d1_sync_bench_event(uint8_t tag) {
    calendar_event_set core;
    memset(&core, 0, sizeof core);
    d1_sync_bench_id(tag, core.event_id);
    core.start_utc = BENCH_NOW + 86400;
    core.end_utc = BENCH_NOW + 86400 + 21600;
    core.brand = 1;
    core.status = 1;
    return folded(OUTSIDE_FOREIGN_CALENDAR_EVENT_SET, &core, sizeof core);
}

bool d1_sync_bench_series(uint8_t tag) {
    static const char name[] = "Invented Series";
    calendar_put_series head;
    memset(&head, 0, sizeof head);
    d1_sync_bench_id(tag, head.series_id);
    head.name_bytes = (uint16_t)(sizeof name - 1u);
    memcpy(fact_payload, &head, sizeof head);
    memcpy(fact_payload + sizeof head, name, head.name_bytes);
    return folded(OUTSIDE_FOREIGN_CALENDAR_SERIES_SET, fact_payload, (uint32_t)sizeof head + head.name_bytes);
}

uint8_t bench_mirror_party(uint8_t tag) {
    uint8_t identity[D1_ID_BYTES];
    const outside_venue_record *record;
    d1_sync_bench_id(tag, identity);
    record = outside_venue_record_of(bench_venue(), identity);
    return record == NULL ? 0u : record->core.party;
}

evtest_rc bench_request_step(uint8_t tag, uint32_t change) {
    reservations_requested request = request_of(tag, change);
    request.fields = RESERVATIONS_CHANGE_PARTY;
    request.party = BENCH_PARTY;
    return d1_sync_bench_step(OUTSIDE_FOREIGN_RESERVATIONS_REQUESTED, &request, sizeof request, false);
}

evtest_rc bench_mirror_step(uint8_t tag) {
    reservations_core core = {.created_utc = BENCH_NOW, .updated_utc = BENCH_NOW, .arrival_min = BENCH_ARRIVAL,
                              .party = BENCH_PARTY, .status = RESERVATIONS_STATUS_ACTIVE};
    d1_sync_bench_id(tag, core.reservation);
    d1_sync_bench_id(BENCH_EVENT_TAG, core.event);
    core.table[0] = 'T';
    core.table[1] = 'A';
    memcpy(core.lang, "en", 2);
    return d1_sync_bench_step(OUTSIDE_FOREIGN_RESERVATIONS_SET, &core, sizeof core, false);
}
