#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/sales/sales.h"

int64_t sfx_start(int32_t night);
sales_receipt_t sfx_receipt(uint32_t id, int32_t night, uint8_t status, uint8_t kind, uint8_t reg);
void sfx_amounts(sales_receipt_t *receipt, int32_t cash, int32_t card, int32_t other, int32_t tip);
unsigned sfx_put_receipt(sales_slice_t *slice, const sales_receipt_t *receipt, ev_t *out);
void sfx_fold(sales_slice_t *slice, uint16_t type, const void *payload, size_t bytes);

enum {
    NIGHT = 20792,
    LAST_NOVEMBER_NIGHT = 20787,
    DECEMBER_FIRST = 20788,
    MID_DECEMBER_NIGHT = 20802,
    LAST_DECEMBER_NIGHT = 20818,
    JANUARY_FIRST = 20819,
    NOVEMBER_FIRST = 20758,
    LONG_NIGHT = 20750,
    SHORT_NIGHT = 20540,
    HOUR_S = 3600,
    MIDNIGHT_AFTER_S = 43200,
    LAST_HOUR = 23
};

static sales_slice_t g_s;
static ev_t g_out[2];
static sales_hour_t g_hours[SALES_NIGHT_HOURS];

static void reset(void) {
    memset(&g_s, 0, sizeof g_s);
}

static sales_receipt_t receipt_at(uint32_t id, int32_t night, uint8_t reg, int64_t after_start_s) {
    sales_receipt_t receipt = sfx_receipt(id, night, SALES_STATUS_COMPLETE, SALES_KIND_SALE, reg);
    receipt.complete_utc = sfx_start(night) + after_start_s;
    return receipt;
}

static unsigned put(const sales_receipt_t *receipt) {
    return sfx_put_receipt(&g_s, receipt, g_out);
}

static void put_cash(uint32_t id, int32_t night, uint8_t reg, int64_t after_start_s, int32_t cash) {
    sales_receipt_t receipt = receipt_at(id, night, reg, after_start_s);
    sfx_amounts(&receipt, cash, 0, 0, 0);
    (void)put(&receipt);
}

static const sales_split_t *split_of(int32_t night, unsigned row, unsigned part) {
    const sales_night_t *record = sales_night(&g_s, night);
    return record == NULL ? NULL : &record->split[row][part];
}

static const sales_hour_t *hour_of(int32_t night, unsigned row, unsigned hour) {
    const sales_night_t *record = sales_night(&g_s, night);
    return record == NULL ? NULL : &record->hours[row][hour];
}

static bool split_is_zero(const sales_split_t *split) {
    static const sales_split_t zero;
    return split != NULL && memcmp(split, &zero, sizeof zero) == 0;
}

static bool hours_are_zero(const sales_night_t *record) {
    static const sales_hour_t zero[SALES_SPLIT_REGISTERS][SALES_NIGHT_HOURS];
    return record != NULL && memcmp(record->hours, zero, sizeof zero) == 0;
}

