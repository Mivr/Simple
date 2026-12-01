#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/fiscal/tests/fifx.h"

enum {
    TILL = 1,
    JOURNAL = 2,
    DOOR_JOURNAL = 3,
    CASH = 209250,
    CARD = 329520,
    TOTAL = 538770,
    TIPS = 21030,
    GROUP_B = 517740,
    VAT = 86290,
    REFUNDS = 1200,
    JOURNAL_CASH = 50000,
    DOOR_CARD = 70000,
    RATE_NINE = 900
};

static fifx_books_t g_books;
static sales_slice_t g_sales;
static fiscal_compare_t g_compare;
static fiscal_register_month_t g_month;

static int32_t november(void) {
    return fifx_month("2026-11");
}

static bool put_bar_receipts(void) {
    fifx_sale_t cash = fifx_sale(1, fifx_day("2026-11-06"), SALES_REG_BAR, 0, TIPS);
    fifx_sale_t card = fifx_sale(2, fifx_day("2026-11-07"), SALES_REG_BAR, CARD, 0);
    fifx_sale_t refund = fifx_sale(3, fifx_day("2026-11-07"), SALES_REG_BAR, 0, 0);
    cash.cash_cents = CASH + REFUNDS;
    refund.kind = SALES_KIND_REFUND;
    refund.cash_cents = REFUNDS;
    return fifx_put_sale(&g_sales, &cash) && fifx_put_sale(&g_sales, &card) && fifx_put_sale(&g_sales, &refund);
}

static bool add_devices(void) {
    fiscal_device_t till = fifx_device("bar-1", "XB000101", SALES_REG_BAR, FISCAL_MIRROR_POS, fifx_month("2026-06"));
    fiscal_device_t sums = fifx_device("bar-j", "XJ000301", SALES_REG_BAR, FISCAL_MIRROR_NONE, fifx_month("2026-03"));
    fiscal_device_t door = fifx_device("door-1", "XD000201", SALES_REG_DOOR, FISCAL_MIRROR_NONE, fifx_month("2026-02"));
    return fifx_add_device(&g_books, &till) && fifx_add_device(&g_books, &sums) && fifx_add_device(&g_books, &door);
}

static bool reset(void) {
    memset(&g_books, 0, sizeof g_books);
    memset(&g_sales, 0, sizeof g_sales);
    return add_devices() && put_bar_receipts();
}

static fiscal_report_t till_payments(void) {
    fiscal_report_t report = fifx_payments(TILL, november(), FISCAL_SOURCE_PRINTED, CASH, CARD);
    report.amounts[FISCAL_PAY_STORNO] = REFUNDS;
    return report;
}

static fiscal_report_t till_vat(void) {
    return fifx_vat(TILL, november(), FISCAL_SOURCE_PRINTED, TIPS, GROUP_B);
}

static bool put_journal_sums(uint8_t device, int64_t cash) {
    fiscal_report_t payments = fifx_payments(device, november(), FISCAL_SOURCE_ZSUM, cash, 0);
    fiscal_report_t vat = fifx_vat(device, november(), FISCAL_SOURCE_ZSUM, 0, cash);
    fifx_z(&payments, 1, 30, 30);
    fifx_z(&vat, 1, 30, 30);
    return fifx_put_report(&g_books, &payments) && fifx_put_report(&g_books, &vat);
}

static bool put_till(const fiscal_report_t *payments, const fiscal_report_t *vat) {
    return fifx_put_report(&g_books, payments) && fifx_put_report(&g_books, vat);
}

static bool compare(uint8_t register_kind) {
    return fiscal_compare(&g_books.fiscal, &g_sales, register_kind, november(), &g_compare);
}

