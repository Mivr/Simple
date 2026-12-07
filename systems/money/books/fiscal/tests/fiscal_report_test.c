#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/fiscal/tests/fiscal_bench.h"

enum { BAR = 1, DOOR = 2, CARD = 310020, CASH = 210450, MISSING = 7 };

static int32_t november(void) {
    return bench_month("2026-11");
}

static bool open_books(bool direct) {
    bench_spec bar_spec = {"bar-1", "XB000101", BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS, bench_month("2026-06")};
    bench_spec door_spec = {"door-1", "XD000201", BOOKS_REGISTER_DOOR, BOOKS_MIRROR_NONE, bench_month("2026-02")};
    books_fiscal_device_set bar = bench_device(&bar_spec);
    books_fiscal_device_set door = bench_device(&door_spec);
    door.to_day = fiscal_bench_day("2026-11-30");
    if (!(direct ? fiscal_bench_open_direct() : fiscal_bench_open())) return false;
    return bench_add_device(&bar) && bench_add_device(&door);
}

static books_fiscal_report_set bar_payments(void) {
    return bench_payments(bench_at_month(BAR, november(), BOOKS_REPORT_PRINTED), CASH, CARD);
}

static books_fiscal_report_set door_sum(void) {
    books_fiscal_report_set report = bench_vat(bench_at_month(DOOR, november(), BOOKS_REPORT_ZSUM), 0, 283060);
    bench_z(&report, 191, 220, 30);
    return report;
}

static uint8_t outcome_of(const books_fiscal_report_set *report) {
    return bench_report_outcome(report);
}

static const books_fiscal_report_set *held(uint8_t device, uint8_t kind, uint16_t currency, uint8_t source) {
    fiscal_key key = bench_key(device, kind, november(), source);
    key.currency = currency;
    return fiscal_bench_report(&key);
}

static void t_a_valid_report_is_recorded(ctest_t *test) {
    books_fiscal_report_set payments = bar_payments();
    books_fiscal_report_set vat = door_sum();
    const books_fiscal_report_set *kept;
    CHECK(test, open_books(false));
    CHECK_EQ_U64(test, outcome_of(&payments), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, outcome_of(&vat), BENCH_ACCEPTED);
    kept = held(BAR, BOOKS_REPORT_PAYMENTS, FISCAL_EURO, BOOKS_REPORT_PRINTED);
    CHECK(test, kept != NULL && memcmp(kept, &payments, sizeof payments) == 0);
    CHECK_EQ_U64(test, fiscal_bench_book()->n_reports, 2);
    CHECK(test, held(BAR, BOOKS_REPORT_VAT, FISCAL_EURO, BOOKS_REPORT_PRINTED) == NULL);
}

static void expect_bad_field(ctest_t *test, const books_fiscal_report_set *report) {
    CHECK_EQ_U64(test, outcome_of(report), BOOKS_FISCAL_REJECT_BAD_FIELD);
}

static void t_identity_fields_outside_their_sets_are_bad(ctest_t *test) {
    books_fiscal_report_set report = bar_payments();
    CHECK(test, open_books(true));
    report.device = 0;
    expect_bad_field(test, &report);
    report = bar_payments();
    report.kind = 3;
    expect_bad_field(test, &report);
    report = bar_payments();
    report.source = 0;
    expect_bad_field(test, &report);
    report = bar_payments();
    report.currency = 0;
    expect_bad_field(test, &report);
    report.currency = 1000;
    expect_bad_field(test, &report);
    CHECK_EQ_U64(test, fiscal_bench_book()->n_reports, 0);
}

static void t_flags_review_and_rates_must_fit_the_kind(ctest_t *test) {
    books_fiscal_report_set report = bar_payments();
    CHECK(test, open_books(true));
    report.flags = 4;
    expect_bad_field(test, &report);
    report = bar_payments();
    report.review = 0x20;
    expect_bad_field(test, &report);
    report = bar_payments();
    report.rates[FISCAL_GROUP_B] = 2000;
    expect_bad_field(test, &report);
    report = bar_payments();
    report.flags = BOOKS_REPORT_OTHER_GROUPS;
    expect_bad_field(test, &report);
    report = door_sum();
    report.rates[FISCAL_GROUP_A] = 900;
    expect_bad_field(test, &report);
    report = door_sum();
    report.rates[FISCAL_GROUP_G] = BOOKS_RATE_MAX + 1;
    expect_bad_field(test, &report);
    report.rates[FISCAL_GROUP_G] = BOOKS_RATE_MAX;
    report.review = BOOKS_REVIEW_ALL;
    report.flags = BOOKS_REPORT_CHECKED | BOOKS_REPORT_OTHER_GROUPS;
    CHECK_EQ_U64(test, outcome_of(&report), BENCH_ACCEPTED);
}

