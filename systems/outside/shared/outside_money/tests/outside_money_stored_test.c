#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/shared/outside_money/tests/outside_money_bench.h"

static outside_money_money image;
static outside_money_money stepped;

static const outside_money_money *state(void) {
    return outside_money_bench_state();
}

static void fill_pos(outside_money_pos *pos) {
    for (uint32_t slot = 0; slot < POS_ITEMS_CAP; slot++) pos->items[slot].key = 1000u + slot;
    for (uint32_t slot = 0; slot < POS_GROUPS_CAP; slot++) pos->groups[slot].group = 1000u + slot;
    for (uint32_t slot = 0; slot < POS_CHANGES_CAP; slot++) {
        pos->changes[slot] = (outside_money_change){.change = 1000u + slot, .key = 1000u + slot, .state = POS_STATE_WAITING};
    }
    pos->n_items = UINT32_MAX;
    pos->n_groups = UINT32_MAX;
    pos->n_changes = UINT32_MAX;
    pos->n_unapplied = UINT32_MAX - 1u;
}

static void fill_money(outside_money_money *money) {
    fill_pos(&money->pos);
    for (uint32_t slot = 0; slot < OUTSIDE_MONEY_KEPT_CAP; slot++) money->sales.kept[slot].receipt = 10000u + slot;
    for (uint32_t index = 0; index < OUTSIDE_MONEY_SALES_NIGHTS_CAP; index++) money->sales.nights[index] = 15000 + (int32_t)index;
    for (uint32_t index = 0; index < OUTSIDE_MONEY_CARD_NIGHTS_CAP; index++) money->card.nights[index] = 12000 + (int32_t)index;
    for (uint32_t index = 0; index < OUTSIDE_MONEY_WALLETS_CAP; index++) money->wallet.wallets[index].wallet = 1u + index;
    money->sales.n_nights = UINT32_MAX;
    money->sales.n_kept = UINT32_MAX;
    money->sales.kept_next = UINT32_MAX;
    money->sales.n_rejected = UINT32_MAX - 1u;
    money->card.n_nights = UINT32_MAX;
    money->card.n_rejected = UINT32_MAX - 1u;
    money->wallet.n_wallets = UINT32_MAX;
    money->wallet.n_rejected = UINT32_MAX - 1u;
}

static bool preset_full(void) {
    if (!outside_money_bench_open()) return false;
    memset(&image, 0, sizeof image);
    fill_money(&image);
    return outside_money_bench_preset(&image) == EVTEST_OK;
}

static void fold_outsiders(void) {
    money_sales_receipt receipt = outside_money_bench_receipt(1, MONEY_RECEIPT_OPEN, BENCH_NIGHT);
    pos_change_set added = outside_money_bench_change(1, 1, POS_CHANGE_ADD, BENCH_HOT);
    (void)outside_money_bench_group_set(BENCH_HOT, "Hot", 0);
    (void)outside_money_bench_change_set(&added);
    (void)outside_money_bench_category_add(1, "Nuts");
    (void)outside_money_bench_listed(BENCH_HOT, 1, 0);
    (void)outside_money_bench_receipt_set(&receipt);
    (void)outside_money_bench_sale_set(&(bank_cardpay_sale){0});
    bank_cardpay_sale sale = outside_money_bench_sale(1, BENCH_NOW);
    (void)outside_money_bench_sale_set(&sale);
    (void)outside_money_bench_balance_set(&(bank_wallet_balance){.wallet = 99, .currency = BENCH_EUR, .changed_utc = 1});
}