static void t_printed_reports_equal_to_the_receipts_are_ok(ctest_t *test) {
    fiscal_report_t payments = till_payments();
    fiscal_report_t vat = till_vat();
    CHECK(test, reset() && put_till(&payments, &vat) && put_journal_sums(JOURNAL, JOURNAL_CASH));
    CHECK(test, compare(SALES_REG_BAR));
    CHECK_EQ_I64(test, g_compare.expected.total_cents, TOTAL);
    CHECK_EQ_I64(test, g_compare.payments[FISCAL_PAY_TOTAL], TOTAL);
    CHECK_EQ_I64(test, g_compare.vat[FISCAL_VAT_TOTAL], VAT);
    CHECK_EQ_I64(test, g_compare.payments_difference[FISCAL_PAY_STORNO], 0);
    CHECK_EQ_I64(test, g_compare.vat_difference[FISCAL_GROUP_B], 0);
    CHECK_EQ_U64(test, g_compare.pos_devices, 1);
    CHECK_EQ_U64(test, g_compare.none_devices, 1);
    CHECK(test, g_compare.has_payments && g_compare.has_vat && g_compare.files_ok && g_compare.vat_ok);
    CHECK(test, g_compare.ok && !g_compare.other_groups);
    CHECK_EQ_U64(test, g_compare.register_kind, SALES_REG_BAR);
}

static void t_a_journal_device_on_the_register_is_shown_not_compared(ctest_t *test) {
    fiscal_report_t payments = till_payments();
    fiscal_report_t vat = till_vat();
    CHECK(test, reset() && put_till(&payments, &vat) && put_journal_sums(JOURNAL, JOURNAL_CASH));
    CHECK(test, compare(SALES_REG_BAR));
    CHECK_EQ_I64(test, g_compare.zsum_payments[FISCAL_PAY_CASH], JOURNAL_CASH);
    CHECK_EQ_I64(test, g_compare.zsum_vat[FISCAL_GROUP_B], JOURNAL_CASH);
    CHECK_EQ_I64(test, g_compare.payments[FISCAL_PAY_CASH], CASH);
    CHECK_EQ_I64(test, g_compare.payments_difference[FISCAL_PAY_CASH], 0);
    CHECK(test, g_compare.ok);
}

static void t_a_journal_device_with_a_missing_sum_makes_the_register_open(ctest_t *test) {
    fiscal_report_t payments = till_payments();
    fiscal_report_t vat = till_vat();
    CHECK(test, reset() && put_till(&payments, &vat));
    CHECK(test, compare(SALES_REG_BAR));
    CHECK(test, !g_compare.ok);
    CHECK_EQ_U64(test, g_compare.none_devices, 1);
}

static void t_differences_up_to_a_euro_are_within_tolerance(ctest_t *test) {
    fiscal_report_t payments = till_payments();
    fiscal_report_t vat = till_vat();
    payments.amounts[FISCAL_PAY_CARD] += FISCAL_TOLERANCE_CENTS;
    payments.amounts[FISCAL_PAY_TOTAL] += FISCAL_TOLERANCE_CENTS;
    vat.amounts[FISCAL_GROUP_A] -= FISCAL_TOLERANCE_CENTS;
    CHECK(test, reset() && put_till(&payments, &vat) && put_journal_sums(JOURNAL, JOURNAL_CASH));
    CHECK(test, compare(SALES_REG_BAR));
    CHECK_EQ_I64(test, g_compare.payments_difference[FISCAL_PAY_CARD], FISCAL_TOLERANCE_CENTS);
    CHECK_EQ_I64(test, g_compare.vat_difference[FISCAL_GROUP_A], -FISCAL_TOLERANCE_CENTS);
    CHECK(test, g_compare.ok);
}

static void t_a_difference_above_a_euro_is_not_ok(ctest_t *test) {
    fiscal_report_t payments = till_payments();
    fiscal_report_t vat = till_vat();
    payments.amounts[FISCAL_PAY_STORNO] += FISCAL_TOLERANCE_CENTS + 1;
    CHECK(test, reset() && put_till(&payments, &vat) && put_journal_sums(JOURNAL, JOURNAL_CASH));
    CHECK(test, compare(SALES_REG_BAR));
    CHECK_EQ_I64(test, g_compare.payments_difference[FISCAL_PAY_STORNO], FISCAL_TOLERANCE_CENTS + 1);
    CHECK(test, !g_compare.ok);
}

