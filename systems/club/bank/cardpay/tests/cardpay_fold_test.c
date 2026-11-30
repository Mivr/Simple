#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/bank/cardpay/tests/cpfx.h"

enum { NIGHT = CPFX_NIGHT };

static cardpay_slice_t g_slice, g_copy;

static void reset(void) {
    memset(&g_slice, 0, sizeof g_slice);
}

static cardpay_sale_t till_sale(uint32_t number, int32_t amount, int32_t tip, int32_t commission) {
    cardpay_sale_t sale = cpfx_sale(number, NIGHT, amount);
    sale.tip_cents = tip;
    sale.commission_cents = commission;
    return sale;
}

static void t_a_counted_till_sale_adds_to_its_night(ctest_t *test) {
    cardpay_sale_t sale = till_sale(1, 4250, 250, 38);
    const cardpay_night_t *night;
    reset();
    cpfx_fold_sale(&g_slice, &sale);
    night = cardpay_night(&g_slice, NIGHT);
    CHECK(test, night != NULL);
    if (night == NULL) return;
    CHECK_EQ_U64(test, night->sales, 1);
    CHECK_EQ_I64(test, night->amount_cents, 4250);
    CHECK_EQ_I64(test, night->tip_cents, 250);
    CHECK_EQ_I64(test, night->commission_cents, 38);
    CHECK_EQ_U64(test, night->other_sales + night->not_counted, 0);
    CHECK_EQ_U64(test, g_slice.n_kept, 1);
    CHECK_EQ_U64(test, g_slice.kept_next, 1);
    CHECK_EQ_I64(test, cardpay_newest_utc(&g_slice), sale.ins_utc);
    CHECK_EQ_MEM(test, cardpay_sale(&g_slice, sale.sale_id), sizeof sale, &sale, sizeof sale);
}

static void t_a_sale_without_the_till_flag_counts_as_another_source(ctest_t *test) {
    cardpay_sale_t sale = till_sale(1, 3000, 0, 27);
    const cardpay_night_t *night;
    reset();
    sale.flags = CARDPAY_FLAG_HAS_PARENT;
    cpfx_fold_sale(&g_slice, &sale);
    night = cardpay_night(&g_slice, NIGHT);
    CHECK(test, night != NULL);
    if (night == NULL) return;
    CHECK_EQ_U64(test, night->sales, 0);
    CHECK_EQ_U64(test, night->other_sales, 1);
    CHECK_EQ_I64(test, night->other_cents, 3000);
    CHECK_EQ_I64(test, night->commission_cents, 27);
    CHECK_EQ_I64(test, night->amount_cents, 0);
}

static void t_a_sale_not_finished_or_not_a_charge_is_not_counted(ctest_t *test) {
    cardpay_sale_t pending = till_sale(1, 1500, 0, 0);
    cardpay_sale_t other_type = till_sale(2, -700, 0, 0);
    const cardpay_night_t *night;
    reset();
    pending.status = CARDPAY_STATUS_PENDING;
    other_type.type = 7;
    cpfx_fold_sale(&g_slice, &pending);
    cpfx_fold_sale(&g_slice, &other_type);
    night = cardpay_night(&g_slice, NIGHT);
    CHECK(test, night != NULL);
    if (night == NULL) return;
    CHECK_EQ_U64(test, night->not_counted, 2);
    CHECK_EQ_I64(test, night->not_counted_cents, 800);
    CHECK_EQ_U64(test, night->sales + night->other_sales, 0);
}

static void t_a_refunded_sale_moves_from_counted_to_not_counted(ctest_t *test) {
    cardpay_sale_t sale = till_sale(1, 4250, 250, 38);
    const cardpay_night_t *night;
    reset();
    cpfx_fold_sale(&g_slice, &sale);
    sale.status = CARDPAY_STATUS_REFUNDED;
    cpfx_fold_sale(&g_slice, &sale);
    night = cardpay_night(&g_slice, NIGHT);
    CHECK(test, night != NULL);
    if (night == NULL) return;
    CHECK_EQ_U64(test, night->sales, 0);
    CHECK_EQ_I64(test, night->amount_cents, 0);
    CHECK_EQ_I64(test, night->tip_cents, 0);
    CHECK_EQ_I64(test, night->commission_cents, 0);
    CHECK_EQ_U64(test, night->not_counted, 1);
    CHECK_EQ_I64(test, night->not_counted_cents, 4250);
    CHECK_EQ_U64(test, g_slice.n_kept, 1);
    CHECK_EQ_U64(test, cardpay_sale(&g_slice, sale.sale_id)->status, CARDPAY_STATUS_REFUNDED);
}

