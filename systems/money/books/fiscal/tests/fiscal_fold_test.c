#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/fiscal/tests/fiscal_bench.h"

enum { REPORTS = 6, CASH = 98000 };

static fiscal_book other;
static fiscal_book once;

static int32_t november(void) {
    return bench_month("2026-11");
}

static bool fold_device(uint8_t number, const char *label, const char *serial, uint8_t mirror) {
    bench_spec spec = {label, serial, BOOKS_REGISTER_BAR, mirror, bench_month("2026-01")};
    books_fiscal_device_set device = bench_device(&spec);
    device.device = number;
    return fiscal_bench_fold(BOOKS_FISCAL_DEVICE_SET, &device, sizeof device);
}

static bool fold_devices(void) {
    return fiscal_bench_open_direct() && fold_device(1, "bar-1", "XB000101", BOOKS_MIRROR_POS) &&
           fold_device(2, "bar-j", "XJ000301", BOOKS_MIRROR_NONE);
}

static bool fold_report(unsigned number) {
    int32_t month = number % 2u == 0 ? november() : bench_month("2026-10");
    bench_where printed = bench_at_month((uint8_t)(1u + number / 2u), month, BOOKS_REPORT_PRINTED);
    books_fiscal_report_set report = number < 4u ? bench_payments(printed, CASH, 0)
                                                 : bench_vat(bench_at_month(2, month, BOOKS_REPORT_ZSUM), 0, CASH);
    return fiscal_bench_fold(BOOKS_FISCAL_REPORT_SET, &report, sizeof report);
}

static bool fold_reports(bool backward) {
    for (unsigned number = 0; number < REPORTS; number++) {
        if (!fold_report(backward ? REPORTS - 1u - number : number)) return false;
    }
    return true;
}

static void t_the_same_facts_folded_twice_give_the_same_bytes(ctest_t *test) {
    CHECK(test, fold_devices() && fold_reports(false));
    memcpy(&once, fiscal_bench_book(), sizeof once);
    CHECK(test, fold_reports(false));
    CHECK(test, fold_device(1, "bar-1", "XB000101", BOOKS_MIRROR_POS));
    CHECK_EQ_MEM(test, fiscal_bench_book(), sizeof once, &once, sizeof once);
    CHECK_EQ_U64(test, once.n_reports, REPORTS);
    CHECK_EQ_U64(test, once.n_rejected, 0);
}

static void t_reports_folded_in_any_order_are_kept_in_key_order(ctest_t *test) {
    CHECK(test, fold_devices() && fold_reports(false));
    memcpy(&once, fiscal_bench_book(), sizeof once);
    CHECK(test, fold_devices() && fold_reports(true));
    CHECK_EQ_MEM(test, fiscal_bench_book(), sizeof once, &once, sizeof once);
    CHECK_EQ_I64(test, once.reports[0].month_day, bench_month("2026-10"));
    CHECK_EQ_I64(test, once.reports[REPORTS - 1].month_day, november());
}

static void t_a_device_fact_replaces_its_record(ctest_t *test) {
    CHECK(test, fold_devices());
    CHECK(test, fold_device(1, "bar-main", "XB000101", BOOKS_MIRROR_POS));
    CHECK_EQ_U64(test, fiscal_bench_book()->n_devices, 2);
    CHECK_EQ_U64(test, fiscal_device(fiscal_bench_book(), 1)->label_len, 8);
}

static bool fold_payments(uint8_t device, int32_t month_day) {
    books_fiscal_report_set report = bench_payments(bench_at_month(device, month_day, BOOKS_REPORT_PRINTED), CASH, 0);
    return fiscal_bench_fold(BOOKS_FISCAL_REPORT_SET, &report, sizeof report);
}

