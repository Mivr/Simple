#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/sales/sales.h"

sales_receipt_t sfx_receipt(uint32_t id, int32_t night, uint8_t status, uint8_t kind, uint8_t reg);
sales_receipt_t sfx_sale(uint32_t id, int32_t night);
void sfx_amounts(sales_receipt_t *receipt, int32_t cash, int32_t card, int32_t other, int32_t tip);
unsigned sfx_put_receipt(sales_slice_t *slice, const sales_receipt_t *receipt, ev_t *out);
unsigned sfx_put_totals(sales_slice_t *slice, int32_t night, int64_t bar, int64_t door, ev_t *out);
sales_rejected_t sfx_rejected(const ev_t *event);
bool sfx_refused_with(unsigned emitted, const ev_t *out, uint8_t reason);

enum { FIRST_NIGHT = 20000, NIGHT = 20792, RECEIPTS_PER_NIGHT = 1024 };

static sales_slice_t g_s, g_before;
static ev_t g_out[4];

static void reset(void) {
    memset(&g_s, 0, sizeof g_s);
}

static unsigned put(const sales_receipt_t *receipt) {
    return sfx_put_receipt(&g_s, receipt, g_out);
}

static int32_t night_of_receipt(uint32_t id) {
    return NIGHT + (int32_t)((id - 1u) / RECEIPTS_PER_NIGHT);
}

static unsigned put_receipts(uint32_t first, uint32_t count) {
    unsigned accepted = 0;
    uint32_t id;
    for (id = first; id < first + count; id++) {
        sales_receipt_t sale = sfx_sale(id, night_of_receipt(id));
        if (put(&sale) == 1 && g_out[0].h.type == SALES_RECEIPT_SET) accepted++;
    }
    return accepted;
}

static unsigned put_one_receipt_per_night(unsigned count) {
    unsigned accepted = 0, at;
    for (at = 0; at < count; at++) {
        sales_receipt_t sale = sfx_sale(at + 1u, FIRST_NIGHT + (int32_t)at);
        if (put(&sale) == 1 && g_out[0].h.type == SALES_RECEIPT_SET) accepted++;
    }
    return accepted;
}

static void t_night_1024_is_accepted_and_1025_refused_full(ctest_t *t) {
    sales_receipt_t late = sfx_sale(5000, FIRST_NIGHT + SALES_NIGHTS_CAP);
    reset();
    CHECK_EQ_U64(t, put_one_receipt_per_night(SALES_NIGHTS_CAP - 1u), SALES_NIGHTS_CAP - 1u);
    CHECK(t, !sales_nights_full(&g_s));
    CHECK_EQ_U64(t, put_one_receipt_per_night(SALES_NIGHTS_CAP), 1);
    CHECK(t, sales_nights_full(&g_s));
    CHECK(t, sfx_refused_with(put(&late), g_out, SALES_REJECT_FULL));
    CHECK(t, sfx_refused_with(sfx_put_totals(&g_s, FIRST_NIGHT - 1, 1, 1, g_out), g_out, SALES_REJECT_FULL));
    CHECK_EQ_U64(t, g_s.n_nights, SALES_NIGHTS_CAP);
}

static void t_a_known_night_still_takes_receipts_when_full(ctest_t *t) {
    sales_receipt_t more = sfx_sale(5000, FIRST_NIGHT + 7);
    reset();
    CHECK_EQ_U64(t, put_one_receipt_per_night(SALES_NIGHTS_CAP), SALES_NIGHTS_CAP);
    CHECK_EQ_U64(t, put(&more), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, SALES_RECEIPT_SET);
    CHECK_EQ_U64(t, sales_night(&g_s, FIRST_NIGHT + 7)->receipts, 2);
}

static void t_a_full_table_refuses_moving_a_kept_receipt_to_a_new_night(ctest_t *t) {
    sales_receipt_t moved = sfx_sale(3, FIRST_NIGHT + SALES_NIGHTS_CAP);
    reset();
    CHECK_EQ_U64(t, put_one_receipt_per_night(SALES_NIGHTS_CAP), SALES_NIGHTS_CAP);
    CHECK(t, sfx_refused_with(put(&moved), g_out, SALES_REJECT_FULL));
    CHECK_EQ_U64(t, sales_night(&g_s, FIRST_NIGHT + 2)->receipts, 1);
}

static void t_receipt_4096_is_kept_without_eviction(ctest_t *t) {
    reset();
    CHECK_EQ_U64(t, put_receipts(1, SALES_KEPT_CAP), SALES_KEPT_CAP);
    CHECK_EQ_U64(t, g_s.n_kept, SALES_KEPT_CAP);
    CHECK_EQ_U64(t, g_s.kept_next, 0);
    CHECK_EQ_I64(t, sales_frozen_up_to(&g_s), 0);
    CHECK(t, sales_receipt(&g_s, 1) != NULL);
    CHECK(t, sales_receipt(&g_s, SALES_KEPT_CAP) != NULL);
}

static void t_receipt_4097_evicts_the_oldest_and_freezes_its_night(ctest_t *t) {
    reset();
    CHECK_EQ_U64(t, put_receipts(1, SALES_KEPT_CAP + 1u), SALES_KEPT_CAP + 1u);
    CHECK_EQ_U64(t, g_s.n_kept, SALES_KEPT_CAP);
    CHECK_EQ_U64(t, g_s.kept_next, 1);
    CHECK(t, sales_receipt(&g_s, 1) == NULL);
    CHECK(t, sales_receipt(&g_s, 2) != NULL);
    CHECK_EQ_U64(t, g_s.kept[0].receipt, SALES_KEPT_CAP + 1u);
    CHECK_EQ_I64(t, sales_frozen_up_to(&g_s), NIGHT);
    CHECK_EQ_U64(t, sales_night(&g_s, NIGHT)->receipts, RECEIPTS_PER_NIGHT);
}

