#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_sales_shared/tests/money_sales_shared_bench.h"

enum { NIGHT = BENCH_NIGHT, OTHER_NIGHT = BENCH_NIGHT + 1, MARK_LATER = 1796000000, MARK_EARLIER = 1795000000 };

static money_sales_shared_sales before;

static void t_receipt_set_creates_the_night_and_keeps_the_record(ctest_t *test) {
    money_sales_receipt sale = sales_shared_bench_sale(11, NIGHT);
    const money_sales_shared_sales *state;
    CHECK(test, sales_shared_bench_open());
    CHECK_EQ_I64(test, bench_put(&sale), EVTEST_OK);
    state = bench_sales();
    CHECK_EQ_U64(test, state->n_nights, 1);
    CHECK_EQ_I64(test, state->nights[0].night, NIGHT);
    CHECK_EQ_U64(test, state->nights[0].source, MONEY_SOURCE_RECEIPTS);
    CHECK_EQ_U64(test, state->nights[0].receipts, 1);
    CHECK_EQ_I64(test, state->nights[0].bar_cents, 1200 + 3400 - 150);
    CHECK_EQ_I64(test, state->nights[0].tip_cents, 150);
    CHECK_EQ_U64(test, state->n_kept, 1);
    CHECK_EQ_U64(test, state->kept_next, 1);
    CHECK_EQ_U64(test, state->kept[0].receipt, 11);
    CHECK_EQ_U64(test, state->kept[0].status, MONEY_RECEIPT_COMPLETE);
}

static void t_receipt_set_replaces_the_kept_contribution(ctest_t *test) {
    money_sales_receipt sale = sales_shared_bench_sale(11, NIGHT);
    const money_sales_shared_sales *state;
    CHECK(test, sales_shared_bench_open());
    CHECK_EQ_I64(test, bench_put(&sale), EVTEST_OK);
    bench_amounts(&sale, &(bench_cents){500, 0, 0, 0});
    CHECK_EQ_I64(test, bench_put(&sale), EVTEST_OK);
    state = bench_sales();
    CHECK_EQ_U64(test, state->nights[0].receipts, 1);
    CHECK_EQ_I64(test, state->nights[0].bar_cents, 500);
    CHECK_EQ_I64(test, state->nights[0].cash_cents, 500);
    CHECK_EQ_I64(test, state->nights[0].card_cents, 0);
    CHECK_EQ_I64(test, state->nights[0].tip_cents, 0);
    CHECK_EQ_U64(test, state->n_kept, 1);
    CHECK_EQ_U64(test, state->kept_next, 1);
}

static void t_receipt_set_on_a_totals_night_forgets_the_totals(ctest_t *test) {
    money_sales_receipt sale = sales_shared_bench_sale(11, NIGHT);
    CHECK(test, sales_shared_bench_open());
    CHECK_EQ_I64(test, bench_totals(NIGHT, 90000, 30000), EVTEST_OK);
    CHECK_EQ_I64(test, bench_put(&sale), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sales()->nights[0].source, MONEY_SOURCE_RECEIPTS);
    CHECK_EQ_U64(test, bench_sales()->nights[0].totals_dropped, 1);
    CHECK_EQ_I64(test, bench_sales()->nights[0].bar_cents, 4450);
    CHECK_EQ_I64(test, bench_sales()->nights[0].door_cents, 0);
}

static void t_receipt_set_new_night_in_full_table_is_only_counted(ctest_t *test) {
    money_sales_receipt sale = sales_shared_bench_sale(11, NIGHT + MONEY_SALES_SHARED_NIGHTS_CAP);
    CHECK(test, sales_shared_bench_open());
    CHECK_EQ_I64(test, sales_shared_bench_fill_nights(NIGHT, MONEY_SALES_SHARED_NIGHTS_CAP), EVTEST_OK);
    memcpy(&before, bench_sales(), sizeof before);
    CHECK_EQ_I64(test, bench_put(&sale), EVTEST_OK);
    before.n_rejected = 1;
    CHECK_EQ_MEM(test, bench_sales(), sizeof before, &before, sizeof before);
}

