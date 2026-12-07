#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/sales/tests/sales_bench.h"
#include "systems/money/money/sales/tests/sales_direct.h"

enum {
    BENCH_AREA_BYTES = 262144,
    BENCH_JOURNAL_BYTES = 12582912,
    BENCH_MICROS = 1000000,
    BENCH_COMPLETE_AFTER_S = 36000,
    BENCH_CASH = 1200,
    BENCH_CARD = 3400,
    BENCH_TIP = 150
};

static _Alignas(8) unsigned char bench_area[BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL_BYTES];
static money_sales_shared_state bench_state;
static money_sales_shared_sales bench_filled;
static evtest_kit kit;
static bool refusing;

static void refuser_on_figures(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (refusing) (void)ev_reserve(out, MONEY_LEDGER_REJECTED, MONEY_LEDGER_REJECTED_BYTES);
}

static const ev_handler refuser_handlers[] = {
    {.kind = MONEY_SALES_NIGHT_FIGURES, .least = sizeof(money_sales_night_figures),
     .entry = &money_sales_night_figures_entry, .handle = refuser_on_figures},
};

static const ev_module refuser_module = {.name = "money.refuser", .handlers = refuser_handlers, .handler_count = 1};

static const ev_instance bench_instances[] = {{.module = &sales_module}, {.module = &refuser_module}};

static const ev_instance bench_shared[] = {
    {.module = &money_sales_shared_module, .state = &bench_state, .state_bytes = sizeof bench_state},
};

static const ev_subsystem bench_subsystem = {.name = "money", .catalog = &money_catalog, .instances = bench_instances,
                                             .instance_count = 2};

static const ev_kind_ref bench_inputs[] = {
    {MONEY_SALES_PUT_RECEIPT, &money_sales_put_receipt_entry},
    {MONEY_SALES_PUT_TAKEN_UP_TO, &money_sales_put_taken_up_to_entry},
};

bool sales_bench_open(void) {
    evtest_config config = {.system_name = "money", .subsystem = &bench_subsystem, .shared = bench_shared,
                            .shared_count = 1, .module = "money.sales", .area = bench_area,
                            .area_bytes = sizeof bench_area, .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0]};
    refusing = false;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *sales_bench_kit(void) {
    return &kit;
}

const money_sales_shared_sales *bench_part(void) {
    return evtest_state(&kit.bench, "money.sales_shared", NULL);
}

bool sales_bench_preset(const money_sales_shared_sales *part) {
    return evtest_kit_preset(&kit, "money.sales_shared", part, sizeof *part) == EVTEST_OK;
}

void sales_bench_refusing(bool value) {
    refusing = value;
}

static evtest_rc step(uint16_t kind, const void *bytes, uint32_t length, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = time_us, .stored = true};
    return evtest_kit_step(&kit, &event);
}

evtest_rc sales_bench_put_at(const money_sales_receipt *receipt, int64_t time_us) {
    return step(MONEY_SALES_PUT_RECEIPT, receipt, sizeof *receipt, time_us);
}

evtest_rc sales_bench_put(const money_sales_receipt *receipt) {
    return sales_bench_put_at(receipt, (int64_t)BENCH_TIME_S * BENCH_MICROS);
}

evtest_rc sales_bench_mark(int64_t up_to_utc) {
    money_sales_mark mark = {.up_to_utc = up_to_utc};
    return step(MONEY_SALES_PUT_TAKEN_UP_TO, &mark, sizeof mark, (int64_t)BENCH_TIME_S * BENCH_MICROS);
}

static evtest_rc store(uint16_t kind, const void *bytes, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = (int64_t)BENCH_TIME_S * BENCH_MICROS,
                          .stored = true};
    return evtest_kit_fold(&kit, &event);
}

evtest_rc bench_store_receipt(const money_sales_receipt *receipt) {
    return store(MONEY_SALES_RECEIPT_SET, receipt, sizeof *receipt);
}

evtest_rc bench_store_totals(int32_t night, int64_t bar, int64_t door) {
    money_sales_night_totals totals = sales_bench_totals_of(night, bar, door);
    return store(MONEY_SALES_NIGHT_TOTALS_SET, &totals, sizeof totals);
}

evtest_rc bench_store_mark(int64_t up_to_utc) {
    money_sales_mark mark = {.up_to_utc = up_to_utc};
    return store(MONEY_SALES_TAKEN_UP_TO, &mark, sizeof mark);
}