static void t_a_correction_of_an_evicted_receipt_is_refused_and_counted(ctest_t *t) {
    sales_receipt_t correction = sfx_receipt(1, NIGHT, SALES_STATUS_VOID, SALES_KIND_SALE, SALES_REG_BAR);
    sales_rejected_t rejected;
    reset();
    (void)put_receipts(1, SALES_KEPT_CAP + 1u);
    memcpy(&g_before, &g_s, sizeof g_s);
    CHECK(t, sfx_refused_with(put(&correction), g_out, SALES_REJECT_TOO_OLD));
    rejected = sfx_rejected(&g_out[0]);
    CHECK_EQ_U64(t, rejected.receipt, 1);
    CHECK_EQ_I64(t, rejected.night, NIGHT);
    CHECK_EQ_U64(t, sales_night(&g_s, NIGHT)->refused, 1);
    CHECK_EQ_U64(t, sales_night(&g_s, NIGHT)->receipts, RECEIPTS_PER_NIGHT);
    CHECK_EQ_U64(t, sales_night(&g_s, NIGHT)->voided, 0);
    CHECK_EQ_U64(t, g_s.n_rejected, 1);
    CHECK_EQ_MEM(t, g_s.kept, sizeof g_s.kept, g_before.kept, sizeof g_before.kept);
}

static void t_an_evicted_open_receipt_stays_counted_as_open(ctest_t *t) {
    sales_receipt_t open = sfx_receipt(1, NIGHT, SALES_STATUS_OPEN, SALES_KIND_SALE, SALES_REG_BAR);
    sales_receipt_t done = sfx_sale(1, NIGHT);
    reset();
    CHECK_EQ_U64(t, put(&open), 1);
    CHECK_EQ_U64(t, put_receipts(2, SALES_KEPT_CAP), SALES_KEPT_CAP);
    CHECK(t, sales_receipt(&g_s, 1) == NULL);
    CHECK_EQ_U64(t, sales_night(&g_s, NIGHT)->open, 1);
    CHECK_EQ_I64(t, sales_night(&g_s, NIGHT)->open_cents, 4600);
    CHECK(t, sfx_refused_with(put(&done), g_out, SALES_REJECT_TOO_OLD));
    CHECK_EQ_U64(t, sales_night(&g_s, NIGHT)->open, 1);
}

static void t_a_kept_receipt_of_a_frozen_night_is_still_corrected(ctest_t *t) {
    sales_receipt_t kept = sfx_sale(2, NIGHT);
    reset();
    (void)put_receipts(1, SALES_KEPT_CAP + 1u);
    sfx_amounts(&kept, 100, 0, 0, 0);
    CHECK_EQ_U64(t, put(&kept), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, SALES_RECEIPT_SET);
    CHECK_EQ_I64(t, sales_night(&g_s, NIGHT)->bar_cents, (RECEIPTS_PER_NIGHT - 1) * 4450 + 100);
    CHECK_EQ_U64(t, g_s.kept[1].receipt, 2);
    CHECK_EQ_U64(t, g_s.kept_next, 1);
}

static void t_new_receipts_after_the_frozen_night_are_accepted(ctest_t *t) {
    sales_receipt_t newer = sfx_sale(9001, NIGHT + 1), older = sfx_sale(9002, NIGHT);
    reset();
    (void)put_receipts(1, SALES_KEPT_CAP + 1u);
    CHECK_EQ_U64(t, put(&newer), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, SALES_RECEIPT_SET);
    CHECK(t, sfx_refused_with(put(&older), g_out, SALES_REJECT_TOO_OLD));
}

static void t_the_frozen_night_never_moves_back(ctest_t *t) {
    sales_receipt_t first = sfx_sale(1, NIGHT + 3);
    reset();
    CHECK_EQ_U64(t, put(&first), 1);
    CHECK_EQ_U64(t, put_receipts(2, SALES_KEPT_CAP), SALES_KEPT_CAP);
    CHECK_EQ_I64(t, sales_frozen_up_to(&g_s), NIGHT + 3);
    CHECK_EQ_U64(t, put_receipts(SALES_KEPT_CAP + 2u, 1), 1);
    CHECK(t, sales_receipt(&g_s, 2) == NULL);
    CHECK_EQ_I64(t, sales_frozen_up_to(&g_s), NIGHT + 3);
}

CTEST_SUITE("sales_capacity",
    {"night_1024_is_accepted_and_1025_refused_full", t_night_1024_is_accepted_and_1025_refused_full},
    {"a_known_night_still_takes_receipts_when_full", t_a_known_night_still_takes_receipts_when_full},
    {"a_full_table_refuses_moving_a_kept_receipt_to_a_new_night",
     t_a_full_table_refuses_moving_a_kept_receipt_to_a_new_night},
    {"receipt_4096_is_kept_without_eviction", t_receipt_4096_is_kept_without_eviction},
    {"receipt_4097_evicts_the_oldest_and_freezes_its_night", t_receipt_4097_evicts_the_oldest_and_freezes_its_night},
    {"a_correction_of_an_evicted_receipt_is_refused_and_counted",
     t_a_correction_of_an_evicted_receipt_is_refused_and_counted},
    {"an_evicted_open_receipt_stays_counted_as_open", t_an_evicted_open_receipt_stays_counted_as_open},
    {"a_kept_receipt_of_a_frozen_night_is_still_corrected", t_a_kept_receipt_of_a_frozen_night_is_still_corrected},
    {"new_receipts_after_the_frozen_night_are_accepted", t_new_receipts_after_the_frozen_night_are_accepted},
    {"the_frozen_night_never_moves_back", t_the_frozen_night_never_moves_back})
