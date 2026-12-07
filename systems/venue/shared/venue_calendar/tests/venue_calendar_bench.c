#include <string.h>

#include "systems/venue/shared/venue_calendar/tests/venue_calendar_bench.h"

enum { AREA_BYTES = 4096, JOURNAL_BYTES = 262144, TAIL_BYTES = 128, SERIES_MARK = 0x5E, EVENT_MARK = 0xC0 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static venue_calendar_state state;
static evtest_kit kit;

static const ev_subsystem subsystem = {.name = "calendar", .catalog = &calendar_catalog};
static const ev_instance shared[] = {
    {.module = &venue_calendar_module, .state = &state, .state_bytes = sizeof state},
};

bool calendar_bench_open(void) {
    evtest_config config = {.system_name = "venue", .subsystem = &subsystem, .shared = shared, .shared_count = 1,
                            .module = "venue.calendar", .area = area, .area_bytes = sizeof area};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool calendar_bench_refold(void) {
    return evtest_kit_refold(&kit) == EVTEST_OK;
}

const venue_calendar_calendar *calendar_bench_calendar(void) {
    return &state.calendar;
}

venue_calendar_calendar *bench_calendar_to_change(void) {
    return &state.calendar;
}

evtest_rc venue_calendar_bench_fold(uint16_t kind, const void *bytes, uint32_t length, bool stored) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = 900, .stored = stored};
    return evtest_kit_fold(&kit, &event);
}

static bool fold(uint16_t kind, const void *bytes, uint32_t length) {
    return venue_calendar_bench_fold(kind, bytes, length, false) == EVTEST_OK;
}

void calendar_bench_id(uint8_t identity[16], uint32_t number) {
    memset(identity, 0, VENUE_CALENDAR_ID_BYTES);
    identity[0] = EVENT_MARK;
    identity[14] = (uint8_t)(number >> 8);
    identity[15] = (uint8_t)number;
}

void venue_calendar_bench_series_id(uint8_t identity[16], uint32_t number) {
    memset(identity, 0, VENUE_CALENDAR_ID_BYTES);
    if (number == 0) return;
    identity[0] = SERIES_MARK;
    identity[14] = (uint8_t)(number >> 8);
    identity[15] = (uint8_t)number;
}

calendar_event_set calendar_bench_core(uint32_t number, int64_t start, int64_t end, uint8_t brand) {
    calendar_event_set core = {.start_utc = start, .end_utc = end, .brand = brand, .status = 1, .kind = 1};
    calendar_bench_id(core.event_id, number);
    return core;
}

bool bench_set_event(const calendar_event_set *core) {
    return fold(CALENDAR_EVENT_SET, core, sizeof *core);
}

bool calendar_bench_add_event(uint32_t number, int64_t start, int64_t end) {
    calendar_event_set core = calendar_bench_core(number, start, end, 1);
    return bench_set_event(&core);
}

bool bench_text_of(uint16_t kind, unsigned number, const char *text, uint32_t bytes) {
    unsigned char buffer[TAIL_BYTES] = {0};
    calendar_put_name head = {.text_bytes = (uint16_t)bytes};
    calendar_bench_id(head.event_id, number);
    memcpy(buffer, &head, sizeof head);
    memcpy(buffer + sizeof head, text, bytes);
    return fold(kind, buffer, (uint32_t)sizeof head + bytes);
}

bool calendar_bench_text(uint16_t kind, uint32_t number, const char *text) {
    return bench_text_of(kind, number, text, (uint32_t)strlen(text));
}

bool bench_brand(uint8_t brand, const char *name, const char *url) {
    unsigned char buffer[TAIL_BYTES] = {0};
    uint32_t name_bytes = (uint32_t)strlen(name);
    uint32_t url_bytes = (uint32_t)strlen(url);
    calendar_brand_set head = {.brand = brand, .name_bytes = (uint8_t)name_bytes, .url_bytes = (uint8_t)url_bytes};
    memcpy(buffer, &head, sizeof head);
    memcpy(buffer + sizeof head, name, name_bytes);
    memcpy(buffer + sizeof head + name_bytes, url, url_bytes);
    return fold(CALENDAR_BRAND_SET, buffer, (uint32_t)sizeof head + name_bytes + url_bytes);
}

bool bench_remove_event(unsigned number) {
    calendar_drop_event gone;
    calendar_bench_id(gone.event_id, number);
    return fold(CALENDAR_EVENT_REMOVED, &gone, sizeof gone);
}

bool calendar_bench_rejected(uint32_t number, uint8_t reason) {
    calendar_rejected rejected = {.reason = reason};
    calendar_bench_id(rejected.subject, number);
    return fold(CALENDAR_REJECTED, &rejected, sizeof rejected);
}

bool bench_event_series(unsigned event, unsigned series) {
    calendar_put_event_series link;
    calendar_bench_id(link.event_id, event);
    venue_calendar_bench_series_id(link.series_id, series);
    return fold(CALENDAR_EVENT_SERIES_SET, &link, sizeof link);
}

bool bench_series_of(unsigned number, const char *name, uint32_t bytes) {
    unsigned char buffer[TAIL_BYTES] = {0};
    calendar_put_series head = {.name_bytes = (uint16_t)bytes};
    venue_calendar_bench_series_id(head.series_id, number);
    memcpy(buffer, &head, sizeof head);
    memcpy(buffer + sizeof head, name, bytes);
    return fold(CALENDAR_SERIES_SET, buffer, (uint32_t)sizeof head + bytes);
}

bool venue_calendar_bench_series(uint32_t number, const char *name) {
    return bench_series_of(number, name, (uint32_t)strlen(name));
}

bool bench_remove_series(unsigned number) {
    calendar_drop_series gone;
    venue_calendar_bench_series_id(gone.series_id, number);
    return fold(CALENDAR_SERIES_REMOVED, &gone, sizeof gone);
}

bool bench_fill_events(unsigned count) {
    for (unsigned number = 0; number < count; number++) {
        if (!calendar_bench_add_event(number, (int64_t)number, (int64_t)number + 10)) return false;
    }
    return true;
}

const venue_calendar_entry *venue_calendar_bench_entry(uint32_t number) {
    uint8_t identity[VENUE_CALENDAR_ID_BYTES];
    calendar_bench_id(identity, number);
    return venue_calendar_event(&state.calendar, identity);
}

unsigned bench_number_of(const venue_calendar_entry *entry) {
    return ((unsigned)entry->core.event_id[14] << 8) | entry->core.event_id[15];
}
