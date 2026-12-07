#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/fiscal/tests/fiscal_bench.h"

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

static fiscal_compare compared;
static fiscal_register_month month_figures;

static int32_t november(void) {
    return bench_month("2026-11");
}

static bench_where printed_of(uint8_t device) {
    return bench_at_month(device, november(), BOOKS_REPORT_PRINTED);
}

static bool put_bar_receipts(void) {
    money_sales_receipt cash = fiscal_bench_sale(1, fiscal_bench_day("2026-11-06"), MONEY_REG_BAR, 0);
    money_sales_receipt card = fiscal_bench_sale(2, fiscal_bench_day("2026-11-07"), MONEY_REG_BAR, CARD);
    money_sales_receipt refund = fiscal_bench_sale(3, fiscal_bench_day("2026-11-07"), MONEY_REG_BAR, 0);
    cash.tip_cents = TIPS;
    cash.cash_cents = CASH + REFUNDS;
    refund.kind = MONEY_RECEIPT_REFUND;
    refund.cash_cents = REFUNDS;
    return bench_put_sale(&cash) && bench_put_sale(&card) && bench_put_sale(&refund);
}

static books_fiscal_device_set spec_device(const char *label, const char *serial, uint8_t register_kind,
                                           uint8_t mirror) {
    bench_spec spec = {label, serial, register_kind, mirror, 0};
    return bench_device(&spec);
}

static bool add_devices(void) {
    books_fiscal_device_set till = spec_device("bar-1", "XB000101", BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS);
    books_fiscal_device_set sums = spec_device("bar-j", "XJ000301", BOOKS_REGISTER_BAR, BOOKS_MIRROR_NONE);
    books_fiscal_device_set door = spec_device("door-1", "XD000201", BOOKS_REGISTER_DOOR, BOOKS_MIRROR_NONE);
    till.from_day = bench_month("2026-06");
    sums.from_day = bench_month("2026-03");
    door.from_day = bench_month("2026-02");
    return bench_add_device(&till) && bench_add_device(&sums) && bench_add_device(&door);
}

static bool reset(void) {
    return fiscal_bench_open() && add_devices() && put_bar_receipts();
}

static books_fiscal_report_set till_payments(void) {
    books_fiscal_report_set report = bench_payments(printed_of(TILL), CASH, CARD);
    report.amounts[FISCAL_PAY_STORNO] = REFUNDS;
    return report;
}

static books_fiscal_report_set till_vat(void) {
    return bench_vat(printed_of(TILL), TIPS, GROUP_B);
}

static bool put_journal_sums(uint8_t device, int64_t cash) {
    bench_where where = bench_at_month(device, november(), BOOKS_REPORT_ZSUM);
    books_fiscal_report_set payments = bench_payments(where, cash, 0);
    books_fiscal_report_set vat = bench_vat(where, 0, cash);
    bench_z(&payments, 1, 30, 30);
    bench_z(&vat, 1, 30, 30);
    return bench_put_report(&payments) && bench_put_report(&vat);
}

static bool put_till(const books_fiscal_report_set *payments, const books_fiscal_report_set *vat) {
    return bench_put_report(payments) && bench_put_report(vat);
}

static bool compare_at(uint8_t register_kind, int32_t month_day, const money_sales_shared_sales *sales) {
    fiscal_month month = {.month_day = month_day, .register_kind = register_kind};
    return fiscal_compare_of(fiscal_bench_book(), sales, &month, &compared);
}

static bool compare(uint8_t register_kind) {
    return compare_at(register_kind, november(), fiscal_bench_sales());
}

static void t_printed_reports_equal_to_the_receipts_are_ok(ctest_t *test) {
    books_fiscal_report_set payments = till_payments();
    books_fiscal_report_set vat = till_vat();
    CHECK(test, reset() && put_till(&payments, &vat) && put_journal_sums(JOURNAL, JOURNAL_CASH));
    CHECK(test, compare(BOOKS_REGISTER_BAR));
    CHECK_EQ_I64(test, compared.expected.total_cents, TOTAL);
    CHECK_EQ_I64(test, compared.payments[FISCAL_PAY_TOTAL], TOTAL);
    CHECK_EQ_I64(test, compared.vat[FISCAL_VAT_TOTAL], VAT);
    CHECK_EQ_I64(test, compared.payments_difference[FISCAL_PAY_STORNO], 0);
    CHECK_EQ_I64(test, compared.vat_difference[FISCAL_GROUP_B], 0);
    CHECK_EQ_U64(test, compared.pos_devices, 1);
    CHECK_EQ_U64(test, compared.none_devices, 1);
    CHECK_EQ_U64(test, compared.has_payments, 1);
    CHECK_EQ_U64(test, compared.has_vat, 1);
    CHECK_EQ_U64(test, compared.files_ok, 1);
    CHECK_EQ_U64(test, compared.vat_ok, 1);
    CHECK_EQ_U64(test, compared.in_order, 1);
    CHECK_EQ_U64(test, compared.other_groups, 0);
    CHECK_EQ_U64(test, compared.register_kind, BOOKS_REGISTER_BAR);
}

