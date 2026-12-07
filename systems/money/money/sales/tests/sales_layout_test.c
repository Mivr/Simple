#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/money/money/sales/tests/sales_bench.h"

static const ev_entry *entry_of(uint16_t kind) {
    return evcat_entry(&money_catalog, kind);
}

static void t_payload_sizes_are_fixed(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(money_sales_receipt), 40);
    CHECK_EQ_U64(test, sizeof(money_sales_night_totals), 24);
    CHECK_EQ_U64(test, sizeof(money_sales_mark), 8);
    CHECK_EQ_U64(test, sizeof(money_sales_rejected), 16);
    CHECK_EQ_U64(test, sizeof(money_sales_night_figures), 8);
    CHECK_EQ_U64(test, sizeof(sales_figures), 392);
}

static void t_receipt_offsets_are_fixed(ctest_t *test) {
    CHECK_EQ_U64(test, offsetof(money_sales_receipt, receipt), 0);
    CHECK_EQ_U64(test, offsetof(money_sales_receipt, night), 4);
    CHECK_EQ_U64(test, offsetof(money_sales_receipt, complete_utc), 8);
    CHECK_EQ_U64(test, offsetof(money_sales_receipt, cash_cents), 16);
    CHECK_EQ_U64(test, offsetof(money_sales_receipt, card_cents), 20);
    CHECK_EQ_U64(test, offsetof(money_sales_receipt, other_cents), 24);
    CHECK_EQ_U64(test, offsetof(money_sales_receipt, tip_cents), 28);
    CHECK_EQ_U64(test, offsetof(money_sales_receipt, reg), 32);
    CHECK_EQ_U64(test, offsetof(money_sales_receipt, status), 33);
    CHECK_EQ_U64(test, offsetof(money_sales_receipt, kind), 34);
    CHECK_EQ_U64(test, offsetof(money_sales_receipt, reserved), 35);
}

static void t_totals_mark_and_rejected_offsets_are_fixed(ctest_t *test) {
    CHECK_EQ_U64(test, offsetof(money_sales_night_totals, night), 0);
    CHECK_EQ_U64(test, offsetof(money_sales_night_totals, reserved), 4);
    CHECK_EQ_U64(test, offsetof(money_sales_night_totals, bar_cents), 8);
    CHECK_EQ_U64(test, offsetof(money_sales_night_totals, door_cents), 16);
    CHECK_EQ_U64(test, offsetof(money_sales_mark, up_to_utc), 0);
    CHECK_EQ_U64(test, offsetof(money_sales_rejected, receipt), 0);
    CHECK_EQ_U64(test, offsetof(money_sales_rejected, night), 4);
    CHECK_EQ_U64(test, offsetof(money_sales_rejected, command), 8);
    CHECK_EQ_U64(test, offsetof(money_sales_rejected, reason), 10);
    CHECK_EQ_U64(test, offsetof(money_sales_rejected, reserved), 11);
    CHECK_EQ_U64(test, offsetof(money_sales_night_figures, source), 4);
    CHECK_EQ_U64(test, offsetof(money_sales_night_figures, final), 5);
    CHECK_EQ_U64(test, offsetof(money_sales_night_figures, hours), 6);
}

static void t_night_record_layout_is_fixed(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(money_sales_shared_night), 640);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_night, source), 4);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_night, totals_dropped), 5);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_night, receipts), 8);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_night, refunds), 12);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_night, voided), 16);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_night, open), 20);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_night, refused), 24);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_night, bar_cents), 32);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_night, door_cents), 40);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_night, other_reg_cents), 48);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_night, cash_cents), 56);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_night, card_cents), 64);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_night, other_pay_cents), 72);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_night, tip_cents), 80);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_night, open_cents), 88);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_night, split), 96);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_night, hours), 256);
}

