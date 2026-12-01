#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/fiscal/tests/fifx.h"

enum { BAR = 1, DOOR = 2, CARD = 310020, CASH = 210450, MISSING = 7 };

static fifx_books_t g_books;

static int32_t november(void) {
    return fifx_month("2026-11");
}

static void reset(void) {
    fiscal_device_t bar = fifx_device("bar-1", "XB000101", SALES_REG_BAR, FISCAL_MIRROR_POS, fifx_month("2026-06"));
    fiscal_device_t door = fifx_device("door-1", "XD000201", SALES_REG_DOOR, FISCAL_MIRROR_NONE, fifx_month("2026-02"));
    memset(&g_books, 0, sizeof g_books);
    door.to_day = fifx_day("2026-11-30");
    (void)fifx_add_device(&g_books, &bar);
    (void)fifx_add_device(&g_books, &door);
}

static fiscal_report_t bar_payments(void) {
    return fifx_payments(BAR, november(), FISCAL_SOURCE_PRINTED, CASH, CARD);
}

static fiscal_report_t door_sum(void) {
    fiscal_report_t report = fifx_vat(DOOR, november(), FISCAL_SOURCE_ZSUM, 0, 283060);
    fifx_z(&report, 191, 220, 30);
    return report;
}

static uint8_t outcome_of(const fiscal_report_t *report) {
    return fifx_report_outcome(&g_books, report);
}

static void t_a_valid_report_is_recorded(ctest_t *test) {
    fiscal_report_t payments = bar_payments();
    fiscal_report_t vat = door_sum();
    const fiscal_report_t *held;
    reset();
    CHECK_EQ_U64(test, outcome_of(&payments), FIFX_ACCEPTED);
    CHECK_EQ_U64(test, outcome_of(&vat), FIFX_ACCEPTED);
    held = fiscal_report(&g_books.fiscal, BAR, FISCAL_REPORT_PAYMENTS, november(), FIFX_EURO, FISCAL_SOURCE_PRINTED);
    CHECK(test, held != NULL && memcmp(held, &payments, sizeof payments) == 0);
    CHECK_EQ_U64(test, g_books.fiscal.n_reports, 2);
    CHECK(test, fiscal_report(&g_books.fiscal, BAR, FISCAL_REPORT_VAT, november(), FIFX_EURO, 1) == NULL);
}

static void expect_bad_field(ctest_t *test, const fiscal_report_t *report) {
    CHECK_EQ_U64(test, outcome_of(report), FISCAL_REJECT_BAD_FIELD);
}

static void t_identity_fields_outside_their_sets_are_bad(ctest_t *test) {
    fiscal_report_t report = bar_payments();
    reset();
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
    CHECK_EQ_U64(test, g_books.fiscal.n_reports, 0);
}

static void t_flags_review_and_rates_must_fit_the_kind(ctest_t *test) {
    fiscal_report_t report = bar_payments();
    reset();
    report.flags = 4;
    expect_bad_field(test, &report);
    report = bar_payments();
    report.review = 0x20;
    expect_bad_field(test, &report);
    report = bar_payments();
    report.rates[FISCAL_GROUP_B] = 2000;
    expect_bad_field(test, &report);
    report = bar_payments();
    report.flags = FISCAL_FLAG_OTHER_GROUPS;
    expect_bad_field(test, &report);
    report = door_sum();
    report.rates[FISCAL_GROUP_A] = 900;
    expect_bad_field(test, &report);
    report = door_sum();
    report.rates[FISCAL_GROUP_G] = FISCAL_RATE_MAX + 1;
    expect_bad_field(test, &report);
    report.rates[FISCAL_GROUP_G] = FISCAL_RATE_MAX;
    report.review = FISCAL_REVIEW_MASK;
    report.flags = FISCAL_FLAG_CHECKED | FISCAL_FLAG_OTHER_GROUPS;
    CHECK_EQ_U64(test, outcome_of(&report), FIFX_ACCEPTED);
}

static void t_a_z_sum_has_no_file_and_no_mirrored_device(ctest_t *test) {
    fiscal_report_t report = door_sum();
    reset();
    report.file = 1500;
    expect_bad_field(test, &report);
    report = fifx_payments(BAR, november(), FISCAL_SOURCE_ZSUM, CASH, CARD);
    expect_bad_field(test, &report);
    report.device = MISSING;
    CHECK_EQ_U64(test, outcome_of(&report), FISCAL_REJECT_UNKNOWN);
}

static void t_a_device_not_held_is_unknown(ctest_t *test) {
    fiscal_report_t report = bar_payments();
    reset();
    report.device = MISSING;
    CHECK_EQ_U64(test, outcome_of(&report), FISCAL_REJECT_UNKNOWN);
}