static void t_a_z_sum_has_no_file_and_no_mirrored_device(ctest_t *test) {
    books_fiscal_report_set report = door_sum();
    CHECK(test, open_books(false));
    report.file = 1500;
    expect_bad_field(test, &report);
    report = bench_payments(bench_at_month(BAR, november(), BOOKS_REPORT_ZSUM), CASH, CARD);
    expect_bad_field(test, &report);
    report.device = MISSING;
    CHECK_EQ_U64(test, outcome_of(&report), BOOKS_FISCAL_REJECT_UNKNOWN);
}

static void t_a_device_not_held_is_unknown(ctest_t *test) {
    books_fiscal_report_set report = bar_payments();
    CHECK(test, open_books(false));
    report.device = MISSING;
    CHECK_EQ_U64(test, outcome_of(&report), BOOKS_FISCAL_REJECT_UNKNOWN);
}

static void t_a_month_must_be_a_first_day_in_range(ctest_t *test) {
    books_fiscal_report_set report = bar_payments();
    CHECK(test, open_books(true));
    report.month_day = november() + 1;
    CHECK_EQ_U64(test, outcome_of(&report), BOOKS_FISCAL_REJECT_BAD_DATE);
    report.month_day = bench_month("2000-01") - 31;
    CHECK_EQ_U64(test, outcome_of(&report), BOOKS_FISCAL_REJECT_BAD_DATE);
    report.month_day = 0;
    CHECK_EQ_U64(test, outcome_of(&report), BOOKS_FISCAL_REJECT_BAD_DATE);
}

static void t_z_numbers_must_hold_the_count(ctest_t *test) {
    books_fiscal_report_set report = door_sum();
    CHECK(test, open_books(false));
    bench_z(&report, 220, 191, 30);
    CHECK_EQ_U64(test, outcome_of(&report), BOOKS_FISCAL_REJECT_BAD_DATE);
    bench_z(&report, 191, 220, 0);
    CHECK_EQ_U64(test, outcome_of(&report), BOOKS_FISCAL_REJECT_BAD_DATE);
    bench_z(&report, 191, 220, 31);
    CHECK_EQ_U64(test, outcome_of(&report), BOOKS_FISCAL_REJECT_BAD_DATE);
    bench_z(&report, 0, 0, 30);
    CHECK_EQ_U64(test, outcome_of(&report), BOOKS_FISCAL_REJECT_BAD_DATE);
    bench_z(&report, 0, 0, 0);
    CHECK_EQ_U64(test, outcome_of(&report), BENCH_ACCEPTED);
    report = bar_payments();
    bench_z(&report, 0, 0, 30);
    CHECK_EQ_U64(test, outcome_of(&report), BENCH_ACCEPTED);
    report = door_sum();
    bench_z(&report, 4294967200u, 4294967295u, 96);
    CHECK_EQ_U64(test, outcome_of(&report), BENCH_ACCEPTED);
}

static void t_amounts_above_the_limit_in_size_are_bad(ctest_t *test) {
    books_fiscal_report_set report = bar_payments();
    CHECK(test, open_books(false));
    report.amounts[FISCAL_PAY_STORNO] = FISCAL_AMOUNT_MAX_CENTS + 1;
    CHECK_EQ_U64(test, outcome_of(&report), BOOKS_FISCAL_REJECT_BAD_AMOUNT);
    report.amounts[FISCAL_PAY_STORNO] = -FISCAL_AMOUNT_MAX_CENTS - 1;
    CHECK_EQ_U64(test, outcome_of(&report), BOOKS_FISCAL_REJECT_BAD_AMOUNT);
    report.amounts[FISCAL_PAY_STORNO] = INT64_MIN;
    CHECK_EQ_U64(test, outcome_of(&report), BOOKS_FISCAL_REJECT_BAD_AMOUNT);
    report.amounts[FISCAL_PAY_STORNO] = -FISCAL_AMOUNT_MAX_CENTS;
    CHECK_EQ_U64(test, outcome_of(&report), BENCH_ACCEPTED);
}

