#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/fiscal/tests/fifx.h"

enum { DOOR = 1, BAR = 2, CASH = 152040, CARD = 131020, TURNOVER = 283060 };

static fifx_books_t g_books;
static fiscal_device_check_t g_check;

static void reset(void) {
    fiscal_device_t door = fifx_device("door-1", "XD000201", SALES_REG_DOOR, FISCAL_MIRROR_NONE, fifx_month("2026-02"));
    fiscal_device_t bar = fifx_device("bar-1", "XB000101", SALES_REG_BAR, FISCAL_MIRROR_POS, fifx_month("2026-06"));
    memset(&g_books, 0, sizeof g_books);
    (void)fifx_add_device(&g_books, &door);
    (void)fifx_add_device(&g_books, &bar);
}

static bool put_sums(const char *month, uint32_t first_z, uint32_t last_z, uint8_t z_count) {
    fiscal_report_t payments = fifx_payments(DOOR, fifx_month(month), FISCAL_SOURCE_ZSUM, CASH, CARD);
    fiscal_report_t vat = fifx_vat(DOOR, fifx_month(month), FISCAL_SOURCE_ZSUM, 0, TURNOVER);
    fifx_z(&payments, first_z, last_z, z_count);
    fifx_z(&vat, first_z, last_z, z_count);
    return fifx_put_report(&g_books, &payments) && fifx_put_report(&g_books, &vat);
}

static bool check(uint8_t device, const char *month) {
    return fiscal_device_check(&g_books.fiscal, device, fifx_month(month), &g_check);
}

static void t_both_z_sums_held_make_a_journal_device_ok(ctest_t *test) {
    reset();
    CHECK(test, put_sums("2026-11", 191, 220, 30));
    CHECK(test, check(DOOR, "2026-11"));
    CHECK_EQ_U64(test, g_check.device, DOOR);
    CHECK_EQ_U64(test, g_check.mirror, FISCAL_MIRROR_NONE);
    CHECK_EQ_U64(test, g_check.held, FISCAL_HELD_PAYMENTS_ZSUM | FISCAL_HELD_VAT_ZSUM);
    CHECK_EQ_U64(test, g_check.files, 0);
    CHECK(test, g_check.vat_ok && g_check.printed_agrees && !g_check.z_gap && g_check.ok);
    CHECK_EQ_U64(test, g_check.first_z, 191);
    CHECK_EQ_U64(test, g_check.previous_last_z, 0);
}

static void t_one_missing_sum_leaves_the_device_open(ctest_t *test) {
    fiscal_report_t payments = fifx_payments(DOOR, fifx_month("2026-11"), FISCAL_SOURCE_ZSUM, CASH, CARD);
    reset();
    fifx_z(&payments, 191, 220, 30);
    CHECK(test, fifx_put_report(&g_books, &payments));
    CHECK(test, check(DOOR, "2026-11"));
    CHECK_EQ_U64(test, g_check.held, FISCAL_HELD_PAYMENTS_ZSUM);
    CHECK(test, !g_check.vat_ok && !g_check.ok);
}

static void t_a_month_without_z_reports_is_ok_and_has_no_gap(ctest_t *test) {
    reset();
    CHECK(test, put_sums("2026-10", 160, 190, 31));
    CHECK(test, put_sums("2026-11", 0, 0, 0));
    CHECK(test, check(DOOR, "2026-11"));
    CHECK(test, g_check.ok && !g_check.z_gap);
    CHECK_EQ_U64(test, g_check.first_z, 0);
    CHECK_EQ_U64(test, g_check.previous_last_z, 190);
}

static void t_z_numbers_that_skip_one_are_a_gap(ctest_t *test) {
    reset();
    CHECK(test, put_sums("2026-10", 160, 190, 31));
    CHECK(test, put_sums("2026-11", 192, 221, 30));
    CHECK(test, check(DOOR, "2026-11"));
    CHECK(test, g_check.z_gap && !g_check.ok);
    CHECK_EQ_U64(test, g_check.previous_last_z, 190);
    CHECK_EQ_U64(test, g_check.first_z, 192);
    CHECK(test, check(DOOR, "2026-10"));
    CHECK(test, !g_check.z_gap && g_check.ok);
}