static void t_a_month_must_be_a_first_day_in_range(ctest_t *test) {
    fiscal_report_t report = bar_payments();
    reset();
    report.month_day = november() + 1;
    CHECK_EQ_U64(test, outcome_of(&report), FISCAL_REJECT_BAD_DATE);
    report.month_day = fifx_month("2000-01") - 31;
    CHECK_EQ_U64(test, outcome_of(&report), FISCAL_REJECT_BAD_DATE);
    report.month_day = 0;
    CHECK_EQ_U64(test, outcome_of(&report), FISCAL_REJECT_BAD_DATE);
}

static void t_z_numbers_must_hold_the_count(ctest_t *test) {
    fiscal_report_t report = door_sum();
    reset();
    fifx_z(&report, 220, 191, 30);
    CHECK_EQ_U64(test, outcome_of(&report), FISCAL_REJECT_BAD_DATE);
    fifx_z(&report, 191, 220, 0);
    CHECK_EQ_U64(test, outcome_of(&report), FISCAL_REJECT_BAD_DATE);
    fifx_z(&report, 191, 220, 31);
    CHECK_EQ_U64(test, outcome_of(&report), FISCAL_REJECT_BAD_DATE);
    fifx_z(&report, 0, 0, 30);
    CHECK_EQ_U64(test, outcome_of(&report), FISCAL_REJECT_BAD_DATE);
    fifx_z(&report, 0, 0, 0);
    CHECK_EQ_U64(test, outcome_of(&report), FIFX_ACCEPTED);
    report = bar_payments();
    fifx_z(&report, 0, 0, 30);
    CHECK_EQ_U64(test, outcome_of(&report), FIFX_ACCEPTED);
    report = door_sum();
    fifx_z(&report, 4294967200u, 4294967295u, 96);
    CHECK_EQ_U64(test, outcome_of(&report), FIFX_ACCEPTED);
}

static void t_amounts_above_the_limit_in_size_are_bad(ctest_t *test) {
    fiscal_report_t report = bar_payments();
    reset();
    report.amounts[FISCAL_PAY_STORNO] = FISCAL_AMOUNT_MAX_CENTS + 1;
    CHECK_EQ_U64(test, outcome_of(&report), FISCAL_REJECT_BAD_AMOUNT);
    report.amounts[FISCAL_PAY_STORNO] = -FISCAL_AMOUNT_MAX_CENTS - 1;
    CHECK_EQ_U64(test, outcome_of(&report), FISCAL_REJECT_BAD_AMOUNT);
    report.amounts[FISCAL_PAY_STORNO] = INT64_MIN;
    CHECK_EQ_U64(test, outcome_of(&report), FISCAL_REJECT_BAD_AMOUNT);
    report.amounts[FISCAL_PAY_STORNO] = -FISCAL_AMOUNT_MAX_CENTS;
    CHECK_EQ_U64(test, outcome_of(&report), FIFX_ACCEPTED);
}

static void t_a_month_outside_the_days_in_use_is_not_active(ctest_t *test) {
    fiscal_report_t before = bar_payments();
    fiscal_report_t after = door_sum();
    reset();
    before.month_day = fifx_month("2026-05");
    CHECK_EQ_U64(test, outcome_of(&before), FISCAL_REJECT_NOT_ACTIVE);
    after.month_day = fifx_month("2026-12");
    CHECK_EQ_U64(test, outcome_of(&after), FISCAL_REJECT_NOT_ACTIVE);
    before.month_day = fifx_month("2026-06");
    CHECK_EQ_U64(test, outcome_of(&before), FIFX_ACCEPTED);
}

static void t_a_closed_month_refuses_reports_until_reopened(ctest_t *test) {
    fiscal_report_t report = bar_payments();
    fiscal_report_t october = bar_payments();
    reset();
    october.month_day = fifx_month("2026-10");
    CHECK(test, fifx_close_month(&g_books, november()));
    CHECK_EQ_U64(test, outcome_of(&report), FISCAL_REJECT_CLOSED);
    CHECK_EQ_U64(test, outcome_of(&october), FIFX_ACCEPTED);
    CHECK(test, fifx_reopen_month(&g_books, november()));
    CHECK_EQ_U64(test, outcome_of(&report), FIFX_ACCEPTED);
}

static void t_the_same_report_again_changes_nothing(ctest_t *test) {
    fiscal_report_t report = bar_payments();
    reset();
    CHECK_EQ_U64(test, outcome_of(&report), FIFX_ACCEPTED);
    CHECK_EQ_U64(test, outcome_of(&report), FIFX_NOTHING);
    CHECK(test, fifx_close_month(&g_books, november()));
    CHECK_EQ_U64(test, outcome_of(&report), FISCAL_REJECT_CLOSED);
}