static void t_a_sale_set_applied_twice_equals_once(ctest_t *test) {
    cardpay_sale_t sale = till_sale(1, 4250, 250, 38);
    reset();
    cpfx_fold_sale(&g_slice, &sale);
    g_copy = g_slice;
    cpfx_fold_sale(&g_slice, &sale);
    CHECK_EQ_MEM(test, &g_slice, sizeof g_slice, &g_copy, sizeof g_copy);
}

static void t_a_sale_moved_to_another_night_leaves_the_old_night_empty(ctest_t *test) {
    cardpay_sale_t sale = till_sale(1, 4250, 0, 0);
    const cardpay_night_t *old_night, *new_night;
    reset();
    cpfx_fold_sale(&g_slice, &sale);
    sale = cpfx_sale(1, NIGHT + 1, 4250);
    cpfx_fold_sale(&g_slice, &sale);
    old_night = cardpay_night(&g_slice, NIGHT);
    new_night = cardpay_night(&g_slice, NIGHT + 1);
    CHECK(test, old_night != NULL && new_night != NULL);
    if (old_night == NULL || new_night == NULL) return;
    CHECK_EQ_U64(test, old_night->sales, 0);
    CHECK_EQ_I64(test, old_night->amount_cents, 0);
    CHECK_EQ_U64(test, new_night->sales, 1);
    CHECK_EQ_U64(test, g_slice.n_kept, 1);
}

static void t_nights_are_created_in_ascending_order(ctest_t *test) {
    cardpay_sale_t later = cpfx_sale(1, NIGHT + 5, 100);
    cardpay_sale_t earlier = cpfx_sale(2, NIGHT, 100);
    cardpay_sale_t middle = cpfx_sale(3, NIGHT + 2, 100);
    reset();
    cpfx_fold_sale(&g_slice, &later);
    cpfx_fold_sale(&g_slice, &earlier);
    cpfx_fold_sale(&g_slice, &middle);
    CHECK_EQ_U64(test, g_slice.n_nights, 3);
    CHECK_EQ_I64(test, g_slice.nights[0].night, NIGHT);
    CHECK_EQ_I64(test, g_slice.nights[1].night, NIGHT + 2);
    CHECK_EQ_I64(test, g_slice.nights[2].night, NIGHT + 5);
    CHECK_EQ_I64(test, cardpay_newest_utc(&g_slice), later.ins_utc);
}

static void t_the_mark_keeps_its_maximum(ctest_t *test) {
    int64_t evening = cpfx_evening(NIGHT);
    reset();
    cpfx_fold_mark(&g_slice, evening);
    cpfx_fold_mark(&g_slice, evening - 100);
    CHECK_EQ_I64(test, cardpay_taken_up_to(&g_slice), evening);
    cpfx_fold_mark(&g_slice, evening + 5);
    CHECK_EQ_I64(test, cardpay_taken_up_to(&g_slice), evening + 5);
    CHECK_EQ_U64(test, g_slice.n_rejected, 0);
}

static void t_a_malformed_fact_only_counts_a_rejection(ctest_t *test) {
    cardpay_sale_t sale = till_sale(1, 4250, 0, 0);
    reset();
    sale.reserved = 1;
    cpfx_fold_sale(&g_slice, &sale);
    sale = till_sale(2, 4250, 0, 0);
    sale.night = NIGHT + 1;
    cpfx_fold_sale(&g_slice, &sale);
    cpfx_fold_mark(&g_slice, -5);
    CHECK_EQ_U64(test, g_slice.n_rejected, 3);
    CHECK_EQ_U64(test, g_slice.n_nights, 0);
    CHECK_EQ_U64(test, g_slice.n_kept, 0);
    CHECK_EQ_I64(test, g_slice.taken_up_to_utc, 0);
}