static void t_receipts_at_23_59_59_and_at_midnight_fall_in_two_parts(ctest_t *t) {
    sales_receipt_t before = receipt_at(1, NIGHT, SALES_REG_BAR, MIDNIGHT_AFTER_S - 1);
    sales_receipt_t after = receipt_at(2, NIGHT, SALES_REG_BAR, MIDNIGHT_AFTER_S);
    reset();
    sfx_amounts(&after, 700, 2500, 300, 200);
    CHECK_EQ_U64(t, put(&before), 1);
    CHECK_EQ_U64(t, put(&after), 1);
    CHECK_EQ_I64(t, split_of(NIGHT, SALES_SPLIT_BAR, SALES_PART_START_DAY)->cash_cents, 1200);
    CHECK_EQ_I64(t, split_of(NIGHT, SALES_SPLIT_BAR, SALES_PART_START_DAY)->card_cents, 3400);
    CHECK_EQ_I64(t, split_of(NIGHT, SALES_SPLIT_BAR, SALES_PART_START_DAY)->tip_cents, 150);
    CHECK_EQ_I64(t, split_of(NIGHT, SALES_SPLIT_BAR, SALES_PART_AFTER_MIDNIGHT)->cash_cents, 700);
    CHECK_EQ_I64(t, split_of(NIGHT, SALES_SPLIT_BAR, SALES_PART_AFTER_MIDNIGHT)->card_cents, 2500);
    CHECK_EQ_I64(t, split_of(NIGHT, SALES_SPLIT_BAR, SALES_PART_AFTER_MIDNIGHT)->other_cents, 300);
    CHECK_EQ_I64(t, split_of(NIGHT, SALES_SPLIT_BAR, SALES_PART_AFTER_MIDNIGHT)->tip_cents, 200);
    CHECK_EQ_I64(t, split_of(NIGHT, SALES_SPLIT_BAR, SALES_PART_AFTER_MIDNIGHT)->refund_cents, 0);
    CHECK(t, split_is_zero(split_of(NIGHT, SALES_SPLIT_DOOR, SALES_PART_START_DAY)));
    CHECK(t, split_is_zero(split_of(NIGHT, SALES_SPLIT_DOOR, SALES_PART_AFTER_MIDNIGHT)));
    CHECK_EQ_U64(t, hour_of(NIGHT, SALES_SPLIT_BAR, 11)->receipts, 1);
    CHECK_EQ_I64(t, hour_of(NIGHT, SALES_SPLIT_BAR, 11)->cents, 1200 + 3400 - 150);
    CHECK_EQ_U64(t, hour_of(NIGHT, SALES_SPLIT_BAR, 12)->receipts, 1);
    CHECK_EQ_I64(t, hour_of(NIGHT, SALES_SPLIT_BAR, 12)->cents, 700 + 2500 + 300 - 200);
}

static void t_a_correction_across_midnight_moves_its_part_and_hour(ctest_t *t) {
    sales_receipt_t receipt = receipt_at(5, NIGHT, SALES_REG_DOOR, MIDNIGHT_AFTER_S - 1);
    reset();
    (void)put(&receipt);
    receipt.complete_utc = sfx_start(NIGHT) + MIDNIGHT_AFTER_S + 2 * HOUR_S;
    sfx_amounts(&receipt, 900, 0, 0, 0);
    CHECK_EQ_U64(t, put(&receipt), 1);
    CHECK(t, split_is_zero(split_of(NIGHT, SALES_SPLIT_DOOR, SALES_PART_START_DAY)));
    CHECK_EQ_I64(t, split_of(NIGHT, SALES_SPLIT_DOOR, SALES_PART_AFTER_MIDNIGHT)->cash_cents, 900);
    CHECK_EQ_I64(t, split_of(NIGHT, SALES_SPLIT_DOOR, SALES_PART_AFTER_MIDNIGHT)->card_cents, 0);
    CHECK_EQ_U64(t, hour_of(NIGHT, SALES_SPLIT_DOOR, 11)->receipts, 0);
    CHECK_EQ_I64(t, hour_of(NIGHT, SALES_SPLIT_DOOR, 11)->cents, 0);
    CHECK_EQ_U64(t, hour_of(NIGHT, SALES_SPLIT_DOOR, 14)->receipts, 1);
    CHECK_EQ_I64(t, hour_of(NIGHT, SALES_SPLIT_DOOR, 14)->cents, 900);
    CHECK_EQ_I64(t, sales_night(&g_s, NIGHT)->door_cents, 900);
}

static void t_a_receipt_fact_with_a_new_time_alone_moves_its_part(ctest_t *t) {
    sales_receipt_t receipt = receipt_at(6, NIGHT, SALES_REG_BAR, MIDNIGHT_AFTER_S + HOUR_S);
    reset();
    sfx_fold(&g_s, SALES_RECEIPT_SET, &receipt, sizeof receipt);
    receipt.complete_utc = sfx_start(NIGHT) + 2 * HOUR_S;
    sfx_fold(&g_s, SALES_RECEIPT_SET, &receipt, sizeof receipt);
    CHECK(t, split_is_zero(split_of(NIGHT, SALES_SPLIT_BAR, SALES_PART_AFTER_MIDNIGHT)));
    CHECK_EQ_I64(t, split_of(NIGHT, SALES_SPLIT_BAR, SALES_PART_START_DAY)->cash_cents, 1200);
    CHECK_EQ_U64(t, hour_of(NIGHT, SALES_SPLIT_BAR, 13)->receipts, 0);
    CHECK_EQ_U64(t, hour_of(NIGHT, SALES_SPLIT_BAR, 2)->receipts, 1);
    CHECK_EQ_U64(t, sales_night(&g_s, NIGHT)->receipts, 1);
}

