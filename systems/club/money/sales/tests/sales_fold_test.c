#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/sales/sales.h"

ev_t sfx_ev(uint16_t type, const void *payload, size_t bytes);
sales_receipt_t sfx_sale(uint32_t id, int32_t night);
sales_receipt_t sfx_receipt(uint32_t id, int32_t night, uint8_t status, uint8_t kind, uint8_t reg);
void sfx_amounts(sales_receipt_t *receipt, int32_t cash, int32_t card, int32_t other, int32_t tip);
sales_night_totals_t sfx_totals(int32_t night, int64_t bar, int64_t door);
void sfx_fold(sales_slice_t *slice, uint16_t type, const void *payload, size_t bytes);
void sfx_fill_nights(sales_slice_t *slice, int32_t first, unsigned count);

enum { NIGHT = 20792, OTHER_NIGHT = 20793 };

static sales_slice_t g_s, g_once;

static void reset(void) {
    memset(&g_s, 0, sizeof g_s);
}

static void fold_receipt(const sales_receipt_t *receipt) {
    sfx_fold(&g_s, SALES_RECEIPT_SET, receipt, sizeof *receipt);
}

static void fold_totals(int32_t night, int64_t bar, int64_t door) {
    sales_night_totals_t totals = sfx_totals(night, bar, door);
    sfx_fold(&g_s, SALES_NIGHT_TOTALS_SET, &totals, sizeof totals);
}

static void fold_dropped(int32_t night) {
    sales_night_totals_t totals = sfx_totals(night, 0, 0);
    sfx_fold(&g_s, SALES_NIGHT_TOTALS_DROPPED, &totals, sizeof totals);
}

static void fold_rejected(int32_t night, uint8_t reason) {
    sales_rejected_t rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.receipt = 77;
    rejected.night = night;
    rejected.command = SALES_PUT_RECEIPT;
    rejected.reason = reason;
    sfx_fold(&g_s, SALES_REJECTED, &rejected, sizeof rejected);
}

static void t_receipt_set_creates_the_night_and_keeps_the_record(ctest_t *t) {
    sales_receipt_t sale = sfx_sale(11, NIGHT);
    reset();
    fold_receipt(&sale);
    CHECK_EQ_U64(t, g_s.n_nights, 1);
    CHECK_EQ_I64(t, g_s.nights[0].night, NIGHT);
    CHECK_EQ_U64(t, g_s.nights[0].source, SALES_SOURCE_RECEIPTS);
    CHECK_EQ_U64(t, g_s.nights[0].receipts, 1);
    CHECK_EQ_I64(t, g_s.nights[0].bar_cents, 1200 + 3400 - 150);
    CHECK_EQ_I64(t, g_s.nights[0].tip_cents, 150);
    CHECK_EQ_U64(t, g_s.n_kept, 1);
    CHECK_EQ_U64(t, g_s.kept_next, 1);
    CHECK_EQ_U64(t, g_s.kept[0].receipt, 11);
    CHECK_EQ_U64(t, g_s.kept[0].status, SALES_STATUS_COMPLETE);
}

static void t_receipt_set_replaces_the_kept_contribution(ctest_t *t) {
    sales_receipt_t sale = sfx_sale(11, NIGHT);
    reset();
    fold_receipt(&sale);
    sfx_amounts(&sale, 500, 0, 0, 0);
    fold_receipt(&sale);
    CHECK_EQ_U64(t, g_s.nights[0].receipts, 1);
    CHECK_EQ_I64(t, g_s.nights[0].bar_cents, 500);
    CHECK_EQ_I64(t, g_s.nights[0].cash_cents, 500);
    CHECK_EQ_I64(t, g_s.nights[0].card_cents, 0);
    CHECK_EQ_I64(t, g_s.nights[0].tip_cents, 0);
    CHECK_EQ_U64(t, g_s.n_kept, 1);
    CHECK_EQ_U64(t, g_s.kept_next, 1);
}

static void t_receipt_set_on_a_totals_night_forgets_the_totals(ctest_t *t) {
    sales_receipt_t sale = sfx_sale(11, NIGHT);
    reset();
    fold_totals(NIGHT, 90000, 30000);
    fold_receipt(&sale);
    CHECK_EQ_U64(t, g_s.nights[0].source, SALES_SOURCE_RECEIPTS);
    CHECK_EQ_U64(t, g_s.nights[0].totals_dropped, 1);
    CHECK_EQ_I64(t, g_s.nights[0].bar_cents, 4450);
    CHECK_EQ_I64(t, g_s.nights[0].door_cents, 0);
}

static void t_receipt_set_for_a_new_night_in_a_full_table_is_only_counted(ctest_t *t) {
    sales_receipt_t sale = sfx_sale(11, NIGHT + SALES_NIGHTS_CAP);
    reset();
    sfx_fill_nights(&g_s, NIGHT, SALES_NIGHTS_CAP);
    memcpy(&g_once, &g_s, sizeof g_s);
    fold_receipt(&sale);
    g_once.n_rejected = 1;
    CHECK_EQ_MEM(t, &g_s, sizeof g_s, &g_once, sizeof g_once);
}