static void t_a_month_outside_the_days_in_use_is_not_active(ctest_t *test) {
    books_fiscal_report_set before = bar_payments();
    books_fiscal_report_set after = door_sum();
    CHECK(test, open_books(false));
    before.month_day = bench_month("2026-05");
    CHECK_EQ_U64(test, outcome_of(&before), BOOKS_FISCAL_REJECT_NOT_ACTIVE);
    after.month_day = bench_month("2026-12");
    CHECK_EQ_U64(test, outcome_of(&after), BOOKS_FISCAL_REJECT_NOT_ACTIVE);
    before.month_day = bench_month("2026-06");
    CHECK_EQ_U64(test, outcome_of(&before), BENCH_ACCEPTED);
}

static void t_a_closed_month_refuses_reports_until_reopened(ctest_t *test) {
    books_fiscal_report_set report = bar_payments();
    books_fiscal_report_set october = bar_payments();
    CHECK(test, open_books(false));
    october.month_day = bench_month("2026-10");
    CHECK(test, bench_close_month(november()));
    CHECK_EQ_U64(test, outcome_of(&report), BOOKS_FISCAL_REJECT_CLOSED);
    CHECK_EQ_U64(test, outcome_of(&october), BENCH_ACCEPTED);
    CHECK(test, fiscal_bench_reopen_month(november()));
    CHECK_EQ_U64(test, outcome_of(&report), BENCH_ACCEPTED);
}

static void t_the_same_report_again_changes_nothing(ctest_t *test) {
    books_fiscal_report_set report = bar_payments();
    CHECK(test, open_books(false));
    CHECK_EQ_U64(test, outcome_of(&report), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, outcome_of(&report), BENCH_NOTHING);
    CHECK(test, bench_close_month(november()));
    CHECK_EQ_U64(test, outcome_of(&report), BOOKS_FISCAL_REJECT_CLOSED);
}

static void t_a_report_with_new_figures_replaces_the_held_one(ctest_t *test) {
    books_fiscal_report_set report = bar_payments();
    const books_fiscal_report_set *kept;
    CHECK(test, open_books(false));
    CHECK_EQ_U64(test, outcome_of(&report), BENCH_ACCEPTED);
    report.amounts[FISCAL_PAY_CARD] += 1500;
    report.review = 2;
    CHECK_EQ_U64(test, outcome_of(&report), BENCH_ACCEPTED);
    kept = held(BAR, BOOKS_REPORT_PAYMENTS, FISCAL_EURO, BOOKS_REPORT_PRINTED);
    CHECK_EQ_U64(test, fiscal_bench_book()->n_reports, 1);
    CHECK_EQ_I64(test, kept->amounts[FISCAL_PAY_CARD], CARD + 1500);
    CHECK_EQ_U64(test, kept->review, 2);
}

static void t_a_checked_report_is_replaced_only_by_a_checked_one(ctest_t *test) {
    books_fiscal_report_set report = bar_payments();
    books_fiscal_report_set reader = bar_payments();
    CHECK(test, open_books(false));
    report.flags = BOOKS_REPORT_CHECKED;
    CHECK_EQ_U64(test, outcome_of(&report), BENCH_ACCEPTED);
    reader.amounts[FISCAL_PAY_CASH] = 1;
    CHECK_EQ_U64(test, outcome_of(&reader), BOOKS_FISCAL_REJECT_PERSON_DECIDED);
    reader.flags = BOOKS_REPORT_CHECKED;
    CHECK_EQ_U64(test, outcome_of(&reader), BENCH_ACCEPTED);
    CHECK_EQ_I64(test, fiscal_bench_book()->reports[0].amounts[FISCAL_PAY_CASH], 1);
}

static void t_each_source_and_currency_keeps_its_own_report(ctest_t *test) {
    books_fiscal_report_set printed = door_sum();
    books_fiscal_report_set summed = door_sum();
    books_fiscal_report_set leva = door_sum();
    CHECK(test, open_books(false));
    printed.source = BOOKS_REPORT_PRINTED;
    printed.file = 1501;
    leva.currency = BENCH_LEVA;
    CHECK(test, bench_put_report(&summed) && bench_put_report(&printed));
    CHECK(test, bench_put_report(&leva));
    CHECK_EQ_U64(test, fiscal_bench_book()->n_reports, 3);
    CHECK(test, held(DOOR, BOOKS_REPORT_VAT, FISCAL_EURO, BOOKS_REPORT_PRINTED)->file == 1501);
    CHECK(test, held(DOOR, BOOKS_REPORT_VAT, BENCH_LEVA, BOOKS_REPORT_ZSUM) != NULL);
    CHECK_EQ_U64(test, fiscal_bench_book()->reports[0].currency, BENCH_LEVA);
    CHECK_EQ_U64(test, fiscal_bench_book()->reports[1].source, BOOKS_REPORT_PRINTED);
    CHECK_EQ_U64(test, fiscal_bench_book()->reports[2].source, BOOKS_REPORT_ZSUM);
}

