#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/fiscal/tests/fiscal_bench.h"

enum { TILL = 1, SECOND = 2, JOURNAL = 3, SMALL = 4000 };

static fiscal_book image;
static fiscal_compare compared;
static fiscal_register_month month_figures;
static fiscal_device_check device_check;

static int32_t november(void) {
    return bench_month("2026-11");
}

static books_fiscal_device_set device_of(uint8_t number, const char *serial, uint8_t mirror) {
    bench_spec spec = {"bar-x", serial, BOOKS_REGISTER_BAR, mirror, bench_month("2026-01")};
    books_fiscal_device_set device = bench_device(&spec);
    device.device = number;
    return device;
}

static books_fiscal_report_set stored(uint8_t device, uint8_t kind, uint8_t source, int64_t amount) {
    bench_where where = bench_at_month(device, november(), source);
    books_fiscal_report_set report = kind == BOOKS_REPORT_PAYMENTS ? bench_payments(where, 0, 0) : bench_vat(where, 0, 0);
    for (size_t index = 0; index < BOOKS_AMOUNTS; index++) report.amounts[index] = amount;
    return report;
}

static void build_image(int64_t printed, int64_t summed) {
    memset(&image, 0, sizeof image);
    image.devices[0] = device_of(TILL, "XB000101", BOOKS_MIRROR_POS);
    image.devices[1] = device_of(SECOND, "XB000102", BOOKS_MIRROR_POS);
    image.devices[2] = device_of(JOURNAL, "XJ000301", BOOKS_MIRROR_NONE);
    image.n_devices = 3;
    image.reports[0] = stored(TILL, BOOKS_REPORT_PAYMENTS, BOOKS_REPORT_PRINTED, printed);
    image.reports[1] = stored(TILL, BOOKS_REPORT_VAT, BOOKS_REPORT_PRINTED, printed);
    image.reports[2] = stored(SECOND, BOOKS_REPORT_PAYMENTS, BOOKS_REPORT_PRINTED, printed);
    image.reports[3] = stored(SECOND, BOOKS_REPORT_VAT, BOOKS_REPORT_PRINTED, printed);
    image.reports[4] = stored(JOURNAL, BOOKS_REPORT_PAYMENTS, BOOKS_REPORT_PRINTED, printed);
    image.reports[5] = stored(JOURNAL, BOOKS_REPORT_PAYMENTS, BOOKS_REPORT_ZSUM, summed);
    image.n_reports = 6;
}

static bool stored_sales(int64_t sum, int64_t tip) {
    money_sales_receipt sale = fiscal_bench_sale(1, fiscal_bench_day("2026-11-07"), MONEY_REG_BAR, SMALL);
    money_sales_shared_sales *sales = fiscal_bench_sales();
    if (!bench_put_sale(&sale) || sales->n_nights != 1) return false;
    for (size_t lane = 0; lane < MONEY_SALES_SHARED_LANES; lane++) {
        for (size_t part = 0; part < MONEY_SALES_SHARED_PARTS; part++) {
            money_sales_shared_split *split = &sales->nights[0].split[lane][part];
            split->cash_cents = sum;
            split->card_cents = sum;
            split->other_cents = sum;
            split->tip_cents = tip;
        }
    }
    return true;
}

static bool open_stored(int64_t printed, int64_t summed, int64_t sum) {
    build_image(printed, summed);
    return fiscal_bench_open_direct() && fiscal_bench_preset(&image) && stored_sales(sum, sum == INT64_MAX ? INT64_MIN : INT64_MAX);
}

static bool compare_bar(void) {
    fiscal_month month = {.month_day = november(), .register_kind = BOOKS_REGISTER_BAR};
    return fiscal_compare_of(fiscal_bench_book(), fiscal_bench_sales(), &month, &compared);
}

static bool month_of_bar(void) {
    fiscal_month month = {.month_day = november(), .register_kind = BOOKS_REGISTER_BAR};
    return fiscal_register_month_of(fiscal_bench_book(), fiscal_bench_sales(), &month, &month_figures);
}

