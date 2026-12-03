#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/notify/notify_view/tests/notify_view_bench.h"

static const char done_tail[] = " | done by Ana Petrova 2026-12-10 12:00";
static char expected_done[512];

static void put_number(uint8_t *subject, size_t offset, int32_t value) {
    uint32_t bits = (uint32_t)value;
    subject[offset] = (uint8_t)bits;
    subject[offset + 1] = (uint8_t)(bits >> 8);
    subject[offset + 2] = (uint8_t)(bits >> 16);
    subject[offset + 3] = (uint8_t)(bits >> 24);
}

static view_bench_raise raise_of(uint16_t kind, const char *title) {
    view_bench_raise raise = view_bench_numbered(kind, 0, view_bench_local("2026-12-05", 12, 0), title);
    return raise;
}

static view_bench_raise id_month(uint16_t kind, uint8_t subject_id, const char *month, const char *title) {
    view_bench_raise raise = raise_of(kind, title);
    raise.subject[0] = subject_id;
    put_number(raise.subject, 1, view_bench_day(month));
    return raise;
}

static view_bench_raise month_only(uint16_t kind, const char *month, const char *title) {
    view_bench_raise raise = raise_of(kind, title);
    put_number(raise.subject, 0, view_bench_day(month));
    return raise;
}

static view_bench_raise labour(uint32_t person, const char *week, uint8_t rule) {
    view_bench_raise raise = raise_of(NOTIFY_KIND_LABOUR_FINDING, "Labour rule 3 2026-11-28");
    put_number(raise.subject, 0, (int32_t)person);
    put_number(raise.subject, 4, view_bench_day(week));
    raise.subject[8] = rule;
    return raise;
}

static bool open_with(const view_bench_raise *raise) {
    return view_bench_open() && view_bench_raise_one(raise) == 1;
}

static const char *listed_line(void) {
    notify_answered list = view_bench_listing(NOTIFY_SHOW_ALL, 0, NOTIFY_VIEW_NO_UPPER_DAY, 0);
    return view_bench_line(view_bench_ok(&list), 1);
}

static const char *done_line(void) {
    notify_answered marked = view_bench_marked(NOTIFY_OUTCOME_CHANGED, 1, 0);
    if (!view_bench_close(1, VB_ANA, view_bench_local("2026-12-10", 12, 0), NULL)) return "(not closed)";
    return view_bench_line(view_bench_ok(&marked), 1);
}

static void check_shown(ctest_t *test, const view_bench_raise *raise, const char *open_line) {
    CHECK(test, open_with(raise));
    CHECK_EQ_STR(test, listed_line(), open_line);
    CHECK(test, strlen(open_line) + sizeof done_tail < sizeof expected_done);
    strcpy(expected_done, open_line);
    memcpy(strstr(expected_done, " | open | "), " | done | ", 10);
    strcat(expected_done, done_tail);
    CHECK_EQ_STR(test, done_line(), expected_done);
    CHECK_EQ_STR(test, listed_line(), expected_done);
}

static const char *hex_line(const view_bench_raise *raise) {
    if (!open_with(raise)) return "";
    return listed_line();
}

static void t_a_missing_statement_names_the_account_and_month(ctest_t *test) {
    view_bench_raise raise = id_month(NOTIFY_KIND_STATEMENT_MISSING, 3, "2026-11-01", "Statement 3 2026-11");
    check_shown(test, &raise,
                "1 | open | statement missing | for account 3, 2026-11 | night - | amount - | Statement 3 2026-11 | "
                "raised 2026-12-05 12:00");
}

static void t_missing_fiscal_reports_name_the_device_and_month(ctest_t *test) {
    view_bench_raise raise = id_month(NOTIFY_KIND_FISCAL_MISSING, 255, "2026-11-01", "Fiscal 255 2026-11");
    check_shown(test, &raise,
                "1 | open | fiscal reports missing | for device 255, 2026-11 | night - | amount - | Fiscal 255 2026-11 "
                "| raised 2026-12-05 12:00");
}

static void t_unmatched_money_names_the_month(ctest_t *test) {
    view_bench_raise raise = month_only(NOTIFY_KIND_UNMATCHED, "2026-11-01", "Unmatched money 2026-11");
    raise.amount_cents = 12550;
    check_shown(test, &raise,
                "1 | open | unmatched money | for month 2026-11 | night - | amount 125.50 EUR | Unmatched money "
                "2026-11 | raised 2026-12-05 12:00");
}

