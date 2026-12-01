#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/sales/sales.h"

rx_wiring_t sfx_module_wiring(void);
const ev_type_t *sfx_row(uint16_t id);

static void t_payload_sizes_are_fixed(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(sales_receipt_t), 40);
    CHECK_EQ_U64(t, sizeof(sales_night_totals_t), 24);
    CHECK_EQ_U64(t, sizeof(sales_taken_up_to_t), 8);
    CHECK_EQ_U64(t, sizeof(sales_rejected_t), 16);
}

static void t_receipt_offsets_are_fixed(ctest_t *t) {
    CHECK_EQ_U64(t, offsetof(sales_receipt_t, receipt), 0);
    CHECK_EQ_U64(t, offsetof(sales_receipt_t, night), 4);
    CHECK_EQ_U64(t, offsetof(sales_receipt_t, complete_utc), 8);
    CHECK_EQ_U64(t, offsetof(sales_receipt_t, cash_cents), 16);
    CHECK_EQ_U64(t, offsetof(sales_receipt_t, card_cents), 20);
    CHECK_EQ_U64(t, offsetof(sales_receipt_t, other_cents), 24);
    CHECK_EQ_U64(t, offsetof(sales_receipt_t, tip_cents), 28);
    CHECK_EQ_U64(t, offsetof(sales_receipt_t, reg), 32);
    CHECK_EQ_U64(t, offsetof(sales_receipt_t, status), 33);
    CHECK_EQ_U64(t, offsetof(sales_receipt_t, kind), 34);
    CHECK_EQ_U64(t, offsetof(sales_receipt_t, reserved), 35);
}

static void t_totals_mark_and_rejected_offsets_are_fixed(ctest_t *t) {
    CHECK_EQ_U64(t, offsetof(sales_night_totals_t, night), 0);
    CHECK_EQ_U64(t, offsetof(sales_night_totals_t, reserved), 4);
    CHECK_EQ_U64(t, offsetof(sales_night_totals_t, bar_cents), 8);
    CHECK_EQ_U64(t, offsetof(sales_night_totals_t, door_cents), 16);
    CHECK_EQ_U64(t, offsetof(sales_taken_up_to_t, up_to_utc), 0);
    CHECK_EQ_U64(t, offsetof(sales_rejected_t, receipt), 0);
    CHECK_EQ_U64(t, offsetof(sales_rejected_t, night), 4);
    CHECK_EQ_U64(t, offsetof(sales_rejected_t, command), 8);
    CHECK_EQ_U64(t, offsetof(sales_rejected_t, reason), 10);
    CHECK_EQ_U64(t, offsetof(sales_rejected_t, reserved), 11);
}

static void t_night_record_layout_is_fixed(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(sales_night_t), 640);
    CHECK_EQ_U64(t, offsetof(sales_night_t, source), 4);
    CHECK_EQ_U64(t, offsetof(sales_night_t, totals_dropped), 5);
    CHECK_EQ_U64(t, offsetof(sales_night_t, receipts), 8);
    CHECK_EQ_U64(t, offsetof(sales_night_t, refunds), 12);
    CHECK_EQ_U64(t, offsetof(sales_night_t, voided), 16);
    CHECK_EQ_U64(t, offsetof(sales_night_t, open), 20);
    CHECK_EQ_U64(t, offsetof(sales_night_t, refused), 24);
    CHECK_EQ_U64(t, offsetof(sales_night_t, bar_cents), 32);
    CHECK_EQ_U64(t, offsetof(sales_night_t, door_cents), 40);
    CHECK_EQ_U64(t, offsetof(sales_night_t, other_reg_cents), 48);
    CHECK_EQ_U64(t, offsetof(sales_night_t, cash_cents), 56);
    CHECK_EQ_U64(t, offsetof(sales_night_t, card_cents), 64);
    CHECK_EQ_U64(t, offsetof(sales_night_t, other_pay_cents), 72);
    CHECK_EQ_U64(t, offsetof(sales_night_t, tip_cents), 80);
    CHECK_EQ_U64(t, offsetof(sales_night_t, open_cents), 88);
    CHECK_EQ_U64(t, offsetof(sales_night_t, split), 96);
    CHECK_EQ_U64(t, offsetof(sales_night_t, hours), 256);
}