static void t_malformed_receipt_set_is_only_counted(ctest_t *test) {
    money_sales_receipt bad = sales_shared_bench_sale(0, NIGHT);
    money_sales_receipt late = sales_shared_bench_sale(12, MONEY_NIGHT_MAX + 1);
    CHECK(test, sales_shared_bench_open());
    CHECK_EQ_I64(test, bench_put(&bad), EVTEST_OK);
    CHECK_EQ_I64(test, bench_put(&late), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sales()->n_rejected, 2);
    CHECK_EQ_U64(test, bench_sales()->n_nights, 0);
    CHECK_EQ_U64(test, bench_sales()->n_kept, 0);
}

static void t_void_receipt_set_is_folded_with_zero_amounts(ctest_t *test) {
    bench_given_receipt given = {.receipt = 11, .night = NIGHT, .status = MONEY_RECEIPT_VOID, .kind = MONEY_RECEIPT_SALE,
                                 .reg = MONEY_REG_BAR};
    money_sales_receipt voided = bench_receipt(&given);
    CHECK(test, sales_shared_bench_open());
    CHECK_EQ_I64(test, bench_put(&voided), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sales()->nights[0].voided, 1);
    CHECK_EQ_I64(test, bench_sales()->kept[0].cash_cents, 0);
    CHECK_EQ_I64(test, bench_sales()->kept[0].card_cents, 0);
    CHECK_EQ_I64(test, bench_sales()->kept[0].tip_cents, 0);
}

static void t_night_totals_set_sets_bar_and_door_only(ctest_t *test) {
    CHECK(test, sales_shared_bench_open());
    CHECK_EQ_I64(test, bench_totals(NIGHT, 70000, 28000), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sales()->n_nights, 1);
    CHECK_EQ_U64(test, bench_sales()->nights[0].source, MONEY_SOURCE_TOTALS);
    CHECK_EQ_I64(test, bench_sales()->nights[0].bar_cents, 70000);
    CHECK_EQ_I64(test, bench_sales()->nights[0].door_cents, 28000);
    CHECK_EQ_I64(test, bench_sales()->nights[0].cash_cents, 0);
    CHECK_EQ_U64(test, bench_sales()->nights[0].receipts, 0);
    CHECK_EQ_I64(test, bench_totals(NIGHT, 71000, 28000), EVTEST_OK);
    CHECK_EQ_I64(test, bench_sales()->nights[0].bar_cents, 71000);
}

static void t_night_totals_set_on_a_receipts_night_is_only_counted(ctest_t *test) {
    money_sales_receipt sale = sales_shared_bench_sale(11, NIGHT);
    CHECK(test, sales_shared_bench_open());
    CHECK_EQ_I64(test, bench_put(&sale), EVTEST_OK);
    CHECK_EQ_I64(test, bench_totals(NIGHT, 70000, 28000), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sales()->n_rejected, 1);
    CHECK_EQ_U64(test, bench_sales()->nights[0].source, MONEY_SOURCE_RECEIPTS);
    CHECK_EQ_I64(test, bench_sales()->nights[0].bar_cents, 4450);
    CHECK_EQ_I64(test, bench_sales()->nights[0].door_cents, 0);
}

static void t_night_totals_set_new_night_in_full_table_is_only_counted(ctest_t *test) {
    CHECK(test, sales_shared_bench_open());
    CHECK_EQ_I64(test, sales_shared_bench_fill_nights(NIGHT, MONEY_SALES_SHARED_NIGHTS_CAP), EVTEST_OK);
    CHECK_EQ_I64(test, bench_totals(NIGHT + MONEY_SALES_SHARED_NIGHTS_CAP, 1, 1), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sales()->n_rejected, 1);
    CHECK_EQ_U64(test, bench_sales()->n_nights, MONEY_SALES_SHARED_NIGHTS_CAP);
    CHECK_EQ_I64(test, bench_totals(NIGHT, 5, 6), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sales()->n_rejected, 1);
    CHECK_EQ_I64(test, bench_sales()->nights[0].bar_cents, 5);
}