static void t_a_gap_is_judged_against_the_latest_month_with_z_reports(ctest_t *test) {
    reset();
    CHECK(test, put_sums("2026-08", 100, 130, 31));
    CHECK(test, put_sums("2026-09", 131, 160, 30));
    CHECK(test, put_sums("2026-10", 0, 0, 0));
    CHECK(test, put_sums("2026-11", 161, 190, 30));
    CHECK(test, check(DOOR, "2026-11"));
    CHECK(test, !g_check.z_gap && g_check.ok);
    CHECK_EQ_U64(test, g_check.previous_last_z, 160);
    CHECK(test, put_sums("2026-11", 165, 190, 26));
    CHECK(test, check(DOOR, "2026-11"));
    CHECK(test, g_check.z_gap && !g_check.ok);
}

static void t_a_printed_report_within_a_euro_of_its_sum_agrees(ctest_t *test) {
    fiscal_report_t printed = fifx_vat(DOOR, fifx_month("2026-11"), FISCAL_SOURCE_PRINTED, 0, TURNOVER + 100);
    reset();
    CHECK(test, put_sums("2026-11", 191, 220, 30));
    fifx_z(&printed, 191, 220, 30);
    printed.file = 0;
    CHECK(test, fifx_put_report(&g_books, &printed));
    CHECK(test, check(DOOR, "2026-11"));
    CHECK_EQ_U64(test, g_check.held, FISCAL_HELD_PAYMENTS_ZSUM | FISCAL_HELD_VAT_ZSUM | FISCAL_HELD_VAT_PRINTED);
    CHECK_EQ_I64(test, g_check.vat_difference[FISCAL_GROUP_B], 100);
    CHECK_EQ_I64(test, g_check.vat_difference[FISCAL_VAT_TOTAL], 16);
    CHECK(test, g_check.printed_agrees && g_check.ok);
}

static void t_a_printed_report_that_differs_leaves_the_device_open(ctest_t *test) {
    fiscal_report_t printed = fifx_payments(DOOR, fifx_month("2026-11"), FISCAL_SOURCE_PRINTED, CASH, CARD - 101);
    reset();
    CHECK(test, put_sums("2026-11", 191, 220, 30));
    CHECK(test, fifx_put_report(&g_books, &printed));
    CHECK(test, check(DOOR, "2026-11"));
    CHECK_EQ_I64(test, g_check.payments_difference[FISCAL_PAY_CARD], -101);
    CHECK_EQ_I64(test, g_check.payments_difference[FISCAL_PAY_TOTAL], -101);
    CHECK_EQ_U64(test, g_check.files, FISCAL_HELD_PAYMENTS_PRINTED);
    CHECK(test, !g_check.printed_agrees && !g_check.ok);
}

static void t_groups_that_do_not_add_up_leave_the_device_open(ctest_t *test) {
    fiscal_report_t vat = fifx_vat(DOOR, fifx_month("2026-11"), FISCAL_SOURCE_ZSUM, 0, TURNOVER);
    reset();
    CHECK(test, put_sums("2026-11", 191, 220, 30));
    fifx_z(&vat, 191, 220, 30);
    vat.amounts[FISCAL_VAT_TOTAL] += 500;
    CHECK(test, fifx_put_report(&g_books, &vat));
    CHECK(test, check(DOOR, "2026-11"));
    CHECK(test, !g_check.vat_ok && !g_check.ok);
}

static bool put_printed(uint8_t kind, uint32_t file) {
    fiscal_report_t report = kind == FISCAL_REPORT_PAYMENTS
                                 ? fifx_payments(BAR, fifx_month("2026-11"), FISCAL_SOURCE_PRINTED, CASH, CARD)
                                 : fifx_vat(BAR, fifx_month("2026-11"), FISCAL_SOURCE_PRINTED, 0, TURNOVER);
    report.file = file;
    return fifx_put_report(&g_books, &report);
}

