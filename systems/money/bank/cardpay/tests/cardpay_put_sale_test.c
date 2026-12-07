#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/cardpay/tests/cardpay_direct.h"

enum { NIGHT = BENCH_NIGHT, FIRST_HELD_NIGHT = 15000 };

static money_bank_bank image;

static bool refused(const bank_cardpay_sale *sale, uint8_t reason) {
    return cardpay_bench_refused_with(cardpay_bench_put_sale(sale), reason);
}

static bool emits_sale_set(const bank_cardpay_sale *sale) {
    return cardpay_bench_put_sale(sale) == 1 && cardpay_bench_kind(0) == BANK_CARDPAY_SALE_SET;
}

static void t_a_new_sale_becomes_a_sale_set_with_the_payload_as_received(ctest_t *test) {
    bank_cardpay_sale sale = cardpay_bench_sale(1, NIGHT, 4250);
    bank_cardpay_sale emitted;
    CHECK(test, cardpay_bench_open());
    CHECK_EQ_U64(test, cardpay_bench_put_sale(&sale), 1);
    CHECK_EQ_U64(test, cardpay_bench_kind(0), BANK_CARDPAY_SALE_SET);
    CHECK_EQ_I64(test, cardpay_bench_time(0), (int64_t)BENCH_NOW * BENCH_MICROSECONDS);
    emitted = bench_sale_out();
    CHECK_EQ_MEM(test, &emitted, sizeof emitted, &sale, sizeof sale);
    CHECK(test, money_bank_sale_of(cardpay_bench_bank(), sale.sale_id) != NULL);
}

static void t_bad_fields_are_refused_bad_field(ctest_t *test) {
    bank_cardpay_sale sale = cardpay_bench_sale(1, NIGHT, 4250);
    CHECK(test, cardpay_bench_open());
    memset(sale.sale_id, 0, sizeof sale.sale_id);
    CHECK(test, refused(&sale, BANK_CARDPAY_REJECT_BAD_FIELD));
    sale = cardpay_bench_sale(1, NIGHT, 4250);
    sale.status = 0;
    CHECK(test, refused(&sale, BANK_CARDPAY_REJECT_BAD_FIELD));
    sale.status = BANK_SALE_OTHER + 1;
    CHECK(test, refused(&sale, BANK_CARDPAY_REJECT_BAD_FIELD));
    sale = cardpay_bench_sale(1, NIGHT, 4250);
    sale.flags = 4;
    CHECK(test, refused(&sale, BANK_CARDPAY_REJECT_BAD_FIELD));
}

static void t_a_reserved_byte_is_refused_bad_field_when_called_directly(ctest_t *test) {
    bank_cardpay_sale sale = cardpay_bench_sale(1, NIGHT, 4250);
    direct_reset();
    sale.reserved = 1;
    CHECK(test, cardpay_direct_only_rejected(cardpay_direct_run(BANK_CARDPAY_PUT_SALE, &sale, sizeof sale, direct_bank()),
                                     BANK_CARDPAY_COMMAND_PUT_SALE, BANK_CARDPAY_REJECT_BAD_FIELD));
    CHECK(test, cardpay_bench_open());
    CHECK_EQ_U64(test, cardpay_bench_put_sale(&sale), BENCH_STEP_FAILED);
}

static void t_every_status_and_both_flags_are_accepted(ctest_t *test) {
    bank_cardpay_sale sale = cardpay_bench_sale(1, NIGHT, 4250);
    CHECK(test, cardpay_bench_open());
    sale.flags = BANK_SALE_TILL | BANK_SALE_HAS_PARENT;
    for (uint8_t status = BANK_SALE_FINISHED; status <= BANK_SALE_OTHER; status++) {
        sale.status = status;
        CHECK(test, emits_sale_set(&sale));
    }
}

static void t_bad_nights_are_refused_bad_night(ctest_t *test) {
    bank_cardpay_sale sale = bench_sale_at(1, bench_evening(BANK_DAY_MIN - 1), 4250);
    CHECK(test, cardpay_bench_open());
    CHECK(test, refused(&sale, BANK_CARDPAY_REJECT_BAD_NIGHT));
    sale = bench_sale_at(1, bench_evening(BANK_DAY_MAX + 1), 4250);
    CHECK(test, refused(&sale, BANK_CARDPAY_REJECT_BAD_NIGHT));
    sale = cardpay_bench_sale(1, NIGHT, 4250);
    sale.ins_utc = 0;
    CHECK(test, refused(&sale, BANK_CARDPAY_REJECT_BAD_NIGHT));
    sale.ins_utc = -7200;
    CHECK(test, refused(&sale, BANK_CARDPAY_REJECT_BAD_NIGHT));
    sale = cardpay_bench_sale(1, NIGHT, 4250);
    sale.night = NIGHT + 1;
    CHECK(test, refused(&sale, BANK_CARDPAY_REJECT_BAD_NIGHT));
}

