#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/shared/money_sales_shared/tests/money_sales_shared_bench.h"

enum {
    BENCH_AREA_BYTES = 65536,
    BENCH_JOURNAL_BYTES = 8388608,
    BENCH_TIME_US = 1000,
    BENCH_COMPLETE_AFTER_S = 36000,
    BENCH_RECEIPTS_PER_NIGHT = 1024,
    BENCH_CASH = 1200,
    BENCH_CARD = 3400,
    BENCH_TIP = 150
};

static _Alignas(8) unsigned char bench_area[BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL_BYTES];
static money_sales_shared_state bench_state;
static evtest_kit kit;
static bool refusing;

static void refuser_on_fact(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (refusing) (void)ev_reserve(out, MONEY_LEDGER_REJECTED, MONEY_LEDGER_REJECTED_BYTES);
}

static const ev_handler refuser_handlers[] = {
    {.kind = MONEY_SALES_RECEIPT_SET, .least = sizeof(money_sales_receipt), .entry = &money_sales_receipt_set_entry,
     .handle = refuser_on_fact},
    {.kind = MONEY_SALES_NIGHT_TOTALS_SET, .least = sizeof(money_sales_night_totals),
     .entry = &money_sales_night_totals_set_entry, .handle = refuser_on_fact},
    {.kind = MONEY_SALES_NIGHT_TOTALS_DROPPED, .least = sizeof(money_sales_night_totals),
     .entry = &money_sales_night_totals_dropped_entry, .handle = refuser_on_fact},
    {.kind = MONEY_SALES_TAKEN_UP_TO, .least = sizeof(money_sales_mark), .entry = &money_sales_taken_up_to_entry,
     .handle = refuser_on_fact},
    {.kind = MONEY_SALES_REJECTED, .least = sizeof(money_sales_rejected), .entry = &money_sales_rejected_entry,
     .handle = refuser_on_fact},
};

static const ev_module refuser_module = {.name = "money.refuser", .handlers = refuser_handlers, .handler_count = 5};

static const ev_instance bench_instances[] = {{.module = &refuser_module}};

static const ev_instance bench_shared[] = {
    {.module = &money_sales_shared_module, .state = &bench_state, .state_bytes = sizeof bench_state},
};

static const ev_subsystem bench_subsystem = {.name = "money", .catalog = &money_catalog, .instances = bench_instances,
                                             .instance_count = 1};

static const ev_kind_ref bench_inputs[] = {
    {MONEY_SALES_RECEIPT_SET, &money_sales_receipt_set_entry},
    {MONEY_SALES_NIGHT_TOTALS_SET, &money_sales_night_totals_set_entry},
    {MONEY_SALES_NIGHT_TOTALS_DROPPED, &money_sales_night_totals_dropped_entry},
    {MONEY_SALES_TAKEN_UP_TO, &money_sales_taken_up_to_entry},
    {MONEY_SALES_REJECTED, &money_sales_rejected_entry},
};

bool sales_shared_bench_open(void) {
    evtest_config config = {.system_name = "money", .subsystem = &bench_subsystem, .shared = bench_shared,
                            .shared_count = 1, .module = "money.refuser", .area = bench_area,
                            .area_bytes = sizeof bench_area, .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0]};
    refusing = false;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *sales_shared_bench_kit(void) {
    return &kit;
}

const money_sales_shared_sales *bench_sales(void) {
    return evtest_state(&kit.bench, "money.sales_shared", NULL);
}

money_sales_shared_sales *bench_sales_to_change(void) {
    return &bench_state.sales;
}

void sales_shared_bench_refusing(bool value) {
    refusing = value;
}

bool sales_shared_bench_refold(void) {
    return evtest_kit_refold(&kit) == EVTEST_OK;
}

bool sales_shared_bench_preset(const money_sales_shared_sales *state) {
    return evtest_kit_preset(&kit, "money.sales_shared", state, sizeof *state) == EVTEST_OK;
}

evtest_rc sales_shared_bench_fold(uint16_t kind, const void *bytes, uint32_t length, bool stored) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = BENCH_TIME_US, .stored = stored};
    return evtest_kit_fold(&kit, &event);
}

void bench_direct_into(money_sales_shared_sales *state, uint16_t kind, const void *bytes, uint32_t length) {
    const ev_selector *selector = &money_sales_shared_module.selectors[0];
    ev_head head = {.len = length, .kind = kind, .time_us = BENCH_TIME_US};
    for (uint32_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) selector->folds[index].fold(state, &head, bytes);
    }
}

void sales_shared_bench_direct(uint16_t kind, const void *bytes, uint32_t length) {
    bench_direct_into(&bench_state.sales, kind, bytes, length);
}

evtest_rc sales_shared_bench_step(uint16_t kind, const void *bytes, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = BENCH_TIME_US, .stored = true};
    return evtest_kit_step(&kit, &event);
}

