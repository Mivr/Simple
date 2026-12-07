#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/fiscal/tests/fiscal_bench.h"

enum { DOOR = 1, BAR = 2, CASH = 152040, CARD = 131020, TURNOVER = 283060 };

static fiscal_device_check device_check;

static bool reset(void) {
    bench_spec door_spec = {"door-1", "XD000201", BOOKS_REGISTER_DOOR, BOOKS_MIRROR_NONE, bench_month("2026-02")};
    bench_spec bar_spec = {"bar-1", "XB000101", BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS, bench_month("2026-06")};
    books_fiscal_device_set door = bench_device(&door_spec);
    books_fiscal_device_set bar = bench_device(&bar_spec);
    memset(&device_check, 0, sizeof device_check);
    return fiscal_bench_open() && bench_add_device(&door) && bench_add_device(&bar);
}

static bench_where zsum_of(uint8_t device, const char *month) {
    return bench_at_month(device, bench_month(month), BOOKS_REPORT_ZSUM);
}

static bench_where printed_of(uint8_t device, const char *month) {
    return bench_at_month(device, bench_month(month), BOOKS_REPORT_PRINTED);
}

static bool put_sums(const char *month, uint32_t first_z, uint32_t last_z, uint8_t z_count) {
    books_fiscal_report_set payments = bench_payments(zsum_of(DOOR, month), CASH, CARD);
    books_fiscal_report_set vat = bench_vat(zsum_of(DOOR, month), 0, TURNOVER);
    bench_z(&payments, first_z, last_z, z_count);
    bench_z(&vat, first_z, last_z, z_count);
    return bench_put_report(&payments) && bench_put_report(&vat);
}

static bool check(uint8_t device, const char *month) {
    return fiscal_device_check_of(fiscal_bench_book(), device, bench_month(month), &device_check);
}

static void t_both_z_sums_held_make_a_journal_device_ok(ctest_t *test) {
    CHECK(test, reset());
    CHECK(test, put_sums("2026-11", 191, 220, 30));
    CHECK(test, check(DOOR, "2026-11"));
    CHECK_EQ_U64(test, device_check.device, DOOR);
    CHECK_EQ_U64(test, device_check.mirror, BOOKS_MIRROR_NONE);
    CHECK_EQ_U64(test, device_check.held, FISCAL_HELD_PAYMENTS_ZSUM | FISCAL_HELD_VAT_ZSUM);
    CHECK_EQ_U64(test, device_check.files, 0);
    CHECK_EQ_U64(test, device_check.vat_ok, 1);
    CHECK_EQ_U64(test, device_check.printed_agrees, 1);
    CHECK_EQ_U64(test, device_check.z_gap, 0);
    CHECK_EQ_U64(test, device_check.in_order, 1);
    CHECK_EQ_U64(test, device_check.first_z, 191);
    CHECK_EQ_U64(test, device_check.previous_last_z, 0);
}

static void t_one_missing_sum_leaves_the_device_open(ctest_t *test) {
    books_fiscal_report_set payments = bench_payments(zsum_of(DOOR, "2026-11"), CASH, CARD);
    CHECK(test, reset());
    bench_z(&payments, 191, 220, 30);
    CHECK(test, bench_put_report(&payments));
    CHECK(test, check(DOOR, "2026-11"));
    CHECK_EQ_U64(test, device_check.held, FISCAL_HELD_PAYMENTS_ZSUM);
    CHECK_EQ_U64(test, device_check.vat_ok, 0);
    CHECK_EQ_U64(test, device_check.in_order, 0);
}

static void t_a_month_without_z_reports_is_ok_and_has_no_gap(ctest_t *test) {
    CHECK(test, reset());
    CHECK(test, put_sums("2026-10", 160, 190, 31));
    CHECK(test, put_sums("2026-11", 0, 0, 0));
    CHECK(test, check(DOOR, "2026-11"));
    CHECK_EQ_U64(test, device_check.in_order, 1);
    CHECK_EQ_U64(test, device_check.z_gap, 0);
    CHECK_EQ_U64(test, device_check.first_z, 0);
    CHECK_EQ_U64(test, device_check.previous_last_z, 190);
}

