#include <stddef.h>

#include "ctest/ctest.h"
#include "systems/club/bank/cardpay/tests/cpfx.h"

static void t_payload_sizes_are_fixed(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(cardpay_sale_t), 48);
    CHECK_EQ_U64(test, sizeof(cardpay_taken_up_to_t), 8);
    CHECK_EQ_U64(test, sizeof(cardpay_rejected_t), 24);
}

static void t_sale_offsets_are_fixed(ctest_t *test) {
    CHECK_EQ_U64(test, offsetof(cardpay_sale_t, sale_id), 0);
    CHECK_EQ_U64(test, offsetof(cardpay_sale_t, ins_utc), 16);
    CHECK_EQ_U64(test, offsetof(cardpay_sale_t, night), 24);
    CHECK_EQ_U64(test, offsetof(cardpay_sale_t, amount_cents), 28);
    CHECK_EQ_U64(test, offsetof(cardpay_sale_t, tip_cents), 32);
    CHECK_EQ_U64(test, offsetof(cardpay_sale_t, commission_cents), 36);
    CHECK_EQ_U64(test, offsetof(cardpay_sale_t, terminal), 40);
    CHECK_EQ_U64(test, offsetof(cardpay_sale_t, status), 44);
    CHECK_EQ_U64(test, offsetof(cardpay_sale_t, type), 45);
    CHECK_EQ_U64(test, offsetof(cardpay_sale_t, flags), 46);
    CHECK_EQ_U64(test, offsetof(cardpay_sale_t, reserved), 47);
}

static void t_mark_and_rejected_offsets_are_fixed(ctest_t *test) {
    CHECK_EQ_U64(test, offsetof(cardpay_taken_up_to_t, up_to_utc), 0);
    CHECK_EQ_U64(test, offsetof(cardpay_rejected_t, sale), 0);
    CHECK_EQ_U64(test, offsetof(cardpay_rejected_t, night), 16);
    CHECK_EQ_U64(test, offsetof(cardpay_rejected_t, command), 20);
    CHECK_EQ_U64(test, offsetof(cardpay_rejected_t, reason), 22);
    CHECK_EQ_U64(test, offsetof(cardpay_rejected_t, reserved), 23);
}

static void t_night_record_layout_is_fixed(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(cardpay_night_t), 64);
    CHECK_EQ_U64(test, offsetof(cardpay_night_t, night), 0);
    CHECK_EQ_U64(test, offsetof(cardpay_night_t, sales), 4);
    CHECK_EQ_U64(test, offsetof(cardpay_night_t, other_sales), 8);
    CHECK_EQ_U64(test, offsetof(cardpay_night_t, not_counted), 12);
    CHECK_EQ_U64(test, offsetof(cardpay_night_t, refused), 16);
    CHECK_EQ_U64(test, offsetof(cardpay_night_t, reserved), 20);
    CHECK_EQ_U64(test, offsetof(cardpay_night_t, amount_cents), 24);
    CHECK_EQ_U64(test, offsetof(cardpay_night_t, tip_cents), 32);
    CHECK_EQ_U64(test, offsetof(cardpay_night_t, other_cents), 40);
    CHECK_EQ_U64(test, offsetof(cardpay_night_t, commission_cents), 48);
    CHECK_EQ_U64(test, offsetof(cardpay_night_t, not_counted_cents), 56);
}

static void t_slice_layout_is_fixed(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(cardpay_slice_t), 524328);
    CHECK_EQ_U64(test, offsetof(cardpay_slice_t, nights), 0);
    CHECK_EQ_U64(test, offsetof(cardpay_slice_t, kept), 131072);
    CHECK_EQ_U64(test, offsetof(cardpay_slice_t, taken_up_to_utc), 524288);
    CHECK_EQ_U64(test, offsetof(cardpay_slice_t, newest_utc), 524296);
    CHECK_EQ_U64(test, offsetof(cardpay_slice_t, n_nights), 524304);
    CHECK_EQ_U64(test, offsetof(cardpay_slice_t, n_kept), 524308);
    CHECK_EQ_U64(test, offsetof(cardpay_slice_t, kept_next), 524312);
    CHECK_EQ_U64(test, offsetof(cardpay_slice_t, frozen_up_to_night), 524316);
    CHECK_EQ_U64(test, offsetof(cardpay_slice_t, n_rejected), 524320);
    CHECK_EQ_U64(test, offsetof(cardpay_slice_t, reserved), 524324);
}

