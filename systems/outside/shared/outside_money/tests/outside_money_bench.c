#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/icash/catalog/icash_catalog.h"
#include "systems/outside/shared/outside_money/tests/outside_money_bench.h"

enum { BENCH_AREA_BYTES = 65536, BENCH_JOURNAL_BYTES = 1048576 };

static _Alignas(8) unsigned char bench_area[BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL_BYTES];
static outside_money_state bench_state;
static evtest_kit kit;
static bool refusing;

static void refuser_on_fact(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (refusing) (void)ev_reserve(out, ICASH_UNSURE, ICASH_UNSURE_BYTES);
}

static const ev_handler refuser_handlers[] = {
    {.kind = OUTSIDE_FOREIGN_POS_GROUP_SET, .least = sizeof(pos_group),
     .entry = &pos_group_set_entry, .handle = refuser_on_fact},
    {.kind = OUTSIDE_FOREIGN_POS_GROUP_DROPPED, .least = sizeof(pos_group_id),
     .entry = &pos_group_dropped_entry, .handle = refuser_on_fact},
    {.kind = OUTSIDE_FOREIGN_POS_CHANGE_SET, .least = sizeof(pos_change_set),
     .entry = &pos_change_set_entry, .handle = refuser_on_fact},
    {.kind = OUTSIDE_FOREIGN_POS_CHANGE_NAMED, .least = sizeof(pos_change_named),
     .entry = &pos_change_named_entry, .handle = refuser_on_fact},
    {.kind = OUTSIDE_FOREIGN_POS_CHANGE_APPLIED, .least = sizeof(pos_change_applied),
     .entry = &pos_change_applied_entry, .handle = refuser_on_fact},
    {.kind = OUTSIDE_FOREIGN_POS_CHANGE_FAILED, .least = sizeof(pos_failure),
     .entry = &pos_change_failed_entry, .handle = refuser_on_fact},
    {.kind = OUTSIDE_FOREIGN_POS_CATEGORY_SET, .least = sizeof(pos_category_set),
     .entry = &pos_category_set_entry, .handle = refuser_on_fact},
    {.kind = OUTSIDE_FOREIGN_POS_CATEGORY_GONE, .least = sizeof(pos_group_id),
     .entry = &pos_category_gone_entry, .handle = refuser_on_fact},
    {.kind = OUTSIDE_FOREIGN_POS_CATEGORY_CHANGE_SET, .least = sizeof(pos_category_change_set),
     .entry = &pos_category_change_set_entry, .handle = refuser_on_fact},
    {.kind = OUTSIDE_FOREIGN_POS_CATEGORY_APPLIED, .least = sizeof(pos_category_applied),
     .entry = &pos_category_applied_entry, .handle = refuser_on_fact},
    {.kind = OUTSIDE_FOREIGN_POS_CATEGORY_FAILED, .least = sizeof(pos_failure),
     .entry = &pos_category_failed_entry, .handle = refuser_on_fact},
    {.kind = OUTSIDE_FOREIGN_POS_CATEGORY_DROPPED, .least = sizeof(pos_group_id),
     .entry = &pos_category_dropped_entry, .handle = refuser_on_fact},
    {.kind = OUTSIDE_FOREIGN_MONEY_SALES_RECEIPT_SET, .least = sizeof(money_sales_receipt),
     .entry = &money_sales_receipt_set_entry, .handle = refuser_on_fact},
    {.kind = OUTSIDE_FOREIGN_MONEY_SALES_TAKEN_UP_TO, .least = sizeof(money_sales_mark),
     .entry = &money_sales_taken_up_to_entry, .handle = refuser_on_fact},
    {.kind = OUTSIDE_FOREIGN_BANK_CARDPAY_SALE_SET, .least = sizeof(bank_cardpay_sale),
     .entry = &bank_cardpay_sale_set_entry, .handle = refuser_on_fact},
    {.kind = OUTSIDE_FOREIGN_BANK_CARDPAY_TAKEN_UP_TO, .least = sizeof(bank_cardpay_mark),
     .entry = &bank_cardpay_taken_up_to_entry, .handle = refuser_on_fact},
    {.kind = OUTSIDE_FOREIGN_BANK_WALLET_BALANCE_SET, .least = sizeof(bank_wallet_balance),
     .entry = &bank_wallet_balance_set_entry, .handle = refuser_on_fact},
    {.kind = OUTSIDE_FOREIGN_BANK_WALLET_TXN_SET, .least = sizeof(bank_wallet_txn),
     .entry = &bank_wallet_txn_set_entry, .handle = refuser_on_fact},
    {.kind = OUTSIDE_FOREIGN_POS_ITEM_SET, .least = sizeof(pos_item_set),
     .entry = &pos_item_set_entry, .handle = refuser_on_fact},
    {.kind = OUTSIDE_FOREIGN_POS_ITEM_GONE, .least = sizeof(pos_key),
     .entry = &pos_item_gone_entry, .handle = refuser_on_fact},
    {.kind = OUTSIDE_FOREIGN_POS_ITEM_DROPPED, .least = sizeof(pos_key),
     .entry = &pos_item_dropped_entry, .handle = refuser_on_fact},
};