static void t_z_numbers_that_skip_one_are_a_gap(ctest_t *test) {
    CHECK(test, reset());
    CHECK(test, put_sums("2026-10", 160, 190, 31));
    CHECK(test, put_sums("2026-11", 192, 221, 30));
    CHECK(test, check(DOOR, "2026-11"));
    CHECK_EQ_U64(test, device_check.z_gap, 1);
    CHECK_EQ_U64(test, device_check.in_order, 0);
    CHECK_EQ_U64(test, device_check.previous_last_z, 190);
    CHECK_EQ_U64(test, device_check.first_z, 192);
    CHECK(test, check(DOOR, "2026-10"));
    CHECK_EQ_U64(test, device_check.z_gap, 0);
    CHECK_EQ_U64(test, device_check.in_order, 1);
}

static void t_a_gap_is_judged_against_the_latest_month_with_z_reports(ctest_t *test) {
    CHECK(test, reset());
    CHECK(test, put_sums("2026-08", 100, 130, 31));
    CHECK(test, put_sums("2026-09", 131, 160, 30));
    CHECK(test, put_sums("2026-10", 0, 0, 0));
    CHECK(test, put_sums("2026-11", 161, 190, 30));
    CHECK(test, check(DOOR, "2026-11"));
    CHECK_EQ_U64(test, device_check.z_gap, 0);
    CHECK_EQ_U64(test, device_check.in_order, 1);
    CHECK_EQ_U64(test, device_check.previous_last_z, 160);
    CHECK(test, put_sums("2026-11", 165, 190, 26));
    CHECK(test, check(DOOR, "2026-11"));
    CHECK_EQ_U64(test, device_check.z_gap, 1);
    CHECK_EQ_U64(test, device_check.in_order, 0);
}

static void t_a_printed_report_within_a_euro_of_its_sum_agrees(ctest_t *test) {
    books_fiscal_report_set printed = bench_vat(printed_of(DOOR, "2026-11"), 0, TURNOVER + 100);
    CHECK(test, reset());
    CHECK(test, put_sums("2026-11", 191, 220, 30));
    bench_z(&printed, 191, 220, 30);
    printed.file = 0;
    CHECK(test, bench_put_report(&printed));
    CHECK(test, check(DOOR, "2026-11"));
    CHECK_EQ_U64(test, device_check.held, FISCAL_HELD_PAYMENTS_ZSUM | FISCAL_HELD_VAT_ZSUM | FISCAL_HELD_VAT_PRINTED);
    CHECK_EQ_I64(test, device_check.vat_difference[FISCAL_GROUP_B], 100);
    CHECK_EQ_I64(test, device_check.vat_difference[FISCAL_VAT_TOTAL], 16);
    CHECK_EQ_U64(test, device_check.printed_agrees, 1);
    CHECK_EQ_U64(test, device_check.in_order, 1);
}

static void t_a_printed_report_that_differs_leaves_the_device_open(ctest_t *test) {
    books_fiscal_report_set printed = bench_payments(printed_of(DOOR, "2026-11"), CASH, CARD - 101);
    CHECK(test, reset());
    CHECK(test, put_sums("2026-11", 191, 220, 30));
    CHECK(test, bench_put_report(&printed));
    CHECK(test, check(DOOR, "2026-11"));
    CHECK_EQ_I64(test, device_check.payments_difference[FISCAL_PAY_CARD], -101);
    CHECK_EQ_I64(test, device_check.payments_difference[FISCAL_PAY_TOTAL], -101);
    CHECK_EQ_U64(test, device_check.files, FISCAL_HELD_PAYMENTS_PRINTED);
    CHECK_EQ_U64(test, device_check.printed_agrees, 0);
    CHECK_EQ_U64(test, device_check.in_order, 0);
}

