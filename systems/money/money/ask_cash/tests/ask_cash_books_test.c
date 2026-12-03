#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ask_cash/tests/ask_cash_bench.h"

enum {
    LIST = MONEY_TOOL_LIST_CASH_LEDGER,
    BALANCE = MONEY_TOOL_GET_CASH_BALANCE,
    SUMMARY = MONEY_TOOL_GET_CASH_SUMMARY,
    COUNTS = MONEY_TOOL_LIST_CASH_COUNTS
};

static money_answered_cash_books range_of(const char *first, const char *last) {
    money_answered_cash_books answered = {.first_night = cash_bench_day(first), .last_night = cash_bench_day(last)};
    return answered;
}

static void t_the_default_range_is_the_last_seven_nights(ctest_t *test) {
    money_answered_cash_books answered = range_of("2026-11-30", "2026-12-06");
    CHECK(test, cash_bench_start());
    CHECK(test, cash_bench_read_is(LIST, "{}", &answered));
    answered = range_of("2026-11-28", "2026-12-04");
    CHECK(test, cash_bench_read_is(LIST, "{\"to_date\":\"2026-12-04\"}", &answered));
    answered = range_of("2026-12-02", "2026-12-06");
    CHECK(test, cash_bench_read_is(LIST, "{\"from_date\":\"2026-12-02\"}", &answered));
}

static void t_filters_combine_and_are_carried_in_the_answer(ctest_t *test) {
    money_answered_cash_books answered = range_of("2026-11-01", "2026-11-30");
    answered.kind = LEDGER_SHARED_KIND_EXPENSE;
    answered.category = LEDGER_SHARED_CATEGORY_SUPPLIES;
    answered.direction = LEDGER_SHARED_OUT;
    answered.offset = 40;
    CHECK(test, cash_bench_start());
    CHECK(test, cash_bench_read_is(LIST, "{\"from_date\":\"2026-11-01\",\"to_date\":\"2026-11-30\",\"kind\":\"expense\","
                                         "\"category\":\"supplies\",\"direction\":\"out\",\"offset\":40}",
                                   &answered));
}

static void t_every_kind_and_category_word_is_known(ctest_t *test) {
    static const char *const kinds[] = {"income", "expense", "refund", "transfer", "correction", "opening"};
    static const char *const categories[] = {"operations",        "supplies",       "materials",     "delivery_handling",
                                             "supplier_delivery", "transport_waste", "staff_advance", "owner_transfer",
                                             "pass_through",      "count_reconciliation"};
    static char given[128];
    money_answered_cash_books answered = range_of("2026-11-30", "2026-12-06");
    CHECK(test, cash_bench_start());
    for (uint8_t index = 0; index < 6u; index++) {
        answered.kind = (uint8_t)(index + 1u);
        strcpy(given, "{\"kind\":\"");
        strcat(given, kinds[index]);
        strcat(given, "\"}");
        CHECK(test, cash_bench_read_is(LIST, given, &answered));
    }
    answered.kind = 0;
    for (uint8_t index = 0; index < 10u; index++) {
        answered.category = (uint8_t)(index + 1u);
        strcpy(given, "{\"category\":\"");
        strcat(given, categories[index]);
        strcat(given, "\"}");
        CHECK(test, cash_bench_read_is(LIST, given, &answered));
    }
}

static void t_the_balance_reads_now_or_after_a_night(ctest_t *test) {
    money_answered_cash_books now = {.night = 0};
    money_answered_cash_books then = {.night = cash_bench_day("2026-12-03"), .night_given = 1};
    CHECK(test, cash_bench_start());
    CHECK(test, cash_bench_read_is(BALANCE, "{}", &now));
    CHECK(test, cash_bench_read_is(BALANCE, "{\"date\":\"2026-12-03\"}", &then));
    then.night = cash_bench_day("2099-12-31");
    CHECK(test, cash_bench_read_is(BALANCE, "{\"date\":\"2099-12-31\"}", &then));
}

static void t_the_summary_carries_its_range_and_offset(ctest_t *test) {
    money_answered_cash_books answered = range_of("2026-11-01", "2026-11-30");
    answered.offset = 366;
    CHECK(test, cash_bench_start());
    CHECK(test, cash_bench_read_is(SUMMARY, "{\"from_date\":\"2026-11-01\",\"to_date\":\"2026-11-30\",\"offset\":366}",
                                   &answered));
    answered = range_of("2026-12-07", "2026-12-07");
    CHECK(test, cash_bench_read_is(SUMMARY, "{\"from_date\":\"2026-12-07\",\"to_date\":\"2026-12-07\"}", &answered));
}

static void t_the_counts_list_goes_back_a_year_by_default(ctest_t *test) {
    money_answered_cash_books answered = range_of("2025-12-06", "2026-12-06");
    CHECK(test, cash_bench_start());
    CHECK(test, cash_bench_read_is(COUNTS, "{}", &answered));
    answered.offset = 512;
    CHECK(test, cash_bench_read_is(COUNTS, "{\"offset\":512}", &answered));
}

static void t_defaults_stay_inside_the_century(ctest_t *test) {
    money_answered_cash_books early = range_of("2000-01-01", "2000-01-03");
    money_answered_cash_books late = range_of("2099-12-25", "2099-12-31");
    CHECK(test, cash_bench_start());
    cash_bench_now(cash_bench_local("2000-01-03", 18, 0));
    CHECK(test, cash_bench_read_is(LIST, "{}", &early));
    cash_bench_now(cash_bench_local("2100-01-05", 18, 0));
    CHECK(test, cash_bench_read_is(LIST, "{}", &late));
}

static void t_the_night_changes_at_the_start_of_the_day(ctest_t *test) {
    money_answered_cash_books before = range_of("2026-11-29", "2026-12-05");
    money_answered_cash_books after = range_of("2026-11-30", "2026-12-06");
    CHECK(test, cash_bench_start());
    cash_bench_now(cash_bench_local("2026-12-06", 5, 59));
    CHECK(test, cash_bench_read_is(LIST, "{}", &before));
    cash_bench_now(cash_bench_local("2026-12-06", 12, 0));
    CHECK(test, cash_bench_read_is(LIST, "{}", &after));
}

CTEST_SUITE("ask_cash_books",
            {"the_default_range_is_the_last_seven_nights", t_the_default_range_is_the_last_seven_nights},
            {"filters_combine_and_are_carried_in_the_answer", t_filters_combine_and_are_carried_in_the_answer},
            {"every_kind_and_category_word_is_known", t_every_kind_and_category_word_is_known},
            {"the_balance_reads_now_or_after_a_night", t_the_balance_reads_now_or_after_a_night},
            {"the_summary_carries_its_range_and_offset", t_the_summary_carries_its_range_and_offset},
            {"the_counts_list_goes_back_a_year_by_default", t_the_counts_list_goes_back_a_year_by_default},
            {"defaults_stay_inside_the_century", t_defaults_stay_inside_the_century},
            {"the_night_changes_at_the_start_of_the_day", t_the_night_changes_at_the_start_of_the_day})