static void t_a_delivery_changing_only_the_time_keeps_the_stored_part(ctest_t *t) {
    sales_receipt_t receipt = receipt_at(7, NIGHT, SALES_REG_BAR, MIDNIGHT_AFTER_S - 60);
    reset();
    (void)put(&receipt);
    receipt.complete_utc += 120;
    CHECK_EQ_U64(t, put(&receipt), 0);
    CHECK_EQ_I64(t, split_of(NIGHT, SALES_SPLIT_BAR, SALES_PART_START_DAY)->cash_cents, 1200);
    CHECK(t, split_is_zero(split_of(NIGHT, SALES_SPLIT_BAR, SALES_PART_AFTER_MIDNIGHT)));
}

static void t_refunds_subtract_and_add_their_totals(ctest_t *t) {
    sales_receipt_t refund = receipt_at(9, NIGHT, SALES_REG_DOOR, MIDNIGHT_AFTER_S + HOUR_S);
    reset();
    put_cash(8, NIGHT, SALES_REG_DOOR, MIDNIGHT_AFTER_S + 60, 5000);
    refund.kind = SALES_KIND_REFUND;
    sfx_amounts(&refund, 1000, 500, 0, 100);
    CHECK_EQ_U64(t, put(&refund), 1);
    CHECK_EQ_I64(t, split_of(NIGHT, SALES_SPLIT_DOOR, SALES_PART_AFTER_MIDNIGHT)->cash_cents, 4000);
    CHECK_EQ_I64(t, split_of(NIGHT, SALES_SPLIT_DOOR, SALES_PART_AFTER_MIDNIGHT)->card_cents, -500);
    CHECK_EQ_I64(t, split_of(NIGHT, SALES_SPLIT_DOOR, SALES_PART_AFTER_MIDNIGHT)->tip_cents, -100);
    CHECK_EQ_I64(t, split_of(NIGHT, SALES_SPLIT_DOOR, SALES_PART_AFTER_MIDNIGHT)->refund_cents, 1500);
    CHECK_EQ_U64(t, hour_of(NIGHT, SALES_SPLIT_DOOR, 12)->receipts, 1);
    CHECK_EQ_I64(t, hour_of(NIGHT, SALES_SPLIT_DOOR, 12)->cents, 5000);
    CHECK_EQ_U64(t, hour_of(NIGHT, SALES_SPLIT_DOOR, 13)->receipts, 0);
    CHECK_EQ_I64(t, hour_of(NIGHT, SALES_SPLIT_DOOR, 13)->cents, -1400);
    refund.status = SALES_STATUS_VOID;
    CHECK_EQ_U64(t, put(&refund), 1);
    CHECK_EQ_I64(t, split_of(NIGHT, SALES_SPLIT_DOOR, SALES_PART_AFTER_MIDNIGHT)->refund_cents, 0);
    CHECK_EQ_I64(t, hour_of(NIGHT, SALES_SPLIT_DOOR, 13)->cents, 0);
}

static void t_open_void_and_other_register_receipts_add_nothing(ctest_t *t) {
    sales_receipt_t open = sfx_receipt(11, NIGHT, SALES_STATUS_OPEN, SALES_KIND_SALE, SALES_REG_BAR);
    sales_receipt_t voided = sfx_receipt(12, NIGHT, SALES_STATUS_VOID, SALES_KIND_SALE, SALES_REG_DOOR);
    sales_receipt_t other = receipt_at(13, NIGHT, SALES_REG_OTHER, HOUR_S);
    reset();
    (void)put(&open);
    (void)put(&voided);
    (void)put(&other);
    CHECK_EQ_I64(t, sales_night(&g_s, NIGHT)->other_reg_cents, 1200 + 3400 - 150);
    CHECK_EQ_U64(t, sales_night(&g_s, NIGHT)->open, 1);
    CHECK(t, split_is_zero(split_of(NIGHT, SALES_SPLIT_BAR, SALES_PART_START_DAY)));
    CHECK(t, split_is_zero(split_of(NIGHT, SALES_SPLIT_DOOR, SALES_PART_START_DAY)));
    CHECK(t, hours_are_zero(sales_night(&g_s, NIGHT)));
    open = receipt_at(11, NIGHT, SALES_REG_BAR, 3 * HOUR_S);
    (void)put(&open);
    CHECK_EQ_U64(t, hour_of(NIGHT, SALES_SPLIT_BAR, 3)->receipts, 1);
    open.status = SALES_STATUS_VOID;
    (void)put(&open);
    CHECK(t, hours_are_zero(sales_night(&g_s, NIGHT)));
    CHECK(t, split_is_zero(split_of(NIGHT, SALES_SPLIT_BAR, SALES_PART_START_DAY)));
}