static void t_night_totals_dropped_clears_a_totals_night(ctest_t *test) {
    CHECK(test, sales_shared_bench_open());
    CHECK_EQ_I64(test, bench_totals(NIGHT, 70000, 28000), EVTEST_OK);
    CHECK_EQ_I64(test, bench_dropped(NIGHT), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sales()->n_nights, 1);
    CHECK_EQ_U64(test, bench_sales()->nights[0].source, MONEY_SOURCE_NONE);
    CHECK_EQ_U64(test, bench_sales()->nights[0].totals_dropped, 1);
    CHECK_EQ_I64(test, bench_sales()->nights[0].bar_cents, 0);
    CHECK_EQ_I64(test, bench_sales()->nights[0].door_cents, 0);
}

static void t_night_totals_dropped_elsewhere_changes_nothing(ctest_t *test) {
    money_sales_receipt sale = sales_shared_bench_sale(11, NIGHT);
    CHECK(test, sales_shared_bench_open());
    CHECK_EQ_I64(test, bench_put(&sale), EVTEST_OK);
    memcpy(&before, bench_sales(), sizeof before);
    CHECK_EQ_I64(test, bench_dropped(NIGHT), EVTEST_OK);
    CHECK_EQ_I64(test, bench_dropped(OTHER_NIGHT), EVTEST_OK);
    CHECK_EQ_MEM(test, bench_sales(), sizeof before, &before, sizeof before);
}

static void t_taken_up_to_keeps_the_maximum(ctest_t *test) {
    CHECK(test, sales_shared_bench_open());
    CHECK_EQ_I64(test, sales_shared_bench_mark(MARK_LATER), EVTEST_OK);
    CHECK_EQ_I64(test, sales_shared_bench_mark(MARK_EARLIER), EVTEST_OK);
    CHECK_EQ_I64(test, bench_sales()->taken_up_to_utc, MARK_LATER);
}

static void t_rejected_counts_and_too_old_counts_refused_on_its_night(ctest_t *test) {
    money_sales_receipt sale = sales_shared_bench_sale(11, NIGHT);
    CHECK(test, sales_shared_bench_open());
    CHECK_EQ_I64(test, bench_put(&sale), EVTEST_OK);
    CHECK_EQ_I64(test, sales_shared_bench_rejected(77, NIGHT, MONEY_SALES_SHARED_REJECT_TOO_OLD), EVTEST_OK);
    CHECK_EQ_I64(test, sales_shared_bench_rejected(77, NIGHT, MONEY_SALES_REJECT_BAD_FIELD), EVTEST_OK);
    CHECK_EQ_I64(test, sales_shared_bench_rejected(77, OTHER_NIGHT, MONEY_SALES_SHARED_REJECT_TOO_OLD), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sales()->n_rejected, 3);
    CHECK_EQ_U64(test, bench_sales()->nights[0].refused, 1);
    CHECK_EQ_U64(test, bench_sales()->n_nights, 1);
}

static void t_rejected_counters_saturate(ctest_t *test) {
    money_sales_receipt sale = sales_shared_bench_sale(11, NIGHT);
    CHECK(test, sales_shared_bench_open());
    CHECK_EQ_I64(test, bench_put(&sale), EVTEST_OK);
    bench_sales_to_change()->n_rejected = UINT32_MAX;
    bench_sales_to_change()->nights[0].refused = UINT32_MAX;
    CHECK_EQ_I64(test, sales_shared_bench_rejected(11, NIGHT, MONEY_SALES_SHARED_REJECT_TOO_OLD), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sales()->n_rejected, UINT32_MAX);
    CHECK_EQ_U64(test, bench_sales()->nights[0].refused, UINT32_MAX);
}

