#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/labourwatch/tests/labourwatch_bench.h"
#include "systems/venue/staff/shifts/tests/shifts_calendar.h"

enum {
    AREA_BYTES = 65536,
    STEP_BYTES = 65536,
    JOURNAL_BYTES = 33554432,
    MICROSECONDS = 1000000,
    NOON = 12,
    CROSS_FIXED = 11,
    INPUT_EVENT_SET = 4
};

static _Alignas(8) unsigned char bench_area[AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char bench_scratch[sizeof(labourwatch_raises)];
static shifts_state bench_shifts_state;
static contracts_state bench_contracts_state;
static labourwatch_state bench_watch_state;
static venue_calendar_state bench_calendar_state;
static venue_money_state bench_money_state;
static venue_money_money world_money;
static evtest_kit kit;
static bool refusing;
static ev_module shifts_variant;
static ev_module contracts_variant;
static shifts_calendar_foreign bench_foreign;
static int64_t step_time_us;
static uint16_t cross_kinds[] = {STAFF_CONTRACTS_CONTRACT_SET, STAFF_CONTRACTS_ROLE_SET,  STAFF_CONTRACTS_APPROVED,
                                 STAFF_CONTRACTS_PLANNED_SET,  STAFF_SHIFTS_POSITION_SET, STAFF_SHIFTS_DEFAULTS_SET,
                                 STAFF_SHIFTS_ROW_SET,         STAFF_SHIFTS_ROW_DROPPED,  STAFF_SHIFTS_EVENT_FROZEN,
                                 VENUE_FOREIGN_MONEY_SALES_NIGHT_FIGURES, VENUE_FOREIGN_BOOKS_FISCAL_DEVICE_SET, 0, 0, 0};

clockwake_need labourwatch_bench_need(int64_t time_us) {
    labourwatch_world world = {.raises = &bench_watch_state.raises, .contracts = &bench_contracts_state.book,
                               .roster = &bench_shifts_state.roster, .calendar = &bench_calendar_state.calendar,
                               .money = &bench_money_state.money};
    return labourwatch_need(&world, time_us);
}

static evtest_need bench_need(const evtest *bench, void *context, bool time_known) {
    const int64_t *step_time = context;
    clockwake_need need = labourwatch_bench_need(time_known ? *step_time : INT64_MIN);
    evtest_need judged = {.seconds = need.seconds, .data_time = need.data_time};
    (void)bench;
    return judged;
}

static const evtest_need_config need_config = {
    .need = bench_need, .context = &step_time_us, .wake_selector = "staff.labourwatch_raises",
    .wake_offset = offsetof(labourwatch_raises, wake_s), .tick_kind = STAFF_CLOCK_TICK, .wake_kind = STAFF_CLOCK_WAKE,
    .cross_kinds = cross_kinds, .cross_count = sizeof cross_kinds / sizeof cross_kinds[0]};

static void refuser_on_raise(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (refusing) (void)ev_reserve(out, STAFF_CONTRACTS_REJECTED, sizeof(staff_contract_refusal));
}

static const ev_entry *const refuser_slots[] = {&notify_raise_entry};

static const ev_handler refuser_handlers[] = {
    {.kind = EV_SCOPE_SLOT * EV_SCOPE_KINDS, .least = sizeof(notify_raise), .entry = &notify_raise_entry,
     .handle = refuser_on_raise},
};

static const ev_module refuser_module = {.name = "staff.refuser", .handlers = refuser_handlers, .handler_count = 1,
                                         .slots = refuser_slots, .slot_count = 1};

static const ev_selector calendar_selectors[] = {{.name = "venue.calendar", .bytes = sizeof(venue_calendar_calendar)}};
static const ev_selector money_selectors[] = {{.name = "venue.money", .bytes = sizeof(venue_money_money)}};

static const ev_module calendar_standin = {.name = "venue.calendar", .selectors = calendar_selectors,
                                           .selector_count = 1, .state_bytes = sizeof(venue_calendar_state)};
static const ev_module money_standin = {.name = "venue.money", .selectors = money_selectors, .selector_count = 1,
                                        .state_bytes = sizeof(venue_money_state)};

static const ev_instance bench_instances[] = {
    {.module = &shifts_variant, .state = &bench_shifts_state, .state_bytes = sizeof bench_shifts_state},
    {.module = &contracts_variant, .state = &bench_contracts_state, .state_bytes = sizeof bench_contracts_state},
    {.module = &labourwatch_module, .state = &bench_watch_state, .state_bytes = sizeof bench_watch_state},
    {.module = &refuser_module},
};

static const ev_instance bench_shared[] = {
    {.module = &calendar_standin, .state = &bench_calendar_state, .state_bytes = sizeof bench_calendar_state},
    {.module = &money_standin, .state = &bench_money_state, .state_bytes = sizeof bench_money_state},
};

static const ev_subsystem bench_subsystem = {.name = "staff", .catalog = &staff_catalog, .instances = bench_instances,
                                             .instance_count = 4};

static ev_kind_ref bench_inputs[] = {{STAFF_CLOCK_TICK, &clock_tick_entry},
                                     {VENUE_FOREIGN_NOTIFY_OPENED, &notify_opened_entry},
                                     {VENUE_FOREIGN_NOTIFY_REJECTED, &notify_rejected_entry},
                                     {STAFF_CONTRACTS_CONTRACT_SET, &staff_contracts_contract_set_entry},
                                     {0, &calendar_event_set_entry}};

static ev_module folds_only(const ev_module *module) {
    ev_module variant = *module;
    variant.handlers = NULL;
    variant.handler_count = 0;
    variant.reads = NULL;
    variant.read_count = 0;
    return variant;
}

static bool foreign_open(void) {
    if (!shifts_calendar_foreign_open(&bench_foreign, &venue_foreign)) return false;
    cross_kinds[CROSS_FIXED] = bench_foreign.event_set;
    cross_kinds[CROSS_FIXED + 1u] = bench_foreign.event_series_set;
    cross_kinds[CROSS_FIXED + 2u] = bench_foreign.event_removed;
    bench_inputs[INPUT_EVENT_SET].kind = bench_foreign.event_set;
    return true;
}

bool labourwatch_bench_open(void) {
    evtest_config config = {.system_name = "venue", .subsystem = &bench_subsystem, .foreign = &bench_foreign.catalog,
                            .shared = bench_shared, .shared_count = 2, .module = "staff.labourwatch",
                            .area = bench_area, .area_bytes = sizeof bench_area, .scratch = bench_scratch,
                            .scratch_bytes = sizeof bench_scratch, .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = STEP_BYTES, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0], .need = &need_config};
    if (!foreign_open()) return false;
    shifts_variant = folds_only(&shifts_module);
    shifts_variant.slots = NULL;
    shifts_variant.slot_count = 0;
    contracts_variant = folds_only(&contracts_module);
    refusing = false;
    memset(&world_money, 0, sizeof world_money);
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *labourwatch_bench_kit(void) {
    return &kit;
}

void labourwatch_bench_refusing(bool value) {
    refusing = value;
}

const labourwatch_raises *bench_raises(void) {
    return evtest_state(&kit.bench, "staff.labourwatch_raises", NULL);
}

const contracts_book *labourwatch_bench_book(void) {
    return evtest_state(&kit.bench, "staff.contracts", NULL);
}

venue_money_money *labourwatch_bench_money(void) {
    return &world_money;
}

bool bench_commit_money(void) {
    return evtest_kit_preset(&kit, "venue.money", &world_money, sizeof world_money) == EVTEST_OK;
}

int64_t labourwatch_bench_us(int64_t seconds) {
    return seconds * MICROSECONDS;
}

int32_t labourwatch_bench_day(const char *text) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(text), &day)) return 0;
    return day;
}