static void t_split_and_hour_layouts_are_fixed(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(sales_split_t), 40);
    CHECK_EQ_U64(t, offsetof(sales_split_t, cash_cents), 0);
    CHECK_EQ_U64(t, offsetof(sales_split_t, card_cents), 8);
    CHECK_EQ_U64(t, offsetof(sales_split_t, other_cents), 16);
    CHECK_EQ_U64(t, offsetof(sales_split_t, tip_cents), 24);
    CHECK_EQ_U64(t, offsetof(sales_split_t, refund_cents), 32);
    CHECK_EQ_U64(t, sizeof(sales_hour_t), 8);
    CHECK_EQ_U64(t, offsetof(sales_hour_t, receipts), 0);
    CHECK_EQ_U64(t, offsetof(sales_hour_t, reserved), 2);
    CHECK_EQ_U64(t, offsetof(sales_hour_t, cents), 4);
    CHECK_EQ_U64(t, sizeof(((sales_night_t *)0)->split), 160);
    CHECK_EQ_U64(t, sizeof(((sales_night_t *)0)->hours), 384);
    CHECK_EQ_U64(t, offsetof(sales_night_t, split[SALES_SPLIT_BAR][SALES_PART_AFTER_MIDNIGHT]), 216);
    CHECK_EQ_U64(t, offsetof(sales_night_t, hours[SALES_SPLIT_BAR][0]), 448);
}

static void t_month_record_layout_is_fixed(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(sales_month_t), 48);
    CHECK_EQ_U64(t, offsetof(sales_month_t, cash_cents), 0);
    CHECK_EQ_U64(t, offsetof(sales_month_t, refund_cents), 32);
    CHECK_EQ_U64(t, offsetof(sales_month_t, nights), 40);
    CHECK_EQ_U64(t, offsetof(sales_month_t, reserved), 44);
}

static void t_kept_record_layout_is_fixed(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(sales_kept_t), 40);
    CHECK_EQ_U64(t, offsetof(sales_kept_t, receipt), 0);
    CHECK_EQ_U64(t, offsetof(sales_kept_t, night), 4);
    CHECK_EQ_U64(t, offsetof(sales_kept_t, complete_utc), 8);
    CHECK_EQ_U64(t, offsetof(sales_kept_t, cash_cents), 16);
    CHECK_EQ_U64(t, offsetof(sales_kept_t, card_cents), 20);
    CHECK_EQ_U64(t, offsetof(sales_kept_t, other_cents), 24);
    CHECK_EQ_U64(t, offsetof(sales_kept_t, tip_cents), 28);
    CHECK_EQ_U64(t, offsetof(sales_kept_t, reg), 32);
    CHECK_EQ_U64(t, offsetof(sales_kept_t, status), 33);
    CHECK_EQ_U64(t, offsetof(sales_kept_t, kind), 34);
    CHECK_EQ_U64(t, offsetof(sales_kept_t, reserved), 35);
}

static void t_slice_layout_is_fixed(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(sales_slice_t), 819232);
    CHECK_EQ_U64(t, offsetof(sales_slice_t, nights), 0);
    CHECK_EQ_U64(t, offsetof(sales_slice_t, kept), 655360);
    CHECK_EQ_U64(t, offsetof(sales_slice_t, taken_up_to_utc), 819200);
    CHECK_EQ_U64(t, offsetof(sales_slice_t, n_nights), 819208);
    CHECK_EQ_U64(t, offsetof(sales_slice_t, n_kept), 819212);
    CHECK_EQ_U64(t, offsetof(sales_slice_t, kept_next), 819216);
    CHECK_EQ_U64(t, offsetof(sales_slice_t, frozen_up_to_night), 819220);
    CHECK_EQ_U64(t, offsetof(sales_slice_t, n_rejected), 819224);
    CHECK_EQ_U64(t, offsetof(sales_slice_t, reserved), 819228);
}

static void t_type_table_is_valid(ctest_t *t) {
    CHECK_EQ_U64(t, sales_n_types, 8);
    CHECK(t, ev_table_check(sales_types, sales_n_types));
}

static void t_commands_are_ephemeral_facts_durable_in_the_money_range(ctest_t *t) {
    size_t row;
    for (row = 0; row < sales_n_types; row++) {
        bool is_command = sales_types[row].id >= 0x0500 && sales_types[row].id <= 0x050F;
        bool is_fact = sales_types[row].id >= 0x0540 && sales_types[row].id <= 0x054F;
        CHECK(t, is_command || is_fact);
        CHECK_EQ_U64(t, sales_types[row].cls, is_command ? EV_EPHEMERAL : EV_DURABLE);
        CHECK_EQ_U64(t, sales_types[row].ver, 1);
        CHECK_EQ_U64(t, sales_types[row].rank, 0);
        CHECK(t, strncmp(sales_types[row].name, "sales.", 6) == 0);
    }
}

