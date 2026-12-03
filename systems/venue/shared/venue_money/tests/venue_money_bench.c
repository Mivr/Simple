#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/people/catalog/people_catalog.h"
#include "systems/venue/shared/venue_money/tests/venue_money_bench.h"

enum {
    BENCH_AREA_BYTES = 65536,
    BENCH_JOURNAL_BYTES = 4194304,
    BENCH_PAYLOAD_BYTES = 512,
    BENCH_TIME_US = 1000,
    BENCH_NIGHT_FIRST = 20000
};

static _Alignas(8) unsigned char bench_area[BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL_BYTES];
static _Alignas(8) unsigned char bench_payload[BENCH_PAYLOAD_BYTES];
static venue_money_state bench_state;
static evtest_kit kit;
static bool refusing;

static void refuser_on_fact(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (refusing) (void)ev_reserve(out, PEOPLE_REMOVED, sizeof(people_removed));
}

static const ev_handler refuser_handlers[] = {
    {.kind = VENUE_FOREIGN_MONEY_SALES_NIGHT_FIGURES, .least = sizeof(money_sales_night_figures),
     .entry = &money_sales_night_figures_entry, .handle = refuser_on_fact},
    {.kind = VENUE_FOREIGN_BOOKS_FISCAL_DEVICE_SET, .least = sizeof(books_fiscal_device_set),
     .entry = &books_fiscal_device_set_entry, .handle = refuser_on_fact},
};

static const ev_module refuser_module = {.name = "people.refuser", .handlers = refuser_handlers, .handler_count = 2};

static const ev_instance bench_instances[] = {{.module = &refuser_module}};

static const ev_instance bench_shared[] = {
    {.module = &venue_money_module, .state = &bench_state, .state_bytes = sizeof bench_state},
};

static const ev_subsystem bench_subsystem = {.name = "people", .catalog = &people_catalog,
                                             .instances = bench_instances, .instance_count = 1};

static const ev_kind_ref bench_inputs[] = {
    {VENUE_FOREIGN_MONEY_SALES_NIGHT_FIGURES, &money_sales_night_figures_entry},
    {VENUE_FOREIGN_BOOKS_FISCAL_DEVICE_SET, &books_fiscal_device_set_entry},
};

bool venue_money_bench_open(void) {
    evtest_config config = {.system_name = "venue", .subsystem = &bench_subsystem, .foreign = &venue_foreign,
                            .shared = bench_shared, .shared_count = 1, .module = "people.refuser",
                            .area = bench_area, .area_bytes = sizeof bench_area};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .inputs = bench_inputs, .input_count = sizeof bench_inputs / sizeof bench_inputs[0]};
    refusing = false;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *venue_money_bench_kit(void) {
    return &kit;
}

const venue_money_money *venue_money_bench_money(void) {
    return evtest_state(&kit.bench, "venue.money", NULL);
}

venue_money_money *venue_money_bench_money_to_change(void) {
    return &bench_state.money;
}

void venue_money_bench_refusing(bool value) {
    refusing = value;
}

evtest_rc venue_money_bench_fold(uint16_t kind, const void *bytes, uint32_t length, bool stored) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = BENCH_TIME_US, .stored = stored};
    return evtest_kit_fold(&kit, &event);
}

evtest_rc venue_money_bench_step(uint16_t kind, const void *bytes, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = BENCH_TIME_US, .stored = true};
    return evtest_kit_step(&kit, &event);
}

venue_money_hour venue_money_bench_hour(uint16_t seed, uint32_t index) {
    return (venue_money_hour){.receipts = (uint16_t)(seed + index), .reserved = 0, .cents = (int32_t)((seed + index) * 100u)};
}

static uint32_t pack(const money_sales_night_figures *fixed, const venue_money_hour *hours, uint32_t bytes) {
    memset(bench_payload, 0, sizeof bench_payload);
    memcpy(bench_payload, fixed, sizeof *fixed);
    if (bytes > 0) memcpy(bench_payload + sizeof *fixed, hours, bytes);
    return (uint32_t)sizeof *fixed + bytes;
}

evtest_rc venue_money_bench_figures_raw(const money_sales_night_figures *fixed, const venue_money_hour *hours,
                                        uint32_t bytes, bool stored) {
    uint32_t length = pack(fixed, hours, bytes);
    return venue_money_bench_fold(VENUE_FOREIGN_MONEY_SALES_NIGHT_FIGURES, bench_payload, length, stored);
}

static uint32_t pack_figures(const venue_money_bench_given_figures *figures) {
    money_sales_night_figures fixed = {.night = figures->night, .source = figures->source, .final = figures->final,
                                       .hours = MONEY_FIGURE_HOURS};
    venue_money_hour hours[MONEY_FIGURE_HOURS];
    for (uint32_t index = 0; index < MONEY_FIGURE_HOURS; index++) hours[index] = venue_money_bench_hour(figures->seed, index);
    return pack(&fixed, hours, sizeof hours);
}

evtest_rc venue_money_bench_figures(const venue_money_bench_given_figures *figures) {
    uint32_t length = pack_figures(figures);
    return venue_money_bench_fold(VENUE_FOREIGN_MONEY_SALES_NIGHT_FIGURES, bench_payload, length, true);
}

evtest_rc venue_money_bench_figures_step(const venue_money_bench_given_figures *figures) {
    uint32_t length = pack_figures(figures);
    return venue_money_bench_step(VENUE_FOREIGN_MONEY_SALES_NIGHT_FIGURES, bench_payload, length);
}

evtest_rc venue_money_bench_night(int32_t night, uint8_t final, uint16_t seed) {
    venue_money_bench_given_figures figures = {.night = night, .source = MONEY_SOURCE_RECEIPTS, .final = final, .seed = seed};
    return venue_money_bench_figures(&figures);
}

evtest_rc venue_money_bench_device_raw(const books_fiscal_device_set *event, bool stored) {
    return venue_money_bench_fold(VENUE_FOREIGN_BOOKS_FISCAL_DEVICE_SET, event, sizeof *event, stored);
}

books_fiscal_device_set venue_money_bench_device_event(const venue_money_bench_given_device *device) {
    books_fiscal_device_set event = {.device = device->device, .register_kind = device->register_kind,
                                     .from_day = device->from_day, .to_day = device->to_day,
                                     .serial_len = 6, .label_len = (uint8_t)strlen(device->label),
                                     .vendor = BOOKS_VENDOR_DATECS, .mirror = device->mirror};
    memcpy(event.serial, "SN0001", 6);
    memcpy(event.label, device->label, event.label_len);
    return event;
}

evtest_rc venue_money_bench_device(const venue_money_bench_given_device *device) {
    books_fiscal_device_set event = venue_money_bench_device_event(device);
    return venue_money_bench_device_raw(&event, true);
}

evtest_rc venue_money_bench_device_step(const venue_money_bench_given_device *device) {
    books_fiscal_device_set event = venue_money_bench_device_event(device);
    return venue_money_bench_step(VENUE_FOREIGN_BOOKS_FISCAL_DEVICE_SET, &event, sizeof event);
}

evtest_rc venue_money_bench_fill_nights(uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        evtest_rc result = venue_money_bench_night(BENCH_NIGHT_FIRST + (int32_t)index, 1, (uint16_t)index);
        if (result != EVTEST_OK) return result;
    }
    return EVTEST_OK;
}