evtest_rc bench_put(const money_sales_receipt *receipt) {
    return sales_shared_bench_fold(MONEY_SALES_RECEIPT_SET, receipt, sizeof *receipt, true);
}

evtest_rc bench_put_step(const money_sales_receipt *receipt) {
    return sales_shared_bench_step(MONEY_SALES_RECEIPT_SET, receipt, sizeof *receipt);
}

evtest_rc bench_totals(int32_t night, int64_t bar, int64_t door) {
    money_sales_night_totals totals = bench_totals_of(night, bar, door);
    return sales_shared_bench_fold(MONEY_SALES_NIGHT_TOTALS_SET, &totals, sizeof totals, true);
}

evtest_rc bench_dropped(int32_t night) {
    money_sales_night_totals totals = bench_totals_of(night, 0, 0);
    return sales_shared_bench_fold(MONEY_SALES_NIGHT_TOTALS_DROPPED, &totals, sizeof totals, true);
}

evtest_rc sales_shared_bench_mark(int64_t up_to_utc) {
    money_sales_mark mark = {.up_to_utc = up_to_utc};
    return sales_shared_bench_fold(MONEY_SALES_TAKEN_UP_TO, &mark, sizeof mark, true);
}

evtest_rc sales_shared_bench_rejected(uint32_t receipt, int32_t night, uint8_t reason) {
    money_sales_rejected rejected = {.receipt = receipt, .night = night, .command = MONEY_SALES_COMMAND_RECEIPT,
                                     .reason = reason};
    return sales_shared_bench_fold(MONEY_SALES_REJECTED, &rejected, sizeof rejected, true);
}

int64_t sales_shared_bench_start(int32_t night) {
    return eutime_night_start_utc(night, MONEY_SALES_SHARED_UTC_OFFSET_S);
}

money_sales_night_totals bench_totals_of(int32_t night, int64_t bar, int64_t door) {
    money_sales_night_totals totals;
    memset(&totals, 0, sizeof totals);
    totals.night = night;
    totals.bar_cents = bar;
    totals.door_cents = door;
    return totals;
}

money_sales_receipt bench_receipt(const bench_given_receipt *given) {
    money_sales_receipt receipt;
    memset(&receipt, 0, sizeof receipt);
    receipt.receipt = given->receipt;
    receipt.night = given->night;
    receipt.complete_utc = given->status == MONEY_RECEIPT_COMPLETE ? sales_shared_bench_start(given->night) + BENCH_COMPLETE_AFTER_S : 0;
    receipt.cash_cents = BENCH_CASH;
    receipt.card_cents = BENCH_CARD;
    receipt.tip_cents = BENCH_TIP;
    receipt.reg = given->reg;
    receipt.status = given->status;
    receipt.kind = given->kind;
    return receipt;
}

money_sales_receipt sales_shared_bench_sale(uint32_t receipt, int32_t night) {
    bench_given_receipt given = {.receipt = receipt, .night = night, .status = MONEY_RECEIPT_COMPLETE,
                                 .kind = MONEY_RECEIPT_SALE, .reg = MONEY_REG_BAR};
    return bench_receipt(&given);
}

money_sales_receipt sales_shared_bench_sale_at(uint32_t receipt, int32_t night, uint8_t reg, int64_t after_start_s) {
    money_sales_receipt sale = sales_shared_bench_sale(receipt, night);
    sale.reg = reg;
    sale.complete_utc = sales_shared_bench_start(night) + after_start_s;
    return sale;
}

void bench_amounts(money_sales_receipt *receipt, const bench_cents *cents) {
    receipt->cash_cents = cents->cash;
    receipt->card_cents = cents->card;
    receipt->other_cents = cents->other;
    receipt->tip_cents = cents->tip;
}

evtest_rc sales_shared_bench_fill_nights(int32_t first, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        evtest_rc result = bench_totals(first + (int32_t)index, 100, 200);
        if (result != EVTEST_OK) return result;
    }
    return EVTEST_OK;
}

evtest_rc bench_put_receipts(uint32_t first, uint32_t count) {
    for (uint32_t receipt = first; receipt < first + count; receipt++) {
        money_sales_receipt sale = sales_shared_bench_sale(receipt, BENCH_NIGHT + (int32_t)((receipt - 1u) / BENCH_RECEIPTS_PER_NIGHT));
        evtest_rc result = bench_put(&sale);
        if (result != EVTEST_OK) return result;
    }
    return EVTEST_OK;
}

evtest_rc bench_put_one_per_night(uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        money_sales_receipt sale = sales_shared_bench_sale(index + 1u, BENCH_FIRST_NIGHT + (int32_t)index);
        evtest_rc result = bench_put(&sale);
        if (result != EVTEST_OK) return result;
    }
    return EVTEST_OK;
}

bool sales_shared_bench_income_balances(const money_sales_shared_night *night) {
    return night->bar_cents + night->door_cents + night->other_reg_cents ==
           night->cash_cents + night->card_cents + night->other_pay_cents - night->tip_cents;
}