static void t_compare_on_a_stored_amount_past_the_limit_saturates(ctest_t *test) {
    CHECK(test, open_stored(INT64_MAX, INT64_MIN, INT64_MIN) && compare_bar());
    CHECK_EQ_I64(test, compared.payments[FISCAL_PAY_TOTAL], INT64_MAX);
    CHECK_EQ_I64(test, compared.payments_difference[FISCAL_PAY_CASH], INT64_MAX);
    CHECK_EQ_I64(test, compared.vat_difference[FISCAL_GROUP_B], INT64_MAX);
    CHECK_EQ_U64(test, compared.in_order, 0);
    CHECK_EQ_U64(test, compared.vat_ok, 0);
    CHECK(test, open_stored(INT64_MIN, INT64_MAX, INT64_MAX) && compare_bar());
    CHECK_EQ_I64(test, compared.payments[FISCAL_PAY_TOTAL], INT64_MIN);
    CHECK_EQ_I64(test, compared.payments_difference[FISCAL_PAY_CASH], INT64_MIN);
    CHECK_EQ_I64(test, compared.vat_difference[FISCAL_GROUP_B], INT64_MIN);
    CHECK_EQ_U64(test, compared.in_order, 0);
}

static void t_month_on_a_stored_amount_past_the_limit_saturates(ctest_t *test) {
    CHECK(test, open_stored(INT64_MAX, INT64_MAX, INT64_MAX) && month_of_bar());
    CHECK_EQ_I64(test, month_figures.payments[FISCAL_PAY_CASH], INT64_MAX);
    CHECK_EQ_I64(test, month_figures.vat[FISCAL_GROUP_B], INT64_MAX);
    CHECK(test, open_stored(INT64_MIN, INT64_MIN, INT64_MIN) && month_of_bar());
    CHECK_EQ_I64(test, month_figures.payments[FISCAL_PAY_CASH], INT64_MIN);
    CHECK_EQ_I64(test, month_figures.vat[FISCAL_GROUP_B], INT64_MIN);
}

static void t_check_on_a_stored_amount_past_the_limit_saturates(ctest_t *test) {
    CHECK(test, open_stored(INT64_MAX, INT64_MIN, 0));
    CHECK(test, fiscal_device_check_of(fiscal_bench_book(), JOURNAL, november(), &device_check));
    CHECK_EQ_I64(test, device_check.payments_difference[FISCAL_PAY_CARD], INT64_MAX);
    CHECK_EQ_U64(test, device_check.printed_agrees, 0);
    CHECK_EQ_U64(test, device_check.in_order, 0);
    CHECK(test, open_stored(INT64_MIN, INT64_MAX, 0));
    CHECK(test, fiscal_device_check_of(fiscal_bench_book(), JOURNAL, november(), &device_check));
    CHECK_EQ_I64(test, device_check.payments_difference[FISCAL_PAY_CARD], INT64_MIN);
    CHECK_EQ_U64(test, device_check.printed_agrees, 0);
    CHECK_EQ_U64(test, device_check.in_order, 0);
}

static void t_expected_on_a_stored_sales_sum_past_the_limit_saturates(ctest_t *test) {
    fiscal_expected expected;
    CHECK(test, open_stored(0, 0, INT64_MAX));
    CHECK(test, fiscal_expected_of(fiscal_bench_sales(), BOOKS_REGISTER_BAR, november(), &expected));
    CHECK_EQ_I64(test, expected.total_cents, INT64_MAX);
    CHECK_EQ_I64(test, expected.turnover_cents[FISCAL_GROUP_B], INT64_MAX);
    CHECK(test, open_stored(0, 0, INT64_MIN));
    CHECK(test, fiscal_expected_of(fiscal_bench_sales(), BOOKS_REGISTER_BAR, november(), &expected));
    CHECK_EQ_I64(test, expected.total_cents, INT64_MIN);
    CHECK_EQ_I64(test, expected.turnover_cents[FISCAL_GROUP_B], INT64_MIN);
}

