#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/bank/payreq/tests/payreq_bench.h"
#include "systems/money/bank/payreq/tests/payreq_sales.h"

enum {
    AREA_BYTES = 65536,
    STEP_BYTES = 32768,
    JOURNAL_BYTES = 33554432,
    HANDLERS_MAX = 24,
    EMITS_MAX = 8,
    CROSS_FIXED = 3,
    INPUT_SALES_MARK = 7
};

static _Alignas(8) unsigned char bench_area[AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char bench_scratch[sizeof(payreq_raises)];
static payreq_state bench_payreq_state;
static money_bank_state bench_bank_state;
static money_invoices_state bench_invoices_state;
static money_ledger_shared_state bench_ledger_state;
static money_sales_shared_state bench_sales_state;
static money_invoices_slice world_invoices;
static money_ledger_shared_ledger world_ledger;
static money_sales_shared_sales world_sales;
static money_bank_bank world_bank;
static evtest_kit kit;
static bool refusing;
static ev_handler variant_handlers[HANDLERS_MAX];
static ev_emit variant_request_emits[EMITS_MAX];
static ev_module variant_module;
static payreq_sales_foreign bench_foreign;
static int64_t step_time_us;
static uint16_t cross_kinds[] = {BANK_CARDPAY_SALE_SET, BANK_CARDPAY_TAKEN_UP_TO, BANK_CARDPAY_REJECTED, 0, 0, 0, 0, 0};

clockwake_need payreq_bench_need(int64_t time_us) {
    payreq_world world = {.raises = &bench_payreq_state.raises, .bank = &bench_bank_state.bank,
                          .sales = &bench_sales_state.sales};
    return payreq_need(&world, time_us);
}

static evtest_need bench_need(const evtest *bench, void *context, bool time_known) {
    const int64_t *step_time = context;
    clockwake_need need = payreq_bench_need(time_known ? *step_time : INT64_MIN);
    evtest_need judged = {.seconds = need.seconds, .data_time = need.data_time};
    (void)bench;
    return judged;
}

static const evtest_need_config need_config = {
    .need = bench_need, .context = &step_time_us, .wake_selector = "bank.payreq_raises",
    .wake_offset = offsetof(payreq_raises, wake_s), .tick_kind = BANK_CLOCK_TICK, .wake_kind = BANK_CLOCK_WAKE,
    .cross_kinds = cross_kinds, .cross_count = sizeof cross_kinds / sizeof cross_kinds[0]};

static void refuser_on_raise(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (refusing) (void)ev_reserve(out, BANK_PAYREQ_ADDED, 8);
}

static const ev_entry *const refuser_slots[] = {&notify_raise_entry};

static const ev_handler refuser_handlers[] = {
    {.kind = EV_SCOPE_SLOT * EV_SCOPE_KINDS, .least = sizeof(notify_raise), .entry = &notify_raise_entry,
     .handle = refuser_on_raise},
};

static const ev_module refuser_module = {.name = "bank.refuser", .handlers = refuser_handlers, .handler_count = 1,
                                         .slots = refuser_slots, .slot_count = 1};

static const ev_selector invoices_selectors[] = {{.name = "money.invoices", .bytes = sizeof(money_invoices_slice)}};
static const ev_selector ledger_selectors[] = {
    {.name = "money.ledger_shared", .bytes = sizeof(money_ledger_shared_ledger)}};
static const ev_selector sales_selectors[] = {{.name = "money.sales_shared", .bytes = sizeof(money_sales_shared_sales)}};

static const ev_module invoices_standin = {.name = "money.invoices", .selectors = invoices_selectors,
                                           .selector_count = 1, .state_bytes = sizeof(money_invoices_state)};
static const ev_module ledger_standin = {.name = "money.ledger_shared", .selectors = ledger_selectors,
                                         .selector_count = 1, .state_bytes = sizeof(money_ledger_shared_state)};
static const ev_module sales_standin = {.name = "money.sales_shared", .selectors = sales_selectors,
                                        .selector_count = 1, .state_bytes = sizeof(money_sales_shared_state)};

static const ev_instance bench_instances[] = {
    {.module = &variant_module, .state = &bench_payreq_state, .state_bytes = sizeof bench_payreq_state},
    {.module = &refuser_module},
};

static const ev_instance bench_shared[] = {
    {.module = &money_bank_module, .state = &bench_bank_state, .state_bytes = sizeof bench_bank_state},
    {.module = &invoices_standin, .state = &bench_invoices_state, .state_bytes = sizeof bench_invoices_state},
    {.module = &ledger_standin, .state = &bench_ledger_state, .state_bytes = sizeof bench_ledger_state},
    {.module = &sales_standin, .state = &bench_sales_state, .state_bytes = sizeof bench_sales_state},
};

static const ev_subsystem bench_subsystem = {.name = "bank", .catalog = &bank_catalog, .instances = bench_instances,
                                             .instance_count = 2};

static ev_kind_ref bench_inputs[] = {
    {BANK_PAYREQ_REQUEST, &bank_payreq_request_entry},
    {BANK_PAYREQ_MARK_PAID, &bank_payreq_mark_paid_entry},
    {BANK_PAYREQ_CANCEL, &bank_payreq_cancel_entry},
    {BANK_CLOCK_TICK, &clock_tick_entry},
    {MONEY_FOREIGN_NOTIFY_OPENED, &notify_opened_entry},
    {MONEY_FOREIGN_NOTIFY_REJECTED, &notify_rejected_entry},
    {BANK_CARDPAY_TAKEN_UP_TO, &bank_cardpay_taken_up_to_entry},
    {0, &money_sales_taken_up_to_entry},
};

static void build_variant(void) {
    uint16_t kept = 0;
    variant_module = payreq_module;
    memcpy(variant_handlers, payreq_module.handlers, sizeof(ev_handler) * payreq_module.handler_count);
    for (uint16_t row = 0; row < payreq_module.handler_count; row++) {
        if (variant_handlers[row].kind != BANK_PAYREQ_REQUEST) continue;
        for (uint16_t emit = 0; emit < variant_handlers[row].emit_count; emit++) {
            if (variant_handlers[row].emits[emit].kind == INVOICES_SET_PAYMENT) continue;
            variant_request_emits[kept++] = variant_handlers[row].emits[emit];
        }
        variant_handlers[row].emits = variant_request_emits;
        variant_handlers[row].emit_count = kept;
    }
    variant_module.handlers = variant_handlers;
}

static bool foreign_open(void) {
    if (!payreq_sales_foreign_open(&bench_foreign, &money_foreign)) return false;
    for (uint16_t bind = PAYREQ_BIND_RECEIPT_SET; bind <= PAYREQ_BIND_SALES_REJECTED; bind++) {
        cross_kinds[CROSS_FIXED - PAYREQ_BIND_RECEIPT_SET + bind] = payreq_sales_kind(&bench_foreign, bind);
    }
    bench_inputs[INPUT_SALES_MARK].kind = payreq_sales_kind(&bench_foreign, PAYREQ_BIND_TAKEN_UP_TO);
    return true;
}

bool payreq_bench_open(void) {
    evtest_config config = {.system_name = "money", .subsystem = &bench_subsystem, .foreign = &bench_foreign.catalog,
                            .shared = bench_shared, .shared_count = 4, .module = "bank.payreq", .area = bench_area,
                            .area_bytes = sizeof bench_area, .scratch = bench_scratch,
                            .scratch_bytes = sizeof bench_scratch, .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = STEP_BYTES, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0], .need = &need_config};
    if (!foreign_open()) return false;
    build_variant();
    refusing = false;
    memset(&world_invoices, 0, sizeof world_invoices);
    memset(&world_ledger, 0, sizeof world_ledger);
    memset(&world_sales, 0, sizeof world_sales);
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_rc payreq_bench_kit_step(const evtest_event *event) {
    step_time_us = event->time_us;
    return evtest_kit_step(&kit, event);
}

evtest_rc payreq_bench_start(int64_t time_us) {
    step_time_us = time_us;
    return evtest_kit_start(&kit, 1, time_us);
}

uint16_t payreq_bench_sales_kind(uint16_t bind) {
    return payreq_sales_kind(&bench_foreign, bind);
}

evtest_kit *payreq_bench_kit(void) {
    return &kit;
}

void payreq_bench_refusing(bool value) {
    refusing = value;
}

const payreq_raises *payreq_bench_raises(void) {
    return evtest_state(&kit.bench, "bank.payreq_raises", NULL);
}

const payreq_reasons *bench_reasons(void) {
    return evtest_state(&kit.bench, "bank.payreq_reasons", NULL);
}

const money_bank_bank *bench_bank(void) {
    return evtest_state(&kit.bench, "money.bank", NULL);
}

const ev_module *bench_variant(void) {
    return &variant_module;
}

money_invoices_slice *payreq_bench_invoices(void) {
    return &world_invoices;
}

money_ledger_shared_ledger *payreq_bench_ledger(void) {
    return &world_ledger;
}

money_sales_shared_sales *payreq_bench_sales(void) {
    return &world_sales;
}

money_bank_bank *bench_world_bank(void) {
    const money_bank_bank *bank = bench_bank();
    if (bank != NULL) memcpy(&world_bank, bank, sizeof world_bank);
    return &world_bank;
}

evtest_rc bench_preset_bank(void) {
    return evtest_kit_preset(&kit, "money.bank", &world_bank, sizeof world_bank);
}

evtest_rc payreq_bench_preset_invoices(void) {
    return evtest_kit_preset(&kit, "money.invoices", &world_invoices, sizeof world_invoices);
}

evtest_rc payreq_bench_preset_ledger(void) {
    return evtest_kit_preset(&kit, "money.ledger_shared", &world_ledger, sizeof world_ledger);
}

evtest_rc bench_preset_sales(void) {
    return evtest_kit_preset(&kit, "money.sales_shared", &world_sales, sizeof world_sales);
}