static void t_a_mirrored_device_needs_both_printed_reports_with_files(ctest_t *test) {
    uint8_t both = FISCAL_HELD_PAYMENTS_PRINTED | FISCAL_HELD_VAT_PRINTED;
    reset();
    CHECK(test, put_printed(FISCAL_REPORT_PAYMENTS, 1402));
    CHECK(test, check(BAR, "2026-11"));
    CHECK(test, !g_check.ok && !g_check.vat_ok);
    CHECK(test, put_printed(FISCAL_REPORT_VAT, 0));
    CHECK(test, check(BAR, "2026-11"));
    CHECK_EQ_U64(test, g_check.held, both);
    CHECK_EQ_U64(test, g_check.files, FISCAL_HELD_PAYMENTS_PRINTED);
    CHECK(test, g_check.vat_ok && !g_check.ok);
    CHECK(test, put_printed(FISCAL_REPORT_VAT, 1403));
    CHECK(test, check(BAR, "2026-11"));
    CHECK_EQ_U64(test, g_check.files, both);
    CHECK(test, g_check.ok);
    CHECK_EQ_U64(test, g_check.mirror, FISCAL_MIRROR_POS);
}

static void t_a_month_printed_in_leva_is_checked_on_its_own_figures(ctest_t *test) {
    fiscal_report_t payments = fifx_payments(DOOR, fifx_month("2025-11"), FISCAL_SOURCE_ZSUM, CASH, CARD);
    fiscal_report_t vat = fifx_vat(DOOR, fifx_month("2025-11"), FISCAL_SOURCE_ZSUM, 0, TURNOVER);
    fiscal_device_t door = fifx_device("door-1", "XD000201", SALES_REG_DOOR, FISCAL_MIRROR_NONE, fifx_month("2025-02"));
    memset(&g_books, 0, sizeof g_books);
    CHECK(test, fifx_add_device(&g_books, &door));
    payments.currency = FIFX_LEVA;
    vat.currency = FIFX_LEVA;
    CHECK(test, fifx_put_report(&g_books, &payments) && fifx_put_report(&g_books, &vat));
    CHECK(test, check(DOOR, "2025-11"));
    CHECK(test, g_check.ok);
}

static void t_bad_input_gives_false_and_a_zero_answer(ctest_t *test) {
    reset();
    CHECK(test, !check(3, "2026-11"));
    CHECK(test, !check(0, "2026-11"));
    CHECK(test, !fiscal_device_check(&g_books.fiscal, DOOR, fifx_month("2026-11") + 3, &g_check));
    CHECK_EQ_U64(test, g_check.device, 0);
    CHECK(test, !fiscal_device_check(&g_books.fiscal, DOOR, fifx_month("2026-11"), NULL));
}

CTEST_SUITE("fiscal_check",
    {"both_z_sums_held_make_a_journal_device_ok", t_both_z_sums_held_make_a_journal_device_ok},
    {"one_missing_sum_leaves_the_device_open", t_one_missing_sum_leaves_the_device_open},
    {"a_month_without_z_reports_is_ok_and_has_no_gap", t_a_month_without_z_reports_is_ok_and_has_no_gap},
    {"z_numbers_that_skip_one_are_a_gap", t_z_numbers_that_skip_one_are_a_gap},
    {"a_gap_is_judged_against_the_latest_month_with_z_reports",
     t_a_gap_is_judged_against_the_latest_month_with_z_reports},
    {"a_printed_report_within_a_euro_of_its_sum_agrees", t_a_printed_report_within_a_euro_of_its_sum_agrees},
    {"a_printed_report_that_differs_leaves_the_device_open", t_a_printed_report_that_differs_leaves_the_device_open},
    {"groups_that_do_not_add_up_leave_the_device_open", t_groups_that_do_not_add_up_leave_the_device_open},
    {"a_mirrored_device_needs_both_printed_reports_with_files",
     t_a_mirrored_device_needs_both_printed_reports_with_files},
    {"a_month_printed_in_leva_is_checked_on_its_own_figures",
     t_a_month_printed_in_leva_is_checked_on_its_own_figures},
    {"bad_input_gives_false_and_a_zero_answer", t_bad_input_gives_false_and_a_zero_answer})