static void t_a_journal_device_on_the_register_is_shown_not_compared(ctest_t *test) {
    books_fiscal_report_set payments = till_payments();
    books_fiscal_report_set vat = till_vat();
    CHECK(test, reset() && put_till(&payments, &vat) && put_journal_sums(JOURNAL, JOURNAL_CASH));
    CHECK(test, compare(BOOKS_REGISTER_BAR));
    CHECK_EQ_I64(test, compared.zsum_payments[FISCAL_PAY_CASH], JOURNAL_CASH);
    CHECK_EQ_I64(test, compared.zsum_vat[FISCAL_GROUP_B], JOURNAL_CASH);
    CHECK_EQ_I64(test, compared.payments[FISCAL_PAY_CASH], CASH);
    CHECK_EQ_I64(test, compared.payments_difference[FISCAL_PAY_CASH], 0);
    CHECK_EQ_U64(test, compared.in_order, 1);
}

static void t_a_journal_device_with_a_missing_sum_makes_the_register_open(ctest_t *test) {
    books_fiscal_report_set payments = till_payments();
    books_fiscal_report_set vat = till_vat();
    CHECK(test, reset() && put_till(&payments, &vat));
    CHECK(test, compare(BOOKS_REGISTER_BAR));
    CHECK_EQ_U64(test, compared.in_order, 0);
    CHECK_EQ_U64(test, compared.none_devices, 1);
}

static void t_differences_up_to_a_euro_are_within_tolerance(ctest_t *test) {
    books_fiscal_report_set payments = till_payments();
    books_fiscal_report_set vat = till_vat();
    payments.amounts[FISCAL_PAY_CARD] += FISCAL_TOLERANCE_CENTS;
    payments.amounts[FISCAL_PAY_TOTAL] += FISCAL_TOLERANCE_CENTS;
    vat.amounts[FISCAL_GROUP_A] -= FISCAL_TOLERANCE_CENTS;
    CHECK(test, reset() && put_till(&payments, &vat) && put_journal_sums(JOURNAL, JOURNAL_CASH));
    CHECK(test, compare(BOOKS_REGISTER_BAR));
    CHECK_EQ_I64(test, compared.payments_difference[FISCAL_PAY_CARD], FISCAL_TOLERANCE_CENTS);
    CHECK_EQ_I64(test, compared.vat_difference[FISCAL_GROUP_A], -FISCAL_TOLERANCE_CENTS);
    CHECK_EQ_U64(test, compared.in_order, 1);
}

static void t_a_difference_above_a_euro_is_not_ok(ctest_t *test) {
    books_fiscal_report_set payments = till_payments();
    books_fiscal_report_set vat = till_vat();
    payments.amounts[FISCAL_PAY_STORNO] += FISCAL_TOLERANCE_CENTS + 1;
    CHECK(test, reset() && put_till(&payments, &vat) && put_journal_sums(JOURNAL, JOURNAL_CASH));
    CHECK(test, compare(BOOKS_REGISTER_BAR));
    CHECK_EQ_I64(test, compared.payments_difference[FISCAL_PAY_STORNO], FISCAL_TOLERANCE_CENTS + 1);
    CHECK_EQ_U64(test, compared.in_order, 0);
}

static void t_a_missing_scan_or_report_is_not_ok(ctest_t *test) {
    books_fiscal_report_set payments = till_payments();
    books_fiscal_report_set vat = till_vat();
    payments.file = 0;
    CHECK(test, reset() && put_till(&payments, &vat) && put_journal_sums(JOURNAL, JOURNAL_CASH));
    CHECK(test, compare(BOOKS_REGISTER_BAR));
    CHECK_EQ_U64(test, compared.files_ok, 0);
    CHECK_EQ_U64(test, compared.in_order, 0);
    CHECK(test, reset() && bench_put_report(&vat) && put_journal_sums(JOURNAL, JOURNAL_CASH));
    CHECK(test, compare(BOOKS_REGISTER_BAR));
    CHECK_EQ_U64(test, compared.has_payments, 0);
    CHECK_EQ_U64(test, compared.has_vat, 1);
    CHECK_EQ_U64(test, compared.files_ok, 1);
    CHECK_EQ_U64(test, compared.in_order, 0);
}