static void t_the_night_boundary_follows_noon_local_time(ctest_t *test) {
    bank_cardpay_sale before_noon = bench_sale_at(1, cardpay_bench_start(NIGHT + 1) - 1, 900);
    bank_cardpay_sale at_noon = bench_sale_at(2, cardpay_bench_start(NIGHT + 1), 900);
    CHECK(test, cardpay_bench_open());
    CHECK_EQ_I64(test, before_noon.night, NIGHT);
    CHECK_EQ_I64(test, at_noon.night, NIGHT + 1);
    CHECK(test, emits_sale_set(&before_noon));
    at_noon.night = NIGHT;
    CHECK(test, refused(&at_noon, BANK_CARDPAY_REJECT_BAD_NIGHT));
}

static void t_bad_amounts_are_refused_bad_amount(ctest_t *test) {
    bank_cardpay_sale sale = cardpay_bench_sale(1, NIGHT, BANK_SALE_MAX_CENTS + 1);
    CHECK(test, cardpay_bench_open());
    CHECK(test, refused(&sale, BANK_CARDPAY_REJECT_BAD_AMOUNT));
    sale.amount_cents = -BANK_SALE_MAX_CENTS - 1;
    CHECK(test, refused(&sale, BANK_CARDPAY_REJECT_BAD_AMOUNT));
    sale.amount_cents = INT32_MIN;
    CHECK(test, refused(&sale, BANK_CARDPAY_REJECT_BAD_AMOUNT));
    sale = cardpay_bench_sale(1, NIGHT, -500);
    sale.tip_cents = 501;
    CHECK(test, refused(&sale, BANK_CARDPAY_REJECT_BAD_AMOUNT));
    sale.tip_cents = -1;
    CHECK(test, refused(&sale, BANK_CARDPAY_REJECT_BAD_AMOUNT));
    sale = cardpay_bench_sale(1, NIGHT, 500);
    sale.commission_cents = -1;
    CHECK(test, refused(&sale, BANK_CARDPAY_REJECT_BAD_AMOUNT));
    sale.commission_cents = BANK_SALE_MAX_CENTS + 1;
    CHECK(test, refused(&sale, BANK_CARDPAY_REJECT_BAD_AMOUNT));
}

static void t_amounts_at_their_limits_are_accepted(ctest_t *test) {
    bank_cardpay_sale sale = cardpay_bench_sale(1, NIGHT, -BANK_SALE_MAX_CENTS);
    CHECK(test, cardpay_bench_open());
    sale.tip_cents = BANK_SALE_MAX_CENTS;
    sale.commission_cents = BANK_SALE_MAX_CENTS;
    CHECK(test, emits_sale_set(&sale));
    sale.amount_cents = BANK_SALE_MAX_CENTS;
    CHECK(test, emits_sale_set(&sale));
}

static void t_checks_run_in_the_contract_order(ctest_t *test) {
    bank_cardpay_sale sale = cardpay_bench_sale(1, NIGHT, BANK_SALE_MAX_CENTS + 1);
    CHECK(test, cardpay_bench_open());
    sale.night = NIGHT + 3;
    CHECK(test, refused(&sale, BANK_CARDPAY_REJECT_BAD_NIGHT));
    sale.flags = 4;
    CHECK(test, refused(&sale, BANK_CARDPAY_REJECT_BAD_FIELD));
}

static void t_a_rejection_carries_the_sale_the_received_night_and_the_command(ctest_t *test) {
    bank_cardpay_sale sale = cardpay_bench_sale(9, NIGHT, 4250);
    bank_cardpay_rejected rejected;
    CHECK(test, cardpay_bench_open());
    sale.night = NIGHT + 2;
    CHECK(test, refused(&sale, BANK_CARDPAY_REJECT_BAD_NIGHT));
    rejected = cardpay_bench_rejected();
    CHECK_EQ_MEM(test, rejected.sale, sizeof rejected.sale, sale.sale_id, sizeof sale.sale_id);
    CHECK_EQ_I64(test, rejected.night, NIGHT + 2);
    CHECK_EQ_U64(test, rejected.command, BANK_CARDPAY_COMMAND_PUT_SALE);
    CHECK_EQ_U64(test, rejected.reserved, 0);
    CHECK_EQ_U64(test, cardpay_bench_bank()->n_rejected, 1);
}

static void t_the_same_sale_again_produces_nothing_and_any_changed_byte_a_fact(ctest_t *test) {
    bank_cardpay_sale sale = cardpay_bench_sale(1, NIGHT, 4250);
    CHECK(test, cardpay_bench_open());
    CHECK_EQ_U64(test, cardpay_bench_put_sale(&sale), 1);
    CHECK_EQ_U64(test, cardpay_bench_put_sale(&sale), 0);
    sale.terminal = 16002;
    CHECK(test, emits_sale_set(&sale));
    sale.ins_utc += 1;
    CHECK_EQ_U64(test, cardpay_bench_put_sale(&sale), 1);
    CHECK_EQ_U64(test, cardpay_bench_put_sale(&sale), 0);
}