static void put_the_december_nights(void) {
    put_cash(21, LAST_NOVEMBER_NIGHT, SALES_REG_BAR, 10 * HOUR_S, 100);
    put_cash(22, LAST_NOVEMBER_NIGHT, SALES_REG_BAR, 13 * HOUR_S, 200);
    put_cash(23, MID_DECEMBER_NIGHT, SALES_REG_BAR, 10 * HOUR_S, 1000);
    put_cash(24, MID_DECEMBER_NIGHT, SALES_REG_BAR, 13 * HOUR_S, 2000);
    put_cash(25, LAST_DECEMBER_NIGHT, SALES_REG_BAR, 10 * HOUR_S, 400);
    put_cash(26, LAST_DECEMBER_NIGHT, SALES_REG_BAR, 13 * HOUR_S, 800);
    put_cash(27, MID_DECEMBER_NIGHT, SALES_REG_DOOR, 14 * HOUR_S, 50);
}

static void t_a_month_takes_the_part_after_midnight_of_the_night_before_it(ctest_t *t) {
    sales_month_t month;
    reset();
    put_the_december_nights();
    CHECK(t, sales_month_register(&g_s, SALES_REG_BAR, DECEMBER_FIRST, &month));
    CHECK_EQ_I64(t, month.cash_cents, 200 + 1000 + 2000 + 400);
    CHECK_EQ_I64(t, month.card_cents, 0);
    CHECK_EQ_U64(t, month.nights, 3);
    CHECK(t, sales_month_register(&g_s, SALES_REG_BAR, NOVEMBER_FIRST, &month));
    CHECK_EQ_I64(t, month.cash_cents, 100);
    CHECK_EQ_U64(t, month.nights, 1);
    CHECK(t, sales_month_register(&g_s, SALES_REG_BAR, JANUARY_FIRST, &month));
    CHECK_EQ_I64(t, month.cash_cents, 800);
    CHECK_EQ_U64(t, month.nights, 1);
    CHECK(t, sales_month_register(&g_s, SALES_REG_DOOR, DECEMBER_FIRST, &month));
    CHECK_EQ_I64(t, month.cash_cents, 50);
}

static void t_a_month_sums_tips_and_refunds(ctest_t *t) {
    sales_receipt_t refund = receipt_at(31, NIGHT, SALES_REG_BAR, HOUR_S);
    sales_month_t month;
    reset();
    (void)put(&refund);
    refund.receipt = 32;
    refund.kind = SALES_KIND_REFUND;
    sfx_amounts(&refund, 300, 0, 0, 0);
    (void)put(&refund);
    CHECK(t, sales_month_register(&g_s, SALES_REG_BAR, DECEMBER_FIRST, &month));
    CHECK_EQ_I64(t, month.cash_cents, 1200 - 300);
    CHECK_EQ_I64(t, month.card_cents, 3400);
    CHECK_EQ_I64(t, month.other_cents, 0);
    CHECK_EQ_I64(t, month.tip_cents, 150);
    CHECK_EQ_I64(t, month.refund_cents, 300);
    CHECK_EQ_U64(t, month.nights, 1);
    CHECK_EQ_U64(t, month.reserved, 0);
}

static void t_a_month_without_nights_is_zero(ctest_t *t) {
    sales_month_t month;
    reset();
    memset(&month, 0x5A, sizeof month);
    CHECK(t, sales_month_register(&g_s, SALES_REG_DOOR, DECEMBER_FIRST, &month));
    CHECK_EQ_I64(t, month.cash_cents, 0);
    CHECK_EQ_I64(t, month.refund_cents, 0);
    CHECK_EQ_U64(t, month.nights, 0);
}