static void t_type_ids_are_the_contract_ids(ctest_t *t) {
    CHECK_EQ_U64(t, SALES_PUT_RECEIPT, 0x0500);
    CHECK_EQ_U64(t, SALES_PUT_NIGHT_TOTALS, 0x0501);
    CHECK_EQ_U64(t, SALES_PUT_TAKEN_UP_TO, 0x0502);
    CHECK_EQ_U64(t, SALES_RECEIPT_SET, 0x0540);
    CHECK_EQ_U64(t, SALES_NIGHT_TOTALS_SET, 0x0541);
    CHECK_EQ_U64(t, SALES_NIGHT_TOTALS_DROPPED, 0x0542);
    CHECK_EQ_U64(t, SALES_TAKEN_UP_TO, 0x0543);
    CHECK_EQ_U64(t, SALES_REJECTED, 0x0544);
    CHECK_EQ_U64(t, SALES_SLICE, 16);
}

static void t_rows_carry_their_payload_size_and_name(ctest_t *t) {
    CHECK_EQ_U64(t, sfx_row(SALES_PUT_RECEIPT)->payload, sizeof(sales_receipt_t));
    CHECK_EQ_U64(t, sfx_row(SALES_RECEIPT_SET)->payload, sizeof(sales_receipt_t));
    CHECK_EQ_U64(t, sfx_row(SALES_PUT_NIGHT_TOTALS)->payload, sizeof(sales_night_totals_t));
    CHECK_EQ_U64(t, sfx_row(SALES_NIGHT_TOTALS_SET)->payload, sizeof(sales_night_totals_t));
    CHECK_EQ_U64(t, sfx_row(SALES_NIGHT_TOTALS_DROPPED)->payload, sizeof(sales_night_totals_t));
    CHECK_EQ_U64(t, sfx_row(SALES_PUT_TAKEN_UP_TO)->payload, sizeof(sales_taken_up_to_t));
    CHECK_EQ_U64(t, sfx_row(SALES_TAKEN_UP_TO)->payload, sizeof(sales_taken_up_to_t));
    CHECK_EQ_U64(t, sfx_row(SALES_REJECTED)->payload, sizeof(sales_rejected_t));
    CHECK_EQ_STR(t, sfx_row(SALES_PUT_RECEIPT)->name, "sales.put_receipt");
    CHECK_EQ_STR(t, sfx_row(SALES_NIGHT_TOTALS_DROPPED)->name, "sales.night_totals_dropped");
    CHECK_EQ_STR(t, sfx_row(SALES_REJECTED)->name, "sales.rejected");
}

static void t_module_declares_one_fold_and_one_domain_reactor(ctest_t *t) {
    CHECK_EQ_STR(t, sales_module.name, "sales");
    CHECK_EQ_U64(t, sales_module.n_types, 8);
    CHECK_EQ_U64(t, sales_module.n_folds, 1);
    CHECK_EQ_U64(t, sales_module.folds[0].slice, SALES_SLICE);
    CHECK_EQ_U64(t, sales_module.folds[0].bytes, 819232);
    CHECK_EQ_U64(t, sales_module.folds[0].n_in, 5);
    CHECK_EQ_U64(t, sales_module.n_reactors, 1);
    CHECK_EQ_U64(t, sales_module.reactors[0].n_in, 3);
    CHECK_EQ_U64(t, sales_module.reactors[0].n_reads, 1);
    CHECK_EQ_U64(t, sales_module.reactors[0].reads[0], SALES_SLICE);
    CHECK_EQ_U64(t, sales_module.reactors[0].n_emits, 5);
    CHECK_EQ_U64(t, sales_module.reactors[0].max_emit, 2);
    CHECK_EQ_U64(t, sales_module.reactors[0].rank, CLUB_RANK_DOMAIN);
}

static void t_module_wiring_validates_with_depth_two_and_fanout_two(ctest_t *t) {
    rx_wiring_t wiring = sfx_module_wiring();
    rxwire_report_t report;
    CHECK_EQ_I64(t, rxwire_validate(&wiring, &report), RXW_OK);
    CHECK_EQ_U64(t, report.depth, 2);
    CHECK_EQ_U64(t, report.fanout, 2);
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
    {"module_declares_one_fold_and_one_domain_reactor", t_module_declares_one_fold_and_one_domain_reactor},
    {"module_wiring_validates_with_depth_two_and_fanout_two", t_module_wiring_validates_with_depth_two_and_fanout_two})