static void t_a_missing_scan_or_report_is_not_ok(ctest_t *test) {
    fiscal_report_t payments = till_payments();
    fiscal_report_t vat = till_vat();
    payments.file = 0;
    CHECK(test, reset() && put_till(&payments, &vat) && put_journal_sums(JOURNAL, JOURNAL_CASH));
    CHECK(test, compare(SALES_REG_BAR));
    CHECK(test, !g_compare.files_ok && !g_compare.ok);
    CHECK(test, reset() && fifx_put_report(&g_books, &vat) && put_journal_sums(JOURNAL, JOURNAL_CASH));
    CHECK(test, compare(SALES_REG_BAR));
    CHECK(test, !g_compare.has_payments && g_compare.has_vat && g_compare.files_ok && !g_compare.ok);
}

static void t_a_month_printed_in_leva_is_shown_not_compared(ctest_t *test) {
    fiscal_report_t payments = till_payments();
    fiscal_report_t vat = till_vat();
    payments.currency = FIFX_LEVA;
    vat.currency = FIFX_LEVA;
    CHECK(test, reset() && put_till(&payments, &vat) && put_journal_sums(JOURNAL, JOURNAL_CASH));
    CHECK(test, compare(SALES_REG_BAR));
    CHECK(test, !g_compare.has_payments && !g_compare.has_vat && !g_compare.ok);
    CHECK_EQ_I64(test, g_compare.payments[FISCAL_PAY_TOTAL], 0);
}

static void t_group_b_must_be_printed_at_twenty_percent(ctest_t *test) {
    fiscal_report_t payments = till_payments();
    fiscal_report_t vat = till_vat();
    vat.rates[FISCAL_GROUP_B] = RATE_NINE;
    vat.amounts[FISCAL_VAT_TOTAL] = 42749;
    vat.flags = FISCAL_FLAG_OTHER_GROUPS;
    CHECK(test, reset() && put_till(&payments, &vat) && put_journal_sums(JOURNAL, JOURNAL_CASH));
    CHECK(test, compare(SALES_REG_BAR));
    CHECK(test, g_compare.vat_ok && g_compare.other_groups && !g_compare.ok);
}

static void t_vat_groups_that_do_not_add_up_are_not_ok(ctest_t *test) {
    fiscal_report_t payments = till_payments();
    fiscal_report_t vat = till_vat();
    vat.amounts[FISCAL_VAT_TOTAL] += 2000;
    CHECK(test, reset() && put_till(&payments, &vat) && put_journal_sums(JOURNAL, JOURNAL_CASH));
    CHECK(test, compare(SALES_REG_BAR));
    CHECK(test, !g_compare.vat_ok && !g_compare.ok);
}

static bool replace_till_mid_month(void) {
    fiscal_device_t retired = fifx_device("bar-1", "XB000101", SALES_REG_BAR, FISCAL_MIRROR_POS, fifx_month("2026-06"));
    fiscal_device_t added = fifx_device("bar-2", "XB000102", SALES_REG_BAR, FISCAL_MIRROR_POS, november() + 16);
    retired.device = TILL;
    retired.to_day = november() + 8;
    return fifx_add_device(&g_books, &retired) && fifx_add_device(&g_books, &added);
}