static void t_reports_are_kept_by_month_device_kind_currency_and_source(ctest_t *test) {
    books_fiscal_report_set later = door_sum();
    books_fiscal_report_set vat = bench_vat(bench_at_month(BAR, november(), BOOKS_REPORT_PRINTED), 21030, 520440);
    books_fiscal_report_set payments = bar_payments();
    books_fiscal_report_set earlier = bar_payments();
    CHECK(test, open_books(false));
    earlier.month_day = bench_month("2026-10");
    CHECK(test, bench_put_report(&later) && bench_put_report(&vat));
    CHECK(test, bench_put_report(&payments) && bench_put_report(&earlier));
    CHECK_EQ_I64(test, fiscal_bench_book()->reports[0].month_day, bench_month("2026-10"));
    CHECK_EQ_U64(test, fiscal_bench_book()->reports[1].kind, BOOKS_REPORT_PAYMENTS);
    CHECK_EQ_U64(test, fiscal_bench_book()->reports[2].kind, BOOKS_REPORT_VAT);
    CHECK_EQ_U64(test, fiscal_bench_book()->reports[3].device, DOOR);
}

static void t_a_refusal_names_the_report_key(ctest_t *test) {
    books_fiscal_report_set report = door_sum();
    books_fiscal_rejected rejected;
    CHECK(test, open_books(false));
    report.month_day = bench_month("2026-12");
    CHECK_EQ_U64(test, outcome_of(&report), BOOKS_FISCAL_REJECT_NOT_ACTIVE);
    rejected = fiscal_bench_rejected();
    CHECK_EQ_U64(test, rejected.request, BOOKS_REQUEST_MONTHEND_SUBMIT_FISCAL_REPORT);
    CHECK_EQ_I64(test, rejected.month_day, bench_month("2026-12"));
    CHECK_EQ_U64(test, rejected.device, DOOR);
    CHECK_EQ_U64(test, rejected.kind, BOOKS_REPORT_VAT);
    CHECK_EQ_U64(test, rejected.source, BOOKS_REPORT_ZSUM);
    CHECK_EQ_U64(test, rejected.reason, BOOKS_FISCAL_REJECT_NOT_ACTIVE);
    CHECK_EQ_U64(test, fiscal_bench_book()->n_rejected, 1);
}

CTEST_SUITE("fiscal_report",
    {"a_valid_report_is_recorded", t_a_valid_report_is_recorded},
    {"identity_fields_outside_their_sets_are_bad", t_identity_fields_outside_their_sets_are_bad},
    {"flags_review_and_rates_must_fit_the_kind", t_flags_review_and_rates_must_fit_the_kind},
    {"a_z_sum_has_no_file_and_no_mirrored_device", t_a_z_sum_has_no_file_and_no_mirrored_device},
    {"a_device_not_held_is_unknown", t_a_device_not_held_is_unknown},
    {"a_month_must_be_a_first_day_in_range", t_a_month_must_be_a_first_day_in_range},
    {"z_numbers_must_hold_the_count", t_z_numbers_must_hold_the_count},
    {"amounts_above_the_limit_in_size_are_bad", t_amounts_above_the_limit_in_size_are_bad},
    {"a_month_outside_the_days_in_use_is_not_active", t_a_month_outside_the_days_in_use_is_not_active},
    {"a_closed_month_refuses_reports_until_reopened", t_a_closed_month_refuses_reports_until_reopened},
    {"the_same_report_again_changes_nothing", t_the_same_report_again_changes_nothing},
    {"a_report_with_new_figures_replaces_the_held_one", t_a_report_with_new_figures_replaces_the_held_one},
    {"a_checked_report_is_replaced_only_by_a_checked_one", t_a_checked_report_is_replaced_only_by_a_checked_one},
    {"each_source_and_currency_keeps_its_own_report", t_each_source_and_currency_keeps_its_own_report},
    {"reports_are_kept_by_month_device_kind_currency_and_source",
     t_reports_are_kept_by_month_device_kind_currency_and_source},
    {"a_refusal_names_the_report_key", t_a_refusal_names_the_report_key})