static void t_a_month_not_closed_names_the_month(ctest_t *test) {
    view_bench_raise raise = month_only(NOTIFY_KIND_MONTH_OPEN, "2026-11-01", "Month 2026-11 not closed");
    check_shown(test, &raise,
                "1 | open | month not closed | for month 2026-11 | night - | amount - | Month 2026-11 not closed | "
                "raised 2026-12-05 12:00");
}

static void t_a_changed_closed_month_names_the_month_and_its_close(ctest_t *test) {
    view_bench_raise raise = month_only(NOTIFY_KIND_CLOSED_CHANGED, "2026-10-01", "Closed month 2026-10 changed");
    raise.subject[4] = 2;
    check_shown(test, &raise,
                "1 | open | closed month changed | for month 2026-10, close 2 | night - | amount - | Closed month "
                "2026-10 changed | raised 2026-12-05 12:00");
}

static void t_a_labour_finding_names_the_person_week_and_rule(ctest_t *test) {
    view_bench_raise raise = labour(7, "2026-11-23", 3);
    check_shown(test, &raise,
                "1 | open | labour rule broken | for person 7, week of 2026-11-23, rule 3 | night - | amount - | "
                "Labour rule 3 2026-11-28 | raised 2026-12-05 12:00");
}

static void t_an_unapproved_schedule_names_the_month(ctest_t *test) {
    view_bench_raise raise = month_only(NOTIFY_KIND_SCHEDULE_UNAPPROVED, "2026-12-01", "Schedule 2026-12 not approved");
    check_shown(test, &raise,
                "1 | open | schedule not approved | for month 2026-12 | night - | amount - | Schedule 2026-12 not "
                "approved | raised 2026-12-05 12:00");
}

static void t_a_failed_staffing_rule_names_the_night(ctest_t *test) {
    view_bench_raise raise = month_only(NOTIFY_KIND_COVERAGE, "2026-11-28", "Staffing 2026-11-28");
    raise.night = view_bench_day("2026-11-28");
    check_shown(test, &raise,
                "1 | open | staffing rule failed | for night 2026-11-28 | night 2026-11-28 | amount - | Staffing "
                "2026-11-28 | raised 2026-12-05 12:00");
}

static void t_an_account_or_device_zero_is_shown_in_hex(ctest_t *test) {
    view_bench_raise account = id_month(NOTIFY_KIND_STATEMENT_MISSING, 0, "2026-11-01", "Statement");
    view_bench_raise device = id_month(NOTIFY_KIND_FISCAL_MISSING, 0, "2026-11-01", "Fiscal");
    CHECK(test, strstr(hex_line(&account), " | for subject 00165100000000000000000000000000 | ") != NULL);
    CHECK(test, strstr(hex_line(&device), " | for subject 00165100000000000000000000000000 | ") != NULL);
}

static void t_a_day_that_is_not_a_month_start_is_shown_in_hex(ctest_t *test) {
    view_bench_raise inside = month_only(NOTIFY_KIND_UNMATCHED, "2026-11-02", "Unmatched");
    view_bench_raise shifted = id_month(NOTIFY_KIND_STATEMENT_MISSING, 3, "2026-11-30", "Statement");
    view_bench_raise early = month_only(NOTIFY_KIND_MONTH_OPEN, "2000-01-01", "Early");
    view_bench_raise old = month_only(NOTIFY_KIND_SCHEDULE_UNAPPROVED, "2000-01-01", "Old");
    put_number(old.subject, 0, view_bench_day("2000-01-01") - 31);
    CHECK(test, strstr(hex_line(&inside), " | for subject ") != NULL);
    CHECK(test, strstr(hex_line(&shifted), " | for subject ") != NULL);
    CHECK(test, strstr(hex_line(&early), " | for month 2000-01 | ") != NULL);
    CHECK(test, strstr(hex_line(&old), " | for subject ") != NULL);
}