static void t_two_tills_of_one_register_in_a_month_are_summed(ctest_t *test) {
    fiscal_report_t first = fifx_payments(TILL, november(), FISCAL_SOURCE_PRINTED, CASH, 0);
    fiscal_report_t second = fifx_payments(4, november(), FISCAL_SOURCE_PRINTED, 0, CARD);
    fiscal_report_t first_vat = fifx_vat(TILL, november(), FISCAL_SOURCE_PRINTED, TIPS, CASH - TIPS);
    fiscal_report_t second_vat = fifx_vat(4, november(), FISCAL_SOURCE_PRINTED, 0, CARD);
    first.amounts[FISCAL_PAY_STORNO] = REFUNDS;
    CHECK(test, reset() && replace_till_mid_month() && put_journal_sums(JOURNAL, JOURNAL_CASH));
    CHECK(test, put_till(&first, &first_vat) && put_till(&second, &second_vat));
    CHECK(test, compare(SALES_REG_BAR));
    CHECK_EQ_U64(test, g_compare.pos_devices, 2);
    CHECK_EQ_I64(test, g_compare.payments[FISCAL_PAY_TOTAL], TOTAL);
    CHECK_EQ_I64(test, g_compare.vat[FISCAL_GROUP_B], GROUP_B);
    CHECK(test, g_compare.ok);
}

static void t_a_register_without_devices_compares_nothing(ctest_t *test) {
    CHECK(test, reset());
    CHECK(test, compare(SALES_REG_OTHER));
    CHECK(test, g_compare.ok);
    CHECK_EQ_U64(test, g_compare.pos_devices + g_compare.none_devices, 0);
    CHECK(test, !compare(4));
    CHECK(test, !fiscal_compare(&g_books.fiscal, &g_sales, SALES_REG_BAR, november() + 1, &g_compare));
    CHECK(test, !fiscal_compare(&g_books.fiscal, NULL, SALES_REG_BAR, november(), &g_compare));
}

static bool register_month(uint8_t register_kind) {
    return fiscal_register_month(&g_books.fiscal, &g_sales, register_kind, november(), &g_month);
}

static void t_the_register_month_takes_reports_sums_and_receipts(ctest_t *test) {
    fiscal_report_t payments = till_payments();
    CHECK(test, reset() && fifx_put_report(&g_books, &payments) && put_journal_sums(JOURNAL, JOURNAL_CASH));
    CHECK(test, register_month(SALES_REG_BAR));
    CHECK_EQ_I64(test, g_month.payments[FISCAL_PAY_CASH], CASH + JOURNAL_CASH);
    CHECK_EQ_I64(test, g_month.payments[FISCAL_PAY_STORNO], REFUNDS);
    CHECK_EQ_I64(test, g_month.vat[FISCAL_GROUP_A], TIPS);
    CHECK_EQ_I64(test, g_month.vat[FISCAL_GROUP_B], GROUP_B + JOURNAL_CASH);
    CHECK_EQ_I64(test, g_month.vat[FISCAL_VAT_TOTAL], VAT + (JOURNAL_CASH + 3) / 6);
    CHECK_EQ_U64(test, g_month.devices, 2);
    CHECK(test, g_month.from_receipts);
    CHECK_EQ_U64(test, g_month.register_kind, SALES_REG_BAR);
}

static void t_complete_printed_reports_leave_the_receipts_aside(ctest_t *test) {
    fiscal_report_t payments = till_payments();
    fiscal_report_t vat = till_vat();
    payments.amounts[FISCAL_PAY_CASH] += 5;
    CHECK(test, reset() && put_till(&payments, &vat));
    CHECK(test, register_month(SALES_REG_BAR));
    CHECK_EQ_I64(test, g_month.payments[FISCAL_PAY_CASH], CASH + 5);
    CHECK(test, !g_month.from_receipts);
}