static void t_a_month_refuses_bad_input(ctest_t *t) {
    sales_month_t month;
    reset();
    put_the_december_nights();
    CHECK(t, !sales_month_register(NULL, SALES_REG_BAR, DECEMBER_FIRST, &month));
    CHECK(t, !sales_month_register(&g_s, SALES_REG_BAR, DECEMBER_FIRST, NULL));
    CHECK(t, !sales_month_register(&g_s, SALES_REG_OTHER, DECEMBER_FIRST, &month));
    CHECK(t, !sales_month_register(&g_s, 0, DECEMBER_FIRST, &month));
    CHECK(t, !sales_month_register(&g_s, SALES_REG_BAR, DECEMBER_FIRST + 1, &month));
    CHECK(t, !sales_month_register(&g_s, SALES_REG_BAR, 0, &month));
    CHECK(t, !sales_month_register(&g_s, SALES_REG_BAR, INT32_MIN, &month));
    CHECK(t, !sales_month_register(&g_s, SALES_REG_BAR, INT32_MAX, &month));
    CHECK_EQ_I64(t, month.cash_cents, 0);
    CHECK_EQ_U64(t, month.nights, 0);
}

static void t_hours_clamp_at_the_last_bucket_on_the_long_night(ctest_t *t) {
    reset();
    put_cash(41, LONG_NIGHT, SALES_REG_BAR, 0, 10);
    put_cash(42, LONG_NIGHT, SALES_REG_BAR, 23 * HOUR_S + 10, 20);
    put_cash(43, LONG_NIGHT, SALES_REG_BAR, 24 * HOUR_S + 1800, 40);
    put_cash(44, SHORT_NIGHT, SALES_REG_DOOR, 22 * HOUR_S + 100, 80);
    CHECK_EQ_U64(t, sales_night(&g_s, LONG_NIGHT)->receipts, 3);
    CHECK(t, sales_night_hours(&g_s, LONG_NIGHT, SALES_REG_BAR, g_hours));
    CHECK_EQ_U64(t, g_hours[0].receipts, 1);
    CHECK_EQ_I64(t, g_hours[0].cents, 10);
    CHECK_EQ_U64(t, g_hours[LAST_HOUR].receipts, 2);
    CHECK_EQ_I64(t, g_hours[LAST_HOUR].cents, 60);
    CHECK(t, sales_night_hours(&g_s, SHORT_NIGHT, SALES_REG_DOOR, g_hours));
    CHECK_EQ_U64(t, g_hours[22].receipts, 1);
    CHECK_EQ_U64(t, g_hours[LAST_HOUR].receipts, 0);
}

static void t_night_hours_are_zero_for_a_night_without_record(ctest_t *t) {
    reset();
    put_cash(51, NIGHT, SALES_REG_DOOR, 5 * HOUR_S, 600);
    memset(g_hours, 0x5A, sizeof g_hours);
    CHECK(t, sales_night_hours(&g_s, NIGHT + 1, SALES_REG_DOOR, g_hours));
    CHECK_EQ_U64(t, g_hours[0].receipts, 0);
    CHECK_EQ_I64(t, g_hours[LAST_HOUR].cents, 0);
    CHECK(t, sales_night_hours(&g_s, NIGHT, SALES_REG_BAR, g_hours));
    CHECK_EQ_U64(t, g_hours[5].receipts, 0);
    CHECK(t, sales_night_hours(&g_s, NIGHT, SALES_REG_DOOR, g_hours));
    CHECK_EQ_U64(t, g_hours[5].receipts, 1);
    CHECK_EQ_I64(t, g_hours[5].cents, 600);
    CHECK_EQ_U64(t, g_hours[5].reserved, 0);
}

static void t_night_hours_refuse_bad_input(ctest_t *t) {
    reset();
    put_cash(52, NIGHT, SALES_REG_DOOR, 5 * HOUR_S, 600);
    CHECK(t, !sales_night_hours(NULL, NIGHT, SALES_REG_DOOR, g_hours));
    CHECK(t, !sales_night_hours(&g_s, NIGHT, SALES_REG_DOOR, NULL));
    CHECK(t, !sales_night_hours(&g_s, NIGHT, SALES_REG_OTHER, g_hours));
    CHECK(t, !sales_night_hours(&g_s, NIGHT, 0, g_hours));
    CHECK(t, !sales_night_hours(&g_s, SALES_NIGHT_MIN - 1, SALES_REG_DOOR, g_hours));
    CHECK(t, !sales_night_hours(&g_s, SALES_NIGHT_MAX + 1, SALES_REG_DOOR, g_hours));
    CHECK(t, !sales_night_hours(&g_s, INT32_MIN, SALES_REG_DOOR, g_hours));
    CHECK_EQ_U64(t, g_hours[5].receipts, 0);
}

