#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/bank_ask/tests/bank_ask_bench.h"

enum { CARD = BANK_ASK_TOOL_CARD_INCOME, WALLET = BANK_ASK_TOOL_WALLET, REQUEST = BANK_ASK_TOOL_REQUEST_PAYMENT };

static bool range_is(const char *arguments, const char *from, const char *last) {
    bank_answered_card answered;
    memset(&answered, 0, sizeof answered);
    answered.outcome = BANK_OUTCOME_READ;
    answered.from_day = bank_ask_bench_day(from);
    answered.to_day = bank_ask_bench_day(last);
    return bench_card_is(CARD, arguments, &answered);
}

static bool night_is(const char *arguments, const char *night, uint32_t offset) {
    bank_answered_card answered;
    memset(&answered, 0, sizeof answered);
    answered.outcome = BANK_OUTCOME_READ;
    answered.night = bank_ask_bench_day(night);
    answered.offset = offset;
    return bench_card_is(CARD, arguments, &answered);
}

typedef struct wallet_want {
    const char *from;
    const char *last;
    uint8_t given;
    uint8_t archived;
} wallet_want;

static bool wallet_is(const char *arguments, wallet_want want) {
    bank_answered_card answered;
    memset(&answered, 0, sizeof answered);
    answered.outcome = BANK_OUTCOME_READ;
    answered.from_day = bank_ask_bench_day(want.from);
    answered.to_day = bank_ask_bench_day(want.last);
    answered.dates_given = want.given;
    answered.include_archived = want.archived;
    return bench_card_is(WALLET, arguments, &answered);
}

static void t_the_last_seven_nights_are_listed_newest_first(ctest_t *test) {
    CHECK(test, bank_ask_bench_reset());
    CHECK(test, range_is("{}", "2026-11-24", "2026-11-30"));
    bench_set_now(bench_local_us("2026-11-30", 11, 59));
    CHECK(test, range_is("{}", "2026-11-23", "2026-11-29"));
}

static void t_a_range_lists_each_night_with_a_record(ctest_t *test) {
    CHECK(test, bank_ask_bench_reset());
    CHECK(test, range_is("{\"from_date\":\"2026-11-24\",\"to_date\":\"2026-11-30\"}", "2026-11-24", "2026-11-30"));
    CHECK(test, range_is("{\"from_date\":\"2026-11-26\"}", "2026-11-26", "2026-11-30"));
    CHECK(test, range_is("{\"from_date\":\"2026-11-30\"}", "2026-11-30", "2026-11-30"));
    CHECK(test, range_is("{\"from_date\":\"2026-11-02\"}", "2026-11-02", "2026-11-08"));
    CHECK(test, range_is("{\"to_date\":\"2026-11-28\"}", "2026-11-22", "2026-11-28"));
    CHECK(test, range_is("{\"from_date\":\"2026-12-02\"}", "2026-12-02", "2026-12-08"));
    CHECK(test, range_is("{\"to_date\":\"2000-01-03\"}", "2000-01-01", "2000-01-03"));
}

static void t_one_night_shows_every_viva_figure_that_is_not_zero(ctest_t *test) {
    CHECK(test, bank_ask_bench_reset());
    CHECK(test, night_is("{\"date\":\"2026-11-29\"}", "2026-11-29", 0));
    CHECK(test, night_is("{\"date\":\"2026-11-29\",\"offset\":1024}", "2026-11-29", 1024));
    CHECK(test, night_is("{\"date\":\"2099-12-31\"}", "2099-12-31", 0));
}

static void t_the_list_end_is_cut_at_the_last_day(ctest_t *test) {
    CHECK(test, bank_ask_bench_reset());
    CHECK(test, range_is("{\"from_date\":\"2099-12-28\"}", "2099-12-28", "2099-12-31"));
    bench_set_now(bench_local_us("2100-03-01", 14, 0));
    CHECK(test, range_is("{}", "2099-12-25", "2099-12-31"));
}

static void t_an_unknown_time_lists_no_default_nights(ctest_t *test) {
    CHECK(test, bank_ask_bench_reset());
    bench_set_now(INT64_MIN);
    CHECK(test, bank_ask_bench_refused(CARD, "{}", "to_date: must not be before from_date."));
    CHECK(test, range_is("{\"from_date\":\"2026-11-24\"}", "2026-11-24", "2026-11-30"));
    CHECK(test, bank_ask_bench_refused(WALLET, "{}", "to_date: must not be before from_date."));
}

