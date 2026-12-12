#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/invoices/watch/tests/watch_bench.h"
#include "systems/money/invoices/watch/tests/watch_foreign.h"

enum { AREA_BYTES = 65536, STEP_BYTES = 32768, JOURNAL_BYTES = 33554432, CROSS_FIXED = 1, INPUT_BOUND = 6 };

static _Alignas(8) unsigned char bench_area[AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char bench_scratch[sizeof(watch_raises)];
static watch_state bench_watch_state;
static money_invoices_state bench_invoices_state;
static money_bank_state bench_bank_state;
static money_ledger_shared_state bench_ledger_state;
static money_bank_bank world_bank;
static money_ledger_shared_ledger world_ledger;
static money_invoices_slice world_invoices;
static evtest_kit kit;
static bool refusing;
static watch_foreign bench_foreign;
static int64_t step_time_us;
static uint16_t cross_kinds[] = {INVOICES_PAYMENT_SET, 0, 0, 0, 0, 0};

clockwake_need watch_bench_need(int64_t time_us) {
    watch_world world = {.raises = &bench_watch_state.raises, .invoices = &bench_invoices_state.invoices,
                         .bank = &bench_bank_state.bank, .ledger = &bench_ledger_state.ledger};
    return watch_need(&world, time_us);
}

static evtest_need bench_need(const evtest *bench, void *context, bool time_known) {
    const int64_t *step_time = context;
    clockwake_need need = watch_bench_need(time_known ? *step_time : INT64_MIN);
    evtest_need judged = {.seconds = need.seconds, .data_time = need.data_time};
    (void)bench;
    return judged;
}

static const evtest_need_config need_config = {
    .need = bench_need, .context = &step_time_us, .wake_selector = "invoices.watch_raises",
    .wake_offset = offsetof(watch_raises, wake_s), .tick_kind = INVOICES_CLOCK_TICK,
    .wake_kind = INVOICES_CLOCK_WAKE, .cross_kinds = cross_kinds,
    .cross_count = sizeof cross_kinds / sizeof cross_kinds[0]};

static void refuser_on_raise(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (refusing) (void)ev_reserve(out, INVOICES_REJECTED, 16);
}

static const ev_entry *const refuser_slots[] = {&notify_raise_entry};

static const ev_handler refuser_handlers[] = {
    {.kind = EV_SCOPE_SLOT * EV_SCOPE_KINDS, .least = sizeof(notify_raise), .entry = &notify_raise_entry,
     .handle = refuser_on_raise},
};

static const ev_module refuser_module = {.name = "invoices.refuser", .handlers = refuser_handlers,
                                         .handler_count = 1, .slots = refuser_slots, .slot_count = 1};

static const ev_selector bank_selectors[] = {{.name = "money.bank", .bytes = sizeof(money_bank_bank)}};
static const ev_selector ledger_selectors[] = {
    {.name = "money.ledger_shared", .bytes = sizeof(money_ledger_shared_ledger)}};

static const ev_module bank_standin = {.name = "money.bank", .selectors = bank_selectors, .selector_count = 1,
                                       .state_bytes = sizeof(money_bank_state)};
static const ev_module ledger_standin = {.name = "money.ledger_shared", .selectors = ledger_selectors,
                                         .selector_count = 1, .state_bytes = sizeof(money_ledger_shared_state)};

static const ev_instance bench_instances[] = {
    {.module = &watch_module, .state = &bench_watch_state, .state_bytes = sizeof bench_watch_state},
    {.module = &refuser_module},
};

static const ev_instance bench_shared[] = {
    {.module = &money_invoices_module, .state = &bench_invoices_state, .state_bytes = sizeof bench_invoices_state},
    {.module = &bank_standin, .state = &bench_bank_state, .state_bytes = sizeof bench_bank_state},
    {.module = &ledger_standin, .state = &bench_ledger_state, .state_bytes = sizeof bench_ledger_state},
};

static const ev_subsystem bench_subsystem = {.name = "invoices", .catalog = &invoices_catalog,
                                             .instances = bench_instances, .instance_count = 2};

static ev_kind_ref bench_inputs[] = {
    {INVOICES_CLOCK_TICK, &clock_tick_entry},
    {INVOICES_PAYMENT_SET, &invoices_payment_set_entry},
    {INVOICES_ANSWERED_LIST, &invoices_answered_list_entry},
    {INVOICES_ANSWERED_FILES, &invoices_answered_files_entry},
    {MONEY_FOREIGN_NOTIFY_OPENED, &notify_opened_entry},
    {MONEY_FOREIGN_NOTIFY_REJECTED, &notify_rejected_entry},
    {0, &money_ledger_entry_voided_entry},
    {0, &bank_payreq_cancel_recorded_entry},
};

static bool foreign_open(void) {
    if (!watch_foreign_open(&bench_foreign, &money_foreign)) return false;
    for (uint16_t bind = WATCH_BIND_PAYREQ_ADDED; bind <= WATCH_BIND_LEDGER_VOIDED; bind++) {
        cross_kinds[CROSS_FIXED - WATCH_BIND_PAYREQ_ADDED + bind] = watch_foreign_kind(&bench_foreign, bind);
    }
    bench_inputs[INPUT_BOUND].kind = watch_foreign_kind(&bench_foreign, WATCH_BIND_LEDGER_VOIDED);
    bench_inputs[INPUT_BOUND + 1].kind = watch_foreign_kind(&bench_foreign, WATCH_BIND_CANCEL_RECORDED);
    return true;
}

uint16_t watch_bench_bound_kind(uint16_t bind) {
    return watch_foreign_kind(&bench_foreign, bind);
}

void watch_bench_time(int64_t time_us) {
    step_time_us = time_us;
}

evtest_rc watch_bench_start(int64_t time_us) {
    step_time_us = time_us;
    return evtest_kit_start(&kit, 1, time_us);
}

bool watch_bench_open(void) {
    evtest_config config = {.system_name = "money", .subsystem = &bench_subsystem, .foreign = &bench_foreign.catalog,
                            .shared = bench_shared, .shared_count = 3, .module = "invoices.watch",
                            .area = bench_area, .area_bytes = sizeof bench_area, .scratch = bench_scratch,
                            .scratch_bytes = sizeof bench_scratch, .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = STEP_BYTES, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0], .need = &need_config};
    if (!foreign_open()) return false;
    refusing = false;
    memset(&world_bank, 0, sizeof world_bank);
    memset(&world_ledger, 0, sizeof world_ledger);
    memset(&world_invoices, 0, sizeof world_invoices);
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *bench_kit(void) {
    return &kit;
}

void watch_bench_refusing(bool value) {
    refusing = value;
}

const watch_raises *watch_bench_raises(void) {
    return evtest_state(&kit.bench, "invoices.watch_raises", NULL);
}

const money_invoices_slice *watch_bench_invoices(void) {
    return evtest_state(&kit.bench, "money.invoices", NULL);
}

money_bank_bank *watch_bench_world_bank(void) {
    return &world_bank;
}

money_ledger_shared_ledger *bench_world_ledger(void) {
    return &world_ledger;
}

money_invoices_slice *bench_world_invoices(void) {
    const money_invoices_slice *slice = watch_bench_invoices();
    if (slice != NULL) memcpy(&world_invoices, slice, sizeof world_invoices);
    return &world_invoices;
}

evtest_rc watch_bench_preset_bank(void) {
    return evtest_kit_preset(&kit, "money.bank", &world_bank, sizeof world_bank);
}

evtest_rc bench_preset_ledger(void) {
    return evtest_kit_preset(&kit, "money.ledger_shared", &world_ledger, sizeof world_ledger);
}

evtest_rc bench_preset_invoices(void) {
    return evtest_kit_preset(&kit, "money.invoices", &world_invoices, sizeof world_invoices);
}

evtest_rc bench_preset_raises(const watch_raises *raises) {
    return evtest_kit_preset(&kit, "invoices.watch_raises", raises, sizeof *raises);
}

void watch_bench_put_request(uint32_t request, uint8_t status) {
    money_bank_request *record = &world_bank.request[request - 1u];
    if (world_bank.n_requests < request) world_bank.n_requests = request;
    memset(record, 0, sizeof *record);
    record->request = request;
    record->status = status;
    record->amount_cents = BENCH_AMOUNT;
}

void bench_put_entry(uint32_t entry, bool voided) {
    if (world_ledger.n_entries < entry) world_ledger.n_entries = entry;
    memset(&world_ledger.entries[entry - 1u], 0, sizeof world_ledger.entries[0]);
    world_ledger.entries[entry - 1u].amount_cents = BENCH_AMOUNT;
    world_ledger.entries[entry - 1u].flags = voided ? LEDGER_SHARED_FLAG_VOIDED : 0;
}
