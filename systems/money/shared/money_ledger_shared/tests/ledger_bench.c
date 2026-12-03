#include <stdbool.h>
#include <stdint.h>

#include "systems/money/shared/money_ledger_shared/tests/ledger_bench.h"

enum { BENCH_AREA_BYTES = 65536, BENCH_JOURNAL_BYTES = 4194304 };

static _Alignas(8) unsigned char bench_area[BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL_BYTES];
static money_ledger_shared_state bench_state;
static evtest_kit kit;
static bool refusing;
static int64_t bench_time_us;

static void refuser_on_fact(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (refusing) (void)ev_reserve(out, MONEY_FORECAST_CLEARED, MONEY_FORECAST_NIGHT_BYTES);
}

static const ev_handler refuser_handlers[] = {
    {.kind = MONEY_LEDGER_ENTRY_ADDED, .least = sizeof(money_ledger_entry_added), .entry = &money_ledger_entry_added_entry,
     .handle = refuser_on_fact},
    {.kind = MONEY_LEDGER_ENTRY_VOIDED, .least = sizeof(money_ledger_entry_voided), .entry = &money_ledger_entry_voided_entry,
     .handle = refuser_on_fact},
    {.kind = MONEY_LEDGER_COUNT_RECORDED, .least = sizeof(money_ledger_count_recorded),
     .entry = &money_ledger_count_recorded_entry, .handle = refuser_on_fact},
    {.kind = MONEY_LEDGER_REJECTED, .least = sizeof(money_ledger_rejected), .entry = &money_ledger_rejected_entry,
     .handle = refuser_on_fact},
};

static const ev_module refuser_module = {.name = "money.refuser", .handlers = refuser_handlers, .handler_count = 4};

static const ev_instance bench_instances[] = {{.module = &refuser_module}};

static const ev_instance bench_shared[] = {
    {.module = &money_ledger_shared_module, .state = &bench_state, .state_bytes = sizeof bench_state},
};

static const ev_subsystem bench_subsystem = {.name = "money", .catalog = &money_catalog, .instances = bench_instances,
                                             .instance_count = 1};

static const ev_kind_ref bench_inputs[] = {
    {MONEY_LEDGER_ENTRY_ADDED, &money_ledger_entry_added_entry},
    {MONEY_LEDGER_ENTRY_VOIDED, &money_ledger_entry_voided_entry},
    {MONEY_LEDGER_COUNT_RECORDED, &money_ledger_count_recorded_entry},
    {MONEY_LEDGER_REJECTED, &money_ledger_rejected_entry},
};

bool ledger_bench_open(void) {
    evtest_config config = {.system_name = "money", .subsystem = &bench_subsystem, .shared = bench_shared, .shared_count = 1,
                            .module = "money.refuser", .area = bench_area, .area_bytes = sizeof bench_area,
                            .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0]};
    refusing = false;
    bench_time_us = SCENE_TIME_US;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *ledger_bench_kit(void) {
    return &kit;
}

const money_ledger_shared_ledger *ledger_bench_ledger(void) {
    return evtest_state(&kit.bench, "money.ledger_shared", NULL);
}

void ledger_bench_refusing(bool value) {
    refusing = value;
}

void ledger_bench_time(int64_t time_us) {
    bench_time_us = time_us;
}

evtest_rc ledger_bench_fold(const ledger_scene_fact *fact, bool stored) {
    evtest_event event = {.kind = fact->kind, .len = fact->length, .payload = fact->bytes, .time_us = bench_time_us,
                          .stored = stored};
    return evtest_kit_fold(&kit, &event);
}

evtest_rc ledger_bench_step(const ledger_scene_fact *fact) {
    evtest_event event = {.kind = fact->kind, .len = fact->length, .payload = fact->bytes, .time_us = bench_time_us,
                          .stored = true};
    return evtest_kit_step(&kit, &event);
}

evtest_rc ledger_bench_entry(const ledger_scene_entry *given) {
    return ledger_bench_fold(ledger_scene_entry_fact(ledger_bench_ledger()->n_entries + 1u, given), true);
}

evtest_rc ledger_bench_entry_step(const ledger_scene_entry *given) {
    return ledger_bench_step(ledger_scene_entry_fact(ledger_bench_ledger()->n_entries + 1u, given));
}

evtest_rc ledger_bench_void(uint32_t entry, const char *reason) {
    return ledger_bench_fold(ledger_scene_void_fact(ledger_bench_ledger()->n_voids + 1u, entry, reason), true);
}

evtest_rc ledger_bench_count(const ledger_scene_count *given) {
    return ledger_bench_fold(ledger_scene_count_fact(ledger_bench_ledger()->n_counts + 1u, given), true);
}