static void t_stored_fold_outside_the_array_changes_nothing_in_a_full_state(ctest_t *test) {
    CHECK(test, preset_full());
    fold_outsiders();
    image.pos.n_unapplied = UINT32_MAX;
    image.sales.n_rejected = UINT32_MAX;
    image.card.n_rejected = UINT32_MAX;
    image.wallet.n_rejected = UINT32_MAX;
    CHECK_EQ_MEM(test, &state()->pos, sizeof image.pos, &image.pos, sizeof image.pos);
    CHECK_EQ_MEM(test, &state()->sales, sizeof image.sales, &image.sales, sizeof image.sales);
    CHECK_EQ_MEM(test, &state()->card, sizeof image.card, &image.card, sizeof image.card);
    CHECK_EQ_MEM(test, &state()->wallet, sizeof image.wallet, &image.wallet, sizeof image.wallet);
}

static void t_a_held_night_and_a_held_receipt_still_fold_past_a_stored_count(ctest_t *test) {
    money_sales_receipt receipt = outside_money_bench_receipt(10000u + OUTSIDE_MONEY_KEPT_CAP - 1u, MONEY_RECEIPT_OPEN, 15000);
    money_sales_receipt fresh = outside_money_bench_receipt(5, MONEY_RECEIPT_OPEN, 15001);
    CHECK(test, preset_full());
    CHECK(test, outside_money_bench_receipt_set(&receipt));
    CHECK_EQ_U64(test, state()->sales.kept[OUTSIDE_MONEY_KEPT_CAP - 1u].status, MONEY_RECEIPT_OPEN);
    CHECK(test, outside_money_bench_receipt_set(&fresh));
    CHECK(test, outside_money_receipt(state(), 5) == &state()->sales.kept[UINT32_MAX % OUTSIDE_MONEY_KEPT_CAP]);
    CHECK_EQ_U64(test, state()->sales.kept_next, 0);
    CHECK_EQ_U64(test, state()->sales.n_kept, UINT32_MAX);
    CHECK_EQ_U64(test, state()->sales.n_nights, UINT32_MAX);
    CHECK_EQ_U64(test, state()->sales.n_rejected, UINT32_MAX - 1u);
}

static void t_a_held_wallet_is_replaced_past_a_stored_count(ctest_t *test) {
    bank_wallet_balance made = outside_money_bench_balance(OUTSIDE_MONEY_WALLETS_CAP, BENCH_EUR, 1);
    CHECK(test, preset_full());
    CHECK(test, outside_money_bench_balance_set(&made));
    CHECK_EQ_U64(test, outside_money_wallet_primary(state(), BENCH_EUR)->wallet, OUTSIDE_MONEY_WALLETS_CAP);
    CHECK_EQ_U64(test, state()->wallet.n_wallets, UINT32_MAX);
}

static void t_counters_at_their_limits_saturate_and_floor(ctest_t *test) {
    CHECK(test, outside_money_bench_open());
    image = *state();
    image.pos.n_groups = UINT32_MAX;
    image.pos.n_items = UINT32_MAX;
    image.pos.n_changes = 0;
    CHECK_EQ_I64(test, outside_money_bench_preset(&image), EVTEST_OK);
    CHECK(test, outside_money_bench_group_set(BENCH_HOT, "Hot", 0));
    CHECK_EQ_U64(test, state()->pos.n_groups, UINT32_MAX);
    pos_change_set added = outside_money_bench_change(1, 5, POS_CHANGE_ADD, BENCH_HOT);
    CHECK(test, outside_money_bench_change_set(&added));
    CHECK_EQ_U64(test, state()->pos.n_items, UINT32_MAX);
    image = *state();
    image.pos.n_changes = 0;
    image.pos.n_groups = 0;
    CHECK_EQ_I64(test, outside_money_bench_preset(&image), EVTEST_OK);
    CHECK(test, outside_money_bench_applied(1, 5, 9, POS_APPLIED_DONE));
    CHECK(test, outside_money_bench_group_drop(OUTSIDE_FOREIGN_POS_GROUP_DROPPED, BENCH_HOT));
    CHECK_EQ_U64(test, state()->pos.n_changes, 0);
    CHECK_EQ_U64(test, state()->pos.n_groups, 0);
}

