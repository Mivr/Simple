#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/sales/sales.h"

int64_t sfx_start(int32_t night);
sales_receipt_t sfx_receipt(uint32_t id, int32_t night, uint8_t status, uint8_t kind, uint8_t reg);
sales_receipt_t sfx_sale(uint32_t id, int32_t night);
unsigned sfx_put_receipt(sales_slice_t *slice, const sales_receipt_t *receipt, ev_t *out);
unsigned sfx_put_totals(sales_slice_t *slice, int32_t night, int64_t bar, int64_t door, ev_t *out);
unsigned sfx_put_mark(sales_slice_t *slice, int64_t up_to_utc, ev_t *out);

enum { NIGHT = 20792 };

static sales_slice_t g_s;
static ev_t g_out[4];
static const sales_night_t *g_nights[8];

static void reset(void) {
    memset(&g_s, 0, sizeof g_s);
    memset(g_nights, 0, sizeof g_nights);
}

static void put_sale(uint32_t id, int32_t night) {
    sales_receipt_t sale = sfx_sale(id, night);
    (void)sfx_put_receipt(&g_s, &sale, g_out);
}

static void put_open(uint32_t id) {
    sales_receipt_t open = sfx_receipt(id, NIGHT, SALES_STATUS_OPEN, SALES_KIND_SALE, SALES_REG_BAR);
    (void)sfx_put_receipt(&g_s, &open, g_out);
}

static void put_nights_out_of_order(void) {
    put_sale(1, NIGHT + 4);
    put_sale(2, NIGHT);
    (void)sfx_put_totals(&g_s, NIGHT - 3, 100, 200, g_out);
    put_sale(3, NIGHT + 2);
    put_sale(4, NIGHT + 9);
}

static void t_nights_are_kept_ascending(ctest_t *t) {
    reset();
    put_nights_out_of_order();
    CHECK_EQ_U64(t, g_s.n_nights, 5);
    CHECK_EQ_I64(t, g_s.nights[0].night, NIGHT - 3);
    CHECK_EQ_I64(t, g_s.nights[1].night, NIGHT);
    CHECK_EQ_I64(t, g_s.nights[2].night, NIGHT + 2);
    CHECK_EQ_I64(t, g_s.nights[3].night, NIGHT + 4);
    CHECK_EQ_I64(t, g_s.nights[4].night, NIGHT + 9);
}

static void t_night_finds_a_record_or_null(ctest_t *t) {
    reset();
    put_nights_out_of_order();
    CHECK(t, sales_night(&g_s, NIGHT + 2) == &g_s.nights[2]);
    CHECK(t, sales_night(&g_s, NIGHT - 3) == &g_s.nights[0]);
    CHECK(t, sales_night(&g_s, NIGHT + 1) == NULL);
    CHECK(t, sales_night(&g_s, NIGHT + 10) == NULL);
    CHECK(t, sales_night(NULL, NIGHT) == NULL);
}

static void t_nights_between_is_inclusive_ascending_and_capped(ctest_t *t) {
    reset();
    put_nights_out_of_order();
    CHECK_EQ_U64(t, sales_nights_between(&g_s, NIGHT, NIGHT + 4, g_nights, 8), 3);
    CHECK_EQ_I64(t, g_nights[0]->night, NIGHT);
    CHECK_EQ_I64(t, g_nights[2]->night, NIGHT + 4);
    CHECK_EQ_U64(t, sales_nights_between(&g_s, NIGHT + 1, NIGHT + 100, g_nights, 2), 2);
    CHECK_EQ_I64(t, g_nights[0]->night, NIGHT + 2);
    CHECK_EQ_I64(t, g_nights[1]->night, NIGHT + 4);
    CHECK_EQ_U64(t, sales_nights_between(&g_s, NIGHT + 5, NIGHT + 8, g_nights, 8), 0);
    CHECK_EQ_U64(t, sales_nights_between(&g_s, NIGHT + 9, NIGHT + 9, g_nights, 8), 1);
}

static void t_nights_between_refuses_bad_input(ctest_t *t) {
    reset();
    put_nights_out_of_order();
    CHECK_EQ_U64(t, sales_nights_between(NULL, NIGHT, NIGHT + 4, g_nights, 8), 0);
    CHECK_EQ_U64(t, sales_nights_between(&g_s, NIGHT, NIGHT + 4, NULL, 8), 0);
    CHECK_EQ_U64(t, sales_nights_between(&g_s, NIGHT, NIGHT + 4, g_nights, 0), 0);
    CHECK_EQ_U64(t, sales_nights_between(&g_s, NIGHT + 4, NIGHT, g_nights, 8), 0);
}

static void t_night_is_final_from_the_end_of_the_night(ctest_t *t) {
    int64_t end = sfx_start(NIGHT + 1);
    reset();
    put_sale(1, NIGHT);
    (void)sfx_put_mark(&g_s, end - 1, g_out);
    CHECK(t, !sales_night_final(&g_s, NIGHT));
    CHECK(t, sales_night_final(&g_s, NIGHT - 1));
    (void)sfx_put_mark(&g_s, end, g_out);
    CHECK(t, sales_night_final(&g_s, NIGHT));
    CHECK(t, !sales_night_final(&g_s, NIGHT + 1));
}