static cardpay_rejected_t rejection(int32_t night, uint8_t reason) {
    cardpay_rejected_t rejected;
    memset(&rejected, 0, sizeof rejected);
    cpfx_id(rejected.sale, 5);
    rejected.night = night;
    rejected.command = CARDPAY_PUT_SALE;
    rejected.reason = reason;
    return rejected;
}

static void t_rejections_count_and_too_old_counts_refused_on_a_held_night(ctest_t *test) {
    cardpay_sale_t sale = till_sale(1, 4250, 0, 0);
    cardpay_rejected_t bad_night = rejection(NIGHT, CARDPAY_REJECT_BAD_NIGHT);
    cardpay_rejected_t too_old = rejection(NIGHT, CARDPAY_REJECT_TOO_OLD);
    cardpay_rejected_t too_old_elsewhere = rejection(NIGHT - 40, CARDPAY_REJECT_TOO_OLD);
    reset();
    cpfx_fold_sale(&g_slice, &sale);
    cpfx_fold(&g_slice, CARDPAY_REJECTED, &bad_night, sizeof bad_night);
    cpfx_fold(&g_slice, CARDPAY_REJECTED, &too_old, sizeof too_old);
    cpfx_fold(&g_slice, CARDPAY_REJECTED, &too_old_elsewhere, sizeof too_old_elsewhere);
    CHECK_EQ_U64(test, g_slice.n_rejected, 3);
    CHECK_EQ_U64(test, cardpay_night(&g_slice, NIGHT)->refused, 1);
    CHECK(test, cardpay_night(&g_slice, NIGHT - 40) == NULL);
}

static void t_other_types_wrong_versions_and_null_change_nothing(ctest_t *test) {
    cardpay_sale_t sale = till_sale(1, 4250, 0, 0);
    ev_t command = cpfx_ev(CARDPAY_PUT_SALE, &sale, sizeof sale);
    ev_t fact = cpfx_ev(CARDPAY_SALE_SET, &sale, sizeof sale);
    reset();
    g_copy = g_slice;
    fact.h.ver = CARDPAY_TYPE_VERSION + 1;
    cardpay_fold(&g_slice, &command);
    cardpay_fold(&g_slice, &fact);
    cardpay_fold(&g_slice, NULL);
    cardpay_fold(NULL, &fact);
    CHECK_EQ_MEM(test, &g_slice, sizeof g_slice, &g_copy, sizeof g_copy);
}

CTEST_SUITE("cardpay_fold",
    {"a_counted_till_sale_adds_to_its_night", t_a_counted_till_sale_adds_to_its_night},
    {"a_sale_without_the_till_flag_counts_as_another_source",
     t_a_sale_without_the_till_flag_counts_as_another_source},
    {"a_sale_not_finished_or_not_a_charge_is_not_counted", t_a_sale_not_finished_or_not_a_charge_is_not_counted},
    {"a_refunded_sale_moves_from_counted_to_not_counted", t_a_refunded_sale_moves_from_counted_to_not_counted},
    {"a_sale_set_applied_twice_equals_once", t_a_sale_set_applied_twice_equals_once},
    {"a_sale_moved_to_another_night_leaves_the_old_night_empty",
     t_a_sale_moved_to_another_night_leaves_the_old_night_empty},
    {"nights_are_created_in_ascending_order", t_nights_are_created_in_ascending_order},
    {"the_mark_keeps_its_maximum", t_the_mark_keeps_its_maximum},
    {"a_malformed_fact_only_counts_a_rejection", t_a_malformed_fact_only_counts_a_rejection},
    {"rejections_count_and_too_old_counts_refused_on_a_held_night",
     t_rejections_count_and_too_old_counts_refused_on_a_held_night},
    {"other_types_wrong_versions_and_null_change_nothing", t_other_types_wrong_versions_and_null_change_nothing})