static const ev_kind_ref bench_inputs[] = {
    {OUTSIDE_FOREIGN_POS_GROUP_SET, &pos_group_set_entry},
    {OUTSIDE_FOREIGN_POS_GROUP_DROPPED, &pos_group_dropped_entry},
    {OUTSIDE_FOREIGN_POS_CHANGE_SET, &pos_change_set_entry},
    {OUTSIDE_FOREIGN_POS_CHANGE_NAMED, &pos_change_named_entry},
    {OUTSIDE_FOREIGN_POS_CHANGE_APPLIED, &pos_change_applied_entry},
    {OUTSIDE_FOREIGN_POS_CHANGE_FAILED, &pos_change_failed_entry},
    {OUTSIDE_FOREIGN_POS_CATEGORY_SET, &pos_category_set_entry},
    {OUTSIDE_FOREIGN_POS_CATEGORY_GONE, &pos_category_gone_entry},
    {OUTSIDE_FOREIGN_POS_CATEGORY_CHANGE_SET, &pos_category_change_set_entry},
    {OUTSIDE_FOREIGN_POS_CATEGORY_APPLIED, &pos_category_applied_entry},
    {OUTSIDE_FOREIGN_POS_CATEGORY_FAILED, &pos_category_failed_entry},
    {OUTSIDE_FOREIGN_POS_CATEGORY_DROPPED, &pos_category_dropped_entry},
    {OUTSIDE_FOREIGN_MONEY_SALES_RECEIPT_SET, &money_sales_receipt_set_entry},
    {OUTSIDE_FOREIGN_MONEY_SALES_TAKEN_UP_TO, &money_sales_taken_up_to_entry},
    {OUTSIDE_FOREIGN_BANK_CARDPAY_SALE_SET, &bank_cardpay_sale_set_entry},
    {OUTSIDE_FOREIGN_BANK_CARDPAY_TAKEN_UP_TO, &bank_cardpay_taken_up_to_entry},
    {OUTSIDE_FOREIGN_BANK_WALLET_BALANCE_SET, &bank_wallet_balance_set_entry},
    {OUTSIDE_FOREIGN_BANK_WALLET_TXN_SET, &bank_wallet_txn_set_entry},
    {OUTSIDE_FOREIGN_POS_ITEM_SET, &pos_item_set_entry},
    {OUTSIDE_FOREIGN_POS_ITEM_GONE, &pos_item_gone_entry},
    {OUTSIDE_FOREIGN_POS_ITEM_DROPPED, &pos_item_dropped_entry},
};

static const ev_module refuser_module = {.name = "icash.refuser", .handlers = refuser_handlers,
                                         .handler_count = BENCH_FACT_COUNT};

static const ev_instance bench_instances[] = {{.module = &refuser_module}};

static const ev_instance bench_shared[] = {
    {.module = &outside_money_module, .state = &bench_state, .state_bytes = sizeof bench_state},
};

static const ev_subsystem bench_subsystem = {.name = "icash", .catalog = &icash_catalog,
                                             .instances = bench_instances, .instance_count = 1};

bool outside_money_bench_open(void) {
    evtest_config config = {.system_name = "outside", .subsystem = &bench_subsystem, .foreign = &outside_foreign,
                            .shared = bench_shared, .shared_count = 1, .module = "icash.refuser",
                            .area = bench_area, .area_bytes = sizeof bench_area, .system_number = 3};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .inputs = bench_inputs, .input_count = sizeof bench_inputs / sizeof bench_inputs[0]};
    refusing = false;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool outside_money_bench_reset(void) {
    static bool opened;
    if (!opened) {
        opened = outside_money_bench_open();
        return opened;
    }
    refusing = false;
    kit.journal_used = 0;
    return evtest_kit_refold(&kit) == EVTEST_OK;
}

evtest_kit *outside_money_bench_kit(void) {
    return &kit;
}

const outside_money_money *outside_money_bench_state(void) {
    return evtest_state(&kit.bench, "outside.money", NULL);
}

evtest_rc outside_money_bench_preset(const outside_money_money *image) {
    return evtest_kit_preset(&kit, "outside.money", image, sizeof *image);
}

outside_money_money *outside_money_bench_state_to_change(void) {
    return &bench_state.money;
}

void outside_money_bench_refusing(bool value) {
    refusing = value;
}

evtest_rc outside_money_bench_fold_stored(uint16_t kind, const void *bytes, uint32_t length, bool stored) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = BENCH_NOW * 1000000, .stored = stored};
    return evtest_kit_fold(&kit, &event);
}

evtest_rc outside_money_bench_fold(uint16_t kind, const void *bytes, uint32_t length) {
    return outside_money_bench_fold_stored(kind, bytes, length, true);
}

void outside_money_bench_fold_direct(outside_money_money *state, uint16_t kind, const void *bytes) {
    const ev_selector *selector = &outside_money_module.selectors[0];
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        const ev_fold *fold = &selector->folds[index];
        ev_head head = {.len = fold->least, .kind = kind, .seq = 1, .time_us = BENCH_NOW * 1000000};
        if (fold->kind == kind) fold->fold(state, &head, bytes);
    }
}

evtest_rc outside_money_bench_step(uint16_t kind, const void *bytes, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = BENCH_NOW * 1000000, .stored = true};
    return evtest_kit_step(&kit, &event);
}

bool outside_money_bench_is(core_str_t value, const char *expected) {
    return value.len == strlen(expected) && (value.len == 0 || memcmp(value.ptr, expected, value.len) == 0);
}