static void t_groups_that_do_not_add_up_leave_the_device_open(ctest_t *test) {
    books_fiscal_report_set vat = bench_vat(zsum_of(DOOR, "2026-11"), 0, TURNOVER);
    CHECK(test, reset());
    CHECK(test, put_sums("2026-11", 191, 220, 30));
    bench_z(&vat, 191, 220, 30);
    vat.amounts[FISCAL_VAT_TOTAL] += 500;
    CHECK(test, bench_put_report(&vat));
    CHECK(test, check(DOOR, "2026-11"));
    CHECK_EQ_U64(test, device_check.vat_ok, 0);
    CHECK_EQ_U64(test, device_check.in_order, 0);
}

static bool put_printed(uint8_t kind, uint32_t file) {
    books_fiscal_report_set report = kind == BOOKS_REPORT_PAYMENTS
                                         ? bench_payments(printed_of(BAR, "2026-11"), CASH, CARD)
                                         : bench_vat(printed_of(BAR, "2026-11"), 0, TURNOVER);
    report.file = file;
    return bench_put_report(&report);
}

static void t_a_mirrored_device_needs_both_printed_reports_with_files(ctest_t *test) {
    uint8_t both = FISCAL_HELD_PAYMENTS_PRINTED | FISCAL_HELD_VAT_PRINTED;
    CHECK(test, reset());
    CHECK(test, put_printed(BOOKS_REPORT_PAYMENTS, 1402));
    CHECK(test, check(BAR, "2026-11"));
    CHECK_EQ_U64(test, device_check.in_order, 0);
    CHECK_EQ_U64(test, device_check.vat_ok, 0);
    CHECK(test, put_printed(BOOKS_REPORT_VAT, 0));
    CHECK(test, check(BAR, "2026-11"));
    CHECK_EQ_U64(test, device_check.held, both);
    CHECK_EQ_U64(test, device_check.files, FISCAL_HELD_PAYMENTS_PRINTED);
    CHECK_EQ_U64(test, device_check.vat_ok, 1);
    CHECK_EQ_U64(test, device_check.in_order, 0);
    CHECK(test, put_printed(BOOKS_REPORT_VAT, 1403));
    CHECK(test, check(BAR, "2026-11"));
    CHECK_EQ_U64(test, device_check.files, both);
    CHECK_EQ_U64(test, device_check.in_order, 1);
    CHECK_EQ_U64(test, device_check.mirror, BOOKS_MIRROR_POS);
}

static void t_a_month_printed_in_leva_is_checked_on_its_own_figures(ctest_t *test) {
    books_fiscal_report_set payments = bench_payments(zsum_of(DOOR, "2025-11"), CASH, CARD);
    books_fiscal_report_set vat = bench_vat(zsum_of(DOOR, "2025-11"), 0, TURNOVER);
    bench_spec door_spec = {"door-1", "XD000201", BOOKS_REGISTER_DOOR, BOOKS_MIRROR_NONE, bench_month("2025-02")};
    books_fiscal_device_set door = bench_device(&door_spec);
    CHECK(test, fiscal_bench_open() && bench_add_device(&door));
    payments.currency = BENCH_LEVA;
    vat.currency = BENCH_LEVA;
    CHECK(test, bench_put_report(&payments) && bench_put_report(&vat));
    CHECK(test, check(DOOR, "2025-11"));
    CHECK_EQ_U64(test, device_check.in_order, 1);
}

static void t_bad_input_gives_false_and_a_zero_answer(ctest_t *test) {
    CHECK(test, reset());
    CHECK(test, !check(3, "2026-11"));
    CHECK(test, !check(0, "2026-11"));
    CHECK(test, !fiscal_device_check_of(fiscal_bench_book(), DOOR, bench_month("2026-11") + 3, &device_check));
    CHECK_EQ_U64(test, device_check.device, 0);
    CHECK(test, !fiscal_device_check_of(fiscal_bench_book(), DOOR, bench_month("2026-11"), NULL));
    CHECK(test, !fiscal_device_check_of(NULL, DOOR, bench_month("2026-11"), &device_check));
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