static void t_match_layout_is_fixed(ctest_t *test) {
    CHECK_EQ_U64(test, offsetof(cardpay_match_t, viva_final), 4);
    CHECK_EQ_U64(test, offsetof(cardpay_match_t, fiscal_whole), 7);
    CHECK_EQ_U64(test, offsetof(cardpay_match_t, viva_sales), 8);
    CHECK_EQ_U64(test, offsetof(cardpay_match_t, not_counted), 32);
    CHECK_EQ_U64(test, offsetof(cardpay_match_t, truncated), 36);
    CHECK_EQ_U64(test, offsetof(cardpay_match_t, viva_cents), 40);
    CHECK_EQ_U64(test, offsetof(cardpay_match_t, fiscal_left_cents), 104);
    CHECK_EQ_U64(test, offsetof(cardpay_match_t, viva_pair), 112);
    CHECK_EQ_U64(test, offsetof(cardpay_match_t, fiscal_pair), 112 + 2 * CARDPAY_NIGHT_SALES_MAX);
    CHECK_EQ_U64(test, offsetof(cardpay_match_t, viva), 4208);
}

static void t_constants_are_the_contract_values(ctest_t *test) {
    CHECK_EQ_U64(test, CARDPAY_NIGHTS_CAP, 2048);
    CHECK_EQ_U64(test, CARDPAY_KEPT_CAP, 8192);
    CHECK_EQ_U64(test, CARDPAY_NIGHT_SALES_MAX, 1024);
    CHECK_EQ_U64(test, CARDPAY_NIGHT_RECEIPTS_MAX, 1024);
    CHECK_EQ_I64(test, CARDPAY_NIGHT_MIN, 10957);
    CHECK_EQ_I64(test, CARDPAY_NIGHT_MAX, 47481);
    CHECK_EQ_I64(test, CARDPAY_SALE_MAX_CENTS, 10000000);
    CHECK_EQ_I64(test, CARDPAY_TAKEN_STEP_S, 600);
    CHECK_EQ_U64(test, CARDPAY_TYPE_CHARGE, 5);
    CHECK_EQ_I64(test, CARDPAY_MATCH_NEAR_S, 600);
    CHECK_EQ_I64(test, CARDPAY_MATCH_FAR_S, 3600);
    CHECK_EQ_I64(test, CARDPAY_GAP_MIN_CENTS, 100);
    CHECK_EQ_U64(test, CARDPAY_MAX_EMIT, 1);
    CHECK_EQ_U64(test, CARDPAY_SLICE, 44);
}

static void t_type_table_passes_the_event_check(ctest_t *test) {
    CHECK(test, ev_table_check(cardpay_types, cardpay_n_types));
    CHECK_EQ_U64(test, cardpay_n_types, 5);
}

static void t_type_ids_are_the_contract_ids(ctest_t *test) {
    CHECK_EQ_U64(test, CARDPAY_PUT_SALE, 0x0C00);
    CHECK_EQ_U64(test, CARDPAY_PUT_TAKEN_UP_TO, 0x0C01);
    CHECK_EQ_U64(test, CARDPAY_SALE_SET, 0x0C40);
    CHECK_EQ_U64(test, CARDPAY_TAKEN_UP_TO, 0x0C41);
    CHECK_EQ_U64(test, CARDPAY_REJECTED, 0x0C42);
}

static void t_commands_are_ephemeral_and_facts_durable(ctest_t *test) {
    CHECK_EQ_U64(test, cpfx_row(CARDPAY_PUT_SALE)->cls, EV_EPHEMERAL);
    CHECK_EQ_U64(test, cpfx_row(CARDPAY_PUT_TAKEN_UP_TO)->cls, EV_EPHEMERAL);
    CHECK_EQ_U64(test, cpfx_row(CARDPAY_SALE_SET)->cls, EV_DURABLE);
    CHECK_EQ_U64(test, cpfx_row(CARDPAY_TAKEN_UP_TO)->cls, EV_DURABLE);
    CHECK_EQ_U64(test, cpfx_row(CARDPAY_REJECTED)->cls, EV_DURABLE);
    CHECK_EQ_U64(test, cpfx_row(CARDPAY_REJECTED)->ver, CARDPAY_TYPE_VERSION);
    CHECK_EQ_U64(test, cpfx_row(CARDPAY_SALE_SET)->rank, 0);
}