static void t_split_and_hour_layouts_are_fixed(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(money_sales_shared_split), 40);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_split, cash_cents), 0);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_split, card_cents), 8);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_split, other_cents), 16);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_split, tip_cents), 24);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_split, refund_cents), 32);
    CHECK_EQ_U64(test, sizeof(money_sales_hour), 8);
    CHECK_EQ_U64(test, offsetof(money_sales_hour, receipts), 0);
    CHECK_EQ_U64(test, offsetof(money_sales_hour, reserved), 2);
    CHECK_EQ_U64(test, offsetof(money_sales_hour, cents), 4);
    CHECK_EQ_U64(test, sizeof(((money_sales_shared_night *)0)->split), 160);
    CHECK_EQ_U64(test, sizeof(((money_sales_shared_night *)0)->hours), 384);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_night, split[MONEY_SALES_SHARED_LANE_BAR][MONEY_SALES_SHARED_PART_AFTER_MIDNIGHT]),
                 216);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_night, hours[MONEY_SALES_SHARED_LANE_BAR][0]), 448);
    CHECK_EQ_U64(test, offsetof(sales_figures, hours[MONEY_SALES_SHARED_HOURS]), 8 + 192);
}

static void t_month_record_layout_is_fixed(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(money_sales_shared_month), 48);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_month, cash_cents), 0);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_month, refund_cents), 32);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_month, nights), 40);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_month, reserved), 44);
}

static void t_kept_record_layout_is_fixed(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(money_sales_shared_kept), 40);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_kept, receipt), 0);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_kept, night), 4);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_kept, complete_utc), 8);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_kept, cash_cents), 16);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_kept, card_cents), 20);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_kept, other_cents), 24);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_kept, tip_cents), 28);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_kept, reg), 32);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_kept, status), 33);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_kept, kind), 34);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_kept, reserved), 35);
}

static void t_slice_layout_is_fixed(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(money_sales_shared_sales), 819232);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_sales, nights), 0);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_sales, kept), 655360);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_sales, taken_up_to_utc), 819200);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_sales, n_nights), 819208);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_sales, n_kept), 819212);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_sales, kept_next), 819216);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_sales, frozen_up_to_night), 819220);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_sales, n_rejected), 819224);
    CHECK_EQ_U64(test, offsetof(money_sales_shared_sales, reserved), 819228);
}

static void t_type_table_is_valid(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&money_catalog, &report), EVCAT_OK);
    for (uint16_t kind = MONEY_SALES_PUT_RECEIPT; kind <= MONEY_SALES_NIGHT_FIGURES; kind++) {
        CHECK(test, entry_of(kind) != NULL);
        CHECK_EQ_I64(test, evcat_entry_check(entry_of(kind), &report), EVCAT_OK);
    }
}

static void t_commands_are_ephemeral_facts_durable_in_the_money_range(ctest_t *test) {
    for (uint16_t kind = MONEY_SALES_PUT_RECEIPT; kind <= MONEY_SALES_NIGHT_FIGURES; kind++) {
        const ev_entry *entry = entry_of(kind);
        CHECK(test, entry != NULL && strncmp(entry->name, "money.sales_", 12) == 0);
        CHECK(test, entry != NULL && entry->border == EV_EXTERNAL && entry->use == EV_CONSUMED);
    }
    CHECK(test, strncmp(entry_of(MONEY_SALES_PUT_RECEIPT)->name, "money.sales_put_", 16) == 0);
    CHECK(test, strncmp(entry_of(MONEY_SALES_PUT_TAKEN_UP_TO)->name, "money.sales_put_", 16) == 0);
}

static void t_type_ids_are_the_contract_ids(ctest_t *test) {
    CHECK_EQ_U64(test, MONEY_SALES_PUT_RECEIPT, 4096);
    CHECK_EQ_U64(test, MONEY_SALES_PUT_TAKEN_UP_TO, 4097);
    CHECK_EQ_U64(test, MONEY_SALES_RECEIPT_SET, 4098);
    CHECK_EQ_U64(test, MONEY_SALES_NIGHT_TOTALS_SET, 4099);
    CHECK_EQ_U64(test, MONEY_SALES_NIGHT_TOTALS_DROPPED, 4100);
    CHECK_EQ_U64(test, MONEY_SALES_TAKEN_UP_TO, 4101);
    CHECK_EQ_U64(test, MONEY_SALES_REJECTED, 4102);
    CHECK_EQ_U64(test, MONEY_SALES_NIGHT_FIGURES, 4103);
}

