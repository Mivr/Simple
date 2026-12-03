#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_bank/tests/money_bank_bench.h"

enum { FIRST_NIGHT = MONEY_BANK_NIGHT_MIN, WINDOW_NIGHT = MONEY_BANK_BENCH_NIGHT, SALES_A_NIGHT = 300 };

static money_bank_bank window;

static void fold_one_sale_per_night(unsigned nights) {
    money_bank_bench_direct_reset();
    for (unsigned position = 0; position < nights; position++) {
        bank_cardpay_sale sale = money_bank_bench_sale(position + 1u, FIRST_NIGHT + (int32_t)position, 100);
        (void)money_bank_bench_direct_sale(&sale);
    }
}

static int32_t window_night_of(uint32_t number) {
    return WINDOW_NIGHT + (int32_t)((number - 1u) / SALES_A_NIGHT);
}

static void fill_the_window(void) {
    static bool built;
    if (!built) {
        money_bank_bench_direct_reset();
        for (uint32_t number = 1; number <= MONEY_BANK_KEPT_CAP; number++) {
            bank_cardpay_sale sale = money_bank_bench_sale(number, window_night_of(number), 100);
            (void)money_bank_bench_direct_sale(&sale);
        }
        window = *money_bank_bench_direct();
        built = true;
    }
    *money_bank_bench_direct() = window;
}

static void t_the_last_free_night_is_taken_then_a_new_night_is_full(ctest_t *test) {
    bank_cardpay_sale last = money_bank_bench_sale(MONEY_BANK_NIGHTS_CAP, FIRST_NIGHT + MONEY_BANK_NIGHTS_CAP - 1, 100);
    bank_cardpay_sale beyond = money_bank_bench_sale(MONEY_BANK_NIGHTS_CAP + 1u, FIRST_NIGHT + MONEY_BANK_NIGHTS_CAP, 100);
    const money_bank_bank *state = money_bank_bench_direct();
    fold_one_sale_per_night(MONEY_BANK_NIGHTS_CAP - 1u);
    CHECK(test, !money_bank_nights_full(state));
    CHECK(test, !money_bank_night_needs_room(state, FIRST_NIGHT + MONEY_BANK_NIGHTS_CAP - 1));
    CHECK(test, money_bank_bench_direct_sale(&last));
    CHECK(test, money_bank_nights_full(state));
    CHECK(test, money_bank_night_needs_room(state, FIRST_NIGHT + MONEY_BANK_NIGHTS_CAP));
    CHECK(test, money_bank_bench_direct_sale(&beyond));
    CHECK_EQ_U64(test, state->n_nights, MONEY_BANK_NIGHTS_CAP);
    CHECK_EQ_U64(test, state->n_rejected, 1);
}

static void t_a_full_table_still_takes_sales_of_held_nights(ctest_t *test) {
    bank_cardpay_sale held = money_bank_bench_sale(MONEY_BANK_NIGHTS_CAP + 5u, FIRST_NIGHT + 7, 250);
    fold_one_sale_per_night(MONEY_BANK_NIGHTS_CAP);
    CHECK(test, money_bank_bench_direct_sale(&held));
    CHECK_EQ_I64(test, money_bank_night_of(money_bank_bench_direct(), FIRST_NIGHT + 7)->amount_cents, 350);
    CHECK_EQ_U64(test, money_bank_bench_direct()->n_rejected, 0);
}

static void t_a_sale_set_for_a_new_night_when_full_only_counts_a_rejection(ctest_t *test) {
    bank_cardpay_sale beyond = money_bank_bench_sale(MONEY_BANK_NIGHTS_CAP + 1u, FIRST_NIGHT + MONEY_BANK_NIGHTS_CAP, 100);
    const money_bank_bank *state = money_bank_bench_direct();
    fold_one_sale_per_night(MONEY_BANK_NIGHTS_CAP);
    CHECK(test, money_bank_bench_direct_sale(&beyond));
    CHECK_EQ_U64(test, state->n_rejected, 1);
    CHECK_EQ_U64(test, state->n_kept, MONEY_BANK_NIGHTS_CAP);
    CHECK(test, money_bank_sale_of(state, beyond.sale_id) == NULL);
}

static void t_the_window_holds_8192_sales_without_freezing(ctest_t *test) {
    fill_the_window();
    CHECK_EQ_U64(test, money_bank_bench_direct()->n_kept, MONEY_BANK_KEPT_CAP);
    CHECK_EQ_U64(test, money_bank_bench_direct()->kept_next, 0);
    CHECK_EQ_I64(test, money_bank_frozen_up_to(money_bank_bench_direct()), 0);
    CHECK_EQ_U64(test, money_bank_night_of(money_bank_bench_direct(), WINDOW_NIGHT)->sales, SALES_A_NIGHT);
}