static void t_hour_receipts_saturate_and_cents_wrap_back_exactly(ctest_t *t) {
    sales_night_t *record;
    reset();
    put_cash(61, NIGHT, SALES_REG_BAR, HOUR_S, 1000);
    record = &g_s.nights[0];
    record->hours[SALES_SPLIT_BAR][1].receipts = UINT16_MAX - 1u;
    record->hours[SALES_SPLIT_BAR][1].cents = INT32_MAX - 10;
    put_cash(62, NIGHT, SALES_REG_BAR, HOUR_S, 1000);
    put_cash(63, NIGHT, SALES_REG_BAR, HOUR_S, 1000);
    CHECK_EQ_U64(t, record->hours[SALES_SPLIT_BAR][1].receipts, UINT16_MAX);
    put_cash(63, NIGHT, SALES_REG_BAR, 2 * HOUR_S, 1500);
    put_cash(62, NIGHT, SALES_REG_BAR, 2 * HOUR_S, 1500);
    CHECK_EQ_U64(t, record->hours[SALES_SPLIT_BAR][1].receipts, UINT16_MAX - 2u);
    CHECK_EQ_I64(t, record->hours[SALES_SPLIT_BAR][1].cents, INT32_MAX - 10);
    CHECK_EQ_U64(t, record->hours[SALES_SPLIT_BAR][2].receipts, 2);
    CHECK_EQ_I64(t, record->hours[SALES_SPLIT_BAR][2].cents, 3000);
}

static void t_a_totals_night_has_no_split(ctest_t *t) {
    sales_night_totals_t totals;
    memset(&totals, 0, sizeof totals);
    totals.night = NIGHT;
    totals.bar_cents = 90000;
    totals.door_cents = 30000;
    reset();
    sfx_fold(&g_s, SALES_NIGHT_TOTALS_SET, &totals, sizeof totals);
    CHECK(t, split_is_zero(split_of(NIGHT, SALES_SPLIT_BAR, SALES_PART_START_DAY)));
    CHECK(t, hours_are_zero(sales_night(&g_s, NIGHT)));
    put_cash(71, NIGHT, SALES_REG_BAR, HOUR_S, 250);
    CHECK_EQ_I64(t, split_of(NIGHT, SALES_SPLIT_BAR, SALES_PART_START_DAY)->cash_cents, 250);
    CHECK_EQ_I64(t, sales_night(&g_s, NIGHT)->bar_cents, 250);
}

CTEST_SUITE("sales_split",
    {"receipts_at_23_59_59_and_at_midnight_fall_in_two_parts",
     t_receipts_at_23_59_59_and_at_midnight_fall_in_two_parts},
    {"a_correction_across_midnight_moves_its_part_and_hour",
     t_a_correction_across_midnight_moves_its_part_and_hour},
    {"a_receipt_fact_with_a_new_time_alone_moves_its_part", t_a_receipt_fact_with_a_new_time_alone_moves_its_part},
    {"a_delivery_changing_only_the_time_keeps_the_stored_part",
     t_a_delivery_changing_only_the_time_keeps_the_stored_part},
    {"refunds_subtract_and_add_their_totals", t_refunds_subtract_and_add_their_totals},
    {"open_void_and_other_register_receipts_add_nothing", t_open_void_and_other_register_receipts_add_nothing},
    {"a_month_takes_the_part_after_midnight_of_the_night_before_it",
     t_a_month_takes_the_part_after_midnight_of_the_night_before_it},
    {"a_month_sums_tips_and_refunds", t_a_month_sums_tips_and_refunds},
    {"a_month_without_nights_is_zero", t_a_month_without_nights_is_zero},
    {"a_month_refuses_bad_input", t_a_month_refuses_bad_input},
    {"hours_clamp_at_the_last_bucket_on_the_long_night", t_hours_clamp_at_the_last_bucket_on_the_long_night},
    {"night_hours_are_zero_for_a_night_without_record", t_night_hours_are_zero_for_a_night_without_record},
    {"night_hours_refuse_bad_input", t_night_hours_refuse_bad_input},
    {"hour_receipts_saturate_and_cents_wrap_back_exactly", t_hour_receipts_saturate_and_cents_wrap_back_exactly},
    {"a_totals_night_has_no_split", t_a_totals_night_has_no_split})