static void t_malformed_receipt_set_is_only_counted(ctest_t *t) {
    sales_receipt_t bad = sfx_sale(0, NIGHT), late = sfx_sale(12, SALES_NIGHT_MAX + 1);
    reset();
    fold_receipt(&bad);
    fold_receipt(&late);
    CHECK_EQ_U64(t, g_s.n_rejected, 2);
    CHECK_EQ_U64(t, g_s.n_nights, 0);
    CHECK_EQ_U64(t, g_s.n_kept, 0);
}

static void t_void_receipt_set_is_folded_with_zero_amounts(ctest_t *t) {
    sales_receipt_t voided = sfx_receipt(11, NIGHT, SALES_STATUS_VOID, SALES_KIND_SALE, SALES_REG_BAR);
    reset();
    fold_receipt(&voided);
    CHECK_EQ_U64(t, g_s.nights[0].voided, 1);
    CHECK_EQ_I64(t, g_s.kept[0].cash_cents, 0);
    CHECK_EQ_I64(t, g_s.kept[0].card_cents, 0);
    CHECK_EQ_I64(t, g_s.kept[0].tip_cents, 0);
}

static void t_night_totals_set_sets_bar_and_door_only(ctest_t *t) {
    reset();
    fold_totals(NIGHT, 70000, 28000);
    CHECK_EQ_U64(t, g_s.n_nights, 1);
    CHECK_EQ_U64(t, g_s.nights[0].source, SALES_SOURCE_TOTALS);
    CHECK_EQ_I64(t, g_s.nights[0].bar_cents, 70000);
    CHECK_EQ_I64(t, g_s.nights[0].door_cents, 28000);
    CHECK_EQ_I64(t, g_s.nights[0].cash_cents, 0);
    CHECK_EQ_U64(t, g_s.nights[0].receipts, 0);
    fold_totals(NIGHT, 71000, 28000);
    CHECK_EQ_I64(t, g_s.nights[0].bar_cents, 71000);
}

static void t_night_totals_set_on_a_receipts_night_is_only_counted(ctest_t *t) {
    sales_receipt_t sale = sfx_sale(11, NIGHT);
    reset();
    fold_receipt(&sale);
    fold_totals(NIGHT, 70000, 28000);
    CHECK_EQ_U64(t, g_s.n_rejected, 1);
    CHECK_EQ_U64(t, g_s.nights[0].source, SALES_SOURCE_RECEIPTS);
    CHECK_EQ_I64(t, g_s.nights[0].bar_cents, 4450);
    CHECK_EQ_I64(t, g_s.nights[0].door_cents, 0);
}

static void t_night_totals_set_for_a_new_night_in_a_full_table_is_only_counted(ctest_t *t) {
    reset();
    sfx_fill_nights(&g_s, NIGHT, SALES_NIGHTS_CAP);
    fold_totals(NIGHT + SALES_NIGHTS_CAP, 1, 1);
    CHECK_EQ_U64(t, g_s.n_rejected, 1);
    CHECK_EQ_U64(t, g_s.n_nights, SALES_NIGHTS_CAP);
    fold_totals(NIGHT, 5, 6);
    CHECK_EQ_U64(t, g_s.n_rejected, 1);
    CHECK_EQ_I64(t, g_s.nights[0].bar_cents, 5);
}

static void t_night_totals_dropped_clears_a_totals_night(ctest_t *t) {
    reset();
    fold_totals(NIGHT, 70000, 28000);
    fold_dropped(NIGHT);
    CHECK_EQ_U64(t, g_s.n_nights, 1);
    CHECK_EQ_U64(t, g_s.nights[0].source, SALES_SOURCE_NONE);
    CHECK_EQ_U64(t, g_s.nights[0].totals_dropped, 1);
    CHECK_EQ_I64(t, g_s.nights[0].bar_cents, 0);
    CHECK_EQ_I64(t, g_s.nights[0].door_cents, 0);
}

static void t_night_totals_dropped_elsewhere_changes_nothing(ctest_t *t) {
    sales_receipt_t sale = sfx_sale(11, NIGHT);
    reset();
    fold_receipt(&sale);
    memcpy(&g_once, &g_s, sizeof g_s);
    fold_dropped(NIGHT);
    fold_dropped(OTHER_NIGHT);
    CHECK_EQ_MEM(t, &g_s, sizeof g_s, &g_once, sizeof g_once);
}

static void t_taken_up_to_keeps_the_maximum(ctest_t *t) {
    sales_taken_up_to_t later = {1796000000}, earlier = {1795000000};
    reset();
    sfx_fold(&g_s, SALES_TAKEN_UP_TO, &later, sizeof later);
    sfx_fold(&g_s, SALES_TAKEN_UP_TO, &earlier, sizeof earlier);
    CHECK_EQ_I64(t, g_s.taken_up_to_utc, 1796000000);
}