static void t_the_next_sale_evicts_the_oldest_and_freezes_its_night(ctest_t *test) {
    bank_cardpay_sale newest = money_bank_bench_sale(MONEY_BANK_KEPT_CAP + 1u, WINDOW_NIGHT + 40, 100);
    bank_cardpay_sale first = money_bank_bench_sale(1, WINDOW_NIGHT, 100);
    const money_bank_bank *state = money_bank_bench_direct();
    fill_the_window();
    CHECK(test, money_bank_bench_direct_sale(&newest));
    CHECK_EQ_U64(test, state->n_kept, MONEY_BANK_KEPT_CAP);
    CHECK_EQ_U64(test, state->kept_next, 1);
    CHECK_EQ_I64(test, money_bank_frozen_up_to(state), WINDOW_NIGHT);
    CHECK(test, money_bank_sale_of(state, first.sale_id) == NULL);
    CHECK_EQ_U64(test, money_bank_night_of(state, WINDOW_NIGHT)->sales, SALES_A_NIGHT);
    CHECK_EQ_I64(test, money_bank_night_of(state, WINDOW_NIGHT)->amount_cents, 100 * SALES_A_NIGHT);
}

static void t_a_correction_of_an_evicted_sale_is_too_old_and_counted_refused(ctest_t *test) {
    bank_cardpay_sale newest = money_bank_bench_sale(MONEY_BANK_KEPT_CAP + 1u, WINDOW_NIGHT + 40, 100);
    bank_cardpay_rejected too_old = {.night = WINDOW_NIGHT, .command = BANK_CARDPAY_COMMAND_PUT_SALE,
                                     .reason = BANK_CARDPAY_REJECT_TOO_OLD};
    const money_bank_bank *state = money_bank_bench_direct();
    fill_the_window();
    CHECK(test, money_bank_bench_direct_sale(&newest));
    money_bank_bench_id(too_old.sale, 1);
    CHECK(test, money_bank_bench_direct_fold(BANK_CARDPAY_REJECTED, &too_old, sizeof too_old));
    CHECK_EQ_U64(test, money_bank_night_of(state, WINDOW_NIGHT)->refused, 1);
    CHECK_EQ_U64(test, money_bank_night_of(state, WINDOW_NIGHT)->sales, SALES_A_NIGHT);
    CHECK_EQ_U64(test, state->n_rejected, 1);
}

static void t_a_kept_sale_of_a_frozen_night_still_takes_updates_in_its_slot(ctest_t *test) {
    bank_cardpay_sale newest = money_bank_bench_sale(MONEY_BANK_KEPT_CAP + 1u, WINDOW_NIGHT + 40, 100);
    bank_cardpay_sale second = money_bank_bench_sale(2, WINDOW_NIGHT, 100);
    const money_bank_bank *state = money_bank_bench_direct();
    fill_the_window();
    CHECK(test, money_bank_bench_direct_sale(&newest));
    second.status = BANK_SALE_REFUNDED;
    CHECK(test, money_bank_bench_direct_sale(&second));
    CHECK(test, money_bank_sale_of(state, second.sale_id) == &state->kept[1]);
    CHECK_EQ_U64(test, money_bank_night_of(state, WINDOW_NIGHT)->sales, SALES_A_NIGHT - 1);
    CHECK_EQ_U64(test, state->n_rejected, 0);
}

CTEST_SUITE("money_bank_capacity",
    {"the_last_free_night_is_taken_then_a_new_night_is_full", t_the_last_free_night_is_taken_then_a_new_night_is_full},
    {"a_full_table_still_takes_sales_of_held_nights", t_a_full_table_still_takes_sales_of_held_nights},
    {"a_sale_set_for_a_new_night_when_full_only_counts_a_rejection",
     t_a_sale_set_for_a_new_night_when_full_only_counts_a_rejection},
    {"the_window_holds_8192_sales_without_freezing", t_the_window_holds_8192_sales_without_freezing},
    {"the_next_sale_evicts_the_oldest_and_freezes_its_night", t_the_next_sale_evicts_the_oldest_and_freezes_its_night},
    {"a_correction_of_an_evicted_sale_is_too_old_and_counted_refused",
     t_a_correction_of_an_evicted_sale_is_too_old_and_counted_refused},
    {"a_kept_sale_of_a_frozen_night_still_takes_updates_in_its_slot",
     t_a_kept_sale_of_a_frozen_night_still_takes_updates_in_its_slot})