bool bench_fill_nights(int32_t first, uint32_t count) {
    memcpy(&bench_filled, bench_part(), sizeof bench_filled);
    for (uint32_t index = 0; index < count; index++) {
        money_sales_night_totals totals = sales_bench_totals_of(first + (int32_t)index, 100, 200);
        direct_fold(&bench_filled, MONEY_SALES_NIGHT_TOTALS_SET, &totals, sizeof totals);
    }
    return sales_bench_preset(&bench_filled);
}

uint32_t sales_bench_count(void) {
    return evtest_output_count(&kit.bench);
}

uint16_t sales_bench_kind(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    return evtest_output(&kit.bench, index, &head, &payload) ? head.kind : EV_NO_KIND;
}

bool sales_bench_output(uint32_t index, void *bytes, uint32_t length) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&kit.bench, index, &head, &payload) || head.len != length) return false;
    memcpy(bytes, payload, length);
    return true;
}

money_sales_rejected bench_rejected_at(uint32_t index) {
    money_sales_rejected rejected;
    memset(&rejected, 0xFF, sizeof rejected);
    if (sales_bench_kind(index) != MONEY_SALES_REJECTED || !sales_bench_output(index, &rejected, sizeof rejected)) {
        rejected.reason = 0xFF;
    }
    return rejected;
}

bool bench_refused_with(uint8_t reason) {
    return sales_bench_count() == 1 && bench_rejected_at(0).reason == reason;
}

bool bench_figures_at(uint32_t index, sales_figures *figures) {
    return sales_bench_kind(index) == MONEY_SALES_NIGHT_FIGURES && sales_bench_output(index, figures, sizeof *figures);
}

bool bench_figures_follow(uint32_t index, int32_t night) {
    static sales_figures published;
    static sales_figures folded;
    if (!bench_figures_at(index, &published) || !sales_night_figures_of(bench_part(), night, &folded)) return false;
    return memcmp(&published, &folded, sizeof folded) == 0;
}

uint32_t sales_bench_count_of(uint16_t kind) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < sales_bench_count(); index++) found += sales_bench_kind(index) == kind ? 1u : 0u;
    return found;
}

int64_t bench_start(int32_t night) {
    return eutime_night_start_utc(night, MONEY_SALES_SHARED_UTC_OFFSET_S);
}

money_sales_receipt sales_bench_receipt(const bench_given *given) {
    money_sales_receipt receipt;
    memset(&receipt, 0, sizeof receipt);
    receipt.receipt = given->receipt;
    receipt.night = given->night;
    receipt.complete_utc = given->status == MONEY_RECEIPT_COMPLETE ? bench_start(given->night) + BENCH_COMPLETE_AFTER_S : 0;
    receipt.cash_cents = BENCH_CASH;
    receipt.card_cents = BENCH_CARD;
    receipt.tip_cents = BENCH_TIP;
    receipt.reg = given->reg;
    receipt.status = given->status;
    receipt.kind = given->kind;
    return receipt;
}

money_sales_receipt bench_sale(uint32_t receipt, int32_t night) {
    bench_given given = {.receipt = receipt, .night = night, .status = MONEY_RECEIPT_COMPLETE,
                         .kind = MONEY_RECEIPT_SALE, .reg = MONEY_REG_BAR};
    return sales_bench_receipt(&given);
}

money_sales_receipt bench_in_state(uint32_t receipt, uint8_t status) {
    bench_given given = {.receipt = receipt, .night = BENCH_NIGHT, .status = status, .kind = MONEY_RECEIPT_SALE,
                         .reg = MONEY_REG_BAR};
    return sales_bench_receipt(&given);
}

void sales_bench_amounts(money_sales_receipt *receipt, const bench_cents *cents) {
    receipt->cash_cents = cents->cash;
    receipt->card_cents = cents->card;
    receipt->other_cents = cents->other;
    receipt->tip_cents = cents->tip;
}

money_sales_night_totals sales_bench_totals_of(int32_t night, int64_t bar, int64_t door) {
    money_sales_night_totals totals;
    memset(&totals, 0, sizeof totals);
    totals.night = night;
    totals.bar_cents = bar;
    totals.door_cents = door;
    return totals;
}

bool bench_income_balances(const money_sales_shared_night *night) {
    return night->bar_cents + night->door_cents + night->other_reg_cents ==
           night->cash_cents + night->card_cents + night->other_pay_cents - night->tip_cents;
}