static void t_bytes_past_the_layout_are_shown_in_hex(ctest_t *test) {
    view_bench_raise month = month_only(NOTIFY_KIND_MONTH_OPEN, "2026-11-01", "Month");
    view_bench_raise account = id_month(NOTIFY_KIND_STATEMENT_MISSING, 3, "2026-11-01", "Statement");
    view_bench_raise closed = month_only(NOTIFY_KIND_CLOSED_CHANGED, "2026-11-01", "Closed");
    view_bench_raise finding = labour(7, "2026-11-23", 3);
    month.subject[4] = 1;
    account.subject[15] = 1;
    closed.subject[4] = 1;
    closed.subject[5] = 1;
    finding.subject[9] = 1;
    CHECK(test, strstr(hex_line(&month), " | for subject 16510000010000000000000000000000 | ") != NULL);
    CHECK(test, strstr(hex_line(&account), " | for subject ") != NULL);
    CHECK(test, strstr(hex_line(&closed), " | for subject ") != NULL);
    CHECK(test, strstr(hex_line(&finding), " | for subject ") != NULL);
}

static void t_a_closed_month_without_a_close_is_shown_in_hex(ctest_t *test) {
    view_bench_raise closed = month_only(NOTIFY_KIND_CLOSED_CHANGED, "2026-11-01", "Closed");
    CHECK(test, strstr(hex_line(&closed), " | for subject 16510000000000000000000000000000 | ") != NULL);
}

static void t_a_finding_without_person_monday_or_rule_is_shown_in_hex(ctest_t *test) {
    view_bench_raise nobody = labour(0, "2026-11-23", 3);
    view_bench_raise tuesday = labour(7, "2026-11-24", 3);
    view_bench_raise no_rule = labour(7, "2026-11-23", 0);
    CHECK(test, strstr(hex_line(&nobody), " | for subject ") != NULL);
    CHECK(test, strstr(hex_line(&tuesday), " | for subject ") != NULL);
    CHECK(test, strstr(hex_line(&no_rule), " | for subject ") != NULL);
}

static void t_a_night_outside_the_century_is_shown_in_hex(ctest_t *test) {
    view_bench_raise raise = raise_of(NOTIFY_KIND_COVERAGE, "Staffing");
    put_number(raise.subject, 0, 5);
    CHECK(test, strstr(hex_line(&raise), " | for subject 05000000000000000000000000000000 | ") != NULL);
    put_number(raise.subject, 0, view_bench_day("2099-12-31") + 1);
    CHECK(test, strstr(hex_line(&raise), " | for subject ") != NULL);
    put_number(raise.subject, 0, view_bench_day("2099-12-31"));
    CHECK(test, strstr(hex_line(&raise), " | for night 2099-12-31 | ") != NULL);
}

CTEST_SUITE("notify_view_subject",
            {"a_missing_statement_names_the_account_and_month", t_a_missing_statement_names_the_account_and_month},
            {"missing_fiscal_reports_name_the_device_and_month", t_missing_fiscal_reports_name_the_device_and_month},
            {"unmatched_money_names_the_month", t_unmatched_money_names_the_month},
            {"a_month_not_closed_names_the_month", t_a_month_not_closed_names_the_month},
            {"a_changed_closed_month_names_the_month_and_its_close",
             t_a_changed_closed_month_names_the_month_and_its_close},
            {"a_labour_finding_names_the_person_week_and_rule", t_a_labour_finding_names_the_person_week_and_rule},
            {"an_unapproved_schedule_names_the_month", t_an_unapproved_schedule_names_the_month},
            {"a_failed_staffing_rule_names_the_night", t_a_failed_staffing_rule_names_the_night},
            {"an_account_or_device_zero_is_shown_in_hex", t_an_account_or_device_zero_is_shown_in_hex},
            {"a_day_that_is_not_a_month_start_is_shown_in_hex", t_a_day_that_is_not_a_month_start_is_shown_in_hex},
            {"bytes_past_the_layout_are_shown_in_hex", t_bytes_past_the_layout_are_shown_in_hex},
            {"a_closed_month_without_a_close_is_shown_in_hex", t_a_closed_month_without_a_close_is_shown_in_hex},
            {"a_finding_without_person_monday_or_rule_is_shown_in_hex",
             t_a_finding_without_person_monday_or_rule_is_shown_in_hex},
            {"a_night_outside_the_century_is_shown_in_hex", t_a_night_outside_the_century_is_shown_in_hex})
