#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/d1/catalog/d1_catalog.h"
#include "systems/outside/shared/outside_venue/tests/outside_venue_bench.h"

enum { BENCH_AREA_BYTES = 65536, BENCH_JOURNAL_BYTES = 2097152, EVENT_MARK = 0xE7, SERIES_MARK = 0x5E, RESV_MARK = 0x8E };

static _Alignas(8) unsigned char bench_area[BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL_BYTES];
static outside_venue_state bench_state;
static evtest_kit kit;
static bool refusing;

static void refuser_on_fact(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (refusing) (void)ev_reserve(out, D1_UNSURE, D1_UNSURE_BYTES);
}

static const ev_handler refuser_handlers[] = {
    {.kind = OUTSIDE_FOREIGN_CALENDAR_EVENT_SET, .least = sizeof(calendar_event_set), .entry = &calendar_event_set_entry,
     .handle = refuser_on_fact},
    {.kind = OUTSIDE_FOREIGN_CALENDAR_EVENT_NAMED, .least = sizeof(calendar_put_name), .entry = &calendar_event_named_entry,
     .handle = refuser_on_fact},
    {.kind = OUTSIDE_FOREIGN_CALENDAR_EVENT_SLUGGED, .least = sizeof(calendar_put_name),
     .entry = &calendar_event_slugged_entry, .handle = refuser_on_fact},
    {.kind = OUTSIDE_FOREIGN_CALENDAR_EVENT_REMOVED, .least = sizeof(calendar_drop_event),
     .entry = &calendar_event_removed_entry, .handle = refuser_on_fact},
    {.kind = OUTSIDE_FOREIGN_CALENDAR_EVENT_SERIES_SET, .least = sizeof(calendar_put_event_series),
     .entry = &calendar_event_series_set_entry, .handle = refuser_on_fact},
    {.kind = OUTSIDE_FOREIGN_CALENDAR_SERIES_SET, .least = sizeof(calendar_put_series), .entry = &calendar_series_set_entry,
     .handle = refuser_on_fact},
    {.kind = OUTSIDE_FOREIGN_CALENDAR_SERIES_REMOVED, .least = sizeof(calendar_drop_series),
     .entry = &calendar_series_removed_entry, .handle = refuser_on_fact},
    {.kind = OUTSIDE_FOREIGN_RESERVATIONS_REQUESTED, .least = sizeof(reservations_requested),
     .entry = &reservations_requested_entry, .handle = refuser_on_fact},
    {.kind = OUTSIDE_FOREIGN_RESERVATIONS_APPLIED, .least = sizeof(reservations_outcome),
     .entry = &reservations_applied_entry, .handle = refuser_on_fact},
    {.kind = OUTSIDE_FOREIGN_RESERVATIONS_FAILED, .least = sizeof(reservations_outcome),
     .entry = &reservations_failed_entry, .handle = refuser_on_fact},
    {.kind = OUTSIDE_FOREIGN_RESERVATIONS_CHANGE_FORGOTTEN, .least = sizeof(reservations_forgotten),
     .entry = &reservations_change_forgotten_entry, .handle = refuser_on_fact},
    {.kind = OUTSIDE_FOREIGN_RESERVATIONS_SET, .least = sizeof(reservations_core), .entry = &reservations_set_entry,
     .handle = refuser_on_fact},
    {.kind = OUTSIDE_FOREIGN_RESERVATIONS_REMOVED, .least = sizeof(reservations_removal),
     .entry = &reservations_removed_entry, .handle = refuser_on_fact},
};

static const ev_kind_ref bench_inputs[] = {
    {OUTSIDE_FOREIGN_CALENDAR_EVENT_SET, &calendar_event_set_entry},
    {OUTSIDE_FOREIGN_CALENDAR_EVENT_NAMED, &calendar_event_named_entry},
    {OUTSIDE_FOREIGN_CALENDAR_EVENT_SLUGGED, &calendar_event_slugged_entry},
    {OUTSIDE_FOREIGN_CALENDAR_EVENT_REMOVED, &calendar_event_removed_entry},
    {OUTSIDE_FOREIGN_CALENDAR_EVENT_SERIES_SET, &calendar_event_series_set_entry},
    {OUTSIDE_FOREIGN_CALENDAR_SERIES_SET, &calendar_series_set_entry},
    {OUTSIDE_FOREIGN_CALENDAR_SERIES_REMOVED, &calendar_series_removed_entry},
    {OUTSIDE_FOREIGN_RESERVATIONS_REQUESTED, &reservations_requested_entry},
    {OUTSIDE_FOREIGN_RESERVATIONS_APPLIED, &reservations_applied_entry},
    {OUTSIDE_FOREIGN_RESERVATIONS_FAILED, &reservations_failed_entry},
    {OUTSIDE_FOREIGN_RESERVATIONS_CHANGE_FORGOTTEN, &reservations_change_forgotten_entry},
    {OUTSIDE_FOREIGN_RESERVATIONS_SET, &reservations_set_entry},
    {OUTSIDE_FOREIGN_RESERVATIONS_REMOVED, &reservations_removed_entry},
};