static void t_rows_carry_their_payload_size_and_name(ctest_t *test) {
    CHECK_EQ_U64(test, cpfx_row(CARDPAY_PUT_SALE)->payload, 48);
    CHECK_EQ_U64(test, cpfx_row(CARDPAY_SALE_SET)->payload, 48);
    CHECK_EQ_U64(test, cpfx_row(CARDPAY_PUT_TAKEN_UP_TO)->payload, 8);
    CHECK_EQ_U64(test, cpfx_row(CARDPAY_TAKEN_UP_TO)->payload, 8);
    CHECK_EQ_U64(test, cpfx_row(CARDPAY_REJECTED)->payload, 24);
    CHECK_EQ_STR(test, cpfx_row(CARDPAY_PUT_SALE)->name, "cardpay.put_sale");
    CHECK_EQ_STR(test, cpfx_row(CARDPAY_PUT_TAKEN_UP_TO)->name, "cardpay.put_taken_up_to");
    CHECK_EQ_STR(test, cpfx_row(CARDPAY_SALE_SET)->name, "cardpay.sale_set");
    CHECK_EQ_STR(test, cpfx_row(CARDPAY_TAKEN_UP_TO)->name, "cardpay.taken_up_to");
    CHECK_EQ_STR(test, cpfx_row(CARDPAY_REJECTED)->name, "cardpay.rejected");
}

static void t_module_declares_one_fold_and_one_domain_reactor(ctest_t *test) {
    CHECK_EQ_STR(test, cardpay_module.name, "cardpay");
    CHECK_EQ_U64(test, cardpay_module.n_types, 5);
    CHECK_EQ_U64(test, cardpay_module.n_folds, 1);
    CHECK_EQ_U64(test, cardpay_module.folds[0].slice, CARDPAY_SLICE);
    CHECK_EQ_U64(test, cardpay_module.folds[0].bytes, 524328);
    CHECK_EQ_U64(test, cardpay_module.folds[0].n_in, 3);
    CHECK_EQ_U64(test, cardpay_module.n_reactors, 1);
    CHECK_EQ_U64(test, cardpay_module.reactors[0].n_in, 2);
    CHECK_EQ_U64(test, cardpay_module.reactors[0].n_reads, 1);
    CHECK_EQ_U64(test, cardpay_module.reactors[0].reads[0], CARDPAY_SLICE);
    CHECK_EQ_U64(test, cardpay_module.reactors[0].n_emits, 3);
    CHECK_EQ_U64(test, cardpay_module.reactors[0].max_emit, 1);
    CHECK_EQ_U64(test, cardpay_module.reactors[0].rank, CLUB_RANK_DOMAIN);
}

CTEST_SUITE("cardpay_layout",
    {"payload_sizes_are_fixed", t_payload_sizes_are_fixed},
    {"sale_offsets_are_fixed", t_sale_offsets_are_fixed},
    {"mark_and_rejected_offsets_are_fixed", t_mark_and_rejected_offsets_are_fixed},
    {"night_record_layout_is_fixed", t_night_record_layout_is_fixed},
    {"slice_layout_is_fixed", t_slice_layout_is_fixed},
    {"match_layout_is_fixed", t_match_layout_is_fixed},
    {"constants_are_the_contract_values", t_constants_are_the_contract_values},
    {"type_table_passes_the_event_check", t_type_table_passes_the_event_check},
    {"type_ids_are_the_contract_ids", t_type_ids_are_the_contract_ids},
    {"commands_are_ephemeral_and_facts_durable", t_commands_are_ephemeral_and_facts_durable},
    {"rows_carry_their_payload_size_and_name", t_rows_carry_their_payload_size_and_name},
    {"module_declares_one_fold_and_one_domain_reactor", t_module_declares_one_fold_and_one_domain_reactor})