static void t_a_month_printed_in_leva_is_shown_not_compared(ctest_t *test) {
    books_fiscal_report_set payments = till_payments();
    books_fiscal_report_set vat = till_vat();
    payments.currency = BENCH_LEVA;
    vat.currency = BENCH_LEVA;
    CHECK(test, reset() && put_till(&payments, &vat) && put_journal_sums(JOURNAL, JOURNAL_CASH));
    CHECK(test, compare(BOOKS_REGISTER_BAR));
    CHECK_EQ_U64(test, compared.has_payments, 0);
    CHECK_EQ_U64(test, compared.has_vat, 0);
    CHECK_EQ_U64(test, compared.in_order, 0);
    CHECK_EQ_I64(test, compared.payments[FISCAL_PAY_TOTAL], 0);
}

static void t_group_b_must_be_printed_at_twenty_percent(ctest_t *test) {
    books_fiscal_report_set payments = till_payments();
    books_fiscal_report_set vat = till_vat();
    vat.rates[FISCAL_GROUP_B] = RATE_NINE;
    vat.amounts[FISCAL_VAT_TOTAL] = 42749;
    vat.flags = BOOKS_REPORT_OTHER_GROUPS;
    CHECK(test, reset() && put_till(&payments, &vat) && put_journal_sums(JOURNAL, JOURNAL_CASH));
    CHECK(test, compare(BOOKS_REGISTER_BAR));
    CHECK_EQ_U64(test, compared.vat_ok, 1);
    CHECK_EQ_U64(test, compared.other_groups, 1);
    CHECK_EQ_U64(test, compared.in_order, 0);
}

static void t_vat_groups_that_do_not_add_up_are_not_ok(ctest_t *test) {
    books_fiscal_report_set payments = till_payments();
    books_fiscal_report_set vat = till_vat();
    vat.amounts[FISCAL_VAT_TOTAL] += 2000;
    CHECK(test, reset() && put_till(&payments, &vat) && put_journal_sums(JOURNAL, JOURNAL_CASH));
    CHECK(test, compare(BOOKS_REGISTER_BAR));
    CHECK_EQ_U64(test, compared.vat_ok, 0);
    CHECK_EQ_U64(test, compared.in_order, 0);
}

static bool replace_till_mid_month(void) {
    books_fiscal_device_set retired = spec_device("bar-1", "XB000101", BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS);
    books_fiscal_device_set added = spec_device("bar-2", "XB000102", BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS);
    retired.from_day = bench_month("2026-06");
    added.from_day = november() + 16;
    retired.device = TILL;
    retired.to_day = november() + 8;
    return bench_add_device(&retired) && bench_add_device(&added);
}

static bool put_first_till(void) {
    books_fiscal_report_set first = bench_payments(printed_of(TILL), CASH, 0);
    books_fiscal_report_set first_vat = bench_vat(printed_of(TILL), TIPS, CASH - TIPS);
    first.amounts[FISCAL_PAY_STORNO] = REFUNDS;
    return put_till(&first, &first_vat);
}

static bool put_second_till(void) {
    books_fiscal_report_set second = bench_payments(printed_of(4), 0, CARD);
    books_fiscal_report_set second_vat = bench_vat(printed_of(4), 0, CARD);
    return put_till(&second, &second_vat);
}

static void t_two_tills_of_one_register_in_a_month_are_summed(ctest_t *test) {
    CHECK(test, reset() && replace_till_mid_month() && put_journal_sums(JOURNAL, JOURNAL_CASH));
    CHECK(test, put_first_till() && put_second_till());
    CHECK(test, compare(BOOKS_REGISTER_BAR));
    CHECK_EQ_U64(test, compared.pos_devices, 2);
    CHECK_EQ_I64(test, compared.payments[FISCAL_PAY_TOTAL], TOTAL);
    CHECK_EQ_I64(test, compared.vat[FISCAL_GROUP_B], GROUP_B);
    CHECK_EQ_U64(test, compared.in_order, 1);
}

static void t_a_register_without_devices_compares_nothing(ctest_t *test) {
    CHECK(test, reset());
    CHECK(test, compare(BOOKS_REGISTER_OTHER));
    CHECK_EQ_U64(test, compared.in_order, 1);
    CHECK_EQ_U64(test, compared.pos_devices + compared.none_devices, 0);
    CHECK(test, !compare(4));
    CHECK(test, !compare_at(BOOKS_REGISTER_BAR, november() + 1, fiscal_bench_sales()));
    CHECK(test, !compare_at(BOOKS_REGISTER_BAR, november(), NULL));
}