static void fill_with_counts_past_the_limit(void) {
    build_image(0, 0);
    image.n_devices = UINT32_MAX;
    image.n_reports = UINT32_MAX;
    image.n_rejected = UINT32_MAX;
}

static void t_add_device_on_a_stored_count_past_the_limit_is_refused_full(ctest_t *test) {
    books_fiscal_device_set device = device_of(0, "XB000109", BOOKS_MIRROR_POS);
    fill_with_counts_past_the_limit();
    CHECK(test, fiscal_bench_open() && fiscal_bench_preset(&image));
    CHECK_EQ_U64(test, bench_device_outcome(&device), BOOKS_FISCAL_REJECT_FULL);
    CHECK_EQ_U64(test, fiscal_bench_book()->n_devices, UINT32_MAX);
    CHECK_EQ_U64(test, fiscal_bench_book()->n_rejected, UINT32_MAX);
    device.device = TILL;
    CHECK_EQ_U64(test, bench_device_outcome(&device), BOOKS_FISCAL_REJECT_FIXED);
}

static void t_submit_on_a_stored_count_past_the_limit_is_refused_full(ctest_t *test) {
    books_fiscal_report_set report = bench_payments(bench_at_month(TILL, bench_month("2026-12"), 1), 100, 200);
    fill_with_counts_past_the_limit();
    CHECK(test, fiscal_bench_open() && fiscal_bench_preset(&image));
    CHECK_EQ_U64(test, bench_report_outcome(&report), BOOKS_FISCAL_REJECT_FULL);
    CHECK_EQ_U64(test, fiscal_bench_book()->n_reports, UINT32_MAX);
    CHECK_EQ_U64(test, fiscal_bench_book()->n_rejected, UINT32_MAX);
}

static void t_stored_fold_outside_the_array_changes_nothing_in_a_full_state(ctest_t *test) {
    books_fiscal_device_set ninth = device_of(FISCAL_DEVICES_CAP + 1, "XB000109", BOOKS_MIRROR_POS);
    books_fiscal_device_set last = device_of(UINT8_MAX, "XB000110", BOOKS_MIRROR_POS);
    books_fiscal_report_set report = stored(TILL, BOOKS_REPORT_VAT, BOOKS_REPORT_ZSUM, 0);
    fill_with_counts_past_the_limit();
    report.month_day = bench_month("2026-12");
    CHECK(test, fiscal_bench_open_direct() && fiscal_bench_preset(&image));
    CHECK(test, fiscal_bench_fold(BOOKS_FISCAL_DEVICE_SET, &ninth, sizeof ninth));
    CHECK(test, fiscal_bench_fold(BOOKS_FISCAL_DEVICE_SET, &last, sizeof last));
    CHECK(test, fiscal_bench_fold(BOOKS_FISCAL_REPORT_SET, &report, sizeof report));
    CHECK(test, bench_close_month(INT32_MIN) && fiscal_bench_reopen_month(INT32_MAX));
    CHECK_EQ_MEM(test, fiscal_bench_book(), sizeof image, &image, sizeof image);
}

CTEST_SUITE("fiscal_stored",
    {"compare_on_a_stored_amount_past_the_limit_saturates", t_compare_on_a_stored_amount_past_the_limit_saturates},
    {"month_on_a_stored_amount_past_the_limit_saturates", t_month_on_a_stored_amount_past_the_limit_saturates},
    {"check_on_a_stored_amount_past_the_limit_saturates", t_check_on_a_stored_amount_past_the_limit_saturates},
    {"expected_on_a_stored_sales_sum_past_the_limit_saturates", t_expected_on_a_stored_sales_sum_past_the_limit_saturates},
    {"add_device_on_a_stored_count_past_the_limit_is_refused_full",
     t_add_device_on_a_stored_count_past_the_limit_is_refused_full},
    {"submit_on_a_stored_count_past_the_limit_is_refused_full", t_submit_on_a_stored_count_past_the_limit_is_refused_full},
    {"stored_fold_outside_the_array_changes_nothing_in_a_full_state",
     t_stored_fold_outside_the_array_changes_nothing_in_a_full_state})