static void t_rejected_counts_and_too_old_counts_refused_on_its_night(ctest_t *t) {
    sales_receipt_t sale = sfx_sale(11, NIGHT);
    reset();
    fold_receipt(&sale);
    fold_rejected(NIGHT, SALES_REJECT_TOO_OLD);
    fold_rejected(NIGHT, SALES_REJECT_BAD_AMOUNT);
    fold_rejected(OTHER_NIGHT, SALES_REJECT_TOO_OLD);
    CHECK_EQ_U64(t, g_s.n_rejected, 3);
    CHECK_EQ_U64(t, g_s.nights[0].refused, 1);
    CHECK_EQ_U64(t, g_s.n_nights, 1);
}

static void t_rejected_counters_saturate(ctest_t *t) {
    sales_receipt_t sale = sfx_sale(11, NIGHT);
    reset();
    fold_receipt(&sale);
    g_s.n_rejected = UINT32_MAX;
    g_s.nights[0].refused = UINT32_MAX;
    fold_rejected(NIGHT, SALES_REJECT_TOO_OLD);
    CHECK_EQ_U64(t, g_s.n_rejected, UINT32_MAX);
    CHECK_EQ_U64(t, g_s.nights[0].refused, UINT32_MAX);
}

static void t_other_types_wrong_versions_and_null_change_nothing(ctest_t *t) {
    sales_receipt_t sale = sfx_sale(11, NIGHT);
    ev_t command = sfx_ev(SALES_PUT_RECEIPT, &sale, sizeof sale);
    ev_t wrong = sfx_ev(SALES_RECEIPT_SET, &sale, sizeof sale);
    reset();
    wrong.h.ver = 2;
    sales_fold(&g_s, &command);
    sales_fold(&g_s, &wrong);
    sales_fold(NULL, &command);
    sales_fold(&g_s, NULL);
    memset(&g_once, 0, sizeof g_once);
    CHECK_EQ_MEM(t, &g_s, sizeof g_s, &g_once, sizeof g_once);
}

static void fold_every_state_fact(void) {
    sales_receipt_t sale = sfx_sale(11, NIGHT);
    sales_receipt_t open = sfx_receipt(12, OTHER_NIGHT, SALES_STATUS_OPEN, SALES_KIND_REFUND, SALES_REG_DOOR);
    sales_taken_up_to_t mark = {1796000000};
    fold_receipt(&sale);
    fold_receipt(&open);
    fold_totals(NIGHT + 5, 100, 200);
    fold_totals(NIGHT + 6, 300, 400);
    fold_dropped(NIGHT + 6);
    sfx_fold(&g_s, SALES_TAKEN_UP_TO, &mark, sizeof mark);
}

static void t_every_state_fact_applied_twice_equals_once(ctest_t *t) {
    reset();
    fold_every_state_fact();
    memcpy(&g_once, &g_s, sizeof g_s);
    fold_every_state_fact();
    CHECK_EQ_MEM(t, &g_s, sizeof g_s, &g_once, sizeof g_once);
    CHECK_EQ_U64(t, g_s.n_nights, 4);
}

CTEST_SUITE("sales_fold",
    {"receipt_set_creates_the_night_and_keeps_the_record", t_receipt_set_creates_the_night_and_keeps_the_record},
    {"receipt_set_replaces_the_kept_contribution", t_receipt_set_replaces_the_kept_contribution},
    {"receipt_set_on_a_totals_night_forgets_the_totals", t_receipt_set_on_a_totals_night_forgets_the_totals},
    {"receipt_set_new_night_in_full_table_is_only_counted",
     t_receipt_set_for_a_new_night_in_a_full_table_is_only_counted},
    {"malformed_receipt_set_is_only_counted", t_malformed_receipt_set_is_only_counted},
    {"void_receipt_set_is_folded_with_zero_amounts", t_void_receipt_set_is_folded_with_zero_amounts},
    {"night_totals_set_sets_bar_and_door_only", t_night_totals_set_sets_bar_and_door_only},
    {"night_totals_set_on_a_receipts_night_is_only_counted", t_night_totals_set_on_a_receipts_night_is_only_counted},
    {"night_totals_set_new_night_in_full_table_is_only_counted",
     t_night_totals_set_for_a_new_night_in_a_full_table_is_only_counted},
    {"night_totals_dropped_clears_a_totals_night", t_night_totals_dropped_clears_a_totals_night},
    {"night_totals_dropped_elsewhere_changes_nothing", t_night_totals_dropped_elsewhere_changes_nothing},
    {"taken_up_to_keeps_the_maximum", t_taken_up_to_keeps_the_maximum},
    {"rejected_counts_and_too_old_counts_refused_on_its_night",
     t_rejected_counts_and_too_old_counts_refused_on_its_night},
    {"rejected_counters_saturate", t_rejected_counters_saturate},
    {"other_types_wrong_versions_and_null_change_nothing", t_other_types_wrong_versions_and_null_change_nothing},
    {"every_state_fact_applied_twice_equals_once", t_every_state_fact_applied_twice_equals_once})