int32_t labourwatch_bench_month(const char *text) {
    int32_t month_first = 0;
    if (!eutime_month_from_text(core_str_from_cstr(text), &month_first)) return 0;
    return month_first;
}

int64_t labourwatch_bench_at(const char *day, int32_t hour, int32_t minute) {
    return eutime_local_to_utc(labourwatch_bench_day(day), hour * BENCH_HOUR + minute * 60, LABOURWATCH_UTC_OFFSET_S);
}

int64_t bench_noon(const char *day) {
    return labourwatch_bench_at(day, NOON, 30);
}

evtest_rc labourwatch_bench_fold(uint16_t kind, const void *payload, uint32_t bytes, bool stored) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = labourwatch_bench_us(bench_noon("2026-11-01")),
                          .stored = stored};
    return evtest_kit_fold(&kit, &event);
}

evtest_rc labourwatch_bench_tick_us(int64_t time_us) {
    clock_tick tick = {.missed = 0, .reserved = 0};
    step_time_us = time_us;
    evtest_event event = {.kind = STAFF_CLOCK_TICK, .len = sizeof tick, .payload = &tick, .time_us = time_us,
                          .stored = false};
    return evtest_kit_step(&kit, &event);
}

evtest_rc labourwatch_bench_step(uint16_t kind, const void *payload, uint32_t bytes, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = time_us, .stored = false};
    step_time_us = time_us;
    return evtest_kit_step(&kit, &event);
}

evtest_rc labourwatch_bench_start(int64_t time_us) {
    step_time_us = time_us;
    return evtest_kit_start(&kit, 1, time_us);
}

uint16_t labourwatch_bench_event_set_kind(void) {
    return bench_foreign.event_set;
}

evtest_rc labourwatch_bench_tick(int64_t now_s) {
    return labourwatch_bench_tick_us(labourwatch_bench_us(now_s));
}

evtest_rc labourwatch_bench_refusal(uint64_t origin_seq, uint16_t origin_system) {
    ev_step_refused refusal = {.at_seq = 40, .origin_seq = origin_seq, .reason = EV_REFUSED_UNDECLARED_EMIT,
                               .module = 0, .kind = 9, .emit_kind = 9, .origin_system = origin_system};
    evtest_event event = {.kind = EV_KIND_STEP_REFUSED, .len = sizeof refusal, .payload = &refusal,
                          .time_us = labourwatch_bench_us(bench_noon("2026-11-30")), .stored = true};
    evtest_rc delivered = evtest_kit_deliver(&kit, &event);
    if (delivered != EVTEST_OK) return delivered;
    return evtest_kit_fold_delivery(&kit, &event);
}