static void t_a_journal_device_without_a_sum_gives_its_printed_figures(ctest_t *test) {
    fiscal_report_t printed = fifx_payments(DOOR_JOURNAL, november(), FISCAL_SOURCE_PRINTED, 0, DOOR_CARD);
    fifx_sale_t door_sale = fifx_sale(9, fifx_day("2026-11-14"), SALES_REG_DOOR, 333, 0);
    CHECK(test, reset() && fifx_put_report(&g_books, &printed) && fifx_put_sale(&g_sales, &door_sale));
    CHECK(test, register_month(SALES_REG_DOOR));
    CHECK_EQ_I64(test, g_month.payments[FISCAL_PAY_CARD], DOOR_CARD);
    CHECK_EQ_I64(test, g_month.vat[FISCAL_GROUP_B], 0);
    CHECK(test, !g_month.from_receipts);
    CHECK(test, put_journal_sums(DOOR_JOURNAL, JOURNAL_CASH));
    CHECK(test, register_month(SALES_REG_DOOR));
    CHECK_EQ_I64(test, g_month.payments[FISCAL_PAY_CARD], 0);
    CHECK_EQ_I64(test, g_month.payments[FISCAL_PAY_CASH], JOURNAL_CASH);
}

static void t_receipts_of_a_register_without_devices_are_kept(ctest_t *test) {
    fifx_sale_t door_sale = fifx_sale(9, fifx_day("2026-11-14"), SALES_REG_DOOR, DOOR_CARD, 0);
    fiscal_device_t door = fifx_device("door-1", "XD000201", SALES_REG_DOOR, FISCAL_MIRROR_NONE, fifx_month("2026-02"));
    door.device = DOOR_JOURNAL;
    door.to_day = november() - 1;
    CHECK(test, reset() && fifx_put_sale(&g_sales, &door_sale) && fifx_add_device(&g_books, &door));
    CHECK(test, register_month(SALES_REG_DOOR));
    CHECK_EQ_I64(test, g_month.payments[FISCAL_PAY_CARD], DOOR_CARD);
    CHECK_EQ_I64(test, g_month.vat[FISCAL_GROUP_B], DOOR_CARD);
    CHECK(test, g_month.from_receipts);
    CHECK(test, register_month(SALES_REG_OTHER));
    CHECK(test, !g_month.from_receipts && g_month.devices == 0);
    CHECK(test, !register_month(0));
}

CTEST_SUITE("fiscal_compare",
    {"printed_reports_equal_to_the_receipts_are_ok", t_printed_reports_equal_to_the_receipts_are_ok},
    {"a_journal_device_on_the_register_is_shown_not_compared",
     t_a_journal_device_on_the_register_is_shown_not_compared},
    {"a_journal_device_with_a_missing_sum_makes_the_register_open",
     t_a_journal_device_with_a_missing_sum_makes_the_register_open},
    {"differences_up_to_a_euro_are_within_tolerance", t_differences_up_to_a_euro_are_within_tolerance},
    {"a_difference_above_a_euro_is_not_ok", t_a_difference_above_a_euro_is_not_ok},
    {"a_missing_scan_or_report_is_not_ok", t_a_missing_scan_or_report_is_not_ok},
    {"a_month_printed_in_leva_is_shown_not_compared", t_a_month_printed_in_leva_is_shown_not_compared},
    {"group_b_must_be_printed_at_twenty_percent", t_group_b_must_be_printed_at_twenty_percent},
    {"vat_groups_that_do_not_add_up_are_not_ok", t_vat_groups_that_do_not_add_up_are_not_ok},
    {"two_tills_of_one_register_in_a_month_are_summed", t_two_tills_of_one_register_in_a_month_are_summed},
    {"a_register_without_devices_compares_nothing", t_a_register_without_devices_compares_nothing},
    {"the_register_month_takes_reports_sums_and_receipts", t_the_register_month_takes_reports_sums_and_receipts},
    {"complete_printed_reports_leave_the_receipts_aside", t_complete_printed_reports_leave_the_receipts_aside},
    {"a_journal_device_without_a_sum_gives_its_printed_figures",
     t_a_journal_device_without_a_sum_gives_its_printed_figures},
    {"receipts_of_a_register_without_devices_are_kept", t_receipts_of_a_register_without_devices_are_kept})