static void t_unsound_facts_are_counted_and_change_nothing_else(ctest_t *test) {
    CHECK(test, fold_devices());
    memcpy(&other, fiscal_bench_book(), sizeof other);
    CHECK(test, fold_device(4, "bar-4", "XB000104", BOOKS_MIRROR_POS));
    CHECK(test, fold_device(3, "Bar", "XB000103", BOOKS_MIRROR_POS));
    CHECK(test, fold_payments(3, november()) && fold_payments(1, november() + 2));
    CHECK_EQ_U64(test, fiscal_bench_book()->n_rejected, 4);
    other.n_rejected = 4;
    CHECK_EQ_MEM(test, fiscal_bench_book(), sizeof other, &other, sizeof other);
}

static void t_a_rejection_fact_is_counted(ctest_t *test) {
    books_fiscal_rejected rejected;
    books_monthend_rejected foreign;
    memset(&rejected, 0, sizeof rejected);
    memset(&foreign, 0, sizeof foreign);
    rejected.reason = BOOKS_FISCAL_REJECT_UNKNOWN;
    CHECK(test, fiscal_bench_open_direct());
    CHECK(test, fiscal_bench_fold(BOOKS_FISCAL_REJECTED, &rejected, sizeof rejected));
    CHECK(test, fiscal_bench_fold(BOOKS_FISCAL_REJECTED, &rejected, sizeof rejected));
    CHECK(test, !fiscal_bench_fold(BOOKS_MONTHEND_REJECTED, &foreign, sizeof foreign));
    CHECK_EQ_U64(test, fiscal_bench_book()->n_rejected, 2);
}

static uint32_t closed_of(const char *month, int32_t day_in_month) {
    return fiscal_month_closed(fiscal_bench_book(), bench_month(month) + day_in_month) ? 1u : 0u;
}

static void t_a_closed_month_is_kept_until_reopened(ctest_t *test) {
    CHECK(test, fiscal_bench_open_direct());
    CHECK(test, bench_close_month(november()));
    CHECK(test, bench_close_month(november()));
    CHECK_EQ_U64(test, closed_of("2026-11", 0), 1);
    CHECK_EQ_U64(test, closed_of("2026-11", 29), 1);
    CHECK_EQ_U64(test, closed_of("2026-10", 0), 0);
    CHECK_EQ_U64(test, closed_of("2026-12", 0), 0);
    CHECK(test, fiscal_bench_reopen_month(november()));
    CHECK_EQ_U64(test, closed_of("2026-11", 0), 0);
    CHECK(test, fiscal_bench_reopen_month(november()));
    CHECK(test, !fiscal_month_closed(NULL, november()));
}

static void t_a_close_outside_the_hundred_years_changes_nothing(ctest_t *test) {
    CHECK(test, fiscal_bench_open_direct());
    memcpy(&other, fiscal_bench_book(), sizeof other);
    CHECK(test, bench_close_month(bench_month("2000-01") - 31));
    CHECK(test, bench_close_month(november() + 1));
    CHECK(test, bench_close_month(INT32_MIN));
    CHECK(test, bench_close_month(INT32_MAX));
    CHECK(test, fiscal_bench_reopen_month(INT32_MIN));
    CHECK_EQ_MEM(test, fiscal_bench_book(), sizeof other, &other, sizeof other);
    CHECK(test, bench_close_month(bench_month("2099-12")));
    CHECK_EQ_U64(test, closed_of("2099-12", 0), 1);
    CHECK(test, bench_close_month(bench_month("2000-01")));
    CHECK_EQ_U64(test, closed_of("2000-01", 0), 1);
}

CTEST_SUITE("fiscal_fold",
    {"the_same_facts_folded_twice_give_the_same_bytes", t_the_same_facts_folded_twice_give_the_same_bytes},
    {"reports_folded_in_any_order_are_kept_in_key_order", t_reports_folded_in_any_order_are_kept_in_key_order},
    {"a_device_fact_replaces_its_record", t_a_device_fact_replaces_its_record},
    {"unsound_facts_are_counted_and_change_nothing_else", t_unsound_facts_are_counted_and_change_nothing_else},
    {"a_rejection_fact_is_counted", t_a_rejection_fact_is_counted},
    {"a_closed_month_is_kept_until_reopened", t_a_closed_month_is_kept_until_reopened},
    {"a_close_outside_the_hundred_years_changes_nothing", t_a_close_outside_the_hundred_years_changes_nothing})