static void t_a_totals_night_is_final_and_bad_input_is_not(ctest_t *t) {
    reset();
    (void)sfx_put_totals(&g_s, NIGHT, 100, 200, g_out);
    CHECK(t, sales_night_final(&g_s, NIGHT));
    CHECK(t, !sales_night_final(&g_s, NIGHT + 1));
    g_s.taken_up_to_utc = sfx_start(SALES_NIGHT_MAX + 1);
    CHECK(t, sales_night_final(&g_s, SALES_NIGHT_MAX));
    CHECK(t, !sales_night_final(&g_s, SALES_NIGHT_MAX + 1));
    CHECK(t, !sales_night_final(&g_s, SALES_NIGHT_MIN - 1));
    CHECK(t, !sales_night_final(NULL, NIGHT));
}

static void t_open_receipts_do_not_stop_a_night_from_being_final(ctest_t *t) {
    reset();
    put_open(5);
    (void)sfx_put_mark(&g_s, sfx_start(NIGHT + 1), g_out);
    CHECK(t, sales_night_final(&g_s, NIGHT));
}

static void t_nights_full_and_taken_up_to_report_the_slice(ctest_t *t) {
    reset();
    CHECK(t, !sales_nights_full(&g_s));
    CHECK(t, !sales_nights_full(NULL));
    g_s.n_nights = SALES_NIGHTS_CAP;
    CHECK(t, sales_nights_full(&g_s));
    reset();
    CHECK_EQ_I64(t, sales_taken_up_to(&g_s), 0);
    (void)sfx_put_mark(&g_s, sfx_start(NIGHT) + 77, g_out);
    CHECK_EQ_I64(t, sales_taken_up_to(&g_s), sfx_start(NIGHT) + 77);
    CHECK_EQ_I64(t, sales_taken_up_to(NULL), 0);
}

static void t_receipt_returns_the_kept_record(ctest_t *t) {
    const sales_kept_t *kept;
    reset();
    put_sale(31, NIGHT);
    kept = sales_receipt(&g_s, 31);
    CHECK(t, kept != NULL);
    CHECK_EQ_I64(t, kept->night, NIGHT);
    CHECK_EQ_U64(t, kept->status, SALES_STATUS_COMPLETE);
    CHECK_EQ_I64(t, kept->card_cents, 3400);
    CHECK(t, sales_receipt(&g_s, 32) == NULL);
    CHECK(t, sales_receipt(&g_s, 0) == NULL);
    CHECK(t, sales_receipt(NULL, 31) == NULL);
}

static void t_open_receipts_lists_the_lowest_ids_ascending(ctest_t *t) {
    uint32_t ids[4] = {0};
    reset();
    put_open(50);
    put_sale(10, NIGHT);
    put_open(7);
    put_open(30);
    put_open(9);
    CHECK_EQ_U64(t, sales_open_receipts(&g_s, ids, 4), 4);
    CHECK_EQ_U64(t, ids[0], 7);
    CHECK_EQ_U64(t, ids[1], 9);
    CHECK_EQ_U64(t, ids[2], 30);
    CHECK_EQ_U64(t, ids[3], 50);
    CHECK_EQ_U64(t, sales_open_receipts(&g_s, ids, 2), 2);
    CHECK_EQ_U64(t, ids[0], 7);
    CHECK_EQ_U64(t, ids[1], 9);
}

static void t_open_receipts_refuses_bad_input(ctest_t *t) {
    uint32_t ids[2] = {0};
    reset();
    put_open(5);
    CHECK_EQ_U64(t, sales_open_receipts(NULL, ids, 2), 0);
    CHECK_EQ_U64(t, sales_open_receipts(&g_s, NULL, 2), 0);
    CHECK_EQ_U64(t, sales_open_receipts(&g_s, ids, 0), 0);
    CHECK_EQ_U64(t, sales_open_receipts(&g_s, ids, 2), 1);
}

static void t_frozen_up_to_reports_the_slice(ctest_t *t) {
    reset();
    CHECK_EQ_I64(t, sales_frozen_up_to(&g_s), 0);
    g_s.frozen_up_to_night = NIGHT;
    CHECK_EQ_I64(t, sales_frozen_up_to(&g_s), NIGHT);
    CHECK_EQ_I64(t, sales_frozen_up_to(NULL), 0);
}

CTEST_SUITE("sales_select",
    {"nights_are_kept_ascending", t_nights_are_kept_ascending},
    {"night_finds_a_record_or_null", t_night_finds_a_record_or_null},
    {"nights_between_is_inclusive_ascending_and_capped", t_nights_between_is_inclusive_ascending_and_capped},
    {"nights_between_refuses_bad_input", t_nights_between_refuses_bad_input},
    {"night_is_final_from_the_end_of_the_night", t_night_is_final_from_the_end_of_the_night},
    {"a_totals_night_is_final_and_bad_input_is_not", t_a_totals_night_is_final_and_bad_input_is_not},
    {"open_receipts_do_not_stop_a_night_from_being_final", t_open_receipts_do_not_stop_a_night_from_being_final},
    {"nights_full_and_taken_up_to_report_the_slice", t_nights_full_and_taken_up_to_report_the_slice},
    {"receipt_returns_the_kept_record", t_receipt_returns_the_kept_record},
    {"open_receipts_lists_the_lowest_ids_ascending", t_open_receipts_lists_the_lowest_ids_ascending},
    {"open_receipts_refuses_bad_input", t_open_receipts_refuses_bad_input},
    {"frozen_up_to_reports_the_slice", t_frozen_up_to_reports_the_slice})