static const ev_module refuser_module = {.name = "d1.refuser", .handlers = refuser_handlers,
                                         .handler_count = BENCH_FACT_COUNT};

static const ev_instance bench_instances[] = {{.module = &refuser_module}};

static const ev_instance bench_shared[] = {
    {.module = &outside_venue_module, .state = &bench_state, .state_bytes = sizeof bench_state},
};

static const ev_subsystem bench_subsystem = {.name = "d1", .catalog = &d1_catalog, .instances = bench_instances,
                                             .instance_count = 1};

bool outside_venue_bench_open(void) {
    evtest_config config = {.system_name = "outside", .subsystem = &bench_subsystem, .foreign = &outside_foreign,
                            .shared = bench_shared, .shared_count = 1, .module = "d1.refuser",
                            .area = bench_area, .area_bytes = sizeof bench_area};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .inputs = bench_inputs, .input_count = sizeof bench_inputs / sizeof bench_inputs[0]};
    refusing = false;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool outside_venue_bench_reset(void) {
    static bool opened;
    if (!opened) {
        opened = outside_venue_bench_open();
        return opened;
    }
    refusing = false;
    kit.journal_used = 0;
    return evtest_kit_refold(&kit) == EVTEST_OK;
}

evtest_kit *outside_venue_bench_kit(void) {
    return &kit;
}

const outside_venue_venue *outside_venue_bench_state(void) {
    return evtest_state(&kit.bench, "outside.venue", NULL);
}

evtest_rc outside_venue_bench_preset_state(const outside_venue_venue *image) {
    return evtest_kit_preset(&kit, "outside.venue", image, sizeof *image);
}

void outside_venue_bench_refusing(bool value) {
    refusing = value;
}

evtest_rc outside_venue_bench_fold_at(uint16_t kind, const void *bytes, uint32_t length, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = time_us, .stored = true};
    return evtest_kit_fold(&kit, &event);
}

evtest_rc outside_venue_bench_fold(uint16_t kind, const void *bytes, uint32_t length, bool stored) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = BENCH_NOW * 1000000, .stored = stored};
    return evtest_kit_fold(&kit, &event);
}

void outside_venue_bench_fold_direct_at(uint16_t kind, const void *bytes, uint32_t length, int64_t time_us) {
    const ev_selector *selector = &outside_venue_module.selectors[0];
    ev_head head = {.len = length, .kind = kind, .seq = 1, .time_us = time_us};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) selector->folds[index].fold(&bench_state.venue, &head, bytes);
    }
}

evtest_rc outside_venue_bench_step(uint16_t kind, const void *bytes, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = BENCH_NOW * 1000000, .stored = true};
    return evtest_kit_step(&kit, &event);
}

static void numbered(uint8_t identity[16], uint8_t mark, unsigned number) {
    memset(identity, 0, OUTSIDE_VENUE_ID_BYTES);
    identity[0] = mark;
    identity[14] = (uint8_t)(number >> 8);
    identity[15] = (uint8_t)number;
}

void outside_venue_bench_id(uint8_t identity[16], unsigned number) {
    numbered(identity, EVENT_MARK, number);
}

void outside_venue_bench_series_id(uint8_t identity[16], unsigned number) {
    if (number == 0) {
        memset(identity, 0, OUTSIDE_VENUE_ID_BYTES);
        return;
    }
    numbered(identity, SERIES_MARK, number);
}

void outside_venue_bench_resv_id(uint8_t identity[16], unsigned number) {
    numbered(identity, RESV_MARK, number);
}

int64_t outside_venue_bench_start(unsigned night) {
    return BENCH_NOW + (int64_t)night * BENCH_DAY;
}

bool outside_venue_bench_is(core_str_t value, const char *expected) {
    return value.len == strlen(expected) && (value.len == 0 || memcmp(value.ptr, expected, value.len) == 0);
}