static void t_wallet_transactions_are_listed_newest_first_by_local_day(ctest_t *test) {
    CHECK(test, bank_ask_bench_reset());
    CHECK(test, wallet_is("{}", (wallet_want){"2000-01-01", "2026-11-30", 0, 0}));
    CHECK(test, wallet_is("{\"from_date\":\"2026-11-25\",\"to_date\":\"2026-11-25\"}", (wallet_want){"2026-11-25", "2026-11-25", BANK_DATES_ALL, 0}));
    CHECK(test, wallet_is("{\"from_date\":\"2026-11-21\"}", (wallet_want){"2026-11-21", "2026-11-30", BANK_DATES_FROM, 0}));
    CHECK(test, wallet_is("{\"to_date\":\"2026-11-24\"}", (wallet_want){"2000-01-01", "2026-11-24", BANK_DATES_TO, 0}));
    CHECK(test, bank_ask_bench_refused(WALLET, "{\"from_date\":\"2026-12-01\"}", "to_date: must not be before from_date."));
}

static void t_archived_beneficiaries_only_when_asked_and_gone_never(ctest_t *test) {
    CHECK(test, bank_ask_bench_reset());
    CHECK(test, wallet_is("{\"include_archived\":false}", (wallet_want){"2000-01-01", "2026-11-30", 0, 0}));
    CHECK(test, wallet_is("{\"include_archived\":true}", (wallet_want){"2000-01-01", "2026-11-30", 0, 1}));
}

static void t_a_card_date_outside_the_days_is_named(ctest_t *test) {
    CHECK(test, bank_ask_bench_reset());
    CHECK(test, bank_ask_bench_refused(CARD, "{\"date\":\"2100-01-01\"}",
                              "date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."));
    CHECK(test, bank_ask_bench_refused(CARD, "{\"date\":null}", "date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."));
}

static void t_a_card_from_date_outside_the_days_is_named(ctest_t *test) {
    CHECK(test, bank_ask_bench_reset());
    CHECK(test, bank_ask_bench_refused(CARD, "{\"from_date\":\"1999-12-31\"}",
                              "from_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."));
}

static void t_a_due_date_outside_the_days_is_named(ctest_t *test) {
    CHECK(test, bank_ask_bench_reset());
    CHECK(test, bank_ask_bench_refused(REQUEST, "{\"iban\":\"BG95EXMP12341012345678\",\"amount\":1,\"reason\":\"a\","
                                       "\"due_date\":\"2100-01-01\"}",
                              "due_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."));
}

static void t_the_due_window_names_its_last_day_from_the_call_time(ctest_t *test) {
    CHECK(test, bank_ask_bench_reset());
    bench_set_now(INT64_MIN);
    CHECK(test, bank_ask_bench_refused(REQUEST, "{\"iban\":\"BG95EXMP12341012345678\",\"amount\":1,\"reason\":\"a\","
                                       "\"due_date\":\"2026-12-05\"}",
                              "due_date: give a date from today to 1971-01-02."));
    bench_set_now(bench_local_us("2099-12-31", 9, 0));
    CHECK(test, bank_ask_bench_refused(REQUEST, "{\"iban\":\"BG95EXMP12341012345678\",\"amount\":1,\"reason\":\"a\","
                                       "\"due_date\":\"2099-12-30\"}",
                              "due_date: give a date from today to 2101-01-01."));
    bench_set_now(INT64_MAX);
    CHECK(test, bank_ask_bench_refused(REQUEST, "{\"iban\":\"BG95EXMP12341012345678\",\"amount\":1,\"reason\":\"a\","
                                       "\"due_date\":\"2099-12-30\"}",
                              "due_date: give a date from today to 2199-12-31."));
}

CTEST_SUITE("bank_ask_read",
            {"the_last_seven_nights_are_listed_newest_first", t_the_last_seven_nights_are_listed_newest_first},
            {"a_range_lists_each_night_with_a_record", t_a_range_lists_each_night_with_a_record},
            {"one_night_shows_every_viva_figure_that_is_not_zero", t_one_night_shows_every_viva_figure_that_is_not_zero},
            {"the_list_end_is_cut_at_the_last_day", t_the_list_end_is_cut_at_the_last_day},
            {"an_unknown_time_lists_no_default_nights", t_an_unknown_time_lists_no_default_nights},
            {"wallet_transactions_are_listed_newest_first_by_local_day",
             t_wallet_transactions_are_listed_newest_first_by_local_day},
            {"archived_beneficiaries_only_when_asked_and_gone_never",
             t_archived_beneficiaries_only_when_asked_and_gone_never},
            {"a_card_date_outside_the_days_is_named", t_a_card_date_outside_the_days_is_named},
            {"a_card_from_date_outside_the_days_is_named", t_a_card_from_date_outside_the_days_is_named},
            {"a_due_date_outside_the_days_is_named", t_a_due_date_outside_the_days_is_named},
            {"the_due_window_names_its_last_day_from_the_call_time",
             t_the_due_window_names_its_last_day_from_the_call_time})
