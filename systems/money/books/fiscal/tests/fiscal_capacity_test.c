#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/fiscal/tests/fiscal_bench.h"

enum { JOURNAL = 1, CURRENCIES = FISCAL_REPORTS_CAP / 4, CASH = 120000 };

static fiscal_book kept;

static int32_t november(void) {
    return bench_month("2026-11");
}

static books_fiscal_report_set numbered(uint32_t number) {
    uint8_t kind = (uint8_t)(BOOKS_REPORT_PAYMENTS + number % 2u);
    uint8_t source = (uint8_t)(BOOKS_REPORT_PRINTED + (number / 2u) % 2u);
    bench_where where = bench_at_month(JOURNAL, november(), source);
    books_fiscal_report_set report =
        kind == BOOKS_REPORT_PAYMENTS ? bench_payments(where, CASH, 0) : bench_vat(where, 0, CASH);
    report.currency = (uint16_t)(1u + number / 4u);
    return report;
}

static bool fill_reports(void) {
    bench_spec spec = {"door-1", "XD000201", BOOKS_REGISTER_DOOR, BOOKS_MIRROR_NONE, november()};
    books_fiscal_device_set journal = bench_device(&spec);
    if (!fiscal_bench_open() || !bench_add_device(&journal)) return false;
    for (uint32_t number = 0; number < FISCAL_REPORTS_CAP; number++) {
        books_fiscal_report_set report = numbered(number);
        if (!bench_put_report(&report)) return false;
    }
    return fiscal_bench_book()->n_reports == FISCAL_REPORTS_CAP;
}

static void t_the_slice_holds_one_thousand_and_twenty_four_reports(ctest_t *test) {
    fiscal_key key = bench_key(JOURNAL, BOOKS_REPORT_VAT, november(), BOOKS_REPORT_ZSUM);
    key.currency = CURRENCIES;
    CHECK(test, fill_reports());
    CHECK_EQ_U64(test, fiscal_bench_book()->reports[0].currency, 1);
    CHECK_EQ_U64(test, fiscal_bench_book()->reports[FISCAL_REPORTS_CAP - 1].currency, CURRENCIES);
    CHECK(test, fiscal_bench_report(&key) != NULL);
}

static void t_a_new_report_beyond_capacity_is_refused_as_full(ctest_t *test) {
    books_fiscal_report_set report = numbered(FISCAL_REPORTS_CAP);
    CHECK(test, fill_reports());
    CHECK_EQ_U64(test, bench_report_outcome(&report), BOOKS_FISCAL_REJECT_FULL);
    CHECK_EQ_U64(test, fiscal_bench_book()->n_reports, FISCAL_REPORTS_CAP);
    CHECK_EQ_U64(test, fiscal_bench_book()->n_rejected, 1);
}

static void t_a_held_report_can_still_change_at_capacity(ctest_t *test) {
    books_fiscal_report_set report = numbered(FISCAL_REPORTS_CAP - 1);
    CHECK(test, fill_reports());
    CHECK_EQ_U64(test, bench_report_outcome(&report), BENCH_NOTHING);
    report.amounts[FISCAL_GROUP_A] = 600;
    CHECK_EQ_U64(test, bench_report_outcome(&report), BENCH_ACCEPTED);
    CHECK_EQ_I64(test, fiscal_bench_book()->reports[FISCAL_REPORTS_CAP - 1].amounts[FISCAL_GROUP_A], 600);
}

static void t_a_new_report_fact_beyond_capacity_is_counted_not_kept(ctest_t *test) {
    books_fiscal_report_set report = numbered(FISCAL_REPORTS_CAP);
    CHECK(test, fill_reports());
    memcpy(&kept, fiscal_bench_book(), sizeof kept);
    CHECK(test, fiscal_bench_fold(BOOKS_FISCAL_REPORT_SET, &report, sizeof report));
    CHECK_EQ_U64(test, fiscal_bench_book()->n_rejected, 1);
    CHECK_EQ_MEM(test, fiscal_bench_book()->reports, sizeof kept.reports, kept.reports, sizeof kept.reports);
}

static bool fill_devices(void) {
    char serial[] = "XQ00000A";
    char label[] = "spare-a";
    if (!fiscal_bench_open_direct()) return false;
    for (unsigned added = 0; added < FISCAL_DEVICES_CAP; added++) {
        bench_spec spec = {label, serial, BOOKS_REGISTER_OTHER, BOOKS_MIRROR_NONE, november()};
        books_fiscal_device_set device;
        serial[7] = (char)('A' + added);
        label[6] = (char)('a' + added);
        device = bench_device(&spec);
        if (!bench_add_device(&device)) return false;
    }
    return fiscal_bench_book()->n_devices == FISCAL_DEVICES_CAP;
}

static void t_a_device_fact_past_the_last_id_is_counted_not_kept(ctest_t *test) {
    bench_spec spec = {"spare-i", "XQ00000I", BOOKS_REGISTER_OTHER, BOOKS_MIRROR_NONE, november()};
    books_fiscal_device_set ninth = bench_device(&spec);
    books_fiscal_device_set first;
    CHECK(test, fill_devices());
    CHECK_EQ_U64(test, bench_device_outcome(&ninth), BOOKS_FISCAL_REJECT_FULL);
    ninth.device = FISCAL_DEVICES_CAP + 1;
    CHECK(test, fiscal_bench_fold(BOOKS_FISCAL_DEVICE_SET, &ninth, sizeof ninth));
    CHECK_EQ_U64(test, fiscal_bench_book()->n_devices, FISCAL_DEVICES_CAP);
    CHECK_EQ_U64(test, fiscal_bench_book()->n_rejected, 2);
    first = *fiscal_device(fiscal_bench_book(), 1);
    first.to_day = november() + 20;
    CHECK_EQ_U64(test, bench_device_outcome(&first), BENCH_ACCEPTED);
}

CTEST_SUITE("fiscal_capacity",
    {"the_slice_holds_one_thousand_and_twenty_four_reports", t_the_slice_holds_one_thousand_and_twenty_four_reports},
    {"a_new_report_beyond_capacity_is_refused_as_full", t_a_new_report_beyond_capacity_is_refused_as_full},
    {"a_held_report_can_still_change_at_capacity", t_a_held_report_can_still_change_at_capacity},
    {"a_new_report_fact_beyond_capacity_is_counted_not_kept", t_a_new_report_fact_beyond_capacity_is_counted_not_kept},
    {"a_device_fact_past_the_last_id_is_counted_not_kept", t_a_device_fact_past_the_last_id_is_counted_not_kept})
