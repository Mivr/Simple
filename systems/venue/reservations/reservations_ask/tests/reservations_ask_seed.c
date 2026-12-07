#include <string.h>

#include "systems/venue/reservations/reservations_ask/tests/reservations_ask_bench.h"

static venue_calendar_calendar staged;

void ask_bench_resv_id(uint8_t identity[16], unsigned number) {
    static const uint8_t base[16] = {0x2b, 0x7e, 0x15, 0x16, 0x28, 0xae, 0x4d, 0x2a,
                                     0x9f, 0x15, 0x88, 0x09, 0x4f, 0x3c, 0x4a, 0x00};
    memcpy(identity, base, sizeof base);
    identity[14] = (uint8_t)(0x4au + (number >> 8));
    identity[15] = (uint8_t)number;
}

void ask_bench_event_id(uint8_t identity[16], unsigned number) {
    static const uint8_t base[16] = {0x6f, 0x1c, 0x2d, 0x3e, 0x4a, 0x5b, 0x4c, 0x6d,
                                     0x8e, 0x7f, 0x0a, 0x1b, 0x2c, 0x3d, 0x4e, 0x00};
    memcpy(identity, base, sizeof base);
    identity[15] = (uint8_t)number;
}

venue_calendar_calendar *ask_bench_staged_calendar(void) {
    return &staged;
}

static venue_calendar_entry *staged_slot(void) {
    for (size_t index = 0; index < VENUE_CALENDAR_EVENTS_CAP; index++) {
        if (staged.events[index].used == 0u) return &staged.events[index];
    }
    return &staged.events[VENUE_CALENDAR_EVENTS_CAP - 1u];
}

void ask_bench_event(unsigned number, int64_t start_utc, int64_t end_utc) {
    venue_calendar_entry *entry = staged_slot();
    memset(entry, 0, sizeof *entry);
    entry->used = 1;
    ask_bench_event_id(entry->core.event_id, number);
    entry->core.start_utc = start_utc;
    entry->core.end_utc = end_utc;
    entry->core.brand = 1;
    entry->core.status = VENUE_CALENDAR_STATUS_PUBLISHED;
    staged.n_events++;
}

void ask_bench_draft(unsigned number) {
    venue_calendar_entry *entry = staged_slot();
    memset(entry, 0, sizeof *entry);
    entry->used = 1;
    ask_bench_event_id(entry->core.event_id, number);
    memcpy(entry->name, "Only A Name", 11);
    staged.n_events++;
}

evtest_rc ask_bench_publish_calendar(void) {
    evtest_rc published = evtest_kit_preset(ask_bench_kit(), "venue.calendar", &staged, sizeof staged);
    memset(&staged, 0, sizeof staged);
    return published;
}

evtest_rc ask_bench_reservation(unsigned resv, unsigned event, const char *table, uint8_t status) {
    reservations_core core;
    evtest_event record = {.kind = RESERVATIONS_SET, .len = sizeof core, .payload = &core, .time_us = 1000,
                           .stored = true};
    memset(&core, 0, sizeof core);
    ask_bench_resv_id(core.reservation, resv);
    ask_bench_event_id(core.event, event);
    memcpy(core.table, table, strlen(table) < 16u ? strlen(table) : 16u);
    core.arrival_min = 1290;
    core.party = 4;
    core.status = status;
    memcpy(core.lang, "en", 2);
    return evtest_kit_fold(ask_bench_kit(), &record);
}

evtest_rc ask_bench_booking(unsigned resv, unsigned event, uint32_t change) {
    reservations_requested requested;
    evtest_event record = {.kind = RESERVATIONS_REQUESTED, .len = sizeof requested, .payload = &requested,
                           .time_us = 1000, .stored = true};
    memset(&requested, 0, sizeof requested);
    ask_bench_resv_id(requested.resv, resv);
    ask_bench_event_id(requested.event, event);
    memcpy(requested.table, "booth-9", 7);
    requested.change = change;
    requested.kind = RESERVATIONS_KIND_BOOK;
    requested.fields = RESERVATIONS_CHANGE_FIELDS_ALL;
    requested.party = 2;
    requested.arrival_min = 1300;
    memcpy(requested.lang, "en", 2);
    return evtest_kit_fold(ask_bench_kit(), &record);
}

bool ask_bench_standard(void) {
    if (!reserve_ask_bench_open()) return false;
    ask_bench_event(ASK_BENCH_WINTER, ASK_BENCH_OPENING, ASK_BENCH_OPENING + 6 * ASK_BENCH_HOUR);
    ask_bench_event(ASK_BENCH_AFTER, ASK_BENCH_LATE, ASK_BENCH_LATE + 2 * ASK_BENCH_HOUR);
    ask_bench_event(ASK_BENCH_GONE, ASK_BENCH_PAST, ASK_BENCH_PAST + 4 * ASK_BENCH_HOUR);
    ask_bench_draft(ASK_BENCH_DRAFT);
    return ask_bench_publish_calendar() == EVTEST_OK;
}

bool ask_bench_seeded(void) {
    if (!ask_bench_standard()) return false;
    if (ask_bench_reservation(1, ASK_BENCH_WINTER, "booth-1", RESERVATIONS_STATUS_ACTIVE) != EVTEST_OK) return false;
    return ask_bench_reservation(2, ASK_BENCH_WINTER, "terrace-3", RESERVATIONS_STATUS_ACTIVE) == EVTEST_OK;
}