static void t_kinds_the_module_does_not_fold_change_nothing(ctest_t *test) {
    money_sales_receipt sale = sales_shared_bench_sale(11, NIGHT);
    money_sales_night_figures figures = {.night = NIGHT, .source = MONEY_SOURCE_RECEIPTS, .final = 1};
    CHECK(test, sales_shared_bench_open());
    memcpy(&before, bench_sales(), sizeof before);
    CHECK_EQ_I64(test, sales_shared_bench_fold(MONEY_SALES_PUT_RECEIPT, &sale, sizeof sale, false), EVTEST_OK);
    CHECK_EQ_I64(test, sales_shared_bench_fold(MONEY_SALES_NIGHT_FIGURES, &figures, sizeof figures, true), EVTEST_OK);
    CHECK_EQ_MEM(test, bench_sales(), sizeof before, &before, sizeof before);
}

static void fold_every_state_fact(void) {
    money_sales_receipt sale = sales_shared_bench_sale(11, NIGHT);
    bench_given_receipt given = {.receipt = 12, .night = OTHER_NIGHT, .status = MONEY_RECEIPT_OPEN,
                                 .kind = MONEY_RECEIPT_REFUND, .reg = MONEY_REG_DOOR};
    money_sales_receipt open = bench_receipt(&given);
    bench_put(&sale);
    bench_put(&open);
    bench_totals(NIGHT + 5, 100, 200);
    bench_totals(NIGHT + 6, 300, 400);
    bench_dropped(NIGHT + 6);
    sales_shared_bench_mark(MARK_LATER);
}

static void t_every_state_fact_applied_twice_equals_once(ctest_t *test) {
    CHECK(test, sales_shared_bench_open());
    fold_every_state_fact();
    memcpy(&before, bench_sales(), sizeof before);
    fold_every_state_fact();
    CHECK_EQ_MEM(test, bench_sales(), sizeof before, &before, sizeof before);
    CHECK_EQ_U64(test, bench_sales()->n_nights, 4);
}

CTEST_SUITE("money_sales_shared_fold",
    {"receipt_set_creates_the_night_and_keeps_the_record", t_receipt_set_creates_the_night_and_keeps_the_record},
    {"receipt_set_replaces_the_kept_contribution", t_receipt_set_replaces_the_kept_contribution},
    {"receipt_set_on_a_totals_night_forgets_the_totals", t_receipt_set_on_a_totals_night_forgets_the_totals},
    {"receipt_set_new_night_in_full_table_is_only_counted", t_receipt_set_new_night_in_full_table_is_only_counted},
    {"malformed_receipt_set_is_only_counted", t_malformed_receipt_set_is_only_counted},
    {"void_receipt_set_is_folded_with_zero_amounts", t_void_receipt_set_is_folded_with_zero_amounts},
    {"night_totals_set_sets_bar_and_door_only", t_night_totals_set_sets_bar_and_door_only},
    {"night_totals_set_on_a_receipts_night_is_only_counted", t_night_totals_set_on_a_receipts_night_is_only_counted},
    {"night_totals_set_new_night_in_full_table_is_only_counted",
     t_night_totals_set_new_night_in_full_table_is_only_counted},
    {"night_totals_dropped_clears_a_totals_night", t_night_totals_dropped_clears_a_totals_night},
    {"night_totals_dropped_elsewhere_changes_nothing", t_night_totals_dropped_elsewhere_changes_nothing},
    {"taken_up_to_keeps_the_maximum", t_taken_up_to_keeps_the_maximum},
    {"rejected_counts_and_too_old_counts_refused_on_its_night",
     t_rejected_counts_and_too_old_counts_refused_on_its_night},
    {"rejected_counters_saturate", t_rejected_counters_saturate},
    {"kinds_the_module_does_not_fold_change_nothing", t_kinds_the_module_does_not_fold_change_nothing},
    {"every_state_fact_applied_twice_equals_once", t_every_state_fact_applied_twice_equals_once})