static bool register_month(uint8_t register_kind) {
    fiscal_month month = {.month_day = november(), .register_kind = register_kind};
    return fiscal_register_month_of(fiscal_bench_book(), fiscal_bench_sales(), &month, &month_figures);
}

static void t_the_register_month_takes_reports_sums_and_receipts(ctest_t *test) {
    books_fiscal_report_set payments = till_payments();
    CHECK(test, reset() && bench_put_report(&payments) && put_journal_sums(JOURNAL, JOURNAL_CASH));
    CHECK(test, register_month(BOOKS_REGISTER_BAR));
    CHECK_EQ_I64(test, month_figures.payments[FISCAL_PAY_CASH], CASH + JOURNAL_CASH);
    CHECK_EQ_I64(test, month_figures.payments[FISCAL_PAY_STORNO], REFUNDS);
    CHECK_EQ_I64(test, month_figures.vat[FISCAL_GROUP_A], TIPS);
    CHECK_EQ_I64(test, month_figures.vat[FISCAL_GROUP_B], GROUP_B + JOURNAL_CASH);
    CHECK_EQ_I64(test, month_figures.vat[FISCAL_VAT_TOTAL], VAT + (JOURNAL_CASH + 3) / 6);
    CHECK_EQ_U64(test, month_figures.devices, 2);
    CHECK_EQ_U64(test, month_figures.from_receipts, 1);
    CHECK_EQ_U64(test, month_figures.register_kind, BOOKS_REGISTER_BAR);
}

static void t_complete_printed_reports_leave_the_receipts_aside(ctest_t *test) {
    books_fiscal_report_set payments = till_payments();
    books_fiscal_report_set vat = till_vat();
    payments.amounts[FISCAL_PAY_CASH] += 5;
    CHECK(test, reset() && put_till(&payments, &vat));
    CHECK(test, register_month(BOOKS_REGISTER_BAR));
    CHECK_EQ_I64(test, month_figures.payments[FISCAL_PAY_CASH], CASH + 5);
    CHECK_EQ_U64(test, month_figures.from_receipts, 0);
}

static void t_a_journal_device_without_a_sum_gives_its_printed_figures(ctest_t *test) {
    books_fiscal_report_set printed = bench_payments(printed_of(DOOR_JOURNAL), 0, DOOR_CARD);
    money_sales_receipt door_sale = fiscal_bench_sale(9, fiscal_bench_day("2026-11-14"), MONEY_REG_DOOR, 333);
    CHECK(test, reset() && bench_put_report(&printed) && bench_put_sale(&door_sale));
    CHECK(test, register_month(BOOKS_REGISTER_DOOR));
    CHECK_EQ_I64(test, month_figures.payments[FISCAL_PAY_CARD], DOOR_CARD);
    CHECK_EQ_I64(test, month_figures.vat[FISCAL_GROUP_B], 0);
    CHECK_EQ_U64(test, month_figures.from_receipts, 0);
    CHECK(test, put_journal_sums(DOOR_JOURNAL, JOURNAL_CASH));
    CHECK(test, register_month(BOOKS_REGISTER_DOOR));
    CHECK_EQ_I64(test, month_figures.payments[FISCAL_PAY_CARD], 0);
    CHECK_EQ_I64(test, month_figures.payments[FISCAL_PAY_CASH], JOURNAL_CASH);
}

static void t_receipts_of_a_register_without_devices_are_kept(ctest_t *test) {
    money_sales_receipt door_sale = fiscal_bench_sale(9, fiscal_bench_day("2026-11-14"), MONEY_REG_DOOR, DOOR_CARD);
    books_fiscal_device_set door = spec_device("door-1", "XD000201", BOOKS_REGISTER_DOOR, BOOKS_MIRROR_NONE);
    door.from_day = bench_month("2026-02");
    door.device = DOOR_JOURNAL;
    door.to_day = november() - 1;
    CHECK(test, reset() && bench_put_sale(&door_sale) && bench_add_device(&door));
    CHECK(test, register_month(BOOKS_REGISTER_DOOR));
    CHECK_EQ_I64(test, month_figures.payments[FISCAL_PAY_CARD], DOOR_CARD);
    CHECK_EQ_I64(test, month_figures.vat[FISCAL_GROUP_B], DOOR_CARD);
    CHECK_EQ_U64(test, month_figures.from_receipts, 1);
    CHECK(test, register_month(BOOKS_REGISTER_OTHER));
    CHECK(test, !month_figures.from_receipts && month_figures.devices == 0);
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