static void t_rows_carry_their_payload_size_and_name(ctest_t *test) {
    CHECK_EQ_U64(test, entry_of(MONEY_SALES_PUT_RECEIPT)->fixed_bytes, sizeof(money_sales_receipt));
    CHECK_EQ_U64(test, entry_of(MONEY_SALES_RECEIPT_SET)->fixed_bytes, sizeof(money_sales_receipt));
    CHECK_EQ_U64(test, entry_of(MONEY_SALES_NIGHT_TOTALS_DROPPED)->fixed_bytes, sizeof(money_sales_night_totals));
    CHECK_EQ_U64(test, entry_of(MONEY_SALES_PUT_TAKEN_UP_TO)->fixed_bytes, sizeof(money_sales_mark));
    CHECK_EQ_U64(test, entry_of(MONEY_SALES_TAKEN_UP_TO)->fixed_bytes, sizeof(money_sales_mark));
    CHECK_EQ_U64(test, entry_of(MONEY_SALES_REJECTED)->fixed_bytes, sizeof(money_sales_rejected));
    CHECK_EQ_U64(test, entry_of(MONEY_SALES_NIGHT_FIGURES)->fixed_bytes, sizeof(money_sales_night_figures));
    CHECK_EQ_U64(test, evcat_payload_max(entry_of(MONEY_SALES_NIGHT_FIGURES)), SALES_FIGURES_BYTES);
    CHECK_EQ_STR(test, entry_of(MONEY_SALES_PUT_RECEIPT)->name, "money.sales_put_receipt");
    CHECK_EQ_STR(test, entry_of(MONEY_SALES_NIGHT_TOTALS_DROPPED)->name, "money.sales_night_totals_dropped");
    CHECK_EQ_STR(test, entry_of(MONEY_SALES_REJECTED)->name, "money.sales_rejected");
    CHECK_EQ_STR(test, entry_of(MONEY_SALES_NIGHT_FIGURES)->name, "money.sales_night_figures");
}

static void t_module_declares_two_handlers_one_read_and_no_fold(ctest_t *test) {
    CHECK_EQ_STR(test, sales_module.name, "money.sales");
    CHECK_EQ_U64(test, sales_module.handler_count, 2);
    CHECK_EQ_U64(test, sales_module.handlers[0].least, sizeof(money_sales_receipt));
    CHECK_EQ_U64(test, sales_module.handlers[1].least, sizeof(money_sales_mark));
    CHECK_EQ_U64(test, sales_module.selector_count, 0);
    CHECK_EQ_U64(test, sales_module.read_count, 1);
    CHECK_EQ_STR(test, sales_module.reads[0].selector, "money.sales_shared");
    CHECK_EQ_U64(test, sales_module.reads[0].bytes, MONEY_SALES_SHARED_STATE_BYTES);
    CHECK_EQ_U64(test, sales_module.state_bytes, 0);
    CHECK_EQ_U64(test, sales_module.scratch_bytes, 0);
}

static void t_module_wiring_validates_in_its_subsystem(ctest_t *test) {
    CHECK(test, sales_bench_open());
    CHECK(test, bench_part() != NULL);
    CHECK_EQ_U64(test, bench_part()->n_nights, 0);
}

CTEST_SUITE("sales_layout",
            {"payload_sizes_are_fixed", t_payload_sizes_are_fixed},
            {"receipt_offsets_are_fixed", t_receipt_offsets_are_fixed},
            {"totals_mark_and_rejected_offsets_are_fixed", t_totals_mark_and_rejected_offsets_are_fixed},
            {"night_record_layout_is_fixed", t_night_record_layout_is_fixed},
            {"split_and_hour_layouts_are_fixed", t_split_and_hour_layouts_are_fixed},
            {"month_record_layout_is_fixed", t_month_record_layout_is_fixed},
            {"kept_record_layout_is_fixed", t_kept_record_layout_is_fixed},
            {"slice_layout_is_fixed", t_slice_layout_is_fixed},
            {"type_table_is_valid", t_type_table_is_valid},
            {"commands_are_ephemeral_facts_durable_in_the_money_range",
             t_commands_are_ephemeral_facts_durable_in_the_money_range},
            {"type_ids_are_the_contract_ids", t_type_ids_are_the_contract_ids},
            {"rows_carry_their_payload_size_and_name", t_rows_carry_their_payload_size_and_name},
            {"module_declares_two_handlers_one_read_and_no_fold", t_module_declares_two_handlers_one_read_and_no_fold},
            {"module_wiring_validates_in_its_subsystem", t_module_wiring_validates_in_its_subsystem})