static void t_marks_at_the_top_of_time_stay_there(ctest_t *test) {
    CHECK(test, outside_money_bench_open());
    image = *state();
    image.sales.taken_up_to_utc = INT64_MAX;
    image.card.taken_up_to_utc = INT64_MAX;
    image.card.newest_utc = INT64_MAX;
    image.wallet.newest_txn_utc = INT64_MAX;
    CHECK_EQ_I64(test, outside_money_bench_preset(&image), EVTEST_OK);
    for (unsigned index = 12; index < BENCH_FIRST_ITEM; index++) CHECK(test, outside_money_bench_fold_sample(index));
    CHECK_EQ_I64(test, outside_money_sales_taken_up_to(state()), INT64_MAX);
    CHECK_EQ_I64(test, outside_money_card_taken_up_to(state()), INT64_MAX);
    CHECK_EQ_I64(test, outside_money_card_newest_utc(state()), INT64_MAX);
    CHECK_EQ_I64(test, outside_money_wallet_newest_txn_utc(state()), INT64_MAX);
}

static void t_a_stored_change_of_the_highest_number_is_found(ctest_t *test) {
    outside_money_change_info info;
    pos_change_set top = outside_money_bench_change(UINT32_MAX, UINT32_MAX, POS_CHANGE_ADD, BENCH_HOT);
    CHECK(test, outside_money_bench_open() && outside_money_bench_change_set(&top));
    CHECK_EQ_U64(test, outside_money_next_waiting(state(), 0), UINT32_MAX);
    CHECK(test, outside_money_change_get(state(), UINT32_MAX, &info));
    CHECK(test, outside_money_bench_is(info.inv, "CLUB-4294967295"));
    CHECK(test, outside_money_bench_category_add(UINT32_MAX - POS_GROUP_LOCAL, "Top"));
    CHECK_EQ_U64(test, state()->pos.categories[0].key, UINT32_MAX - POS_GROUP_LOCAL);
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    CHECK(test, outside_money_bench_open());
    for (unsigned index = 0; index < BENCH_FACT_COUNT; index++) CHECK(test, outside_money_bench_fold_sample(index));
    CHECK(test, outside_money_bench_menu() && outside_money_bench_category_add(4, "Nuts"));
    stepped = *state();
    CHECK_EQ_I64(test, evtest_kit_refold(outside_money_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, state(), sizeof stepped, &stepped, sizeof stepped);
}

static void t_a_fact_folded_twice_gives_the_bytes_of_once(ctest_t *test) {
    for (unsigned index = 0; index < BENCH_FACT_COUNT; index++) {
        CHECK(test, outside_money_bench_open());
        for (unsigned before = 0; before <= index; before++) CHECK(test, outside_money_bench_fold_sample(before));
        stepped = *state();
        CHECK(test, outside_money_bench_fold_sample(index));
        CHECK_EQ_MEM(test, state(), sizeof stepped, &stepped, sizeof stepped);
    }
}

CTEST_SUITE("outside_money_stored",
    {"stored_fold_outside_the_array_changes_nothing_in_a_full_state", t_stored_fold_outside_the_array_changes_nothing_in_a_full_state},
    {"a_held_night_and_a_held_receipt_still_fold_past_a_stored_count", t_a_held_night_and_a_held_receipt_still_fold_past_a_stored_count},
    {"a_held_wallet_is_replaced_past_a_stored_count", t_a_held_wallet_is_replaced_past_a_stored_count},
    {"counters_at_their_limits_saturate_and_floor", t_counters_at_their_limits_saturate_and_floor},
    {"marks_at_the_top_of_time_stay_there", t_marks_at_the_top_of_time_stay_there},
    {"a_stored_change_of_the_highest_number_is_found", t_a_stored_change_of_the_highest_number_is_found},
    {"refold_gives_the_same_state", t_refold_gives_the_same_state},
    {"a_fact_folded_twice_gives_the_bytes_of_once", t_a_fact_folded_twice_gives_the_bytes_of_once})