static void t_a_report_with_new_figures_replaces_the_held_one(ctest_t *test) {
    fiscal_report_t report = bar_payments();
    const fiscal_report_t *held;
    reset();
    CHECK_EQ_U64(test, outcome_of(&report), FIFX_ACCEPTED);
    report.amounts[FISCAL_PAY_CARD] += 1500;
    report.review = 2;
    CHECK_EQ_U64(test, outcome_of(&report), FIFX_ACCEPTED);
    held = fiscal_report(&g_books.fiscal, BAR, FISCAL_REPORT_PAYMENTS, november(), FIFX_EURO, FISCAL_SOURCE_PRINTED);
    CHECK_EQ_U64(test, g_books.fiscal.n_reports, 1);
    CHECK_EQ_I64(test, held->amounts[FISCAL_PAY_CARD], CARD + 1500);
    CHECK_EQ_U64(test, held->review, 2);
}

static void t_a_checked_report_is_replaced_only_by_a_checked_one(ctest_t *test) {
    fiscal_report_t report = bar_payments();
    fiscal_report_t reader = bar_payments();
    reset();
    report.flags = FISCAL_FLAG_CHECKED;
    CHECK_EQ_U64(test, outcome_of(&report), FIFX_ACCEPTED);
    reader.amounts[FISCAL_PAY_CASH] = 1;
    CHECK_EQ_U64(test, outcome_of(&reader), FISCAL_REJECT_PERSON_DECIDED);
    reader.flags = FISCAL_FLAG_CHECKED;
    CHECK_EQ_U64(test, outcome_of(&reader), FIFX_ACCEPTED);
    CHECK_EQ_I64(test, g_books.fiscal.reports[0].amounts[FISCAL_PAY_CASH], 1);
}

static void t_each_source_and_currency_keeps_its_own_report(ctest_t *test) {
    fiscal_report_t printed = door_sum();
    fiscal_report_t summed = door_sum();
    fiscal_report_t leva = door_sum();
    reset();
    printed.source = FISCAL_SOURCE_PRINTED;
    printed.file = 1501;
    leva.currency = FIFX_LEVA;
    CHECK(test, fifx_put_report(&g_books, &summed) && fifx_put_report(&g_books, &printed));
    CHECK(test, fifx_put_report(&g_books, &leva));
    CHECK_EQ_U64(test, g_books.fiscal.n_reports, 3);
    CHECK(test, fiscal_report(&g_books.fiscal, DOOR, FISCAL_REPORT_VAT, november(), FIFX_EURO, 1)->file == 1501);
    CHECK(test, fiscal_report(&g_books.fiscal, DOOR, FISCAL_REPORT_VAT, november(), FIFX_LEVA, 2) != NULL);
    CHECK_EQ_U64(test, g_books.fiscal.reports[0].currency, FIFX_LEVA);
    CHECK_EQ_U64(test, g_books.fiscal.reports[1].source, FISCAL_SOURCE_PRINTED);
    CHECK_EQ_U64(test, g_books.fiscal.reports[2].source, FISCAL_SOURCE_ZSUM);
}

static void t_reports_are_kept_by_month_device_kind_currency_and_source(ctest_t *test) {
    fiscal_report_t later = door_sum();
    fiscal_report_t vat = fifx_vat(BAR, november(), FISCAL_SOURCE_PRINTED, 21030, 520440);
    fiscal_report_t payments = bar_payments();
    fiscal_report_t earlier = bar_payments();
    reset();
    earlier.month_day = fifx_month("2026-10");
    CHECK(test, fifx_put_report(&g_books, &later) && fifx_put_report(&g_books, &vat));
    CHECK(test, fifx_put_report(&g_books, &payments) && fifx_put_report(&g_books, &earlier));
    CHECK_EQ_I64(test, g_books.fiscal.reports[0].month_day, fifx_month("2026-10"));
    CHECK_EQ_U64(test, g_books.fiscal.reports[1].kind, FISCAL_REPORT_PAYMENTS);
    CHECK_EQ_U64(test, g_books.fiscal.reports[2].kind, FISCAL_REPORT_VAT);
    CHECK_EQ_U64(test, g_books.fiscal.reports[3].device, DOOR);
}

static void t_a_refusal_names_the_report_key(ctest_t *test) {
    fiscal_report_t report = door_sum();
    ev_t out[FIFX_FACTS_CAP];
    fiscal_rejected_t rejected;
    reset();
    report.month_day = fifx_month("2026-12");
    CHECK_EQ_U64(test, fifx_run(&g_books, FISCAL_PUT_REPORT, &report, sizeof report, out), 1);
    rejected = fifx_rejected(&out[0]);
    CHECK_EQ_U64(test, rejected.command, FISCAL_PUT_REPORT);
    CHECK_EQ_I64(test, rejected.month_day, fifx_month("2026-12"));
    CHECK_EQ_U64(test, rejected.device, DOOR);
    CHECK_EQ_U64(test, rejected.kind, FISCAL_REPORT_VAT);
    CHECK_EQ_U64(test, rejected.source, FISCAL_SOURCE_ZSUM);
    CHECK_EQ_U64(test, rejected.reason, FISCAL_REJECT_NOT_ACTIVE);
    CHECK_EQ_U64(test, g_books.fiscal.n_rejected, 1);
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