static void t_a_correction_of_an_evicted_sale_is_too_old_and_counted_refused(ctest_t *test) {
    bank_cardpay_sale kept = cardpay_bench_sale(1, NIGHT, 700);
    bank_cardpay_sale evicted = cardpay_bench_sale(2, NIGHT, 800);
    CHECK(test, cardpay_bench_open());
    CHECK(test, bench_seed_sale(&kept));
    memcpy(&image, cardpay_bench_bank(), sizeof image);
    image.frozen_up_to_night = NIGHT;
    CHECK(test, cardpay_bench_preset(&image));
    CHECK(test, refused(&evicted, BANK_CARDPAY_REJECT_TOO_OLD));
    CHECK_EQ_U64(test, money_bank_night_of(cardpay_bench_bank(), NIGHT)->refused, 1);
    evicted = cardpay_bench_sale(2, NIGHT + 1, 800);
    CHECK(test, emits_sale_set(&evicted));
}

static void t_a_kept_sale_of_a_frozen_night_still_takes_updates_in_its_slot(ctest_t *test) {
    bank_cardpay_sale kept = cardpay_bench_sale(1, NIGHT, 700);
    CHECK(test, cardpay_bench_open());
    CHECK(test, bench_seed_sale(&kept));
    memcpy(&image, cardpay_bench_bank(), sizeof image);
    image.frozen_up_to_night = NIGHT + 5;
    CHECK(test, cardpay_bench_preset(&image));
    kept.amount_cents = 750;
    CHECK(test, emits_sale_set(&kept));
    CHECK_EQ_I64(test, money_bank_night_of(cardpay_bench_bank(), NIGHT)->amount_cents, 750);
}

static void fill_nights(void) {
    memset(&image, 0, sizeof image);
    for (uint32_t index = 0; index < MONEY_BANK_NIGHTS_CAP; index++) image.night[index].night = FIRST_HELD_NIGHT + (int32_t)index;
    image.n_nights = MONEY_BANK_NIGHTS_CAP;
}

static void t_a_new_night_while_2048_are_held_is_refused_full(ctest_t *test) {
    bank_cardpay_sale held = cardpay_bench_sale(1, FIRST_HELD_NIGHT + 7, 300);
    bank_cardpay_sale fresh = cardpay_bench_sale(2, FIRST_HELD_NIGHT + MONEY_BANK_NIGHTS_CAP, 300);
    CHECK(test, cardpay_bench_open());
    fill_nights();
    CHECK(test, cardpay_bench_preset(&image));
    CHECK(test, refused(&fresh, BANK_CARDPAY_REJECT_FULL));
    CHECK(test, emits_sale_set(&held));
    CHECK_EQ_U64(test, money_bank_night_of(cardpay_bench_bank(), FIRST_HELD_NIGHT + 7)->sales, 1);
}

static void t_too_old_is_decided_before_full(ctest_t *test) {
    bank_cardpay_sale fresh = cardpay_bench_sale(2, FIRST_HELD_NIGHT + MONEY_BANK_NIGHTS_CAP, 300);
    CHECK(test, cardpay_bench_open());
    fill_nights();
    image.frozen_up_to_night = FIRST_HELD_NIGHT + MONEY_BANK_NIGHTS_CAP;
    CHECK(test, cardpay_bench_preset(&image));
    CHECK(test, refused(&fresh, BANK_CARDPAY_REJECT_TOO_OLD));
}

CTEST_SUITE("cardpay_put_sale",
    {"a_new_sale_becomes_a_sale_set_with_the_payload_as_received",
     t_a_new_sale_becomes_a_sale_set_with_the_payload_as_received},
    {"bad_fields_are_refused_bad_field", t_bad_fields_are_refused_bad_field},
    {"a_reserved_byte_is_refused_bad_field_when_called_directly",
     t_a_reserved_byte_is_refused_bad_field_when_called_directly},
    {"every_status_and_both_flags_are_accepted", t_every_status_and_both_flags_are_accepted},
    {"bad_nights_are_refused_bad_night", t_bad_nights_are_refused_bad_night},
    {"the_night_boundary_follows_noon_local_time", t_the_night_boundary_follows_noon_local_time},
    {"bad_amounts_are_refused_bad_amount", t_bad_amounts_are_refused_bad_amount},
    {"amounts_at_their_limits_are_accepted", t_amounts_at_their_limits_are_accepted},
    {"checks_run_in_the_contract_order", t_checks_run_in_the_contract_order},
    {"a_rejection_carries_the_sale_the_received_night_and_the_command",
     t_a_rejection_carries_the_sale_the_received_night_and_the_command},
    {"the_same_sale_again_produces_nothing_and_any_changed_byte_a_fact",
     t_the_same_sale_again_produces_nothing_and_any_changed_byte_a_fact},
    {"a_correction_of_an_evicted_sale_is_too_old_and_counted_refused",
     t_a_correction_of_an_evicted_sale_is_too_old_and_counted_refused},
    {"a_kept_sale_of_a_frozen_night_still_takes_updates_in_its_slot",
     t_a_kept_sale_of_a_frozen_night_still_takes_updates_in_its_slot},
    {"a_new_night_while_2048_are_held_is_refused_full", t_a_new_night_while_2048_are_held_is_refused_full},
    {"too_old_is_decided_before_full", t_too_old_is_decided_before_full})
